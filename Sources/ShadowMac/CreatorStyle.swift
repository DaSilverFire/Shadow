import Foundation
import ShadowCore

struct FaceSculpt: Codable, Equatable {
    var cheeks = 0, muzzleWidth = 0, muzzleLength = 0, nose = 0
    var eyeSpacing = 0, eyeSize = 0, eyeHeight = 0, earSpread = 0, earTilt = 0

    var valid: Bool {
        [cheeks,muzzleWidth,muzzleLength,nose,eyeSpacing,eyeSize,eyeHeight,earSpread,earTilt]
            .allSatisfy { (-100...100).contains($0) }
    }
    var native: SCCreatorFace {
        guard valid else { return SCCreatorFace() }
        return SCCreatorFace(cheeks: Int32(cheeks), muzzleWidth: Int32(muzzleWidth),
            muzzleLength: Int32(muzzleLength), nose: Int32(nose), eyeSpacing: Int32(eyeSpacing),
            eyeSize: Int32(eyeSize), eyeHeight: Int32(eyeHeight), earSpread: Int32(earSpread), earTilt: Int32(earTilt))
    }
}

struct WearPart: Codable, Equatable {
    var mount: Int, shape: Int, color: UInt32
    var x = 0, y = 0, depth = 0, size = 100, tilt = 0
    var valid: Bool {
        (1...4).contains(mount) && (0...7).contains(shape) && color <= 0xffffff
            && [x,y,depth].allSatisfy { (-100...100).contains($0) }
            && (50...160).contains(size) && (-180...180).contains(tilt)
    }
    var native: SCWearPart {
        SCWearPart(mount:Int32(mount),shape:Int32(shape),color:Int32(color),x:Int32(x),
                   y:Int32(y),depth:Int32(depth),size:Int32(size),tilt:Int32(tilt))
    }
    static let mounts = ["", "Hat", "Glasses", "Collar", "Backpack"]
    static let shapes = ["Base", "Star", "Heart", "Bow", "Disc", "Bead", "Panel", "Band"]
    static let icons = ["square.stack.3d.up.fill", "star.fill", "heart.fill", "gift.fill", "circle.fill",
                        "circle.inset.filled", "rectangle.fill", "capsule.fill"]
    static func make(_ mount: Int, _ shape: Int) -> Self {
        let bases: [UInt32] = [0,0xb54b58,0x3d4569,0x243d69,0x358578]
        let palette: [UInt32] = [bases[mount],0xf8bc39,0xf46978,0xd55263,0x75caba,0xfff1d1,0xc78348,0xf8d491]
        return Self(mount:mount,shape:shape,color:palette[shape])
    }
}

struct FurDab: Codable, Equatable {
    var triangle: Int32
    // Retain the recipe precision until the final conversion for rendering.
    var u, v: Double
    var radius: Double = 0.075, softness: Double = 0.24, opacity: Double = 1, angle: Double = 0
    var color: UInt32 = 0xffe9ba
    var shape = 0, mirror = false, erase = false, layer = 0
    // Swift's Float.pi rounds toward zero. Match the nearest binary32
    // representation used by both renderers, including the slider endpoints.
    static let halfTurn = Double(Float(Double.pi))
    var valid: Bool {
        triangle >= 0 && u >= 0 && v >= 0 && u + v <= 1.00001
            && (0.008...0.45).contains(radius) && (0...1).contains(softness) && (0...1).contains(opacity)
            && abs(angle) <= Self.halfTurn && color <= 0xffffff && (0...3).contains(shape) && (0...3).contains(layer)
    }
    var hit: SCPaintHit {
        get { SCPaintHit(triangle:triangle,u:Float(u),v:Float(v)) }
        set { triangle=newValue.triangle; u=Double(newValue.u); v=Double(newValue.v) }
    }
    var native: SCDab {
        SCDab(hit:hit,radius:Float(radius),softness:Float(softness),opacity:Float(opacity),angle:Float(angle),color:Int32(color),
              shape:Int32(shape),mirror:mirror ? 1:0,erase:erase ? 1:0,layer:Int32(layer))
    }
}

/// An empty edit takes no space in an older v1 file. Paint addresses the
/// triangles of one particular mesh, irrespective of skinning and camera.
struct CreatorStyle: Codable, Equatable {
    var face = FaceSculpt()
    var parts: [WearPart] = []
    var dabs: [FurDab] = []
    var topology: String?
    var expressions: FaceArt?
    var detail: StudioDetail?
    var version:Int { detail == nil ? (expressions == nil ? 2:3) : 4 }
    static let limit = 4096
    enum Key: String, CodingKey { case face, parts, dabs, topology, expressions, detail }
    init() {}
    static func validParts(_ parts: [WearPart]) -> Bool {
        guard parts.count <= 24 && parts.allSatisfy(\.valid) else {return false}
        let bases = parts.filter {$0.shape == 0}.map(\.mount)
        return Set(bases).count == bases.count
    }
    var valid: Bool {
        if let detail, detail.isEmpty || !detail.valid {return false}
        if let expressions, !expressions.valid || expressions == FaceArt() {return false}
        guard face.valid && Self.validParts(parts) && dabs.count <= Self.limit && dabs.allSatisfy(\.valid) else {return false}
        if let topology {
            return !dabs.isEmpty && topology.utf8.count == 16 &&
                topology.utf8.allSatisfy { (48...57).contains($0) || (97...102).contains($0) }
        }
        return dabs.isEmpty
    }
    func fits(_ model: CatModel) -> Bool {
        guard !dabs.isEmpty else {return true}
        let count = sc_model_mesh(model.handle).indexCount / 3
        return topology == model.paintID && dabs.allSatisfy { $0.triangle < count }
    }
    mutating func clearPaint() { dabs = []; topology = nil }

    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy:Key.self)
        face = try c.decodeIfPresent(FaceSculpt.self,forKey:.face) ?? FaceSculpt()
        parts = try c.decodeIfPresent([WearPart].self,forKey:.parts) ?? []
        if c.contains(.detail) {detail=try c.decode(StudioDetail.self,forKey:.detail)}
        expressions = try c.decodeIfPresent(FaceArt.self,forKey:.expressions)
        topology = try c.decodeIfPresent(String.self,forKey:.topology)
        if c.contains(.dabs) {
            var a = try c.nestedUnkeyedContainer(forKey:.dabs)
            guard (a.count ?? 0) <= Self.limit else { throw PetFileError.large }
            while !a.isAtEnd {
                guard dabs.count < Self.limit else { throw PetFileError.large }
                dabs.append(try a.decode(FurDab.self))
            }
        }
        guard valid && self != Self() else { throw PetFileError.profile }
    }
    func encode(to encoder: Encoder) throws {
        guard valid else { throw PetFileError.profile }
        var c = encoder.container(keyedBy:Key.self)
        try c.encodeIfPresent(detail,forKey:.detail)
        try c.encodeIfPresent(expressions,forKey:.expressions)
        if face != FaceSculpt() { try c.encode(face,forKey:.face) }
        if !parts.isEmpty { try c.encode(parts,forKey:.parts) }
        if !dabs.isEmpty { try c.encode(dabs,forKey:.dabs); try c.encode(topology,forKey:.topology) }
    }
}

extension PetFinish {
    var workshop: CreatorStyle {
        get { creator ?? CreatorStyle() }
        set { creator = newValue == CreatorStyle() ? nil : newValue }
    }
    var creatorFaceNative: SCCreatorFace { workshop.face.native }
}
