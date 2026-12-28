import CoreGraphics
import Foundation
import ShadowCore

enum Greeting: String, CaseIterable, Codable {
    case surprise = "Surprise"
    case run = "Run"
    case wave = "Wave"
    case hop = "Hop"
    case snuggle = "Nuzzle"
    case play = "Play"
    case sneeze = "Sneeze"
    case grab = "Catch"
    case kiss = "Kiss"
    case show = "Show"

    static let surprises: [Greeting] = [.wave, .kiss, .grab, .snuggle, .show, .hop, .sneeze, .play]

    func kind(_ turn: Int) -> Int32 {
        switch self {
        case .run: return 0
        case .wave: return Int32(SCFlourishWave.rawValue)
        case .hop: return Int32(SCFlourishHop.rawValue)
        case .snuggle: return Int32(SCFlourishSnuggle.rawValue)
        case .play: return Int32(SCFlourishPlay.rawValue)
        case .sneeze: return Int32(SCFlourishSneeze.rawValue)
        case .grab: return Int32(SCFlourishCatch.rawValue)
        case .kiss: return Int32(SCFlourishKiss.rawValue)
        case .show: return Int32(SCFlourishShow.rawValue)
        case .surprise:
            return Self.surprises[max(0, turn) % Self.surprises.count].kind(0)
        }
    }
    func label(for family: PetSpecies) -> String {
        if let index = Self.surprises.firstIndex(of: self) {
            switch family {
            case .fox: return ["Brush wave", "Nose kiss", "Firefly leap", "Cheek press",
                               "Turn and yip", "Pounce twice", "Sneeze", "Snow dig"][index]
            case .rabbit: return ["Paw hello", "Bunny kiss", "Butterfly tap", "Ear cuddle",
                                  "Ear salute", "Binky hop", "Sniffle", "Burrow"][index]
            case .redPanda: return ["Paw fan", "Cheek kiss", "Paws up", "Brush cuddle",
                                    "Tail parade", "Branch hop", "Achoo", "Leaf pat"][index]
            case .raccoon: return ["Finger wave", "Send a kiss", "Star grab", "Nose rub",
                                   "Lookout", "Skitter", "Dust sneeze", "Treasure hunt"][index]
            case .squirrel: return ["Tail hello", "Cheek kiss", "Acorn catch", "Paw nibble", "Tail flag", "Branch leap", "Chirp", "Quick dig"][index]
            case .skunk: return ["Gentle wave", "Heart puff", "Berry catch", "Cheek lean", "Plume pose", "Side step", "Snuffle", "Leaf dig"][index]
            case .hamster: return ["Paw hello", "Kiss", "Seed catch", "Cheek rub", "Pocket pose", "Scamper", "Squeak", "Dig"][index]
            case .guineaPig: return ["Paw hello", "Little kiss", "Carrot catch", "Chin scritch", "Whistle", "Popcorn", "Sniff", "Root about"][index]
            case .wolf: return ["Salute", "Nose kiss", "Air catch", "Pack greeting", "Moon pose", "Long jump", "Huff", "Snow dig"][index]
            case .bear: return ["Paw wave", "Big kiss", "Honey catch", "Bear hug", "Bear stand", "Bounce", "Grumble", "Scoop"][index]
            case .otter: return ["Paddle wave", "Nose kiss", "Pebble catch", "Cheek pats",
                                 "Float pose", "River leap", "Sneeze", "Paddle"][index]
            case .ferret: return ["Paw hello", "Whisker kiss", "Quick grab", "Head rub",
                                  "Lookout", "Side hop", "Snuffle", "Dig"][index]
            default: break
            }
        }
        let dog = family == .dog
        if dog && self == .snuggle { return "Tilt" }
        if self == .play { return dog ? "Bow" : "Pounce" }
        if self == .grab { return dog ? "Air catch" : "Flycatcher" }
        if self == .show { return dog ? "Howl" : "Arch" }
        if self == .kiss { return dog ? "Kisses" : "Kiss" }
        return rawValue
    }
}

struct EdgeHabits: Equatable, Codable {
    enum Game: String, CaseIterable, Codable {
        case mix = "Mix"
        case peek = "Peek"
        case hook = "Reach"
        case both = "Both"
    }
    var enabled = true
    var bottom = true
    var game = Game.mix
    var greeting = Greeting.surprise
    var delay = 0.7
    var sprintOptions: ZoomSettings?
    var zoom: ZoomSettings {
        get { sprintOptions ?? ZoomSettings() }
        set { sprintOptions = newValue == ZoomSettings() ? nil : newValue }
    }
    var wait: Double { delay.isFinite ? min(2.5, max(0.35, delay)) : 0.7 }
}

/// In the engine's top-down screen coordinates. Rule out the *whole* area
/// that the head, legs or tail might occupy beyond the edge. At a seam the
/// existing walk across both monitors is the only behavior that should run.
struct ScreenEdge: Equatable {
    enum Side: Equatable { case left, right, bottom }
    let side: Side
    let area: CGRect

    var facing: Double { side == .right ? -1 : 1 }
    func along(_ p: SCPoint) -> Double { side == .bottom ? p.x : p.y }
    func inward(_ p: SCPoint) -> Double {
        switch side {
        case .left: return p.x - area.minX
        case .right: return area.maxX - p.x
        case .bottom: return area.maxY - p.y
        }
    }
    func anchor(_ position: Double, outside: Double, size: Double) -> SCPoint {
        switch side {
        case .left, .right:
            let y = min(area.maxY - 0.23 * size, max(area.minY + 1.17 * size, position + 0.37 * size))
            return SCPoint(x: (side == .left ? area.minX : area.maxX) - facing * outside * size, y: y)
        case .bottom:
            let x = min(area.maxX - 0.84 * size, max(area.minX + 0.84 * size, position))
            return SCPoint(x: x, y: area.maxY + size * outside)
        }
    }
    static func find(
        _ point: SCPoint, size: Double, home: SCDisplay, screens: [SCDisplay],
        bottom: Bool, threshold: Double
    ) -> Self? {
        let box = CGRect(x: home.left, y: home.top, width: home.width, height: home.height)
        guard size > 0, box.width > 1.86 * size, box.height > 1.5 * size,
            box.insetBy(dx: -0.1, dy: -0.1).contains(CGPoint(x: point.x, y: point.y)),
            point.y > box.minY + max(30, 0.43 * size)
        else { return nil }
        let side: Side
        if point.x - box.minX <= threshold {
            side = .left
        } else if box.maxX - point.x <= threshold {
            side = .right
        } else if bottom && box.maxY - point.y <= threshold {
            side = .bottom
        } else {
            return nil
        }
        let edge = Self(side: side, area: box)
        let a = edge.anchor(edge.along(point), outside: 0, size: size)
        let zone: CGRect
        if side == .bottom {
            zone = CGRect(x: a.x - 1.5 * size, y: box.maxY, width: 3 * size, height: 3.6 * size)
        } else {
            zone = CGRect(
                x: side == .left ? box.minX - 3.6 * size : box.maxX,
                y: a.y - 1.7 * size, width: 3.6 * size, height: 2.7 * size)
        }
        for screen in screens {
            let other = CGRect(x: screen.left, y: screen.top, width: screen.width, height: screen.height)
            if other != box && !zone.intersection(other).isEmpty { return nil }
        }
        return edge
    }
}

/// One excursion per visit. An actual mouse button, scrolling, a toy,
/// a text field or a change of display takes priority over playing.
struct EdgePlay {
    enum Step: Equatable {
        case following, waiting, leaving, hiding, peeking, reaching, sprinting, returning
    }
    private(set) var step = Step.following
    private var edge: ScreenEdge?
    private var start = 0.0
    private var along = 0.0
    private var initial = 0.0
    private var touched = false
    private var rearm = true
    private var pick = -1
    private var side = 1.0
    private var first = 1
    private var second = false
    private var last = -1.0
    private var elapsed = 0.0
    private var greeting: Int32 = 0
    private var subsequent = 0
    private var pendingReturn = false
    private var returningFromOffscreen = false
    private var idle = 0.0
    private var lastEnding: ZoomSettings.Ending?
    private var sprint: VerticalRun?
    var repeatY: Double? { sprint?.now.repeatY }

    var traveling: Bool {
        step == .leaving || step == .hiding || step == .peeking || step == .reaching || step == .sprinting
    }
    var animated: Bool { traveling || step == .returning }

    mutating func stop(_ engine: OpaquePointer) {
        if traveling { sc_edge_return(engine) }
        edge = nil
        step = .following
        pendingReturn = false
        returningFromOffscreen = false
        sprint = nil
        last = -1
        greeting = 0
    }
    mutating func welcome(fromOffscreen: Bool) {
        pendingReturn = true
        returningFromOffscreen = fromOffscreen
    }
    private mutating func comeBack(
        _ engine: OpaquePointer, _ now: Double, _ habits: EdgeHabits, greet: Bool
    ) {
        sc_edge_return(engine)
        sprint = nil
        step = .returning
        start = now
        edge = nil
        rearm = false
        greeting = greet ? habits.greeting.kind(subsequent) : 0
        if greet { subsequent = (subsequent + 1) % Greeting.surprises.count }
    }
    private func ease(_ x: Double) -> Double {
        let t = min(1, max(0, x))
        return t * t * (3 - 2 * t)
    }
    mutating func prepare(
        _ engine: OpaquePointer, _ input: SCInput, options: SCOptions,
        home: SCDisplay, displays: [SCDisplay], habits: EdgeHabits, allowed: Bool
    ) {
        let now = input.now
        let p = input.pointer
        let size = options.size * input.scale
        let gap = last < 0 ? 0 : now - last
        last = now
        let dt = min(0.09, max(0, gap))
        let interrupt =
            input.held != 0 || input.pressed != 0 || input.hold != 0 || abs(input.scroll) > 0.001
        guard allowed && habits.enabled && !interrupt && size > 0 else {
            if step != .following || pendingReturn { stop(engine) }
            if interrupt { rearm = false }
            return
        }
        if pendingReturn {
            pendingReturn = false
            side = p.x < home.left + home.width / 2 ? 1 : -1
            // On a single display, leave the foreground game completely
            // clear. A surprise can begin when the screen is free again.
            var random = SystemRandomNumberGenerator()
            if returningFromOffscreen, home.height > 1.8 * size, home.width > 2 * size,
                let plan = habits.zoom.draw(
                    using: &random, prior: lastEnding, isCrosshair: false, otherDisplay: false)
            {
                let area = CGRect(x: home.left, y: home.top, width: home.width, height: home.height)
                let x = area.midX - side * area.width * 0.30
                let below = SCPoint(x: x, y: area.maxY + 2.35 * size)
                sc_send(
                    engine,
                    SCErrand(kind: Int32(SCErrandLeave.rawValue), at: below, look: p, eye: p, pressed: 0))
                sprint = VerticalRun(plan: plan, screen: area, lane: x, size: size, tempo: options.speed)
                step = .sprinting
                lastEnding = plan.ending
                returningFromOffscreen = false
                rearm = false
                sprint?.pose(engine)
                return
            }
            returningFromOffscreen = false
            comeBack(engine, now, habits, greet: true)
        }
        if step == .returning {
            if now - start > 4.0 || greeting == 0 { step = .following }
            return
        }
        if traveling && sc_edge_away(engine) == 0 {
            stop(engine)
            return
        }
        if var trip = sprint {
            let rect = CGRect(x: home.left, y: home.top, width: home.width, height: home.height)
            guard rect == trip.screen, habits.zoom.frequency != .off, abs(size - trip.size) < 1 else {
                stop(engine)
                return
            }
            if trip.complete {
                comeBack(engine, now, habits, greet: false)
            } else {
                trip.advance(dt)
                trip.pose(engine)
                sprint = trip
            }
            return
        }
        let threshold = traveling ? max(18, size * 0.38) : max(5, min(size * 0.086, 11))
        let near = ScreenEdge.find(
            p, size: size, home: home, screens: displays, bottom: habits.bottom, threshold: threshold)
        if !rearm && !traveling {
            if ScreenEdge.find(
                p, size: size, home: home, screens: displays, bottom: habits.bottom,
                threshold: max(40, size * 0.85)) == nil
            {
                rearm = true
            }
            return
        }
        guard let near else {
            if traveling {
                comeBack(engine, now, habits, greet: false)
            } else {
                step = .following
                edge = nil
            }
            return
        }
        if near != edge {
            if traveling {
                comeBack(engine, now, habits, greet: false)
                return
            }
            edge = near
            start = now
            step = .waiting
            initial = near.along(p)
            return
        }
        let whereNow = near.along(p)
        if step == .waiting {
            if abs(whereNow - initial) > max(9, size * 0.15) {
                initial = whereNow
                start = now
                return
            }
            if now - start < habits.wait { return }
            let away = near.anchor(whereNow, outside: 2.35, size: size)
            if sc_edge_depart(engine, away) == 0 { return }
            step = .leaving
            along = whereNow
            initial = whereNow
            touched = false
            side = near.side == .bottom ? (p.x < near.area.midX ? 1 : -1) : near.facing
            if habits.game == .mix {
                pick = pick < 0 ? Int.random(in: 0...2) : (pick + Int.random(in: 1...2)) % 3
            }
            first = habits.game == .hook || (habits.game == .mix && pick == 1) ? 2 : 1
            second = habits.game == .both || (habits.game == .mix && pick == 2)
            start = now
            elapsed = 0
            idle = 0
            rearm = false
            return
        }
        guard traveling else { return }
        if abs(whereNow - initial) > max(5, size * 0.105) { touched = true }
        if abs(whereNow - initial) > max(95, 1.85 * size) || now - start > 12 || gap > 0.55 {
            comeBack(engine, now, habits, greet: false)
            return
        }
        along += (whereNow - along) * (1 - exp(-dt / 0.11))
        if step == .leaving { return }
        elapsed += dt * options.speed
        idle += dt * options.speed / Clip.idle.seconds
        if step == .hiding {
            guard elapsed >= 0.11 else { return }
            var random = SystemRandomNumberGenerator()
            if let plan = habits.zoom.draw(
                using: &random, prior: lastEnding, isCrosshair: false, otherDisplay: false)
            {
                lastEnding = plan.ending
                let margin = min(near.area.width * 0.35, max(1.36 * size, near.area.width * 0.157))
                let lane =
                    near.side == .bottom
                    ? along : near.side == .left ? near.area.minX + margin : near.area.maxX - margin
                sprint = VerticalRun(
                    plan: plan, screen: near.area, lane: lane, size: size, tempo: options.speed)
                step = .sprinting
                sprint?.pose(engine)
                return
            }
            step = first == 1 ? .peeking : .reaching
            elapsed = 0
        }
        let kind = Int32(step == .peeking ? SCFlourishPeek.rawValue : SCFlourishHook.rawValue)
        let t = elapsed / sc_flourish_seconds(kind)
        let next = step == .peeking && (second || touched)
        // A tiny recoil as the chin emerges. Hide for the turn, then let
        // the shared locomotion controller bring the animal home.
        let reveal = ease(t / 0.227) + 0.046 * exp(-pow((t - 0.25) / 0.084, 2))
        let k = first == 1 && step == .reaching ? 1 : reveal
        let hidden = near.side == .bottom ? 1.48 : 1.12
        let visible = near.side == .bottom ? 0.245 : 0.058
        let depth = hidden + (visible - hidden) * k
        let anchor = near.anchor(along, outside: depth, size: size)
        let yaw = side * (near.side == .bottom ? 0.056 : 0.12)
        sc_edge_pose(engine, kind, min(t, 1), side, idle, anchor, yaw)
        if t >= 1 {
            if next {
                elapsed = 0
                step = .reaching
            } else {
                comeBack(engine, now, habits, greet: true)
            }
        }
    }
    mutating func finish(_ engine: OpaquePointer, _ frame: inout SCOutput, now: Double, size: Double) {
        if traveling {
            if sc_edge_away(engine) == 0 {
                step = .following
                edge = nil
                return
            }
            frame.nextTick = min(frame.nextTick, 1.0 / 60)
            frame.marker = 1
            if step == .leaving, let edge {
                let outside = -edge.inward(frame.anchor)
                if outside > 1.34 * size {
                    step = .hiding
                    elapsed = 0
                } else if now - start > 2.5 {
                    stop(engine)
                }
            }
        } else if step == .returning && now - start > 0.38 && frame.clip == Clip.idle.rawValue
            && frame.velocity < 3 && greeting != 0
        {
            sc_flourish(engine, greeting, side)
            greeting = 0
            frame.nextTick = 0
            step = .following
        } else if step == .waiting {
            frame.nextTick = min(frame.nextTick, 1.0 / 30)
        }
    }
}
