import AppKit
import ShadowCore

@testable import ShadowMac

// Paint the project page with the same skeletons, renderer and type as the app.
// Coordinates in each panel run from the upper left to the lower right.
@MainActor func panel(_ width: Double, _ height: Double, at scale: Double = 1) -> Board {
    let board = Board(Int(width * scale), Int(height * scale))
    board.c.scaleBy(x: 1920 / width, y: 1080 / height)
    return board
}

extension Board {
    fileprivate func cloud(_ x: Double, _ y: Double, _ r: Double, _ hue: Hex, _ strength: Double) {
        let g = CGGradient(
            colorsSpace: Self.srgb, colors: [color(hue, strength), color(hue, 0)] as CFArray,
            locations: nil)!
        c.drawRadialGradient(
            g, startCenter: point(x, y), startRadius: 0, endCenter: point(x, y),
            endRadius: r, options: [])
    }

    fileprivate func roof(
        _ x: Double, _ y: Double, _ w: Double, _ h: Double,
        _ tint: Hex, _ window: Bool, _ chimney: Bool
    ) {
        c.setFillColor(color(tint))
        c.move(to: point(x, y + h))
        for p in [point(x, y), point(x + w * 0.5, y - w * 0.32), point(x + w, y), point(x + w, y + h)] {
            c.addLine(to: p)
        }
        c.closePath()
        c.fillPath()
        if chimney {
            box(CGRect(x: x + w * 0.69, y: y - w * 0.34, width: w * 0.13, height: w * 0.37), 2, tint)
        }
        if window {
            for i in 0..<2 {
                box(
                    CGRect(
                        x: x + w * (0.38 + 0.134 * Double(i)), y: y + 1, width: w * 0.094, height: w * 0.137
                    ), 1.3, 0xffc081, 0.82)
            }
        }
    }
}

@MainActor private final class Cover {
    let players: Players
    let small: Bool
    let width: Double
    let height: Double
    let x: Double
    let ground: Double
    let still: CGImage

    init(_ cast: Players, compact: Bool) {
        players = cast
        small = compact
        width = compact ? 866 : 1440
        height = compact ? 488 : 500
        x = compact ? 650 : 1094
        ground = compact ? 407 : 416
        let canvas = panel(width, height)
        Self.paintSky(canvas, width, height, x, ground, compact)
        still = canvas.c.makeImage()!
    }

    private static func paintSky(
        _ b: Board, _ w: Double, _ h: Double, _ x: Double,
        _ base: Double, _ compact: Bool
    ) {
        let ctx = b.c
        b.gradient(0x251d4a, 0x564681, point(0, 18), point(30, h))
        let moonY = compact ? 247.0 : 237.0
        let moonR = compact ? 172.0 : 196.0
        b.cloud(x, h * 1.12, w * 0.45, 0xfd9e79, 0.85)
        b.cloud(x, moonY, moonR * 1.78, 0xffbb81, 0.73)
        b.disc(x, moonY, moonR * 1.16, 0xffba78, 0.095)
        b.disc(x, moonY, moonR * 1.082, 0xffd078, 0.19)
        b.layer {
            ctx.addEllipse(in: CGRect(x: x - moonR, y: moonY - moonR, width: 2 * moonR, height: 2 * moonR))
            ctx.clip()
            b.gradient(0xfff4bc, 0xffbd5c, point(x, moonY - moonR), point(x + 23, moonY + moonR))
            for (dx, dy, r) in [
                (0.66, -0.33, 0.15), (0.46, -0.61, 0.055), (-0.75, 0.07, 0.078),
                (-0.63, 0.23, 0.048), (0.78, -0.016, 0.062),
            ] {
                b.disc(x + dx * moonR, moonY + dy * moonR, r * moonR, 0xf9a04e, 0.24)
            }
        }
        var seed: UInt32 = 934
        func fraction() -> Double {
            seed = 1_664_525 &* seed &+ 1_013_904_223
            return Double(seed) / Double(UInt32.max)
        }
        for _ in 0..<(compact ? 48 : 95) {
            let px = fraction() * w
            let py = 10 + fraction() * (base - 45)
            if hypot(px - x, py - moonY) < moonR * 1.10 { continue }
            if px < w * 0.56 && py > 96 && py < 346 { continue }
            b.disc(px, py, 0.7 + 1.8 * fraction(), 0xfff0c6, 0.35 + 0.58 * fraction())
        }
        let lights: [(Double, Double, Double)] =
            compact
            ? [(0.127, 0.21, 16), (0.432, 0.16, 9), (0.942, 0.19, 12), (0.095, 0.75, 7), (0.968, 0.65, 11)]
            : [
                (0.094, 0.15, 12), (0.222, 0.177, 6), (0.458, 0.19, 17), (0.482, 0.15, 6),
                (0.957, 0.23, 17), (0.928, 0.36, 6), (0.356, 0.768, 9), (0.049, 0.626, 7),
            ]
        for (u, v, r) in lights { b.shine(u * w, v * h, r, 0xffdc8d, 0.08) }

        // Rooftops share the dusk palette of Shadow's framed sunroom portrait.
        for layer in 0...1 {
            var px = -27.0
            while px < w {
                let rw = 44 + 62 * fraction()
                let py = base + (layer == 0 ? -22 : 19) + 35 * fraction() + 15 * sin(px / w * 12.5)
                b.roof(
                    px, py, rw, 190, layer == 0 ? 0x483568 : 0x302747,
                    fraction() < (layer == 0 ? 0.40 : 0.72), fraction() > 0.64)
                px += rw - 4
            }
        }
        ctx.setFillColor(color(0x211d36))
        ctx.move(to: point(0, h - 24))
        ctx.addCurve(
            to: point(w * 0.45, h - 26), control1: point(w * 0.09, h - 87),
            control2: point(w * 0.36, h - 4))
        ctx.addCurve(
            to: point(w, base - 14), control1: point(w * 0.68, h - 41),
            control2: point(x - 115, base - 89))
        ctx.addLine(to: point(w, h))
        ctx.addLine(to: point(0, h))
        ctx.fillPath()

        let textX = compact ? 50.0 : 100.0
        let baseline = compact ? 249.0 : 257.0
        b.label(
            "Shadow", textX, baseline, compact ? 114 : 178, 0xfff5da,
            weight: .heavy, maxWidth: compact ? 391 : 649, track: compact ? -3 : -5)
        b.label(
            "A pet for your pointer.", textX + 5, baseline + (compact ? 58 : 72),
            compact ? 38 : 53, 0xffdc83, weight: .semibold, maxWidth: compact ? 389 : 644)
    }

    func frame(_ n: Int) -> Board {
        let b = panel(width, height)
        let p = b.path(CGRect(x: 0, y: 0, width: width, height: height), small ? 38 : 42)
        b.c.addPath(p)
        b.c.clip()
        b.image(still, CGRect(x: 0, y: 0, width: width, height: height))
        let t = Double(n) / 24
        let scale = small ? 0.83 : 1
        let tap = 1.58
        let yaw =
            -0.32 - 0.29 * ease(t, 0.12, 0.91) + 0.26 * ease(t, 1.13, 1.83)
            + 0.18 * ease(t, 2.08, 2.72) - 0.07 * ease(t, 2.8, 3.42)
        let percent = (t - tap) / 0.62
        let act: Clip = percent < 0 ? .idle : percent < 1 ? .right : .listen
        let phase = act == .right ? percent : act == .idle ? 0.13 + t * 0.17 : 0.52 * ease(t, 2.20, 3.46)
        players.pose(
            b, "Shadow", act, phase, yaw, point(x + 12, ground),
            small ? 304 : 344, outline: true)

        let start = point(x - (small ? 160 : 260), ground - 157)
        let turn = point(x - (small ? 127 : 202), ground - 240)
        let paw = point(x - 80 * scale, ground + 1)
        let end = point(x - (small ? 134 : 206), ground - 103)
        var cursor = move(start, turn, ease(t, 0.15, 0.89), arc: 14)
        // The dot curves outside the face so the eyes remain visible as the paw descends.
        let u = ease(t, 0.94, 1.78)
        cursor = point(
            mix(cursor.x, paw.x, u) - (small ? 67.0 : 49.0) * sin(.pi * u),
            mix(cursor.y, paw.y, u) + 12.0 * sin(.pi * u))
        cursor = move(cursor, end, ease(t, 1.94, 2.96), arc: 42)
        let f = ease(t, 1.81, 2.22)
        if f > 0 && f < 1 {
            for i in 0..<6 {
                let a = Double(i) * .pi / 3 - 0.12
                b.shine(
                    paw.x + (32 + 48 * f) * cos(a), paw.y + (29 + 39 * f) * sin(a),
                    9 * sin(f * .pi), 0xffdf85, a)
            }
        }
        b.cursor(cursor, small ? 16 : 18, kick(t, 1.72, 1.84, 2.07))
        return b
    }
}

@main @MainActor enum Showcase {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        let dir = URL(fileURLWithPath: args[1], isDirectory: true)
        let cast = Players(dir)
        for small in [false, true] {
            let gallery = small ? "Grove" : "Meadow"
            let target = small ? "Mac" : "Windows"
            try friends(cast, small).save(dir.appendingPathComponent(gallery + ".png"))
            try download(small).save(dir.appendingPathComponent(target + ".png"))
            if args.contains("cast") { continue }
            let cover = Cover(cast, compact: small)
            let label = small ? "Pocket" : "Moon"
            let frames =
                args.contains("proof")
                ? [0, 17, 29, 38, 41, 44, 46, 51, 56, 62, 67, 72, 82] : Array(0..<84)
            for n in frames {
                try autoreleasepool {
                    let b = cover.frame(n)
                    try b.save(dir.appendingPathComponent(String(format: "%@-%03d.png", label, n)))
                }
            }
        }
    }
}
