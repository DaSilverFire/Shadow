import AppKit
import Carbon.HIToolbox
import ShadowCore

struct Display {
    let frame: NSRect
    let limits: SCDisplay
    /// What the menu bar and the Dock leave of it.
    let open: SCDisplay
    /// How tall the menu bar is. It is there even when it hides itself.
    let barHeight: Double
    init(_ screen: NSScreen) {
        let bar = max(screen.frame.maxY - screen.visibleFrame.maxY, NSStatusBar.system.thickness)
        self.init(frame: screen.frame, barHeight: min(60, bar), free: screen.visibleFrame)
    }
    init(frame: NSRect, barHeight: Double = 24, free: NSRect? = nil) {
        self.frame = frame
        self.barHeight = barHeight
        let rest = free ?? NSRect(x: frame.minX, y: frame.minY, width: frame.width, height: frame.height - barHeight)
        limits = SCDisplay(left: frame.minX, top: -frame.maxY, width: frame.width, height: frame.height)
        open = SCDisplay(left: rest.minX, top: -rest.maxY, width: rest.width, height: rest.height)
    }
    /// The same place measured from the top left of the main display.
    func area(below ceiling: Double) -> CGRect {
        CGRect(x: frame.minX, y: ceiling - frame.maxY, width: frame.width, height: frame.height)
    }
    func bar(below ceiling: Double) -> CGRect {
        var strip = area(below: ceiling)
        strip.size.height = barHeight
        return strip
    }
    /// A point of the engine's, in a window that covers this display.
    func local(_ p: SCPoint) -> CGPoint { CGPoint(x: p.x - frame.minX, y: -p.y - frame.minY) }
}

struct GameGate {
    static func reason(
        application: NSRunningApplication?, settings: Preferences, displayAsleep: Bool, ownCursor: Bool = false
    ) -> Suspension {
        if !settings.enabled { return .disabled }
        if displayAsleep { return .screen }
        guard let app = application, app.processIdentifier != ProcessInfo.processInfo.processIdentifier
        else { return .active }
        let identifier = app.bundleIdentifier ?? ""
        if settings.exclusions[identifier] != nil { return .excluded }
        guard settings.gamePause || settings.gameSight.enabled else { return .active }
        if settings.gameSight.enabled && settings.gameSight.games[identifier] != nil { return .game }
        let url = app.bundleURL ?? app.executableURL
        let category = url.flatMap {
            Bundle(url: $0)?.object(forInfoDictionaryKey: "LSApplicationCategoryType") as? String
        }
        let path = url?.path.lowercased() ?? ""
        if category == "public.app-category.games" || category?.hasSuffix("-games") == true
            || path.contains("/steamapps/common/") || path.contains("/epic games/")
            || path.contains("/gog galaxy/games/") || path.contains("/minecraft/runtime/")
        {
            return .game
        }
        let id = identifier.lowercased()
        let name = app.localizedName?.lowercased() ?? ""
        if [
            "com.roblox.robloxplayer", "com.roblox.roblox", "com.mojang.minecraft",
            "com.riotgames.leagueoflegends.gameclient", "com.valvesoftware.dota2",
            "com.blizzard.worldofwarcraft", "com.blizzard.starcraft2",
        ].contains(id)
            || [
                "roblox", "minecraft", "minecraft launcher", "world of warcraft", "stardew valley",
                "hades", "hollow knight", "terraria", "balatro", "league of legends",
            ].contains(name)
        {
            return .game
        }
        return ownCursor && settings.gamePause ? .ownCursor : .active
    }
}

final class Desktop: NSObject {
    /// The one on the desktop, so that a window can hand him over.
    private(set) static weak var current: Desktop?
    let preferences: Preferences
    private(set) var model: CatModel
    let album: CatAlbum
    let sounds: Soundboard
    /// Windows of ours, with pages that have a cat of their own.
    let homes = NSHashTable<NSWindow>.weakObjects()
    private let engine: OpaquePointer
    private let cursor = CursorLease()
    private let gameMarker = GameMarker()
    private var usingSight = false
    private var edges = EdgePlay()
    private var spare = SpareRun()
    private let surroundings = Surroundings()
    private var volume: VolumeWatch?
    private var music: MusicWatch?
    private var power: PowerWatch?
    /// There while he is, and while he is allowed to care.
    private var pad: TouchPad?
    private lazy var pulse = Pulse { [weak self] in self?.tick() }
    private var portrait = SCPortrait()
    private var lastPoint = NSPoint.zero
    private var lastMoved = 0.0
    private var lastTick = 0.0
    private var cursorMode = false
    private var retryCursorAt = 0.0
    private var pendingAction: Clip?
    private var pendingPop = false
    private var pendingMeme: (PetMeme, Double)?
    private var menuDepth = 0
    /// He came from a window of ours, to be on a menu that covers it.
    private var lent = false
    /// 1 at his own size. He makes himself small on a menu.
    private var stature = 1.0
    static let onMenu = 0.58
    private var currentMode: Int32 = -1
    private var displays: [Display] = []
    private var limits: [SCDisplay] = []
    private var ceiling = 0.0
    private var panels: [Int: CompanionPanel] = [:]
    /// macOS asks for an administrator's password, and he has to be up there with it.
    private var lofty = false {
        didSet {
            guard lofty != oldValue else { return }
            for panel in panels.values {
                panel.hideCat()
                panel.close()
            }
            panels.removeAll()
            surroundings.lookAgain()
        }
    }
    private var askedLoft = 0.0
    private func panel(on index: Int) -> CompanionPanel {
        if let there = panels[index] { return there }
        let fresh = CompanionPanel(on: displays[index], lofty: lofty)
        panels[index] = fresh
        return fresh
    }
    private var inputMonitor: Any?
    private var ownMonitor: Any?
    private var mouseSample = MouseSample()
    /// Where he is while another app has the pointer.
    private enum Outing { case none, leaving, gone, watching }
    private var outing = Outing.none
    private var retreat: Retreat?
    private var setOutAt = 0.0
    private var foundGameAt = 0.0
    private var arrowMovedAt = -Double.infinity
    private var manners = Manners()
    private let picture = CursorPicture()
    private let typingSpace = TypingSpace()
    private var textMouse = TextMouse()
    private var reports: UInt32 = 0
    private var screenAsleep = false
    private var away = false
    private var locked = false
    private var suppressed = false
    private var wasLowPower = false
    private(set) var reason: Suspension = .disabled
    var stateChanged: (() -> Void)?

    init?(model: CatModel, preferences: Preferences, sounds: Soundboard) {
        let chosen = model.wearing(preferences.profile.finish)
        self.model = chosen
        album = CatAlbum(chosen)
        self.preferences = preferences
        self.sounds = sounds
        sounds.match(chosen, speed: preferences.activeSpeed)
        guard CatRenderer.shared != nil, let instance = sc_create(UInt64.random(in: 1...UInt64.max)) else {
            return nil
        }
        engine = instance
        super.init()
        sc_use_model(engine, model.handle)
        sc_dog_bubbles(engine, 1)
        sc_nap_after(engine, preferences.activeNap)
        Self.current = self
    }
    deinit { sc_destroy(engine) }

    func start() {
        let center = NSWorkspace.shared.notificationCenter
        for kind in [
            NSWorkspace.didActivateApplicationNotification, NSWorkspace.activeSpaceDidChangeNotification,
            NSWorkspace.screensDidSleepNotification, NSWorkspace.screensDidWakeNotification,
            NSWorkspace.sessionDidResignActiveNotification, NSWorkspace.sessionDidBecomeActiveNotification,
            NSWorkspace.willSleepNotification, NSWorkspace.didWakeNotification,
        ] {
            center.addObserver(self, selector: #selector(workspaceChanged(_:)), name: kind, object: nil)
        }
        NotificationCenter.default.addObserver(
            self, selector: #selector(rebuildDisplays),
            name: NSApplication.didChangeScreenParametersNotification, object: nil)
        NotificationCenter.default.addObserver(
            self, selector: #selector(updatePower),
            name: .NSProcessInfoPowerStateDidChange, object: nil)
        NotificationCenter.default.addObserver(
            self, selector: #selector(menuOpened),
            name: NSMenu.didBeginTrackingNotification, object: nil)
        NotificationCenter.default.addObserver(
            self, selector: #selector(menuClosed),
            name: NSMenu.didEndTrackingNotification, object: nil)
        // The lock screen needs its arrow, and it covers him anyway.
        for name in ["com.apple.screenIsLocked", "com.apple.screenIsUnlocked"] {
            DistributedNotificationCenter.default().addObserver(
                self, selector: #selector(lockChanged(_:)), name: Notification.Name(name), object: nil,
                suspensionBehavior: .deliverImmediately)
        }
        let session = CGSessionCopyCurrentDictionary() as? [String: Any]
        locked = session?["CGSSessionScreenIsLocked"] as? Bool ?? false
        wasLowPower = ProcessInfo.processInfo.isLowPowerModeEnabled
        Overview.changed = { [weak self] in self?.expectOverview() }
        _ = Overview.isHeard
        volume = VolumeWatch { [weak self] in self?.request(.meow) }
        power = PowerWatch { [weak self] in self?.powerChanged($0) }
        rebuildDisplays()
    }
    @objc private func lockChanged(_ note: Notification) {
        locked = note.name.rawValue.hasSuffix("IsLocked")
        refresh()
    }
    private func hideCat() {
        for panel in panels.values { panel.hideCat() }
        #if SHADOW_AUDIT
            reportHidden()
        #endif
    }

    // ---- Menus of our own ----------------------------------------------------
    // While one is open no other window hears about the mouse, so he looks for himself.
    @objc private func menuOpened() {
        menuDepth += 1
        if menuDepth == 1 { expectMenu() }
        if menuDepth == 1, reason == .active, preferences.cursorOnly, let play = PlayView.current,
            let shift = play.lend(to: engine)
        {
            lent = true
            suppressed = false
            stature = play.stature
            _ = shift
        }
        expedite()
    }
    @objc private func menuClosed() {
        menuDepth = max(0, menuDepth - 1)
        if menuDepth == 0, lent {
            lent = false
            PlayView.current?.receive(from: engine, stature: stature)
            sc_lure(engine, SCLure()) // there are no toys out here
        }
        expedite()
    }
    @objc private func updatePower() {
        wasLowPower = ProcessInfo.processInfo.isLowPowerModeEnabled
        pulse.frugal = wasLowPower
    }
    @objc private func workspaceChanged(_ note: Notification) {
        typingSpace.clear()
        textMouse = TextMouse()
        switch note.name {
        case NSWorkspace.screensDidSleepNotification, NSWorkspace.willSleepNotification: screenAsleep = true
        case NSWorkspace.screensDidWakeNotification, NSWorkspace.didWakeNotification:
            screenAsleep = false
            pad?.restart()
        case NSWorkspace.sessionDidResignActiveNotification: away = true
        case NSWorkspace.sessionDidBecomeActiveNotification: away = false
        default: break
        }
        surroundings.lookAgain()
        refresh()
        if reason == .active && note.name == NSWorkspace.activeSpaceDidChangeNotification {
            for panel in panels.values {
                panel.lookAgain()
                if panel.isVisible { panel.orderFrontRegardless() }
            }
        }
    }
    @objc private func rebuildDisplays() {
        spare.reset(engine)
        edges.stop(engine)
        typingSpace.clear()
        textMouse = TextMouse()
        for panel in panels.values {
            panel.hideCat()
            panel.close()
        }
        panels.removeAll()
        displays = NSScreen.screens.map(Display.init)
        #if SHADOW_AUDIT
            // One display can stand in for two next to each other.
            if ProcessInfo.processInfo.environment["SHADOW_HALVES"] != nil, let whole = displays.first {
                let parts = whole.frame.divided(atDistance: (whole.frame.width / 2).rounded(), from: .minXEdge)
                let free = NSScreen.screens[0].visibleFrame
                displays = [parts.slice, parts.remainder].map {
                    Display(frame: $0, barHeight: whole.barHeight, free: $0.intersection(free))
                }
            }
        #endif
        limits = displays.map(\.limits)
        ceiling = Double(displays.first?.frame.maxY ?? 0)
        surroundings.forget()
        surroundings.displays = displays.map { $0.area(below: ceiling) }
        pulse.follow(NSScreen.screens.first)
        refresh()
    }

    private func powerChanged(_ event: PowerWatch.Event) {
        guard preferences.power else { return }
        switch event {
        case .pluggedIn: request(.perk)
        case .low: request(.yawn)
        case .fine: break
        }
        expedite()
    }
    /// What goes on around him, as far as he is allowed to care.
    private var mayType: Bool { preferences.typing && !lofty && !IsSecureEventInputEnabled() }
    private func world(typing: Bool) -> SCWorld {
        SCWorld(
            tricks: preferences.tricks ? 1 : 0, music: music?.playing == true ? 1 : 0,
            tired: preferences.power && power?.tired == true ? 1 : 0,
            typed: typing ? KeyCount.now : 0)
    }
    /// Only listen for players while he is there to enjoy them.
    private func followMusic(_ wanted: Bool) {
        if wanted, music == nil {
            music = MusicWatch { [weak self] in self?.expedite() }
        } else if !wanted, let old = music {
            music = nil
            old.stop()
        }
    }

    /// Only listen to the trackpad while he can answer.
    private func followFingers(_ wanted: Bool) {
        if wanted, pad == nil {
            pad = TouchPad { [weak self] in
                self?.expedite()
                // With three fingers or more it is Mission Control, or another desktop.
                let kind = self?.pad?.gesture.kind ?? 0
                if kind == Int32(SCGestureSwipe.rawValue) || kind == Int32(SCGestureGather.rawValue) {
                    self?.expectOverview()
                }
                NotificationCenter.default.post(name: TouchPad.begun, object: nil)
            }
        } else if !wanted {
            pad = nil
        }
    }

    /// Changing clothes leaves the pet in the very same place and phase of the animation.
    private func change() {
        let changed = preferences.base != CatModel.name(model.url)
        let finish = preferences.profile.finish
        guard changed || finish != model.finish else { return }
        edges.stop(engine)
        let next: CatModel
        if changed {
            guard let file = CatModel.files().first(where: { CatModel.name($0) == preferences.base }),
                let other = CatModel(url: file)
            else {
                preferences.cat = CatModel.name(model.url)
                return
            }
            next = other.wearing(finish)
        } else {
            next = model.wearing(finish)
        }
        // The engine first, as it looks at the old one until it is told not to.
        sc_use_model(engine, next.handle)
        model = next
        album.use(next)
        if changed { request(.perk) }
    }
    func refresh() {
        change()
        sounds.match(model, speed: preferences.activeSpeed)
        sc_nap_after(engine, preferences.activeNap)
        let front = NSWorkspace.shared.frontmostApplication
        manners.enter(front?.bundleIdentifier ?? front?.localizedName ?? "")
        if front?.bundleIdentifier == Loft.owner, !lofty {
            lofty = true
            askedLoft = ProcessInfo.processInfo.systemUptime + 1.2 // its window is on the way
        }
        let next = GameGate.reason(
            application: front, settings: preferences,
            displayAsleep: screenAsleep || away || locked || displays.isEmpty, ownCursor: manners.makingWay)
        let changed = reason != next || preferences.suspension != next
        if changed {
            reason = next
            preferences.suspension = next
        }
        if next != .game || !preferences.gameSight.enabled { gameMarker.hide() }
        if next == .active {
            if !preferences.cursorOnly {
                cursor.release(revoke: true)
                cursorMode = false
                if !preferences.cursorAvailable { preferences.cursorAvailable = true }
            } else if !cursorMode {
                // Ask ahead of the next refresh, which is when he takes over.
                _ = cursor.prepare()
            }
            currentMode = cursorMode ? preferences.pointerMode : 0
            sc_retarget(engine, currentMode, preferences.size)
            if outing != .none {
                comeBack()
            } else if !pulse.running {
                sc_reset(engine)
            }
            usingSight = false
            observeMouse()
            if !pulse.running {
                pulse.frugal = wasLowPower
                pulse.start(on: NSScreen.main)
            }
            followMusic(preferences.music)
            followFingers(preferences.gestures)
            expedite()
        } else if next == .game, preferences.gameSight.enabled, let front {
            // The game owns the actual cursor. No pet animation, mouse
            // monitoring or sound should run while the fixed mark is up.
            usingSight = true
            handOver()
            followMusic(false)
            goAway()
            gameMarker.show(game:front, on:displays, ceiling:ceiling, pet:model, style:preferences.gameSight)
        } else if next.isMakingWay {
            usingSight = false
            makeWay(for: front)
        } else {
            suspend()
        }
        if !preferences.sound { sounds.quiet() }
        if changed { stateChanged?() }
    }
    func request(_ clip: Clip) {
        guard reason == .active || outing == .watching else { return }
        // Asked for from our menu bar menu, which is still closing.
        pendingAction = clip
        expedite()
    }
    /// The trick with the balloon, which is no clip of its own.
    func pop() {
        guard reason == .active else { return }
        pendingPop = true
        expedite()
    }
    func playCostume() {
        guard reason == .active, let style = model.meme,
              !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else { return }
        pendingMeme = (style, ProcessInfo.processInfo.systemUptime + 3)
        expedite()
    }
    private func observeMouse() {
        guard inputMonitor == nil else { return }
        // Over our own windows the mouse is reported here instead. He only has to be awake.
        ownMonitor = NSEvent.addLocalMonitorForEvents(matching: MouseSample.mask) { [weak self] e in
            self?.textMouse.wake()
            self?.pad?.scrolled(e)
            if self?.pulse.resting == true { self?.expedite() }
            return e
        }
        inputMonitor = NSEvent.addGlobalMonitorForEvents(matching: MouseSample.mask) { [weak self] e in
            guard let self, self.reason == .active else { return }
            #if SHADOW_AUDIT
                self.audit?.event(e)
            #endif
            self.mouseSample.note(e)
            self.pad?.scrolled(e)
            if e.type == .leftMouseDown || e.type == .rightMouseDown { self.expectMenu() }
            // Answer the same movement, not the next refresh. The Dock takes the
            // pointer as soon as the mouse gets there.
            if self.cursor.owned {
                self.keepFromDock(NSEvent.mouseLocation, now: ProcessInfo.processInfo.systemUptime)
                self.cursor.reassert()
            }
            if self.pulse.resting { self.expedite() }
        }
    }
    private func displayIndex(at mouse: NSPoint) -> Int? {
        let index = Int(sc_display_at(SCPoint(x: mouse.x, y: -mouse.y), limits, Int32(limits.count)))
        return displays.indices.contains(index) ? index : nil
    }
    private func expectMenu() {
        let mouse = NSEvent.mouseLocation
        guard let index = displayIndex(at: mouse) else { return }
        surroundings.pressed(
            at: CGPoint(x: mouse.x, y: ceiling - mouse.y), bar: displays[index].bar(below: ceiling),
            now: ProcessInfo.processInfo.systemUptime)
    }
    /// Mission Control is about to open or to close, or another desktop slides in. For a
    /// moment the Dock lies over everything, and wants the pointer everywhere.
    private var overviewUntil = -Double.infinity
    private func expectOverview() {
        guard reason == .active, cursorMode else { return }
        overviewUntil = ProcessInfo.processInfo.systemUptime + 0.6
        cursor.shelter(everywhere, buttons: NSEvent.pressedMouseButtons)
        cursor.brace(for: 0.8)
        expedite()
    }
    private var everywhere: CGRect {
        displays.reduce(CGRect.null) { $0.union($1.area(below: ceiling)) }.insetBy(dx: -60, dy: -60)
    }
    /// Reserve the pointer while it is at the Dock, over its menus and its folders,
    /// and let go of it everywhere else.
    private func keepFromDock(_ mouse: NSPoint, now: Double) {
        guard let index = displayIndex(at: mouse) else { return }
        let area = displays[index].area(below: ceiling)
        var stay =
            surroundings.isAtDock(CGPoint(x: mouse.x, y: ceiling - mouse.y), display: area, now: now)
            || now < overviewUntil
        if !stay && cursor.sheltering {
            surroundings.look(at: mouse, now: now, closely: true, him: panels[index]?.windowNumber ?? 0)
            stay = surroundings.belongsToDock
        }
        cursor.shelter(stay ? everywhere : nil, buttons: NSEvent.pressedMouseButtons)
    }
    // ---- At home ---------------------------------------------------------------
    /// A window of ours is about to open or close.
    func brace() {
        cursor.brace()
        expedite()
    }
    /// So small that the dot can take over from him.
    private static let nearlyGone = 0.24
    /// The window of ours that the pointer is on, if nothing lies over it there.
    private func home(under mouse: NSPoint) -> NSWindow? {
        guard !lent, menuDepth == 0 else { return nil }
        for window in homes.allObjects where window.isVisible && window.frame.contains(mouse) {
            if NSWindow.windowNumber(at: mouse, belowWindowWithWindowNumber: 0) == window.windowNumber {
                return window
            }
        }
        return nil
    }
    /// The arrow stays hidden here as well. The dot by itself is the pointer, except in his
    /// room, where he carries one along.
    private func stayHome(_ home: NSWindow, _ mouse: NSPoint, on index: Int, now: Double) {
        edges.stop(engine)
        typingSpace.clear()
        let moved = mouse != lastPoint
        if moved {
            lastPoint = mouse
            lastMoved = now
        }
        mouseSample = MouseSample()
        reports = Bustle.movement
        guard preferences.cursorOnly, cursorMode else {
            // The arrow is there.
            if !suppressed {
                hideCat()
                suppressed = true
            }
            if preferences.cursorOnly, now >= retryCursorAt {
                if cursor.claim(now: now) {
                    cursorMode = true
                    currentMode = preferences.pointerMode
                    sc_retarget(engine, currentMode, preferences.size)
                } else {
                    retryCursorAt = cursor.retryAfter
                }
            }
            pulse.next(after: 0.08, moving: false)
            return
        }
        if !suppressed {
            suppressed = true
            for (i, panel) in panels where i != index { panel.hideCat() }
        }
        for (i, panel) in panels where i != index && panel.isVisible { panel.hideCat() }
        let panel = panel(on: index)
        if panel.level != CompanionPanel.pointerLevel { panel.level = CompanionPanel.pointerLevel }
        if PlayView.hasDot(at: mouse) {
            textMouse = TextMouse()
            panel.surface.clear()
        } else {
            panel.surface.dotStyle = preferences.dotStyle
            let text = picture.isText
            panel.surface.textCursor = textMouse.sample(
                at: mouse, overText: text, count: text && mayType ? KeyCount.now : nil,
                buttons: UInt32(NSEvent.pressedMouseButtons & 7))
            panel.surface.showDot(at: CGPoint(x: mouse.x - displays[index].frame.minX, y: mouse.y - displays[index].frame.minY))
        }
        if !panel.isVisible {
            panel.orderFrontRegardless()
            panel.lookAgain()
        }
        cursor.shelter(now < overviewUntil ? everywhere : nil)
        if !cursor.acquire(now: now) { stepAside(now) }
        pulse.next(after: now - lastMoved < 0.3 ? 0 : 0.1, moving: now - lastMoved < 0.3)
    }
    /// Another app needs the arrow, or something covers him. It gets the arrow back,
    /// and he waits beside it.
    private func stepAside(_ now: Double) {
        cursor.release(revoke: true)
        surroundings.watch.forget()
        cursorMode = false
        currentMode = 0
        sc_retarget(engine, 0, preferences.size)
        retryCursorAt = max(cursor.retryAfter, now + 0.2)
        if preferences.cursorAvailable { preferences.cursorAvailable = false }
        #if SHADOW_AUDIT
            audit?.fallbacks += 1
        #endif
    }
    static func foresee(_ engine: OpaquePointer, _ ahead: Double) -> SCPortrait? {
        var p = SCPortrait()
        return sc_foresee(engine, ahead, &p) != 0 ? p : nil
    }
    /// Something happened while he was resting. Show it on the very next refresh.
    private func expedite() { pulse.quicken() }

    // ---- Making way ----------------------------------------------------------
    private func handOver() {
        edges.stop(engine)
        typingSpace.clear()
        textMouse = TextMouse()
        cursor.release(revoke: true)
        cursorMode = false
        currentMode = 0
        retryCursorAt = 0
        surroundings.forget()
        for observer in [inputMonitor, ownMonitor] {
            if let observer { NSEvent.removeMonitor(observer) }
        }
        inputMonitor = nil
        ownMonitor = nil
        followFingers(false)
        mouseSample = MouseSample()
        pendingAction = nil
        pendingPop = false
        pendingMeme = nil
    }
    private func suspend() {
        followMusic(false)
        handOver()
        outing = .none
        pulse.stop()
        vanish()
    }
    private func vanish() {
        spare.reset(engine)
        suppressed = false
        stature = 1
        retreat = nil
        if preferences.watching { preferences.watching = false }
        hideCat()
        for panel in panels.values { panel.surface.rest() }
        sounds.quiet()
        sc_reset(engine)
    }
    /// The pointer belongs to the app in front from this moment on. He takes a little longer
    /// to be gone, and with a display to spare he only goes that far.
    private func makeWay(for front: NSRunningApplication?) {
        let mouse = NSEvent.mouseLocation
        let there = pulse.running && !suppressed && outing != .gone
        handOver()
        let now = ProcessInfo.processInfo.systemUptime
        foundGameAt = now
        let game =
            front.flatMap { Bustle.display(of: $0.processIdentifier, among: displays, ceiling: ceiling) }
            ?? displayIndex(at: mouse) ?? 0
        let here = there ? portrait.anchor : SCPoint(x: mouse.x, y: -mouse.y)
        let next = Retreat.plan(from: here, size: preferences.size, game: game, displays: displays)
        let calm = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        guard let seat = next.seat else {
            if outing == .leaving || outing == .gone { return }
            if there && !calm {
                followMusic(false)
                outing = .leaving
                set(out: next, now: now)
            } else {
                goAway()
            }
            return
        }
        guard outing != .watching || retreat != next else { return }
        if !there || calm {
            sc_reset(engine)
            sc_enter(engine, calm ? next.at : Retreat.outside(next.at, on: displays[seat].limits, size: preferences.size))
        }
        outing = .watching
        followMusic(preferences.music)
        set(out: next, now: now)
    }
    private func set(out next: Retreat, now: Double) {
        spare.reset(engine)
        if next.seat != nil && preferences.edges.enabled && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
            var random = SystemRandomNumberGenerator()
            spare.consider(preferences.edges.zoom,isCrosshair:reason == .game && preferences.gameSight.enabled,using:&random)
        }
        retreat = next
        setOutAt = now
        suppressed = false
        sc_lure(engine, SCLure())
        sc_retarget(engine, 2, preferences.size)
        sc_send(engine, errand(eye: next.look))
        if preferences.watching != (outing == .watching) { preferences.watching = outing == .watching }
        if !pulse.running {
            pulse.frugal = wasLowPower
            pulse.start(on: NSScreen.main)
        }
        expedite()
    }
    private func errand(eye: SCPoint) -> SCErrand {
        guard let retreat else { return SCErrand() }
        let kind = outing == .watching ? SCErrandWatch : SCErrandLeave
        return SCErrand(
            kind: Int32(kind.rawValue), at: retreat.at, look: retreat.look, eye: eye,
            pressed: outing == .watching ? Bustle.count(keys: preferences.typing) : 0)
    }
    /// Off the screen. Nothing of him runs now, unless he has to find out by himself when
    /// an app is done with its cursor.
    private func goAway() {
        outing = .gone
        vanish()
        if reason == .ownCursor {
            if !pulse.running { pulse.start(on: NSScreen.main) }
        } else {
            pulse.stop()
        }
    }
    /// The pointer is his again. He runs up to it from wherever he is.
    private func comeBack() {
        let was = outing
        spare.reset(engine)
        outing = .none
        if !usingSight && preferences.edges.enabled && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
            edges.welcome(fromOffscreen:was == .gone)
        }
        retreat = nil
        if preferences.watching { preferences.watching = false }
        sc_send(engine, SCErrand())
        sc_lure(engine, SCLure())
        if was == .gone {
            let mouse = NSEvent.mouseLocation
            sc_reset(engine)
            if let index = displayIndex(at: mouse), !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
                sc_enter(
                    engine,
                    Retreat.outside(SCPoint(x: mouse.x, y: -mouse.y), on: limits[index], size: preferences.size))
            }
        }
    }
    /// Does the app in front show a cursor of its own? Asked at every look while the mouse moves.
    private func mindManners(_ mouse: NSPoint, elapsed: Double) -> Bool {
        let count = Bustle.movement
        defer { reports = count }
        guard preferences.gamePause else { return false }
        let edge = displayIndex(at: mouse).map {
            let f = displays[$0].frame
            return mouse.x < f.minX + 2 || mouse.x > f.maxX - 2 || mouse.y < f.minY + 2 || mouse.y > f.maxY - 2
        }
        return manners.look(
            picture.kind, moved: mouse != lastPoint, reports: Int(min(count &- reports, 60)), atEdge: edge ?? true,
            pressed: NSEvent.pressedMouseButtons != 0, elapsed: elapsed)
    }
    /// On his way, or watching. The mouse is only something to look at.
    private func roam() {
        let now = ProcessInfo.processInfo.systemUptime
        let elapsed = min(0.35, max(0, now - lastTick))
        lastTick = now
        let mouse = NSEvent.mouseLocation
        let point = SCPoint(x: mouse.x, y: -mouse.y)
        if reason == .ownCursor, mindManners(mouse, elapsed: elapsed) {
            lastPoint = mouse
            refresh()
            return
        }
        if mouse != lastPoint {
            lastPoint = mouse
            arrowMovedAt = now
        }
        guard let retreat else { return }
        let seat = retreat.seat ?? displayIndex(at: mouse) ?? 0
        if outing == .watching {
            // It can go to another display, or full screen, after it was started.
            if now - foundGameAt > (now - setOutAt < 6 ? 0.8 : 3) {
                makeWay(for: NSWorkspace.shared.frontmostApplication)
                guard outing == .watching, self.retreat == retreat else { return }
            }
            // Only the spare display can host this trip. The crosshair
            // branch never runs roam(), even with multiple displays.
            let near = displayIndex(at: mouse) == seat && now - arrowMovedAt < 2.5
                && hypot(point.x - portrait.anchor.x, point.y - portrait.anchor.y) < 3 * preferences.size
            let allowed = preferences.edges.enabled && preferences.edges.zoom.spare
                && preferences.edges.zoom.frequency != .off && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
                && !(preferences.gameSight.enabled && reason == .game) && !near && pendingAction == nil
            let visiting = displays.indices.contains(seat) && spare.prepare(engine,now:now,since:now-setOutAt,
                dt:elapsed,display:displays[seat].limits,pet:portrait.anchor,seat:retreat.at,
                size:preferences.size,tempo:preferences.activeSpeed,allowed:allowed)
            if !visiting {
                sc_lure(engine, near ? SCLure(kind: Int32(SCLurePrey.rawValue), at: point, high: 0) : SCLure())
                let follows = now - arrowMovedAt < 1.5 && displayIndex(at: mouse) != seat
                sc_send(engine, errand(eye: follows ? point : retreat.look))
            }
        }
        if let action = pendingAction {
            sc_request(engine, action.rawValue)
            pendingAction = nil
        }
        stature += (1 - stature) * (1 - exp(-elapsed / 0.07))
        if abs(1 - stature) < 0.002 { stature = 1 }
        var options = preferences.options
        options.size *= stature
        sc_tell(engine, world(typing: mayType))
        var input = SCInput()
        input.now = now
        input.pointer = retreat.at
        input.screen = displays.indices.contains(seat) ? displays[seat].open : SCDisplay()
        input.scale = 1
        let frame = sc_step(engine, options, input)
        sc_portrait(engine, &portrait)
        sounds.react(to: frame, from: engine, allowed: preferences.sound)
        let seen = present(frame, dotted:false, home:nil, now:now,
                           only:spare.busy ? seat:nil,repeatY:spare.run?.now.repeatY)
        if outing == .leaving, !seen.any || now - setOutAt > 4 {
            goAway()
            return
        }
        if displays.count > 1, let index = seen.first { pulse.follow(screen(of: index)) }
        #if SHADOW_AUDIT
            audit?.note(frame: frame, input: input, panels: Array(panels.values))
        #endif
        pulse.next(after:spare.busy ? 0 : seen.playing ? 0.5:frame.nextTick, moving:spare.busy || frame.velocity>8)
    }
    private func screen(of index: Int) -> NSScreen? {
        let all = NSScreen.screens
        return all.indices.contains(index) ? all[index] : all.first
    }
    /// Show him, and everything that belongs to him, wherever some of him can be seen. The
    /// dot needs his window on its own display, even while he is still on another.
    private func present(_ frame: SCOutput, dotted: Bool, home: Int?, now: Double,
                         only: Int? = nil, repeatY: Double? = nil, text: TextMouse.Phase = .plain)
        -> (any: Bool, first: Int?, onSpace: Bool, playing: Bool)
    {
        let room = CatView.room(tile: frame.tile)
        let world = NSRect(
            x: frame.anchor.x - room.left, y: -frame.anchor.y - room.down, width: room.left + room.right,
            height: room.up + room.down)
        let level = cursorMode || (home != nil && surroundings.overDialog)
            ? CompanionPanel.pointerLevel : CompanionPanel.besideLevel
        var onSpace = false
        var first: Int?
        for (i, display) in displays.enumerated() {
            if let only, only != i {
                panels[i]?.hideCat()
                continue
            }
            let visible = world.intersects(display.frame)
            guard i == home || visible else {
                panels[i]?.hideCat()
                continue
            }
            if visible, first == nil || display.frame.contains(NSPoint(x: frame.anchor.x, y: -frame.anchor.y)) {
                first = i
            }
            let panel = panel(on: i)
            let relayer = panel.level != level
            if relayer { panel.level = level }
            panel.surface.dotStyle = preferences.dotStyle
            panel.surface.textCursor = dotted ? text : .plain
            panel.surface.dreamsEnabled = frame.clip == Clip.sleep.rawValue && preferences.tricks && reason == .active
                && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
            panel.surface.show(
                model, portrait, frame, dotted: dotted, speaks: home == nil ? first == i : i == home, now: now,
                foresee: { [engine] in Self.foresee(engine, $0) }, repeatY:repeatY, place: display.local)
            if !panel.isVisible || relayer {
                panel.orderFrontRegardless()
                panel.lookAgain()
                if i == home { surroundings.lookAgain() }
            }
            // The display containing the dot is the one that has to be visible.
            if home == nil || i == home { onSpace = panel.isShowing(now: now) || onSpace }
        }
        let playing = panels.values.allSatisfy { !$0.isVisible || $0.surface.isPlaying }
        return (first != nil, first, onSpace, playing)
    }
    func stop() {
        gameMarker.hide()
        suspend()
        volume = nil
        power = nil
        NSWorkspace.shared.notificationCenter.removeObserver(self)
        NotificationCenter.default.removeObserver(self)
        DistributedNotificationCenter.default().removeObserver(self)
        for panel in panels.values { panel.close() }
        panels.removeAll()
    }

    private func tick() {
        switch outing {
        case .none: break
        case .leaving, .watching:
            roam()
            return
        case .gone:
            listen()
            return
        }
        guard reason == .active else { return }
        let mouse = NSEvent.mouseLocation
        let point = SCPoint(x: mouse.x, y: -mouse.y)
        guard let index = displayIndex(at: mouse) else { return }
        // In a window of ours he is at home. There he is on the page, large or in his room,
        // and all that is left of him out here is the dot.
        let home = home(under: mouse)
        if suppressed && home == nil {
            sc_reset(engine)
            suppressed = false
            stature = Self.nearlyGone
        }
        if displays.count > 1 { pulse.follow(screen(of: index)) }
        let now = ProcessInfo.processInfo.systemUptime
        let elapsed = min(0.1, max(0, now - lastTick))
        lastTick = now
        if let home, suppressed || stature <= Self.nearlyGone || !preferences.cursorOnly {
            stayHome(home, mouse, on: index, now: now)
            return
        }
        if lofty, now - askedLoft > 0.4 {
            askedLoft = now
            lofty = Loft.isNeeded
        }
        surroundings.look(at: mouse, now: now, closely: false, him: panels[index]?.windowNumber ?? 0)
        let covering = home != nil || surroundings.takesOver || surroundings.overDialog
        if mindManners(mouse, elapsed: covering ? 0 : elapsed) {
            lastPoint = mouse
            refresh()
            return
        }
        if mouse != lastPoint {
            lastPoint = mouse
            lastMoved = now
        }
        // The screenshot tool lies over the whole display and has a pointer of its own, so
        // it comes first. He lies on top of everything else, as the arrow would.
        let bar = displays[index].bar(below: ceiling)
        surroundings.lookForMenus(bar: bar, now: now, moving: now - lastMoved < 1)
        let covered = surroundings.takesOver
        if preferences.cursorOnly && !cursorMode && !covered && now >= retryCursorAt {
            if cursor.claim(now: now) {
                cursorMode = true
                currentMode = preferences.pointerMode
                sc_retarget(engine, currentMode, preferences.size)
                if !preferences.cursorAvailable { preferences.cursorAvailable = true }
            } else {
                retryCursorAt = cursor.retryAfter
            }
        }
        if cursorMode { keepFromDock(mouse, now: now) }
        if let action = pendingAction, menuDepth == 0 {
            sc_request(engine, action.rawValue)
            pendingAction = nil
        }
        if pendingPop, menuDepth == 0 {
            sc_pop(engine)
            pendingPop = false
        }
        // Make himself small on a menu, so that it can be read.
        let menus = surroundings.menus
        let goal =
            home != nil ? 0 : surroundings.isOnMenu(mouse, ceiling: ceiling, bar: bar) ? Self.onMenu : 1.0
        stature +=
            (goal - stature)
            * (NSWorkspace.shared.accessibilityDisplayShouldReduceMotion ? 1 : 1 - exp(-elapsed / 0.07))
        if abs(goal - stature) < 0.002 { stature = goal }
        var options = preferences.options
        options.size *= stature

        let edges =
            limits.count > 1
            ? sc_cursor_bounds(point, limits[index], limits, Int32(limits.count))
            : limits[index]
        let typing = mayType
        let activity = world(typing: typing)
        sc_tell(engine, activity)
        let gesture = pad?.gesture ?? SCGesture()
        sc_gesture(engine, gesture)
        let canStepOut = typing && goal == 1 && !covered && menuDepth == 0
            && TypingSpace.available(after: gesture, now: now)
        if !canStepOut { typingSpace.clear() }
        var input = SCInput()
        var frame = mouseSample.take(
            now: now, pointer: point, screen: edges, scale: 1,
            hardwareButtons: UInt32(NSEvent.pressedMouseButtons & 7)
        ) {
            input = $0
            if canStepOut, let seat = typingSpace.step(
                $0, count: activity.typed, root: portrait.anchor, size: options.size,
                screen: displays[index].open, ceiling: ceiling, textCursor: picture.isText)
            {
                sc_make_room(engine, seat)
            }
            let safe = home == nil && goal == 1 && !covered && menuDepth == 0 && !surroundings.overDialog
                && !lofty && !typingSpace.parkedForWriting && !picture.isText
                && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion && gesture.live == 0
            self.edges.prepare(engine,$0,options:options,home:limits[index],displays:limits,
                               habits:preferences.edges,allowed:safe)
            if let (style, deadline) = pendingMeme {
                if now >= deadline || model.meme != style || $0.pressed != 0 || $0.scroll != 0 {
                    pendingMeme = nil
                } else if safe && now - lastMoved > 0.17 && $0.held == 0 {
                    sc_flourish(engine, style.kind, -1)
                }
            }
            return sc_step(engine, options, $0)
        }
        if pendingMeme != nil, sc_flourish_active(engine) != 0 { pendingMeme = nil }
        self.edges.finish(engine,&frame,now:now,size:options.size)
        sc_portrait(engine, &portrait)
        sounds.react(to: frame, from: engine, allowed: preferences.sound)
        let overText = cursorMode && (picture.isText || typingSpace.parkedForWriting)
        let text = textMouse.sample(
            at: mouse, overText: overText, count: typing ? activity.typed : nil, buttons: input.held,
            pressed: input.pressed, scrolled: input.scroll != 0 || input.trailCount > 0)
        let seen = present(frame, dotted:cursorMode, home:index, now:now,
                           only:self.edges.step == .sprinting ? index:nil,repeatY:self.edges.repeatY,text:text)
        if let here = panels[index], surroundings.overDialog {
            surroundings.confirmDialogOrder(here, now: now)
        }
        if cursorMode && seen.onSpace {
            if surroundings.takesOver || !cursor.acquire(now: now) { stepAside(now) }
        } else {
            cursor.release()
        }
        #if SHADOW_AUDIT
            audit?.renewals = cursor.renewals
            audit?.cursorReport(hidden: cursor.owned, visible: cursor.pointerIsVisible)
            audit?.note(frame: frame, input: input, panels: Array(panels.values))
        #endif
        // Movement, buttons, the wheel and music wake him at once. This is only how long
        // the picture can stay up by itself.
        var delay = frame.nextTick
        if seen.playing { delay = 0.5 }
        if pendingMeme != nil { delay = min(delay, 1.0/30) }
        if stature != goal || menuDepth > 0 { delay = 0 }
        if !menus.open.isEmpty || menus.isExpecting(now: now) || surroundings.overDialog {
            delay = min(delay, 0.05)
        }
        if !cursorMode && preferences.cursorOnly && retryCursorAt > now {
            delay = min(delay, retryCursorAt - now)
        }
        pulse.next(after: delay, moving: now - lastMoved < 0.35 || frame.velocity > 8 || stature != goal)
    }
    /// Nobody can see him. All that is left to do is to notice when an app no longer uses a
    /// cursor of its own.
    private func listen() {
        guard reason == .ownCursor else {
            pulse.stop()
            return
        }
        let now = ProcessInfo.processInfo.systemUptime
        let elapsed = min(0.35, max(0, now - lastTick))
        lastTick = now
        let mouse = NSEvent.mouseLocation
        let done = mindManners(mouse, elapsed: elapsed)
        lastPoint = mouse
        if done { refresh() } else { pulse.next(after: 0.25, moving: false) }
    }
    #if SHADOW_AUDIT
        var audit: DesktopAudit?
        private func reportHidden() {
            audit?.cursorReport(hidden: cursor.owned, visible: cursor.pointerIsVisible)
            audit?.hidden()
        }
    #endif
}
