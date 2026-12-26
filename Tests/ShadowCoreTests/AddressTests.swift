import ShadowCore
import XCTest

final class AddressTests: XCTestCase {
    func testAddressing() {
        XCTAssertEqual(sc_sheet_count(), 30)
        XCTAssertGreaterThan(sc_clip_count(), 30)
        var seen = Set<Int32>()
        for id in Int32(0)..<sc_clip_count() {
            let clip = sc_clip(id)
            for h in stride(from: 0, to: 32, by: 32 / Int(clip.headings)) {
                for i in Int32(0)..<clip.frames { seen.insert(sc_sprite(id, Int32(h), i)) }
            }
        }
        XCTAssertEqual(seen.count, Int(sc_sprite_count()))
        XCTAssertEqual(seen.min(), 0)
        XCTAssertEqual(seen.max(), sc_sprite_count() - 1)
    }
    func testPhysicalAnchor() {
        let o = SCPoint(x: -1602, y: -519)
        let side = sc_tile_for_size(96)
        let position = sc_tile_origin(o, side)
        XCTAssertEqual(position.x + 0.5 * side, o.x, accuracy: 0.00001)
        XCTAssertEqual(position.y + sc_pivot_y() * side, o.y, accuracy: 0.00001)
    }
    func testReadOnlyEngine() {
        let engine = sc_create(578)
        defer { sc_destroy(engine) }
        var i = SCInput(
            now: 0, pointer: SCPoint(x: 331, y: 132),
            screen: SCDisplay(left: 0, top: 0, width: 1440, height: 900),
            scale: 1, held: 0, pressed: 0, scroll: 0, hold: 0, trail: nil, trailCount: 0)
        for f in 0...2000 {
            i.now = Double(f) / 60
            _ = sc_step(engine, sc_defaults(), i)
        }
        XCTAssertEqual(sc_step(engine, sc_defaults(), i).clip, Int32(SCSleep.rawValue))
        i.pointer.x += 9
        i.now += 1.0 / 60.0
        XCTAssertEqual(sc_step(engine, sc_defaults(), i).clip, Int32(SCWake.rawValue))
    }
}
