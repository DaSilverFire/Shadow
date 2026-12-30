import Foundation
import ShadowCore
@testable import ShadowMac

/// Link against the SwiftPM testable ShadowMac and ShadowCore objects using
/// the same compiler as script/pages.sh. Pass the path to an offline Collection.
/// No NSApplication, Desktop instance, live input, windows, network or updates.
@main @MainActor enum LivingLifecycle {
    static var checks = 0
    static var frames = 0
    static var failures = Set<String>()

    static func verify(_ good: Bool, _ message: String, line: UInt = #line) {
        checks += 1
        if !good { failures.insert("line \(line) · \(message)") }
    }
    static func near(_ a: SCPoint, _ b: SCPoint) -> Bool {
        hypot(a.x - b.x, a.y - b.y) < 0.0001
    }

    static func displays() {
        var plan = ScreenPlan()
        plan.occupied = [0, 4]
        plan.movies.blocked = [1, 5]
        verify(Desktop.safeDesks(plan, count: 7) == [2, 3, 6], "Protected screen exclusion")
        verify(Desktop.safeDesks(plan, count: 2).isEmpty, "No allowed screens")
        verify(Desktop.safeDesks(plan, count: 30) == [2, 3, 6, 7, 8, 9, 10, 11], "Screen count cap")
        let own = ProcessInfo.processInfo.processIdentifier
        let other: pid_t = own + 1
        let frame = CGRect(x: -720, y: 290, width: 520, height: 360)
        let rows = [ScreenPlan.Window(id: 99, owner: own, layer: 0, frame: frame),
                    .init(id: 0, owner: other, layer: 0, frame: frame),
                    .init(id: 88, owner: other, layer: 0, frame: CGRect(x: 100, y: 100, width: 2, height: 6)),
                    .init(id: 77, owner: other, layer: 3, frame: frame),
                    .init(id: 66, owner: other, layer: 0, frame: frame)]
        let tops = Desktop.perches(rows, ceiling: 760)
        verify(tops.map(\.key) == [77, 66], "Ignore own, empty and tiny surfaces")
        verify(tops.map(\.perch) == [0, 1], "Retain occluders but only use normal windows")
        verify(tops.last?.box.left == -720 && tops.last?.box.top == -470, "Surface conversion")
        let extra = (0..<90).map { ScreenPlan.Window(id: 120 + UInt($0), owner: other, layer: 0, frame: frame) }
        verify(Desktop.perches(extra, ceiling: 760).count == 64, "Surface limit")
        let screens = [CGRect(x: 0, y: 0, width: 900, height: 760),
                       CGRect(x: 900, y: 0, width: 900, height: 760)]
        let occupied = ScreenPlan.arrange([.init(id: 3, owner: other, layer: 0, frame: screens[1])],
                                         app: own, screens: screens)
        verify(Desktop.safeDesks(occupied, count: 2) == [0], "Background full-screen protection")
    }

    static func settings(_ prefs: Preferences, _ store: UserDefaults, _ root: URL, _ sample: URL) throws {
        let folder = root.appendingPathComponent("Visitors")
        let book = prefs.living
        verify(!book.layout.enabled && !book.layout.cursor.active && book.layout.occupants.isEmpty,
               "No fresh desktop side effects")
        let demo = LivingBook(store: store, folder: folder, demo: true)
        verify(demo.layout.objects.map(\.kind) == [.bed, .toys] && demo.layout.occupants.first?.identity == "Biscuit",
               "Demo furniture and friend")
        verify(!demo.activeDesktop && demo.layout.valid, "Demo stays off desktop")
        verify(PetNature.allCases.map(\.rawValue) == [0,1,2,3,4,5,6], "Personality identifiers")
        verify(RoomItem.allCases.map(\.rawValue) == [1,2,3,4,5,6], "Furniture identifiers")
        verify(CarryButton.allCases.map(\.rawValue) == [0,4,8,16], "Pickup button masks")
        var settings = book.layout
        settings.enabled = true
        settings.windows = true
        settings.surprises = false
        settings.pickup = .middle
        settings.pointerGames = true
        settings.cursor = CursorFinish(trail: .paws, click: .hearts, tint: 0x2448af, intensity: 0.62)
        settings.objects = [PlacedItem(kind: .bed, x: 0.23, y: 0.84),
                            PlacedItem(kind: .box, screen: 1, x: 0.68, y: 0.88)]
        settings.nature["Shadow"] = .curious
        book.layout = settings
        let reopened = LivingBook(store: store, folder: folder, demo: true)
        verify(reopened.layout == settings && reopened.activeDesktop, "Desk preferences persist")
        verify(reopened.effects == settings.cursor, "Cursor options persist")
        var invalid = settings
        invalid.objects.append(invalid.objects[0])
        verify(!invalid.valid, "Duplicate object keys")
        invalid = settings
        invalid.objects[0].size = 2
        verify(!invalid.valid, "Unsafe furniture size")
        invalid = settings
        invalid.cursor.intensity = .infinity
        verify(!invalid.valid, "Nonfinite intensity")
        invalid = settings
        invalid.occupants = [LivingSeat("Biscuit", name: "A"), LivingSeat("Biscuit", name: "B")]
        verify(!invalid.valid, "Duplicate seat identities")
        let original = try Data(contentsOf: sample)
        let bad = root.appendingPathComponent("Broken.shadowpet")
        try Data("[]".utf8).write(to: bad)
        do {
            try book.invite(bad, prefs: prefs)
            verify(false, "An invalid guest was accepted")
        } catch {
            verify(book.layout.occupants.isEmpty && book.guests.isEmpty, "No orphan guests on failed import")
        }
        let missing = root.appendingPathComponent("Uninstalled.shadowpet")
        try PetFile(name: "Visiting", template: "Clover").write(missing)
        do {
            try book.invite(missing, prefs: prefs)
            verify(false, "An uninstalled guest was accepted")
        } catch {
            verify(book.layout.occupants.isEmpty && book.guests.isEmpty, "Missing model leaves no guest")
        }
        book.add("Shadow", prefs: prefs)
        book.add("Biscuit", prefs: prefs)
        book.add("Biscuit", prefs: prefs)
        verify(book.layout.occupants.count == 1 && !prefs.livingChoices().contains("Biscuit"),
               "No primary or duplicate friend")
        try book.invite(sample, prefs: prefs, minutes: 5)
        book.add("Latte", prefs: prefs)
        verify(book.layout.occupants.count == 2 && book.active.count == 2, "Two extra seats maximum")
        let seat = book.layout.occupants[1]
        let file = folder.appendingPathComponent(seat.id.uuidString + ".shadowpet")
        verify(seat.guest && seat.repeatVisits && seat.duration == 5, "Guest schedule")
        verify(try Data(contentsOf: file) == original, "Guest bytes copied without edits")
        let restored = LivingBook(store: store, folder: folder, demo: false)
        let visitor = try restored.load(seat, prefs: prefs)
        verify(restored.layout == book.layout && visitor.name == book.guests[seat.id]?.name, "Reopened saved guest")
        verify(!seat.phase(seat.started.addingTimeInterval(300)).active, "Visit ends at exact boundary")
        verify(seat.phase(seat.started.addingTimeInterval(1200)).remaining == 300, "Return after fifteen minutes")
        book.refreshVisits(now: seat.started.addingTimeInterval(301))
        verify(!book.active.contains(seat.id) && book.guests.isEmpty, "Away guests release cached models")
        book.refreshVisits(now: seat.started.addingTimeInterval(1201))
        verify(book.active.contains(seat.id), "Scheduled visitor returns")
        book.schedule(seat.id, minutes: 13, repeatVisits: false)
        verify(book.layout.occupants[1] == seat, "Ignore invalid visit lengths")
        book.schedule(seat.id, minutes: 0, repeatVisits: true)
        let indefinite = book.layout.occupants[1]
        verify(!indefinite.repeatVisits && indefinite.phase(Date.distantFuture).active, "Stay indefinitely")
        let loaded = try book.load(indefinite, prefs: prefs)
        verify(loaded.finish == visitor.finish, "Guest design survives reactivation")
        verify(try Data(contentsOf: sample) == original, "Guest original unchanged")
    }

    static func exercise(_ prefs: Preferences, _ model: CatModel, _ root: URL) {
        let book = prefs.living
        let group = LivingScene(seed: 351)
        var options = sc_defaults()
        options.size = 94
        var home = SCOutput()
        home.clip = Int32(SCIdle.rawValue)
        home.opacity = 1
        home.phase = 0.32
        home.anchor = SCPoint(x: 540, y: -180)
        home.hotspot = SCPoint(x: 530, y: -231)
        home.marker = 0.71
        home.nextTick = 0.033
        var point = home.hotspot
        var now = 0.0
        var held: UInt32 = 0
        var press: UInt32 = 0
        var studio = false
        var screens = [SCDisplay(left: 0, top: -760, width: 1040, height: 760),
                       SCDisplay(left: 1040, top: -760, width: 1100, height: 760)]
        var windows = [SCRoamSurface]()
        func tick(_ count: Int = 1) {
            for _ in 0..<count {
                now += 1.0 / 60.0
                frames += 1
                group.advance(now: now, options: options, layout: book.layout, pointer: point,
                              held: held, press: press, screens: screens, displayIDs: Array(screens.indices),
                              windows: windows, primary: home, yaw: 0.19, studio: studio)
                press = 0
                verify(group.next > 0 && group.next <= 0.25, "Valid refresh timer")
                var output = home, portrait = SCPortrait()
                group.replaceIfNeeded(&output, &portrait)
                verify(near(home.hotspot, output.hotspot), "Pointer hotspot is untouched")
                if group.driven {
                    verify(near(output.anchor, group.actors[0].anchor) && output.marker >= 1,
                           "Driven primary and visible marker")
                    verify(portrait.boneCount > 0 && portrait.span > 0 && portrait.yaw.isFinite,
                           "Driven primary has a pose")
                } else {
                    verify(output.marker == home.marker && output.phase == home.phase && near(output.anchor, home.anchor),
                           "Pass-through preserves cursor follower")
                }
                for i in group.cast.indices where group.actors[i].visible != 0 && group.actors[i].driven != 0 {
                    guard let body = group.cast[i] else { verify(false, "Unbound guest actor at slot \(i), frame \(frames), wanted \(group.wanted), screens \(screens.count)"); continue }
                    let pose = body.drawing
                    verify(pose.boneCount > 0 && pose.span.isFinite && pose.span > 0 && pose.yaw.isFinite,
                           "Bound pet has skeletal data")
                    verify(near(body.output.anchor, group.actors[i].anchor) && near(pose.anchor, body.output.anchor),
                           "Portrait and scene have a common root")
                }
            }
        }
        let desk = screens[0]
        group.prepare(prefs, main: model)
        verify(group.cast.allSatisfy { $0 != nil } && group.visiting, "Primary, friend and visitor bound")
        weak var lead: LivingScene.Body?
        lead = group.cast[0]
        weak var friend: LivingScene.Body?
        friend = group.cast[1]
        weak var guest: LivingScene.Body?
        guest = group.cast[2]
        group.prepare(prefs, main: model)
        verify(group.cast[0] === lead && group.cast[1] === friend && group.cast[2] === guest,
               "Unchanged seats preserve live engines")
        tick(20)
        verify(!group.driven && group.actors[0].personality == PetNature.curious.rawValue,
               "Stationary pointer stays with primary")
        verify(group.objects.filter { $0.visible != 0 }.count == 2, "Visible furniture on two screens")
        screens = [desk]
        tick(5)
        verify(group.objects.filter { $0.visible != 0 }.count == 1, "Furniture on removed screens disappears")
        group.ask(SCLiveGroom, slot: 1, partner: 0)
        tick(94)
        verify(group.actors[1].event == SCLiveGroom.rawValue && group.actors[1].lead == 1 && group.driven,
               "Matched social pair")
        point = group.actors[1].anchor
        point.y -= 28
        held = 4
        press = 4
        tick()
        verify(group.actors[1].event == SCLivePet.rawValue && group.actors[0].partner == -1,
               "Picking a friend interrupts the pair")
        tick(25)
        verify(group.actors[1].event == SCLiveLift.rawValue, "Hold to pick up a friend")
        for _ in 0..<15 { point.x += 6; point.y -= 2; tick() }
        held = 0
        tick()
        verify(group.actors[1].event == SCLiveToss.rawValue, "Release carries drag momentum")
        tick(110)
        verify(!group.driven && near(group.actors[0].anchor, home.anchor), "Primary catches up smoothly")
        point = group.actors[0].anchor
        point.y -= 36
        studio = true
        held = 1
        press = 1
        tick(30)
        verify(group.driven && group.actors[0].event == SCLiveLift.rawValue, "Studio supports left drag")
        group.pause(now: now)
        verify(!group.wanted && !group.driven && group.actors.allSatisfy { $0.visible == 0 },
               "Pause cancels dragging and hides actors")
        verify(group.cast[0] === lead && group.cast[1] === friend && group.cast[2] === guest,
               "Pause retains bound models")
        studio = false
        held = 0
        now += 3600
        tick(2)
        verify(!group.driven && group.actors.allSatisfy { $0.event == 0 }, "Resume without a stale drag")
        windows = [SCRoamSurface(key: 133, box: SCDisplay(left: 105, top: -470, width: 700, height: 360), perch: 1)]
        book.layout.objects[0].ledge = true
        tick(10)
        verify(group.riding && group.objects[0].ledge == 133, "Pin furniture to the selected window")
        group.ask(SCLiveJump)
        tick(100)
        verify(group.actors[0].ledge == 133 && group.driven, "Primary on ledge")
        let prior = group.actors[0].anchor
        windows[0].box.left += 15
        windows[0].box.top += 9
        tick()
        verify(near(group.actors[0].anchor, SCPoint(x: prior.x + 15, y: prior.y + 9)), "Ride a moving window")
        windows = []
        tick()
        verify(group.actors[0].event == SCLiveFall.rawValue && group.objects[0].falling == 1,
               "Actor and object fall immediately on close")
        tick(170)
        let seat = book.layout.occupants[1]
        weak var guestModel: CatModel?
        guestModel = guest?.model
        book.schedule(seat.id, minutes: 5, repeatVisits: true)
        let started = book.layout.occupants[1].started
        book.refreshVisits(now: started.addingTimeInterval(300))
        group.prepare(prefs, main: model)
        tick(2)
        verify(guest == nil && guestModel == nil && !group.visiting && group.actors[2].visible == 0,
               "An expired visit releases its engine and model")
        book.refreshVisits(now: started.addingTimeInterval(1200))
        group.prepare(prefs, main: model)
        tick(5)
        verify(group.visiting && group.actors[2].visible != 0 && group.cast[1] === friend,
               "Returning visitor leaves the friend's engine alone")
        guest = group.cast[2]
        group.release()
        verify(!group.visiting && guest == nil && lead == nil && friend == nil,
               "Release while a guest is present clears ownership and visiting status")
        group.prepare(prefs, main: model)
        tick()
        lead = group.cast[0]
        friend = group.cast[1]
        guest = group.cast[2]
        guestModel = guest?.model
        verify(lead != nil && friend != nil && guest != nil, "All seats can be rebound")
        book.remove(seat.id)
        group.prepare(prefs, main: model)
        tick()
        verify(guest == nil && guestModel == nil && !group.visiting && group.actors[2].visible == 0,
               "Leaving guest releases engine and model")
        let copy = root.appendingPathComponent("Visitors/\(seat.id.uuidString).shadowpet")
        verify(!FileManager.default.fileExists(atPath: copy.path), "Removed private guest copy")
        group.ask(SCLiveCuddle, partner: 1)
        tick(75)
        screens = []
        tick()
        verify(group.actors.allSatisfy { $0.visible == 0 && $0.event == 0 } &&
               group.objects.allSatisfy { $0.visible == 0 } && group.quiet, "No stale state after release")
        verify(!group.wanted && !group.driven && group.cast.allSatisfy { $0 == nil },
               "All protected surfaces release the cast")
        verify(friend == nil && lead == nil, "No engines retained after release")
        screens = [desk]
        book.remove(book.layout.occupants[0].id)
        book.layout.objects = [PlacedItem(kind: .bed, x: 0.22, y: 0.78)]
        book.layout.windows = false
        book.layout.surprises = true
        book.layout.pointerGames = false
        book.layout.nature["Shadow"] = .natural
        // Exercise the original bed handoff independently of local time.
        // Adaptive can choose a chase or a sprint in the afternoon.
        book.layout.setHabit(LivingHabit(routine: .classic), for: "Shadow")
        group.prepare(prefs, main: model)
        tick(420)
        verify(group.driven && group.actors[0].event == SCLiveBed.rawValue,
               "Stationary primary explores by itself")
        point.x += 150
        home.hotspot = point
        home.anchor.x += 150
        let resting = group.actors[0].anchor
        tick()
        verify(group.driven && group.actors[0].event == 0 &&
               abs(group.actors[0].anchor.x - resting.x) < 12, "Handoff to cursor starts without a snap")
        tick(160)
        verify(!group.driven && near(group.actors[0].anchor, home.anchor), "Ordinary follower resumes")
        group.reset()
        verify(group.quiet && !group.wanted && group.objects.allSatisfy { $0.visible == 0 } &&
               group.actors.allSatisfy { $0.visible == 0 }, "Reset clears public snapshots")
        group.release()
    }

    static func run() throws {
        guard CommandLine.arguments.count == 2 else {
            print("Usage: LivingLifecycle COLLECTION")
            exit(2)
        }
        let base = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let scratch = ProcessInfo.processInfo.environment["TMPDIR"].map { URL(fileURLWithPath: $0, isDirectory: true) }
            ?? FileManager.default.temporaryDirectory
        let root = scratch.appendingPathComponent("DeskTest-" + UUID().uuidString)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: false)
        defer { try? FileManager.default.removeItem(at: root) }
        let name = "local.shadowcat.check." + UUID().uuidString
        let store = UserDefaults(suiteName: name)!
        defer { store.removePersistentDomain(forName: name) }
        let supply = PetSupply(bundled: base.appendingPathComponent("Cats"),
                               root: root.appendingPathComponent("Companions"), sibling: base)
        let sample = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().appendingPathComponent("Creator/Details/Bramley.shadowpet")
        weak var finalPreferences: Preferences?
        weak var finalBook: LivingBook?
        weak var finalModel: CatModel?
        do {
            let prefs = Preferences(store: store, library: PetLibrary(root.appendingPathComponent("Models")), supply: supply)
            finalPreferences = prefs
            finalBook = prefs.living
            guard let entries = supply.catalog?.pets, entries.filter({$0.included}).count == supply.files().count,
                  [12,15,21].contains(supply.files().count), let path = supply.file("Shadow"), let model = CatModel(url: path) else {
                verify(false, "Use the original or Habitats starter collection.")
                return
            }
            finalModel = model
            displays()
            try settings(prefs, store, root, sample)
            exercise(prefs, model, root)
            var rail=LivingWindowTrack()
            let ledge=SCRoamSurface(key:91,box:SCDisplay(left:-700,top:325,width:320,height:240),perch:1)
            rail.observe([ledge],at:0,smoothing:true)
            var moved=ledge
            moved.box.left+=64;moved.box.top+=16
            rail.observe([moved],at:1,smoothing:true)
            verify(rail.moving(1.014) && near(SCPoint(x:rail.surfaces(1.019)[0].box.left,
                y:rail.surfaces(1.019)[0].box.top),SCPoint(x:-668,y:333)),"Ride advances within a survey interval")
            verify(!rail.moving(1.04) && rail.surfaces(1.04)[0].box.left == -636,"Ride reaches the new ledge")
            rail.observe([ledge],at:2,smoothing:true)
            rail.observe([],at:2.01,smoothing:true)
            verify(rail.surfaces(2.012).isEmpty,"Closed surfaces vanish immediately")
            let pair=LivingScene()
            prefs.living.add("Biscuit",prefs:prefs)
            verify(prefs.protects("Biscuit") && prefs.libraryReason("Biscuit") != nil,"Roommate download stays available")
            pair.prepare(prefs,main:model)
            let firstKey=pair.cast[0]?.key
            prefs.cat="Biscuit"
            verify(prefs.living.layout.occupants.first?.member=="Shadow","Pointer promotion swaps seats")
            pair.prepare(prefs,main:model)
            verify(firstKey != pair.cast[0]?.key && pair.cast[1]?.key == firstKey,"Identity survives shared model reuse")
            prefs.cat="Shadow"
            prefs.living.remove(prefs.living.layout.occupants[0].id)
            pair.release()
            // Leave an active timer behind, to catch a timer retaining its book.
            prefs.living.add("Mochi", prefs: prefs)
            prefs.living.schedule(prefs.living.layout.occupants[0].id, minutes: 5, repeatVisits: true)
        }
        verify(finalPreferences == nil && finalBook == nil && finalModel == nil, "Model and schedule owners released")
    }

    static func main() throws {
        try run()
        for failure in failures.sorted() { print("FAIL", failure) }
        print("Living lifecycle \(failures.isEmpty ? "PASS" : "FAIL") · \(checks) checks, \(frames) synthetic frames")
        if !failures.isEmpty { exit(1) }
    }
}
