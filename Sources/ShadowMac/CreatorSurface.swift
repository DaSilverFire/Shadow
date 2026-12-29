import Foundation
import Metal
import ShadowCore

/// One CPU picking surface per edited shape. The overlay itself only retains
/// its vertex colors. Pose, root, brush and viewport all use screen-down y.
final class CreatorSurface {
    let handle: OpaquePointer
    init?(_ model: CatModel, vertices: MTLBuffer, shape: SIMD4<Float>) {
        guard let surface = Self.withPositions(model, vertices, shape, { points,count in
            sc_paint_make(model.handle,points,count)
        }) else {return nil}
        handle=surface
    }
    static func withPositions<T>(_ model:CatModel,_ vertices:MTLBuffer,_ shape:SIMD4<Float>,
                                 _ use:(UnsafePointer<SCVertex>,Int32)->T) -> T {
        let n = Int(sc_model_mesh(model.handle).vertexCount)
        let v = vertices.contents().assumingMemoryBound(to:SCVertex.self)
        // Apply the older shader-only shape controls to hit testing too.
        if shape.x == 0 && shape.y == 1 && shape.z == 0 {
            return use(UnsafePointer(v),Int32(n))
        }
        func ease(_ lo:Float,_ hi:Float,_ value:Float) -> Float {
            let x = min(1,max(0,(value-lo)/(hi-lo)))
            return x*x*(3-2*x)
        }
        var mesh = Array(UnsafeBufferPointer(start:v,count:n))
        for i in mesh.indices {
            var a = mesh[i]
            let b = a.bones.0
            if (5...16).contains(b) {
                a.position.0 *= shape.y
                if b == 7 || b == 12 {
                    let w = ease(1.84,2.3,a.position.2)*Float(a.weights.0)/255
                    if shape.x == 1 { a.position.2 -= 0.17*w }
                    if shape.x == 2 { a.position.2 += 0.115*w }
                    if shape.x == 3 {
                        a.position.0 += (a.position.0 < 0 ? -0.139 : 0.139)*w
                        a.position.2 -= 0.07*w
                    }
                }
            } else if shape.z > 0 && (31...42).contains(b) {
                let bones = SIMD4<Float>(Float(b),Float(a.bones.1),Float(a.bones.2),Float(a.bones.3))
                let weights = SIMD4<Float>(Float(a.weights.0),Float(a.weights.1),Float(a.weights.2),Float(a.weights.3))
                let arc = (bones*weights).sum()/255 - 31
                let brush = 0.016 + 0.077 * ease(0,4.9,arc) * (1-ease(5.6,11,arc))
                let amount: Float = shape.z == 1 ? -0.027 : shape.z == 2 ? 0.098 * ease(0,5,arc) : brush
                a.position.0 += a.normal.0*amount
                a.position.1 += a.normal.1*amount
                a.position.2 += a.normal.2*amount
            }
            mesh[i] = a
        }
        return mesh.withUnsafeBufferPointer { use($0.baseAddress!,Int32(n)) }
    }
    deinit { sc_paint_free(handle) }
    func pick(_ point:CGPoint,pose:inout SCPortrait) -> SCPaintHit? {
        var hit = SCPaintHit()
        guard sc_paint_pick(handle,&pose,point.x,point.y,&hit) == 1 else {return nil}
        return hit
    }
}

enum CreatorTool: String, CaseIterable, Hashable {
    case paint = "Paint", face = "Face", wear = "Accessories"
    var symbol:String {
        switch self { case .paint: return "paintbrush.pointed.fill"; case .face: return "face.smiling"
        case .wear:return "square.stack.3d.up.fill" }
    }
    var action:String {
        switch self { case .paint: return "Paint markings"; case .face: return "Shape face"
        case .wear:return "Make an accessory" }
    }
}

extension PetFinish {
    func occupied(_ mount:Int) -> Bool {
        switch mount {
        case 1: return wardrobe.hat != .none || piece(.head) != nil || piece(.detail) != nil
        case 2: return wardrobe.glasses != .none || piece(.head) == .toast || piece(.head) == .diver
        case 3: return wear != .none || piece(.neck) != nil
        case 4: return wardrobe.back != .none || piece(.back) != nil
        default: return true
        }
    }
    mutating func clearMount(_ mount:Int) {
        switch mount {
        case 1:
            wardrobe.hat = .none
            if piece(.head) != nil { equip(.head,from:nil) }
            if piece(.detail) != nil { equip(.detail,from:nil) }
        case 2:
            wardrobe.glasses = .none
            if piece(.head) == .toast || piece(.head) == .diver { equip(.head,from:nil) }
        case 3: wear = .none; if piece(.neck) != nil { equip(.neck,from:nil) }
        case 4: wardrobe.back = .none; if piece(.back) != nil { equip(.back,from:nil) }
        default: return
        }
    }
    var visibleCreatorParts:[WearPart] { workshop.parts.filter { !occupied($0.mount) } }
}
