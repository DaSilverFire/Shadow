import AppKit
import ShadowCore

@testable import ShadowMac

extension Board {
    fileprivate func hill(_ w: Double, _ h: Double, _ y: Double, _ hue: Hex, _ x: Double, _ amp: Double) {
        c.move(to: point(0, h))
        for i in 0...100 {
            let u = Double(i) * 0.01
            c.addLine(to: point(w * u, y + amp * sin(8 * u + x) + 0.45 * amp * cos(17 * u - x)))
        }
        c.addLine(to: point(w, h))
        c.closePath()
        c.setFillColor(color(hue))
        c.fillPath()
    }

    fileprivate func flower(_ x: Double, _ y: Double, _ r: Double, _ tint: Hex) {
        for i in 0..<5 {
            let a = Double(i) * 2 * .pi / 5 - 0.5 * .pi
            disc(x + r * 0.55 * cos(a), y + r * 0.55 * sin(a), 0.43 * r, tint)
        }
        disc(x, y, 0.42 * r, 0xffbc42)
    }

    fileprivate func tuft(_ x: Double, _ y: Double, _ r: Double, _ tint: Hex) {
        for k in [-1.0, 0, 1] {
            let base = point(x + k * r * 0.4, y)
            line(
                [base, point(base.x + k * r * 0.65, y - (k == 0 ? r * 1.24 : r * 0.85))],
                max(2, r * 0.35), tint)
        }
    }
}

@MainActor func friends(_ cast: Players, _ small: Bool) -> Board {
    let w = small ? 840.0 : 1536.0
    let h = small ? 632.0 : 376.0
    let b = panel(w, h)
    b.c.addPath(b.path(CGRect(x: 0, y: 0, width: w, height: h), small ? 36 : 42))
    b.c.clip()
    b.gradient(0x91d8f4, 0xfff3bd, point(0, 0), point(0, h * 0.78))
    b.disc(w * 0.8, 80, 61, 0xffeda5)
    for (k, x) in [0.02, 0.27, 0.58, 0.84].enumerated() {
        let y = 77.0 - Double((k * 17) % 44)
        let start = w * x
        b.box(CGRect(x: start - 37, y: y, width: 145, height: 20), 10, 0xfff9e3, 0.94)
        b.disc(start + 4, y, 18, 0xfff9e3)
        b.disc(start + 39, y - 8, 28, 0xfff9e3)
        b.disc(start + 68, y + 2, 16, 0xfff9e3)
    }
    b.hill(w, h, 170, 0x8dc2ab, 0, 36)
    b.hill(w, h, 198, 0x70b8a8, 2.9, 37)
    b.hill(w, h, 226, 0xa6d58b, 5.3, 20)
    b.hill(w, h, 258, 0xd3e888, 3, 14)
    if small { b.hill(w, h, 408, 0xb8da78, 1, 26) }
    for u in [0.02, 0.165, 0.344, 0.49, 0.70, 0.855, 0.976] {
        b.tuft(w * u, 258 + 10 * sin(u * 43), 10, 0x84b855)
    }
    let castList: [(String, Clip, Double, Double, Double)] = [
        ("Jun", .purr, 0.39, 0.22, 229), ("Ember", .listen, 0.35, 0.38, 231),
        ("Shadow", .idle, 0.19, -0.18, 232), ("Biscuit", .purr, 0.49, -0.26, 236),
        ("Clover", .idle, 0.27, -0.28, 212), ("Bandit", .purr, 0.28, -0.13, 222),
    ]
    let room = small ? 3 : 6
    for (i, actor) in castList.enumerated() {
        let (key, clip, phase, yaw, size) = actor
        let px = (Double(i % room) + 0.5) * w / Double(room) + [12.0, 0, -2, 3, -12, -27][i]
        let floorY = (small ? 286.0 : 292) + [26.0, -4, 6, -5, 0, 24][i] + Double(i / room) * 250
        b.layer {
            b.c.translateBy(x: px + (i == 5 ? -8 : 0), y: floorY + (i == 0 || i == 5 ? -11 : 17))
            b.c.scaleBy(x: 1, y: 0.15)
            b.disc(0, 0, 85, 0x577144, 0.21)
        }
        // The illustrated meadow already has a contact shadow at every set of feet.
        let pet = cast.pet(key)
        var pose = pet.portrait(clip, phase: phase, yaw: yaw, size: 108)
        pose.poolCount = 0
        cast.render(b, pet, pose, at: point(px, floorY), size: size, line: true)
    }
    b.hill(w, h, h - 21, 0xa6d472, 1.3, 13)
    for (i, u) in [0.04, 0.18, 0.31, 0.43, 0.58, 0.70, 0.89, 0.985].enumerated() {
        let x = w * u
        let y = h - (i % 2 == 0 ? 31 : 22.0)
        if i % 3 != 1 {
            b.flower(x, y, i % 2 == 0 ? 11 : 14, i == 5 ? 0xff9578 : 0xfffae2)
            b.tuft(x + 20, y + 10, 6, 0x72b055)
        } else {
            b.tuft(x, y, 8.7, 0x72b055)
        }
    }
    return b
}

@MainActor func download(_ mac: Bool) -> Board {
    let b = panel(240, 60, at: 3)
    let area = CGRect(x: 1, y: 1, width: 238, height: 56)
    b.box(area.offsetBy(dx: 0, dy: 2), 18, 0xee9135)
    b.box(area, 18, 0xffd365)
    b.c.addPath(b.path(area, 18))
    b.c.setStrokeColor(color(0xfbba53))
    b.c.setLineWidth(1.35)
    b.c.strokePath()
    b.c.translateBy(x: mac ? 15 : 0, y: 0)
    b.disc(30, 29, 17, ink)
    b.line([point(30, 21), point(30, 32)], 2.4, 0xffe499)
    b.line([point(25.4, 28.2), point(30, 32.8), point(34.6, 28.2)], 2.4, 0xffe499)
    b.line([point(24, 36.7), point(36, 36.7)], 2, 0xffe499)
    b.label(
        mac ? "Download for Mac" : "Download for Windows",
        56, 35, 16.2, ink, weight: .heavy, maxWidth: 173, track: -0.18)
    return b
}
