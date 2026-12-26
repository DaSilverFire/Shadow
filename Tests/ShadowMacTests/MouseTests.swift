import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// Local, unposted event objects for the same translation used by both views.
/// These tests never move the cursor or send events to another application.
final class MouseTests: XCTestCase {
    let screen = SCDisplay(left: 0, top: 0, width: 1300, height: 820)
    let pt = SCPoint(x: 645, y: 391)
    private func mouse(_ kind: CGEventType, _ button: CGMouseButton) throws -> NSEvent {
        let event = try XCTUnwrap(
            CGEvent(
                mouseEventSource: nil, mouseType: kind,
                mouseCursorPosition: .zero, mouseButton: button))
        return try XCTUnwrap(NSEvent(cgEvent: event))
    }

    func testActionsOnShortClicks() throws {
        let checks: [(CGEventType, CGEventType, CGMouseButton, UInt32, Clip)] = [
            (.leftMouseDown, .leftMouseUp, .left, 1, .left),
            (.rightMouseDown, .rightMouseUp, .right, 2, .right),
            (.otherMouseDown, .otherMouseUp, .center, 4, .both),
        ]
        for (down, up, button, bit, clip) in checks {
            var sample = MouseSample()
            let c = try XCTUnwrap(sc_create(19))
            defer { sc_destroy(c) }
            sample.note(try mouse(down, button))
            XCTAssertEqual(sample.held, bit)
            sample.note(try mouse(up, button))
            let input = sample.take(now: 0.1, pointer: pt, screen: screen, scale: 1, hardwareButtons: 0)
            XCTAssertEqual(input.pressed, bit)
            XCTAssertEqual(input.held, 0)
            XCTAssertEqual(sc_step(c, sc_defaults(), input).clip, clip.rawValue)
            XCTAssertEqual(sample.take(now: 0.2, pointer: pt, screen: screen, scale: 1).pressed, 0)
        }
    }

    func testDragAndWheelDirections() throws {
        var sample = MouseSample()
        let c = try XCTUnwrap(sc_create(20))
        defer { sc_destroy(c) }
        sample.note(try mouse(.leftMouseDown, .left))
        _ = sc_step(c, sc_defaults(), sample.take(now: 0, pointer: pt, screen: screen, scale: 1))
        // Whatever is dragged, he holds on to it, and never to a ball.
        var f = SCOutput()
        for i in 1...60 {
            let drag = sample.take(
                now: Double(i) / 120, pointer: SCPoint(x: 645 + Double(i) * 3, y: 420), screen: screen, scale: 1)
            f = sc_step(c, sc_defaults(), drag)
            XCTAssertNotEqual(f.clip, Clip.carry.rawValue)
        }
        XCTAssertEqual(f.clip, Clip.grip.rawValue)
        XCTAssertEqual(f.holding, Int32(SCHoldNote.rawValue))
        let released = sample.take(now: 0.9, pointer: pt, screen: screen, scale: 1, hardwareButtons: 0)
        XCTAssertNotEqual(sc_step(c, sc_defaults(), released).clip, Clip.carry.rawValue)
        for value: Int32 in [-6, 6] {
            sc_reset(c)
            let cg = try XCTUnwrap(
                CGEvent(
                    scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
                    wheel1: value, wheel2: 0, wheel3: 0))
            sample.note(try XCTUnwrap(NSEvent(cgEvent: cg)))
            let next = sample.take(now: 1, pointer: pt, screen: screen, scale: 1)
            let f = sc_step(c, sc_defaults(), next)
            XCTAssertEqual(f.clip, Clip.roll.rawValue)
            // Positive is down the page, which is a negative wheel event.
            XCTAssertLessThan(next.scroll * Double(value), 0)
            XCTAssertEqual(sample.take(now: 1.02, pointer: pt, screen: screen, scale: 1).scroll, 0)
        }
        let keyboard: NSEvent.EventTypeMask = [.keyUp, .keyDown, .flagsChanged]
        XCTAssertTrue(MouseSample.mask.intersection(keyboard).isEmpty)
    }

    func testCompleteDragBetweenTicks() throws {
        var sample = MouseSample()
        let c = try XCTUnwrap(sc_create(1236))
        defer { sc_destroy(c) }
        sc_cursor_mode(c, 2)
        for (kind, x) in [
            (CGEventType.leftMouseDown, 120.0), (.leftMouseDragged, 210.0), (.leftMouseUp, 274.0),
        ] {
            let cg = try XCTUnwrap(
                CGEvent(
                    mouseEventSource: nil, mouseType: kind,
                    mouseCursorPosition: CGPoint(x: x, y: 88), mouseButton: .left))
            sample.note(try XCTUnwrap(NSEvent(cgEvent: cg)))
        }
        let input = sample.take(now: 2, pointer: pt, screen: screen, scale: 1, hardwareButtons: 0)
        XCTAssertEqual(input.held, 0)
        XCTAssertEqual(input.pressed, 1)  // one click, however far it went
        let answer = sc_step(c, sc_defaults(), input)
        XCTAssertEqual(answer.clip, Clip.left.rawValue)
        XCTAssertEqual(answer.holding, Int32(SCHoldNothing.rawValue))
        let released = sample.take(now: 2.70, pointer: pt, screen: screen, scale: 1)
        XCTAssertEqual(released.pressed, 0)
        _ = sc_step(c, sc_defaults(), released)
        XCTAssertNotEqual(
            sc_step(c, sc_defaults(), sample.take(now: 3.5, pointer: pt, screen: screen, scale: 1)).clip,
            Clip.carry.rawValue)
    }

    /// Every event in a burst counts, including the glide after a flick.
    func testWheelAddsUp() throws {
        var sample = MouseSample()
        for value: Int32 in [-4, -9, -2] {
            let cg = try XCTUnwrap(
                CGEvent(
                    scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: value, wheel2: 0,
                    wheel3: 0))
            sample.note(try XCTUnwrap(NSEvent(cgEvent: cg)))
        }
        let input = sample.take(now: 1, pointer: pt, screen: screen, scale: 1)
        XCTAssertGreaterThan(input.scroll, 14)
    }

    /// The pointer's dot and a landing paw sit where the mouse is.
    func testMarksFollowTheEngine() throws {
        let c = try XCTUnwrap(sc_create(3))
        defer { sc_destroy(c) }
        sc_cursor_mode(c, 2)
        let far = SCDisplay(left: -4000, top: -4000, width: 9000, height: 9000)
        var f = SCOutput()
        for i in 0..<60 {
            f = sc_step(
                c, sc_defaults(),
                SCInput(
                    now: Double(i) / 120, pointer: pt, screen: far, scale: 1, held: 0,
                    pressed: i == 30 ? 1 : 0,
                    scroll: 0, hold: 0, trail: nil, trailCount: 0))
        }
        let ring = try XCTUnwrap(PointerMark.active(f).first { $0.age >= 0 })
        XCTAssertEqual(ring.at.x, pt.x, accuracy: 0.001)
        XCTAssertEqual(ring.at.y, pt.y, accuracy: 0.001)
        XCTAssertEqual(hypot(ring.way.x, ring.way.y), 1, accuracy: 0.001)
        let view = PointerMark(frame: NSRect(x: 0, y: 0, width: 200, height: 200))
        view.update(f) { CGPoint(x: $0.x - 600, y: 200 - ($0.y - 300)) }
    }

    /// The dot is on the very point a click goes to, at every size and wherever he is.
    func testDotMarksTheClick() throws {
        let model = try TestCat.model()
        for scale in [1.0, Desktop.onMenu] {
            let c = try XCTUnwrap(sc_create(5))
            defer { sc_destroy(c) }
            sc_use_model(c, model.handle)
            sc_cursor_mode(c, 2)
            let display = Display(frame: CGRect(x: -200, y: -100, width: 1600, height: 1000))
            let stage = StageView(frame: CGRect(origin: .zero, size: display.frame.size))
            let dot = try XCTUnwrap(stage.subviews.compactMap { $0 as? PointerDot }.first)
            let disc = try XCTUnwrap(dot.layer?.sublayers?.first)
            // Over him, and under what he says.
            let order = stage.subviews.map { String(describing: type(of: $0)) }
            XCTAssertEqual(order, ["Keyboard", "PointerMark", "CatView", "PointerDot", "SpeechBubble"])
            var options = sc_defaults()
            options.size *= scale
            var portrait = SCPortrait()
            for i in 0..<240 {
                let t = Double(i) / 120
                // A jump he has to run after, then a rest.
                let mouse = CGPoint(x: t < 0.5 ? 40 : 900.5, y: t < 0.5 ? 300 : 512.25)
                let f = sc_step(
                    c, options,
                    SCInput(
                        now: 1 + t, pointer: SCPoint(x: mouse.x, y: -mouse.y), screen: display.limits, scale: 1,
                        held: 0, pressed: 0, scroll: 0, hold: 0, trail: nil, trailCount: 0))
                sc_portrait(c, &portrait)
                stage.show(model, portrait, f, dotted: true, place: display.local)
                XCTAssertFalse(disc.isHidden)
                XCTAssertEqual(disc.position.x + display.frame.minX, mouse.x, accuracy: 0.26)
                XCTAssertEqual(disc.position.y + display.frame.minY, mouse.y, accuracy: 0.26)
                XCTAssertGreaterThanOrEqual(disc.affineTransform().a, 1)
                XCTAssertLessThanOrEqual(disc.affineTransform().a, 1.5)
            }
            XCTAssertEqual(disc.affineTransform().a, 1, accuracy: 0.001)
            // The arrow is there. Two of them would only confuse.
            stage.show(model, portrait, SCOutput(), dotted: false, place: display.local)
            XCTAssertTrue(disc.isHidden)
        }
    }

    /// Between two displays each shows its own part of him, at one and the same place.
    func testMixedScaleSeam() throws {
        let left = Display(frame: CGRect(x: -1600, y: 0, width: 1600, height: 950))
        let right = Display(frame: CGRect(x: 0, y: -100, width: 1512, height: 982))
        for step in -80...80 {
            let p = SCPoint(x: Double(step) * 0.5 - 0.23, y: -194.345)
            let a = left.local(p), b = right.local(p)
            XCTAssertEqual(a.x + left.frame.minX, b.x + right.frame.minX, accuracy: 0.0001)
            XCTAssertEqual(a.y + left.frame.minY, b.y + right.frame.minY, accuracy: 0.0001)
            XCTAssertEqual(a.x + left.frame.minX, p.x, accuracy: 0.0001)
            XCTAssertEqual(a.y + left.frame.minY, -p.y, accuracy: 0.0001)
        }
    }
}
