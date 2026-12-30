import Foundation
import ShadowCore

struct SurfaceDecal: Equatable, Codable {
    var mount: Int
    var shape = 0
    var x = 0, y = 0
    var size = 84
    var color: UInt32 = 0xffcc63
    var valid: Bool {
        (1...4).contains(mount) && (0...3).contains(shape) && (20...160).contains(size) &&
        (-100...100).contains(x) && (-100...100).contains(y) && color <= 0xffffff
    }
    var native: SCDecal {
        guard valid else { return SCDecal() }
        return SCDecal(mount:Int32(mount), shape:Int32(shape), x:Int32(x), y:Int32(y),
                       size:Int32(size), color:Int32(color))
    }
}

// Reject an unknown v4 field rather than silently strip someone else's work.
// Zero is neutral for all numeric controls, but is real black for a swatch.
struct StudioDetail: Equatable, Codable {
    enum Field: String, CaseIterable {
        case eyeL, eyeR, pupil, brow, lash, browColor
        case earL, earR, lengthL, lengthR, tiltL, tiltR
        case fur, earTufts, cheekTufts, mane, hair, furColor, hairColor, bounce

        var tint: Bool { self == .browColor || self == .furColor || self == .hairColor }
        var allowed: ClosedRange<Int> {
            switch self {
            case .eyeL,.eyeR: return 0...5
            case .pupil,.brow,.earL,.earR,.hair: return 0...4
            case .lash,.mane: return 0...3
            case .lengthL,.lengthR,.tiltL,.tiltR: return -100...100
            case .fur,.earTufts,.cheekTufts,.bounce: return 0...100
            case .browColor,.furColor,.hairColor: return 0...0xffffff
            }
        }
    }
    private struct Key: CodingKey {
        var stringValue: String
        var intValue: Int? { nil }
        init(stringValue: String) { self.stringValue=stringValue }
        init?(intValue: Int) { return nil }
    }
    private var controls: [Field:Int] = [:]
    var decals: [SurfaceDecal] = []
    static let limit = Int(SCDecalLimit)
    init() {}
    subscript(_ field:Field) -> Int {
        get { controls[field] ?? (field.tint ? -1:0) }
        set {
            if newValue == (field.tint ? -1:0) {controls.removeValue(forKey:field)}
            else if field.allowed.contains(newValue) {controls[field]=newValue}
        }
    }
    var isEmpty: Bool { controls.isEmpty && decals.isEmpty }
    var valid: Bool { decals.count<=Self.limit && decals.allSatisfy(\.valid) }
    var hasSculpt: Bool { [.earL,.earR,.lengthL,.lengthR,.tiltL,.tiltR,.fur].contains { self[$0] != 0 } }
    var hasLocks: Bool { [.brow,.lash,.earTufts,.cheekTufts,.mane,.hair].contains { self[$0] != 0 } }
    var native: SCStudioDetail {
        func v(_ field: Field) -> Int32 { Int32(self[field]) }
        return SCStudioDetail(eyeL:v(.eyeL),eyeR:v(.eyeR),pupil:v(.pupil),brow:v(.brow),lash:v(.lash),
                              browColor:v(.browColor),earL:v(.earL),earR:v(.earR),lengthL:v(.lengthL),
                              lengthR:v(.lengthR),tiltL:v(.tiltL),tiltR:v(.tiltR),fur:v(.fur),earTufts:v(.earTufts),
                              cheekTufts:v(.cheekTufts),mane:v(.mane),hair:v(.hair),furColor:v(.furColor),
                              hairColor:v(.hairColor),bounce:v(.bounce))
    }
    func sameSculpt(_ other: Self) -> Bool {
        [.earL,.earR,.lengthL,.lengthR,.tiltL,.tiltR,.fur].allSatisfy { self[$0] == other[$0] }
    }
    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        for key in c.allKeys {
            if key.stringValue == "decals" {
                var input=try c.nestedUnkeyedContainer(forKey:key)
                guard (1...Self.limit).contains(input.count ?? 0) else {throw PetFileError.profile}
                while !input.isAtEnd {
                    let d=try input.decode(SurfaceDecal.self)
                    guard d.valid else {throw PetFileError.profile}
                    decals.append(d)
                }
            } else {
                guard let keyName=Field(rawValue:key.stringValue) else {throw PetFileError.profile}
                let value=try c.decode(Int.self,forKey:key)
                guard keyName.allowed.contains(value) else {throw PetFileError.profile}
                self[keyName]=value
            }
        }
        guard !isEmpty && valid else {throw PetFileError.profile}
    }
    func encode(to encoder: Encoder) throws {
        guard !isEmpty && valid else {throw PetFileError.profile}
        var c=encoder.container(keyedBy:Key.self)
        for (key,value) in controls {try c.encode(value, forKey:Key(stringValue:key.rawValue))}
        if !decals.isEmpty {try c.encode(decals,forKey:Key(stringValue:"decals"))}
    }
}

extension PetFinish {
    var coversHair:Bool {
        occupied(1) || visibleCreatorParts.contains {$0.mount==1 && $0.shape==0}
    }
}

extension CreatorStyle {
    var details:StudioDetail {
        get {detail ?? StudioDetail()}
        set {detail = newValue.isEmpty ? nil:newValue}
    }
}

/// Only retain the CPU accessory mesh for the duration of a placement
/// gesture. Unpainted, painted and animated pieces have identical hit regions.
final class AccessorySurface {
    private let handle:OpaquePointer
    private var pose:SCPortrait
    private let width:Double
    private let mount:Int32

    init?(_ pet:CatModel, pose:SCPortrait, mount:Int, width:Double, vertices:UnsafePointer<SCVertex>) {
        let parts=pet.finish.visibleCreatorParts.map(\.native)
        guard parts.contains(where:{$0.mount==mount}) else {return nil}
        var mesh=SCMemeMesh()
        let detail=pet.finish.workshop.details.native
        guard let kit=sc_detail_wear(pet.handle,parts,Int32(parts.count),vertices,
            sc_model_mesh(pet.handle).vertexCount,detail,nil,0,&mesh) else {return nil}
        handle=kit
        self.pose=pose
        self.mount=Int32(mount)
        self.width=width
        sc_detail_pose(pet.handle,detail,&self.pose)
    }
    deinit { sc_wear_free(handle) }
    func hit(_ point:CGPoint)->SCPoint? {
        var result=SCPoint()
        let offset=SCPoint(x:point.x,y:point.y)
        return sc_detail_pick(handle,&pose,width,mount,offset,&result)==1 ? result:nil
    }
}
