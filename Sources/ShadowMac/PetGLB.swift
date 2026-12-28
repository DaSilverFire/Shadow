import CoreGraphics
import Foundation
import ImageIO
import simd

/// The self-contained subset of glTF 2.0 used by the pet importer. Resolve
/// indices only within these two chunks. No file or network resolvers.
enum PetGLB {
    typealias Vector = SIMD3<Float>
    private struct Document: Decodable {
        struct Asset: Decodable { let version: String }
        struct Scene: Decodable { let nodes: [Int]? }
        struct Node: Decodable {
            let name: String?
            let mesh, skin: Int?
            let children: [Int]?
            let matrix, translation, scale, rotation: [Float]?
            var local: simd_float4x4 {
                get throws {
                    if let m = matrix {
                        guard m.count == 16, m.allSatisfy(\.isFinite) else { throw PetFileError.geometry }
                        func column(_ i: Int) -> SIMD4<Float> { SIMD4(m[i], m[i + 1], m[i + 2], m[i + 3]) }
                        return simd_float4x4(columns: (column(0), column(4), column(8), column(12)))
                    }
                    let s = scale ?? [1, 1, 1]
                    let q = rotation ?? [0, 0, 0, 1]
                    let t = translation ?? [0, 0, 0]
                    guard s.count == 3, q.count == 4, t.count == 3 else { throw PetFileError.geometry }
                    let r = SIMD4<Float>(q[0], q[1], q[2], q[3])
                    guard (0.99...1.01).contains(simd_length_squared(r)) else {
                        throw PetFileError.geometry
                    }
                    var m = simd_float4x4(simd_quatf(vector: simd_normalize(r)))
                    for k in 0..<3 { m[k] *= s[k] }
                    m[3] = SIMD4(t[0], t[1], t[2], 1)
                    return m
                }
            }
        }
        struct TriangleSet: Decodable {
            let attributes: [String: Int]
            let indices, mode, material: Int?
        }
        struct Mesh: Decodable {
            let name: String?
            let primitives: [TriangleSet]
        }
        struct Buffer: Decodable {
            let uri: String?
            let byteLength: Int
        }
        struct View: Decodable {
            let buffer, byteLength: Int
            let byteOffset, byteStride: Int?
        }
        struct Accessor: Decodable {
            let bufferView, byteOffset: Int?
            let componentType, count: Int
            let type: String
            let normalized: Bool?
            struct Sparse: Decodable {}
            let sparse: Sparse?
        }
        struct Skin: Decodable { let joints: [Int] }
        struct Material: Decodable {
            struct PBR: Decodable {
                struct Color: Decodable {
                    let index: Int
                    let texCoord: Int?
                }
                let baseColorFactor: [Float]?
                let baseColorTexture: Color?
            }
            let pbrMetallicRoughness: PBR?
        }
        struct Texture: Decodable {
            let source: Int?
            let sampler: Int?
        }
        struct Sampler: Decodable { let wrapS, wrapT: Int? }
        struct Image: Decodable {
            let uri: String?
            let bufferView: Int?
            let mimeType: String?
        }
        let asset: Asset
        let scene: Int?
        let scenes: [Scene]?
        let nodes: [Node]
        let meshes: [Mesh]?
        let animations: [GLBTake]?
        let buffers: [Buffer]
        let bufferViews: [View]
        let accessors: [Accessor]
        let skins: [Skin]?
        let materials: [Material]?
        let textures: [Texture]?
        let images: [Image]?
        let samplers: [Sampler]?
        let extensionsRequired: [String]?
    }

    private static func at<T>(_ array: [T]?, _ index: Int) throws -> T {
        guard let array, array.indices.contains(index) else { throw PetFileError.geometry }
        return array[index]
    }

    /// Offsets, spans and component sizes have already been range checked
    /// when this view is constructed. It never outlives Data.withUnsafeBytes.
    private struct Stream {
        let bytes: UnsafeRawBufferPointer
        let rows, columns, type, base, step, size: Int
        let normalized: Bool
        func uint(_ i: Int, _ j: Int = 0) -> UInt32 {
            let p = base + i * step + j * size
            switch size {
            case 1: return UInt32(bytes[p])
            case 2: return UInt32(bytes.loadUnaligned(fromByteOffset: p, as: UInt16.self))
            default: return bytes.loadUnaligned(fromByteOffset: p, as: UInt32.self)
            }
        }
        func scalar(_ i: Int, _ j: Int) -> Float {
            let u = uint(i, j)
            if type == 5126 { return Float(bitPattern: u) }
            return Float(u) / (normalized ? (size == 1 ? 255 : 65535) : 1)
        }
        func vector(_ i: Int) -> Vector { Vector(scalar(i, 0), scalar(i, 1), scalar(i, 2)) }
    }

    private struct Reader {
        let scene: Document
        let bin: UnsafeRawBufferPointer
        var visited = Set<Int>()
        var imageLookup = [Int: Int]()
        var pixelCount = 0
        var builder = MeshBuilder()
        var primitiveCount = 0
        var inputs = 0

        func view(_ id: Int) throws -> (Int, Int, Int?) {
            let v = try at(scene.bufferViews, id)
            let offset = v.byteOffset ?? 0
            guard v.buffer == 0, offset >= 0, offset <= bin.count, v.byteLength > 0,
                v.byteLength <= bin.count - offset
            else { throw PetFileError.geometry }
            return (offset, v.byteLength, v.byteStride)
        }

        func stream(_ id: Int, _ formats: [String], _ types: [Int], rows: Int? = nil) throws -> Stream {
            let a = try at(scene.accessors, id)
            guard let index = a.bufferView, a.sparse == nil else { throw PetFileError.resources }
            let (base, span, stride) = try view(index)
            let sizes = ["SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4]
            guard let columns = sizes[a.type], formats.contains(a.type), types.contains(a.componentType),
                a.count > 0, a.count <= PetMeshSource.indexLimit, rows == nil || rows == a.count
            else {
                throw PetFileError.geometry
            }
            let size = a.componentType == 5121 ? 1 : a.componentType == 5123 ? 2 : 4
            let width = size * columns
            let step = stride ?? width
            let start = a.byteOffset ?? 0
            guard step >= width && step <= 252, start >= 0, start <= span - width,
                a.count - 1 <= (span - width - start) / step
            else { throw PetFileError.geometry }
            return Stream(
                bytes: bin, rows: a.count, columns: columns, type: a.componentType,
                base: base + start, step: step, size: size, normalized: a.normalized ?? false)
        }

        func motion() throws -> [PetAction] {
            guard let takes = scene.animations, !takes.isEmpty else { return [] }
            guard takes.count <= 64 else { throw PetFileError.motionLimit }
            var parent = [Int:Int]()
            for (index,node) in scene.nodes.enumerated() {
                for child in node.children ?? [] {
                    guard scene.nodes.indices.contains(child),
                          parent.updateValue(index, forKey:child) == nil else { throw PetFileError.animation }
                }
            }
            var worlds = [Int:simd_float4x4]()
            func world(_ id: Int?, depth: Int = 0) throws -> simd_float4x4 {
                guard let id else { return matrix_identity_float4x4 }
                if let past = worlds[id] { return past }
                guard depth <= 64 else { throw PetFileError.animation }
                let global = try world(parent[id],depth:depth+1) * scene.nodes[id].local
                worlds[id] = global
                return global
            }
            var used = Set<String>()
            var result: [PetAction] = []
            var budget = 750_000
            for (i, take) in takes.enumerated() {
                guard take.channels.count <= 1024, take.samplers.count <= 1024
                else { throw PetFileError.motionLimit }
                var tracks: [GLBCurve] = []
                var targets = Set<String>()
                for item in take.channels {
                    guard let index = item.target.node,
                          let path = GLBCurve.Path(rawValue:item.target.path) else { continue }
                    let node = try at(scene.nodes, index)
                    guard let bone = GLBCurve.part(node.name) else { continue }
                    guard node.matrix == nil, targets.insert("\(index).\(path.rawValue)").inserted
                    else { throw PetFileError.animation }
                    let sampler = try at(take.samplers,item.sampler)
                    guard let mode = GLBCurve.Mode(rawValue:sampler.interpolation ?? "LINEAR")
                    else { throw PetFileError.animation }
                    let input = try stream(sampler.input, ["SCALAR"], [5126])
                    let output = try stream(sampler.output, [path == .rotation ? "VEC4" : "VEC3"], [5126],
                                            rows:input.rows * (mode == .cubic ? 3 : 1))
                    guard input.rows <= 40_000, output.rows <= budget,
                          !input.normalized, !output.normalized else { throw PetFileError.motionLimit }
                    budget -= output.rows
                    let times = (0..<input.rows).map { input.scalar($0,0) }
                    guard times.allSatisfy({ (0...86_400).contains($0) }),
                          zip(times,times.dropFirst()).allSatisfy({ $0 < $1 })
                    else { throw PetFileError.animation }
                    var data = [SIMD4<Float>]()
                    data.reserveCapacity(output.rows)
                    for j in 0..<output.rows {
                        var row = SIMD4<Float>(output.vector(j), path == .rotation ? output.scalar(j,3) : 0)
                        let length = simd_length_squared(row)
                        guard length < 1e14 else { throw PetFileError.animation }
                        if path == .rotation && (mode != .cubic || j%3 == 1) {
                            guard (0.98...1.02).contains(length) else { throw PetFileError.animation }
                            row = simd_normalize(row)
                        }
                        data.append(row)
                    }
                    _ = try node.local
                    let d: [Float]
                    switch path {
                    case .translation: d = node.translation ?? [0,0,0]
                    case .rotation: d = node.rotation ?? [0,0,0,1]
                    case .scale: d = node.scale ?? [1,1,1]
                    }
                    let rest = SIMD4<Float>(d[0],d[1],d[2],path == .rotation ? d[3] : 0)
                    let w = try world(parent[index])
                    let basis = simd_float3x3(columns:(w[0].xyz,w[1].xyz,w[2].xyz))
                    let x = simd_normalize(basis[0])
                    let z = simd_normalize(simd_cross(x,basis[1]))
                    let y = simd_cross(z,x)
                    guard abs(simd_determinant(basis)) > 1e-12,
                          (0.99...1.01).contains(simd_length_squared(y)) else { throw PetFileError.animation }
                    let frame = simd_quatf(simd_float3x3(columns:(x,y,z)))
                    tracks.append(GLBCurve(bone:bone,path:path,mode:mode,times:times,samples:data,
                                           rest:rest,parent:basis,basis:frame))
                }
                if var action = try GLBCurve.convert(tracks, name:take.name, number:i+1, cap:min(181,4096/takes.count)) {
                    if let slot = action.slot, !used.insert(slot).inserted { action.slot = nil }
                    result.append(action)
                }
            }
            return try PetAction.checked(result) ?? []
        }

        mutating func raster(_ index: Int) throws -> Int {
            if let found = imageLookup[index] { return found }
            let image = try at(scene.images, index)
            guard image.uri == nil, let id = image.bufferView, builder.images.count < 16,
                image.mimeType == "image/png" || image.mimeType == "image/jpeg"
            else { throw PetFileError.texture }
            let (offset, size, _) = try view(id)
            let data = Data(bin[offset..<(offset + size)])
            let png = image.mimeType == "image/png"
            guard
                png
                    ? data.starts(with: [137, 80, 78, 71, 13, 10, 26, 10])
                    : data.starts(with: [255, 216, 255]),
                let source = CGImageSourceCreateWithData(data as CFData, nil),
                let meta = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
                let width = meta[kCGImagePropertyPixelWidth] as? Int,
                let height = meta[kCGImagePropertyPixelHeight] as? Int,
                (1...2048).contains(width), (1...2048).contains(height)
            else { throw PetFileError.texture }
            let maxDimension = 1024
            let options =
                [
                    kCGImageSourceThumbnailMaxPixelSize: maxDimension,
                    kCGImageSourceCreateThumbnailFromImageAlways: true,
                ] as CFDictionary
            guard let cg = CGImageSourceCreateThumbnailAtIndex(source, 0, options),
                cg.width <= maxDimension, cg.height <= maxDimension,
                cg.width * cg.height <= PetMaps.budget - pixelCount
            else { throw PetFileError.texture }
            let w = cg.width
            let h = cg.height
            var rgba = Data(count: w * h * 4)
            try rgba.withUnsafeMutableBytes { bytes in
                guard
                    let c = CGContext(
                        data: bytes.baseAddress, width: w, height: h, bitsPerComponent: 8,
                        bytesPerRow: w * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
                else { throw PetFileError.texture }
                c.draw(cg, in: CGRect(x: 0, y: 0, width: w, height: h))
            }
            let slot = builder.images.count
            imageLookup[index] = slot
            pixelCount += w * h
            builder.images.append(PetMaps.Raster(width: w, height: h, rgba: rgba))
            return slot
        }

        mutating func walk(_ index: Int, _ matrix: simd_float4x4, depth: Int = 0, part: UInt8? = nil) throws
        {
            guard depth < 64, visited.insert(index).inserted else { throw PetFileError.geometry }
            let node = try at(scene.nodes, index)
            let world = try matrix * node.local
            let owner = PetMeshSource.bone(node.name) ?? part
            if let meshIndex = node.mesh {
                let mesh = try at(scene.meshes, meshIndex)
                var joints: [UInt8?] = []
                if let id = node.skin {
                    let skin = try at(scene.skins, id)
                    guard skin.joints.count <= 1024 else { throw PetFileError.rig }
                    joints = try skin.joints.map { PetMeshSource.bone(try at(scene.nodes, $0).name) }
                }
                let part = PetMeshSource.bone(mesh.name) ?? owner
                for submesh in mesh.primitives {
                    try append(submesh, world: world, part: part, joints: joints)
                }
            }
            for child in node.children ?? [] { try walk(child, world, depth: depth + 1, part: owner) }
        }

        mutating func append(
            _ primitive: Document.TriangleSet, world: simd_float4x4,
            part: UInt8?, joints: [UInt8?]
        ) throws {
            primitiveCount += 1
            guard primitiveCount <= 128 else { throw PetFileError.large }
            guard (primitive.mode ?? 4) == 4, let points = primitive.attributes["POSITION"] else {
                throw PetFileError.resources
            }
            let positions = try stream(points, ["VEC3"], [5126])
            let count = positions.rows
            guard count <= PetMeshSource.vertexLimit - builder.count else { throw PetFileError.large }
            let material = try primitive.material.map { try at(scene.materials, $0) }
            let pbr = material?.pbrMetallicRoughness
            let factor = pbr?.baseColorFactor ?? [1, 1, 1, 1]
            guard factor.count == 4, factor.allSatisfy({ (0...1).contains($0) }) else {
                throw PetFileError.geometry
            }
            let tint = Vector(factor[0], factor[1], factor[2])
            let normal = try primitive.attributes["NORMAL"].map {
                try stream($0, ["VEC3"], [5126], rows: count)
            }
            let color = try primitive.attributes["COLOR_0"].map {
                try stream($0, ["VEC3", "VEC4"], [5126, 5121, 5123], rows: count)
            }
            let joint = try primitive.attributes["JOINTS_0"].map {
                try stream($0, ["VEC4"], [5121, 5123], rows: count)
            }
            let strength = try primitive.attributes["WEIGHTS_0"].map {
                try stream($0, ["VEC4"], [5126, 5121, 5123], rows: count)
            }
            var image: Int?
            var uv: Stream?
            var clampU = false
            var clampV = false
            if let map = pbr?.baseColorTexture {
                let texture = try at(scene.textures, map.index)
                guard let source = texture.source,
                    let coords = primitive.attributes["TEXCOORD_\(map.texCoord ?? 0)"]
                else { throw PetFileError.texture }
                uv = try stream(coords, ["VEC2"], [5126, 5121, 5123], rows: count)
                image = try raster(source)
                if let sampler = texture.sampler {
                    let rule = try at(scene.samplers, sampler)
                    clampU = rule.wrapS == 33071
                    clampV = rule.wrapT == 33071
                }
            }
            let local = simd_float3x3(columns: (world[0].xyz, world[1].xyz, world[2].xyz))
            let determinant = simd_determinant(local)
            guard determinant.isFinite && abs(determinant) > 1e-20 else { throw PetFileError.geometry }
            let normals = local.inverse.transpose
            let base = UInt32(builder.count)
            for i in 0..<count {
                let p = world * SIMD4(positions.vector(i), 1)
                let n = normal.map { normals * $0.vector(i) }
                var weights = [(UInt8, Float)]()
                if let joint, let strength, !joints.isEmpty {
                    for k in 0..<4 {
                        let value = strength.scalar(i, k)
                        guard value.isFinite && value >= 0 && value <= 1.001 else { throw PetFileError.rig }
                        if value <= 0 { continue }
                        let index = Int(joint.uint(i, k))
                        guard joints.indices.contains(index) else { throw PetFileError.rig }
                        guard let bone = joints[index] else {
                            weights.removeAll()
                            break
                        }
                        weights.append((bone, value))
                    }
                }
                let rgb = tint * (color?.vector(i) ?? Vector(repeating: 1))
                guard rgb.x.isFinite, rgb.y.isFinite, rgb.z.isFinite else { throw PetFileError.geometry }
                func srgb(_ c: Float) -> Float {
                    c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - 0.055
                }
                let coords = uv.map { SIMD2($0.scalar(i, 0), $0.scalar(i, 1)) } ?? .zero
                _ = try builder.vertex(
                    p.xyz, n, Vector(srgb(rgb.x), srgb(rgb.y), srgb(rgb.z)), joint: part, weights: weights,
                    uv: coords)
            }
            let indices = try primitive.indices.map { try stream($0, ["SCALAR"], [5121, 5123, 5125]) }
            let length = indices?.rows ?? count
            inputs += length
            guard inputs <= PetMeshSource.indexLimit, length % 3 == 0 else { throw PetFileError.large }
            let first = builder.indices.count
            for i in stride(from: 0, to: length, by: 3) {
                let a = indices?.uint(i) ?? UInt32(i)
                let b = indices?.uint(i + 1) ?? UInt32(i + 1)
                let c = indices?.uint(i + 2) ?? UInt32(i + 2)
                guard max(a, b, c) < count else { throw PetFileError.geometry }
                try builder.triangle(
                    base + a, base + (determinant < 0 ? c : b), base + (determinant < 0 ? b : c))
            }
            if builder.indices.count > first {
                builder.sections.append(
                    .init(
                        first: first, count: builder.indices.count - first, image: image, clampU: clampU,
                        clampV: clampV))
            }
        }
    }

    static func read(_ data: Data) throws -> PetMeshSource {
        try parse(data) { reader in try body(&reader) }
    }
    static func character(_ data: Data) throws -> (body: PetMeshSource, actions: [PetAction]) {
        try parse(data) { reader in
            guard reader.scene.meshes?.isEmpty == false else { throw PetFileError.empty }
            let mesh = try body(&reader)
            return (mesh,try reader.motion())
        }
    }
    static func actions(_ data: Data) throws -> [PetAction] {
        try parse(data) { reader in try reader.motion() }
    }
    private static func parse<T>(_ data: Data, _ consume: (inout Reader) throws -> T) throws -> T {
        try data.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
            func word(_ p: Int) -> Int { Int(raw.loadUnaligned(fromByteOffset: p, as: UInt32.self)) }
            guard raw.count >= 28, word(0) == 0x4654_6c67, word(4) == 2, word(8) == raw.count,
                word(16) == 0x4e4f_534a
            else { throw PetFileError.format }
            let length = word(12)
            let bin = 20 + length
            guard length > 0, length <= min(4_194_304, raw.count - 28), length % 4 == 0,
                word(bin + 4) == 0x004e_4942, word(bin) == raw.count - bin - 8
            else { throw PetFileError.resources }
            let scene = try JSONDecoder().decode(Document.self, from: Data(raw[20..<bin]))
            guard scene.asset.version == "2.0", scene.buffers.count == 1, scene.buffers[0].uri == nil,
                scene.nodes.count <= 4096, scene.images?.contains(where: { $0.uri != nil }) != true,
                scene.extensionsRequired?.isEmpty != false
            else { throw PetFileError.resources }
            let size = scene.buffers[0].byteLength
            guard size > 0, size <= word(bin), word(bin) - size < 4 else { throw PetFileError.geometry }
            var reader = Reader(
                scene: scene, bin: UnsafeRawBufferPointer(rebasing: raw[bin + 8..<bin + 8 + size]))
            return try consume(&reader)
        }
    }

    private static func body(_ reader: inout Reader) throws -> PetMeshSource {
            let scene = reader.scene
            let roots: [Int]
            if let scenes = scene.scenes {
                roots = try at(scenes, scene.scene ?? 0).nodes ?? []
            } else {
                let children = Set(scene.nodes.flatMap { $0.children ?? [] })
                roots = scene.nodes.indices.filter { !children.contains($0) }
            }
            for root in roots { try reader.walk(root, matrix_identity_float4x4) }
            return try reader.builder.finish()
    }
}

extension SIMD4 where Scalar == Float {
    fileprivate var xyz: SIMD3<Float> { SIMD3(x, y, z) }
}
