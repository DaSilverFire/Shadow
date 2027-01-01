import Foundation
import ShadowCore

/// Passive motion for surfaces where only pointer position is available.
/// No clicks, wheel events or keyboard input are needed here.
final class SelectionMotion {
    // The core borrows its model, including any custom animation actor.
    private var owner: CatModel?
    private var engine: OpaquePointer?
    private var previous = CGPoint.zero
    private var stamp: Double?
    private var speed = 0.0
    private var yaw = 0.0
    private var heading = 0.0
    private var clip = Clip.idle
    private var phase = 0.0

    deinit { sc_destroy(engine) }

    func reset() {
        guard owner != nil else { return }
        sc_destroy(engine)
        engine = nil
        owner = nil
        stamp = nil
        speed = 0
        clip = .idle
        phase = 0
    }

    func pose(
        model: CatModel, at point: CGPoint, center: CGPoint, size: Double,
        held: Bool, now: Double, reduced: Bool
    ) -> SCPortrait {
        let rest = center.x < point.x ? 0.57 : -0.57
        guard !reduced, now.isFinite, point.x.isFinite, point.y.isFinite else {
            if owner != nil { reset() }
            return model.portrait(.idle, phase: 0.1, yaw: rest, size: size)
        }
        let elapsed = now - (stamp ?? now)
        if owner !== model || elapsed < 0 || elapsed > 0.25 {
            reset()
            owner = model
            engine = sc_create(0)
            sc_use_model(engine, model.motionHandle)
            heading = rest
            yaw = rest
        }
        guard let engine else {
            return model.portrait(.idle, phase: now.truncatingRemainder(dividingBy: 4) / 4, yaw: rest, size: size)
        }
        if let stamp, now > stamp {
            advance(to: point, rest: rest, size: max(1, size), held: held, dt: now - stamp)
        }
        previous = point
        stamp = now
        var options = sc_defaults()
        options.size = size
        _ = sc_act(engine, options, clip.rawValue, phase, SCPoint(), yaw, now)
        var pose = SCPortrait()
        sc_portrait(engine, &pose)
        return pose
    }

    private func advance(to point: CGPoint, rest: Double, size: Double, held: Bool, dt: Double) {
        let dx = point.x - previous.x, dy = point.y - previous.y
        let distance = hypot(dx, dy)
        // Smooth in pet lengths per second and bound a missed sample. Use
        // different start/stop thresholds to avoid flapping on slow drags.
        let rate = min(10, distance / (size * dt))
        speed += (rate - speed) * (1 - exp(-dt / 0.045))
        let moving = speed > ((clip == .walk || clip == .run) ? 0.10 : 0.22)
        let running = speed > (clip == .run ? 2.3 : 3.1)
        let next: Clip = moving ? (running ? .run : .walk) : (held ? .grip : .idle)

        // AppKit y increases upwards. The model looks down at yaw zero
        // and to screen right at pi/2. Ease across the ±pi seam.
        if !moving {
            heading = rest
        } else if distance > 0.08 {
            heading = atan2(dx, -dy)
        }
        let angle = atan2(sin(heading - yaw), cos(heading - yaw))
        let limit = 11 * min(dt, 0.05)
        yaw += min(limit, max(-limit, angle * (1 - exp(-dt / 0.085))))
        yaw = atan2(sin(yaw), cos(yaw))

        // sc_act eases the joint transforms on clip changes. Carry the
        // foot clock across walk/run, and brace quietly on a stationary hold.
        if next != clip && !moving { phase = 0 }
        clip = next
        let cycles: Double
        switch clip {
        case .walk: cycles = min(3.1, max(0.62, speed / 0.55))
        case .run: cycles = min(4.1, max(2.0, speed / 1.2))
        case .grip: cycles = 0.72 / clip.seconds
        default: cycles = 1 / clip.seconds
        }
        phase = (phase + min(dt, 0.06) * cycles).truncatingRemainder(dividingBy: 1)
    }
}
