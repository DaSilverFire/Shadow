import Foundation
import ShadowCore
import simd

/// Only declarative data crosses the file boundary. A pet cannot carry scripts,
/// shaders, file resolvers or connections to a model’s original folder.
enum PetFileError: LocalizedError {
    case unreadable, format, version, unsupportedDesign, large, geometry, empty, rig, resources, texture, profile, missing,
        storage, animation, noClips, motionLimit
    var errorDescription: String? {
        switch self {
        case .unreadable: return "Choose a readable file on this Mac."
        case .format: return "Choose a Shadow pet, a binary glTF model (.glb) or a Wavefront model (.obj)."
        case .version: return "This pet uses a newer format. Check for an update to Shadow."
        case .unsupportedDesign: return "This pet design requires a different version of Shadow."
        case .large: return "Use a file under 24 MB, with at most 160,000 vertices and 240,000 triangles."
        case .geometry:
            return "The model has invalid geometry. Check its triangles, coordinates and joint weights."
        case .empty: return "No visible triangles found. Export a solid mesh in its standing pose."
        case .rig: return "This model doesn’t fit the Shadow rig. Try Auto fit or Solid instead."
        case .resources:
            return
                "Export a self-contained GLB with standard triangles and embedded images. Turn off mesh compression."
        case .texture:
            return
                "Use embedded PNG or JPEG base colors, up to 2,048 × 2,048 each. A single atlas works best."
        case .profile:
            return "This pet’s template or saved settings aren’t available. Check the file and try again."
        case .missing: return "The saved model is missing or damaged. Import the original file again."
        case .animation:
            return "Check animation names, key times, controls and ranges. Assign only one clip to each action."
        case .motionLimit:
            return "Use up to 64 animations and 4,096 poses total, with at most 181 poses per animation."
        case .noClips:
            return "No compatible movement found. Choose an animated GLB with named joints or a Shadow pet with saved poses."
        case .storage: return "Shadow couldn’t save this pet. Check free space and try again."
        }
    }
}

struct ModelFit: Codable, Equatable {
    enum Mode: String, Codable, CaseIterable {
        case auto, named, solid
        var title: String {
            switch self {
            case .auto: return "Auto fit"
            case .named: return "Shadow rig"
            case .solid: return "Solid"
            }
        }
        var code: Int32 {
            switch self {
            case .auto: return Int32(SCBindAuto.rawValue)
            case .named: return Int32(SCBindNamed.rawValue)
            case .solid: return Int32(SCBindSolid.rawValue)
            }
        }
    }
    var mode: Mode = .auto
    var turns = 0
    var scale = 1.0
    var zUp = false
    var valid: Bool {
        (0...3).contains(turns) && (0.65...1.25).contains(scale)
            && (mode != .named || (scale == 1 && turns == 0 && !zUp))
    }
}

struct PetMaps: Codable {
    struct Raster: Codable {
        let width, height: Int
        let rgba: Data
    }
    struct Section: Codable {
        let first, count: Int
        let image: Int?
        var clampU = false, clampV = false
    }
    static let budget = 1_572_864
    let images: [Raster]
    let sections: [Section]
    let uv: Data
    func validate(_ vertices: Int, _ indices: Int) throws {
        guard images.count <= 16, sections.count <= 128, uv.count == 8 * vertices else {
            throw PetFileError.texture
        }
        var used = 0
        var through = 0
        for im in images {
            guard (1...1024).contains(im.width), (1...1024).contains(im.height),
                im.rgba.count == im.width * im.height * 4
            else { throw PetFileError.texture }
            used += im.width * im.height
        }
        guard used <= Self.budget else { throw PetFileError.texture }
        for section in sections {
            guard section.first == through, section.count > 0, section.count <= indices - through,
                section.count % 3 == 0, section.image.map(images.indices.contains) ?? true
            else {
                throw PetFileError.texture
            }
            through += section.count
        }
        guard through == indices else { throw PetFileError.texture }
        try uv.withUnsafeBytes { bytes in
            for offset in stride(from: 0, to: bytes.count, by: 4) {
                let n = bytes.loadUnaligned(fromByteOffset: offset, as: Float.self)
                guard n.isFinite, abs(n) <= 100_000 else { throw PetFileError.texture }
            }
        }
    }
}

/// A portable mesh stores 40-byte vertex records in neutral, Z-up bind space.
/// Zero weights mean “fit this point”. Untrusted input never becomes a .cat.
final class PetMeshSource: Codable {
    static let vertexLimit = 160_000, indexLimit = 720_000
    typealias Vector = SIMD3<Float>
    static let names =
        [
            "Root", "Pelvis", "Spine", "Chest", "Neck", "Head", "Jaw",
            "Ear.L", "Eye.L", "Gaze.L", "Swirl.L", "Lid.L",
            "Ear.R", "Eye.R", "Gaze.R", "Swirl.R", "Lid.R",
            "Arm.L", "Forearm.L", "Hand.L", "Arm.R", "Forearm.R", "Hand.R",
            "Thigh.L", "Shin.L", "Hock.L", "Foot.L", "Thigh.R", "Shin.R", "Hock.R", "Foot.R",
        ] + (1...12).map { String(format: "Tail.%02d", $0) }
    private static let ids = Dictionary(
        uniqueKeysWithValues: names.enumerated().map { ($1.lowercased(), UInt8($0)) })
    static func bone(_ name: String?) -> UInt8? {
        guard let name, name.utf8.count <= 256 else { return nil }
        let key = name.lowercased()
        if let index = ids[key] { return index }
        // Head:fur, Head:freckles and Head:whiskers share a single joint.
        return key.firstIndex(of: ":").flatMap { ids[String(key[..<$0])] }
    }
    let vertices: [SCVertex]
    let triangles: [UInt32]
    let named: Bool
    let inBindSpace: Bool
    let maps: PetMaps?

    private enum CodingKeys: String, CodingKey { case vertices, triangles, maps }
    func encode(to encoder: Encoder) throws {
        var box = encoder.container(keyedBy: CodingKeys.self)
        try box.encode(vertices.withUnsafeBytes { Data($0) }, forKey: .vertices)
        try box.encode(triangles.withUnsafeBytes { Data($0) }, forKey: .triangles)
        try box.encodeIfPresent(maps, forKey: .maps)
    }
    required convenience init(from decoder: Decoder) throws {
        let box = try decoder.container(keyedBy: CodingKeys.self)
        let v = try box.decode(Data.self, forKey: .vertices)
        let i = try box.decode(Data.self, forKey: .triangles)
        guard MemoryLayout<SCVertex>.stride == 40, v.count % 40 == 0, i.count % 12 == 0,
            v.count <= 40 * Self.vertexLimit, i.count <= 4 * Self.indexLimit
        else { throw PetFileError.geometry }
        var vertices = [SCVertex](repeating: SCVertex(), count: v.count / 40)
        var indices = [UInt32](repeating: 0, count: i.count / 4)
        _ = vertices.withUnsafeMutableBytes { v.copyBytes(to: $0) }
        _ = indices.withUnsafeMutableBytes { i.copyBytes(to: $0) }
        try self.init(
            vertices: vertices, triangles: indices, maps: box.decodeIfPresent(PetMaps.self, forKey: .maps))
    }

    init(vertices: [SCVertex], triangles: [UInt32], maps: PetMaps? = nil) throws {
        guard vertices.count >= 3, triangles.count >= 3 else { throw PetFileError.empty }
        guard vertices.count <= Self.vertexLimit, triangles.count <= Self.indexLimit else {
            throw PetFileError.large
        }
        var assigned = true
        var bindSpace = true
        for v in vertices {
            let p = v.point
            let n = simd_length_squared(v.direction)
            let sum = Int(v.weights.0) + Int(v.weights.1) + Int(v.weights.2) + Int(v.weights.3)
            guard p.x.isFinite, p.y.isFinite, p.z.isFinite, simd_reduce_max(abs(p)) < 1e8,
                n >= 0.97 && n <= 1.03, (0...65535).contains(v.uv.0), (0...255).contains(v.uv.1),
                max(v.bones.0, v.bones.1, v.bones.2, v.bones.3) < 43,
                sum == 0 || sum == 255
            else { throw PetFileError.geometry }
            if sum == 0 { assigned = false }
            if p.z < -0.125 || p.z > 2.98 || p.x * p.x + p.y * p.y > 2.34 * 2.34 { bindSpace = false }
        }
        guard triangles.count % 3 == 0, triangles.allSatisfy({ $0 < vertices.count }) else {
            throw PetFileError.geometry
        }
        var visible = false
        for i in stride(from: 0, to: triangles.count, by: 3) {
            let a = vertices[Int(triangles[i])].point
            let b = vertices[Int(triangles[i + 1])].point
            let c = vertices[Int(triangles[i + 2])].point
            if simd_length_squared(simd_cross(b - a, c - a)) > 1e-30 {
                visible = true
                break
            }
        }
        guard visible else { throw PetFileError.empty }
        self.vertices = vertices
        self.triangles = triangles
        try maps?.validate(vertices.count, triangles.count)
        self.maps = maps
        self.named = assigned
        self.inBindSpace = assigned && bindSpace
    }

    func bind(to model: CatModel, fit: ModelFit) throws -> PetMesh {
        guard fit.valid else { throw PetFileError.rig }
        var points = vertices
        if fit.zUp {
            for i in points.indices {
                let p = points[i].position
                let n = points[i].normal
                points[i].position = (p.0, p.2, -p.1)
                points[i].normal = (n.0, n.2, -n.1)
            }
        }
        let ok = points.withUnsafeMutableBufferPointer { buffer in
            triangles.withUnsafeBufferPointer { index in
                sc_model_fit(
                    model.handle, buffer.baseAddress, Int32(buffer.count), index.baseAddress,
                    Int32(index.count),
                    fit.mode.code, Int32(fit.turns), fit.scale)
            }
        }
        guard ok != 0 else { throw PetFileError.rig }
        return PetMesh(source: self, fit: fit, vertices: points)
    }
}

final class PetMesh {
    let source: PetMeshSource
    let fit: ModelFit
    let vertices: [SCVertex]
    let tailJoints: Int32
    init(source: PetMeshSource, fit: ModelFit, vertices: [SCVertex]) {
        self.source = source
        self.fit = fit
        self.vertices = vertices
        var tail: UInt8 = 30
        for v in vertices {
            if v.weights.0 > 0 { tail = max(tail, v.bones.0) }
            if v.weights.1 > 0 { tail = max(tail, v.bones.1) }
            if v.weights.2 > 0 { tail = max(tail, v.bones.2) }
            if v.weights.3 > 0 { tail = max(tail, v.bones.3) }
        }
        tailJoints = Int32(tail) - 30
    }
}

extension SCVertex {
    fileprivate var point: SIMD3<Float> { SIMD3(position.0, position.1, position.2) }
    fileprivate var direction: SIMD3<Float> { SIMD3(normal.0, normal.1, normal.2) }
}

/// A single validated builder for both input formats. Keep only referenced
/// vertices, and fill missing normals from area-weighted triangle normals.
struct MeshBuilder {
    typealias Vector = SIMD3<Float>
    private(set) var vertices = [SCVertex]()
    private(set) var indices = [UInt32]()
    private var accum = [Vector]()
    private var authored = [Bool]()
    private var texels = [SIMD2<Float>]()
    var images = [PetMaps.Raster]()
    var sections = [PetMaps.Section]()
    var count: Int { vertices.count }
    var triangles: Int { indices.count / 3 }

    mutating func weld(_ vertex: UInt32, across joints: SIMD4<UInt8>) {
        let used = (0..<4).filter { joints[$0] != .max }
        guard used.count > 1 else { return }
        var bones = SIMD4<UInt8>.zero
        var weights = SIMD4<UInt8>.zero
        for i in used {
            bones[i] = joints[i]
            weights[i] = UInt8(255 / used.count + (i < 255 % used.count ? 1 : 0))
        }
        vertices[Int(vertex)].bones = (bones.x, bones.y, bones.z, bones.w)
        vertices[Int(vertex)].weights = (weights.x, weights.y, weights.z, weights.w)
    }

    mutating func vertex(
        _ p: Vector, _ n: Vector?, _ color: Vector, joint: UInt8? = nil,
        weights: [(UInt8, Float)] = [], uv: SIMD2<Float> = .zero
    ) throws -> UInt32 {
        guard vertices.count < PetMeshSource.vertexLimit else { throw PetFileError.large }
        guard p.x.isFinite, p.y.isFinite, p.z.isFinite, simd_reduce_max(abs(p)) < 1e8,
            color.x.isFinite, color.y.isFinite, color.z.isFinite
        else { throw PetFileError.geometry }
        let rgb = simd_clamp(color, .zero, Vector(repeating: 1)) * 255
        var v = SCVertex()
        v.position = (p.x, -p.z, p.y)
        v.uv = (rgb.x.rounded() * 256 + rgb.y.rounded(), rgb.z.rounded())
        if !weights.isEmpty {
            let ordered = weights.sorted { $0.1 > $1.1 }
            let total = ordered.reduce(0.0 as Float) { $0 + $1.1 }
            guard ordered.count <= 4, total > 0, total.isFinite,
                ordered.allSatisfy({ $0.1.isFinite && $0.1 >= 0 && $0.0 < 43 })
            else { throw PetFileError.rig }
            var indices = SIMD4<UInt8>.zero
            var fractions = SIMD4<UInt8>.zero
            var remain = 255
            for (i, entry) in ordered.enumerated().reversed() {
                indices[i] = entry.0
                let w = i == 0 ? remain : min(remain, Int((entry.1 / total * 255).rounded()))
                fractions[i] = UInt8(w)
                remain -= w
            }
            v.bones = (indices.x, indices.y, indices.z, indices.w)
            v.weights = (fractions.x, fractions.y, fractions.z, fractions.w)
        } else if let joint {
            v.bones.0 = joint
            v.weights.0 = 255
        }
        let length = n.map(simd_length) ?? 0
        let use = length > 1e-10 && length.isFinite
        if use, let n {
            let q = n / length
            v.normal = (q.x, -q.z, q.y)
        }
        authored.append(use)
        texels.append(uv)
        accum.append(.zero)
        vertices.append(v)
        return UInt32(vertices.count - 1)
    }
    mutating func triangle(_ a: UInt32, _ b: UInt32, _ c: UInt32) throws {
        guard indices.count + 3 <= PetMeshSource.indexLimit else { throw PetFileError.large }
        guard max(a, b, c) < vertices.count else { throw PetFileError.geometry }
        let base = vertices[Int(a)].point
        let normal = simd_cross(vertices[Int(b)].point - base, vertices[Int(c)].point - base)
        guard simd_length_squared(normal) > 1e-30 else { return }
        for index in [a, b, c] {
            indices.append(index)
            if !authored[Int(index)] { accum[Int(index)] += normal }
        }
    }
    mutating func finish() throws -> PetMeshSource {
        var lookup = [UInt32](repeating: .max, count: vertices.count)
        var output = [SCVertex]()
        var uv = [SIMD2<Float>]()
        output.reserveCapacity(vertices.count)
        for i in indices.indices {
            let id = Int(indices[i])
            if lookup[id] == .max {
                var v = vertices[id]
                if !authored[id] {
                    let d = simd_length(accum[id])
                    guard d > 1e-13 && d.isFinite else { throw PetFileError.geometry }
                    let n = accum[id] / d
                    v.normal = (n.x, n.y, n.z)
                }
                lookup[id] = UInt32(output.count)
                output.append(v)
                if !images.isEmpty { uv.append(texels[id]) }
            }
            indices[i] = lookup[id]
        }
        let maps =
            images.isEmpty
            ? nil : PetMaps(images: images, sections: sections, uv: uv.withUnsafeBytes { Data($0) })
        return try PetMeshSource(vertices: output, triangles: indices, maps: maps)
    }
}
