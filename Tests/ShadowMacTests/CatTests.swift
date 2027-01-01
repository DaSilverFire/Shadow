import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// Every cat there is, and going over from one to another.
final class CatTests: XCTestCase {
    private var files: [URL] {
        let folder = TestCat.root.appendingPathComponent("Assets/Cats")
        let all = try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)
        return (all ?? []).filter { $0.pathExtension == "cat" }
    }

    /// Check the menu portrait and the head position for each body type.
    func testEveryCat() throws {
        XCTAssertTrue(files.contains { CatModel.name($0) == "Shadow" })
        let shadow = try TestCat.model()
        let studio = try XCTUnwrap(CatRenderer.shared)
        for file in files {
            let cat = try XCTUnwrap(CatModel(url: file), file.lastPathComponent)
            XCTAssertEqual(cat.name, CatModel.name(file))
            let face = try XCTUnwrap(CatModel.face(file), file.lastPathComponent)
            XCTAssertGreaterThan(face.size.width, 40)
            XCTAssertEqual(sc_model_mesh(cat.handle).boneCount, sc_model_mesh(shadow.handle).boneCount)
            // Model-space landmarks at 108 pt. The low walking poses and
            // supported supine poses have species-specific head heights.
            let heights: [Double]?
            switch cat.name {
            case "Lotus": heights = [-20.4, -13.2, -15.6, -26.4, -17.6, -50.3]
            case "Kiwi": heights = [-11.3, -8.8, -15.1, -26.4, -11.0, -50.3]
            case "Shelly": heights = [-15.7, -14.8, -15.2, -26.3, -20.6, -50.4]
            case "Oat", "Clove": heights = [-31.7, -28.9, -15.2, -29.1, -13.0, -33.5]
            case "Nimbus", "Lilac": heights = [-37.5, -32.1, -15.3, -30.2, -14.1, -50.5]
            case "Burr", "Posy": heights = [-18.1, -17.1, -15.2, -27.5, -26.7, -22.4]
            default: heights = nil
            }
            let poses = [Clip.idle, .run, .sleep, .spin, .belly, .yawn]
            for (index, clip) in poses.enumerated() {
                XCTAssertNotNil(studio.still(cat, clip, phase: 0.4, yaw: -0.8, side: 90), "\(cat.name) \(clip)")
                let a = cat.portrait(clip, phase: 0.4, yaw: 0, size: 108), b = shadow.portrait(clip, phase: 0.4, yaw: 0, size: 108)
                XCTAssertEqual(a.head.x, b.head.x, accuracy: 6, "\(cat.name) \(clip)")
                if let heights {
                    XCTAssertEqual(a.boneCount, 48, cat.name)
                    XCTAssertEqual(a.head.y, heights[index], accuracy: 1, "\(cat.name) \(clip)")
                    if clip == .idle || clip == .run, ["Lotus", "Kiwi", "Shelly"].contains(cat.name) {
                        XCTAssertGreaterThan(a.head.y - b.head.y, 10, cat.name)
                    }
                    if clip == .belly, ["Burr", "Posy"].contains(cat.name) {
                        XCTAssertGreaterThan(b.head.y - a.head.y, 6.5, cat.name)
                    }
                } else {
                    XCTAssertEqual(a.head.y, b.head.y, accuracy: 6, "\(cat.name) \(clip)")
                }
            }
        }
    }

    @MainActor func testOutfitShelfStops() {
        XCTAssertEqual(PetFinish.Hat.allCases.firstIndex(of: .orange), 36)
        XCTAssertEqual(PetFinish.Hat.allCases.suffix(2), [.fireworks, .sparkler])
        for count in 1...PetFinish.Hat.allCases.count {
            let rows = (count + 2) / 3
            let pages = (rows + 1) / 2
            for page in 0..<pages {
                for stride: CGFloat in [74, 95.5, 127.125] {
                    let top = CGFloat(max(0, min(2 * page, rows - 2))) * stride
                    for correction: CGFloat in [-1, 0, 1] {
                        XCTAssertEqual(WardrobeShelf.pageIndex(offset: top + correction,
                                        rowStride: stride, count: count), page)
                    }
                }
            }
        }
    }

    /// Whoever shows him goes over to the next one, and nobody looks at the old one again.
    func testChange() throws {
        weak var old: CatModel?
        let second = try XCTUnwrap(CatModel(url: TestCat.file))
        let album: CatAlbum = try autoreleasepool {
            let first = try XCTUnwrap(CatModel(url: TestCat.file))
            old = first
            return CatAlbum(first)
        }
        XCTAssertNotNil(old)
        let play = PlayView(album: album, sounds: Soundboard())
        play.frame = NSRect(x: 0, y: 0, width: 400, height: 300)
        let window = NSWindow(
            contentRect: play.frame, styleMask: [.borderless], backing: .buffered, defer: true)
        window.isReleasedWhenClosed = false
        window.contentView = play
        func run() {
            autoreleasepool {
                play.configure(sc_defaults(), command: nil, audible: false, running: true, reducedMotion: false)
                RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.12))
            }
        }
        run()
        XCTAssertNotNil(album.picture(.idle, heading: 4, index: 0, side: 60))
        autoreleasepool { album.use(second) }
        run()
        XCTAssertTrue(album.model === second)
        XCTAssertNil(old, "Someone still holds on to the first cat")
        XCTAssertNotNil(album.picture(.idle, heading: 4, index: 0, side: 60))
        play.stop()
    }

    func testShadowComesFirst() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".bundle")
        defer { try? FileManager.default.removeItem(at: folder) }
        let cats = folder.appendingPathComponent("Contents/Resources/Cats")
        try FileManager.default.createDirectory(at: cats, withIntermediateDirectories: true)
        for name in ["Zoe", "Shadow", "Abby"] { try Data().write(to: cats.appendingPathComponent(name + ".cat")) }
        let bundle = try XCTUnwrap(Bundle(url: folder))
        XCTAssertEqual(CatModel.files(in: bundle).map(CatModel.name), ["Shadow", "Abby", "Zoe"])
    }

    /// Each brings the colour of his pages. Shadow's is gold, and so is that of a file without.
    func testPageColours() throws {
        let colours = try files.map { try XCTUnwrap(CatModel.page($0)) }
        for c in colours {
            XCTAssertTrue((0..<3).allSatisfy { c[$0] >= 0 && c[$0] <= 1 })
            // Light enough for dark words on it.
            XCTAssertGreaterThan(0.2126 * c.x + 0.7152 * c.y + 0.0722 * c.z, 0.6)
        }
        XCTAssertEqual(Set(colours.map { "\($0)" }).count, files.count)
        let gold = CatModel.page(URL(fileURLWithPath: "/nowhere/Nobody.cat"))
        XCTAssertEqual(CatModel.page(TestCat.file).x, gold.x, accuracy: 0.001)
        XCTAssertEqual(CatModel.page(TestCat.file).z, gold.z, accuracy: 0.001)
    }

    /// The panel hangs from the menu bar, and stays on the display.
    func testPanelStaysOnTheDisplay() {
        let area = NSRect(x: 0, y: 70, width: 1800, height: 1061)
        for (x, high) in [(1200.0, 541.0), (30, 620), (1790, 620), (900, 5000)] {
            let frame = MenuPanel.frame(high: high, below: NSPoint(x: x, y: 1125), in: area)
            XCTAssertEqual(frame.maxY, 1125)
            XCTAssertEqual(frame.width, MenuPanel.width)
            XCTAssertTrue(area.contains(frame), "\(frame)")
            if x == 1200 { XCTAssertEqual(frame.midX, x) }
        }
    }
}
