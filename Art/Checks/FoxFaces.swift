import AppKit
import CoreText
import ShadowCore

@testable import ShadowMac

/// Run with Assets/Cats and a fresh output PNG path. This draws only into
/// an offscreen canvas and checks close-ups as well as normal cursor sizes.
/// Compare the jaw at its actual phase with the same head pose held closed.
/// This excludes flashes in eye glints, camera or cheek positions from the test.
@main @MainActor enum FoxFaces {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source = URL(fileURLWithPath: CommandLine.arguments[1])
        let output = URL(fileURLWithPath: CommandLine.arguments[2])
        let renderer = CatRenderer.shared!
        let samples: [(Clip, Double, String)] = [
            (.idle, 0, "Rest"), (.idle, 0.626, "Scent"),
            (.purr, 0.315, "Nuzzle"), (.meow, 0.262, "Yip"), (.meow, 0.407, "Pause"),
            (.meow, 0.519, "Reply"),
        ]
        let angles = [0.0, 0.77, -1.36, Double.pi]
        let side = 174
        let frame = side + 2
        let tile = renderer.canvas(wide: side, high: side)!
        let all = try FileManager.default.contentsOfDirectory(
            at: source, includingPropertiesForKeys: nil
        )
        .filter { $0.pathExtension == "cat" }.map { CatModel.name($0) }
        .filter { CatModel.family(named: $0) == .fox }.sorted()
        let first = ["Ember", "Dune"]
        precondition(first.allSatisfy(all.contains))
        let pets = first + all.filter { !first.contains($0) }
        let height = frame * 6 + 38
        let c = CGContext(
            data: nil, width: samples.count * frame, height: height, bitsPerComponent: 8, bytesPerRow: 0,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
        c.setFillColor(CGColor(srgbRed: 0.16, green: 0.13, blue: 0.18, alpha: 1))
        c.fill(CGRect(x: 0, y: 0, width: samples.count * frame, height: height))
        for (col, (_, _, label)) in samples.enumerated() {
            let f = NSFont.systemFont(ofSize: 16, weight: .bold)
            c.textPosition = CGPoint(x: col * frame + 10, y: height - 25)
            CTLineDraw(
                CTLineCreateWithAttributedString(
                    NSAttributedString(
                        string: label, attributes: [.font: f, .foregroundColor: NSColor.white])), c)
        }
        var total = 0
        for (row, name) in pets.enumerated() {
            let model = CatModel(url: source.appendingPathComponent(name + ".cat"))!
            precondition(model.family == .fox)
            let lip = DreamLip(model)!.rest
            for size in [384.0, 96.0] {
                for (index, angle) in angles.enumerated() {
                    var counts = [Int]()
                    for (col, (clip, phase, _)) in samples.enumerated() {
                        autoreleasepool {
                            let still = model.portrait(clip, phase: phase, yaw: 0, size: size)
                            let yaw = angle + atan2(Double(still.skin.5.1), Double(still.skin.5.5))
                            var pose = model.portrait(clip, phase: phase, yaw: yaw, size: size)
                            pose.markCount = 0
                            let point = pose.projectFacePoint(lip, minimumFacing: -2)!
                            let root = CGPoint(x: Double(side / 2) - point.x, y: Double(side / 2) + point.y)
                            func draw(_ pose: SCPortrait) -> CGImage {
                                precondition(
                                    renderer.draw(
                                        model, pose, on: tile, root: root, pixels: 1, outline: false))
                                return CatRenderer.image(tile)!
                            }
                            let moving = draw(pose)
                            if size == 384 && row < 2 && index < 3 {
                                let rect = CGRect(
                                    x: col * frame + 1, y: (5 - (row * 3 + index)) * frame + 1, width: side,
                                    height: side)
                                c.setFillColor(
                                    row == 0
                                        ? CGColor(srgbRed: 1, green: 0.85, blue: 0.61, alpha: 1)
                                        : CGColor(srgbRed: 0.74, green: 0.87, blue: 0.91, alpha: 1))
                                c.fill(rect)
                                c.draw(moving, in: rect)
                            }
                            pose.face.jaw = 0
                            let neutral = draw(pose)
                            let actual = moving.dataProvider!.data! as Data
                            let base = neutral.dataProvider!.data! as Data
                            var changed = 0
                            actual.withUnsafeBytes { actualBytes in
                                base.withUnsafeBytes { baseBytes in
                                    let a = actualBytes.bindMemory(to: UInt8.self)
                                    let b = baseBytes.bindMemory(to: UInt8.self)
                                    for y in 0..<side {
                                        for x in 0..<side {
                                            let off = y * moving.bytesPerRow + x * 4
                                            if abs(Int(a[off]) - Int(b[off]))
                                                + abs(Int(a[off + 1]) - Int(b[off + 1]))
                                                + abs(Int(a[off + 2]) - Int(b[off + 2])) >= 36
                                            {
                                                changed += 1
                                            }
                                        }
                                    }
                                }
                            }
                            counts.append(changed)
                            total += 2
                        }
                    }
                    // Avoid bitwise MSAA comparisons. Count only pixels with an
                    // aggregate color difference of at least 36 channel steps.
                    let note = "\(name) yaw \(angle) size \(size) changed pixels \(counts)"
                    if angle == Double.pi {
                        precondition(counts.allSatisfy { $0 <= 1 }, "Rear jaw leak, " + note)
                    } else {
                        let threshold = size == 384 ? 80 : 5
                        precondition(counts[0] <= 1 && counts[4] <= 1, "Rest or pause, " + note)
                        precondition(
                            [1, 2, 3, 5].allSatisfy { counts[$0] >= threshold }, "No jaw movement, " + note)
                    }
                    print(note)
                }
            }
        }
        try PhotoLens.png(c.makeImage()!)!.write(to: output, options: .withoutOverwriting)
        print(total, "Metal frames for", pets.count, "foxes")
    }
}
