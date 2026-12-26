import AppKit
import ShadowCore

@testable import ShadowMac

/// Isolated native checks. Each trip enters by dwelling at a real screen
/// coordinate. No app preference, input monitor or game is needed.
@MainActor enum EdgeChecks {
    static func check(_ files: [URL]) {
        let standard = SCDisplay(left: -1540, top: -130, width: 1540, height: 940)
        let neighbor = SCDisplay(left: 0, top: 40, width: 1680, height: 1152)
        let mouse = SCPoint(x: -1, y: 200)
        precondition(
            ScreenEdge.find(
                mouse, size: 108, home: standard, screens: [standard, neighbor],
                bottom: true, threshold: 8) == nil)
        precondition(
            ScreenEdge.find(
                mouse, size: 108, home: standard, screens: [standard],
                bottom: true, threshold: 8)?.side == .right)
        let above = SCPoint(x: -1539, y: -113)
        precondition(
            ScreenEdge.find(above, size: 108, home: standard, screens: [], bottom: true, threshold: 9)
                == nil)
        let below = SCPoint(x: -500, y: 809)
        precondition(
            ScreenEdge.find(below, size: 92, home: standard, screens: [], bottom: false, threshold: 9)
                == nil)

        let suite = "local.shadow.tests.features.\(UUID().uuidString)"
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        store.set(Data(#"{"diameter":11,"innerPercent":65,"inner":7341056}"#.utf8), forKey: "dotStyle.v1")
        let prefs = Preferences(store: store)
        precondition(!prefs.gameSight.enabled && prefs.edges.enabled)
        precondition(prefs.dotStyle.diameter == 11 && prefs.dotStyle.writing.kind == .dot)
        let first = CGRect(x: -1920, y: 123, width: 1920, height: 1080)
        let second = CGRect(x: 0, y: 0, width: 1366, height: 768)
        var sight = GameSight(enabled: true)
        precondition(sight.point(in: first) == CGPoint(x: -960, y: 663))
        sight.place(CGPoint(x: 20, y: 45), in: CGSize(width: 80, height: 60))
        precondition(sight.point(in: first) == CGPoint(x: -1440, y: 393))
        precondition(GameMarker.placement(in: first, screens: [second, first], style: sight)?.0 == 1)
        precondition(GameMarker.placement(in: first, screens: [second], style: sight) == nil)
        precondition(GameMarker.placement(in: .null, screens: [first], style: sight) == nil)
        for k in [1.0, 1.5, 2.0, 3.0] {
            let whereTo = sight.point(in: second, scale: k)
            precondition(
                abs(whereTo.x - second.width / 4) <= 0.51 / k
                    && abs(whereTo.y - second.height / 4) <= 0.51 / k)
        }
        prefs.gameSight = sight
        prefs.edges.greeting = .hop
        prefs.dotStyle.writing = TextPointer(kind: .ends, color: 0xec4334, height: 26, weight: 2)
        let after = Preferences(store: store)
        precondition(
            after.gameSight == sight && after.edges.greeting == .hop && after.dotStyle == prefs.dotStyle)
        let view = PointerDot(frame: CGRect(x: 0, y: 0, width: 121, height: 144))
        let point = CGPoint(x: 73.25, y: 43.75)
        for kind in TextPointer.Kind.allCases {
            prefs.dotStyle.writing.kind = kind
            view.show(at: point, away: 1, typing: true, style: prefs.dotStyle, textCursor: .hover)
            let elements = view.layer!.sublayers!
            guard let beam = elements.compactMap({ $0 as? CAShapeLayer }).first else {
                fatalError("Missing text layer")
            }
            if kind == .dot || kind == .ring {
                precondition(beam.isHidden && !elements[0].isHidden)
                if kind == .dot {
                    let dot = elements[0]
                    precondition(dot.position == point && dot.backgroundColor == prefs.dotStyle.rim)
                    precondition(dot.sublayers?.first?.backgroundColor == prefs.dotStyle.center)
                    let size = dot.frame.width
                    view.show(at: point, away: 1, style: prefs.dotStyle, textCursor: .selecting)
                    precondition(dot.position == point && dot.frame.width < size && size < prefs.dotStyle.diameter)
                }
            } else {
                precondition(!beam.isHidden && elements[0].isHidden && beam.position == point)
            }
            view.show(at: point, away: 1, style: prefs.dotStyle, textCursor: .hidden)
            precondition(beam.isHidden && elements[0].isHidden)
            view.show(at: point, away: 0, style: prefs.dotStyle)
            precondition(beam.isHidden && !elements[0].isHidden && view.hitTest(point) == nil)
        }
        var feedback = TextMouse()
        func sample(_ n: UInt32?, _ down: UInt32 = 0, text: Bool = true) -> TextMouse.Phase {
            feedback.sample(at: point, overText: text, count: n, buttons: down)
        }
        precondition(sample(10) == .hover && sample(11) == .hidden && sample(11) == .hidden)
        precondition(sample(11, 1) == .selecting && sample(12, 1, text: false) == .selecting)
        precondition(sample(12, text: false) == .plain && sample(12) == .hover)
        precondition(sample(13) == .hidden)
        feedback.wake()
        precondition(sample(13) == .hover && sample(14) == .hidden)
        precondition(feedback.sample(at: point, overText: true, count: 14, buttons: 0, pressed: 1) == .hover)
        precondition(sample(15) == .hidden && sample(nil) == .hover && sample(32) == .hover)
        precondition(sample(33) == .hidden)
        let moved = CGPoint(x: point.x + 0.5, y: point.y)
        precondition(feedback.sample(at: moved, overText: true, count: 33, buttons: 0) == .hover)
        precondition(feedback.sample(at: moved, overText: true, count: 34, buttons: 0, scrolled: true) == .hover)
        print("Text dot, exact selection point, typing, mouse return and secure input checked")
        let panel = SightPanel()
        precondition(
            panel.ignoresMouseEvents && !panel.canBecomeKey && !panel.canBecomeMain && !panel.isOpaque)
        panel.close()

        let biscuit = CatModel(url: files.first { CatModel.name($0) == "Biscuit" }!)!
        prefs.chooseDogs(true)
        prefs.createPet()
        var costume = ChristmasLook.deer.clothes
        costume.tip = .rings
        costume.tipColor = 0xffffff
        costume.glint = .star
        costume.glintColor = 0x55dfa5
        var dog = PetProfile(nickname: "Pickle", finish: costume)
        dog.welcome = .hop
        prefs.save(dog, on: biscuit)
        let created = prefs.cat
        precondition(
            prefs.isDog && prefs.designs(dogs: true) == [created] && prefs.designs(dogs: false).isEmpty)
        prefs.chooseDogs(false)
        precondition(!prefs.isDog && prefs.cat == "Shadow")
        prefs.chooseDogs(true)
        let again = Preferences(store: store)
        precondition(
            again.cat == created && again.profile.finish == costume && again.profile.welcome == .hop)
        precondition(again.thumbnail(for: created) != nil)
        again.removePet(created)
        precondition(again.cat == "Biscuit" && again.designs(dogs: true).isEmpty)
        precondition(again.profile(for: "Biscuit") == PetProfile())

        let points = [SCPoint(x: -1538, y: 345), mouse, below]
        for url in files {
            autoreleasepool {
                let pet = CatModel(url: url)!
                for shape in GameSight.Shape.allCases {
                    sight.shape = shape
                    for side in GameSight.Side.allCases {
                        sight.side = side
                        let image = sight.artwork(pet, scale: 2)!
                        precondition(image.width == Int(sight.radius) * 4 && image.height == image.width)
                    }
                }
                for (i, p) in points.enumerated() {
                    visit(
                        pet, point: p, screen: standard, rate: [30, 60, 120][i], speed: [0.5, 1.0, 2.0][i],
                        interrupt: false)
                    visit(pet, point: p, screen: standard, rate: 60, speed: 1, interrupt: true)
                }
            }
        }
        print(
            "Checked precise I-beams, game placement, dog designs, \(files.count*10) sights and \(files.count*6) edge visits."
        )
    }

    static func visit(
        _ pet: CatModel, point: SCPoint, screen: SCDisplay, rate: Int, speed: Double, interrupt: Bool
    ) {
        let engine = sc_create(72)!
        defer { sc_destroy(engine) }
        sc_use_model(engine, pet.handle)
        sc_cursor_mode(engine, 2)
        sc_nap_after(engine, 60)
        var player = EdgePlay()
        var input = SCInput()
        var o = sc_defaults()
        o.speed = speed
        o.size = 108
        o.idleDelay = 15
        var habits = EdgeHabits(game: .both, greeting: .wave, delay: 0.5)
        habits.zoom.frequency = .off
        input.screen = screen
        input.scale = 1
        var steps = [EdgePlay.Step]()
        var firstClick = false
        var waved = false
        var sawReach = false
        var clickFrame = -1
        var pawFrame = -1
        var prev = SCPoint()
        for i in 0..<(rate * 13) {
            input.now = 15 + Double(i) / Double(rate)
            input.pointer =
                i < rate / 2
                ? SCPoint(x: screen.left + screen.width / 2, y: screen.top + screen.height / 2) : point
            let click = interrupt && player.step == .reaching && !firstClick
            input.pressed = click ? 1 : 0
            player.prepare(
                engine, input, options: o, home: screen, displays: [screen], habits: habits, allowed: true)
            var f = sc_step(engine, o, input)
            player.finish(engine, &f, now: input.now, size: o.size)
            if steps.last != player.step { steps.append(player.step) }
            precondition(f.hotspot.x == input.pointer.x && f.hotspot.y == input.pointer.y)
            if player.step == .reaching { sawReach = true }
            if sc_flourish_active(engine) == Int32(SCFlourishWave.rawValue) { waved = true }
            if click {
                firstClick = true
                clickFrame = i
                precondition(sc_edge_away(engine) == 0, "The first click must end the trip")
            }
            // The existing dash queues a tap while the paw is still beyond reach.
            if firstClick && pawFrame < 0 && f.clip == Clip.left.rawValue { pawFrame = i }
            if i > rate * 2 && player.step == .reaching {
                precondition(
                    hypot(prev.x - f.anchor.x, prev.y - f.anchor.y) < 0.42 * o.size, "Edge reach jumped")
            }
            prev = f.anchor
        }
        precondition(
            steps.contains(.leaving) && steps.contains(.peeking) && sawReach
                && (interrupt ? firstClick : waved) && !player.traveling,
            "\(pet.name) \(point) \(rate)Hz \(speed)x interrupt \(interrupt) visited \(steps)")
        precondition(steps.filter { $0 == .leaving }.count == 1)
        if interrupt {
            precondition(
                pawFrame >= clickFrame && Double(pawFrame - clickFrame) / Double(rate) < 0.23,
                "\(pet.name) missed an interrupt at \(point), \(clickFrame) to \(pawFrame)")
        }
    }
}
