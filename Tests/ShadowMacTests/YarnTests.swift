import AppKit
import XCTest

@testable import ShadowMac

final class YarnTests: XCTestCase {
    let stage = CGRect(x: 0, y: 0, width: 860, height: 491)
    private func settle(_ yarn: inout Yarn, limit: Int = 900) -> Int {
        var n = 0
        while yarn.moving && n < limit {
            yarn.step(elapsed: 1.0 / 60.0)
            XCTAssertTrue(yarn.bounds.insetBy(dx: -0.01, dy: -0.01).contains(yarn.spot))
            XCTAssertTrue(yarn.thread.allSatisfy { $0.x.isFinite && $0.y.isFinite })
            for (a, b) in zip(yarn.thread, yarn.thread.dropFirst()) {
                XCTAssertLessThan(hypot(a.x - b.x, a.y - b.y), 9.01)
            }
            n += 1
        }
        return n
    }
    func testCarryThrowAndRest() {
        var yarn = Yarn()
        yarn.resize(stage)
        let first = yarn.center
        XCTAssertTrue(yarn.contains(first))
        yarn.pickUp(first)
        // It comes to the hand quickly and then stays with it.
        for i in 1...30 {
            yarn.drag(CGPoint(x: first.x - Double(i) * 14, y: first.y + 60))
            yarn.step(elapsed: 1.0 / 60.0)
        }
        XCTAssertEqual(yarn.center.x, first.x - 420, accuracy: 6)
        XCTAssertGreaterThan(yarn.speed, 700)
        yarn.release()
        XCTAssertLessThanOrEqual(yarn.speed, 1100.001)
        XCTAssertLessThan(yarn.velocity.dx, 0)
        var bounced = false
        for _ in 0..<60 {
            yarn.step(elapsed: 1.0 / 60.0)
            bounced = bounced || yarn.velocity.dx > 0
        }
        XCTAssertTrue(bounced)
        XCTAssertLessThan(settle(&yarn), 400)
        XCTAssertEqual(yarn.speed, 0, accuracy: 1)
        yarn.resize(stage, reset: true)
        XCTAssertEqual(first, yarn.center)
        // Put down rather than thrown.
        yarn.pickUp(first)
        for _ in 0..<40 { yarn.step(elapsed: 1.0 / 60.0) }
        yarn.release()
        XCTAssertEqual(yarn.speed, 0)
    }
    func testPawsAndChest() {
        var yarn = Yarn()
        yarn.resize(stage)
        let at = yarn.spot
        let right = CGVector(dx: 1, dy: 0)
        XCTAssertFalse(yarn.swat(at: CGPoint(x: at.x - 90, y: at.y), way: right, unit: 1, both: false))
        XCTAssertTrue(yarn.swat(at: CGPoint(x: at.x - 24, y: at.y), way: right, unit: 1, both: false))
        XCTAssertEqual(yarn.speed, 920, accuracy: 1)
        yarn.step(elapsed: 1.0 / 60.0)
        XCTAssertGreaterThan(yarn.hop, 0)
        _ = settle(&yarn)
        XCTAssertEqual(yarn.hop, 0)
        // Walking into it moves it aside. Standing next to it does not.
        yarn.resize(stage, reset: true)
        let still = CGPoint(x: yarn.spot.x - 60, y: yarn.spot.y)
        XCTAssertFalse(yarn.nudge(chest: still, velocity: .zero, reach: 15))
        let close = CGPoint(x: yarn.spot.x - 30, y: yarn.spot.y)
        XCTAssertTrue(yarn.nudge(chest: close, velocity: CGVector(dx: 300, dy: 0), reach: 15))
        XCTAssertGreaterThan(yarn.velocity.dx, 300)
        XCTAssertGreaterThanOrEqual(hypot(yarn.spot.x - close.x, yarn.spot.y - close.y), 34)
        // Nothing can knock it out of his paws.
        yarn.pickUp(yarn.center)
        XCTAssertFalse(yarn.swat(at: yarn.spot, way: right, unit: 1, both: true))
        XCTAssertFalse(yarn.nudge(chest: close, velocity: CGVector(dx: 900, dy: 0), reach: 40))
    }
}
