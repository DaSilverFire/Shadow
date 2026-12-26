import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// The toys and he, in the same room, for as long as it takes.
final class ToyTests: XCTestCase {
    private final class Room {
        let engine: OpaquePointer
        let toys = Toys()
        var said: [String] = []
        var f = SCOutput()
        var input = SCInput(
            now: 1, pointer: SCPoint(x: 430, y: 240), screen: SCDisplay(left: 0, top: 0, width: 860, height: 450),
            scale: 1, held: 0, pressed: 0, scroll: 0, hold: 0, trail: nil, trailCount: 0)
        var lure = SCLure()
        init(seed: UInt64) throws {
            engine = try XCTUnwrap(sc_create(seed))
            sc_use_model(engine, try TestCat.model().handle)
            sc_cursor_mode(engine, 2)
            toys.setArea(CGSize(width: 860, height: 450))
            toys.didPlay = { [unowned self] in self.said.append($0) }
            run(1.5)
        }
        deinit { sc_destroy(engine) }
        func run(_ seconds: Double, until: () -> Bool = { false }) {
            for _ in 0..<Int(seconds * 60) {
                input.now += 1 / 60
                f = sc_step(engine, sc_defaults(), input)
                lure = toys.animate(f, now: input.now, elapsed: 1 / 60)
                sc_lure(engine, lure)
                if until() { return }
            }
        }
        func give(_ toy: Toy) { toys.give(toy, pointer: CGPoint(x: 430, y: 210)) }
    }

    func testFishGetsEaten() throws {
        for seed in 1...4 {
            let room = try Room(seed: UInt64(seed))
            XCTAssertEqual(room.lure.kind, Int32(SCLureNone.rawValue))
            for _ in 0..<2 { room.give(.fish) }
            XCTAssertTrue(room.toys.needsFrame)
            room.run(14) { room.said.contains("All gone") }
            XCTAssertEqual(room.said, ["A fish!", "A fish!", "And another one", "All gone"])
            room.run(6)
            XCTAssertFalse(room.toys.needsFrame)
            XCTAssertEqual(room.lure.kind, Int32(SCLureNone.rawValue))
            XCTAssertLessThan(hypot(room.f.paws.x - 430, room.f.paws.y - 240), 2)
        }
    }

    func testLaserKeepsHimBusy() throws {
        let room = try Room(seed: 3)
        room.give(.laser)
        XCTAssertEqual(room.toys.out, [.laser])
        var crept = 0
        var last: Int32 = -1
        room.run(30) {
            if room.f.clip == Clip.stalk.rawValue, last != room.f.clip { crept += 1 }
            last = room.f.clip
            // The dot stays in the room, and so does he.
            if room.lure.kind != 0 {
                XCTAssertTrue(CGRect(x: 0, y: 0, width: 860, height: 450).contains(CGPoint(x: room.lure.at.x, y: room.lure.at.y)))
            }
            return false
        }
        XCTAssertGreaterThan(crept, 5)
        XCTAssertGreaterThan(room.said.filter { $0 == "Almost!" || $0.hasPrefix("Got it") }.count, 4)
        room.give(.laser)
        XCTAssertEqual(room.toys.out, [])
        room.run(4)
        XCTAssertEqual(room.lure.kind, Int32(SCLureNone.rawValue))
    }

    func testButterflyIsNeverCaught() throws {
        let room = try Room(seed: 5)
        room.give(.butterfly)
        room.run(60) { room.said.contains("Shh. Don’t move.") }
        XCTAssertGreaterThanOrEqual(room.said.filter { $0 == "Missed!" }.count, 3)
        XCTAssertTrue(room.said.contains("Shh. Don’t move."))
    }

    func testBoxIsHisPlace() throws {
        let room = try Room(seed: 7)
        room.give(.box)
        room.run(8) { room.f.clip == Clip.peek.rawValue }
        XCTAssertEqual(room.f.clip, Clip.peek.rawValue)
        XCTAssertEqual(room.f.boxed, 1)
        // Moving the mouse gets him out, and it doesn't matter where to.
        room.input.pointer.x += 200
        room.run(1.2)
        XCTAssertEqual(room.f.boxed, 0)
        room.toys.reset()
        XCTAssertEqual(room.toys.out, [])
    }

    /// The front of the box is in front of him, and still behind the dot.
    func testOrderOnStage() throws {
        let stage = StageView(frame: NSRect(x: 0, y: 0, width: 300, height: 200))
        let toys = Toys()
        stage.cover(with: toys.cover)
        let order = stage.subviews.map { String(describing: type(of: $0)) }
        XCTAssertEqual(order, ["Keyboard", "PointerMark", "CatView", "ToyLayer", "PointerDot", "SpeechBubble"])
        XCTAssertNil(stage.hitTest(NSPoint(x: 50, y: 50)))
        for name in ["fish", "dot.scope", "shippingbox"] {
            XCTAssertNotNil(NSImage(systemSymbolName: name, accessibilityDescription: nil), name)
        }
    }
}
