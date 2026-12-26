import AppKit
import ShadowCore

@testable import ShadowMac

/// Reproducible checks of the event policy, screen coordinates and the
/// actual second CALayer, in addition to the skeleton sweeps in Sprint.cpp.
@MainActor enum ZoomChecks {
    struct Dice: RandomNumberGenerator {
        var seed: UInt64 = 71
        mutating func next() -> UInt64 {
            seed = seed &* 6_364_136_223_846_793_005 &+ 1_442_695_040_888_963_407
            return seed
        }
    }

    static func check(_ urls: [URL]) {
        var dice = Dice()
        var settings = ZoomSettings()
        settings.frequency = .often
        var previous: ZoomSettings.Ending?
        var endings = Set<ZoomSettings.Ending>()
        var counts = [0, 0, 0]
        var shortest = 100.0
        var longest = 0.0
        for _ in 0..<1600 {
            let before = dice.seed
            precondition(
                settings.draw(using: &dice, prior: previous, isCrosshair: true, otherDisplay: true) == nil)
            precondition(
                settings.draw(using: &dice, prior: previous, isCrosshair: true, otherDisplay: false) == nil)
            precondition(dice.seed == before)
            guard
                let plan = settings.draw(
                    using: &dice, prior: previous, isCrosshair: false, otherDisplay: true)
            else { continue }
            precondition(
                plan.ending != previous && plan.ending != .mixed && (5.4...60).contains(plan.seconds))
            endings.insert(plan.ending)
            previous = plan.ending
            counts[plan.seconds < 10 ? 0 : plan.seconds < 27 ? 1 : 2] += 1
            longest = max(longest, plan.seconds)
            shortest = min(shortest, plan.seconds)
        }
        precondition(longest > 59 && shortest < 6 && counts.min()! > 20 && endings.count == 3)
        settings.spare = false
        precondition(settings.draw(using: &dice, prior: nil, isCrosshair: false, otherDisplay: true) == nil)
        settings.frequency = .off
        precondition(
            settings.draw(using: &dice, prior: nil, isCrosshair: false, otherDisplay: false) == nil)
        for (kind, expected) in [
            (Int32(SCBrakeFinish), PetEffect.paws), (Int32(SCSlideFinish), .roll),
            (Int32(SCBounceFinish), .land),
        ] {
            var fx = EffectTiming()
            let sounds = (0...120).compactMap { fx.accent(kind, at: Double($0) / 120) }
            precondition(sounds == [expected])
        }

        for rate in [30, 60, 120] {
            for seconds in [5.4, 13.8, 60.0] {
                for ending in ZoomSettings.Ending.allCases where ending != .mixed {
                    for height in [410.0, 1080, 2160] {
                        let d = CGRect(x: -1920, y: -875, width: 1520, height: height)
                        let run = VerticalRun(
                            plan: ZoomPlan(seconds: seconds, ending: ending), screen: d, lane: -1455,
                            size: 90, tempo: 1)
                        var previous = run.sample(0)
                        var speed = 0.0
                        var seams = 0
                        for j in 1...Int(run.plan.runTime * Double(rate)) {
                            let t = Double(j) / Double(rate)
                            let s = run.sample(t)
                            let dy = s.distance - previous.distance
                            precondition(dy + 1e-6 >= speed && dy < height * 0.10, "uneven acceleration")
                            var moved = previous.anchor.y - s.anchor.y
                            if moved < -height / 2 {
                                precondition(s.repeatY == height && previous.repeatY == -height)
                                seams += 1
                                moved += height
                            }
                            precondition(
                                abs(moved - dy) < 0.00001 && abs(s.anchor.x - previous.anchor.x) < 5)
                            let phase = s.phase - previous.phase
                            precondition(phase >= 0 || phase < -0.8)
                            previous = s
                            speed = dy
                        }
                        precondition(seams == run.laps && run.sample(seconds + 0.001).endPhase == 1)
                        let out = run.sample(run.plan.runTime - 0.000001)
                        let landing = run.sample(run.plan.runTime + 0.000001)
                        precondition(
                            hypot(out.anchor.x - landing.anchor.x, out.anchor.y - landing.anchor.y) < 0.025)
                    }
                }
            }
        }
        for url in urls {
            autoreleasepool {
                let model = CatModel(url: url)!
                let screen = SCDisplay(left: -1080, top: 180, width: 1080, height: 800)
                let engine = sc_create(404)!
                defer { sc_destroy(engine) }
                sc_use_model(engine, model.handle)
                sc_cursor_mode(engine, 2)
                var input = SCInput()
                input.scale = 1
                input.screen = screen
                input.pointer = SCPoint(x: -978, y: 926)
                let watch = SCErrand(
                    kind: Int32(SCErrandWatch.rawValue), at: input.pointer,
                    look: SCPoint(x: 360, y: 420), eye: SCPoint(x: 390, y: 420), pressed: 0)
                let styles = ZoomSettings(frequency: .often, length: .short)
                var spare = SpareRun()
                for _ in 0..<20 where !spare.watching {
                    spare.consider(styles, isCrosshair: false, using: &dice)
                }
                precondition(spare.watching)
                sc_send(engine, watch)
                var previous = SCPoint(x: -978, y: 926)
                var ran = false
                var landed = false
                var returned = false
                for i in 0...990 {
                    let t = Double(i) / 60
                    input.now = 10 + t
                    let active = spare.prepare(
                        engine, now: input.now, since: t, dt: 1 / 60, display: screen,
                        pet: previous, seat: input.pointer, size: 108, tempo: 1, allowed: true)
                    if !active {
                        sc_send(engine, watch)
                        if landed { returned = true }
                    }
                    var o = sc_defaults()
                    o.size = 108
                    let f = sc_step(engine, o, input)
                    precondition(f.hotspot.x == input.pointer.x && f.hotspot.y == input.pointer.y)
                    if let take = spare.run {
                        ran = true
                        let s = take.now
                        precondition(
                            abs(f.anchor.x - s.anchor.x) < 0.001 && abs(f.anchor.y - s.anchor.y) < 0.001)
                        if s.endPhase > 0.97 { landed = true }
                        if i % 8 == 0 {
                            var p = SCPortrait()
                            sc_portrait(engine, &p)
                            precondition(p.elevation.isFinite && p.elevation >= 0.37 && p.elevation < 1.15)
                        }
                    }
                    previous = f.anchor
                }
                precondition(ran && landed && returned && !spare.busy, "Monitor trip \(model.name)")
            }
        }
        let m = CatModel(url: urls[0])!
        let size = CGRect(x: 0, y: 0, width: 400, height: 300)
        let v = CatView(frame: size)
        let p = m.portrait(.idle, phase: 0.2, yaw: 0, size: 94)
        precondition(v.show(m, p, at: CGPoint(x: 150, y: 285), repeatY: -300))
        let layers = v.layer!.sublayers!
        precondition(layers.count == 2 && layers[0].position.y - layers[1].position.y == 300)
        precondition((layers[0].contents as AnyObject?) === (layers[1].contents as AnyObject?))
        precondition(v.show(m, p, at: CGPoint(x: 150, y: 153)))
        precondition(layers[1].contents == nil)
        v.rest()
        print(
            "Verified accelerator and seam at 30/60/120 Hz up to 60 seconds, three endings, exclusions, spare-display trips, and single-surface wrap."
        )
    }
}
