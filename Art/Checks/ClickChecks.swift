import AppKit
import ShadowCore

@testable import ShadowMac

/// The global monitor and the button poll can straddle a display refresh.
/// Use unposted AppKit events and count actual paw landings in the engine.
@MainActor enum ClickChecks {
    static func check() {
        let screen = SCDisplay(left: 0, top: 0, width: 1440, height: 900)
        let point = SCPoint(x: 622, y: 359)
        let buttons: [(CGMouseButton, CGEventType, CGEventType, UInt32, Clip)] = [
            (.left, .leftMouseDown, .leftMouseUp, 1, .left),
            (.right, .rightMouseDown, .rightMouseUp, 2, .right),
            (.center, .otherMouseDown, .otherMouseUp, 4, .both),
            (.left, .leftMouseDown, .leftMouseUp, 1, .right),
        ]
        for (button, down, up, bit, clip) in buttons {
            func event(_ kind: CGEventType) -> NSEvent {
                let cg = CGEvent(
                    mouseEventSource: nil, mouseType: kind, mouseCursorPosition: .zero,
                    mouseButton: button)!
                cg.flags = bit == 1 && clip == .right && kind == down ? .maskControl : []
                return NSEvent(cgEvent: cg)!
            }
            let press = event(down)
            let release = event(up)
            for hz in [30, 60, 120] {
                func replay(_ label: String, _ edges: [(Int, NSEvent)], poll: Range<Int>?, count: Int = 1) {
                    let engine = sc_create(109)!
                    defer { sc_destroy(engine) }
                    sc_cursor_mode(engine, 2)
                    var mouse = MouseSample()
                    var hits: [Int32] = []
                    for i in -10..<(2 * hz) {
                        for (index, edge) in edges where index == i { mouse.note(edge) }
                        let frame = mouse.take(
                            now: Double(i + 20) / Double(hz), pointer: point, screen: screen, scale: 1,
                            hardwareButtons: poll.map { $0.contains(i) ? bit : 0 }
                        ) { sc_step(engine, sc_defaults(), $0) }
                        if frame.rings.0.age == 0 { hits.append(frame.clip) }
                    }
                    precondition(
                        hits == Array(repeating: clip.rawValue, count: count),
                        "\(label) at \(hz) Hz expected \(count) × \(clip), saw \(hits)")
                    precondition(mouse.held == 0)
                }
                let one = [(1, press), (4, release)]
                replay("poll leads", one, poll: 0..<3)
                replay("monitor leads", one, poll: 2..<5)
                replay("monitor delayed past release", one, poll: 0..<1)
                replay("short click", [(1, press), (1, release)], poll: 2..<3)
                replay("duplicate down", [(1, press), (2, press), (4, release)], poll: 1..<4)
                replay("missed up", [(1, press)], poll: 1..<4)
                replay("Play", one, poll: nil)
                replay(
                    "two clicks, no poll between", one + [(4, event(down)), (7, event(up))],
                    poll: 0..<7, count: 2)
                replay(
                    "two clicks in a slow refresh",
                    [(1, press), (1, release), (1, event(down)), (1, event(up))], poll: 0..<0, count: 2)
                replay("already held on resume", [], poll: 0..<4, count: 0)
            }
        }
        // A lagging poll must not turn a real drag into a second click or
        // leave the paw gripping the note if the release went to another app.
        let drag = sc_create(220)!
        defer { sc_destroy(drag) }
        var mouse = MouseSample()
        mouse.note(
            NSEvent.mouseEvent(
                with: .leftMouseDown, location: .zero, modifierFlags: [],
                timestamp: 1, windowNumber: 0, context: nil, eventNumber: 1,
                clickCount: 1, pressure: 1)!)
        for i in 0..<96 {
            let frame = mouse.take(
                now: 1 + Double(i) / 120, pointer: SCPoint(x: point.x + 2 * Double(i), y: point.y),
                screen: screen, scale: 1, hardwareButtons: (1..<35).contains(i) ? 1 : 0
            ) { input in
                precondition(input.pressed == (i == 0 ? 1 : 0))
                precondition(input.held == (i < 35 ? 1 : 0))
                return sc_step(drag, sc_defaults(), input)
            }
            if i == 34 { precondition(frame.holding == Int32(SCHoldNote.rawValue)) }
            // The grip eases open after the button is up.
            if i == 95 { precondition(frame.holding == Int32(SCHoldNothing.rawValue)) }
        }
        print("Checked one paw landing per press, Control-click, short taps and intentional double-clicks")
    }
}
