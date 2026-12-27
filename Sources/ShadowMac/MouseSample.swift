import AppKit
import ShadowCore

/// What the mouse has done since the last refresh. Button edges, wheel travel and
/// the time of the latest movement, then forgotten. Both our own window and the
/// read-only desktop observer use this same translation.
struct MouseSample {
    static let mask: NSEvent.EventTypeMask = [
        .leftMouseDown, .rightMouseDown, .otherMouseDown,
        .leftMouseUp, .rightMouseUp, .otherMouseUp,
        .mouseMoved, .leftMouseDragged, .rightMouseDragged, .otherMouseDragged, .scrollWheel,
    ]
    private(set) var held: UInt32 = 0
    private var newHolds: UInt32 = 0
    private var controlClick = false
    private var presses: UInt32 = 0
    private var nextPresses: UInt32 = 0
    private var wheel = 0.0
    private var trail: [SCSample] = []

    private mutating func press(_ button: UInt32, control: Bool = false) {
        guard held & button == 0 else { return }
        if button == 1 { controlClick = control }
        let logical: UInt32 = control ? 2 : button
        // Two real down/up pairs can arrive in a single slow refresh.
        // The engine takes one edge per button per step.
        if newHolds & button != 0 { nextPresses |= presses & logical }
        held |= button
        newHolds |= button
        presses |= logical
    }

    mutating func note(_ event: NSEvent) {
        switch event.type {
        case .leftMouseDown:
            // Control-click is a right click everywhere else on the Mac.
            press(1, control: event.modifierFlags.contains(.control))
        case .rightMouseDown:
            press(2)
        case .otherMouseDown where event.buttonNumber == 2:
            press(4)
        case .leftMouseUp: held &= ~1
        case .rightMouseUp: held &= ~2
        case .otherMouseUp where event.buttonNumber == 2: held &= ~4
        case .scrollWheel:
            // Report travel down the page as positive. A wheel with detents
            // counts lines, so give each about the height of a few of them.
            let unit = event.hasPreciseScrollingDeltas ? 1.0 : 40.0
            let dx = event.scrollingDeltaX * unit
            let dy = event.scrollingDeltaY * unit
            wheel -= abs(dy) >= abs(dx) ? dy : dx
        case .mouseMoved, .leftMouseDragged, .rightMouseDragged, .otherMouseDragged:
            // Outside our own windows an event is already in screen coordinates.
            let p =
                event.window.map { $0.convertPoint(toScreen: event.locationInWindow) }
                ?? event.locationInWindow
            if trail.count == Int(SCTrailCount) { trail.removeFirst() }
            trail.append(SCSample(at: event.timestamp, p: SCPoint(x: p.x, y: -p.y)))
        default: break
        }
    }

    /// Everything since the last refresh. `step` is handed the input while the
    /// path is still valid. `place` converts a screen position to the engine's.
    mutating func take(
        now: Double, pointer: SCPoint, screen: SCDisplay, scale: Double,
        hardwareButtons: UInt32? = nil, hold: SCHold = SCHoldNothing,
        place: ((SCPoint) -> SCPoint)? = nil, step: (SCInput) -> SCOutput
    ) -> SCOutput {
        var path = trail
        trail.removeAll(keepingCapacity: true)
        if let place { for i in path.indices { path[i].p = place(path[i].p) } }
        var input = take(
            now: now, pointer: pointer, screen: screen, scale: scale, hardwareButtons: hardwareButtons,
            hold: hold)
        return path.withUnsafeBufferPointer { points in
            input.trail = points.baseAddress
            input.trailCount = Int32(points.count)
            return step(input)
        }
    }

    mutating func take(
        now: Double, pointer: SCPoint, screen: SCDisplay, scale: Double,
        hardwareButtons: UInt32? = nil, hold: SCHold = SCHoldNothing
    ) -> SCInput {
        // The engine also treats a rising held bit as a click. Only a down event
        // can start a hold. The poll can end an older one if we missed its up,
        // but may be a refresh ahead of or behind a new press.
        if let hardwareButtons { held &= hardwareButtons | newHolds }
        newHolds = 0
        // A held Control-click still reports the physical left button. Keep its
        // logical button consistent with the edge until release. Otherwise the
        // engine sees a left and a right press together and raises both paws.
        if held & 1 == 0 { controlClick = false }
        let down = controlClick ? (held & ~1) | 2 : held
        let result = SCInput(
            now: now, pointer: pointer, screen: screen, scale: scale,
            held: down, pressed: presses, scroll: wheel, hold: Int32(hold.rawValue), trail: nil,
            trailCount: 0)
        presses = nextPresses
        nextPresses = 0
        wheel = 0
        return result
    }
}
