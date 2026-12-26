import XCTest

@testable import ShadowMac

/// The Dock takes the pointer the moment it arrives, so what counts is always being
/// a mouse report ahead of it, at any speed, from anywhere, on any side.
final class DockTests: XCTestCase {
    /// The screenshot tool needs the pointer. A prompt doesn't, however high up it is.
    func testOnlyWhatLiesOverAWholeDisplayTakesOver() {
        let displays = [CGRect(x: 0, y: 0, width: 1800, height: 1169), CGRect(x: 1800, y: 200, width: 1280, height: 720)]
        func takes(_ level: Int, _ box: CGRect) -> Bool { Surroundings.takesOver(level: level, box: box, displays: displays) }
        XCTAssertTrue(takes(1498, displays[0]))
        XCTAssertTrue(takes(1498, displays[1]))
        XCTAssertTrue(takes(1498, displays[0].union(displays[1])))
        // For Touch ID, for a password, and an app that lives around the camera.
        XCTAssertFalse(takes(1000, CGRect(x: 770, y: 254, width: 260, height: 273)))
        XCTAssertFalse(takes(1000, CGRect(x: 770, y: 246, width: 260, height: 400)))
        XCTAssertFalse(takes(2_147_483_629, CGRect(x: 588, y: 0, width: 624, height: 320)))
        // Mission Control and Notification Center are as large, but not above menus.
        XCTAssertFalse(takes(20, displays[0]))
        XCTAssertFalse(takes(101, displays[0]))
        XCTAssertFalse(takes(1498, .zero))
        XCTAssertGreaterThan(CompanionPanel.pointerLevel.rawValue, 1498)
        XCTAssertLessThan(CompanionPanel.besideLevel.rawValue, Surroundings.ordinary)
    }
    private let screen = CGRect(x: 0, y: 0, width: 1800, height: 1169)
    private struct Place {
        let side: DockWatch.Side
        let rect: CGRect
        let hides: Bool
    }
    private var places: [Place] {
        [
            Place(side: .bottom, rect: CGRect(x: 400, y: 1085, width: 1000, height: 84), hides: false),
            Place(side: .bottom, rect: CGRect(x: 46, y: 1169, width: 1707, height: 0), hides: true),
            Place(side: .left, rect: CGRect(x: 0, y: 200, width: 84, height: 700), hides: false),
            Place(side: .left, rect: CGRect(x: 0, y: 200, width: 0, height: 700), hides: true),
            Place(side: .right, rect: CGRect(x: 1716, y: 200, width: 84, height: 700), hides: false),
            Place(side: .right, rect: CGRect(x: 1800, y: 200, width: 0, height: 700), hides: true),
        ]
    }
    private func arrived(_ p: CGPoint, _ place: Place) -> Bool {
        guard place.hides else { return place.rect.contains(p) }
        switch place.side {
        case .left: return p.x <= 0.5
        case .right: return p.x >= 1799.5
        default: return p.y >= 1168.5
        }
    }

    func testAlwaysAheadOfTheDock() {
        var visits = 0
        for place in places {
            let goal = CGPoint(
                x: place.hides && place.side == .left
                    ? 0 : place.hides && place.side == .right ? 1800 : place.rect.midX,
                y: place.hides && place.side == .bottom ? 1169 : place.rect.midY)
            for rate in [60.0, 125, 240, 1000] {
                for top in [40.0, 300, 1200, 4000, 9000] {
                    for start in [
                        CGPoint(x: 900, y: 500), CGPoint(x: 620, y: 300), CGPoint(x: 1200, y: 760),
                    ] {
                        var watch = DockWatch()
                        watch.dock = place.rect
                        watch.side = place.side
                        let length = hypot(goal.x - start.x, goal.y - start.y)
                        var gone = 0.0
                        var speed = 0.0
                        var now = 10.0
                        var ready = false
                        // A hand gets up to speed over about a tenth of a second.
                        while true {
                            let k = min(1, gone / length)
                            let p = CGPoint(
                                x: min(1800, max(0, start.x + (goal.x - start.x) * k)),
                                y: min(1169, max(0, start.y + (goal.y - start.y) * k)))
                            let before = ready
                            ready = watch.approach(p, display: screen, now: now)
                            if arrived(p, place) {
                                XCTAssertTrue(before, "\(place) at \(rate) Hz and \(top) pt/s")
                                XCTAssertTrue(ready)
                                visits += 1
                                break
                            }
                            if k >= 1 { break }
                            speed = min(top, speed + top / rate * 10)
                            gone += speed / rate
                            now += 1 / rate
                        }
                    }
                }
            }
        }
        XCTAssertEqual(visits, places.count * 4 * 5 * 3)
    }

    func testKeepsOutOfTheWay() {
        for place in places {
            var watch = DockWatch()
            watch.dock = place.rect
            watch.side = place.side
            var now = 3.0
            // Ordinary work in the middle of the screen never reserves anything.
            for i in 0..<4000 {
                let a = Double(i) * 0.021
                let p = CGPoint(x: 900 + 420 * sin(a), y: 520 + 260 * cos(a * 1.31))
                XCTAssertFalse(watch.approach(p, display: screen, now: now))
                now += 1.0 / 125
            }
            // After a visit it lets go within a third of a second.
            _ = watch.approach(CGPoint(x: place.rect.midX, y: place.rect.midY), display: screen, now: now)
            XCTAssertTrue(watch.near)
            for _ in 0..<42 {
                now += 1.0 / 125
                _ = watch.approach(CGPoint(x: 900, y: 500), display: screen, now: now)
            }
            XCTAssertFalse(watch.near)
        }
    }

    /// The Dock follows the pointer to another display when it pushes on that edge.
    func testEdgeOfADisplayWithoutTheDock() {
        var watch = DockWatch()
        watch.dock = CGRect(x: 400, y: 1085, width: 1000, height: 84)
        watch.side = .bottom
        let other = CGRect(x: -1600, y: 100, width: 1600, height: 950)
        XCTAssertFalse(watch.approach(CGPoint(x: -800, y: 700), display: other, now: 1))
        XCTAssertTrue(watch.approach(CGPoint(x: -800, y: 1048), display: other, now: 2))
    }

    /// The system's answer has the shape this code expects, on the Mac it runs on.
    func testReadsTheRealDock() throws {
        let screen = try XCTUnwrap(NSScreen.screens.first).frame
        let area = CGRect(x: 0, y: 0, width: screen.width, height: screen.height)
        let around = Surroundings()
        _ = around.isAtDock(CGPoint(x: area.midX, y: area.maxY - 100), display: area, now: 50)
        guard !around.watch.dock.isNull else { throw XCTSkip("No Dock here") }
        let all = NSScreen.screens.map {
            CGRect(x: $0.frame.minX, y: screen.maxY - $0.frame.maxY, width: $0.frame.width, height: $0.frame.height)
                .insetBy(dx: -2, dy: -2)
        }
        XCTAssertTrue(all.contains { $0.intersects(around.watch.dock.insetBy(dx: -1, dy: -1)) })
    }
}
