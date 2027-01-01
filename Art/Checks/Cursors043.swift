import AppKit
import ShadowCore

@testable import ShadowMac

/// No hardware input, screen capture or global cursor calls. Exercise live layers.
@main @MainActor enum Cursors043 {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let out = URL(fileURLWithPath: CommandLine.arguments[1])
        let suite = "shadow.cursor.check." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let old = Data(#"{"outer":12633298,"diameter":13,"innerPercent":75}"#.utf8)
        store.set(old, forKey: "dotStyle.v1")
        let prefs = Preferences(store: store)
        precondition(prefs.dotStyle.details == CursorDetails() && prefs.dotStyle.diameter == 13)
        let view = PointerDot(frame: CGRect(x: 0, y: 0, width: 740, height: 415))
        let spot = CGPoint(x: 71.25, y: 132.75)
        let root = view.layer!.sublayers!.first!
        let core = root.sublayers!.first!
        let tip = root.sublayers!.last!
        let scale = 2
        let width = CursorShape.allCases.count * 72 * scale
        let height = CursorDetails.Palette.allCases.count * 66 * scale
        let drawing = CGContext(
            data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 4 * width,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        var samples = 0
        for (i, palette) in CursorDetails.Palette.allCases.enumerated() {
            var distinct = Set<Data>()
            for (j, symbol) in CursorShape.allCases.enumerated() {
                var style = DotStyle().shaped(symbol).colored(palette)
                let icon = symbol.image(style, pixels: 128)!
                let bytes = icon.dataProvider!.data! as Data
                precondition(distinct.insert(bytes).inserted)
                // A cursor must be easy to aim. No transparent hotspot at
                // the center and no artwork outside the declared bounds.
                precondition(bytes[(64 * 128 + 64) * 4 + 3] == 255)
                for k in [0, 127, 128 * 127, 128 * 128 - 1] { precondition(bytes[k * 4 + 3] == 0) }
                let x = j * 72 * scale
                let y = height - (i + 1) * 66 * scale
                drawing.setFillColor(
                    (i + j) % 2 == 0
                        ? NSColor(calibratedWhite: 0.14, alpha: 1).cgColor
                        : NSColor(calibratedWhite: 0.97, alpha: 1).cgColor)
                drawing.fill(CGRect(x: x, y: y, width: 72 * scale, height: 66 * scale))
                drawing.draw(
                    icon,
                    in: CGRect(x: x + 6 * scale, y: y + 13 * scale, width: 40 * scale, height: 40 * scale))
                drawing.draw(
                    icon,
                    in: CGRect(x: x + 53 * scale, y: y + 28 * scale, width: 10 * scale, height: 10 * scale))
                for r in [7.0, 9, 13, 18] {
                    style.diameter = r
                    for part in [55.0, 75, 90] {
                        style.innerPercent = part
                        let saved = try JSONDecoder().decode(
                            DotStyle.self, from: try JSONEncoder().encode(style))
                        precondition(saved == style)
                        view.show(at: spot, away: 1.23, style: style)
                        precondition(!root.isHidden && view.hitTest(spot) == nil)
                        if symbol != .circle {
                            precondition(
                                root.position == spot && core.isHidden && !tip.isHidden
                                    && tip.contents != nil)
                        } else {
                            precondition(!core.isHidden && tip.isHidden)
                        }
                        view.show(at: spot, away: 1, style: style, textCursor: .selecting)
                        precondition(
                            !core.isHidden && tip.isHidden && root.position == spot
                                && root.backgroundColor == style.rim)
                        precondition(
                            abs(root.affineTransform().a - style.textScale(selecting: true)) < 0.0001)
                        view.show(at: spot, away: 1, style: style, textCursor: .hidden)
                        precondition(root.isHidden)
                        view.show(at: spot, away: 0, style: style, mark: .arrow(.horizontal))
                        precondition(root.isHidden && view.layer!.sublayers!.last!.position == spot)
                        samples += 1
                    }
                }
            }
        }
        let image = NSBitmapImageRep(cgImage: drawing.makeImage()!)
        try image.representation(using: .png, properties: [:])!.write(to: out)
        var style = DotStyle().shaped(.paw).colored(.bubble)
        style.details.animation = .orbit
        style.details.trail = .prints
        style.details.click = .heart
        prefs.dotStyle = style
        precondition(Preferences(store: store).dotStyle == style)
        let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        for i in 0..<720 {
            let p = CGPoint(x: 256 + 142 * cos(Double(i) * 0.06), y: 180 + 106 * sin(Double(i) * 0.06))
            view.show(at: p, away: 0.4, style: style, clicked: i == 3, time: Double(i) / 120)
            precondition(root.position == p)
        }
        if !reduced {
            let a = view.accents!
            precondition(a.active && a.madeClicks == 1 && a.madeTracks > 20 && a.madeTracks <= 145)
            let count = a.madeTracks
            view.show(at: CGPoint(x: 780, y: 10), away: 0.2, style: style, time: 6.01)
            precondition(a.madeTracks == count)
            view.show(at: spot, away: 0, style: style, textCursor: .hover, clicked: true, time: 6.025)
            precondition(!a.active && a.root.isHidden && a.madeClicks == 1)
            view.show(at: spot, away: 0, style: style, mark: .tool(.busy), clicked: true, time: 6.04)
            precondition(!a.active && a.root.isHidden && a.madeClicks == 1)
            var combinations = 0
            for fx in CursorDetails.Trail.allCases {
                for click in CursorDetails.Click.allCases {
                    for animation in CursorDetails.Motion.allCases {
                        combinations += 1
                        style.details = .init(shape: .star, animation: animation, trail: fx, click: click)
                        let before = a.madeClicks
                        for i in 0..<40 {
                            view.show(
                                at: CGPoint(x: 30 + i * 5, y: 61), away: 1, style: style, clicked: i == 5,
                                time: 7 + Double(i) / 60)
                        }
                        precondition(a.madeClicks == before + (click == .off ? 0 : 1))
                        precondition((a.root.sublayers?.count ?? 0) <= 22)
                    }
                }
            }
            print(
                "One click, \(count) spaced steps in six seconds, \(combinations) motion combinations, bounded layer count"
            )
        } else {
            precondition(view.accents == nil)
        }
        view.show(at: nil, away: 1)
        precondition(view.accents?.active != true)
        view.show(at: spot, away: 1)
        precondition(!core.isHidden && root.backgroundColor == DotStyle().rim)
        print("Checked \(samples) shape, size, ink and hotspot samples. Reduce Motion \(reduced)")
    }
}
