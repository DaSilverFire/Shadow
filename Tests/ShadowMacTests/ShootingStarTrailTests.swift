import AppKit
import XCTest
@testable import ShadowMac

final class ShootingStarTrailTests: XCTestCase {
    func testStyleAndRoomRoundTripsKeepOlderReadersCompatible() throws {
        let enc = JSONEncoder(), dec = JSONDecoder()
        for trail in CursorDetails.Trail.allCases {
            var dot = DotStyle().colored(.plum)
            dot.details = CursorDetails(shape: .heart, animation: .pulse, trail: trail, click: .star)
            let data = try enc.encode(dot)
            XCTAssertEqual(try dec.decode(DotStyle.self, from: data), dot)
            let obj = try XCTUnwrap(JSONSerialization.jsonObject(with: data) as? [String: Any])
            let fx = try XCTUnwrap(obj["ornaments"] as? [String: Any])
            XCTAssertEqual(fx["trail"] as? String, trail == .shootingStar ? "Off" : trail.rawValue)
            XCTAssertEqual(fx["shootingStar"] as? Bool, trail == .shootingStar ? true : nil)
        }
        for trail in TrailKind.allCases {
            var room = LivingLayout.preview()
            room.cursor = CursorFinish(trail: trail, click: .paw, tint: 0xfd93fb, intensity: 0.5)
            let data = try enc.encode(room)
            XCTAssertEqual(try dec.decode(LivingLayout.self, from: data), room)
            let obj = try XCTUnwrap(JSONSerialization.jsonObject(with: data) as? [String: Any])
            let fx = try XCTUnwrap(obj["cursor"] as? [String: Any])
            XCTAssertEqual(fx["trail"] as? String, trail == .shootingStar ? "Off" : trail.rawValue)
            XCTAssertEqual(fx["shootingStar"] as? Bool, trail == .shootingStar ? true : nil)
        }
    }

    @MainActor func testFallClearsTheHotspotAndExpires() throws {
        let star = ShootingStarTrail()
        let target = CGPoint(x: 140, y: 110)
        let ink = LivingInk.color(0xffba40)
        for i in 0..<36 {
            let angle = Double(i) * .pi / 18
            let start = CGPoint(x: target.x + cos(angle)*8, y: target.y + sin(angle)*8)
            star.clear()
            func frame(_ p: CGPoint, _ t: Double) {
                star.update(at: p, now: t, tint: ink, strength: 0.6, gap: 16, autonomous: false)
            }
            frame(start, 0)
            XCTAssertFalse(star.active)
            frame(target, 0.02)
            let origin = star.layer.position
            XCTAssertEqual(hypot(origin.x - target.x, origin.y - target.y), 16, accuracy: 0.01)
            var alpha: Float = 0.6
            for j in 0..<38 {
                frame(target, 0.02 + Double(j)/100)
                let p = star.layer.position
                XCTAssertGreaterThan(hypot(p.x - target.x, p.y - target.y), 14)
                XCTAssertLessThanOrEqual(star.layer.opacity, alpha)
                XCTAssertTrue(star.active)
                alpha = star.layer.opacity
            }
            frame(target, 0.41)
            XCTAssertFalse(star.active)
        }
    }

    @MainActor func testLivingTrailClearsOnReduceMotionAndJumps() {
        let fx = CursorFinish(trail: .shootingStar, click: .stars, tint: 0x80eeaa, intensity: 1)
        let ink = LivingInk(frame: CGRect(x: 0, y: 0, width: 480, height: 200))
        func frame(_ x: Int, _ tick: Int, reduce: Bool = false, click: Bool = false) {
            ink.update(at: CGPoint(x: x, y: 90), click: click, now: Double(tick)/60, style: fx, reduced: reduce)
        }
        frame(100, 0)
        frame(108, 1)
        XCTAssertTrue(ink.animating)
        frame(320, 2)
        XCTAssertFalse(ink.animating)
        frame(330, 3, click: true)
        XCTAssertTrue(ink.animating)
        frame(331, 4, reduce: true)
        XCTAssertFalse(ink.animating)
        frame(335, 5)
        XCTAssertFalse(ink.animating)
        frame(350, 6)
        XCTAssertTrue(ink.animating)
        frame(350, 40)
        XCTAssertFalse(ink.animating)
        XCTAssertNil(ink.hitTest(.zero))
    }

    @MainActor func testIndependentCursorReusesLayersAndAutomaticallyFades() throws {
        let fx = CursorAccents()
        var style = DotStyle()
        for trail in [CursorDetails.Trail.sparkle, .shootingStar, .prints, .shootingStar] {
            style.details.trail = trail
            style.details.click = .heart
            for tick in 0..<720 {
                let t = Double(tick)/120
                let point = CGPoint(x: 120 + 100 * sin(5*t), y: 92 + 74 * cos(5*t))
                fx.visit(point, style: style, click: tick.isMultiple(of: 72), scale: 2, time: t)
            }
            XCTAssertLessThanOrEqual(fx.root.sublayers?.count ?? 0, 22)
            if trail == .shootingStar {
                let star = try XCTUnwrap(fx.root.sublayers?.first)
                let fade = try XCTUnwrap(star.animation(forKey: "fall") as? CAAnimationGroup)
                XCTAssertEqual(fade.duration, 0.38)
                XCTAssertEqual(fade.fillMode, .forwards)
                XCTAssertFalse(fade.isRemovedOnCompletion)
            }
        }
        XCTAssertEqual(fx.madeClicks, 40)
        fx.stop()
        XCTAssertFalse(fx.active)
        XCTAssertTrue(fx.root.isHidden)
    }
}
