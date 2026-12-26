import CoreGraphics
import Foundation
import ShadowCore

/// Only rolled at an actual departure. The user can tune the surprise,
/// but ordinary cursor movement never asks for a sprint.
struct ZoomSettings: Equatable, Codable {
    enum Frequency: String, CaseIterable, Codable {
        case off = "Off"
        case rare = "Rare"
        case sometimes = "Sometimes"
        case often = "Often"
        var chance: Double {
            switch self {
            case .off: return 0
            case .rare: return 0.06
            case .sometimes: return 0.21
            case .often: return 0.51
            }
        }
    }
    enum Duration: String, CaseIterable, Codable {
        case mixed = "Varied"
        case short = "Short"
        case long = "Long"
    }
    enum Ending: String, CaseIterable, Codable {
        case mixed = "Mix"
        case brake = "Skid"
        case slide = "Flop"
        case bounce = "Bounce"
        var kind: Int32 {
            switch self {
            case .mixed, .brake: return 1
            case .slide: return 2
            case .bounce: return 3
            }
        }
        var seconds: Double {
            switch self {
            case .mixed, .brake: return 1.26
            case .slide: return 1.68
            case .bounce: return 1.38
            }
        }
    }
    var frequency = Frequency.sometimes
    var length = Duration.mixed
    var ending = Ending.mixed
    var spare = true

    func draw<R: RandomNumberGenerator>(
        using rng: inout R, prior: Ending?, isCrosshair: Bool,
        otherDisplay: Bool
    ) -> ZoomPlan? {
        guard !isCrosshair, !otherDisplay || spare, frequency != .off,
            Double.random(in: 0..<1, using: &rng) < frequency.chance
        else { return nil }
        let end =
            ending == .mixed
            ? Ending.allCases.filter { $0 != .mixed && $0 != prior }.randomElement(using: &rng) ?? .brake
            : ending
        let pick = Double.random(in: 0..<1, using: &rng)
        let range: ClosedRange<Double>
        switch length {
        case .short: range = 5.4...10.0
        case .long: range = 30...60
        case .mixed: range = pick < 0.64 ? 5.4...10.0 : pick < 0.90 ? 10...27 : 27...60
        }
        let seconds = Double.random(in: range, using: &rng)
        return ZoomPlan(seconds: seconds, ending: end)
    }
}

struct ZoomPlan: Equatable {
    let seconds: Double
    let ending: ZoomSettings.Ending
    var runTime: Double { max(3.6, seconds - ending.seconds) }
}

/// An analytic distance, not a per-tick pixel increment. Both sides of a
/// wrap sample the exact same skeleton, direction, and point in the stride.
struct VerticalRun {
    struct Sample {
        let anchor: SCPoint
        let phase: Double
        let yaw: Double
        let intensity: Double
        let end: Int32
        let endPhase: Double
        let repeatY: Double?
        let distance: Double
    }
    let plan: ZoomPlan
    let screen: CGRect
    let x: Double
    let size: Double
    let direction: Double
    let cycles: Double
    let laps: Int
    let offset: Double
    let stop: Double
    private(set) var time = 0.0

    init(plan: ZoomPlan, screen: CGRect, lane: Double, size: Double, tempo: Double) {
        self.plan = plan
        self.screen = screen
        self.size = size
        let inset = min(screen.width * 0.46, 1.17 * size)
        x = min(screen.maxX - inset, max(screen.minX + inset, lane))
        direction = x < screen.midX ? 1 : -1
        offset = min(0.52, 1.27 * size / max(screen.height, 1))
        stop = max(0.145, min(0.33, size * 0.67 / max(screen.height, 1)))
        let rate = min(1.32, max(0.73, 1.08 * sqrt(tempo)))
        laps = max(3, Int((rate * plan.runTime - stop - offset).rounded()))
        cycles = Double(laps) + stop + offset
    }

    var complete: Bool { time >= plan.runTime + plan.ending.seconds }
    var now: Sample { sample(time) }
    mutating func advance(_ dt: Double) {
        if dt.isFinite { time += min(0.08, max(0, dt)) }
    }
    func sample(_ seconds: Double) -> Sample {
        let run = plan.runTime
        let u = min(1, max(0, seconds / run))
        // Begin at a brisk bound. The last pass takes about a quarter of
        // the first one's time. The phase integral never resets at a seam.
        let lap = cycles * (0.37 * u + 0.63 * u * u) - offset
        let stride = run * (2.95 * u + 1.23 * u * u)
        let elapsed = max(0, seconds - run)
        let t = min(1, elapsed / plan.ending.seconds)
        let end = elapsed > 0 ? plan.ending.kind : 0
        let distance = lap * screen.height
        let y: Double
        let repeatY: Double?
        var phase = stride
        var yaw = direction * Double.pi
        let speed = u * (1 - pow(min(1, max(0, (u - 0.96) * 25)), 2))
        if elapsed <= 0 {
            let i = max(0, floor(lap))
            let local = (lap - i) * screen.height
            y = screen.maxY - local
            if local > screen.height / 2 {
                repeatY = -screen.height
            } else if i > 0 {
                repeatY = screen.height
            } else {
                repeatY = nil
            }
        } else {
            let length = min(0.32, plan.ending.seconds * 0.25)
            let braking = min(1, elapsed / length)
            let coast = min(0.245, cycles / run * 1.63 * length / 3)
            y = screen.maxY - (stop + coast * (1 - pow(1 - braking, 3))) * screen.height
            let turn = min(1, t / 0.25)
            yaw -= direction * (Double.pi - 0.23) * turn * turn * (3 - 2 * turn)
            phase += 5.41 * length * (braking - 0.5 * braking * braking)
            repeatY = nil
        }
        let weave = sin(u * Double.pi) * sin(2 * Double.pi * lap * 0.23) * size * 0.083
        return Sample(
            anchor: SCPoint(x: x + weave, y: y), phase: phase - floor(phase), yaw: yaw,
            intensity: max(0, speed), end: end, endPhase: t, repeatY: repeatY, distance: distance)
    }
    func pose(_ engine: OpaquePointer) {
        let s = now
        sc_sprint_pose(engine, s.phase, s.intensity, s.anchor, s.yaw, s.end, s.endPhase)
    }
}

/// One chance as the companion goes to a different screen. A periodic
/// check for a moved game window must never roll the dice a second time.
struct SpareRun {
    private var selected: ZoomPlan?
    private var lastEnding: ZoomSettings.Ending?
    private var exitAt: Double?
    private var lane = 0.0
    private(set) var run: VerticalRun?
    var busy: Bool { exitAt != nil || run != nil }
    var watching: Bool { selected != nil }

    mutating func reset(_ engine: OpaquePointer) {
        if busy { sc_edge_return(engine) }
        exitAt = nil
        selected = nil
        run = nil
    }
    mutating func consider<R: RandomNumberGenerator>(
        _ settings: ZoomSettings, isCrosshair: Bool,
        using random: inout R
    ) {
        selected = settings.draw(
            using: &random, prior: lastEnding, isCrosshair: isCrosshair, otherDisplay: true)
    }
    mutating func prepare(
        _ engine: OpaquePointer, now: Double, since: Double, dt: Double, display: SCDisplay,
        pet: SCPoint, seat: SCPoint, size: Double, tempo: Double, allowed: Bool
    ) -> Bool {
        guard allowed, let plan = selected, display.height > 1.8 * size, display.width > 2 * size else {
            reset(engine)
            return false
        }
        let area = CGRect(x: display.left, y: display.top, width: display.width, height: display.height)
        if var trip = run {
            if trip.complete || area != trip.screen || sc_edge_away(engine) == 0 {
                reset(engine)
                return false
            }
            trip.advance(dt)
            trip.pose(engine)
            run = trip
            return true
        }
        if let started = exitAt {
            if pet.y > area.maxY + 1.05 * size {
                run = VerticalRun(plan: plan, screen: area, lane: lane, size: size, tempo: tempo)
                run?.pose(engine)
            } else if now - started > 3 {
                reset(engine)
                return false
            }
            return true
        }
        if since > 7 {
            reset(engine)
            return false
        }
        guard since > 1.7, hypot(pet.x - seat.x, pet.y - seat.y) < size * 1.7 else { return false }
        exitAt = now
        lastEnding = plan.ending
        let inset = min(area.width * 0.38, max(1.8 * size, area.width * 0.20))
        lane = pet.x < area.midX ? area.minX + inset : area.maxX - inset
        let out = SCPoint(x: lane, y: area.maxY + 2.4 * size)
        sc_lure(engine, SCLure())
        sc_send(
            engine,
            SCErrand(kind: Int32(SCErrandLeave.rawValue), at: out, look: seat, eye: seat, pressed: 0))
        return true
    }
}
