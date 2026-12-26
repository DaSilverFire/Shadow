import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// When he makes way for another app, and where he goes then.
final class MannersTests: XCTestCase {
    private let step = 1.0 / 60
    /// The mouse moves for a while with this cursor. The answer is the time of a change.
    private func move(
        _ manners: inout Manners, _ picture: CursorPicture.Kind, for seconds: Double, held: Bool = false,
        pressed: Bool = false, atEdge: Bool = false
    ) -> Double? {
        var changed: Double?
        for i in 1...Int(seconds / step) {
            if manners.look(
                picture, moved: !held, reports: 1, atEdge: atEdge, pressed: pressed, elapsed: step), changed == nil
            {
                changed = Double(i) * step
            }
        }
        return changed
    }

    /// Ordinary use of the Mac never sends him away.
    func testOrdinaryAppsKeepHim() {
        var manners = Manners()
        manners.enter("mail")
        XCTAssertNil(move(&manners, .ordinary, for: 60))
        // A cursor of its own for a moment, as over a picture or while zooming.
        for _ in 0..<40 {
            XCTAssertNil(move(&manners, .own, for: 0.5))
            XCTAssertNil(move(&manners, .ordinary, for: 1))
        }
        // Dragging a knob holds the pointer, and pushing against the edge of the screen does.
        XCTAssertNil(move(&manners, .empty, for: 6, held: true, pressed: true))
        XCTAssertNil(move(&manners, .ordinary, for: 6, held: true, atEdge: true))
        // Nor does a film that hides the cursor, as long as nobody moves the mouse.
        for _ in 0..<600 {
            XCTAssertFalse(
                manners.look(.empty, moved: false, reports: 0, atEdge: false, pressed: false, elapsed: 0.1))
        }
        XCTAssertFalse(manners.makingWay)
    }

    func testOwnCursor() throws {
        for picture in [CursorPicture.Kind.own, .empty] {
            var manners = Manners()
            manners.enter("game")
            let found = try XCTUnwrap(move(&manners, picture, for: 2))
            XCTAssertEqual(found, Manners.sure, accuracy: 0.05)
            XCTAssertTrue(manners.makingWay)
            // Crossing a menu doesn't bring him back.
            XCTAssertNil(move(&manners, .ordinary, for: 1.5))
            XCTAssertNil(move(&manners, picture, for: 1))
            let over = try XCTUnwrap(move(&manners, .ordinary, for: 6))
            XCTAssertEqual(over, Manners.over, accuracy: 0.05)
            XCTAssertFalse(manners.makingWay)
        }
    }

    /// A game that catches the mouse to look around. The pointer stays where it is.
    func testCaughtMouse() throws {
        var manners = Manners()
        manners.enter("shooter")
        let found = try XCTUnwrap(move(&manners, .ordinary, for: 3, held: true))
        XCTAssertLessThan(found, 1.4)
        XCTAssertTrue(manners.makingWay)
    }

    /// The same app again and again: he leaves sooner, and takes his time to come back.
    func testLearns() throws {
        var manners = Manners()
        manners.enter("painter")
        var stays: [Double] = []
        for round in 0..<6 {
            let found = try XCTUnwrap(move(&manners, .own, for: 3))
            XCTAssertEqual(found, round < 2 ? Manners.sure : 0.35, accuracy: 0.05)
            stays.append(try XCTUnwrap(move(&manners, .ordinary, for: 60)))
        }
        XCTAssertEqual(stays, stays.sorted())
        XCTAssertGreaterThan(try XCTUnwrap(stays.last), 40)
        XCTAssertLessThan(try XCTUnwrap(stays.last), 46)
        // Another app starts afresh, and so does this one when it comes to the front again.
        _ = move(&manners, .own, for: 3)
        XCTAssertTrue(manners.makingWay)
        manners.enter("mail")
        XCTAssertFalse(manners.makingWay)
        XCTAssertNil(move(&manners, .own, for: 0.5))
        manners.enter("painter")
        XCTAssertFalse(manners.makingWay)
    }

    // ---- Where to -------------------------------------------------------------
    private let main = Display(
        frame: NSRect(x: 0, y: 0, width: 1800, height: 1169), barHeight: 38,
        free: NSRect(x: 0, y: 70, width: 1800, height: 1061))

    func testOneDisplayMeansLeaving() {
        for (x, side) in [(300.0, -1.0), (1500, 1)] {
            let plan = Retreat.plan(from: SCPoint(x: x, y: -600), size: 108, game: 0, displays: [main])
            XCTAssertNil(plan.seat)
            XCTAssertEqual(plan.at.y, -600)
            // Out of sight, picture and all.
            let room = CatView.room(tile: sc_tile_for_size(108))
            XCTAssertTrue(side < 0 ? plan.at.x + room.right < 0 : plan.at.x - room.left > 1800)
        }
        // Two displays that show the same are one.
        XCTAssertNil(Retreat.plan(from: SCPoint(x: 9, y: -9), size: 108, game: 0, displays: [main, main]).seat)
    }
    func testWatchesFromTheNextDisplay() throws {
        // Right, left, above and below of the game, a small one far off, and different sizes.
        let around: [(NSRect, (SCPoint) -> Bool)] = [
            (NSRect(x: 1800, y: 100, width: 2560, height: 1440), { $0.x < 1800 + 140 }),
            (NSRect(x: -1920, y: 0, width: 1920, height: 1080), { $0.x > -140 }),
            (NSRect(x: -200, y: 1169, width: 2560, height: 1440), { abs($0.x - 900) < 2 }),
            (NSRect(x: 100, y: -900, width: 1440, height: 900), { abs($0.x - 900) < 2 }),
        ]
        for (frame, close) in around {
            let other = Display(frame: frame)
            let far = Display(frame: NSRect(x: 9000, y: 0, width: 800, height: 600))
            for size in [40.0, 108, 132] {
                let plan = Retreat.plan(
                    from: SCPoint(x: 900, y: -500), size: size, game: 0, displays: [main, far, other])
                XCTAssertEqual(plan.seat, 2)
                XCTAssertTrue(close(plan.at), "\(plan.at)")
                // Well inside, with room for all of him, and near the bottom.
                let spot = NSPoint(x: plan.at.x, y: -plan.at.y)
                XCTAssertTrue(frame.insetBy(dx: 0.5 * size, dy: 0.3 * size).contains(spot))
                XCTAssertLessThan(spot.y - frame.minY, 0.4 * size)
                XCTAssertEqual(plan.look.x, 900)
                XCTAssertEqual(plan.look.y, -584.5)
            }
        }
        // The Dock keeps its place.
        let plan = Retreat.plan(
            from: SCPoint(x: 2000, y: -500), size: 108, game: 1,
            displays: [main, Display(frame: around[0].0)])
        XCTAssertEqual(plan.seat, 0)
        XCTAssertGreaterThan(-plan.at.y, 70)
    }

    // ---- The cursor's picture ---------------------------------------------------
    func testPictures() throws {
        func bytes(_ make: (Int, Int) -> UInt32, row: Int) -> [UInt32] {
            (0..<8).flatMap { y in (0..<row).map { x in x < 8 ? make(x, y) : 0xdead_beef } }
        }
        func look(_ data: [UInt32], row: Int) -> CursorPicture.Print? {
            data.withUnsafeBytes { CursorPicture.print($0, row: row * 4, width: 8, height: 8) }
        }
        let ring: (Int, Int) -> UInt32 = { x, y in (x - 4) * (x - 4) + (y - 4) * (y - 4) < 9 ? 0xff00_a0ff : 0 }
        let one = try XCTUnwrap(look(bytes(ring, row: 8), row: 8))
        // What is beyond the end of a row doesn't belong to the picture.
        XCTAssertEqual(look(bytes(ring, row: 11), row: 11), one)
        XCTAssertNotEqual(look(bytes({ ring($0 + 1, $1) }, row: 8), row: 8), one)
        XCTAssertNil(look(bytes({ _, _ in 0 }, row: 10), row: 10))
    }
    /// The system's cursors as macOS draws them, and a few that only look a little like one.
    func testRecognizesTheSystemsDrawings() throws {
        XCTAssertGreaterThan(CursorPicture.drawings.count, 30)
        func seen(_ image: NSImage, width: Int, height: Int, grow: Int = 0) throws -> Bool {
            let row = (width + 3) * 4
            var bytes = [UInt8](repeating: 0, count: row * height)
            try bytes.withUnsafeMutableBytes { raw in
                let paper = try XCTUnwrap(
                    CGContext(
                        data: raw.baseAddress, width: width, height: height, bitsPerComponent: 8, bytesPerRow: row,
                        space: CGColorSpaceCreateDeviceRGB(),
                        bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue
                            | CGBitmapInfo.byteOrder32Little.rawValue))
                NSGraphicsContext.saveGraphicsState()
                NSGraphicsContext.current = NSGraphicsContext(cgContext: paper, flipped: false)
                image.draw(in: NSRect(x: grow, y: grow, width: width - 2 * grow, height: height - 2 * grow))
                NSGraphicsContext.restoreGraphicsState()
            }
            return bytes.withUnsafeBytes { CursorPicture.isDrawn($0, row: row, width: width, height: height) }
        }
        let system: [NSCursor] = [
            .pointingHand, .openHand, .closedHand, .crosshair, .resizeLeft, .resizeRight, .resizeLeftRight, .resizeUp,
            .resizeDown, .resizeUpDown, .operationNotAllowed, .dragCopy, .dragLink, .contextualMenu,
        ]
        for cursor in system {
            let size = cursor.image.size
            XCTAssertTrue(try seen(cursor.image, width: Int(size.width), height: Int(size.height)), "\(size)")
            XCTAssertFalse(try seen(cursor.image, width: Int(size.width) + 1, height: Int(size.height) + 1, grow: 1))
        }
        // A brush of the same size as the hand is still a brush.
        for side in [16, 18, 22, 24, 32, 40] {
            let brush = NSImage(size: NSSize(width: side, height: side), flipped: false) { r in
                NSColor.black.setStroke()
                NSBezierPath(ovalIn: r.insetBy(dx: 1.5, dy: 1.5)).stroke()
                return true
            }
            XCTAssertFalse(try seen(brush, width: side, height: side))
        }
    }
    /// Whatever this Mac shows while its tests run is one of the system's own.
    func testSystemCursorIsOrdinary() {
        let picture = CursorPicture()
        XCTAssertEqual(picture.kind, .ordinary)
        let start = ProcessInfo.processInfo.systemUptime
        for _ in 0..<100_000 { _ = picture.kind }
        XCTAssertLessThan(ProcessInfo.processInfo.systemUptime - start, 0.1)
    }
}
