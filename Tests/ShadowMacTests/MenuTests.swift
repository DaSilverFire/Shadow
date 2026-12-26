import CoreGraphics
import XCTest

@testable import ShadowMac

/// He makes himself small on a menu, wherever it came from, and on nothing else.
final class MenuTests: XCTestCase {
    private let bar = CGRect(x: 0, y: 0, width: 1800, height: 39)
    private typealias Window = MenuWatch.Window
    private let menu = Window(level: MenuWatch.level, box: CGRect(x: 425, y: 320, width: 287, height: 352))
    /// Menu windows have a wide border of nothing. This is the part that shows.
    private func shown(_ box: CGRect) -> CGRect { box.insetBy(dx: 75, dy: 78) }
    private func ready(_ raised: [Int: Window]) -> MenuWatch {
        var watch = MenuWatch()
        XCTAssertTrue(watch.isDue(now: 0, under: 0, level: 0, moving: false))
        watch.update(now: 0, raised: raised, bar: bar)
        XCTAssertTrue(watch.open.isEmpty)
        return watch
    }

    func testMenuComesWithAClick() {
        let always = [1: Window(level: 24, box: bar), 2: Window(level: 101, box: CGRect(x: 900, y: 500, width: 90, height: 90))]
        var watch = ready(always)
        XCTAssertFalse(watch.isDue(now: 9, under: 1, level: 24, moving: true))
        watch.pressed(now: 10, onBar: false, raised: always)
        XCTAssertFalse(watch.isDue(now: 10.02, under: 1, level: 24, moving: true))
        XCTAssertTrue(watch.isDue(now: 10.06, under: 1, level: 24, moving: true))
        watch.update(now: 10.06, raised: always, bar: bar)
        XCTAssertTrue(watch.open.isEmpty)
        var raised = always
        raised[3] = menu
        watch.update(now: 10.12, raised: raised, bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [3])
        // It is looked at for as long as it is up, however long after the click.
        XCTAssertFalse(watch.isDue(now: 14.0, under: 3, level: 101, moving: true) && watch.isExpecting(now: 14))
        XCTAssertTrue(watch.isDue(now: 14.0, under: 3, level: 101, moving: true))
        // A click on it opens a submenu. Both count, and the first isn't taken for old.
        watch.pressed(now: 15, onBar: false, raised: raised)
        raised[4] = Window(level: 101, box: CGRect(x: 640, y: 350, width: 260, height: 300))
        watch.update(now: 15.1, raised: raised, bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [3, 4])
        watch.update(now: 16, raised: always, bar: bar)
        XCTAssertTrue(watch.open.isEmpty)
        XCTAssertFalse(watch.isDue(now: 30, under: 2, level: 101, moving: true)) // there all along
    }

    /// One opened from the keyboard is noticed as soon as the pointer is on it.
    func testMenuWithoutAClick() {
        var watch = ready([:])
        XCTAssertTrue(watch.isDue(now: 5, under: 7, level: 101, moving: true))
        watch.update(now: 5, raised: [7: menu], bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [7])
    }

    /// Our own menus are up before we hear of them.
    func testOwnMenu() {
        var watch = ready([:])
        let own = Window(level: 101, box: menu.box, own: true)
        watch.pressed(now: 5, onBar: false, raised: [9: own])
        watch.update(now: 5.05, raised: [9: own], bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [9])
    }

    func testPanelsOfTheMenuBar() {
        let control = Window(level: 25, box: CGRect(x: 1430, y: 39, width: 360, height: 520))
        let centre = Window(level: 23, box: CGRect(x: 0, y: 0, width: 1800, height: 1169))
        let badge = Window(level: 25, box: CGRect(x: 1500, y: 4, width: 60, height: 30))
        let banner = Window(level: 25, box: CGRect(x: 1430, y: 300, width: 340, height: 80))
        var watch = ready([:])
        watch.pressed(now: 5, onBar: true, raised: [:])
        let raised = [1: control, 2: centre, 3: badge, 4: banner]
        watch.update(now: 5.1, raised: raised, bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [1])
        // It can stay up. A click somewhere else doesn't change what it is.
        watch.pressed(now: 9, onBar: false, raised: raised)
        watch.update(now: 9.1, raised: raised, bar: bar)
        XCTAssertEqual(Set(watch.open.keys), [1])
        // The same windows after a click elsewhere are none of ours to judge.
        var other = ready([:])
        other.pressed(now: 5, onBar: false, raised: [:])
        other.update(now: 5.1, raised: raised, bar: bar)
        XCTAssertTrue(other.open.isEmpty)
        // Nor is something that turns up long after the click.
        var late = ready([:])
        late.pressed(now: 5, onBar: true, raised: [:])
        late.update(now: 7, raised: raised, bar: bar)
        XCTAssertTrue(late.open.isEmpty)
    }

    func testOnlyOnTheMenu() {
        var watch = ready([:])
        watch.pressed(now: 5, onBar: false, raised: [:])
        watch.update(now: 5.1, raised: [3: menu], bar: bar)
        var asked = 0
        func small(_ x: Double, _ y: Double) -> Bool {
            watch.holds(CGPoint(x: x, y: y), bar: bar) {
                asked += 1
                return self.shown(self.menu.box).contains($0)
            }
        }
        XCTAssertTrue(small(560, 450) && small(501, 399) && small(630, 590))
        XCTAssertTrue(small(497, 394))  // the corner it was clicked open at
        XCTAssertFalse(small(470, 450) || small(560, 625) || small(560, 380))
        asked = 0
        XCTAssertFalse(small(1200, 800) || small(100, 100) || small(560, 10))
        XCTAssertEqual(asked, 0)  // costs nothing anywhere else
        // Below the menu bar, he waits on the title that was clicked.
        let file = Window(level: 101, box: CGRect(x: 615, y: -39, width: 287, height: 420))
        watch.pressed(now: 8, onBar: true, raised: [:])
        watch.update(now: 8.1, raised: [5: file], bar: bar)
        let visible = CGRect(x: 690, y: 39, width: 137, height: 264)
        let on = { (x: Double, y: Double) in watch.holds(CGPoint(x: x, y: y), bar: self.bar) { visible.contains($0) } }
        XCTAssertTrue(on(700, 18) && on(720, 80))
        XCTAssertFalse(on(1100, 18) || on(640, 80) || on(720, 330))
    }
}

/// What goes on around him, as far as a Mac tells.
final class WorldTests: XCTestCase {
    func testOnlyPlayersAreMusic() {
        for name in [
            "com.apple.Music", "com.spotify.client", "com.google.Chrome.helper", "com.apple.WebKit.GPU",
            "org.videolan.vlc",
        ] { XCTAssertTrue(MusicWatch.isPlayer(name), name) }
        // These have their sound on all day, whether anything can be heard or not.
        for name in [
            "com.bitgapp.eqmac", "com.Roblox.RobloxStudio", "us.zoom.xos", "com.apple.FaceTime", "com.hnc.Discord",
            "com.image-line.flstudio", "",
        ] { XCTAssertFalse(MusicWatch.isPlayer(name), name) }
    }
    func testMusicWatchComesAndGoes() {
        for _ in 0..<3 {
            let watch = MusicWatch {}
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.03))
            watch.stop()
        }
    }
    func testKeysAreOnlyCounted() {
        let before = KeyCount.now
        XCTAssertGreaterThanOrEqual(KeyCount.now, before)
        XCTAssertFalse(CGPreflightListenEventAccess(), "Nothing here may need permission to listen")
    }
    func testBattery() {
        var heard: [PowerWatch.Event] = []
        let watch = PowerWatch { heard.append($0) }
        heard = []
        func note(_ charger: Bool, _ percent: Int) { watch.note(PowerWatch.State(charger: charger, percent: percent)) }
        note(true, 100)
        XCTAssertFalse(watch.tired)
        note(false, 99)
        note(false, 21)
        XCTAssertEqual(heard, [])
        note(false, 20)
        XCTAssertTrue(watch.tired)
        note(false, 21)  // no flutter around the mark
        note(false, 22)
        note(false, 19)
        XCTAssertEqual(heard, [.low])
        note(true, 19)
        XCTAssertFalse(watch.tired)
        XCTAssertEqual(heard, [.low, .fine, .pluggedIn])
        note(true, 60)
        note(false, 60)
        XCTAssertEqual(heard.count, 3)
    }
}
