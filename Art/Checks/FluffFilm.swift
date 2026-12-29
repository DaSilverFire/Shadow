import AppKit
import CoreText
import ShadowCore

@testable import ShadowMac

/// Pass Assets/Cats. Pipe stdout to FFmpeg as 1280x720 BGRA at 60 fps.
/// --proof PATH.png renders a contact sheet instead of streaming video.
/// Example with the compiled tool in the current directory
/// ./FluffFilm Assets/Cats | ffmpeg -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 60 \
///   -i pipe:0 -an -c:v libx264 -crf 15 -vf 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p' \
///   -color_primaries bt709 -color_trc bt709 -colorspace bt709 -movflags +faststart Fluff.mp4
@main @MainActor enum FluffFilm {
    struct Scene {
        let name: String, gait: Clip, loops: Int, paper: Int, wash: Int
    }
    static let cast = [
        Scene(name: "Shadow", gait: .walk, loops: 6, paper: 0xffcd71, wash: 0xffefd1),
        Scene(name: "Mango", gait: .run, loops: 8, paper: 0x98d3e0, wash: 0xe0f5ed),
        Scene(name: "Ember", gait: .walk, loops: 6, paper: 0xaed8bc, wash: 0xf7f3cc),
        Scene(name: "Lumi", gait: .walk, loops: 5, paper: 0xf2b8b2, wash: 0xffebce),
    ]
    static let count = 270
    static let width = 1280, height = 720
    static let artWidth = 768, artHeight = 640
    static let space = CGColorSpace(name: CGColorSpace.sRGB)!
    static let rect = CGRect(x: 0, y: 0, width: width, height: height)
    static func canvas(_ w: Int, _ h: Int) -> CGContext {
        let format = CGBitmapInfo.byteOrder32Little.rawValue | CGImageAlphaInfo.premultipliedFirst.rawValue
        let ctx = CGContext(
            data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 4 * w, space: space,
            bitmapInfo: format)!
        ctx.interpolationQuality = .high
        return ctx
    }
    static func color(_ hue: Int, _ alpha: Double = 1) -> CGColor {
        CGColor(
            srgbRed: Double(hue >> 16 & 255) / 255, green: Double(hue >> 8 & 255) / 255,
            blue: Double(hue & 255) / 255, alpha: alpha)
    }
    static func pill(_ ctx: CGContext, _ rect: CGRect, _ ink: CGColor) {
        ctx.addPath(
            CGPath(
                roundedRect: rect, cornerWidth: rect.height / 2, cornerHeight: rect.height / 2,
                transform: nil))
        ctx.setFillColor(ink)
        ctx.fillPath()
    }
    static func label(_ ctx: CGContext, _ text: String, x: Double, y: Double, size: Double, ink: Int) {
        let font = NSFont.systemFont(ofSize: size, weight: .bold)
        let rounded = NSFont(
            descriptor: font.fontDescriptor.withDesign(.rounded) ?? font.fontDescriptor, size: size)!
        let line = CTLineCreateWithAttributedString(
            NSAttributedString(
                string: text,
                attributes: [
                    .font: rounded, .foregroundColor: NSColor(cgColor: color(ink))!,
                ]))
        let length = CTLineGetTypographicBounds(line, nil, nil, nil)
        ctx.textMatrix = .identity
        ctx.textPosition = CGPoint(x: x - length / 2, y: y - size * 0.34)
        CTLineDraw(line, ctx)
    }

    /// Each pair shares one background, one light and the same neutral ground.
    /// The chapter rail identifies the walking pet even at phone size.
    static func stage(_ index: Int) -> CGImage {
        let c = canvas(width, height)
        let scene = cast[index]
        let ink = 0x2e2132
        let gradient = CGGradient(
            colorsSpace: space, colors: [color(scene.paper), color(scene.wash)] as CFArray,
            locations: [0, 1])!
        c.drawLinearGradient(
            gradient, start: CGPoint(x: 0, y: height), end: CGPoint(x: 0, y: 70),
            options: [.drawsAfterEndLocation])
        let light = CGGradient(
            colorsSpace: space, colors: [color(0xfffdf3, 0.38), color(0xfffdf3, 0)] as CFArray,
            locations: [0, 1])!
        for j in 0...1 {
            let x = 320.0 + Double(j) * 640
            let center = CGPoint(x: x, y: 384)
            c.drawRadialGradient(
                light, startCenter: center, startRadius: 0, endCenter: center, endRadius: 374, options: [])
            let rug = CGRect(x: x - 260, y: 137, width: 520, height: 154)
            c.setFillColor(color(ink, 0.057))
            c.fillEllipse(in: rug.offsetBy(dx: 0, dy: -5))
            c.setFillColor(color(0xfffcf4, 0.62))
            c.fillEllipse(in: rug)
            c.saveGState()
            c.setLineWidth(2)
            c.setLineDash(phase: 0, lengths: [6, 7])
            c.setStrokeColor(color(ink, 0.14))
            c.strokeEllipse(in: rug.insetBy(dx: 12, dy: 7))
            c.restoreGState()
            let badge = CGRect(x: x - 119, y: 622, width: 238, height: 68)
            pill(c, badge.offsetBy(dx: 0, dy: -4), color(ink, 0.09))
            pill(c, badge, color(0xfff9eb))
            label(c, j == 0 ? "0% fluff" : "100% fluff", x: x, y: 657, size: 38, ink: ink)
        }
        c.setFillColor(color(ink, 0.12))
        c.fill(CGRect(x: 639, y: 162, width: 2, height: 407))
        c.setFillColor(color(0x251f2e))
        c.fill(CGRect(x: 0, y: 0, width: width, height: 94))
        for (i, entry) in cast.enumerated() {
            let x = Double(i) * 220 + 310
            if i == index { pill(c, CGRect(x: x - 96, y: 22, width: 192, height: 54), color(scene.paper)) }
            label(c, entry.name, x: x, y: 49, size: 30, ink: i == index ? ink : 0xc9c1d0)
        }
        return c.makeImage()!
    }

    /// Track the opaque coat rather than the soft, fading floor shadow.
    struct Bounds {
        var x0 = Int.max, y0 = Int.max, x1 = Int.min, y1 = Int.min
        mutating func include(_ image: CGImage) {
            let data = image.dataProvider!.data!
            let bytes = CFDataGetBytePtr(data)!
            for y in 0..<image.height {
                let row = bytes + y * image.bytesPerRow
                for x in 0..<image.width where row[x * 4 + 3] > 42 {
                    x0 = min(x0, x)
                    x1 = max(x1, x)
                    y0 = min(y0, y)
                    y1 = max(y1, y)
                }
            }
        }
        func clearance(_ w: Int, _ h: Int) -> Int {
            min(x0, y0, w - x1 - 1, h - y1 - 1)
        }
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source = URL(fileURLWithPath: CommandLine.arguments[1])
        let proof = CommandLine.arguments.firstIndex(of: "--proof").map {
            URL(fileURLWithPath: CommandLine.arguments[$0 + 1])
        }
        let selected = [15, 84, 136, 203, 254]
        let sheet = canvas(320 * selected.count, 180 * cast.count)
        let renderer = CatRenderer.shared!
        let measure = renderer.canvas(wide: 384, high: 320)!
        let tile = renderer.canvas(wide: artWidth, high: artHeight)!
        let c = canvas(width, height)
        let cards = cast.indices.map(stage)
        var written = 0
        for (n, scene) in cast.enumerated() {
            let base = CatModel(url: source.appendingPathComponent(scene.name + ".cat"))!
            var finish = PetFinish()
            finish.styling.fluff = 100
            let pair = [base, base.wearing(finish)]
            func movement(_ frame: Int, _ extent: Double) -> SCPortrait {
                let time = Double(frame) / Double(count)
                let turn = 0.5 - 0.5 * cos(.pi * min(1, max(0, (time - 0.061) / 0.878)))
                let yaw = (n % 2 == 0 ? -1.0 : 1.0) * (1.18 + (2 * Double.pi - 2 * 1.18) * turn)
                let phase = (Double(scene.loops) * time + 0.111).truncatingRemainder(dividingBy: 1)
                var pose = base.portrait(scene.gait, phase: phase, yaw: yaw, size: extent)
                pose.markCount = 0
                return pose
            }
            // Fit once over the entire orbit. No frame-to-frame zoom or
            // reframing when the tail crosses behind the body.
            var bounds = Bounds()
            let probe = CGPoint(x: 192, y: 242)
            for k in stride(from: 0, to: count, by: 7) {
                autoreleasepool {
                    let pose = movement(k, 160)
                    for player in pair {
                        precondition(
                            renderer.draw(player, pose, on: measure, root: probe, pixels: 1, outline: false)
                        )
                        bounds.include(CatRenderer.image(measure)!)
                    }
                }
            }
            precondition(bounds.clearance(384, 320) > 1)
            let root = CGPoint(x: 384, y: 494)
            let scale = min(
                340 / max(probe.x - Double(bounds.x0), Double(bounds.x1) - probe.x),
                453 / (probe.y - Double(bounds.y0)), 110 / max(1, Double(bounds.y1) - probe.y))
            var coverage = Bounds()
            for k in 0..<count {
                if proof != nil && !selected.contains(k) { continue }
                autoreleasepool {
                    // Cross the background at the end of a full stride. Dip
                    // only the performers, keeping the stage and labels lit.
                    let transition = 14.0
                    let enter = n == 0 ? 1 : min(1, Double(k) / transition)
                    let leave = n == cast.count - 1 ? 1 : min(1, Double(count - k) / transition)
                    let mix = 0.5 - 0.5 * cos(.pi * min(enter, leave))
                    c.draw(cards[n], in: rect)
                    if mix < 1 {
                        c.saveGState()
                        c.setAlpha((1 - mix) * 0.5)
                        c.draw(cards[n + (enter < 1 ? -1 : 1)], in: rect)
                        c.restoreGState()
                    }
                    let pose = movement(k, 160 * scale)
                    c.saveGState()
                    c.setAlpha(mix)
                    for (j, player) in pair.enumerated() {
                        precondition(
                            renderer.draw(player, pose, on: tile, root: root, pixels: 1, outline: false))
                        let image = CatRenderer.image(tile)!
                        coverage.include(image)
                        c.draw(image, in: CGRect(x: 13 + 640 * j, y: 105, width: 614, height: 512))
                    }
                    c.restoreGState()
                    let progress = (Double(n) + Double(k + 1) / Double(count)) / Double(cast.count)
                    c.setFillColor(color(0xffd267))
                    c.fill(CGRect(x: 0, y: 0, width: Double(width) * progress, height: 5))
                    if proof != nil, let col = selected.firstIndex(of: k) {
                        sheet.draw(
                            c.makeImage()!,
                            in: CGRect(x: 320 * col, y: 180 * (cast.count - 1 - n), width: 320, height: 180)
                        )
                    } else {
                        let data = Data(bytesNoCopy: c.data!, count: width * height * 4, deallocator: .none)
                        FileHandle.standardOutput.write(data)
                    }
                    written += 1
                }
            }
            let gap = coverage.clearance(artWidth, artHeight)
            let report = "\(scene.name) · \(written) frames · \(coverage) · \(gap) px clear\n"
            FileHandle.standardError.write(Data(report.utf8))
            precondition(gap >= 12)
        }
        if let proof {
            try PhotoLens.png(sheet.makeImage()!)!.write(to: proof, options: .withoutOverwriting)
        }
    }
}
