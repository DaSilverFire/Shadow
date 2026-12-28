import SwiftUI

/// Static scenery only. The live Metal surface and its hit area are separate.
/// The window, floor and rug share a stable origin at the pet's resting paws.
struct PetRoom: View, Equatable {
    enum Space { case home, panel, fitting }
    let space: Space
    let look: Look
    let scene: PlayScene
    let center: CGPoint
    let scale: Double

    var body: some View {
        Canvas(opaque: true) { context, size in
            guard size.width > 0, size.height > 0, scale > 0 else { return }
            context.withCGContext { c in
                c.scaleBy(x: scale, y: scale)
                let painter = RoomPainter(
                    c: c, w: size.width / scale, h: size.height / scale, night: look.dark)
                painter.seat(
                    x: center.x / scale, y: center.y / scale, space: space, scene: scene, look: look)
            }
        }
        .accessibilityHidden(true).allowsHitTesting(false)
    }
}

extension RoomPainter {
    private func cg(_ value: SIMD3<Double>, alpha: Double = 1) -> CGColor {
        CGColor(srgbRed: value.x, green: value.y, blue: value.z, alpha: alpha)
    }

    private func gradient(
        _ start: CGPoint, _ end: CGPoint, _ colors: [CGColor],
        stops: [CGFloat]? = nil
    ) {
        let gradient = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: colors as CFArray, locations: stops)!
        c.drawLinearGradient(
            gradient, start: start, end: end,
            options: [.drawsAfterEndLocation, .drawsBeforeStartLocation])
    }

    func glow(_ x: Double, _ y: Double, _ radius: Double, _ n: Int, _ opacity: Double) {
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(n, opacity), color(n, 0)] as CFArray, locations: [0, 1])!
        let p = CGPoint(x: x, y: y)
        c.drawRadialGradient(
            g, startCenter: p, startRadius: 0, endCenter: p, endRadius: radius, options: [])
    }

    /// The window seat uses the same painted details as Play. Only the view
    /// outdoors changes with the player's chosen landscape.
    func seat(x: Double, y: Double, space: PetRoom.Space, scene: PlayScene, look: Look) {
        c.setLineJoin(.round)
        c.setLineCap(.round)
        let horizon = y - 112
        let base = look.ground
        let wall = tone(0xf8d1a4, 0x594153)
        let wood = tone(0xac6448, 0x261c36)
        wash(0, horizon + 2, tone(0xffecd2, 0x382b46), wall)
        for dx in stride(from: x - 560, to: min(w + 46, x + 560), by: 42) {
            rect(dx, 0, 20, horizon, 0, 0xfff5d6, night ? 0.027 : 0.13)
        }
        glow(x, horizon - 131, 274, tone(0xfff2ba, 0xdf8c78), night ? 0.2 : 0.42)
        wash(horizon, h, tone(0xc9825c, 0x4f374c), tone(0xffd799, 0x98706e))
        var level = horizon
        var gap = 20.0
        var stagger = -38.0
        while level < h {
            stroke([0, level, w, level], wood, 1.35, 0.45)
            stroke([0, level + 1.5, w, level + 1.5], 0xffecbc, 1.0, night ? 0.09 : 0.37)
            for dx in stride(from: x - 470 + stagger, to: x + 487, by: 153) {
                let drift = (dx - x) * 0.044
                stroke([dx, level, dx + drift, level + gap], wood, 1.4, 0.31)
                rect(dx + 16, level + gap * 0.38, 42, 1.8, 0.9, wood, 0.12)
                rect(dx + 48, level + gap * 0.60, 14, 1.4, 0.7, wood, 0.13)
            }
            level += gap
            gap *= 1.22
            stagger = -stagger
        }
        rect(0, horizon - 15, w, 18, 1, wood)
        rect(0, horizon - 15, w, 13, 1, tone(0xffe3be, 0x986f79))
        rect(0, horizon - 16, w, 3, 1, tone(0xfff5d7, 0xcb9383))
        rect(0, horizon + 3, w, 6, 0, wood, 0.15)
        at(x, horizon - 42) { bay(scene) }
        for offset in [-87.0, 0, 87] {
            fill(
                [
                    x + offset - 26, horizon + 3, x + offset + 27, horizon + 3,
                    x + offset - 2, y + 10, x + offset - 86, y + 10,
                ],
                tone(0xfff5c2, 0xcdc7ff), night ? 0.09 : 0.3)
        }
        // The plant and books frame the silhouette, leaving room for ears and tails.
        at(x + 188, horizon + 15, 0.90) { plant() }
        at(x - 175, horizon + 21, 0.91) { books() }
        at(x, y - 13) { mat(look.eye) }
        let empty = cg(base, alpha: 0)
        let solid = cg(base)
        switch space {
        case .home:
            gradient(
                CGPoint(x: x - 255, y: 0), CGPoint(x: x - 114, y: 0),
                [solid, cg(base, alpha: 0.92), empty], stops: [0, 0.30, 1])
            gradient(
                .zero, CGPoint(x: 0, y: max(68, y - 375)), [solid, cg(base, alpha: 0.94), empty],
                stops: [0, 0.58, 1])
        case .panel, .fitting:
            let start = max(1, y - 414)
            gradient(CGPoint(x: 0, y: start), CGPoint(x: 0, y: start + 67), [solid, empty])
            gradient(CGPoint(x: 0, y: y + 29), CGPoint(x: 0, y: y + 105), [empty, solid])
        }
    }

    private func books() {
        oval(0, 0, 50, 6, 0x331e34, 0.19)
        for (index, shade) in [
            tone(0x49958c, 0x4e777c), tone(0xc55b45, 0x994d58),
            tone(0xe7a242, 0xd69452),
        ].enumerated() {
            let left = -36.0 + Double([0, 8, 4][index])
            let y = -11.0 - Double(index) * 11
            let length = Double([72, 63, 60][index])
            rect(left, y, length, 12, 4, shade)
            rect(left + 12, y + 2, length - 12, 8, 2, tone(0xffedc1, 0xe9c5a0))
            rect(left + 14, y + 4, length - 17, 1, 0.5, shade, 0.41)
            rect(left + 5, y + 2, 2, 8, 1, 0xffdea0, 0.8)
        }
        at(-2, -34, 0.46, 0.04) { plant() }
    }

    private func mat(_ eye: SIMD3<Double>) {
        let border = tone(0xffecbb, 0xf6c398)
        let inner = Look.mix(
            night ? SIMD3(0.60, 0.32, 0.43) : SIMD3(0.97, 0.53, 0.38), eye, night ? 0.18 : 0.37)
        oval(0, 7, 203, 61, 0x31142a, 0.25)
        oval(0, 4, 201, 61, tone(0xb85b3c, 0x753f57))
        oval(0, 0, 201, 61, tone(0xdd7648, 0xb67370))
        oval(0, 0, 197, 59, border)
        oval(0, 0, 192, 56, tone(0xe68c59, 0xb56569))
        c.setFillColor(cg(inner))
        c.fillEllipse(in: CGRect(x: -175, y: -48, width: 350, height: 96))
        for i in 0..<72 {
            let t = Double(i) * .pi / 36
            at(184 * cos(t), 52.1 * sin(t), 1, atan2(52.1 * cos(t), -184 * sin(t))) {
                rect(-3.5, -1.2, 7, 2.4, 1.2, border, 0.94)
            }
        }
        for sign in [-1.0, 1] { paw(148 * sign, 3, 0.85, border, 0.6) }
    }

    func bay(_ scene: PlayScene) {
        // The arched window frames a view of the environment chosen in Play.
        func arch(_ inset: Double) -> CGPath {
            let p = CGMutablePath()
            let r = 135 - inset
            p.move(to: CGPoint(x: -r, y: -inset))
            p.addLine(to: CGPoint(x: -r, y: -95))
            p.addArc(
                center: CGPoint(x: 0, y: -95), radius: r, startAngle: .pi, endAngle: 2 * .pi,
                clockwise: false)
            p.addLine(to: CGPoint(x: r, y: -inset))
            p.closeSubpath()
            return p
        }
        func fillArch(_ inset: Double, _ n: Int) {
            c.addPath(arch(inset))
            c.setFillColor(color(n))
            c.fillPath()
        }
        let shade = tone(0xa75d41, 0x36213b)
        let trim = tone(0xfff7dd, 0xf2b780)
        let frame = tone(0xebbc80, 0xa36659)
        at(0, 5) { fillArch(-3, shade) }
        fillArch(-2, frame)
        fillArch(1, trim)
        fillArch(9, frame)
        fillArch(13, shade)
        c.saveGState()
        c.addPath(arch(16))
        c.clip()
        gradient(
            CGPoint(x: 0, y: -231), .zero,
            [color(tone(0x7ac9f3, 0x212447)), color(tone(0xfceacb, 0x71649b))])
        if night { at(-118, 0) { stars(225, -204, 145) } }
        at(-62, -161, 0.63) { cloud(0, 0, 1) }
        glow(44, -165, 71, 0xffefbe, 0.41)
        skyLight(44, -165, 19)
        if !night { cloud(99, -122, 0.76) }
        outside(scene)
        fill([-100, -240, -58, -240, -200, 0, -242, 0], 0xffffff, 0.08)
        fill([26, -218, 49, -218, -76, 0, -99, 0], 0xffffff, 0.07)
        fill([57, -218, 63, -218, -62, 0, -68, 0], 0xffffff, 0.1)
        for x in [-70.0, 70] {
            rect(x - 4, -230, 8, 230, 2, frame)
            rect(x - 3, -230, 4.2, 230, 1, trim)
        }
        rect(-134, -116, 268, 8, 0, frame)
        rect(-134, -116, 268, 4, 0, trim)
        c.restoreGState()
        rect(-147, -7, 294, 20, 6, shade)
        rect(-148, -11, 296, 13, 6, frame)
        rect(-148, -11, 296, 6, 3, trim)
        for side in [-1.0, 1.0] {
            at(0, 0) {
                c.scaleBy(x: side, y: 1)
                drape()
            }
        }
        garland()
    }

    private func outside(_ scene: PlayScene) {
        for (j, shade) in [tone(0x80b8ab, 0x625b8c), tone(0x6f9b85, 0x514d77)].enumerated() {
            for i in -2...2 {
                let y = (j == 0 ? -29.0 : -20.0) + 18 * cos(Double(i) * 1.4 + Double(j))
                oval(Double(i) * 124 + Double(j) * 61, y, 99, 57, shade)
            }
        }
        if scene == .coast {
            c.saveGState()
            c.clip(to: CGRect(x: -140, y: -78, width: 280, height: 78))
            gradient(
                CGPoint(x: 0, y: -78), .zero,
                [color(tone(0x4eabc7, 0x3a4e79)), color(tone(0x98e0d9, 0x576d9a))])
            c.restoreGState()
            for i in 0..<20 {
                rect(Double((i * 69) % 222) - 103, -76 + Double(i) * 3, 23, 1.6, 0.8, 0xffedce, 0.49)
            }
            fill([76, -71, 115, -71, 106, -64, 83, -64], tone(0xb25a39, 0x803854))
            fill([90, -73, 90, -110, 73, -73], 0xffe3af)
            fill([93, -73, 93, -107, 109, -73], 0xd36756)
        } else {
            for i in 0..<11 {
                let x = Double(i * 28 - 140)
                let y = -50 - Double((i * 41) % 37)
                let forest = tone(
                    i.isMultiple(of: 2) ? 0x528b6e : 0x649d75, i.isMultiple(of: 2) ? 0x35395f : 0x42476c)
                if scene == .orchard {
                    oval(x, y, 28, 24, forest)
                    oval(x - 8, y - 12, 15, 17, forest)
                    for j in 0..<3 {
                        oval(
                            x - 13 + 11 * Double(j), y + (j == 0 ? 2 : -6), 3.6, 4.2,
                            tone(0xe66844, 0xc76157))
                    }
                } else {
                    fill([x - 23, y + 32, x, y - 31, x + 23, y + 32], forest)
                }
                rect(x - 2, y + 17, 4, 30, 2, 0x725057)
            }
            oval(0, 0, 200, 53, tone(0x89b575, 0x354562))
            if scene == .sunroom {
                for x in [-86.0, 13, 99] {
                    rect(x - 17, -68, 34, 30, 2, tone(0xffcc90, 0x9d6571))
                    fill([x - 23, -68, x, -89, x + 23, -68], tone(0xbf614a, 0x633f5f))
                    for dx in [-10.0, 4] { rect(x + dx, -61, 7, 9, 1, tone(0x845550, 0xffd57a)) }
                }
            }
        }
    }

    private func drape() {
        let left = tone(0xb74f3e, 0x663952)
        let cloth = tone(0xf49362, 0x9d5572)
        let stripe = tone(0xffb478, 0xbe7780)
        rect(90, -184, 73, 6, 3, tone(0xb27144, 0x854858))
        oval(162, -181, 6, 6, tone(0xd79754, 0xecaf69))
        func fold(_ x: Double, _ width: Double, _ shade: Int) {
            let shape = CGMutablePath()
            shape.move(to: CGPoint(x: x, y: -179))
            shape.addQuadCurve(
                to: CGPoint(x: 132 + (x - 94) * 0.20, y: -66),
                control: CGPoint(x: x - 5, y: -112))
            shape.addQuadCurve(to: CGPoint(x: x + 14, y: -6), control: CGPoint(x: x + 17, y: -45))
            shape.addQuadCurve(to: CGPoint(x: x + width, y: -6), control: CGPoint(x: x + 22, y: 2))
            shape.addLine(to: CGPoint(x: x + width, y: -179))
            shape.closeSubpath()
            c.addPath(shape)
            c.setFillColor(color(shade))
            c.fillPath()
        }
        fold(96, 58, left)
        fold(99, 51, cloth)
        fold(109, 31, stripe)
        fold(117, 25, cloth)
        rect(128, -70, 30, 9, 4.5, 0xffcd70)
        rect(129, -69, 27, 3, 1.5, 0xffecab)
        stroke([156, -64, 159, -52, 158, -47], 0xf7be53, 2.2)
        oval(158, -46, 3.3, 5, 0xfed889)
    }

    private func garland() {
        for side in [-1.0, 1.0] {
            at(0, 0) {
                c.scaleBy(x: side, y: 1)
                let cord = (0...20).flatMap { i -> [Double] in
                    let t = Double(i) / 20
                    return [32 + t * 204, -225 + 55 * t + sin(t * .pi) * 23]
                }
                stroke(cord, tone(0xae6748, 0x2c2139), 1.7, 0.82)
                for i in [2, 5, 8, 11, 14, 17, 20] {
                    let x = cord[2 * i]
                    let y = cord[2 * i + 1]
                    stroke([x, y, x, y + 5], tone(0xac6947, 0x2c2139), 2.2)
                    if night { glow(x, y + 9, 17, 0xffbf55, 0.6) }
                    if i == 5 || i == 14 {
                        spark(x, y + 10, 8, 0xffe186)
                    } else {
                        oval(x, y + 9, 3.5, 4.7, tone(0xfff6cb, 0xffdf81))
                    }
                }
            }
        }
    }
}

/// The sample pet stands on a desk at the current size. Its feet can move
/// with the size slider without invalidating the scenery.
struct DeskScene: View, Equatable {
    let look: Look
    let scene: PlayScene

    var body: some View {
        Canvas(opaque: true) { context, size in
            guard size.width > 0, size.height > 0 else { return }
            context.withCGContext { c in
                let art = RoomPainter(c: c, w: size.width, h: size.height, night: look.dark)
                art.desk(scene: scene, look: look)
            }
        }
        .allowsHitTesting(false).accessibilityHidden(true)
    }
}

extension RoomPainter {
    func desk(scene: PlayScene, look: Look) {
        c.setLineJoin(.round)
        c.setLineCap(.round)
        let k = min((h - 16) / 244, w / 655)
        wash(0, h, tone(0xffecd2, 0x483552), tone(0xf7cb96, 0x705166))
        for i in stride(from: 0.0, to: w, by: 25) {
            rect(i, 0, 11, h, 0, 0xffeac6, night ? 0.038 : 0.19)
        }
        at(w * 0.694, h - 18, k) { bay(scene) }
        at(w - 23, h - 8, 0.49) { plant() }
        gradient(
            CGPoint(x: w * 0.30, y: 0), CGPoint(x: w * 0.56, y: 0),
            [cg(look.paper), cg(look.paper, alpha: 0)])
        rect(0, h - 9, w, 9, 0, tone(0xb8774f, 0x8b5361))
        rect(0, h - 10, w, 5, 0, tone(0xffd18c, 0xd48b6d))
    }
}
