import AppKit
import ShadowCore
@testable import ShadowMac

/// Hold the head and camera still, then isolate the pixels produced by the
/// animated mouth. Run against the real Metal pipeline and every fitted coat.
@MainActor enum MouthChecks {
    static func check(_ files: [URL]) {
        let renderer = CatRenderer.shared!
        let side = 160
        let canvas = renderer.canvas(wide: side, high: side)!
        var count = 0
        func checkPet(_ pet: CatModel) {
            let name = pet.design?.title ?? pet.name
            let lip = DreamLip(pet)!
            count += 1
            var headings = [-1.0, -0.55, 0, 0.55, 1.0, Double.pi]
            if pet.isDog { headings += [-1.5, 1.5] }
            for yaw in headings {
                var p = pet.portrait(.meow, phase: 0.54, yaw: yaw, size: 640)
                p.markCount = 0
                let center = pet.isDog ? p.projectFacePoint(lip.rest, minimumFacing: -2)!
                    : lip.position(p) ?? CGPoint(x: p.head.x, y: -p.head.y)
                let root = CGPoint(x: Double(side / 2) - center.x, y: Double(side / 2) + center.y)
                func draw() -> [UInt32] {
                    precondition(renderer.draw(pet, p, on: canvas, root: root, pixels: 1, outline: false))
                    let image = CatRenderer.image(canvas)!
                    let bytes = image.dataProvider!.data! as Data
                    let stride = image.bytesPerRow / 4
                    return bytes.withUnsafeBytes { raw in
                        let pixels = raw.bindMemory(to: UInt32.self)
                        if stride == side { return Array(pixels) }
                        return (0..<side).flatMap { pixels[$0 * stride..<$0 * stride + side] }
                    }
                }

                p.face = SCFace()
                let plain = draw()
                if yaw == 0 {
                    // Moving the old inserts away must have no effect, even
                    // on a pose in which they used to poke through the chin.
                    let jaw = p.skin.6
                    p.skin.6.3 += 2
                    precondition(draw() == plain, "\(name) still draws a second mouth")
                    p.skin.6 = jaw
                }
                p.face.joy = 1
                if pet.isDog {
                    // The lower jaw and tongue really come out past the
                    // profile. Measure their coverage separately from the fur.
                    let label = "\(name), turn \(yaw)"
                    p.face.jaw = 0.82
                    let pant = draw()
                    p.face.articulation = 1
                    let bark = draw()
                    func tongue(_ frame: [UInt32]) -> Set<Int> {
                        Set(frame.indices.filter { i in
                            let v = frame[i]
                            let r = Int((v >> 16) & 255), g = Int((v >> 8) & 255), b = Int(v & 255)
                            return v != plain[i] && r > 164 && r - g > 51 && b > g + 2 && b > 57
                        })
                    }
                    if yaw == .pi {
                        // Hidden triangles can change subpixel interpolation
                        // along the visible coat's MSAA edges. No change in
                        // coverage, no visible tongue and under one full
                        // channel's worth of total variation in the crop.
                        for frame in [pant, bark] {
                            var total = 0
                            for i in frame.indices where frame[i] != plain[i] {
                                precondition(frame[i] >> 24 == plain[i] >> 24, "Rear outline, \(label)")
                                for shift in [0, 8, 16] {
                                    let a = Int((frame[i] >> shift) & 255)
                                    let b = Int((plain[i] >> shift) & 255)
                                    total += abs(a - b)
                                }
                            }
                            precondition(tongue(frame).isEmpty && total < 255, "Rear leak, \(label)")
                        }
                        continue
                    }
                    let pink = tongue(pant)
                    precondition(pink.count > 28 && pink.count > tongue(bark).count,
                                 "Tongue should drop in a pant and retract on a bark, \(label)")
                    if abs(yaw) == 1.5 {
                        let outside = pink.filter { plain[$0] >> 24 < 12 }
                        precondition(outside.count > 8, "Tongue never crosses lip, \(label)")
                    }
                    continue
                }
                for jaw: Float in [0, 1] {
                    p.face.jaw = jaw
                    let frame = draw()
                    let label = "\(name), turn \(yaw), jaw \(jaw)"
                    if yaw == .pi {
                        precondition(frame == plain, "Ink on the back of the head, \(label)")
                        continue
                    }
                    var mark = Set<Int>()
                    var pink = 0
                    for i in frame.indices where frame[i] != plain[i] {
                        let a = frame[i], b = plain[i]
                        precondition(a >> 24 == b >> 24, "Mouth outside the silhouette, \(label)")
                        func channel(_ value: UInt32, _ shift: Int) -> Int { Int((value >> shift) & 255) }
                        let red = channel(a, 16), green = channel(a, 8), blue = channel(a, 0)
                        let difference = abs(red - channel(b, 16)) + abs(green - channel(b, 8))
                            + abs(blue - channel(b, 0))
                        if difference < 12 { continue }
                        mark.insert(i)
                        if red > 213 && red - green > 65 && blue > green { pink += 1 }
                    }
                    precondition(mark.count > 30, "Hidden expression, \(label)")
                    if yaw == 0 && jaw == 1 { precondition(pink > 8, "Hidden tongue, \(label)") }

                    // Ignore isolated antialiasing flecks along a sloped edge.
                    var largest = 0
                    let total = mark.count
                    while let seed = mark.popFirst() {
                        var stack = [seed], size = 0
                        while let next = stack.popLast() {
                            size += 1
                            for dy in -1...1 {
                                for dx in -1...1 {
                                    let i = next + dy * side + dx
                                    if mark.remove(i) != nil { stack.append(i) }
                                }
                            }
                        }
                        largest = max(largest, size)
                    }
                    precondition(total - largest <= 3, "Detached mouth parts, \(label)")
                }
            }
        }
        for url in files {
            autoreleasepool {
                let base = CatModel(url: url)!
                checkPet(base)
                for look in PetLook.catalog where look.base == base.name {
                    var finish = PetFinish()
                    finish.selectLook(look)
                    checkPet(base.wearing(finish))
                }
            }
        }
        print("Connected smiles, tongue containment, side views and rear occlusion checked on \(count) designs")
    }
}
