import AppKit
import ShadowCore
import XCTest
@testable import ShadowMac

/// Local, unposted events. These tests do not interact with macOS dialogs.
final class GuideFollowerTests: XCTestCase {
    private let area = CGRect(x: 0, y: 0, width: 1800, height: 1169)
    private let box = CGRect(x: 695, y: 352.5, width: 410, height: 464)
    private let screen = SCDisplay(left: 0, top: -1169, width: 1800, height: 1169)
    private let follower = GuideFollower()

    private func frame(_ context: PointerGuide.Context, _ time: Double, _ x: Double = 900,
                       buttons: UInt32 = 0, target: Int = 73) throws -> SCPortrait {
        try XCTUnwrap(follower.pose(model: TestCat.model(), context: context, target: target,
            mouse: CGPoint(x: x, y: 570), screen: screen,
            options: SCOptions(size: 66, speed: 1, sensitivity: 1, idleDelay: 2),
            buttons: buttons, now: time, nap: 120, world: SCWorld()))
    }

    private func wheel() throws -> NSEvent {
        let event = try XCTUnwrap(CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
                                          wheel1: 35, wheel2: 0, wheel3: 0))
        return try XCTUnwrap(NSEvent(cgEvent: event))
    }

    func testCrossingAnAlertFollowsItsOutsideEdge() throws {
        for hz in [30, 60, 120] {
            var track = DialogTrack()
            var previous: CGPoint?
            for i in 0...(hz * 4) {
                let t = Double(i) / Double(hz)
                let p = t < 1 ? CGPoint(x: i % 2 == 0 ? 899 : 901, y: box.midY)
                    : t < 2.5 ? CGPoint(x: 1060, y: box.midY) : CGPoint(x: 935, y: box.minY + 10)
                let q = try XCTUnwrap(track.follow(p, around: box, in: area, size: 66, now: t, reduced: false))
                XCTAssertFalse(box.insetBy(dx: -55, dy: -55).contains(q))
                if let previous {
                    XCTAssertLessThanOrEqual(hypot(q.x-previous.x, q.y-previous.y), 1320 / Double(hz) + 0.01)
                }
                if t < 1 { XCTAssertLessThan(q.x, box.minX) }
                if t > 2.2 && t < 2.5 { XCTAssertGreaterThan(q.x, box.maxX) }
                if t > 3.75 { XCTAssertLessThan(q.y, box.minY) }
                previous = q
            }
        }
    }

    func testDialogOnScreenEdgeAndReducedMotion() throws {
        for offset in [-1800.0, 0] {
            let area = self.area.offsetBy(dx: offset, dy: 0)
            for dx in [0.0, 1390] {
                let box = CGRect(x: area.minX + dx, y: 0, width: 410, height: 464)
                var track = DialogTrack()
                for i in 0..<180 {
                    let mouse = CGPoint(x: box.minX + Double(i * 3 % 410), y: box.maxY - Double(i * 2))
                    let spot = try XCTUnwrap(track.follow(mouse, around: box, in: area, size: 66,
                                                          now: Double(i) / 60, reduced: false))
                    XCTAssertTrue(area.insetBy(dx: 52, dy: 52).contains(spot))
                    XCTAssertFalse(box.insetBy(dx: -52, dy: -52).contains(spot))
                }
            }
        }
        var track = DialogTrack()
        for x in [780.0, 1020] {
            let spot = try XCTUnwrap(track.follow(CGPoint(x: x, y: box.midY), around: box,
                                                  in: area, size: 66, now: x / 10000, reduced: true))
            XCTAssertEqual(spot.x < box.minX, x < box.midX)
        }
    }

    func testRealPointerReactionsOnBothSurfaces() throws {
        for route in [PointerGuide.Context.dialog(box), .selection] {
            follower.reset()
            var walking = Set<Data>()
            for tick in 0..<60 {
                let p = try frame(route, 10 + Double(tick)/60, 745 + 5 * Double(tick))
                if [Clip.walk,.run,.tiptoe,.trot,.canter,.quick].contains(where: { $0.rawValue == p.expressionClip }) {
                    walking.insert(withUnsafeBytes(of: p.skin) { Data($0) })
                }
            }
            XCTAssertGreaterThan(walking.count, 10)
            follower.reset()
            _ = try frame(route, 20)
            for kind in [CGEventType.leftMouseDown, .leftMouseUp] {
                let event = try XCTUnwrap(CGEvent(mouseEventSource: nil, mouseType: kind,
                                                   mouseCursorPosition: .zero, mouseButton: .left))
                follower.note(try XCTUnwrap(NSEvent(cgEvent: event)), target: 73, context: route)
            }
            XCTAssertEqual(try frame(route, 20.016).expressionClip, Clip.left.rawValue)
            follower.reset()
            _ = try frame(route, 30, 740)
            for tick in 1...30 {
                let p = try frame(route, 30 + Double(tick)/60, 740 + 6 * Double(tick), buttons: 1)
                if tick == 30 { XCTAssertEqual(p.expressionClip, Clip.grip.rawValue) }
            }
            follower.reset()
            _ = try frame(route, 40)
            follower.note(try wheel(), target: 73, context: route)
            XCTAssertEqual(try frame(route, 40.016).expressionClip, Clip.roll.rawValue)
        }
    }

    func testTurnsAlongTheSafePathAndSettlesTowardThePointer() throws {
        let model = try TestCat.model()
        let context = PointerGuide.Context.dialog(box)
        var last = 0.0
        for i in 0...100 {
            let center = CGPoint(x: box.minX - 74, y: box.midY + Double(min(i, 45) - 45) * 3)
            let pose = try XCTUnwrap(follower.pose(model: model, context: context, target: 12,
                mouse: CGPoint(x: 745 + Double(min(i, 45)) * 2, y: box.midY),
                screen: screen, options: sc_defaults(), buttons: 0, now: 2 + Double(i)/60,
                nap: 90, world: SCWorld(), center: center))
            if i > 0 {
                let turn = pose.yaw - last
                XCTAssertLessThanOrEqual(abs(atan2(sin(turn),cos(turn))), 14.001 / 60)
            }
            if i == 45 { XCTAssertEqual(abs(pose.yaw), .pi, accuracy: 0.02) }
            if i == 100 { XCTAssertEqual(pose.yaw, .pi / 2, accuracy: 0.02) }
            last = pose.yaw
        }
    }

    func testNoInputCarriedAcrossWindowsOrSecureTransitions() throws {
        let alert = PointerGuide.Context.dialog(box)
        _ = try frame(alert, 1)
        for other in [PointerGuide.Context.systemOnly, .field, .selection] {
            follower.note(try wheel(), target: 73, context: other)
        }
        follower.note(try wheel(), target: 99, context: alert)
        XCTAssertEqual(try frame(alert, 1.01).expressionClip, Clip.idle.rawValue)
        follower.note(try wheel(), target: 73, context: alert)
        XCTAssertEqual(try frame(alert, 1.02, target: 91).expressionClip, Clip.idle.rawValue)
        follower.note(try wheel(), target: 91, context: alert)
        XCTAssertEqual(try frame(.selection, 1.03, target: 91).expressionClip, Clip.idle.rawValue)
        for route in [PointerGuide.Context.field, .systemOnly] {
            XCTAssertNil(follower.pose(model: try TestCat.model(), context: route, target: 91,
                mouse: .zero, screen: screen, options: sc_defaults(), buttons: 1, now: 1.04,
                nap: 120, world: SCWorld()))
        }
        follower.note(try wheel(), target: 91, context: .selection)
        XCTAssertEqual(try frame(.selection, 1.05, target: 91).expressionClip, Clip.idle.rawValue)
    }
}
