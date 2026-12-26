import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// He can be woken at any moment of his sleep, and must never be seen to jump.
final class SleepTests: XCTestCase {
    private struct Nap {
        let engine: OpaquePointer
        var input = SCInput(
            now: 0, pointer: SCPoint(x: 656, y: 456),
            screen: SCDisplay(left: 0, top: 0, width: 1440, height: 900), scale: 1, held: 0, pressed: 0,
            scroll: 0, hold: 0, trail: nil, trailCount: 0)
        private var options = sc_defaults()
        init(_ model: CatModel, size: Double = 108, seed: UInt64 = 183) throws {
            options.size = size
            engine = try XCTUnwrap(sc_create(seed))
            sc_use_model(engine, model.handle)
            sc_cursor_mode(engine, 2)
            sc_tell(engine, SCWorld(tricks: 0, music: 0, tired: 0, typed: 0))
        }
        mutating func step(_ seconds: Double) -> SCOutput {
            input.now += seconds
            return sc_step(engine, options, input)
        }
        /// Let him fall asleep, and sleep for this much longer.
        mutating func drowse(_ longer: Double) -> SCOutput {
            var f = step(0)
            while f.clip != Clip.sleep.rawValue && input.now < 10 { f = step(1 / 60.0) }
            let end = input.now + longer
            while input.now < end { f = step(1 / 60.0) }
            return f
        }
    }
    /// How much of a picture changed, out of all that he covers.
    private func change(_ a: [UInt8], _ b: [UInt8]) -> Double {
        var differ = 0
        var solid = 0
        for i in stride(from: 3, to: a.count, by: 4) {
            if a[i] > 128 || b[i] > 128 { solid += 1 }
            if abs(Int(a[i]) - Int(b[i])) > 128 { differ += 1 }
        }
        return Double(differ) / Double(max(1, solid))
    }
    private func pixels(_ model: CatModel, _ engine: OpaquePointer, root: CGPoint) throws -> [UInt8] {
        let studio = try XCTUnwrap(CatRenderer.shared)
        var portrait = SCPortrait()
        sc_portrait(engine, &portrait)
        let canvas = try XCTUnwrap(studio.canvas(wide: 320, high: 320))
        XCTAssertTrue(studio.draw(model, portrait, on: canvas, root: root, pixels: 1))
        let image = try XCTUnwrap(CatRenderer.image(canvas))
        return [UInt8](try XCTUnwrap(image.dataProvider?.data as Data?))
    }

    func testWakesSmoothlyFromEveryPose() throws {
        let model = try TestCat.model()
        var worst = 0.0
        for i in 0..<18 {
            for brisk in [false, true] {
                var nap = try Nap(model)
                defer { sc_destroy(nap.engine) }
                let start = nap.drowse(Double(i) * Clip.sleep.seconds / 18)
                XCTAssertEqual(start.clip, Clip.sleep.rawValue)
                var before = try pixels(model, nap.engine, root: CGPoint(x: 160, y: 220))
                nap.input.pointer.x += brisk ? 31 : 11
                var woke = false
                for tick in 0..<60 {
                    let f = nap.step(1 / 120.0)
                    // He stays where he lies, so any change is his own.
                    let after = try pixels(model, nap.engine, root: CGPoint(x: 160, y: 220))
                    let changed = change(before, after)
                    worst = max(worst, changed)
                    XCTAssertLessThan(changed, 0.16, "\(i) \(brisk) \(tick) \(f.clip)")
                    before = after
                    if f.clip == Clip.wake.rawValue { woke = true }
                }
                XCTAssertTrue(woke)
            }
        }
        print("Waking changes at most", Int(worst * 100), "% of him between two refreshes")
    }

    /// The pictures that play while he sleeps are the ones he would have been drawn with.
    func testSleepPlaysTheSamePictures() throws {
        let model = try TestCat.model()
        let studio = try XCTUnwrap(CatRenderer.shared)
        // The window server and the engine go by the same clock.
        XCTAssertEqual(CACurrentMediaTime(), ProcessInfo.processInfo.systemUptime, accuracy: 0.002)
        let k = 2.0
        let size = CGSize(width: 260, height: 220)
        for (n, side) in [108.0, 60.0].enumerated() {
            var nap = try Nap(model, size: side, seed: UInt64(40 + n))
            defer { sc_destroy(nap.engine) }
            nap.input.pointer.x += n == 0 ? 0 : 200
            var f = nap.drowse(0)
            while f.breath <= 0, nap.input.now < 20 { f = nap.step(1 / 60.0) }
            XCTAssertGreaterThan(f.breath, 0)
            var portrait = SCPortrait()
            sc_portrait(nap.engine, &portrait)
            let root = CGPoint(x: 120.25, y: 60.6)
            let now = nap.input.now
            let scene = Reel.Scene(
                cat: ObjectIdentifier(model), root: root, span: portrait.span, yaw: portrait.yaw, density: k, breath: f.breath, snore: f.snore,
                beat: f.beat)
            let reel = Reel(scene, now: now)
            var rounds = 0
            while !reel.isReady, rounds < 40 {
                XCTAssertTrue(
                    reel.prepare(6, model, now: now, studio) { Desktop.foresee(nap.engine, $0) })
                rounds += 1
            }
            XCTAssertTrue(reel.isReady)
            let held = (reel.bodies + reel.signs).reduce(0) { $0 + $1.wide * $1.high * 4 }
            XCTAssertLessThan(held, 9 * 1_048_576)
            let whole = try XCTUnwrap(studio.canvas(wide: Int(size.width * k), high: Int(size.height * k)))
            for step in [0, 1, 7, 18, 35, 36, 43, 44, 61, 100] {
                // Both loops change their picture at every tenth of a second.
                let time = now + Double(step) * 0.1 + 0.001
                let shown = reel.shown(at: time)
                XCTAssertEqual(shown.body, step % reel.bodies.count)
                XCTAssertEqual(shown.sign, step % reel.signs.count)
                let live = try XCTUnwrap(Desktop.foresee(nap.engine, Double(step) * 0.1))
                XCTAssertTrue(
                    studio.draw(
                        model, live, on: whole, root: CGPoint(x: root.x * k, y: (size.height - root.y) * k), pixels: k))
                let context = try XCTUnwrap(
                    CGContext(
                        data: nil, width: whole.wide, height: whole.high, bitsPerComponent: 8, bytesPerRow: 0,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue
                            | CGBitmapInfo.byteOrder32Little.rawValue))
                func lay(_ canvas: CatRenderer.Canvas, _ corner: CGPoint) throws {
                    context.draw(
                        try XCTUnwrap(CatRenderer.image(canvas)),
                        in: CGRect(x: corner.x * k, y: corner.y * k, width: Double(canvas.wide), height: Double(canvas.high)))
                }
                try lay(reel.bodies[shown.body], shown.corner)
                try lay(reel.signs[shown.sign], shown.over)
                let played = try XCTUnwrap(context.makeImage()), drawn = try XCTUnwrap(CatRenderer.image(whole))
                let a = [UInt8](try XCTUnwrap(played.dataProvider?.data as Data?))
                let b = [UInt8](try XCTUnwrap(drawn.dataProvider?.data as Data?))
                // The z's keep to whole pixels, so they may be half a pixel from where they
                // would be. Everything else has to be the very same.
                let air = CGRect(
                    x: shown.over.x * k, y: size.height * k - shown.over.y * k - Double(reel.signs[0].high),
                    width: Double(reel.signs[0].wide), height: Double(reel.signs[0].high))
                var differ = 0  // a rounding can tip a pixel or two on his edge
                var sums = [(0.0, 0.0, 0.0), (0.0, 0.0, 0.0)]  // how much there is of them, and where
                for y in 0..<whole.high {
                    for x in 0..<whole.wide {
                        let i = y * played.bytesPerRow + x * 4, j = y * drawn.bytesPerRow + x * 4
                        if air.contains(CGPoint(x: Double(x) + 0.5, y: Double(y) + 0.5)) {
                            for (n, v) in [a[i + 3], b[j + 3]].enumerated() {
                                sums[n].0 += Double(v)
                                sums[n].1 += Double(v) * Double(x)
                                sums[n].2 += Double(v) * Double(y)
                            }
                        } else {
                            if (0..<4).contains(where: { abs(Int(a[i + $0]) - Int(b[j + $0])) > 5 }) { differ += 1 }
                        }
                    }
                }
                XCTAssertLessThan(differ, 8, "\(side) \(step)")
                XCTAssertGreaterThan(sums[1].0, 20_000)
                XCTAssertEqual(sums[0].0 / sums[1].0, 1, accuracy: 0.03, "\(side) \(step)")
                XCTAssertEqual(sums[0].1 / sums[0].0, sums[1].1 / sums[1].0, accuracy: 0.8, "\(side) \(step)")
                XCTAssertEqual(sums[0].2 / sums[0].0, sums[1].2 / sums[1].0, accuracy: 0.8, "\(side) \(step)")
            }
        }
    }

    /// He is handed over once he sleeps, taken back the moment he stirs, and in the same
    /// place throughout.
    func testSleepsByHimself() throws {
        let model = try TestCat.model()
        var nap = try Nap(model)
        defer { sc_destroy(nap.engine) }
        let stage = StageView(frame: NSRect(x: 0, y: 0, width: 1440, height: 900))
        var portrait = SCPortrait()
        func show(_ f: SCOutput) {
            sc_portrait(nap.engine, &portrait)
            stage.show(
                model, portrait, f, dotted: true, now: nap.input.now,
                foresee: { Desktop.foresee(nap.engine, $0) }
            ) { CGPoint(x: $0.x, y: 900 - $0.y) }
        }
        var asleep: Double?
        while !stage.isPlaying, nap.input.now < 20 {
            let f = nap.step(1 / 12.0)
            show(f)
            if f.clip == Clip.sleep.rawValue, asleep == nil { asleep = nap.input.now }
            if f.clip != Clip.sleep.rawValue { XCTAssertFalse(stage.isPlaying) }
        }
        XCTAssertTrue(stage.isPlaying)
        XCTAssertLessThan(nap.input.now - (try XCTUnwrap(asleep)), 2.5)
        let place = stage.root
        // From now on he is asked twice a second, and nothing is drawn.
        let drawings = try XCTUnwrap(CatRenderer.shared).drawings
        for _ in 0..<20 {
            show(nap.step(0.5))
            XCTAssertTrue(stage.isPlaying)
            XCTAssertEqual(stage.root, place)
        }
        XCTAssertEqual(CatRenderer.shared?.drawings, drawings)
        nap.input.pointer.x += 40
        show(nap.step(0.3))
        XCTAssertFalse(stage.isPlaying)
        XCTAssertGreaterThan(try XCTUnwrap(CatRenderer.shared).drawings, drawings)
        // Hidden in the middle of it, nothing is left behind.
        while !stage.isPlaying, nap.input.now < 60 { show(nap.step(1 / 12.0)) }
        XCTAssertTrue(stage.isPlaying)
        stage.clear()
        XCTAssertFalse(stage.isPlaying)
        XCTAssertTrue(stage.isEmpty)
    }

    /// The longer he sleeps the less often he is drawn, and he still answers at once.
    func testRestCostsLittle() throws {
        var nap = try Nap(try TestCat.model())
        defer { sc_destroy(nap.engine) }
        var f = nap.drowse(0)
        for (minutes, most) in [(0.2, 17.0), (2.0, 13.0)] {
            let end = nap.input.now + minutes * 60
            let from = nap.input.now
            var drawn = 0.0
            while nap.input.now < end {
                f = nap.step(f.nextTick)
                drawn += 1
                XCTAssertEqual(f.clip, Clip.sleep.rawValue)
            }
            XCTAssertLessThan(drawn / (nap.input.now - from), most)
        }
        nap.input.pointer.x += 60
        XCTAssertEqual(nap.step(1 / 60.0).clip, Clip.wake.rawValue)
        var seconds = 0.0
        while f.clip != Clip.idle.rawValue && f.clip != Clip.walk.rawValue && f.clip != Clip.run.rawValue && seconds < 1 {
            f = nap.step(1 / 60.0)
            seconds += 1 / 60.0
        }
        XCTAssertLessThan(seconds, 0.4)
    }
}
