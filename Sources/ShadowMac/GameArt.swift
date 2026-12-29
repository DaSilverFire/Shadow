import AppKit

/// Tiny enamel, brass and fabric props. They are rasterized only once per process.
/// The playfield and the game shelf use the exact same illustrations.
enum GameArt {
    private static func color(_ hex: Int, _ opacity: Double = 1) -> CGColor {
        CGColor(srgbRed: Double((hex >> 16) & 255) / 255, green: Double((hex >> 8) & 255) / 255,
                blue: Double(hex & 255) / 255, alpha: opacity)
    }
    private static let ink = color(0x402640)
    private static let edge = color(0xFFF1D7)
    private static let hot = color(0xFFFBED)
    private static func disk(_ x: Double, _ y: Double, _ w: Double, _ h: Double) -> CGPath {
        CGPath(ellipseIn: CGRect(x: x - w / 2, y: y - h / 2, width: w, height: h), transform: nil)
    }
    private static func rect(_ x: Double, _ y: Double, _ w: Double, _ h: Double, _ r: Double) -> CGPath {
        CGPath(roundedRect: CGRect(x: x, y: y, width: w, height: h),
               cornerWidth: r, cornerHeight: r, transform: nil)
    }
    private static func stroke(_ c: CGContext, _ shape: CGPath, _ color: CGColor, _ width: Double) {
        c.setStrokeColor(color)
        c.setLineWidth(width)
        c.addPath(shape)
        c.strokePath()
    }
    private static func fill(_ c: CGContext, _ shape: CGPath, _ color: CGColor) {
        c.setFillColor(color)
        c.addPath(shape)
        c.fillPath()
    }
    private static func coat(_ c: CGContext, _ shape: CGPath, _ light: Int, _ shade: Int, border: Double = 2.5) {
        if border > 0 { stroke(c, shape, edge, border + 4) }
        c.saveGState()
        c.addPath(shape)
        c.clip()
        let b = shape.boundingBoxOfPath
        let gradient = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
                                  colors: [color(light), color(shade)] as CFArray, locations: [0, 1])!
        c.drawLinearGradient(gradient, start: CGPoint(x: b.minX, y: b.maxY),
                            end: CGPoint(x: b.midX, y: b.minY),
                            options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
        c.restoreGState()
        if border > 0 { stroke(c, shape, ink, border) }
    }

    private static func starShape(_ radius: Double) -> CGPath {
        let star = CGMutablePath()
        let points: [CGPoint] = (0..<10).map { i in
            let a = Double(i) * Double.pi / 5
            let r = radius * (i % 2 == 0 ? 1 : 0.56)
            return CGPoint(x: r * sin(a), y: r * cos(a))
        }
        func half(_ a: CGPoint, _ b: CGPoint) -> CGPoint { CGPoint(x: (a.x+b.x) / 2, y: (a.y+b.y) / 2) }
        star.move(to: half(points[9], points[0]))
        for i in points.indices { star.addQuadCurve(to: half(points[i], points[(i+1) % 10]), control: points[i]) }
        star.closeSubpath()
        return star
    }
    private static func heart() -> CGPath {
        let p = CGMutablePath()
        p.move(to: CGPoint(x: 0, y: -9))
        p.addCurve(to: CGPoint(x: 0, y: 6), control1: CGPoint(x: -20, y: 4), control2: CGPoint(x: -6, y: 14))
        p.addCurve(to: CGPoint(x: 0, y: -9), control1: CGPoint(x: 6, y: 14), control2: CGPoint(x: 20, y: 4))
        return p
    }
    private static func moon() -> CGPath {
        let p = CGMutablePath()
        p.move(to: CGPoint(x: -2, y: 10))
        p.addCurve(to: CGPoint(x: 10, y: -1), control1: CGPoint(x: -20, y: 3), control2: CGPoint(x: 1, y: -22))
        p.addQuadCurve(to: CGPoint(x: -2, y: 10), control: CGPoint(x: 0, y: -1))
        return p
    }

    static let bells: [ToyArt.Picture] = (0..<3).map { i in
        let colors = [(0xFFB89E, 0xE35359), (0xA2F2C1, 0x26A296), (0xE4C4FF, 0x9262DE)][i]
        return ToyArt.picture(CGRect(x: -49, y: -43, width: 98, height: 86)) { c in
            coat(c, rect(-40, -28, 80, 13, 7), 0xAB6953, 0x663844)
            coat(c, rect(-35, -21, 70, 8, 4), 0xFFF1AB, 0xD68E44, border: 1.6)
            coat(c, rect(-5, 18, 10, 17, 3), 0xFFE8A5, 0xC2783C)
            coat(c, rect(-11, 30, 22, 9, 5), 0xFFF5C5, 0xFAB849)
            let body = CGMutablePath()
            body.move(to: CGPoint(x: -34, y: -14))
            body.addCurve(to: CGPoint(x: 34, y: -14), control1: CGPoint(x: -34, y: 35),
                          control2: CGPoint(x: 34, y: 35))
            body.closeSubpath()
            coat(c, body, colors.0, colors.1)
            let shine = CGMutablePath()
            shine.move(to: CGPoint(x: -25, y: 0))
            shine.addQuadCurve(to: CGPoint(x: -13, y: 14), control: CGPoint(x: -21, y: 11))
            stroke(c, shine, color(0xFFFDEF, 0.69), 4.5)
            let seal = [starShape(12), heart(), moon()][i]
            stroke(c, seal, ink, 3.5)
            fill(c, seal, hot)
            fill(c, disk(-25, -8, 4, 4), color(0xFFFEF3, 0.66))
        }
    }

    static let star = ToyArt.picture(CGRect(x: -36, y: -36, width: 72, height: 72)) { c in
        let body = starShape(36)
        coat(c, body, 0xFFFFAD, 0xFFAC23, border: 2.8)
        stroke(c, starShape(28), color(0xFFF9CD, 0.84), 2)
        for x in [-6.0, 6] {
            fill(c, disk(x, 1, 3.6, 5.5), ink)
            fill(c, disk(x * 1.75, -3.4, 6, 3.5), color(0xEE7B51))
        }
        let smile = CGMutablePath()
        smile.move(to: CGPoint(x: -2.6, y: -2))
        smile.addQuadCurve(to: CGPoint(x: 2.6, y: -2), control: CGPoint(x: 0, y: -6))
        stroke(c, smile, ink, 1.8)
    }

    static let rain = ToyArt.picture(CGRect(x: -28, y: -33, width: 56, height: 66)) { c in
        let p = CGMutablePath()
        p.move(to: CGPoint(x: 0, y: 27))
        p.addCurve(to: CGPoint(x: 20, y: -6), control1: CGPoint(x: 7, y: 14), control2: CGPoint(x: 20, y: 4))
        p.addCurve(to: CGPoint(x: -20, y: -6), control1: CGPoint(x: 20, y: -32), control2: CGPoint(x: -20, y: -32))
        p.addCurve(to: CGPoint(x: 0, y: 27), control1: CGPoint(x: -20, y: 4), control2: CGPoint(x: -7, y: 14))
        coat(c, p, 0xDEFBFF, 0x598DDA)
        fill(c, disk(-9, 0, 5.5, 10), color(0xFFFFFF, 0.87))
        fill(c, disk(-12, -10, 3.5, 3.5), hot)
    }

    static let basket = ToyArt.picture(CGRect(x: -54, y: -32, width: 108, height: 64)) { c in
        let p = CGMutablePath()
        p.move(to: CGPoint(x: -44, y: 8))
        p.addQuadCurve(to: CGPoint(x: -24, y: -26), control: CGPoint(x: -39, y: -26))
        p.addLine(to: CGPoint(x: 24, y: -26))
        p.addQuadCurve(to: CGPoint(x: 44, y: 8), control: CGPoint(x: 39, y: -26))
        p.closeSubpath()
        coat(c, p, 0xFFE694, 0xCB7740)
        c.saveGState()
        c.addPath(p)
        c.clip()
        for sign in [-1.0, 1] {
            for x in stride(from: -60.0, through: 60, by: 12) {
                let path = CGMutablePath()
                path.move(to: CGPoint(x: x, y: -28))
                path.addLine(to: CGPoint(x: x + sign*19, y: 3))
                stroke(c, path, color(0x8E4628, 0.42), 2.6)
            }
        }
        c.restoreGState()
        coat(c, rect(-48, 1, 96, 14, 7), 0xFFF0B9, 0xEEA94A)
        fill(c, rect(-39, 8, 43, 3, 1.5), color(0xFFFFDB, 0.77))
        c.translateBy(x: 0, y: -4)
        stroke(c, heart(), ink, 2.8)
        fill(c, heart(), color(0xF47B6A))
    }

    static let tile = ToyArt.picture(CGRect(x: -56, y: -38, width: 112, height: 76)) { c in
        coat(c, rect(-48, -31, 96, 57, 18), 0xD59B71, 0x915E53, border: 2.1)
        coat(c, rect(-48, -24, 96, 56, 18), 0xFFEDC1, 0xE1AC85, border: 0)
        stroke(c, rect(-48, -24, 96, 56, 18), ink, 2.1)
        stroke(c, rect(-41, -18, 82, 44, 14), color(0xFFFAE4, 0.52), 2.2)
        for x in [-29.0, -19, -11] { fill(c, disk(x, -10 + 3 * cos(x), 4, 2.8), color(0xA97253, 0.34)) }
    }

    static let border = ToyArt.picture(CGRect(x: -56, y: -38, width: 112, height: 76)) { c in
        stroke(c, rect(-45, -22, 90, 52, 16), color(0x284B46), 7)
        stroke(c, rect(-45, -22, 90, 52, 16), color(0x6AF0CC), 4)
    }

    static let flowers = ToyArt.picture(CGRect(x: -50, y: -28, width: 100, height: 80)) { c in
        for (x,y,r) in [(-20.0, 5.0, 16.0), (18, 4, 18), (0, 15, 21)] {
            coat(c, disk(x, y, r * 2.5, r * 2), 0xADDE71, 0x318963, border: 2)
        }
        for (x, y, shade) in [(-20.0, 7.0, 0xFFF4D3), (18, 2, 0xFFADC4), (2, 18, 0xFFE597)] {
            for i in 0..<5 {
                let a = 2 * Double.pi * Double(i) / 5
                fill(c, disk(x + 6*cos(a), y + 6*sin(a), 10, 10), color(shade))
            }
            fill(c, disk(x, y, 8, 8), color(0xEE8F3D))
        }
    }
    static let mail = ToyArt.picture(CGRect(x: -38, y: -29, width: 76, height: 58)) { c in
        coat(c, rect(-32, -22, 64, 44, 6), 0xFFF5CF, 0xF4C68A)
        for sign in [-1.0, 1] {
            let seam = CGMutablePath()
            seam.move(to: CGPoint(x: sign*29, y: -18))
            seam.addLine(to: CGPoint(x: 0, y: 5))
            stroke(c, seam, color(0xC78961), 2.4)
        }
        let flap = CGMutablePath()
        flap.move(to: CGPoint(x: -29, y: 18))
        flap.addLine(to: CGPoint(x: 0, y: -5))
        flap.addLine(to: CGPoint(x: 29, y: 18))
        stroke(c, flap, ink, 2.2)
        stroke(c, heart(), ink, 3.4)
        fill(c, heart(), color(0xF37773))
    }
    static let mailbox = ToyArt.picture(CGRect(x: -43, y: -25, width: 86, height: 95)) { c in
        coat(c, rect(-6, -17, 12, 45, 3), 0xEFBC8D, 0xA96342)
        coat(c, rect(-32, 3, 64, 43, 12), 0xFFAC91, 0xC53550)
        coat(c, rect(-31, 4, 39, 42, 12), 0xFFD4AC, 0xF06361, border: 1.6)
        fill(c, rect(-25, 26, 27, 6, 3), ink)
        fill(c, rect(-22, 12, 21, 8, 2), edge)
        coat(c, rect(16, 21, 5, 37, 2), 0xEDAE45, 0xD77B2E, border: 1.8)
        coat(c, rect(16, 46, 20, 12, 3), 0xFFF8A9, 0xEAA744, border: 1.8)
        fill(c, disk(19, 22, 7, 7), hot)
    }
}

extension RoomChallenge {
    func paint(on board: GameBoard, floor: ToyLayer, front: ToyLayer, time: Double, reduced: Bool) {
        switch game {
        case .bells:
            for i in 0..<3 {
                let p = board.lane(i)
                let active = bells.lit == i
                let pulse = !reduced && active ? sin(.pi * bells.age / 0.42) : 0
                let wobble = !reduced && active ? 0.15 * sin(30 * bells.age) * pulse : 0
                let base = CGPoint(x: p.x, y: p.y - 24 * board.scale)
                floor.place("bell shadow", of: ToyArt.shade, "joyShade\(i)", at: base,
                            scale: board.scale * 1.28)
                if active {
                    for side in 0...1 {
                        let sign = side == 0 ? -1.0 : 1.0
                        let q = CGPoint(x: p.x + sign * (38 + 7*pulse) * board.scale,
                                        y: p.y + (35 + 11*pulse) * board.scale)
                        front.place("bell glint", of: ToyArt.twinkle, "joyLight\(side)", at: q,
                                    scale: board.scale * (1.1 + pulse * 0.35), turn: sign * pulse * 0.3)
                    }
                }
                front.place("bell", of: GameArt.bells[i], "joyBell\(i)", at: p,
                            scale: board.scale * (1 + 0.12 * pulse), turn: wobble)
            }
            if bells.lit == nil { front.trim("joyLight", to: 0) }
        case .stars:
            let scale = board.scale
            let y = board.lane(1).y
            for i in 0..<3 {
                floor.place("lane", of: ToyArt.shade, "joyShade\(i)",
                            at: CGPoint(x: board.lane(i).x, y: y - 22 * scale), scale: 1.32 * scale)
            }
            let x = board.middle + board.pitch * (stars.basket - 1)
            let basketPoint = CGPoint(x: x, y: y)
            let falling = reduced ? 0.0 : stars.progress
            let height = (board.ceiling - 21 * scale - y) * (1 - falling * (0.68 + 0.32 * falling))
            if stars.rest <= 0 || (stars.missed && !reduced) {
                let starX = board.lane(stars.lucky).x
                let q = CGPoint(x: starX, y: y + height)
                let rain = CGPoint(x: board.lane(stars.rain).x, y: y + height)
                let swing = reduced || !stars.started ? 0 : 0.17 * sin(time * 5)
                front.place("rain", of: GameArt.rain, "joyRain", at: rain,
                            scale: 0.83 * scale, turn: -swing)
                front.place("star", of: GameArt.star, "joyStar", at: q,
                            scale: 0.96 * scale, turn: swing)
                for i in 0..<3 {
                    let t = Double(i)
                    let r = CGPoint(x: starX + (i == 1 ? -15 : 17) * scale,
                                    y: min(board.ceiling + 5, q.y + scale * (24 + 16 * t)))
                    let alpha = min(1, max(0, (board.ceiling - r.y) / 18))
                    front.place("trail", of: ToyArt.twinkle, "joyTail\(i)", at: r,
                                scale: (0.9 - 0.22 * t) * scale, opacity: alpha)
                }
            } else {
                front.show("joyStar", false)
                front.show("joyRain", false)
                front.trim("joyTail", to: 0)
            }
            let bounce = reduced || stars.rest <= 0 ? 0 : sin(.pi * stars.rest / 0.55) * 0.1
            front.place("basket", of: GameArt.basket, "joyBasket", at: basketPoint, scale: scale * (1+bounce))
        case .post:
            let scale = board.gardenScale
            let choices = post.directions
            for cell in 0..<15 {
                let p = board.stone(cell)
                let key = "joyStone\(cell)"
                let opacity = cell == post.cell || post.flowers.contains(cell) ? 0.95 : 0.84
                floor.place("stone", of: GameArt.tile, key, at: p, scale: scale, opacity: opacity)
                if choices.contains(where: { post.cell + GardenPost.steps[$0] == cell }) {
                    floor.place("step", of: GameArt.border, key + "edge", at: p, scale: scale)
                } else { floor.show(key + "edge", false) }
            }
            for cell in 0..<15 {
                if post.flowers.contains(cell) {
                    floor.place("flower bed", of: GameArt.flowers, "joyFlower\(cell)", at: board.stone(cell),
                                scale: scale * 0.93)
                } else { floor.show("joyFlower\(cell)", false) }
            }
            let box = board.stone(post.box)
            floor.place("mailbox", of: GameArt.mailbox, "joyBox", at: box, scale: scale * 0.87)
            let letter = board.stone(post.carrying ? post.cell : post.letter)
            let bounce = reduced ? 0 : 3.8 * sin(.pi * min(1, post.wait / 0.26))
            let point = CGPoint(x: letter.x + (post.carrying ? 24 * scale : 0),
                                y: letter.y + (post.carrying ? -10 : 7 + bounce) * scale)
            front.place("letter", of: GameArt.mail, "joyLetter", at: point,
                        scale: scale * (post.carrying ? 0.54 : 1),
                        turn: post.carrying ? -0.18 : 0.12)
            let aim = post.carrying ? box : board.stone(post.letter)
            front.place("goal", of: ToyArt.twinkle, "joyGoal",
                        at: CGPoint(x: aim.x - 24 * scale, y: aim.y + (41+bounce) * scale),
                        scale: scale * 0.84)
        default: break
        }
    }
}
