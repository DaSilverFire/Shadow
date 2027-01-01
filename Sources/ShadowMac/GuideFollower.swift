import AppKit
import ShadowCore

/// Normal desktop reactions, isolated from the main follower's input queue.
/// The renderer positions the resulting rig independently of the hotspot.
final class GuideFollower {
    private var owner: CatModel?
    private var engine: OpaquePointer?
    private var window = 0
    private var selecting = false
    private var lastTick: Double?
    private var sample = MouseSample()
    private var lastCenter: CGPoint?
    private var facing = 0.0

    deinit { sc_destroy(engine) }

    func reset() {
        sc_destroy(engine)
        engine = nil
        owner = nil
        window = 0
        lastTick = nil
        lastCenter = nil
        sample = MouseSample()
    }

    func note(_ event: NSEvent, target: Int, context: PointerGuide.Context?) {
        guard window > 0, window == target, context?.canReplacePointer == true,
              selecting == (context == .selection) else { return }
        sample.note(event)
    }

    func pose(model: CatModel, context: PointerGuide.Context, target: Int, mouse: CGPoint,
              screen: SCDisplay, options: SCOptions, buttons: UInt32, now: Double,
              nap: Double, world: SCWorld, center: CGPoint? = nil) -> SCPortrait? {
        guard context.canReplacePointer, target > 0, mouse.x.isFinite, mouse.y.isFinite, now.isFinite else {
            reset()
            return nil
        }
        let elapsed = now - (lastTick ?? now)
        if owner !== model || window != target || selecting != (context == .selection)
            || elapsed < 0 || elapsed > 0.25 {
            reset()
            guard let instance = sc_create(0) else { return nil }
            owner = model
            window = target
            selecting = context == .selection
            engine = instance
            sc_use_model(instance, model.motionHandle)
            sc_cursor_mode(instance, 2)
        }
        guard let engine else { return nil }
        lastTick = now
        sc_nap_after(engine, nap)
        // Only non-interactive background cues can cross this boundary.
        sc_tell(engine, SCWorld(tricks: 0, music: world.music, tired: world.tired, typed: 0))
        let pointer = SCPoint(x: mouse.x, y: -mouse.y)
        _ = sample.take(now: now, pointer: pointer, screen: screen, scale: 1,
                        hardwareButtons: buttons) { event in
            var input = event
            // A drag may have started before the guide opened. A hardware
            // hold can fill a missing press, but must not undo Control-click.
            if input.held == 0 && input.pressed == 0 { input.held = buttons & 7 }
            return sc_step(engine, options, input)
        }
        var pose = SCPortrait()
        sc_portrait(engine, &pose)
        pose.anchor = SCPoint()
        if !selecting, let center {
            // The path round a panel can be perpendicular to the actual
            // mouse travel. Keep real input for shake, drag and scroll, but
            // turn into the path during a stride. Never rotate a spin away.
            var goal = pose.yaw
            switch Clip(rawValue: pose.expressionClip) {
            case .walk, .run, .tiptoe, .trot, .canter, .quick, .idle, .sit:
                let dx = center.x - (lastCenter?.x ?? center.x)
                let dy = center.y - (lastCenter?.y ?? center.y)
                if hypot(dx, dy) > max(0.05, elapsed * 15) {
                    goal = atan2(dx, -dy)
                } else {
                    goal = atan2(mouse.x - center.x, center.y - mouse.y)
                }
            case .spin, .roll, .copter, .coin:
                facing = pose.yaw
            default: break
            }
            let dt = min(max(0, elapsed), 0.05)
            let turn = atan2(sin(goal - facing), cos(goal - facing))
            facing = lastCenter == nil ? goal : facing + max(-14 * dt, min(14 * dt, turn * (1 - exp(-dt / 0.060))))
            facing = atan2(sin(facing), cos(facing))
            pose.yaw = facing
            lastCenter = center
        }
        return pose
    }
}
