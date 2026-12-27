import AppKit
import ShadowCore

/// Two transparent layers surround the live model. Light and shadow
/// create the fold without a desktop texture or screen capture.
final class RoamArt {
    let back = ToyLayer(frame: .zero)
    let front = ToyLayer(frame: .zero)
    private var paper: RaisedPaper?
    init() {
        RaisedPaper.prepare()
        for layer in [back, front] {
            layer.clipsToBounds = true
            layer.setAccessibilityElement(false)
        }
    }
    func clear() {
        paper?.clear()
        paper = nil
        for layer in [back, front] { layer.removeFromSuperview() }
    }

    private static func ellipse(
        _ c: CGContext, _ x: Double, _ y: Double, _ rx: Double, _ ry: Double, _ rgb: Int, _ a: Double = 1
    ) {
        c.setFillColor(
            CGColor(
                srgbRed: Double(rgb >> 16 & 255) / 255,
                green: Double(rgb >> 8 & 255) / 255, blue: Double(rgb & 255) / 255, alpha: a))
        c.fillEllipse(in: CGRect(x: x - rx, y: y - ry, width: 2 * rx, height: 2 * ry))
    }
    // The two ends stay pinned to the work-area boundary. Scaling the
    // contour from its edge lets it shorten as a window covers the paper.
    private static func edge(_ depth: Double) -> CGPath {
        let p = CGMutablePath()
        for i in 0...68 {
            let v = Double(i) / 34 - 1
            let q = 1 - v * v
            let lift = q * q * (1 - 0.19 * v)
            let point = CGPoint(x: 108 * lift * depth, y: -108 * v)
            if i == 0 { p.move(to: point) } else { p.addLine(to: point) }
        }
        return p
    }
    private static let seam = CGRect(x: 0, y: -109, width: 120, height: 218)
    private static let shade = ToyArt.picture(seam) { c in
        for i in 0..<9 {
            c.setFillColor(CGColor(srgbRed: 0.095, green: 0.063, blue: 0.153, alpha: 0.054))
            c.addPath(edge(1.07 - Double(i) * 0.074))
            c.fillPath()
        }
    }
    private static let folded = ToyArt.picture(seam) { c in
        c.setFillColor(CGColor(srgbRed: 0.59, green: 0.59, blue: 0.65, alpha: 1))
        c.addPath(edge(0.78))
        c.fillPath()
        for i in 0..<22 {
            let k = Double(i) / 21
            let t = 0.13 + 0.80 * k * k
            c.setFillColor(
                CGColor(
                    srgbRed: 0.979 - 0.389 * t, green: 0.97 - 0.38 * t,
                    blue: 0.925 - 0.275 * t, alpha: 0.52))
            c.addPath(edge(0.76 - 0.64 * k))
            c.fillPath()
        }
        c.setFillColor(CGColor(srgbRed: 0.095, green: 0.063, blue: 0.153, alpha: 0.24))
        c.addPath(edge(0.135))
        c.fillPath()
        for (width, gray, alpha, depth) in [(1.95, 1.0, 0.90, 0.77), (1.3, 0.11, 0.24, 0.12)] {
            c.setLineWidth(width)
            c.setStrokeColor(CGColor(gray: gray, alpha: alpha))
            c.addPath(edge(depth))
            c.strokePath()
        }
    }
    private static let ripple = ToyArt.picture(CGRect(x: -74, y: -39, width: 148, height: 78)) { c in
        for i in 0..<10 {
            let q = Double(i) / 9
            ellipse(c, 6, -(7 + 4 * q), 46 * (0.76 + 0.53 * q), 16 * (0.71 + 0.44 * q), 0x19132a, 0.024)
        }
        // Two peaks over the ears and two fine trailing creases.
        for i in 0..<9 {
            let q = Double(i) / 8
            let ridge = CGMutablePath()
            for n in 0...48 {
                let x = Double(n) / 24 - 1
                func peak(_ at: Double) -> Double {
                    let d = (x - at) * 4.5
                    return 1 / pow(1 + d * d, 2)
                }
                let lift = 0.88 + 0.53 * peak(-0.36) + 0.48 * peak(0.36)
                let point = CGPoint(
                    x: 46 * (x * (1.08 - q * 0.52) - 0.086 * q), y: 16 * (1 - x * x) * lift * (1 - 0.22 * q)
                )
                if n == 0 { ridge.move(to: point) } else { ridge.addLine(to: point) }
            }
            for n in (0...24).reversed() {
                let x = Double(n) / 12 - 1
                ridge.addLine(
                    to: CGPoint(
                        x: 46 * (x * (1.08 - q * 0.52) - 0.086 * q),
                        y: -16 * (1 - x * x) * (0.88 - q * 1.22)))
            }
            c.addPath(ridge)
            c.setFillColor(CGColor(gray: 1, alpha: 0.037))
            c.fillPath()
        }
        for sign in [-1.0, 1.0] {
            c.setLineWidth(1.35)
            c.setStrokeColor(CGColor(gray: sign > 0 ? 1 : 0.10, alpha: 0.18))
            c.move(to: CGPoint(x: -35, y: sign * 11))
            c.addQuadCurve(to: CGPoint(x: -65, y: sign * 3), control: CGPoint(x: -52, y: sign * 14))
            c.strokePath()
        }
    }

    /// The ball has its own trajectory. Close the last few points of the gap
    /// with the solved forepaws, including the easing in and out of a swat.
    static func atPaw(
        _ ball: CGPoint, root: CGPoint, pose: SCPortrait, elapsed: Double,
        radius: Double
    ) -> CGPoint {
        let gap = min(abs(elapsed - 0.66), abs(elapsed - 2.65))
        guard gap < 0.24, pose.poolCount >= 6, radius > 0 else { return ball }
        let u = 1 - gap / 0.24
        let amount = u * u * (3 - 2 * u)
        let c = cos(pose.yaw)
        let s = sin(pose.yaw)
        return withUnsafeBytes(of: pose.pools) { bytes in
            let coordinates = bytes.bindMemory(to: Float.self)
            func paw(_ id: Int) -> CGPoint {
                let x = Double(coordinates[5 * id])
                let y = Double(coordinates[5 * id + 1])
                let z = Double(coordinates[5 * id + 2])
                let up = (x * s + y * c) * sin(pose.elevation) + z * cos(pose.elevation)
                return CGPoint(x: root.x + (x * c - y * s) * pose.span, y: root.y + up * pose.span)
            }
            let a = paw(3)
            let b = paw(5)
            let da = hypot(a.x - ball.x, a.y - ball.y)
            let db = hypot(b.x - ball.x, b.y - ball.y)
            let blend = 1 / (1 + exp((db - da) / (radius * 0.2)))
            let point = CGPoint(x: a.x + (b.x - a.x) * blend, y: a.y + (b.y - a.y) * blend)
            let reach = hypot(point.x - ball.x, point.y - ball.y)
            let pull = amount * max(0, 1 - radius * 0.96 / max(0.1, reach))
            return CGPoint(x: ball.x + (point.x - ball.x) * pull, y: ball.y + (point.y - ball.y) * pull)
        }
    }

    func paint(_ f: SCRoamFrame, pose: SCPortrait, family: PetSpecies, root: CGPoint, in area: CGRect,
               longEars: Bool = false, covers: [SCDisplay]? = nil, live: Bool = false) {
        for plane in [back, front] {
            if plane.frame != area { plane.frame = area }
            plane.trim("", to: 0)
        }
        let p = CGPoint(x: root.x - area.minX, y: root.y - area.minY)
        let k = f.size / 108
        let sign = f.direction
        if f.air > 0.01, f.air < f.size {
            let v = min(1, f.air / f.size)
            back.place(
                "shadow", of: ToyArt.shade, "air", at: CGPoint(x: p.x, y: p.y - f.air),
                scale: k * (1.3 - v * 0.42), opacity: 0.75 * (1 - v))
        }
        var lit = false
        if f.activity == SCRoamDive || f.activity == SCRoamUnder || f.activity == SCRoamEmerge {
            if paper == nil { paper = RaisedPaper(back: back, front: front) }
            lit = paper?.draw(f, family: family, longEars: longEars, at: p,
                              scale: Double(back.window?.backingScaleFactor ?? 2), covers: covers, live: live) == true
        }
        if !lit { paper?.clear() }
        // Retain a small fallback on systems without the lighting pipeline.
        if !lit && f.ripple > 0.002 {
            let step = sin(f.age * 16)
            let y = p.y + f.size * (0.21 - 0.023 * step)
            back.place(
                "ripple", of: Self.ripple, "ripple", at: CGPoint(x: p.x, y: y),
                scale: k * (1 - 0.076 * step), wide: 1 + 0.116 * step, flipped: sign < 0, opacity: f.ripple)
        }
        if !lit && f.fold > 0.001 {
            let edge = CGPoint(x: sign < 0 ? 0 : area.width, y: p.y + f.size * 0.24)
            let tall = 0.89 + 0.12 * f.fold
            back.place(
                "shade", of: Self.shade, "shadeEdge", at: edge, scale: k * tall,
                wide: f.fold / tall, flipped: sign > 0, opacity: f.fold)
            front.place(
                "paper", of: Self.folded, "fold", at: edge, scale: k * tall,
                wide: f.fold / tall, flipped: sign > 0, opacity: min(1, f.fold * 3))
        }
        var contact = p
        if f.play > 0, let toy = f.toyKind {
            var spot = CGPoint(x: p.x + f.toy.x - f.anchor.x, y: p.y - f.toy.y + f.anchor.y)
            if toy == .ball {
                spot = Self.atPaw(spot, root: p, pose: pose, elapsed: f.elapsed, radius: 15 * k)
            } else if toy == .bubbles || toy == .feather {
                let extra = max(0, 1 - abs(f.toy.x - f.anchor.x) / (0.87 * f.size))
                spot.x += f.direction * 36 * k * extra
                spot.y += k * 5 * extra
            }
            let border = (toy == .box ? 82.0 : 20.0) * k
            spot.x = min(area.width - border, max(border, spot.x))
            spot.y = min(area.height - border, max(min(17 * k, border), spot.y))
            contact = spot
            draw(toy, family: family, f, at: spot, scale: k)
        }
        if f.contact > 0.005 {
            for n in 0..<6 {
                let angle = Double(n) * .pi / 3 + 0.25
                let d = f.size * (0.35 - 0.14 * f.contact)
                let s = CGPoint(x: contact.x + d * cos(angle), y: contact.y + d * sin(angle))
                front.place(
                    "spark", of: ToyArt.twinkle, "spark\(n)", at: s,
                    scale: k * (0.37 + f.contact * 0.23), turn: angle, opacity: f.contact)
            }
        }
    }

    private func draw(
        _ toy: PlayItem, family: PetSpecies, _ f: SCRoamFrame, at pt: CGPoint, scale k: Double
    ) {
        let a = f.play
        let t = f.elapsed
        let right = f.direction > 0
        func shadow(_ point: CGPoint, _ size: Double, _ alpha: Double = 1) {
            back.place("shadow", of: ToyArt.shade, "shade", at: point, scale: k * size, opacity: alpha * a)
        }
        switch toy {
        case .ball:
            shadow(CGPoint(x: pt.x, y: pt.y - 14 * k - f.arc), 0.55, 1 / (1 + f.arc * 7 / f.size))
            front.place(
                "ball", of: family.canine ? ToyArt.tennis : ToyArt.yarn, "ball", at: pt,
                scale: k * 0.76, turn: -f.beat, opacity: a)
        case .food:
            shadow(pt, 0.49)
            let portion = min(2, Int(f.beat * 3))
            let snack = CGPoint(x: pt.x + k * sin(t * 16) * f.beat, y: pt.y + 4 * k)
            front.place(
                "food", of: ToyArt.snack(family, part: portion), "food", at: snack,
                scale: k * 0.92, flipped: right, opacity: a)
        case .bubbles:
            for n in 0..<3 {
                let offset = Double(n)
                let x = pt.x + f.direction * k * (offset * 22 + 5 * sin(t * 4 + offset))
                let y = pt.y + k * offset * (14 + 8 * cos(3 * t + offset))
                let pop = max(0, min(1, (4.52 - offset * 0.18 - t) * 12))
                let spot = CGPoint(x: x, y: y)
                front.place(
                    "soap", of: ToyArt.soap, "soap\(n)", at: spot,
                    scale: k * (0.78 - offset * 0.15) * (1.2 - 0.2 * pop), opacity: pop * a)
                if pop < 1, t < 4.85 - offset * 0.18 {
                    front.place(
                        "shine", of: ToyArt.twinkle, "shine\(n)", at: spot, scale: 0.68 * k,
                        opacity: a * (1 - pop))
                }
            }
        case .mouse:
            shadow(CGPoint(x: pt.x, y: pt.y - 12 * k), 0.68)
            front.place(
                "mouse", of: ToyArt.mouse(at: t*1.43), "mouse", at: pt,
                scale: k * 0.72, flipped: right, turn: 0.035 * sin(t * 23), opacity: a)
        case .feather:
            front.place(
                "feather", of: ToyArt.plume, "feather", at: pt,
                scale: k * 0.82, flipped: !right, turn: 0.36 * sin(f.age * 5), opacity: a)
        case .laser:
            back.place(
                "laser", of: ToyArt.laser, "laser", at: pt, scale: k * (1 + 0.08 * f.beat), opacity: a)
        case .butterfly:
            for side in [-1.0, 1.0] {
                front.place(
                    "wing", of: ToyArt.wing, side < 0 ? "left" : "right", at: pt,
                    scale: k, wide: side * (0.23 + abs(f.beat) * 0.72), opacity: a)
            }
            front.place("body", of: ToyArt.body, "body", at: pt, scale: k, opacity: a)
        case .box:
            let tilt = 0.045 * sin(20 * t) * f.contact
            let scale = k * (0.88 + 0.12 * a)
            shadow(pt, 1.8)
            back.place("box", of: ToyArt.boxBack, "back", at: pt, scale: scale, turn: tilt, opacity: a)
            // The pet crosses the near flap at takeoff and again when leaving.
            let plane = t > 1 && t < 4.07 ? front : back
            plane.place("box", of: ToyArt.boxFront, "flap", at: pt, scale: scale, turn: tilt, opacity: a)
        }
    }
}
