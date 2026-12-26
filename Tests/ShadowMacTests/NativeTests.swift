import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

final class NativeTests: XCTestCase {
    func testInspectorAddressesAndPause() {
        let player = Transport()
        XCTAssertEqual(Clip.allCases.count, Int(sc_clip_count()))
        var addresses = Set<Int32>()
        for clip in Clip.allCases {
            player.choose(clip)
            player.heading = 0
            player.setSpeed(0.5)
            for _ in 0..<Int(clip.spec.headings) {
                for index in 0..<clip.count {
                    player.seek(index)
                    XCTAssertFalse(player.playing)
                    XCTAssertEqual(player.index, index)
                    let cell = sc_sprite(clip.rawValue, Int32(player.heading), Int32(index))
                    // The newer ones have no sheet, and borrow the pictures of another.
                    XCTAssertEqual(addresses.insert(cell).inserted, clip.rawValue < sc_sheet_count())
                }
                player.step(1)
                XCTAssertEqual(player.index, 0)
                player.step(-1)
                XCTAssertEqual(player.index, clip.count - 1)
                player.turn(1)
            }
            XCTAssertEqual(player.heading, 0)
            player.toggle()
            player.switchView()
            XCTAssertFalse(player.playing)
            player.switchView()
            XCTAssertEqual(player.index, clip.count - 1)
        }
        XCTAssertEqual(addresses.count, Int(sc_sprite_count()))
        XCTAssertFalse(addresses.contains(-1))
    }

    func testQuietDefaultsAndRestoration() throws {
        let name = "local.shadowcat.tests.native"
        let store = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { store.removePersistentDomain(forName: name) }
        let prefs = Preferences(store: store)
        XCTAssertTrue(prefs.cursorOnly && prefs.enabled && prefs.gamePause)
        XCTAssertFalse(prefs.sound)
        XCTAssertEqual(prefs.cat, "Shadow")
        prefs.delay = 12
        prefs.size = 82
        prefs.speed = 1.25
        prefs.sensitivity = 0.75
        prefs.cursorOnly = false
        let copy = Preferences(store: store)
        XCTAssertFalse(copy.cursorOnly)
        XCTAssertEqual(copy.options.size, 82)
        XCTAssertEqual(copy.options.idleDelay, 12)
        XCTAssertEqual(copy.options.speed, 1.25)
        XCTAssertEqual(copy.options.sensitivity, 0.75)
        copy.resetMotion()
        XCTAssertEqual(copy.size, sc_defaults().size)
        XCTAssertEqual(GameGate.reason(application: nil, settings: copy, displayAsleep: true), .screen)
        copy.enabled = false
        XCTAssertEqual(GameGate.reason(application: nil, settings: copy, displayAsleep: false), .disabled)
    }

    /// Each performance is listed once, and its preview comes to an end.
    func testPerformances() {
        let shelf = Clip.shelf.flatMap(\.1)
        XCTAssertEqual(Set(shelf).count, shelf.count)
        XCTAssertEqual(shelf.count, 47)
        for clip in shelf {
            let acts = PlayView.performance(clip)
            XCTAssertTrue(acts.contains(clip) && acts.count < 6)
            XCTAssertLessThan(acts.map(\.seconds).reduce(0, +), 13)
        }
    }

    /// All of him, in every performance and from every side, fits its picture.
    func testEveryPerformanceIsDrawn() throws {
        let model = try TestCat.model()
        let studio = try XCTUnwrap(CatRenderer.shared)
        let side = 160
        var times = [Double]()
        for clip in Clip.allCases {
            for heading in stride(from: 0, to: 32, by: 4) {
                for index in stride(from: 0, to: clip.count, by: max(1, clip.count / 9)) {
                    try autoreleasepool {
                        let start = ProcessInfo.processInfo.systemUptime
                        let image = try XCTUnwrap(
                            studio.still(
                                model, clip, phase: clip.phase(index), yaw: -Double(heading) * .pi / 16,
                                side: side))
                        times.append((ProcessInfo.processInfo.systemUptime - start) * 1000)
                        let data = try XCTUnwrap(image.dataProvider?.data as Data?)
                        var solid = 0
                        var edge = 0
                        for y in 0..<side {
                            for x in 0..<side where data[y * image.bytesPerRow + x * 4 + 3] > 128 {
                                solid += 1
                                if x == 0 || y == 0 || x == side - 1 || y == side - 1 { edge += 1 }
                            }
                        }
                        XCTAssertGreaterThan(solid, side * side / 16, "\(clip) \(heading) \(index)")
                        XCTAssertEqual(edge, 0, "\(clip) \(heading) \(index)")
                    }
                }
            }
        }
        times.sort()
        print("Drew", times.count, "pictures. Milliseconds median", times[times.count / 2], "p99", times[times.count * 99 / 100])
        XCTAssertLessThan(times[times.count / 2], 8)
    }

    func testDamagedCatRefused() throws {
        XCTAssertNil(CatModel(url: TestCat.root.appendingPathComponent("Assets/Sprites/clips.json")))
        XCTAssertNil(CatModel(url: TestCat.root.appendingPathComponent("no such file.cat")))
        let copy = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".cat")
        defer { try? FileManager.default.removeItem(at: copy) }
        var data = try Data(contentsOf: TestCat.file)
        data[data.count / 2] ^= 4
        try data.write(to: copy)
        XCTAssertNil(CatModel(url: copy))
        try data.prefix(data.count / 3).write(to: copy)
        XCTAssertNil(CatModel(url: copy))
        XCTAssertEqual(try TestCat.model().name, "Shadow")
    }
}
