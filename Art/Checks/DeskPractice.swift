// Link to the testable ShadowMac module and ShadowCore.o in an isolated copy
// of the QA app with the production room, furniture and starter resources.
// This fixture only renders its own view. No global event posting, input
// monitors, screen capture, desktop overlays, permissions or normal profile.
// Run the fixture with OUTPUT [--replay]. OUTPUT must be a new directory.
// The optional short pass checks both room edges, replays and handoffs.
import AppKit
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main @MainActor enum DeskPracticeChecks {
    struct Action {
        let event: SCLivingEvent
        let name: String
        let peak: Double
        init(_ event: SCLivingEvent, _ name: String, _ peak: Double = 0.46) {
            self.event = event
            self.name = name
            self.peak = peak
        }
        var number: Int32 { Int32(event.rawValue) }
        var pair: Bool {
            (SCLiveChase.rawValue...SCLiveSleepTogether.rawValue).contains(event.rawValue) || event == SCLiveCompete || event == SCLiveTag || event == SCLiveHighFive || event == SCLiveLeapfrog || event == SCLiveDuet || event == SCLiveBoop
        }
    }

    static let moves = [
        Action(SCLivePet, "Pet"), Action(SCLiveLift, "Lift"), Action(SCLiveToss, "Toss", 0.08),
        Action(SCLiveJump, "Jump", 0.51), Action(SCLiveFall, "Drop", 0.04), Action(SCLiveChase, "Chase"),
        Action(SCLiveWrestle, "Wrestle", 0.28), Action(SCLiveCuddle, "Cuddle"), Action(SCLiveGroom, "Groom"),
        Action(SCLiveSteal, "Steal", 0.54), Action(SCLiveSleepTogether, "Shared nap", 0.62),
        Action(SCLiveKnock, "Knock", 0.51), Action(SCLiveDizzy, "Tail spin", 0.77),
        Action(SCLiveStartle, "Startle", 0.38), Action(SCLiveCompete, "Race"), Action(SCLiveMimic, "Mimic"),
        Action(SCLiveZoomies, "Zoomies"), Action(SCLiveBoxNap, "Box nap"), Action(SCLiveBed, "Bed"),
        Action(SCLiveScratch, "Scratch"), Action(SCLiveEat, "Food"), Action(SCLiveTunnel, "Tunnel", 0.17),
        Action(SCLiveToy, "Toy"), Action(SCLiveTag, "Tag", 0.397),
        Action(SCLiveHighFive, "High five", 0.425), Action(SCLiveLeapfrog, "Leapfrog", 0.28),
        Action(SCLiveLedgePeek, "Ledge peek", 0.36), Action(SCLiveBalance, "Tightrope", 0.56),
        Action(SCLivePounce, "Pounce", 0.47), Action(SCLiveOrbit, "Orbit", 0.67),
        Action(SCLiveClimb, "Climb up", 0.46), Action(SCLiveSlide, "Slide down", 0.56),
        Action(SCLiveDuet, "Dance duet", 0.42), Action(SCLiveBoop, "Nose boop", 0.455)
    ]
    static var errors = [String]()
    static var samples = 0
    static var trials = 0
    static func require(_ condition: Bool, _ message: String) {
        if !condition {
            print("FAIL", message)
            errors.append(message)
        }
    }

    // Do not run the display link. Each frame goes through the same render
    // function as a display pulse, with the time supplied by this test.
    @MainActor final class Fixture {
        let prefs: Preferences
        let book: LivingBook
        let album: CatAlbum
        let panel: NSPanel
        let stage: DeskPractice
        let host: NSView
        let folder: URL
        let size: CGSize
        let step = 1.0 / 30.0
        var clock = 1.0
        var shelf = true
        var suffix: String { "\(Int(size.width))x\(Int(size.height))" }

        init(_ prefs: Preferences, _ album: CatAlbum, _ size: CGSize, _ folder: URL) {
            self.prefs = prefs
            book = prefs.living
            self.album = album
            self.size = size
            self.folder = folder
            let rect = NSRect(origin: .zero, size: size)
            stage = DeskPractice(frame: rect)
            host = NSView(frame: rect)
            host.wantsLayer = true
            let scenery = NSHostingView(rootView: PlayScenery(scene: .sunroom, night: false))
            scenery.frame = rect
            host.addSubview(scenery)
            host.addSubview(stage)
            panel = NSPanel(contentRect: rect, styleMask: [.nonactivatingPanel, .borderless],
                            backing: .buffered, defer: false)
            panel.isReleasedWhenClosed = false
            panel.alphaValue = 0
            panel.ignoresMouseEvents = true
            panel.hasShadow = false
            panel.becomesKeyOnlyIfNeeded = true
            panel.contentView = host
            panel.setContentSize(size)
            panel.orderBack(nil)
            setup()
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            settle(0.12)
        }
        func close() {
            stage.end()
            panel.orderOut(nil)
            panel.contentView = nil
            panel.close()
        }
        func setup(_ cue: LivingCue? = nil) {
            let current = shelf
            let binding = Binding(get: { current }, set: { [weak self] next in self?.shelf = next })
            let info = LivingCanvas(prefs: prefs, album: album, book: book, running: false, editing: false,
                                    effects: false, cue: cue, selection: .constant(nil), shelf: binding)
            stage.setup(info)
        }
        func tick(_ count: Int = 1) {
            for _ in 0..<count {
                clock += step
                autoreleasepool { stage.render(now: clock) }
                samples += 1
                if samples % 12 == 0 { settle(0.001) }
            }
        }
        func settle(_ seconds: Double) {
            CATransaction.flush()
            RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds))
        }
        func picture(_ name: String) throws {
            // The second pet uses asynchronous Metal presentation. First
            // drain the prior draw, then ask for exactly this simulation
            // instant so the pair in the saved image shares a timestamp.
            settle(0.035)
            stage.render(now: clock)
            settle(0.042)
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let area = host.bounds
            guard let raster = host.bitmapImageRepForCachingDisplay(in: area) else {
                require(false, "No image at \(name)"); return
            }
            host.cacheDisplay(in: area, to: raster)
            guard let bytes = raster.representation(using: .png, properties: [:]) else {
                require(false, "PNG encoding \(name)"); return
            }
            try bytes.write(to: folder.appendingPathComponent(suffix + "-" + name + ".png"))
        }
        func send(_ type: NSEvent.EventType, _ point: CGPoint) {
            guard let e = NSEvent.mouseEvent(with: type, location: stage.convert(point, to: nil),
                                             modifierFlags: [], timestamp: clock, windowNumber: panel.windowNumber,
                                             context: nil, eventNumber: 1, clickCount: 1, pressure: 0) else {
                require(false, "Could not create local test event")
                return
            }
            switch type {
            case .leftMouseDown: stage.mouseDown(with: e)
            case .leftMouseDragged: stage.mouseDragged(with: e)
            case .leftMouseUp: stage.mouseUp(with: e)
            case .mouseMoved: stage.mouseMoved(with: e)
            default: break
            }
        }
        func start(_ move: Action) -> UInt {
            stage.group.reset()
            var layout = LivingLayout.preview()
            layout.surprises = false
            var key: UInt = 0
            if move.event == SCLiveKnock {
                let prop = PlacedItem(kind: .toys, x: 0.5, y: 0.42, ledge: true)
                layout.objects.append(prop)
                key = prop.key
            } else if let item = RoomItem.allCases.first(where: { $0.move == move.event }) {
                if let prop = layout.objects.first(where: { $0.kind == item }) {
                    key = prop.key
                } else {
                    let prop = PlacedItem(kind: item, x: 0.5, y: 0.87, size: item.initial)
                    layout.objects.append(prop)
                    key = prop.key
                }
            }
            book.layout = layout
            setup()
            tick(12)
            require(stage.bounds.size == size, "Changed practice bounds \(suffix)")
            require(stage.group.actors.filter { $0.visible != 0 }.count == 2, "Missing actor \(suffix)")
            return key
        }
        func run(_ move: Action, pictures: Bool) throws {
            let key = start(move)
            let slot = move.event == SCLiveDizzy ? 1 : 0
            setup(LivingCue(move: move.event, actor: slot, item: key))
            let label = "\(suffix) \(move.name)"
            var frames = 0, partners = 0, images = 0, delay = 0
            var progress = 0.0, maxLift = 0.0, leastOpacity = 1.0
            var finished = false, dropped = false, sleep = false, wake = false
            var lead = false, itemSeen = false, invalid = false
            let initial = stage.group.actors[slot].anchor
            var travel = 0.0
            for index in 0..<540 {
                if move.event == SCLiveMimic {
                    send(.mouseMoved, CGPoint(x: size.width * (0.5 + 0.28 * sin(Double(index) * 0.14)),
                                             y: size.height * 0.34))
                }
                tick()
                let scene = stage.group
                let actor = scene.actors[slot]
                if actor.event == move.number {
                    if frames == 0 { delay = index }
                    frames += 1
                    guard let body = scene.cast[slot] else { invalid = true; break }
                    let pose = body.drawing
                    invalid = invalid || actor.visible == 0 || actor.driven == 0 || !actor.eventPhase.isFinite ||
                        actor.eventPhase + 0.00001 < progress || pose.boneCount != 48 || pose.expressionClip != actor.clip ||
                        !pose.yaw.isFinite || pose.anchor.x != actor.anchor.x || pose.anchor.y != actor.anchor.y
                    lead = lead || actor.lead != 0
                    progress = max(progress, actor.eventPhase)
                    maxLift = max(maxLift, actor.lift)
                    leastOpacity = min(leastOpacity, actor.opacity)
                    travel = max(travel, hypot(actor.anchor.x - initial.x, actor.anchor.y - initial.y))
                    if move.pair {
                        let other = scene.actors[1 - slot]
                        if other.event == actor.event && other.visible != 0 && other.partner == slot &&
                            abs(other.eventPhase - actor.eventPhase) < 0.001 { partners += 1 }
                    }
                    if key > 0, let prop = scene.objects.first(where: { $0.key == key }) {
                        itemSeen = itemSeen || prop.actor == slot
                        dropped = dropped || prop.falling != 0
                    }
                    sleep = sleep || actor.clip == Int32(SCSleep.rawValue)
                    wake = wake || actor.clip == Int32(SCWake.rawValue)
                    if pictures && images == 0 && progress >= move.peak {
                        try picture(move.name); images += 1
                    }
                } else if frames > 0 {
                    finished = true
                    break
                }
            }
            print(label, "wait", delay, "frames", frames, "phase", String(format: "%.3f", progress),
                  "distance", Int(travel), "lift", Int(maxLift), "shared", partners, "item", itemSeen)
            trials += 1
            require(frames > 0 && finished, label + " never entered or returned")
            guard frames > 0 else {
                if pictures { try picture("Missing " + move.name) }
                return
            }
            require(!invalid && lead, label + " invalid actor, pose or timeline")
            if move.pair { require(partners == frames, label + " partner fell out of sync") }
            if key > 0 { require(itemSeen, label + " did not use the selected prop") }
            if move.event == SCLiveKnock { require(dropped, label + " prop stayed up") }
            if [SCLiveBed, SCLiveSleepTogether, SCLiveBoxNap].contains(move.event) {
                require(sleep && wake, label + " did not sleep and wake")
            }
            if [SCLiveJump, SCLiveLift, SCLiveToss, SCLiveStartle, SCLiveLeapfrog, SCLivePounce, SCLiveOrbit, SCLiveClimb, SCLiveSlide, SCLiveDuet].contains(move.event) {
                require(maxLift > 1, label + " stayed grounded")
            }
            if move.event == SCLiveTunnel { require(leastOpacity < 0.05, label + " never entered tunnel") }
            if [SCLiveMimic, SCLiveChase, SCLiveTag, SCLiveZoomies, SCLiveBalance, SCLiveLeapfrog, SCLivePounce, SCLiveOrbit, SCLiveClimb, SCLiveSlide, SCLiveDuet].contains(move.event) {
                require(travel > 5, label + " stationary")
            }
        }
        // Keep the same world and selected furniture between these commands,
        // as the buttons in the practice room do. One successful shot alone
        // misses stale prop bindings, especially after a fall.
        func replay() throws {
            let key = start(Action(SCLiveKnock, "Knock"))
            for attempt in 1...2 {
                setup(LivingCue(move: SCLiveKnock, actor: 0, item: key))
                var hit = false, fell = false, perched = false
                for _ in 0..<165 {
                    tick()
                    let actor = stage.group.actors[0]
                    if let prop = stage.group.objects.first(where: { $0.key == key }) {
                        perched = perched || prop.ledge != 0
                        fell = fell || prop.falling != 0
                    }
                    if actor.event == Int32(SCLiveKnock.rawValue) { hit = true }
                    else if hit { break }
                }
                print(suffix, "Knock replay", attempt, "perched", perched, "hit", hit, "fell", fell)
                require(hit && fell, suffix + " knock replay \(attempt)")
                if !hit || !fell { try picture("Missed replay \(attempt)") }
                tick(24)
            }
        }

        func interrupt() {
            _ = start(Action(SCLivePet, "Pet"))
            setup(LivingCue(move: SCLiveCuddle, actor: 0, item: 0))
            tick(31)
            require(stage.group.actors[0].event == Int32(SCLiveCuddle.rawValue), suffix + " interrupted cuddle never started")
            setup(LivingCue(move: SCLiveWrestle, actor: 1, item: 0))
            tick(24)
            let pair = stage.group.actors
            require(pair[0].event == Int32(SCLiveWrestle.rawValue) &&
                    pair[1].event == pair[0].event && pair[1].lead == 1, suffix + " failed pair handoff")
            setup(LivingCue(move: SCLivePet, actor: 0, item: 0))
            tick(8)
            let solo = stage.group.actors
            require(solo[0].event == Int32(SCLivePet.rawValue) && solo[1].partner == -1,
                    suffix + " stale gesture partner")
            // A drag can end outside the room. Test both exclusive bounds
            // without a desktop event or a new pointer sample inside.
            for move in [SCLiveMimic, SCLiveCompete] {
                let name = move == SCLiveMimic ? "Mimic after exiting right" : "Race after exiting bottom"
                let edge = move == SCLiveMimic
                    ? CGPoint(x: size.width + 8, y: size.height * 0.25)
                    : CGPoint(x: size.width * 0.31, y: -4)
                send(.leftMouseDown, CGPoint(x: 8, y: size.height - 8))
                tick(1)
                send(.leftMouseDragged, edge)
                tick(1)
                send(.leftMouseUp, edge)
                tick(2)
                setup(LivingCue(move: move, actor: 0, item: 0))
                var accepted = false
                for _ in 0..<60 {
                    tick()
                    if stage.group.actors[0].event == Int32(move.rawValue) {
                        accepted = true
                        break
                    }
                }
                print(suffix, name, accepted)
                require(accepted, suffix + " " + name)
            }
            send(.mouseMoved, CGPoint(x: size.width * 0.45, y: size.height * 0.32))
        }

        func rail() -> CALayer? {
            stage.layer?.sublayers?.first { layer in
                layer.sublayers?.contains { ($0 as? CATextLayer)?.string as? String == "Drag window" } ?? false
            }
        }
        func gestures() {
            for circle in [false, true] {
                _ = start(Action(SCLivePet,"Pet"))
                book.layout.pointerGames = true
                let r = min(size.height * 0.235, size.width * 0.31)
                let center = CGPoint(x:size.width * 0.37,y:size.height * 0.45)
                let wanted = circle ? SCLiveOrbit : SCLivePounce
                let label = circle ? "Circle" : "Wiggle"
                var seen = false
                var clips = Set<Int32>()
                for i in 0...34 {
                    let angle = (Double(i) / 30.0) * 2 * Double.pi
                    let point = CGPoint(x: center.x + r * cos(angle * (circle ? 1:2.5)),
                                        y: center.y + (circle ? r * sin(angle) : 0))
                    send(.mouseMoved, point)
                    tick()
                    let actor = stage.group.actors[0]
                    clips.insert(actor.clip)
                    if actor.event == wanted.rawValue {seen = true; break}
                }
                print(suffix,label,seen,"clips",clips.sorted())
                require(seen,suffix+" "+label+" did not activate from pointer motion")
                book.layout.pointerGames = false
                tick(2)
                require(stage.group.actors[0].event != wanted.rawValue,suffix+" "+label+" ignored opt-out")
            }
        }
        func windowTest() throws {
            _ = start(Action(SCLiveJump, "Jump"))
            guard let rail = rail() else { require(false, "No practice window \(suffix)"); return }
            let point = CGPoint(x: rail.frame.midX, y: rail.frame.midY)
            let target = CGPoint(x: point.x - size.width * 0.19, y: point.y - size.height * 0.06)
            send(.leftMouseDown, point)
            send(.leftMouseDragged, target)
            tick(3)
            send(.leftMouseUp, target)
            tick(2)
            require(abs(rail.frame.midX - point.x) > 10, "Practice window did not move \(suffix)")
            let close = CGPoint(x: rail.frame.minX + 15, y: rail.frame.midY)
            send(.leftMouseDown, close)
            send(.leftMouseUp, close)
            setup()
            tick(2)
            require(!shelf && rail.isHidden, "Practice window did not close \(suffix)")
            shelf = true
            setup()
            tick(2)
            require(!rail.isHidden, "Practice window did not return \(suffix)")
            print("Window drag, close and re-add", suffix)
        }
    }

    static func test(_ root: URL) throws {
        let suite = "local.shadowcat.deskpractice." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let prefs = Preferences(store: store, library: PetLibrary(root.appendingPathComponent("Models")))
        prefs.cat = "Shadow"
        prefs.page = .studio
        guard let body = prefs.downloads.supply.file("Shadow"), let model = CatModel(url: body) else {
            require(false, "Missing starter"); return
        }
        let album = CatAlbum(model)
        let all = Set(moves.map(\.number))
        require(all == Set(1..<Int32(SCLiveEventCount.rawValue)), "Event list incomplete")
        for size in [CGSize(width: 420, height: 372), CGSize(width: 364, height: 331), CGSize(width: 356, height: 166)] {
            let room = Fixture(prefs, album, size, root)
            defer { room.close() }
            for move in moves where !CommandLine.arguments.contains("--replay") && !CommandLine.arguments.contains("--gestures") {
                let shots = size.width == 420 || (size.width == 356 &&
                    [SCLiveTag, SCLiveCuddle, SCLiveWrestle, SCLiveScratch, SCLiveKnock, SCLiveBoxNap, SCLiveHighFive, SCLiveLeapfrog, SCLiveLedgePeek, SCLiveBalance, SCLivePounce, SCLiveOrbit, SCLiveClimb, SCLiveSlide, SCLiveDuet, SCLiveBoop].contains(move.event))
                try room.run(move, pictures: shots)
            }
            if CommandLine.arguments.contains("--gestures") {
                room.gestures()
                continue
            }
            try room.replay()
            room.interrupt()
            try room.windowTest()
        }
    }
    static func main() throws {
        setbuf(stdout, nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        guard args.count == 2 || (args.count == 3 && ["--replay", "--gestures"].contains(args[2])) else {
            print("Supply a fresh output directory, optionally followed by --replay or --gestures.")
            exit(2)
        }
        let root = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: false)
        try test(root)
        print("Practice room", trials, "activities,", samples, "render ticks,", errors.count, "failures")
        if !errors.isEmpty { exit(1) }
    }
}
