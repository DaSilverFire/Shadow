import AppKit

/// The loose ball in the Play window. It rolls over the same tilted floor that
/// Shadow walks on, so up and down the window is really away and toward. All
/// coordinates are local to the unflipped view. Nothing here touches the desktop.
struct Yarn {
    let radius = 19.7
    /// How much of the floor's depth is seen, from the camera's height.
    static let tilt = 0.309
    /// Where it meets the floor.
    private(set) var spot = CGPoint.zero
    /// Speed over the floor. Positive `dy` rolls up the window, away from us.
    private(set) var velocity = CGVector.zero
    private(set) var hop = 0.0
    private(set) var angle = 0.0
    private(set) var held = false
    private(set) var thread: [CGPoint] = []
    private(set) var bounds = CGRect.zero
    private var rising = 0.0
    private var prior = [CGPoint]()
    private var target = CGPoint.zero
    private var heldFor = 0.0
    // A flick can begin and end between two display ticks. Keep a single
    // filtered estimate from the local drag events until the ball is let go.
    // The spring remains in charge whenever it has seen the last sample.
    private struct Flick {
        var point: CGPoint
        var time: Double
        var speed = CGVector.zero
        var pending = false

        mutating func move(_ next: CGPoint, at t: Double) {
            let dt = max(1.0 / 500, t - time)
            let ease = 1 - exp(-dt / 0.055)
            speed.dx += ((next.x - point.x) / dt - speed.dx) * ease
            speed.dy += ((next.y - point.y) / (Yarn.tilt * dt) - speed.dy) * ease
            pending = pending || point != next
            point = next
            time = t
        }
    }
    private var flick: Flick?
    private var quiet = 0.0

    var center: CGPoint { CGPoint(x: spot.x, y: spot.y + (radius + hop) * 0.951) }
    var moving: Bool { held || quiet < 0.35 || speed > 0.5 || hop > 0 }
    var speed: Double { hypot(velocity.dx, velocity.dy) }
    func contains(_ p: CGPoint, includeThread: Bool = true) -> Bool {
        hypot(p.x - center.x, p.y - center.y) < radius + 14
            || (includeThread && thread.contains { hypot(p.x - $0.x, p.y - $0.y) < 12 })
    }
    /// Drop the tennis ball at the puppy's feet, with the same bounce as a throw.
    mutating func drop(from mouth: CGPoint, at feet: CGPoint, gently: Bool) {
        spot = inRoom(CGPoint(x: mouth.x, y: feet.y))
        hop = gently ? 0 : max(0, (mouth.y - spot.y) / 0.951 - radius)
        velocity = gently ? .zero : CGVector(dx: mouth.x > bounds.midX ? -85 : 85, dy: -64)
        quiet = 0
        rising = 0
        held = false
    }
    private func inRoom(_ p: CGPoint) -> CGPoint {
        CGPoint(x: min(bounds.maxX, max(bounds.minX, p.x)), y: min(bounds.maxY, max(bounds.minY, p.y)))
    }
    mutating func resize(_ area: CGRect, reset: Bool = false) {
        guard area.width > 80, area.height > 80 else { return }
        let was = bounds
        let wide = Double(area.width) - 2 * radius - 24
        let tall = Double(area.height) - 2 * radius - 26
        bounds = CGRect(x: radius + 8, y: 9, width: wide, height: tall)
        if was.isEmpty || reset {
            spot = CGPoint(x: area.width * 0.76, y: area.height * 0.27)
            angle = -0.27
            velocity = .zero
            held = false
        } else {
            spot = inRoom(
                CGPoint(
                    x: bounds.minX + (spot.x - was.minX) * bounds.width / was.width,
                    y: bounds.minY + (spot.y - was.minY) * bounds.height / was.height))
        }
        hop = 0
        rising = 0
        thread = (0...14).map { i in
            let t = Double(i)
            return CGPoint(x: spot.x + t * 4.6, y: spot.y + 2 + 3.4 * sin(t * 0.62))
        }
        prior = thread
        quiet = 0
    }
    /// `p` is where the pointer has hold of it, at its middle.
    mutating func pickUp(_ p: CGPoint, from press: CGPoint? = nil, at time: Double = 0) {
        flick = press.map { Flick(point: $0, time: time) }
        held = true
        heldFor = 0
        hop = 0
        rising = 0
        target = CGPoint(x: p.x, y: p.y - radius * 0.951)
        quiet = 0
    }
    mutating func drag(_ p: CGPoint, at time: Double? = nil) {
        guard held else { return }
        target = CGPoint(x: p.x, y: p.y - radius * 0.951)
        if let time { flick?.move(p, at: time) }
    }
    mutating func release(gently: Bool = false, at time: Double? = nil) {
        guard held else { return }
        held = false
        defer { flick = nil }
        if let flick, let time {
            let rest = max(0, time - flick.time)
            if flick.pending {
                // Consume the last unsampled position just once. In the
                // usual frame-by-frame case the spring has already done so.
                let end = inRoom(target)
                angle -= (end.x - spot.x + (end.y - spot.y) * 0.60) / radius
                spot = end
                if !thread.isEmpty { trail() }
                let coast = exp(-rest / 0.070)
                velocity = CGVector(dx: flick.speed.dx * coast, dy: flick.speed.dy * coast)
            }
            if rest >= 0.14 { velocity = .zero }
        }
        // Let go of slowly it stays put. Thrown, it goes no faster than a throw.
        let fast = speed
        let keep = gently || fast < 60 ? 0 : min(1, 1100 / fast)
        velocity.dx *= keep
        velocity.dy *= keep
        quiet = 0
    }
    private mutating func push(_ dx: Double, _ dy: Double, up: Double) {
        velocity.dx += dx
        velocity.dy += dy
        rising = max(rising, up)
        let fast = speed
        if fast > 1500 {
            velocity.dx *= 1500 / fast
            velocity.dy *= 1500 / fast
        }
        quiet = 0
    }
    mutating func place(at point: CGPoint) {
        let old = spot
        spot = inRoom(CGPoint(x: point.x, y: point.y - radius * 0.951))
        let offset = CGVector(dx: spot.x - old.x, dy: spot.y - old.y)
        thread = thread.map { inRoom(CGPoint(x: $0.x + offset.dx, y: $0.y + offset.dy)) }
        prior = thread
        held = false
        hop = 0
        rising = 0
        velocity = .zero
        quiet = 0
    }

    /// A keyboard or switch-control throw uses the same rolling and drag
    /// equations as a flick. Aim along the actual tilted play surface.
    mutating func aim(at point: CGPoint, gently: Bool) {
        guard !held else { return }
        let dx = point.x - spot.x, dy = (point.y - spot.y - radius * 0.951) / Self.tilt
        let distance = max(1, hypot(dx, dy))
        let travel = (gently ? 0.84 : 0.52) + min(0.78, max(0, distance - 520) / 1600)
        let speed = (distance + 46 / 1.05 * travel) * 1.05 / (1 - exp(-1.05 * travel)) - 46 / 1.05
        // A wide window can put the far target beyond an ordinary flick.
        // Use the solved velocity here. Hand throws retain their speed limit.
        velocity = CGVector(dx: dx / distance * speed, dy: dy / distance * speed)
        rising = max(rising, gently ? 0 : 104)
        quiet = 0
    }

    /// A paw came down. If it caught the ball, off it goes with a little hop.
    @discardableResult mutating func swat(at paw: CGPoint, way: CGVector, unit: Double, both: Bool) -> Bool
    {
        guard !held else { return false }
        let dx = spot.x - paw.x
        // The visible center sits a radius above the point on the floor. A
        // click directly on the ball must land even for the smallest paws.
        let direct = hypot(dx, center.y - paw.y) <= radius + 6
        let dy = direct ? center.y - paw.y : (spot.y - paw.y) / Self.tilt
        let gap = hypot(dx, dy)
        guard direct || gap < radius + 26 * unit + 8 else { return false }
        // Mostly the way the paw went, partly away from where it landed.
        let facing = hypot(way.dx, way.dy / Self.tilt)
        let part = gap > 4 ? 0.45 / gap : 0
        let x = way.dx / max(facing, 0.001) + dx * part
        let y = way.dy / Self.tilt / max(facing, 0.001) + dy * part
        let total = max(hypot(x, y), 0.001)
        let force = (760 + 160 * unit) * (both ? 1.4 : 1)
        velocity.dx *= 0.2
        velocity.dy *= 0.2
        push(x / total * force, y / total * force, up: 210)
        return true
    }
    /// Shadow walked into it. `chest` is the middle of him, moving over the floor.
    @discardableResult mutating func nudge(chest: CGPoint, velocity body: CGVector, reach: Double) -> Bool {
        guard !held, hop < radius * 1.5 else { return false }
        let dx = spot.x - chest.x
        let dy = (spot.y - chest.y) / Self.tilt
        let gap = max(hypot(dx, dy), 0.001)
        let near = reach + radius
        guard gap < near else { return false }
        let x = dx / gap
        let y = dy / gap
        spot = inRoom(CGPoint(x: spot.x + x * (near - gap), y: spot.y + y * (near - gap) * Self.tilt))
        let closing = (body.dx - velocity.dx) * x + (body.dy - velocity.dy) * y
        guard closing > 0 else { return false }
        push(x * closing * 1.12, y * closing * 1.12, up: closing > 500 ? 90 : 0)
        return closing > 40
    }
    mutating func step(elapsed: Double) {
        guard moving, !thread.isEmpty, elapsed > 0 else { return }
        if held { flick?.pending = false }
        var left = min(0.08, elapsed)
        while left > 1e-7 {
            let h = min(1.0 / 120.0, left)
            left -= h
            let before = spot
            if held {
                heldFor += h
                let take = max(1 - exp(-h / 0.035), min(1, heldFor / 0.3))
                spot = inRoom(
                    CGPoint(x: spot.x + (target.x - spot.x) * take, y: spot.y + (target.y - spot.y) * take))
                let ease = 1 - exp(-h / 0.06)
                velocity.dx += ((spot.x - before.x) / h - velocity.dx) * ease
                velocity.dy += ((spot.y - before.y) / Self.tilt / h - velocity.dy) * ease
            } else {
                let fast = speed
                let next = max(0, fast * exp(-1.05 * h) - 46 * h)
                let keep = fast > 0 ? next / fast : 0
                velocity.dx *= keep
                velocity.dy *= keep
                let goal = CGPoint(x: spot.x + velocity.dx * h, y: spot.y + velocity.dy * Self.tilt * h)
                spot = inRoom(goal)
                if goal.x != spot.x { velocity.dx *= -0.72 }
                if goal.y != spot.y { velocity.dy *= -0.72 }
                if hop > 0 || rising > 0 {
                    rising -= 1500 * h
                    hop += rising * h
                    if hop <= 0 {
                        hop = 0
                        rising = rising < -90 ? -rising * 0.42 : 0
                    }
                }
                quiet = next < 1 && hop == 0 ? quiet + h : 0
            }
            angle -= (spot.x - before.x + (spot.y - before.y) * 0.6) / radius
            trail()
        }
    }
    /// A short strip of thread. It follows the ball and settles the way it last rolled.
    private mutating func trail() {
        thread[0] = CGPoint(x: spot.x, y: spot.y + 1.5 + hop * 0.5)
        for i in 1..<thread.count {
            let at = thread[i]
            let former = prior[i]
            prior[i] = at
            thread[i].x += 0.80 * (at.x - former.x)
            thread[i].y += 0.80 * (at.y - former.y)
        }
        for _ in 0..<4 {
            for i in 1..<thread.count {
                let dx = thread[i].x - thread[i - 1].x
                let dy = thread[i].y - thread[i - 1].y
                let far = hypot(dx, dy)
                guard far > 5.0 else { continue }
                let first = i == 1 ? 0 : 0.42
                let adjust = 1 - 5.0 / far
                thread[i - 1].x += first * adjust * dx
                thread[i - 1].y += first * adjust * dy
                thread[i].x -= (1 - first) * adjust * dx
                thread[i].y -= (1 - first) * adjust * dy
                thread[i].x = max(bounds.minX - 24, min(bounds.maxX + 24, thread[i].x))
                thread[i].y = max(bounds.minY - 6, min(bounds.maxY + 34, thread[i].y))
            }
        }
        // A long throw can outrun the slack. Carry it along rather than stretch.
        for i in 1..<thread.count {
            let dx = thread[i].x - thread[i - 1].x
            let dy = thread[i].y - thread[i - 1].y
            let far = hypot(dx, dy)
            if far > 9 {
                thread[i] = CGPoint(x: thread[i - 1].x + dx * 9 / far, y: thread[i - 1].y + dy * 9 / far)
            }
        }
    }
}
