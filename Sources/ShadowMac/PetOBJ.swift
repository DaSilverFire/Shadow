import Foundation
import simd

/// Standalone Wavefront OBJ. Never chase an mtllib, texture path, URL or shell
/// directive. Accept both signed indices and hard edges from separate normals.
enum PetOBJ {
    private typealias Vector = SIMD3<Float>
    private struct Key: Hashable {
        let vertex: Int
        let normal: Int?
        let joint: UInt8?
        let pigment: UInt32
    }

    static func read(_ data: Data) throws -> PetMeshSource {
        guard let source = String(data: data, encoding: .utf8) else { throw PetFileError.format }
        var points = [(Vector, Vector?)]()
        var normals = [Vector]()
        var owners = [SIMD4<UInt8>]()
        var output = MeshBuilder()
        var stored = [Key: UInt32]()
        var object: UInt8?
        var group: UInt8?
        var pigment: UInt32 = 0xd3a273
        var error: Error?
        func index(_ token: Substring, count: Int) throws -> Int {
            guard let value = Int(token), value != 0, value >= -count, value <= count else {
                throw PetFileError.geometry
            }
            return value > 0 ? value - 1 : count + value
        }
        func vector(_ fields: [Substring], _ i: Int) throws -> Vector {
            guard fields.count >= i + 3, let x = Float(fields[i]), let y = Float(fields[i + 1]),
                let z = Float(fields[i + 2]), x.isFinite, y.isFinite, z.isFinite
            else { throw PetFileError.geometry }
            return Vector(x, y, z)
        }
        source.enumerateLines { line, stop in
            do {
                guard line.utf8.count <= 65_536 else { throw PetFileError.large }
                let fields = line.prefix(while: { $0 != "#" }).split(whereSeparator: \.isWhitespace)
                guard let command = fields.first else { return }
                switch command {
                case "v":
                    guard points.count < PetMeshSource.vertexLimit else { throw PetFileError.large }
                    let p = try vector(fields, 1)
                    var rgb: Vector?
                    if fields.count >= 7 {
                        let v = try vector(fields, 4)
                        rgb = simd_reduce_max(v) > 1 ? v / 255 : v
                    }
                    points.append((p, rgb))
                    owners.append(SIMD4(repeating: .max))
                case "vn":
                    guard normals.count < PetMeshSource.indexLimit else { throw PetFileError.large }
                    normals.append(try vector(fields, 1))
                case "o":
                    object = fields.count > 1 ? PetMeshSource.bone(String(fields[1])) : nil
                    group = nil
                case "g":
                    group = fields.count > 1 ? PetMeshSource.bone(String(fields[1])) : nil
                case "usemtl":
                    // A six-digit swatch (or Paint_FFBB33) is a portable fallback
                    // for an OBJ without vertex colors.
                    let key = fields.dropFirst().first?.split(separator: "_").last ?? ""
                    pigment = key.count == 6 ? UInt32(key, radix: 16) ?? 0xd3a273 : 0xd3a273
                case "f":
                    guard fields.count >= 4 && fields.count <= 4097 else { throw PetFileError.geometry }
                    var first: UInt32 = 0
                    var prev: UInt32 = 0
                    for (i, field) in fields.dropFirst().enumerated() {
                        let tokens = field.split(separator: "/", omittingEmptySubsequences: false)
                        guard (1...3).contains(tokens.count) else { throw PetFileError.geometry }
                        let id = try index(tokens[0], count: points.count)
                        let n =
                            tokens.count == 3 && !tokens[2].isEmpty
                            ? try index(tokens[2], count: normals.count) : nil
                        let key = Key(vertex: id, normal: n, joint: group ?? object, pigment: pigment)
                        if let j = key.joint {
                            for k in 0..<4 {
                                if owners[id][k] == j { break }
                                if owners[id][k] == .max {
                                    owners[id][k] = j
                                    break
                                }
                            }
                        }
                        let current: UInt32
                        if let old = stored[key] {
                            current = old
                        } else {
                            let color =
                                points[id].1 ?? Vector(
                                    Float(pigment >> 16), Float(pigment >> 8 & 255), Float(pigment & 255))
                                / 255
                            current = try output.vertex(
                                points[id].0, n.map { normals[$0] }, color, joint: key.joint)
                            stored[key] = current
                        }
                        if i == 0 { first = current }
                        if i > 1 { try output.triangle(first, prev, current) }
                        prev = current
                    }
                default: break
                }
            } catch let failure {
                error = failure
                stop = true
            }
        }
        if let error { throw error }
        // Faces on either side of a named group boundary must use identical
        // bone weights, even when OBJ splits a hard normal at the seam.
        for (key, i) in stored where key.joint != nil { output.weld(i, across: owners[key.vertex]) }
        return try output.finish()
    }
}
