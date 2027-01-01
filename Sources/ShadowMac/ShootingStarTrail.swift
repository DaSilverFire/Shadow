import AppKit

/// One reusable shooting star for the dot and the Living Desktop. The streamers
/// point back along the recent velocity. No positions or paths accumulate.
@MainActor
final class ShootingStarTrail {
    let layer = CAShapeLayer()
    private let wake = CALayer()
    private let body = CAShapeLayer()
    private let band = CAShapeLayer()
    private let star = CAShapeLayer()
    private let heart = CAShapeLayer()
    private let flecks = [CAShapeLayer(), CAShapeLayer(), CAShapeLayer()]

    private var last: CGPoint?
    private var stamp = 0.0
    private var moved = 0.0
    private var direction = CGPoint.zero
    private var origin = CGPoint.zero
    private var drift = 0.0
    private var distance = 0.0
    private var speed = 0.0
    private var power = 0.0
    private static let lifetime = 0.38
    var active: Bool { !layer.isHidden }

    static func clearance(_ radius: Double) -> Double {
        // A solitary cursor grows to 180% of its normal radius.
        max(16, 1.8 * radius + 7.9)
    }

    nonisolated static func points(_ count: Int, radius: Double) -> CGPath {
        let path = CGMutablePath()
        for i in 0 ..< count * 2 {
            let a = Double(i) * .pi / Double(count)
            let r = i.isMultiple(of: 2) ? radius : radius * (count == 5 ? 0.50 : 0.29)
            let p = CGPoint(x: sin(a) * r, y: cos(a) * r)
            if i == 0 { path.move(to: p) } else { path.addLine(to: p) }
        }
        path.closeSubpath()
        return path
    }

    private let edge = CGColor(srgbRed: 0.12, green: 0.09, blue: 0.22, alpha: 0.85)
    private let pearl = CGColor(srgbRed: 1, green: 0.98, blue: 0.86, alpha: 1)

    init() {
        layer.isHidden = true
        layer.addSublayer(wake)
        let arc = CGMutablePath()
        arc.move(to: CGPoint(x: -65, y: -2))
        arc.addQuadCurve(to: CGPoint(x: -1, y: 2.8), control: CGPoint(x: -27, y: 16))
        arc.addQuadCurve(to: CGPoint(x: -65, y: -2), control: CGPoint(x: -24, y: 7))
        arc.closeSubpath()
        body.path = arc
        body.lineWidth = 0.65
        body.strokeColor = edge
        wake.addSublayer(body)

        let ribbon = CGMutablePath()
        ribbon.move(to: CGPoint(x: -49, y: -5))
        ribbon.addQuadCurve(to: CGPoint(x: -2, y: 1), control: CGPoint(x: -19, y: 6))
        ribbon.addQuadCurve(to: CGPoint(x: -49, y: -5), control: CGPoint(x: -14, y: 0))
        ribbon.closeSubpath()
        band.path = ribbon
        band.strokeColor = edge
        band.lineWidth = 0.55
        band.fillColor = pearl
        wake.addSublayer(band)
        for (i, spark) in flecks.enumerated() {
            spark.path = Self.points(4, radius: i == 2 ? 2.7 : 3.7)
            spark.fillColor = pearl
            spark.strokeColor = edge
            spark.lineWidth = 0.5
            wake.addSublayer(spark)
        }
        star.path = Self.points(5, radius: 8.2)
        star.strokeColor = edge
        star.lineWidth = 1.4
        heart.path = Self.points(5, radius: 4.6)
        heart.fillColor = pearl
        layer.addSublayer(star)
        star.addSublayer(heart)
        for shape in [body, band, star, heart] + flecks { shape.lineJoin = .round }
    }

    func clear() {
        layer.removeAnimation(forKey: "fall")
        layer.isHidden = true
        last = nil
        speed = 0
        distance = 0
    }

    /// The room has its own simulation clock. The independent dot may stop
    /// receiving samples at rest, so Core Animation finishes the same short fall.
    @discardableResult
    func update(at point: CGPoint, now: Double, tint: CGColor, strength: Double,
                gap: Double, autonomous: Bool) -> Bool {
        guard point.x.isFinite, point.y.isFinite, now.isFinite else { clear(); return false }
        guard let last, now >= stamp else {
            clear()
            self.last = point
            stamp = now
            return false
        }
        let dx = point.x - last.x, dy = point.y - last.y
        let step = hypot(dx, dy)
        let dt = now - stamp
        if step > 135 || (dt > 0.125 && step >= 1) {
            clear()
            self.last = point
            stamp = now
            return false
        }
        if step < 1 {
            stamp = now
            guard active else { return false }
            let t = (now - moved) / Self.lifetime
            if t >= 1 { clear(); self.last = point }
            else if !autonomous {
                layer.position = position(t)
                layer.opacity = opacity(t)
            }
            return false
        }
        self.last = point
        moved = now
        stamp = now

        let fresh = !active
        let vx = dx / step, vy = dy / step
        let turning = direction.x * vx + direction.y * vy < -0.35
        let k = fresh || turning ? 1 : 1 - exp(-max(dt / 0.031, step / 15))
        let x = direction.x + k * (vx - direction.x)
        let y = direction.y + k * (vy - direction.y)
        let length = max(0.0001, hypot(x, y))
        direction = CGPoint(x: x / length, y: y / length)
        let impulse = min(1, step / max(dt, 1 / 240) / 400)
        speed += k * (impulse - speed)
        distance = (distance + step).truncatingRemainder(dividingBy: 144)
        let phase = distance * .pi / 72
        origin = CGPoint(x: point.x - direction.x * gap, y: point.y - direction.y * gap)
        // When a vertical stroke stops, drop outward so the star never falls
        // across the target while the person is about to click.
        drift = min(1, max(0, -direction.y * 2)) * (direction.x > 0 ? -22 : 22)
        power = min(1, strength)
        layer.position = origin
        layer.opacity = Float(power)
        layer.isHidden = false
        let stretch = 0.34 + 0.76 * speed
        wake.setAffineTransform(CGAffineTransform(rotationAngle: atan2(direction.y, direction.x))
            .scaledBy(x: stretch, y: 0.78 + 0.22 * speed))
        if fresh || star.fillColor != tint {
            body.fillColor = tint
            star.fillColor = tint
            flecks[1].fillColor = tint
            let c = tint.components ?? []
            let dark = c.count >= 3 && (0.21*c[0] + 0.72*c[1] + 0.07*c[2]) < 0.31
            for shape in [body, star, flecks[1]] { shape.strokeColor = dark ? pearl : edge }
        }
        star.setAffineTransform(CGAffineTransform(rotationAngle: 0.25 * sin(phase)))
        for (i, spark) in flecks.enumerated() {
            let w = phase + Double(i) * 2.1
            let twinkle = 0.82 + 0.18 * sin(w)
            spark.position = CGPoint(x: -17 - Double(i) * 15, y: (i == 1 ? -7.5 : 13) + cos(w) * 1.3)
            spark.setAffineTransform(CGAffineTransform(rotationAngle: 0.4 * sin(w))
                .scaledBy(x: twinkle / stretch, y: twinkle))
        }
        if autonomous { coast() }
        return true
    }

    private func position(_ t: Double) -> CGPoint {
        CGPoint(x: origin.x + drift * t * (2 - t), y: origin.y - 17 * t * t)
    }

    private func opacity(_ t: Double) -> Float {
        Float(power * (1 - t * t * (3 - 2 * t)))
    }

    private func coast() {
        let drop = CAKeyframeAnimation(keyPath: "position")
        let fade = CAKeyframeAnimation(keyPath: "opacity")
        let times = (0...6).map { Double($0) / 6 }
        drop.values = times.map { NSValue(point: position($0)) }
        fade.values = times.map { opacity($0) }
        let group = CAAnimationGroup()
        group.animations = [drop, fade]
        drop.duration = Self.lifetime
        fade.duration = Self.lifetime
        group.duration = Self.lifetime
        group.fillMode = .forwards
        group.isRemovedOnCompletion = false
        layer.add(group, forKey: "fall")
    }
}
