import AppKit
import CoreText
import ShadowCore

@testable import ShadowMac

/// Offscreen Metal fit review. Supply Assets/Cats and a fresh output folder.
/// Use --quick to check the brush and pencil on Shadow and Biscuit first.
@main @MainActor enum ArtViews {
    static let brush = Int32(SCArtBrush.rawValue)
    static let pencil = Int32(SCArtPencil.rawValue)
    static let tools = [brush, pencil]

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let files = FileManager.default
        let source = URL(fileURLWithPath: CommandLine.arguments[1])
        let out = URL(fileURLWithPath: CommandLine.arguments[2])
        precondition(!files.fileExists(atPath: out.path))
        try files.createDirectory(at: out, withIntermediateDirectories: true)
        let renderer = CatRenderer.shared!
        let tile = renderer.canvas(wide: 352, high: 304)!
        let names = try files.contentsOfDirectory(at: source, includingPropertiesForKeys: nil)
            .filter { $0.pathExtension == "cat" }.map { $0.deletingPathExtension().lastPathComponent }.sorted()
        func pet(_ name: String) -> CatModel {
            CatModel(url: source.appendingPathComponent(name + ".cat"))!
        }
        func render(_ model: CatModel, _ clip: Clip, _ angle: Double, _ tool: Int32, close: Bool) -> CGImage {
            let extent = close ? 421.0 : 188.0
            let phase = clip == .run ? 0.38 : 0.16
            let neutral = model.portrait(clip, phase: phase, yaw: 0, size: extent)
            let turn = angle * .pi / 180 - atan2(-Double(neutral.skin.5.1), Double(neutral.skin.5.5))
            var pose = model.portrait(clip, phase: phase, yaw: turn, size: extent)
            pose.markCount = 0
            let root: CGPoint
            if close {
                let face = pose.projectFacePoint(SIMD4<Float>(0, -1.02, 1.34, 1), minimumFacing: -2)!
                root = CGPoint(x: 176 - face.x, y: 154 + face.y)
            } else {
                root = CGPoint(x: 176 - 0.06 * pose.head.x, y: 236)
            }
            precondition(renderer.draw(model, pose, on: tile, root: root, pixels: 1,
                                       outline: false, artTool: tool))
            return CatRenderer.image(tile)!
        }
        func context(_ width: Int, _ height: Int) -> CGContext {
            let c = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0,
                              space: CGColorSpace(name: CGColorSpace.sRGB)!,
                              bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
            c.setFillColor(CGColor(srgbRed: 0.13, green: 0.11, blue: 0.18, alpha: 1))
            c.fill(CGRect(x: 0, y: 0, width: width, height: height))
            c.interpolationQuality = .high
            return c
        }
        func label(_ s: String, _ x: Int, _ y: Int, _ c: CGContext) {
            let line = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [
                .font: NSFont.systemFont(ofSize: 17, weight: .semibold), .foregroundColor: NSColor.white]))
            c.textPosition = CGPoint(x: x, y: y)
            CTLineDraw(line, c)
        }
        func draw(_ image: CGImage, _ slot: CGRect, _ tool: Int32, _ c: CGContext) {
            c.setFillColor(tool == brush ? CGColor(srgbRed: 1, green: 0.87, blue: 0.66, alpha: 1)
                : CGColor(srgbRed: 0.73, green: 0.87, blue: 0.93, alpha: 1))
            c.fill(slot)
            c.draw(image, in: slot)
        }
        func save(_ c: CGContext, _ name: String) throws {
            try PhotoLens.png(c.makeImage()!)!.write(to: out.appendingPathComponent(name + ".png"))
        }
        // Inspect contact at the mouth on a turn and in motion. The controls on
        // the same model exercise cache reuse across tool and preview changes.
        let cast = ["Shadow", "Biscuit"]
        let angles = [-74.0, -37, 0, 37, 74]
        let poses: [Clip] = [.walk, .sit, .idle, .left, .run]
        for close in [true, false] {
            let c = context(5*354, 4*336)
            for (i, name) in cast.enumerated() {
                let model = pet(name)
                for (j, tool) in tools.enumerated() {
                    let y = (3 - (i * 2 + j)) * 336
                    label(name + (tool == brush ? " · Brush" : " · Pencil"), 12, y + 313, c)
                    for (k, a) in angles.enumerated() {
                        let shot = render(model, poses[k], a, tool, close: close)
                        draw(shot, CGRect(x: k*354, y: y, width: 352, height: 304), tool, c)
                    }
                }
            }
            try save(c, close ? "Grips" : "Turns")
        }
        if CommandLine.arguments.contains("--quick") { return }
        precondition(names.count == 109)
        let batch = 14
        for first in stride(from: 0, to: names.count, by: batch) {
            let count = min(batch, names.count - first)
            let c = context(1180, count*154+36)
            label("Paintbrush", 118, count*154+10, c)
            label("Pencil", 652, count*154+10, c)
            for i in 0..<count {
                autoreleasepool {
                    let model = pet(names[first+i])
                    let y = (count-i-1)*154
                    label(model.name, 8, y+68, c)
                    let original = render(model, .idle, 0, 0, close: true)
                    var earlier = original.dataProvider!.data! as Data
                    for (j, tool) in tools.enumerated() {
                        for (k, a) in [-59.0, 0, 59].enumerated() {
                            let image = render(model, .idle, a, tool, close: true)
                            if a == 0 {
                                let pixels = image.dataProvider!.data! as Data
                                precondition(pixels != earlier, "Missing tool on " + model.name)
                                earlier = pixels
                            }
                            draw(image, CGRect(x: 112+(j*3+k)*178, y: y, width: 176, height: 152), tool, c)
                        }
                    }
                    let clear = render(model, .idle, 0, 0, close: true)
                    precondition((clear.dataProvider!.data! as Data) == (original.dataProvider!.data! as Data),
                                 "Tool persisted on " + model.name)
                }
            }
            try save(c, "Fits-\(first / batch + 1)")
        }
        print("Verified both tools and restoration on \(names.count) pets, three fit angles each, 40 motion views")
    }
}
