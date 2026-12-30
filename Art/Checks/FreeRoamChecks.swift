import AppKit
import ShadowCore

@testable import ShadowMac

@MainActor enum FreeRoamChecks {
    private static func monitorPolicy() {
        let suite = "local.shadowcat.free-play.tests." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let prefs = Preferences(store: store)
        var moment = SCRoamFrame()
        moment.move = Int32(SCRoamPerch.rawValue)
        precondition(moment.status == "Perched on a window")
        moment.meme = 1
        precondition(moment.status == "Performing on the spare screen")
        prefs.suspension = .fullscreen
        prefs.watching = true
        prefs.reportRoaming(moment.status)
        if !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
            precondition(prefs.status == moment.status)
        }
        prefs.reportRoaming(nil)
        prefs.watching = false
        prefs.suspension = .active
        precondition(prefs.status == Suspension.active.rawValue)
        let id = "test.theater"
        func decide(_ full: Bool, _ custom: Bool = false) -> DesktopRoute {
            DesktopRoute.choose(
                prefs, sleeping: false, identifier: id, detectedGame: false,
                customPointer: custom, fullscreen: full)
        }
        precondition(decide(true).reason == .fullscreen)
        precondition(decide(false, true).reason == .ownCursor)
        precondition(decide(false).reason == .active)
        prefs.gameMode = .crosshair
        precondition(decide(true).reason == .fullscreen && !decide(true).inGame)
        prefs.roaming.fullscreen = false
        precondition(decide(true).reason == .active && decide(true, true).reason == .ownCursor)
        prefs.roaming.play = false
        precondition(Preferences(store: store).roaming == prefs.roaming)
        let old = #"{"enabled":true,"windows":false,"play":true,"wallpaper":false,"fullscreen":false}"#
        let restored = try! JSONDecoder().decode(RoamSettings.self, from: Data(old.utf8))
        precondition(restored.memes && restored.enabled && !restored.windows && !restored.wallpaper)
        prefs.roaming.memes = false
        precondition(!Preferences(store: store).roaming.memes)
        prefs.roaming.memes = true
        precondition(Preferences(store: store).roaming.memes)
        prefs.roaming.fullscreen = true
        prefs.follow(FollowedApp(id: id, name: "Test")!)
        precondition(decide(true, true).follower == .game && !decide(true).allowsEdgePlay)
        prefs.stopFollowing(id)
        precondition(decide(true).reason == .fullscreen)
        let screens = [
            Display(frame: CGRect(x: 0, y: 0, width: 1440, height: 900)),
            Display(frame: CGRect(x: -900, y: -90, width: 900, height: 1440)),
            Display(frame: CGRect(x: 100, y: 900, width: 1200, height: 800)),
        ]
        let boxes = screens.map { $0.area(below: 900) }
        let owner: pid_t = 92
        let front = ScreenPlan.Window(id: 1, owner: owner, layer: 0, frame: boxes[0])
        let left = ScreenPlan.Window(id: 2, owner: owner, layer: 0, frame: boxes[1])
        let other = ScreenPlan.Window(id: 3, owner: 89, layer: 0, frame: boxes[2])
        let panel = ScreenPlan.Window(id: 4, owner: owner, layer: 3, frame: boxes[2])
        let normal = ScreenPlan.Window(
            id: 5, owner: owner, layer: 0, frame: boxes[0].insetBy(dx: 0, dy: 14))
        precondition(
            ScreenPlan.arrange([normal, other, panel], app: owner, screens: boxes).fullscreen.isEmpty)
        let both = ScreenPlan.arrange([front, left, other, panel], app: owner, screens: boxes)
        precondition(both.fullscreen == [0, 1])
        precondition(both.occupied == [0, 1, 2])
        let feet = SCPoint(x: 842, y: -80)
        func trip(_ free: [Display], _ busy: Set<Int> = []) -> Retreat {
            Retreat.plan(from: feet, size: 108, game: 0, displays: free, occupied: busy)
        }
        precondition(trip(screens, both.fullscreen).seat == 2)
        precondition(trip(screens, both.occupied).seat == nil)
        precondition(trip(screens, [2]).seat == 1)
        precondition(trip(screens, [0, 1, 2]).seat == nil)
        precondition(trip([screens[0], screens[0]]).seat == nil && trip([screens[0]]).seat == nil)
        precondition(!FreeRoam.ready(since: 2.8, from: feet, to: feet, size: 108))
        precondition(FreeRoam.ready(since: 2.86, from: feet, to: feet, size: 108))
        precondition(!FreeRoam.ready(since: 4, from: feet, to: trip(screens).at, size: 108))
        let stack = ScreenPlan.surfaces(
            [panel, other, left, front], inside: screens[2].open,
            excluding: owner, ceiling: 900)
        precondition(stack.count == 2 && stack[0].perch == 0 && stack[1].perch == 1)
        precondition(stack[1].box.top == screens[2].limits.top)
        var manners = Manners()
        for _ in 0..<12 {
            _ = manners.look(.own, moved: false, reports: 0, atEdge: false, pressed: false, elapsed: 0.1)
        }
        precondition(manners.makingWay)
        for _ in 0..<30 {
            _ = manners.look(
                .ordinary, moved: false, reports: 0, atEdge: false, pressed: false, elapsed: 0.1)
        }
        precondition(!manners.makingWay)

        // A late answer about a previous front app must never cause a departure.
        let started = DispatchSemaphore(value: 0)
        let finish = DispatchSemaphore(value: 0)
        var reads = 0
        let source = ScreenSurvey {
            precondition(!Thread.isMainThread)
            reads += 1
            if reads == 1 {
                started.signal()
                precondition(finish.wait(timeout: .now() + 3) == .success)
                return [front]
            }
            return [other]
        }
        var applied: [pid_t] = []
        source.changed = { applied.append($0) }
        source.watch(owner, on: boxes)
        precondition(started.wait(timeout: .now() + 2) == .success)
        for _ in 0..<10 { source.lookAgain() }
        source.watch(89, on: boxes)
        finish.signal()
        let deadline = Date(timeIntervalSinceNow: 3)
        while applied.isEmpty && Date() < deadline {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
        }
        precondition(applied == [89] && source.plan.fullscreen == [2] && reads == 2)
        source.stop()
        precondition(source.process == nil && source.plan == ScreenPlan())
    }

    private static func movement(_ room: SCDisplay, rate: Int) {
        let height = sc_roam_fit(room, 108)
        let route = FreeRoam(seed: 88451)
        let origin = SCPoint(x: room.left + height, y: room.top + room.height - height)
        let attention = SCPoint(x: room.left - 320, y: room.top + 90)
        let window = SCRoamSurface(
            key: 49,
            box: SCDisplay(
                left: room.left + room.width * 0.12, top: room.top + room.height * 0.50,
                width: room.width * 0.74, height: room.height * 0.35), perch: 1)
        var cover = window
        cover.perch = 0
        var settings = RoamSettings()
        var now = 0.0
        let dt = 1.0 / Double(rate)
        func begin() {
            route.start(room, size: height, at: origin, yaw: 0)
            precondition(route.fits(room, height) && route.asks(now))
        }
        func step(_ visitor: SCPoint? = nil) -> SCRoamFrame {
            now += dt
            let f = route.advance(
                dt, tempo: 1, attention: attention, settings: settings, tricks: true, visitor: visitor)
            precondition(f.anchor.x >= room.left && f.anchor.x < room.left + room.width)
            precondition(f.anchor.y >= room.top && f.anchor.y < room.top + room.height)
            precondition((0...1).contains(f.phase) && f.yaw.isFinite && f.air >= 0)
            precondition(f.size == height && f.move >= 0 && f.move <= 9)
            if f.play > 0 {
                precondition(f.toy.x > room.left && f.toy.x < room.left + room.width)
                precondition(f.toy.y > room.top && f.toy.y < room.top + room.height)
            }
            return f
        }
        begin()
        route.observe([cover, window], now: now)
        route.tryMove(SCRoamJump)
        precondition(step().ledge == 0, "A covered ledge was chosen")
        begin()
        route.observe([window], now: now)
        route.tryMove(SCRoamJump)
        var frame = step()
        precondition(frame.ledge == 49)
        for _ in 0..<rate * 3 where frame.activity != SCRoamPerch { frame = step() }
        precondition(frame.activity == SCRoamPerch && frame.ledge == 49)
        route.observe([], now: now)
        frame = step()
        precondition(frame.activity == SCRoamJump && frame.ledge == 0)
        begin()
        var acts = Set<Int32>()
        var last: PlayItem?
        var bag = Set<PlayItem>()
        var cycles = 0
        for _ in 0..<(rate * 680) {
            if route.asks(now) { route.observe([window], now: now) }
            let before = route.current?.toyKind
            let f = step()
            acts.insert(f.move)
            if before == nil, let item = f.toyKind {
                precondition(item != last && bag.insert(item).inserted)
                last = item
                if bag.count == PlayItem.allCases.count {
                    cycles += 1
                    bag.removeAll()
                }
            }
        }
        precondition(cycles >= 2 && acts.count == 10)
        begin()
        settings.play = false
        settings.windows = false
        settings.wallpaper = false
        for _ in 0..<(rate * 90) {
            let f = step()
            precondition(f.item == 0 && f.sink == 0 && f.ledge == 0)
        }
        begin()
        for _ in 0..<rate * 3 {
            let f = step(origin)
            precondition(f.activity == SCRoamWatch && f.anchor.x == origin.x && f.anchor.y == origin.y)
        }
        route.stop()
        precondition(!route.active && !route.fits(room, height))
    }

    private static func wallpaper() {
        let area = SCDisplay(left: -1200, top: 145, width: 1200, height: 720)
        let start = SCPoint(x: -976, y: 704)
        // Exposed edges, a narrow edge, both hidden and a window covering
        // the edge while the pet is approaching it.
        for pass in 0..<4 {
            let route = FreeRoam(seed: 1207)
            route.start(area, size: 112, at: start, yaw: 0)
            let window = SCRoamSurface(key: 1, box: area, perch: 1)
            var partial = window
            partial.box.left = -920
            partial.box.width = 875
            route.observe(pass == 1 ? [partial] : pass == 2 ? [window] : [], now: 0)
            route.tryMove(SCRoamDive)
            var entrance: Double?
            var exit: Double?
            var travelling = false
            for i in 0..<(90 * 14) {
                if pass == 3 && i == 12 { route.observe([window], now: 0.2) }
                let f = route.advance(
                    1.0 / 90, tempo: 1, attention: start, settings: RoamSettings(), tricks: true)
                if f.activity == SCRoamDive || f.activity == SCRoamEmerge {
                    let edge = f.anchor.x + f.direction * f.size * 0.94
                    precondition(min(abs(edge - area.left), abs(edge - area.left - area.width)) < 0.01)
                    if pass == 1 && f.direction > 0 { precondition(f.fold * 1.1 * f.size < 43.01) }
                    if f.fold > 0.22 {
                        if f.activity == SCRoamDive { entrance = f.direction } else { exit = f.direction }
                    }
                }
                if f.activity == SCRoamUnder {
                    precondition(f.sink == 1 && f.fold == 0 && f.play == 0)
                    travelling = travelling || (f.ripple > 0.3 && abs(f.anchor.x - area.left) > 165)
                }
            }
            if pass < 2 {
                precondition(entrance != nil && exit != nil && entrance != exit && travelling)
            } else {
                precondition(entrance == nil && exit == nil && !travelling)
            }
        }
    }
    private static func rotations() {
        let room = SCDisplay(left: -1700, top: -104, width: 1520, height: 880)
        let visitor = SCPoint(x: 834, y: 54)
        let route = FreeRoam(seed: 3583)
        let names = PetSpecies.allCases.map(\.favorite)
        var previous = [String: PlayItem]()
        var cycles = [String: Set<PlayItem>]()
        for _ in 0..<2 {
            for _ in PlayItem.allCases {
                for name in names {
                    route.start(room, size: 108, at: visitor, yaw: 1, pet: name)
                    let anchor = route.current!.anchor
                    precondition(anchor.x > room.left && anchor.x < room.left + room.width)
                    let reserved = route.next!
                    // An interrupted entrance and a later request from the
                    // preview don't spend this pet's place in its rotation.
                    route.stop()
                    route.start(room, size: 108, at: visitor, yaw: 0, pet: name)
                    route.tryMove(SCRoamChase, toy: .laser)
                    _ = route.advance(
                        0.01, tempo: 1, attention: visitor, settings: RoamSettings(), tricks: true)
                    precondition(route.next == reserved)
                    route.start(room, size: 108, at: visitor, yaw: 0, pet: name)
                    route.tryMove(SCRoamChase)
                    let action = route.advance(
                        0.01, tempo: 1, attention: visitor, settings: RoamSettings(), tricks: true)
                    precondition(action.toyKind == reserved && previous[name] != reserved)
                    precondition(cycles[name, default: []].insert(reserved).inserted)
                    previous[name] = reserved
                }
            }
            precondition(cycles.values.allSatisfy { $0.count == PlayItem.allCases.count })
            cycles.removeAll()
        }
        print(
            "Independent toy rotations, interrupted entrances, preview requests and bounded first frames passed"
        )
    }
    private static func memes() {
        let room = SCDisplay(left: -1930, top: -300, width: 1760, height: 810)
        let feet = SCPoint(x: -620, y: 208)
        let flow = FreeRoam(seed: 8091)
        let clips = RoamMeme.all
        precondition(clips.count == 56 && Set(clips.map(\.title)).count == clips.count)
        let models = CatModel.files()
        var settings = RoamSettings()
        func tick(_ tricks: Bool = true, visit: SCPoint? = nil) -> SCRoamFrame {
            flow.advance(1.0/60, tempo: 1, attention: feet, settings: settings, tricks: tricks, visitor: visit)
        }
        for family in PetSpecies.allCases {
            autoreleasepool {
                let owned = clips.filter { $0.family == family }
                precondition(owned.count == (family == .dog || family == .cat ? 8 :
                    family == .otter || family == .ferret ? 4 :
                    [.fox,.rabbit,.raccoon,.redPanda].contains(family) ? 5 : 2))
                let url = models.first { CatModel.name($0) == family.favorite }!
                let pet = CatModel(url: url)!
                let engine = sc_create(357)!
                defer { sc_destroy(engine) }
                sc_use_model(engine, pet.motionHandle)
                flow.start(room, size: 96, at: feet, yaw: -.pi, pet: pet.name,
                           movement: sc_model_species(pet.motionHandle))
                let next = flow.next
                precondition(!flow.tryMeme(clips.first { $0.family != family }!.id))
                var stamp = 0.0
                for expected in owned {
                    precondition(flow.tryMeme())
                    var f = tick()
                    precondition(f.meme == expected.id && !f.resting)
                    var marked = false
                    var timing = EffectTiming()
                    var cues = [PetEffect]()
                    while f.meme != 0 {
                        var portrait = SCPortrait()
                        let output = sc_roam_pose(engine, f, sc_defaults(), stamp, &portrait)
                        var position = 0.0
                        let sound = sc_motion_progress(engine, &position)
                        if let cue = timing.accent(sound, at: position) { cues.append(cue) }
                        precondition(timing.accent(sound, at: position) == nil)
                        precondition(portrait.boneCount == 48 && output.clip == Clip.idle.rawValue)
                        precondition(f.item == 0 && flow.next == next && f.elapsed < expected.seconds + 1)
                        marked = marked || portrait.markCount > 0
                        if f.memePhase == 1 { break }
                        f = tick()
                        stamp += 1.0/60
                    }
                    precondition(marked)
                    switch expected.id {
                    case 17: precondition(cues == Array(repeating: .clap, count: 5))
                    case 19: precondition(cues == [.third, .fifth, .tonic])
                    case 25: precondition(cues == [.highPing, .lowPing])
                    case 26: precondition(cues == [.bubble, .bubble, .twinkle])
                    case 27: precondition(cues == [.drumL, .drumR, .flam])
                    case 28: precondition(cues == [.rustle, .leap])
                    case 29: precondition(cues == [.paw, .boop, .question])
                    case 31: precondition(cues == [.paw, .rustle, .paw])
                    case 33: precondition(cues == [.rustle, .twinkle])
                    case 35: precondition(cues == [.leap, .dough, .rustle])
                    case 37: precondition(cues == [.boop, .boop, .clap])
                    case 40: precondition(cues == [.flip, .flip, .twinkle])
                    case 41: precondition(cues == [.bubble, .bubble, .bubble, .rustle])
                    case 43: precondition(cues == [.leaves, .rustle, .boop])
                    case 45: precondition(cues == [.nibble, .nibble, .nibble, .question])
                    case 46: precondition(cues == [.leaves, .leaves, .leap])
                    case 47: precondition(cues == [.paws, .paws, .land])
                    case 48: precondition(cues == [.paw, .paw, .twinkle])
                    case 49: precondition(cues == [.nibble, .crunch, .nibble])
                    case 50: precondition(cues == [.roll, .paw, .paw, .land])
                    case 51: precondition(cues == [.pop, .pop, .pop])
                    case 52: precondition(cues == [.drumL, .drumR, .drumL, .drumR])
                    case 53: precondition(cues == [.chime, .twinkle])
                    case 54: precondition(cues == [.sniff, .sniff, .leaves])
                    case 55: precondition(cues == [.bubble, .nibble, .nibble])
                    case 56: precondition(cues == [.rustle, .dough, .twinkle])
                    default: precondition(cues.isEmpty)
                    }
                }
                precondition(flow.tryMeme())
                for _ in 0..<50 { precondition(tick().meme > 0) }
                precondition(tick(visit: feet).meme == 0)
                settings.memes = false
                for _ in 0..<1800 { precondition(tick().meme == 0) }
                settings.memes = true
                precondition(tick(false).meme == 0 && !flow.tryMeme())
                flow.leave(engine)
                precondition(!flow.active && !flow.tryMeme())
            }
        }
        print("\(clips.count) Free Roam memes, all motion families, preview rotation, visitor and saved controls passed")
    }
    static func check() {
        memes()
        rotations()
        wallpaper()
        monitorPolicy()
        precondition(sc_roam_fit(SCDisplay(), 108) == 0)
        for rate in [12, 60, 120] {
            movement(SCDisplay(left: -1880, top: -1000, width: 1880, height: 970), rate: rate)
            movement(SCDisplay(left: 2048, top: 50, width: 700, height: 1580), rate: rate)
        }
        print(
            "Free Roam • 6 desktop runs, both orientations, 10 activities, all toys, window loss, privacy and stale surveys"
        )
    }
}
