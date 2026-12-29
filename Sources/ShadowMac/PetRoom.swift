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

    /// Place the floor at the real pet anchor. The wall and window can be
    /// cropped on a short screen, but the rug never follows a head or tail.
    private func miniature(x: Double, y: Double, space: PetRoom.Space, scene: PlayScene, look: Look) -> Bool {
        let height = space == .home ? 466.0 : min(482, max(442, w / 1.60))
        let frame = CGRect(x: x - height*0.8, y: y - height*0.76, width: height*1.6, height: height)
        let base = cg(look.ground)
        let clear = cg(look.ground, alpha:0)
        c.saveGState()
        defer { c.restoreGState() }
        c.setFillColor(base)
        c.fill(CGRect(x: 0, y: 0, width: w, height: h))
        guard RoomPlates.alcove(scene, night:night, in:frame, on:c) else { return false }
        // Feather the walls into the control surface on very wide or tall canvases.
        let left = frame.minX - 1
        let right = frame.maxX + 1
        if space == .home {
            gradient(CGPoint(x:x-296,y:0), CGPoint(x:x-153,y:0),
                     [base,cg(look.ground,alpha:0.93),clear], stops:[0,0.28,1])
        } else if left >= -1 {
            gradient(CGPoint(x:left,y:0),CGPoint(x:left+66,y:0),[base,clear])
        }
        if right < w+2 {
            gradient(CGPoint(x:right-66,y:0),CGPoint(x:right,y:0),[clear,base])
        }
        if frame.minY > -2 {
            gradient(CGPoint(x:0,y:frame.minY-1),CGPoint(x:0,y:frame.minY+61),[base,clear])
        }
        if frame.maxY < h+2 {
            gradient(CGPoint(x:0,y:y+39),CGPoint(x:0,y:frame.maxY+1),[clear,base])
        }
        return true
    }

    func seat(x: Double, y: Double, space: PetRoom.Space, scene: PlayScene, look: Look) {
        if miniature(x:x, y:y, space:space, scene:scene, look:look) { return }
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
        let height = max(h*1.29,w*0.315)
        let frame = CGRect(x:w*0.694-height*0.8, y:h*0.93-height*0.76,
                           width:height*1.6, height:height)
        c.setFillColor(cg(look.paper))
        c.fill(CGRect(x:0, y:0, width:w, height:h))
        if RoomPlates.alcove(scene, night:night, in:frame, on:c) {
            gradient(CGPoint(x:max(w*0.28,frame.minX+1),y:0), CGPoint(x:w*0.58,y:0),
                     [cg(look.paper),cg(look.paper,alpha:0)])
            if frame.maxX < w { gradient(CGPoint(x:frame.maxX-24,y:0), CGPoint(x:frame.maxX,y:0),
                                       [cg(look.paper,alpha:0),cg(look.paper)]) }
            return
        }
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
