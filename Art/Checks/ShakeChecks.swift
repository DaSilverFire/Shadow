import AppKit
import ShadowCore

@testable import ShadowMac

/// Keep a complete mouse path independent of the drawing cadence.
/// No event is posted to the desktop or taken from a user's input.
@MainActor enum ShakeChecks {
    private static let tumbles: Set<Int32> = Set(
        [Clip.spin, .trip, .teeter, .coin, .copter, .timber].map(\.rawValue))

    static func check(_ files: [URL]) {
        var trials = 0
        for name in PetSpecies.allCases.map(\.favorite) + ["Koda", "Frankie", "Pretzel", "Schnitzel"] {
            let model = CatModel(url: files.first { CatModel.name($0) == name }!)!
            for batch in [1, 3, 5, 7, 9, 12, 15, 18, 21, 22, Int(SCTrailCount)] {
                for phase in [0.0, 0.42, 1.1] {
                    for fast in [true, false] {
                        replay(model, batch: batch, phase: phase, fast: fast)
                        trials += 1
                    }
                }
            }
        }
        print(
            "Matched \(trials) gentle and rapid gestures across all families and eleven report batch sizes")
    }

    private static func replay(_ model: CatModel, batch: Int, phase: Double, fast: Bool) {
        let engine = sc_create(78223)!
        defer { sc_destroy(engine) }
        sc_use_model(engine, model.motionHandle)
        sc_cursor_mode(engine, 2)
        var options = sc_defaults()
        options.idleDelay = 15
        let room = SCDisplay(left: 0, top: 0, width: 380, height: 402)
        var point = SCPoint(x: 190, y: 180)
        var mouse = MouseSample()
        var reports = 0
        var affectionate = false
        var tumbled = false

        func refresh(_ time: Double) {
            let frame = mouse.take(now: 50 + time, pointer: point, screen: room, scale: 1) { input in
                reports += Int(input.trailCount)
                return sc_step(engine, options, input)
            }
            affectionate = affectionate || frame.clip == Clip.purr.rawValue
            tumbled = tumbled || tumbles.contains(frame.clip)
        }
        for i in -40..<0 { refresh(Double(i) / 60) }
        let duration = fast ? 0.97 : 1.27
        let hertz = fast ? 4.3 : 2.4
        let width = fast ? 80.0 : 22.0
        let step = 0.011
        let count = Int(ceil(duration / step))
        for i in 0...count {
            let time = min(duration, Double(i) * step)
            let x = i == count ? 0 : width * sin(2 * .pi * hertz * time + phase)
            point.x = 190 + x
            let event = NSEvent.mouseEvent(
                with: .mouseMoved, location: CGPoint(x: point.x, y: -point.y), modifierFlags: [],
                timestamp: 50 + time, windowNumber: 0, context: nil, eventNumber: i, clickCount: 0,
                pressure: 0)!
            mouse.note(event)
            if (i + 1) % batch == 0 || i == count { refresh(time + 0.0002) }
        }
        for i in 1...9 { refresh(duration + Double(i) / 60) }
        precondition(reports == count + 1)
        precondition(
            fast ? tumbled : (affectionate && !tumbled),
            "\(model.name) batch \(batch), phase \(phase), \(hertz) Hz")
    }
}
