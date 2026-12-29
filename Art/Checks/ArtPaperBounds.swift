import AppKit
import simd
import ShadowCore

@testable import ShadowMac

/// Project each tool into the practice pad, including its real frame offset.
/// The body framing square is a guide, not a scissor rectangle.
@main @MainActor enum ArtPaperBounds {
    struct Range {
        var left = 1.0, right = 1.0, top = 1.0, bottom = 1.0
        var name = ""
        var poses = 0
    }
    static func vertices(_ model: CatModel) -> [SIMD4<Float>] {
        let base = sc_model_mesh(model.handle)
        var fitted = Array(UnsafeBufferPointer(start:base.vertices, count:Int(base.vertexCount)))
        if let look = model.design {
            precondition(sc_model_look(model.handle, look.index, -1, &fitted, base.vertexCount) != 0)
        }
        var points = [SIMD4<Float>]()
        for kind in [SCArtBrush,SCArtPencil] {
            var mesh = SCMemeMesh()
            let art = sc_art_make(model.handle, Int32(kind.rawValue), &fitted, base.vertexCount, &mesh)!
            defer { sc_art_free(art) }
            for vertex in UnsafeBufferPointer(start:mesh.vertices, count:Int(mesh.vertexCount)) {
                let (x,y,z) = vertex.position
                // The shader's face width is linear. Its two extremes bound
                // every intermediate setting, including the natural width.
                for width: Float in [0.908,1.105] {
                    points.append(SIMD4(x*width,y,z,1))
                }
            }
        }
        return points
    }

    static func check(_ model: CatModel, _ limits: inout Range) {
        let points = vertices(model)
        for yaw in PracticePaper.angles {
            let frame = StudioPreview.Framing(model, .idle, yaw)
            for i in 0..<48 {
                var (pose, root) = frame.pose(model,.idle,yaw,240,Double(i)/48)
                if let adjustments = model.finish.proportions {
                    sc_shape_head(model.handle,Int32(adjustments.head),Int32(adjustments.ears),&pose)
                }
                let head = pose.skin.5
                let a = SIMD4(head.0,head.1,head.2,head.3)
                let b = SIMD4(head.4,head.5,head.6,head.7)
                let c = SIMD4(head.8,head.9,head.10,head.11)
                let u = a * Float(cos(pose.yaw)) - b * Float(sin(pose.yaw))
                let d = a * Float(sin(pose.yaw)) + b * Float(cos(pose.yaw))
                let v = c * Float(cos(pose.elevation)) + d * Float(sin(pose.elevation))
                var x0 = Float.infinity, x1 = -Float.infinity
                var y0 = Float.infinity, y1 = -Float.infinity
                for point in points {
                    let x = simd_dot(point,u), y = simd_dot(point,v)
                    x0 = min(x0,x)
                    x1 = max(x1,x)
                    y0 = min(y0,y)
                    y1 = max(y1,y)
                }
                // Include a complete outline around both tools.
                let outline = 4.76 * 4.2 / 384 * pose.span
                for size in [CGSize(width:344,height:230),CGSize(width:349,height:300),
                             CGSize(width:449,height:344),CGSize(width:531,height:464)] {
                    let rect = PracticePaper.camera(in:size)
                    let unit = rect.width/240
                    let left = rect.minX+(root.x+Double(x0)*pose.span-outline)*unit
                    let right = size.width-rect.minX-(root.x+Double(x1)*pose.span+outline)*unit
                    let top = rect.minY+(root.y-Double(y1)*pose.span-outline)*unit
                    let bottom = size.height-rect.minY-(root.y-Double(y0)*pose.span+outline)*unit
                    if right/rect.width < limits.right {
                        limits.name = "\(model.name) yaw \(yaw) tick \(i)"
                    }
                    limits.left = min(limits.left,left/rect.width)
                    limits.right = min(limits.right,right/rect.width)
                    limits.top = min(limits.top,top/rect.width)
                    limits.bottom = min(limits.bottom,bottom/rect.width)
                    limits.poses += 1
                }
            }
        }
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let dir = URL(fileURLWithPath: CommandLine.arguments[1])
        let files = try FileManager.default.contentsOfDirectory(at:dir,includingPropertiesForKeys:nil)
            .filter { $0.pathExtension == "cat" }
        var range = Range()
        var count = 0
        for url in files {
            autoreleasepool {
                let original = CatModel(url:url)!
                check(original, &range)
                var large = PetFinish()
                large.bodyShape.head = 100
                check(original.wearing(large), &range)
                count += 1
                for look in PetLook.catalog where look.base == original.name {
                    var finish = PetFinish()
                    finish.selectLook(look)
                    check(original.wearing(finish), &range)
                    count += 1
                }
            }
        }
        print(count,"bodies and looks, two tools, two face widths, seven turns, four paper sizes",range)
        precondition(files.count == 109 && count == files.count + PetLook.catalog.count)
        precondition(range.poses == (count+files.count)*7*48*4)
        precondition(min(range.left,range.right,range.top,range.bottom) > 0.02, "Tool too close to paper edge")
    }
}
