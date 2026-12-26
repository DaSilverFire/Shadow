import AppKit
import ShadowCore
import SwiftUI
import XCTest
import simd

@testable import ShadowMac

/// What the pages promise, whoever is on them.
final class LookTests: XCTestCase {
    private func eyes() throws -> [String: SIMD3<Double>] {
        let folder = TestCat.root.appendingPathComponent("Assets/Cats")
        let files = try FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)
        return Dictionary(
            uniqueKeysWithValues: files.filter { $0.pathExtension == "cat" }.map {
                (CatModel.name($0), CatModel.page($0))
            })
    }

    /// Every word can be read, on every page, by day and by night. That holds for eyes nobody
    /// has thought of yet, too.
    func testEveryPageCanBeRead() throws {
        var all = try eyes()
        XCTAssertGreaterThan(all.count, 1)
        for (name, eye) in all {
            // The colours that were picked are good as they are.
            XCTAssertLessThan(simd_distance(Look.readable(eye), eye), 0.001, name)
        }
        all["black"] = .zero
        all["white"] = .one
        all["navy"] = SIMD3(0.05, 0.10, 0.45)
        all["wine"] = SIMD3(0.45, 0.02, 0.12)
        all["violet"] = SIMD3(0.5, 0.1, 1)
        for (name, eye) in all {
            for dark in [false, true] {
                let look = Look(eye: Look.readable(eye), dark: dark)
                let place = name + (dark ? " by night" : " by day")
                func read(_ words: SIMD3<Double>, _ on: SIMD3<Double>, _ what: String, line: UInt = #line) {
                    XCTAssertGreaterThanOrEqual(
                        Look.contrast(words, on), 4.5, place + ", " + what, line: line)
                }
                read(look.words, look.ground, "words on the page")
                read(look.words, look.floor, "words in the room")
                read(look.words, look.paper, "words on a card")
                for ground in [look.ground, look.floor] {
                    read(Look.mix(ground, look.words, look.softness), ground, "quiet words")
                    for field in look.fields {
                        read(look.words, Look.mix(ground, .one, field), "words on a field")
                    }
                    read(look.accent, ground, "a name, or the mark of a switch")
                }
                read(Look.mix(look.paper, look.words, 0.8), look.paper, "quiet words on a card")
                for field in look.onCard.fields {
                    read(
                        look.words, Look.mix(look.paper, look.onCard.tint, field),
                        "words on a field of a card")
                }
                read(look.onAccent, look.accent, "the strong button")
                read(look.onAccent, look.accentLit, "the strong button under the pointer")
            }
            for backdrop in Backdrop.allCases where backdrop == .paper || backdrop == .ink {
                let look = backdrop.look(on: Look(eye: Look.readable(eye), dark: backdrop == .paper))
                XCTAssertGreaterThan(
                    Look.contrast(look.words, backdrop == .paper ? Backdrop.light : Backdrop.night), 7)
            }
        }
    }

    /// The panel takes the height of its page, so every page has to have one.
    func testPanelPages() throws {
        let store = try XCTUnwrap(UserDefaults(suiteName: "local.shadowcat.tests.look"))
        defer { store.removePersistentDomain(forName: "local.shadowcat.tests.look") }
        let prefs = Preferences(store: store)
        let album = CatAlbum(try TestCat.model())
        for page in WindowPage.allCases {
            prefs.page = page
            for excused in [false, true] {
                prefs.cursorAvailable = !excused
                let root = AppPages(
                    place: .panel, album: album, sounds: Soundboard(), prefs: prefs,
                    activity: WindowActivity(), transport: Transport())
                let host = NSHostingView(
                    rootView: root.frame(width: 380).fixedSize(horizontal: false, vertical: true))
                XCTAssertEqual(host.fittingSize.width, 380, "\(page)")
                XCTAssertEqual(host.fittingSize.height, AppPages.height(page), "\(page)")
                XCTAssertLessThanOrEqual(host.fittingSize.height, 620, "\(page)")
            }
        }
    }

    /// In every window there may be, he and his moon stay on the page, and the settings fit.
    func testWindowSizes() {
        for w in stride(from: 762.0, through: 2400, by: 91) {
            for h in stride(from: 500.0, through: 1500, by: 67) {
                let size = CGSize(width: w, height: h)
                let cats = CatsPage.Plan(window: size)
                XCTAssertGreaterThan(cats.moon.minY, AppPages.head - 2)
                XCTAssertLessThan(cats.moon.maxY, h)
                XCTAssertGreaterThan(cats.words, 300)
                XCTAssertGreaterThan(cats.paws.x, cats.moon.minX)
                XCTAssertLessThan(cats.paws.y, cats.moon.maxY)
                let plan = CompanionSettings.Plan(size)
                XCTAssertLessThanOrEqual(plan.top + 4 * plan.row + 3 * plan.space + 16 + 44, h - 20)
                XCTAssertGreaterThanOrEqual(plan.left, 36)
                // The largest cat stays below the names of the pages, and the smallest beside his own.
                XCTAssertGreaterThanOrEqual(plan.paws(132).y - 132 * 1.02, 38)
                XCTAssertGreaterThan(plan.paws(38).x - 38 * 0.08, plan.left + plan.words)
                XCTAssertLessThan(plan.paws(132).x + 132 * 0.76, plan.left + plan.column + plan.gap + 1)
            }
        }
    }

    /// All of them if they fit, and otherwise so many and a half.
    func testRowOfFaces() {
        for n in 2...40 {
            for room in stride(from: 300.0, through: 700, by: 20) {
                let gap = 8.5
                let side = Faces.side(of: n, room: room, gap: gap, sides: 48...58)
                XCTAssertGreaterThanOrEqual(side, 48)
                let seen = (room + gap) / (side + gap)
                if seen < Double(n) - 0.001 {
                    XCTAssertEqual(
                        seen.truncatingRemainder(dividingBy: 1), 0.5, accuracy: 0.001, "\(n) in \(room)")
                } else {
                    XCTAssertLessThanOrEqual(side, 58)
                }
            }
        }
    }

    func testSliderArithmetic() {
        for range in [38.0...132.0, 0.5...2, 0.45...2.25, 1...60] {
            for part in stride(from: 0.0, through: 1, by: 0.05) {
                let v = range.lowerBound + part * (range.upperBound - range.lowerBound)
                let x = Slide.place(v, in: range, width: 150)
                XCTAssertEqual(Slide.value(at: x, in: range, width: 150), v, accuracy: 1e-9)
            }
            XCTAssertEqual(Slide.place(-1000, in: range, width: 150), Slide.knob / 2)
            XCTAssertEqual(Slide.place(1000, in: range, width: 150), 150 - Slide.knob / 2)
        }
        XCTAssertEqual(Slide.snapped(71.2, 38...132, 2), 72)
        XCTAssertEqual(Slide.snapped(500, 38...132, 2), 132)
        XCTAssertEqual(Slide.snapped(-4, 0.45...2.25, 0.05), 0.45)
        XCTAssertEqual(Slide.snapped(1.02, 0.45...2.25, 0.05), 1.0, accuracy: 1e-9)
    }

    /// Each word gets the cat to do what it says.
    func testReactions() throws {
        XCTAssertEqual(Reactions.all.count, 11)
        XCTAssertEqual(Reactions.lines.flatMap { $0 }.map(\.name), Reactions.all.map(\.name))
        let model = try TestCat.model()
        for reaction in Reactions.all {
            let c = try XCTUnwrap(sc_create(3))
            defer { sc_destroy(c) }
            sc_use_model(c, model.handle)
            sc_cursor_mode(c, 2)
            var input = SCInput()
            var done = false
            input.pointer = SCPoint(x: 400, y: 300)
            input.screen = SCDisplay(left: 0, top: 0, width: 900, height: 500)
            input.scale = 1
            for i in 0..<720 {
                input.now = 1 + Double(i) / 120
                if i == 120 { sc_request(c, reaction.clip.rawValue) }
                let f = sc_step(c, sc_defaults(), input)
                if i > 120, i < 420, f.clip == reaction.clip.rawValue { done = true }
            }
            XCTAssertTrue(done, reaction.name)
        }
        for clip in Clip.shelf.flatMap(\.1) { XCTAssertFalse(clip.name.contains(" his "), clip.name) }
    }

    /// The sprite sheet stands still when nobody can see it, and starts on the page's own colour.
    func testTransportRests() {
        let player = Transport()
        player.backdrop = .paper
        player.visible(true)
        XCTAssertEqual(player.backdrop, .page)
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.2))
        XCTAssertGreaterThan(player.index, 0)
        player.backdrop = .tiles
        player.visible(false)
        let index = player.index
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.2))
        XCTAssertEqual(player.index, index)
        player.visible(true)
        XCTAssertEqual(player.backdrop, .tiles)
        player.visible(false)
    }
}
