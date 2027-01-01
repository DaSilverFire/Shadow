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
    let cameraInset: CGFloat
    init(_ screen: NSScreen) {
        let bar = max(screen.frame.maxY - screen.visibleFrame.maxY, NSStatusBar.system.thickness)
        self.init(frame: screen.frame, barHeight: min(60, bar), free: screen.visibleFrame, cameraInset: screen.safeAreaInsets.top)
    }
    init(frame: NSRect, barHeight: Double = 24, free: NSRect? = nil, cameraInset: CGFloat = 0) {
        self.cameraInset = cameraInset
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

/// A gesture can last longer than the Dock's animation. Keep updating until
/// the last finger has lifted and the destination desktop has settled.
struct WorkspaceTransition {
    private(set) var until = -Double.infinity

    mutating func begin(at now: Double) {
        until = now + 0.6
    }

    mutating func track(_ gesture: SCGesture, at now: Double) {
        guard gesture.live != 0,
              gesture.kind == Int32(SCGestureSwipe.rawValue)
                || gesture.kind == Int32(SCGestureGather.rawValue) else { return }
        begin(at: now)
    }

    func active(at now: Double) -> Bool { now < until }
}

struct GameGate {
    static func reason(
        application: NSRunningApplication?, settings: Preferences, displayAsleep: Bool, ownCursor: Bool = false
    ) -> Suspension {
        route(application: application, settings: settings, displayAsleep: displayAsleep, ownCursor: ownCursor).reason
    }

    static func route(
        application: NSRunningApplication?, settings: Preferences, displayAsleep: Bool, ownCursor: Bool,
        fullscreen: Bool = false, avoidVideo: Bool = false, pausedVideo: Bool = false
    ) -> DesktopRoute {
        let app = application.flatMap { $0.processIdentifier == ProcessInfo.processInfo.processIdentifier ? nil : $0 }
        let id = app.map { $0.bundleIdentifier ?? "" }
        let game = settings.enabled && !displayAsleep && app.map(isGame) == true
        return DesktopRoute.choose(settings, sleeping: displayAsleep, identifier: id,
                                   detectedGame: game, customPointer: ownCursor, fullscreen: fullscreen,
                                   avoidVideo: avoidVideo, pausedVideo: pausedVideo)
    }

    private static func isGame(_ app: NSRunningApplication) -> Bool {
        let url = app.bundleURL ?? app.executableURL
        let category = url.flatMap {
            Bundle(url: $0)?.object(forInfoDictionaryKey: "LSApplicationCategoryType") as? String
        }
        let path = url?.path.lowercased() ?? ""
        if category == "public.app-category.games" || category?.hasSuffix("-games") == true
            || path.contains("/steamapps/common/") || path.contains("/epic games/")
            || path.contains("/gog galaxy/games/") || path.contains("/minecraft/runtime/")
        {
            return true
        }
        let id = app.bundleIdentifier?.lowercased() ?? ""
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
            return true
        }
        return false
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
    private let artWatch = ArtToolWatch()
    private let gameMarker = GameMarker()
    private var usingSight = false
    private var edges = EdgePlay()
    private var loads = LoadWatch()
    private var chase = LoadingChase()
    private var spare = SpareRun()
    private let explorer = FreeRoam()
    private let survey = ScreenSurvey()
    private var sourceDisplay: Int?
    private var movieDisplay: Int?
    private let surroundings = Surroundings()
    private var volume: VolumeWatch?
    private var music: MusicWatch?
    private let rhythm = RhythmSession()
    private var power: PowerWatch?
    /// There while he is, and while he is allowed to care.
    private var pad: TouchPad?
    private lazy var pulse = Pulse { [weak self] in self?.tick() }
    private var portrait = SCPortrait()
    private let company=LivingScene()
    private var ledges=LivingWindowTrack()
    private var contact:UInt32=0
    private var soloPress=false
    private var availableDesks=[Int]()
    private var lastPickup:UInt32=0
    private var lastPoint = NSPoint.zero
    private var lastMoved = 0.0
    private var lastTick = 0.0
    private var cursorMode = false
    private var solo = false
    private(set) var selectingScreenshot = false
    private let pointerGuide = PointerGuide()
    private var retryCursorAt = 0.0
    private var pendingAction: Clip?
    private var pendingPop = false
    private var pendingMeme: (PetMeme, Double)?
    private var deskTricks = DeskTricks()
    private var newYear = NewYearSparkles.off
    private var readyToVisit = false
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
    /// The OS owns the login, authentication and lock surfaces.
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
        let fresh = CompanionPanel(on: displays[index])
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
    private var arrowMovedAt = -Double.infinity
    private var manners = Manners()
    private let picture = CursorPicture()
    private let typingSpace = TypingSpace()
    private var textMouse = TextMouse()
    private var arrowFeedback = ArrowFeedback()
    private var windowDrag = WindowDrag()
    private func forgetArrows() {
        arrowFeedback = ArrowFeedback()
        windowDrag = WindowDrag()
    }
    private var reports: UInt32 = 0
    private var screenAsleep = false
    private var away = false
    private var locked = false
    private var suppressed = false
    private var wasLowPower = false
    private(set) var route = DesktopRoute(reason: .disabled)
    var reason: Suspension { route.reason }
    private var desiredPointer: Int32 { LivingBuild.preview ? 0:route.pointerMode(preferences) }
    private var wantsDot: Bool { desiredPointer != 0 }
    var stateChanged: (() -> Void)?

    private var designID: String
    private var materialRevision: UInt64 = 0
    init?(model: CatModel, preferences: Preferences, sounds: Soundboard) {
        let chosen: CatModel
        do { chosen = try preferences.resolve(model) }
        catch {
            preferences.fileIssue = error.localizedDescription
            preferences.cat = CatModel.name(model.url)
            chosen = model.wearing(preferences.profile.finish)
        }
        designID = preferences.cat
        self.model = chosen
        album = CatAlbum(chosen)
        self.preferences = preferences
        self.sounds = sounds
        sounds.petID = preferences.cat
        sounds.level = preferences.effectVolume
        sounds.match(chosen, speed: preferences.activeSpeed)
        guard CatRenderer.shared != nil, let instance = sc_create(UInt64.random(in: 1...UInt64.max)) else {
            return nil
        }
        engine = instance
        super.init()
        sc_use_model(engine, chosen.motionHandle)
        sc_dog_bubbles(engine, 1)
        sc_nap_after(engine, preferences.activeNap)
        artWatch.changed = { [weak self] in self?.expedite() }
        surroundings.changed = { [weak self] in
            guard let self, self.reason == .active else { return }
            if self.surroundings.screenshot || self.surroundings.guide != nil { self.yieldForScreenshot() }
            self.expedite()
        }
        survey.changed = { [weak self] _ in
            guard let self else { return }
            let blocked = self.survey.plan.movies.blocked
            for index in blocked { self.panels[index]?.hideCat() }
            // The auxiliary pointer panel and a desktop portrait are separate
            // windows. A playing display must never retain either one.
            if let guide = self.pointerGuide.panel,
               blocked.contains(where: { self.displays.indices.contains($0) && self.displays[$0].frame == guide.frame }) {
                self.pointerGuide.clear()
                self.cursor.release(revoke:true, preserveShape:true)
            }
            // An asynchronous survey can complete during a focus handoff,
            // when the original owner is no longer active, or was PID zero.
            self.refresh()
        }
        survey.surveyed = { [weak self] owner, windows in
            if let self, self.reason == .active, self.outing == .none,
               self.preferences.living.activeDesktop, self.preferences.living.layout.windows {
                let riding=self.company.riding
                self.ledges.observe(Self.perches(windows,ceiling:self.ceiling),at:ProcessInfo.processInfo.systemUptime,
                                    smoothing:riding && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion)
                if riding {self.expedite()}
                if NSEvent.pressedMouseButtons & 1 != 0 {return riding ? 0.038:0.13}
                return riding ? 0.16:0.48
            }
            guard let self, self.outing == .watching, self.explorer.active,
                  let seat = self.retreat?.seat, self.displays.indices.contains(seat) else { return nil }
            let settings = self.preferences.roaming
            if settings.windows || (settings.wallpaper && self.preferences.tricks) {
                let surfaces = ScreenPlan.surfaces(windows, inside: self.displays[seat].open,
                                                   excluding: owner, ceiling: self.ceiling)
                self.explorer.observe(surfaces, now: ProcessInfo.processInfo.systemUptime)
            }
            return self.explorer.current?.ledge != 0 && settings.windows ? 0.18 : 1.25
        }
        Self.current = self
    }
    deinit { sc_destroy(engine) }

    static func perches(_ windows:[ScreenPlan.Window],ceiling:Double)->[SCRoamSurface] {
        let own=ProcessInfo.processInfo.processIdentifier
        return windows.lazy.filter {$0.owner != own && $0.id != 0 && $0.frame.width>16 && $0.frame.height>8}
            .prefix(64).map { row in
                let r=row.frame
                let box=SCDisplay(left:r.minX,top:r.minY-ceiling,width:r.width,height:r.height)
                return SCRoamSurface(key:row.id,box:box,perch:row.layer == 0 ? 1:0)
            }
    }
    static func safeDesks(_ plan:ScreenPlan,count:Int)->[Int] {
        Array((0..<count).lazy.filter {!plan.movies.blocked.contains($0) && !plan.occupied.contains($0)}.prefix(8))
    }
    func start() {
        LoadingLiquid.warmUp()
        let center = NSWorkspace.shared.notificationCenter
        for kind in [NSWorkspace.willLaunchApplicationNotification, NSWorkspace.didLaunchApplicationNotification,
                     NSWorkspace.didTerminateApplicationNotification] {
            center.addObserver(self,selector:#selector(launchActivity(_:)),name:kind,object:nil)
        }
        for kind in [
            NSWorkspace.didActivateApplicationNotification, NSWorkspace.activeSpaceDidChangeNotification,
            NSWorkspace.screensDidSleepNotification, NSWorkspace.screensDidWakeNotification,
            NSWorkspace.sessionDidResignActiveNotification, NSWorkspace.sessionDidBecomeActiveNotification,
            NSWorkspace.willSleepNotification, NSWorkspace.didWakeNotification,
            NSWorkspace.accessibilityDisplayOptionsDidChangeNotification,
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
        volume = VolumeWatch { [weak self] level in
            guard let self, self.reason == .active || self.outing == .watching else { return }
            sc_volume_level(self.engine, level)
            self.expedite()
        }
        power = PowerWatch { [weak self] in self?.powerChanged($0) }
        rebuildDisplays()
    }
    @objc private func lockChanged(_ note: Notification) {
        locked = note.name.rawValue.hasSuffix("IsLocked")
        refresh()
    }
    private func hideCat() {
        cancelSparkles()
        pointerGuide.clear()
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
        if !solo, menuDepth == 1, reason == .active, wantsDot, let play = PlayView.current,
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
    @objc private func launchActivity(_ note: Notification) {
        guard let app = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication else { return }
        if LivingBuild.preview && LivingBuild.conflicts(app.bundleIdentifier) &&
            note.name != NSWorkspace.didTerminateApplicationNotification {
            preferences.living.desktopSession=false
            return
        }
        if app.bundleIdentifier == preferences.rhythm.player?.id, preferences.rhythm.player != nil {
            expedite()
        }
        if Surroundings.captureTool(app.bundleIdentifier) {
            surroundings.lookAgain()
            expedite()
            return
        }
        if app.bundleIdentifier == "com.apple.exposelauncher" {
            if note.name != NSWorkspace.didTerminateApplicationNotification { expectOverview() }
            return
        }
        if note.name == NSWorkspace.willLaunchApplicationNotification {
            guard reason == .active, !route.inGame, app.activationPolicy == .regular else { return }
            loads.launched(app.processIdentifier,now:ProcessInfo.processInfo.systemUptime)
        } else {
            guard loads.anticipating else { return }
            loads.finished(app.processIdentifier)
        }
        expedite()
    }
    @objc private func workspaceChanged(_ note: Notification) {
        readyToVisit = false
        typingSpace.clear()
        textMouse = TextMouse()
        forgetArrows()
        switch note.name {
        case NSWorkspace.screensDidSleepNotification, NSWorkspace.willSleepNotification: screenAsleep = true
        case NSWorkspace.screensDidWakeNotification, NSWorkspace.didWakeNotification:
            screenAsleep = false
            preferences.studio.update()
            pad?.restart()
        case NSWorkspace.sessionDidResignActiveNotification: away = true
        case NSWorkspace.sessionDidBecomeActiveNotification: away = false
        default: break
        }
        if note.name == NSWorkspace.activeSpaceDidChangeNotification {
            survey.lookAgain(after: 0.04)
        }
        if reason == .active && note.name == NSWorkspace.activeSpaceDidChangeNotification {
            // A Space change often arrives just before the activation. Asking
            // for the front app mid-animation can block the next frame. The
            // activation supplies it directly, including for game detection.
            expectOverview()
            for panel in panels.values { panel.lookAgain() }
            return
        }
        surroundings.lookAgain()
        let active = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication
        refresh(foreground: active)
    }
    @objc private func rebuildDisplays() {
        cancelSparkles()
        pointerGuide.clear()
        company.reset();ledges=LivingWindowTrack();availableDesks=[]
        explorer.leave(engine)
        survey.stop()
        sourceDisplay = nil
        spare.reset(engine)
        edges.stop(engine)
        typingSpace.clear()
        textMouse = TextMouse()
        forgetArrows()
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
    private var mayType: Bool {
        (route.follower == nil || route.drawing) && preferences.typing && !lofty && !IsSecureEventInputEnabled()
    }
    private func world(typing: Bool) -> SCWorld {
        SCWorld(
            tricks: preferences.tricks ? 1 : 0, music: preferences.music ? (rhythm.live ? 2 : (music?.playing == true ? 1 : 0)) : 0,
            tired: preferences.power && power?.tired == true ? 1 : 0,
            typed: typing ? KeyCount.now : 0)
    }
    var musicBeatStatus: String {
        guard let player = preferences.rhythm.player else { return "Choose a player or browser." }
        if !preferences.music { return "Turn on Music for beat reactions." }
        if NSWorkspace.shared.accessibilityDisplayShouldReduceMotion { return "Reduce Motion pauses beat sync." }
        if preferences.exclusions[player.id] != nil { return "This app is excluded." }
        return rhythm.status(for: player)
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
        let changed = preferences.base != CatModel.name(model.url) || materialRevision != preferences.downloads.revision(for: preferences.base)
        let finish = preferences.profile.finish
        let changedActor = model.movement != preferences.movement ||
            model.actor?.keyedActions != preferences.profile.assignedActions
        let changedDesign = designID != preferences.cat
        guard changed || changedActor || changedDesign || finish != model.finish ||
            model.imported?.fit != preferences.profile.fit else { return }
        edges.stop(engine)
        let base: CatModel
        if changed {
            guard let file = CatModel.files().first(where: { CatModel.name($0) == preferences.base }),
                let other = CatModel(url: file)
            else {
                preferences.cat = CatModel.name(model.url)
                return
            }
            base = other
        } else {
            base = model
        }
        let next: CatModel
        do { next = try preferences.resolve(base,reusing:designID) }
        catch {
            preferences.fileIssue = error.localizedDescription
            if changedDesign { preferences.cat = designID }
            return
        }
        designID = preferences.cat
        // The engine first, as it looks at the old one until it is told not to.
        if changed || changedActor || changedDesign {
            explorer.leave(engine)
            setOutAt = ProcessInfo.processInfo.systemUptime
        }
        sc_use_model(engine, next.motionHandle)
        model = next
        materialRevision = preferences.downloads.revision(for: preferences.base)
        album.use(next)
        if changed || changedActor { request(.perk) }
    }
    func refresh(foreground: NSRunningApplication? = nil) {
        change()
        sounds.petID = preferences.cat
        sounds.level = preferences.effectVolume
        sounds.match(model, speed: preferences.activeSpeed)
        if !preferences.sound { sounds.quiet() }
        let desk=preferences.living
        if LivingBuild.preview && (!desk.desktopSession || LivingBuild.regularRunning) {
            if desk.desktopSession {desk.desktopSession=false;return}
            if pulse.running || reason != .disabled || survey.process != nil {
                route=DesktopRoute(reason:.disabled)
                suspend();survey.stop();gameMarker.hide();rhythm.stop();artWatch.follow(nil)
                preferences.suspension = .disabled
                preferences.gameFollower=nil
                stateChanged?()
            }
            company.release()
            return
        }
        if desk.activeDesktop {company.prepare(preferences,main:model)}
        else {company.release();ledges=LivingWindowTrack()}
        sc_nap_after(engine, preferences.activeNap)
        let front = foreground ?? NSWorkspace.shared.frontmostApplication
        manners.enter(front?.bundleIdentifier ?? front?.localizedName ?? "")
        if Loft.protected(front?.bundleIdentifier), !lofty {
            lofty = true
            askedLoft = ProcessInfo.processInfo.systemUptime
            pointerGuide.clear()
            cursor.release(revoke: true, preserveShape: true)
            cursorMode = false
        }
        let sleeping = screenAsleep || away || locked || displays.isEmpty
        if solo != (!LivingBuild.preview && preferences.pointerTheme != nil) {
            solo.toggle()
            followMusic(false)
            handOver()
            outing = .none
            vanish()
        }
        let process = front?.processIdentifier
        // A menu can take focus over a movie. Retain its display mask even
        // while no app owns focus during a Space change.
        let needsPlan = preferences.enabled && !sleeping
        let owner: pid_t? = needsPlan ? (process ?? 0) : nil
        if owner != survey.process { sourceDisplay = nil }
        survey.watch(owner, on: needsPlan ? surroundings.displays : [],
                     topInsets: needsPlan ? displays.map(\.cameraInset) : [])
        let movies = survey.plan.movies
        let pointer = movies.blocked.isEmpty && movies.paused.isEmpty ? nil : displayIndex(at: NSEvent.mouseLocation)
        movieDisplay = movies.activeDisplay(for: process, pointer: pointer)
        let covered = survey.process == process && !survey.plan.fullscreen.isEmpty
        let resumed = movies.paused.contains { movies.player[$0] == process }
        let proposed = GameGate.route(
            application: front, settings: preferences,
            displayAsleep: sleeping, ownCursor: manners.makingWay, fullscreen: covered,
            avoidVideo: movieDisplay != nil, pausedVideo: resumed)
        artWatch.follow(proposed.drawing && preferences.drawingMode == .auto ? front : nil)
        let next = proposed.reason
        let changed = route != proposed || preferences.suspension != next
        if changed {
            if proposed.follower != route.follower || proposed.inGame != route.inGame || proposed.drawing != route.drawing {
                edges.stop(engine)
                typingSpace.clear()
                textMouse = TextMouse()
                forgetArrows()
                retryCursorAt = 0
                if proposed.inGame || proposed.follower != nil { manners.forget(); clearLoading() }
            }
            route = proposed
            if preferences.suspension != next { preferences.suspension = next }
            if preferences.gameFollower != route.follower { preferences.gameFollower = route.follower }
        }
        if solo || next != .game || !preferences.gameSight.enabled { gameMarker.hide() }
        if next == .active {
            if !wantsDot {
                cursor.release(revoke: true, preserveShape: selectingScreenshot)
                cursorMode = false
                retryCursorAt = 0
                if !preferences.cursorAvailable { preferences.cursorAvailable = true }
            } else if !cursorMode && !selectingScreenshot && !lofty && !IsSecureEventInputEnabled() {
                // Ask ahead of the next refresh, which is when he takes over.
                _ = cursor.prepare()
            }
            currentMode = cursorMode ? desiredPointer : 0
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
            followFingers(!solo && preferences.gestures)
            expedite()
        } else if solo && next.isMakingWay {
            handOver()
            goAway()
        } else if next == .game, preferences.gameSight.enabled, let front {
            // The game owns the actual cursor. No pet animation, mouse
            // monitoring or sound should run while the fixed mark is up.
            usingSight = true
            handOver()
            followMusic(false)
            goAway()
            gameMarker.show(game:front, on:displays, ceiling:ceiling, pet:model,
                            style:preferences.gameSight, protecting: movies.blocked)
        } else if next.isMakingWay {
            usingSight = false
            makeWay()
        } else {
            suspend()
        }
        // Decide after choosing a retreat. An unchanged seat still needs
        // preference updates, and an occupied spare screen cannot host a pet.
        refreshMusic(front: front)
        if changed { stateChanged?() }
    }
    static func canHearMusic(enabled: Bool, solo: Bool, reason: Suspension, watching: Bool) -> Bool {
        enabled && !solo && (reason == .active || (watching && reason.isMakingWay))
    }
    private func refreshMusic(front: NSRunningApplication?) {
        let enabled = Self.canHearMusic(enabled: preferences.music, solo: solo,
                                        reason: reason, watching: outing == .watching)
        followMusic(enabled)
        guard enabled else { rhythm.stop(); return }
        let dance = preferences.rhythm.permits(front?.bundleIdentifier,route:route,
            music:preferences.music,still:NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
            pointerOnly:solo,sight:preferences.gameSight.enabled,screens:displays.count)
        let wake: () -> Void = { [weak self] in self?.expedite() }
        if dance {
            rhythm.configure(front?.processIdentifier,preferences.rhythm.mode(for:front?.bundleIdentifier ?? ""),wake:wake)
        } else if let player=preferences.rhythm.player,
                  preferences.music, !solo, preferences.exclusions[player.id] == nil,
                  !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
                  !LivingBuild.preview, route.reason == .active, !route.inGame, !route.drawing {
            rhythm.selectPlayer(player,config:preferences.rhythm,wake:wake)
        } else {
            rhythm.stop()
        }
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
    func perform(_ id: Int32) {
        guard reason == .active, route.follower == nil, !route.inGame,
              !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else { return }
        newYear = .off
        deskTricks.picked = (id,preferences.cat,ProcessInfo.processInfo.systemUptime+5)
        expedite()
    }

    var canCelebrateNewYear: Bool {
        reason == .active && preferences.enabled && !solo && !route.inGame && !route.drawing &&
            route.follower == nil && !lofty && !locked && !away && !screenAsleep &&
            !selectingScreenshot && !surroundings.awaitingGuide && !IsSecureEventInputEnabled() &&
            !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    }

    func celebrateNewYear() {
        guard canCelebrateNewYear else { return }
        perform(NewYearSparkles.jump)
        newYear = .waiting
    }

    private func cancelSparkles() {
        guard newYear != .off else { return }
        if newYear == .waiting { deskTricks.picked = nil }
        newYear = .off
        for panel in panels.values { panel.surface.clearSparkles() }
    }

    var canVisit: Bool {
        reason == .active && !route.inGame && route.follower == nil && readyToVisit &&
            !preferences.customizing && !preferences.importing && !preferences.collectionOpen &&
            !NSApp.isActive && !homes.allObjects.contains(where:{ $0.isVisible }) &&
            menuDepth == 0 && NSEvent.pressedMouseButtons == 0 && !IsSecureEventInputEnabled() &&
            !selectingScreenshot && !suppressed && !surroundings.takesOver && !surroundings.screenshot &&
            !pendingPop && pendingAction == nil && deskTricks.picked == nil && pendingMeme == nil &&
            NSEvent.mouseLocation == lastPoint && !transition.active(at: ProcessInfo.processInfo.systemUptime)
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
            if self.selectingScreenshot || self.lofty || IsSecureEventInputEnabled() {
                if self.selectingScreenshot, !self.surroundings.awaitingGuide,
                   self.surroundings.guide?.canReplacePointer == true, !self.lofty,
                   !IsSecureEventInputEnabled(), !self.locked, !self.away, !self.screenAsleep {
                    if self.cursor.owned { self.cursor.reassert() }
                    if !self.solo, self.preferences.pointerTheme == nil {
                        self.pointerGuide.note(e, target: self.surroundings.number, context: self.surroundings.guide)
                    }
                }
                self.expedite()
                return
            }
            #if SHADOW_AUDIT
                self.audit?.event(e)
            #endif
            // Solo never drains the pet engine's input queue. Even a wheel
            // event or a quick press between two ticks must wake a hidden beam.
            if e.type == .otherMouseDown && (2...4).contains(e.buttonNumber) {
                self.contact |= UInt32(1)<<e.buttonNumber
            }
            if self.solo {
                if [.leftMouseDown,.rightMouseDown,.otherMouseDown].contains(e.type) {self.soloPress=true}
                self.textMouse.wake()
            }
            else { self.mouseSample.note(e) }
            self.pad?.scrolled(e)
            if e.type == .leftMouseDown {
                self.survey.lookAgain(after: 0.04)
            }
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
    private var transition = WorkspaceTransition()
    private func expectOverview() {
        guard reason == .active else { return }
        transition.begin(at: ProcessInfo.processInfo.systemUptime)
        surroundings.lookAgain()
        pulse.bridge(until: transition.until)
        if cursorMode {
            cursor.shelter(everywhere, buttons: NSEvent.pressedMouseButtons)
            cursor.brace(for: 0.8)
        }
        expedite()
    }
    private var everywhere: CGRect {
        displays.reduce(CGRect.null) { $0.union($1.area(below: ceiling)) }.insetBy(dx: -60, dy: -60)
    }
    /// Reserve the pointer while it is at the Dock, over its menus and its folders,
    /// and let go of it everywhere else.
    private func keepFromDock(_ mouse: NSPoint, now: Double) {
        guard let index = displayIndex(at: mouse) else { return }
        if transition.active(at: now) {
            // The whole display is already covered for the transition. Asking
            // for Dock geometry on every motion stalls along with the Dock.
            if !cursor.sheltering || NSEvent.pressedMouseButtons != 0 {
                cursor.shelter(everywhere, buttons: NSEvent.pressedMouseButtons)
            }
            return
        }
        let area = displays[index].area(below: ceiling)
        var stay = surroundings.isAtDock(CGPoint(x: mouse.x, y: ceiling - mouse.y), display: area, now: now)
        if !stay && cursor.sheltering {
            surroundings.look(at: mouse, now: now, closely: true, him: panels[index]?.windowNumber ?? 0)
            stay = surroundings.keepDock(now: now)
        }
        cursor.shelter(stay ? everywhere : nil, buttons: NSEvent.pressedMouseButtons)
    }
    // ---- At home ---------------------------------------------------------------
    /// Observe the same press as the pet. A drag beginning in text or over a
    /// file can cross a splitter without turning into a resize.
    private func cursorMark(at mouse: CGPoint, now: Double, buttons: UInt32, text: TextMouse.Phase,
                            home: NSWindow?, enabled: Bool) -> CursorGlyph? {
        guard enabled, menuDepth == 0, !lent else { forgetArrows(); return nil }
        let down = (buttons & 1) != 0
        let titles = preferences.dotStyle.arrows.titleBars
        let hint = picture.arrow
        let point = CGPoint(x: mouse.x, y: ceiling - mouse.y)
        let frame = home.map {
            CGRect(x: $0.frame.minX, y: ceiling - $0.frame.maxY, width: $0.frame.width, height: $0.frame.height)
        } ?? surroundings.frame
        let moving = windowDrag.sample(point, down: down && titles,
            candidate: text == .plain && hint == nil && picture.standardArrow,
            number: home?.windowNumber ?? surroundings.number, frame: frame, now: now)
        if home == nil && windowDrag.requestsFrame(at: now) { surroundings.followTitleBar(now: now) }
        if let direction = arrowFeedback.sample(hint, overTitle: moving, down: down, enabled: enabled,
                                                 titleBars: titles, text: text) {
            return .arrow(direction)
        }
        guard text == .plain, let tool = picture.tool else { return nil }
        return .tool(tool)
    }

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
    private func stayHome(_ home: NSWindow?, _ mouse: NSPoint, on index: Int, now: Double) {
        cancelSparkles()
        edges.stop(engine)
        typingSpace.clear()
        company.pause(now:now)
        contact=0;lastPickup=0
        let moved = mouse != lastPoint
        if moved {
            lastPoint = mouse
            lastMoved = now
        }
        mouseSample = MouseSample()
        reports = Bustle.movement
        guard wantsDot, cursorMode else {
            // The arrow is there.
            if !suppressed || solo {
                hideCat()
                suppressed = true
            }
            if wantsDot, now >= retryCursorAt {
                if cursor.claim(now: now) {
                    cursorMode = true
                    currentMode = desiredPointer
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
        if !solo && PlayView.hasDot(at: mouse) {
            textMouse = TextMouse()
            forgetArrows()
            panel.surface.clear()
        } else {
            let theme = preferences.pointerTheme
            panel.surface.dotStyle = theme?.style(size:preferences.themeSize) ?? preferences.dotStyle
            let text = picture.isText
            let buttons = UInt32(NSEvent.pressedMouseButtons & 7)
            panel.surface.textCursor = textMouse.sample(
                at: mouse, overText: text, count: text && mayType ? KeyCount.now : nil,
                buttons: buttons)
            panel.surface.pointerMark = cursorMark(at: mouse, now: now, buttons: buttons,
                text: panel.surface.textCursor, home: home, enabled: !transition.active(at: now))
            if let theme, panel.surface.textCursor == .plain {
                if panel.surface.pointerMark == .tool(.link) { panel.surface.pointerMark = .tip(theme,link:true) }
                else if panel.surface.pointerMark == nil { panel.surface.pointerMark = .tip(theme,link:false) }
            }
            panel.surface.showDot(at: CGPoint(x: mouse.x - displays[index].frame.minX, y: mouse.y - displays[index].frame.minY),
                                  held: buttons, now: now)
            let finish = solo && !text && home==nil && menuDepth==0 && !route.inGame
                && !transition.active(at:now) && !surroundings.overDialog ? preferences.living.effects:CursorFinish()
            panel.surface.decorate(nil,style:finish,point:displays[index].local(SCPoint(x:mouse.x,y:-mouse.y)),
                click:soloPress,now:now,reduced:NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,place:displays[index].local)
            soloPress=false
        }
        if !panel.isVisible {
            panel.orderFrontRegardless()
            panel.lookAgain()
        }
        // The cursor-only path already reserved the Dock and transitions
        // in keepFromDock. A second call here would drop that reservation.
        if !solo { cursor.shelter(transition.active(at: now) ? everywhere : nil) }
        if solo && !panel.isShowing(now:now,switching:transition.active(at:now)) {
            cursor.release()
        } else if !cursor.acquire(now: now) {
            stepAside(now)
            if solo { panel.hideCat() }
        }
        let brisk=now-lastMoved<0.3 || panel.surface.animatingInk
        pulse.next(after:brisk ? 0:0.1,moving:brisk)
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
    private func clearLoading() {
        loads.reset()
        chase = LoadingChase()
        sc_loading(engine,0)
    }
    private func handOver() {
        contact=0;lastPickup=0;soloPress=false
        if company.wanted {company.reset()}
        pointerGuide.clear()
        selectingScreenshot = false
        transition = WorkspaceTransition()
        deskTricks = DeskTricks()
        newYear = .off
        readyToVisit = false
        forgetArrows()
        clearLoading()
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
        explorer.stop()
        preferences.reportRoaming(nil)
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
    private func makeWay() {
        let mouse = NSEvent.mouseLocation
        let there = pulse.running && !suppressed && outing != .gone
        handOver()
        let now = ProcessInfo.processInfo.systemUptime
        let game = movieDisplay ?? survey.plan.primary ?? sourceDisplay ?? displayIndex(at: mouse) ?? 0
        sourceDisplay = game
        let here = there ? portrait.anchor : SCPoint(x: mouse.x, y: -mouse.y)
        let next = Retreat.plan(from: here, size: preferences.size, game: game, displays: displays,
                                occupied: survey.plan.occupied.union(survey.plan.movies.blocked))
        let calm = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        guard let seat = next.seat else {
            if reason == .video {
                goAway()
                return
            }
            if outing == .leaving || outing == .gone { return }
            if there && !calm {
                outing = .leaving
                set(out: next, now: now)
            } else {
                goAway()
            }
            return
        }
        guard outing != .watching || retreat != next else { return }
        explorer.leave(engine)
        if !there || calm {
            sc_reset(engine)
            sc_enter(engine, calm ? next.at : Retreat.outside(next.at, on: displays[seat].limits, size: preferences.size))
        }
        outing = .watching
        set(out: next, now: now)
    }
    private func set(out next: Retreat, now: Double) {
        explorer.leave(engine)
        preferences.reportRoaming(nil)
        spare.reset(engine)
        if next.seat != nil && preferences.roaming.enabled && preferences.edges.enabled
            && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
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
        if reason == .ownCursor || (reason == .video && displays.count > 1) {
            if !pulse.running { pulse.start(on: NSScreen.main) }
        } else {
            pulse.stop()
        }
    }
    /// The pointer is his again. He runs up to it from wherever he is.
    private func comeBack() {
        explorer.leave(engine)
        let was = outing
        spare.reset(engine)
        outing = .none
        if !solo && !usingSight && route.allowsEdgePlay && preferences.edges.enabled
            && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
            edges.welcome(fromOffscreen:was == .gone)
        }
        retreat = nil
        if preferences.watching { preferences.watching = false }
        preferences.reportRoaming(nil)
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
        // A recognized game already has an explicit pointer decision. A
        // captured or custom cursor must not send its follower offscreen.
        guard !route.inGame, route.follower == nil else { return false }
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
        if reason == .video,
           survey.plan.movies.activeDisplay(for: survey.process, pointer: displayIndex(at: mouse)) != movieDisplay {
            refresh()
            return
        }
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
            guard displays.indices.contains(seat) else { refresh(); return }
            let monitor = displays[seat]
            let settings = preferences.roaming
            let height = sc_roam_fit(monitor.open, preferences.size)
            let calm = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
            let canExplore = settings.enabled && !calm && height > 0
            let speed = preferences.activeSpeed
            if explorer.active && (!canExplore || !explorer.fits(monitor.open, height) || pendingAction != nil) {
                explorer.leave(engine)
                setOutAt = now
            }
            // Only the spare display can host this trip. The crosshair
            // branch never runs roam(), even with multiple displays.
            let over = displayIndex(at: mouse) == seat
            let near = over && now - arrowMovedAt < 2.5
                && hypot(point.x - portrait.anchor.x, point.y - portrait.anchor.y) < 3 * preferences.size
            let allowed = canExplore && preferences.edges.enabled && preferences.edges.zoom.spare
                && preferences.edges.zoom.frequency != .off && !near && pendingAction == nil
            let sprint = !explorer.active && spare.prepare(engine,now:now,since:now-setOutAt,
                dt:elapsed,display:monitor.limits,pet:portrait.anchor,seat:retreat.at,
                size:height,tempo:speed,allowed:allowed)
            let aim = !over && now - arrowMovedAt < 1.5 ? point : retreat.look
            if !sprint && !explorer.active && canExplore && pendingAction == nil && !near
                && FreeRoam.ready(since: now-setOutAt, from: portrait.anchor, to: retreat.at, size: height) {
                sc_lure(engine, SCLure())
                explorer.start(monitor.open, size: height, at: portrait.anchor, yaw: portrait.yaw, pet: designID,
                               movement: sc_model_species(model.motionHandle))
                survey.lookAgain()
            }
            if explorer.active {
                let before = explorer.current?.ledge
                let scene = explorer.advance(elapsed, tempo: speed, attention: aim,
                    settings: settings, tricks: preferences.tricks, visitor: near ? point : nil)
                preferences.reportRoaming(scene.status)
                if scene.ledge != 0, before != scene.ledge { survey.lookAgain() }
                var frame = sc_roam_pose(engine, scene, preferences.options, now, &portrait)
                rhythm.apply(model,&frame,&portrait,now:now)
                sounds.react(to: frame, from: engine, allowed: preferences.sound, volume: preferences.effectVolume * 0.82)
                _ = present(frame, dotted: false, home: nil, now: now, only: seat, roaming: scene)
                pulse.follow(screen(of: seat))
                pulse.next(after: scene.resting ? (scene.asleep ? 1.0/15 : 1.0/30) : 0, moving: false)
                return
            }
            preferences.reportRoaming(sprint ? "Racing up the spare screen" : nil)
            if !sprint {
                sc_lure(engine, near ? SCLure(kind: Int32(SCLurePrey.rawValue), at: point, high: 0) : SCLure())
                sc_send(engine, errand(eye: aim))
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
        rhythm.observe(now:now)
        sc_tell(engine, world(typing: mayType))
        var input = SCInput()
        input.now = now
        input.pointer = retreat.at
        input.screen = displays.indices.contains(seat) ? displays[seat].open : SCDisplay()
        input.scale = 1
        var frame = sc_step(engine, options, input)
        sc_portrait(engine, &portrait)
        if outing == .watching && !spare.busy { rhythm.apply(model,&frame,&portrait,now:now) }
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
                         only: Int? = nil, repeatY: Double? = nil, text: TextMouse.Phase = .plain,
                         mark: CursorGlyph? = nil, roaming: SCRoamFrame? = nil, clicked: Bool = false,
                         artTool: Int32 = 0, group:LivingScene?=nil, finish:CursorFinish=CursorFinish(),
                         sparklePhase: Double? = nil)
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
            if survey.plan.movies.blocked.contains(i) {
                if panels[i]?.isVisible == true { panels[i]?.hideCat() }
                continue
            }
            if let only, only != i {
                panels[i]?.hideCat()
                continue
            }
            let visible = world.intersects(display.frame)
            let scene = availableDesks.contains(i) ? group:nil
            guard i == home || visible || scene?.visible(on:display.frame)==true else {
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
            panel.surface.pointerMark = dotted ? mark : nil
            panel.surface.artTool = artTool
            panel.surface.dreamsEnabled = frame.clip == Clip.sleep.rawValue && preferences.tricks
                && (reason == .active || roaming?.asleep == true)
                && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
            if visible || i==home {
                panel.surface.show(
                    model, portrait, frame, dotted: dotted, speaks: home == nil ? first == i : i == home, now: now,
                    foresee: { [engine] in Self.foresee(engine, $0) }, repeatY:repeatY,
                    chase:chase.active && !route.inGame ? chase:nil, cushion:scene?.cushion(0) ?? 0, roaming: roaming,
                    work: roaming == nil ? nil : display.open,
                    covers: roaming == nil ? nil : explorer.covers, clicked: clicked && i == home,
                    sparklePhase: i == home ? sparklePhase : nil, place: display.local)
            } else {
                panel.surface.clearPrimary()
            }
            panel.surface.decorate(scene,style:i==home ? finish:CursorFinish(),
                point:display.local(frame.hotspot),click:clicked && i==home,now:now,
                reduced:NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,place:display.local)
            if !panel.isVisible || relayer {
                panel.orderFrontRegardless()
                panel.lookAgain()
                if i == home { surroundings.lookAgain() }
            }
            // The display containing the dot is the one that has to be visible.
            if home == nil || i == home {
                onSpace = panel.isShowing(now: now, switching: transition.active(at: now)) || onSpace
            }
        }
        let playing = panels.values.allSatisfy { !$0.isVisible || $0.surface.isPlaying }
        return (first != nil, first, onSpace, playing)
    }
    func stop() {
        rhythm.stop()
        survey.stop()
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

    /// A screenshot often starts without changing the frontmost application.
    /// A verified selection or ordinary dialog can carry the pointer lease across.
    /// Always yield on protected screens, secure fields and unknown shields.
    private func yieldForScreenshot() {
        readyToVisit = false
        deskTricks.picked = nil
        if surroundings.guide?.canReplacePointer != true || surroundings.awaitingGuide ||
            !wantsDot || lofty || IsSecureEventInputEnabled() {
            cursor.release(revoke: true, preserveShape: true)
        }
        guard !selectingScreenshot else { return }
        selectingScreenshot = true
        contact = 0
        soloPress = false
        cursorMode = false
        currentMode = 0
        surroundings.watch.forget()
        transition = WorkspaceTransition()
        clearLoading()
        edges.stop(engine)
        typingSpace.clear()
        textMouse = TextMouse()
        forgetArrows()
        sounds.quiet()
        if company.wanted { company.reset() }
        hideCat()
    }

    private func tick() {
        readyToVisit = false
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
        guard let index = displayIndex(at: mouse) else {
            cancelSparkles()
            if selectingScreenshot { cursor.release(revoke: true, preserveShape: true) }
            pointerGuide.clear()
            return
        }
        if displays.count > 1 { pulse.follow(screen(of: index)) }
        if survey.plan.movies.blocked.contains(index) {
            cancelSparkles()
            if selectingScreenshot { cursor.release(revoke: true, preserveShape: true) }
            pointerGuide.clear()
            refresh()
            return
        }
        let secureInput = IsSecureEventInputEnabled()
        if lofty {
            let now = ProcessInfo.processInfo.systemUptime
            if now - askedLoft > 0.25 {
                askedLoft = now
                lofty = Loft.protected(NSWorkspace.shared.frontmostApplication?.bundleIdentifier) || Loft.isNeeded
            }
        }
        if secureInput || lofty { yieldForScreenshot() }
        if selectingScreenshot {
            let now = ProcessInfo.processInfo.systemUptime
            surroundings.look(at: mouse, now: now, closely: true, him: panels[index]?.windowNumber ?? 0)
            mouseSample = MouseSample()
            lastPoint = mouse
            lastTick = now
            if let context = PointerGuide.resolve(surroundings.guide, shield: surroundings.screenshot,
                secureInput: secureInput, systemSession: lofty || locked || away || screenAsleep || surroundings.awaitingGuide) {
                let theme = preferences.pointerTheme
                let selecting = context == .selection
                let interactive = context.canReplacePointer && !secureInput
                let buttons = interactive ? UInt32(NSEvent.pressedMouseButtons & 7) : 0
                let replace = interactive && wantsDot && cursor.pointerIsVisible != nil
                if !replace { cursor.release(revoke: true, preserveShape: true) }
                pointerGuide.show(context, at: mouse, display: displays[index], ceiling: ceiling,
                    model: model, size: preferences.size, pet: !solo && theme == nil,
                    held: selecting && buttons & 1 != 0, now: now,
                    target: surroundings.number, reduced: NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
                    style: theme?.style(size: preferences.themeSize) ?? preferences.dotStyle, theme: theme,
                    customPointer: replace, interactive: interactive, buttons: buttons,
                    options: preferences.options, nap: preferences.activeNap,
                    world: interactive ? world(typing: false) : SCWorld())
                if selecting {
                    // The selector can pause a display link. Keep a short
                    // fallback active only while this surface is in use.
                    pulse.bridge(until: now + 0.16)
                }
                if replace {
                    if pointerGuide.visiblePointer(above: surroundings.number, now: now) {
                        if selecting {
                            cursor.followSelection(in: displays[index].area(below: ceiling), now: now)
                        } else {
                            // Dialogs never reserve a region or drag. If the OS needs
                            // its own pointer, keep only the pet beside the prompt.
                            cursor.shelter(nil)
                            _ = cursor.acquire(now: now, preserveShape: true)
                        }
                    } else {
                        cursor.release(revoke: true, preserveShape: true)
                    }
                    if !cursor.owned || cursor.pointerIsVisible != false {
                        pointerGuide.suppressPointer(now: now)
                    }
                }
                pulse.next(after: context == .systemOnly ? 0.05 : 1.0 / 60, moving: interactive)
                return
            }
            pointerGuide.clear()
            cursor.shelter(nil)
            selectingScreenshot = false
            retryCursorAt = now
            suppressed = false
            sc_reset(engine)
        }
        // In a window of ours he is at home. There he is on the page, large or in his room,
        // and all that is left of him out here is the dot.
        let home = home(under: mouse)
        if !solo && suppressed && home == nil {
            sc_reset(engine)
            suppressed = false
            stature = Self.nearlyGone
        }
        let now = ProcessInfo.processInfo.systemUptime
        let elapsed = min(0.1, max(0, now - lastTick))
        lastTick = now
        if !solo, let home, suppressed || stature <= Self.nearlyGone || !wantsDot {
            stayHome(home, mouse, on: index, now: now)
            return
        }
        let gesture = pad?.gesture ?? SCGesture()
        transition.track(gesture, at: now)
        let transitioning = transition.active(at: now)
        if transitioning { pulse.bridge(until: transition.until) }
        // During a swipe the hit test sees intermediate Dock surfaces and
        // may block until the whole desktop settles. An existing dialog or
        // screenshot session still needs prompt checks of its real window.
        let panelNumber = panels[index]?.windowNumber ?? 0
        if !transitioning || lofty {
            surroundings.look(at: mouse, now: now, closely: cursorMode && picture.changed, him: panelNumber)
        } else if surroundings.overDialog || surroundings.takesOver {
            surroundings.check(window: surroundings.number, pet: panelNumber, now: now)
        }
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
        if wantsDot && !cursorMode && !covered && now >= retryCursorAt {
            if cursor.claim(now: now) {
                cursorMode = true
                currentMode = desiredPointer
                sc_retarget(engine, currentMode, preferences.size)
                if !preferences.cursorAvailable { preferences.cursorAvailable = true }
            } else {
                retryCursorAt = cursor.retryAfter
            }
        }
        if cursorMode { keepFromDock(mouse, now: now) }
        if solo {
            pendingAction = nil
            pendingMeme = nil
            pendingPop = false
            if covered {
                stepAside(now)
                hideCat()
                pulse.next(after:0.05,moving:false)
            } else {
                stayHome(home,mouse,on:index,now:now)
            }
            return
        }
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
        rhythm.observe(now:now)
        let activity = world(typing: typing)
        sc_tell(engine, activity)
        sc_gesture(engine, gesture)
        let canStepOut = typing && goal == 1 && !covered && menuDepth == 0
            && TypingSpace.available(after: gesture, now: now)
        if !canStepOut { typingSpace.clear() }
        let reduce = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        let drawing = route.drawing && !covering && !transitioning && goal == 1 && menuDepth == 0
            && !lofty && !IsSecureEventInputEnabled()
        let allowLoading = home == nil && !covered && !route.inGame && route.follower == nil &&
            !surroundings.overDialog && menuDepth == 0 && !self.edges.animated && !typingSpace.parkedForWriting
        var input = SCInput()
        var wait = Int32(SCWaitOff.rawValue)
        var frame = mouseSample.take(
            now: now, pointer: point, screen: edges, scale: 1,
            hardwareButtons: UInt32(NSEvent.pressedMouseButtons & 7)
        ) {
            input = $0
            let requested = loads.step(now:now,cursor:allowLoading && picture.isBusy,allowed:allowLoading,
                                  interrupt:$0.pressed != 0 || $0.held != 0 || $0.scroll != 0 || gesture.live != 0,
                                  reduce:reduce)
            wait = sc_wait_style(model.imported == nil ? model.handle : nil, requested, reduce ? 1 : 0)
            sc_loading(engine, wait)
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
                               habits:preferences.edges,allowed:safe && route.allowsEdgePlay && wait == 0 && !chase.active)
            let quiet = safe && !route.inGame && route.follower == nil && wait == 0 &&
                !transitioning && !chase.active && !self.edges.animated && pendingMeme == nil &&
                !typingSpace.recentlyTyped(now) && (typing || !IsSecureEventInputEnabled())
            let busy = $0.pressed != 0 || $0.held != 0 || $0.scroll != 0
            let life = preferences.studio
            let priorTrick = sc_trick_active(engine)
            if newYear != .off && (!canCelebrateNewYear || transitioning ||
                survey.plan.occupied.contains(index) || typingSpace.recentlyTyped(now)) {
                cancelSparkles()
            }
            if let id = deskTricks.decide(now: now, idle: now - lastMoved, pet: preferences.cat,
                automatic: preferences.tricks && life.occasional && life.session?.until == nil,
                pose: life.favorite, stand: preferences.activeDelay,
                permitted: quiet && sc_flourish_active(engine) == 0 && priorTrick == 0,
                input:busy) {
                sc_trick(engine,id,Bool.random() ? 1:-1)
            }
            if let (style, deadline) = pendingMeme {
                if now >= deadline || model.meme != style || $0.pressed != 0 || $0.scroll != 0 {
                    pendingMeme = nil
                } else if safe && now - lastMoved > 0.17 && $0.held == 0 {
                    sc_flourish(engine, style.kind, -1)
                }
            }
            if drawing && preferences.drawingMode == .auto {
                artWatch.sample(at: CGPoint(x: mouse.x, y: ceiling - mouse.y),
                                pressed: $0.pressed & 1 != 0, now: now)
            }
            let result = route.drawing ? sc_art_step(engine, options, $0) : sc_step(engine, options, $0)
            let playing = sc_trick_active(engine)
            if newYear != .off {
                newYear.advance(picked: deskTricks.picked?.id, previous: priorTrick,
                                playing: playing, allowed: quiet && !busy)
            }
            if playing > 0 && playing != priorTrick { deskTricks.started(playing, now: now) }
            let resting = result.clip == Clip.idle.rawValue || result.clip == Clip.sit.rawValue
            readyToVisit = quiet && resting && !busy && now-lastMoved >= 0.75 && playing == 0 &&
                sc_flourish_active(engine) == 0 && deskTricks.picked == nil
            return result
        }
        if pendingMeme != nil, sc_flourish_active(engine) != 0 { pendingMeme = nil }
        self.edges.finish(engine,&frame,now:now,size:options.size)
        if !allowLoading || reduce || wait == SCWaitLongDog.rawValue { chase = LoadingChase() }
        else {
            let orbit = wait == SCWaitChase.rawValue && (chase.active || LoadingChase.canStart(frame.clip))
            chase.advance(elapsed,running:orbit,speed:options.speed,
                          interrupt:input.pressed != 0 || input.held != 0 || input.scroll != 0 || gesture.live != 0)
        }
        sc_portrait(engine, &portrait)
        if !chase.active && !self.edges.animated && input.held == 0 && input.pressed == 0 &&
            sc_trick_active(engine)==0 && sc_flourish_active(engine)==0 {
            rhythm.apply(model,&frame,&portrait,now:now)
        }
        sounds.react(to: frame, from: engine, allowed: preferences.sound)
        let overText = cursorMode && route.follower == nil && (picture.isText || typingSpace.parkedForWriting)
        let text = textMouse.sample(
            at: mouse, overText: overText, count: typing ? activity.typed : nil, buttons: input.held,
            pressed: input.pressed, scrolled: input.scroll != 0 || input.trailCount > 0)
        let hint = cursorMark(at: mouse, now: now, buttons: input.held, text: text, home: home,
                         enabled: cursorMode && !transitioning && !covered && !route.inGame && route.follower == nil)
        let carrying = drawing && !picture.isText && !typingSpace.parkedForWriting && !self.edges.animated
            && model.imported == nil && !picture.isBusy && sc_trick_active(engine) == 0 && sc_flourish_active(engine) == 0
        let tool = carrying ? preferences.drawingMode.tool(automatic: artWatch.automaticTool, clip: frame.clip) : 0
        let desk=preferences.living
        let safeDesk = home == nil && !covered && !covering && !transitioning && !lofty && menuDepth==0 &&
            !route.inGame && route.follower==nil && !route.drawing && !picture.isText &&
            !typingSpace.parkedForWriting && !typingSpace.recentlyTyped(now) && goal==1 &&
            !survey.plan.occupied.contains(index) && !IsSecureEventInputEnabled()
        let extras=safeDesk && desk.activeDesktop && wait==0 && !chase.active && !self.edges.animated &&
            sc_trick_active(engine)==0 && sc_flourish_active(engine)==0 && gesture.live==0
        let finish = safeDesk ? desk.effects:CursorFinish()
        let mask=UInt32(desk.layout.pickup.rawValue)
        let held=UInt32(NSEvent.pressedMouseButtons & 31)
        if extras {
            availableDesks=Self.safeDesks(survey.plan,count:displays.count)
            company.advance(now:now,options:options,layout:desk.layout,pointer:point,
                held:held,press:((held & ~lastPickup) | contact | input.pressed) & mask,
                screens:availableDesks.map {displays[$0].open},displayIDs:availableDesks,
                windows:desk.layout.windows ? ledges.surfaces(now):[],primary:frame,yaw:portrait.yaw,reduced:reduce)
            company.replaceIfNeeded(&frame,&portrait)
        } else if company.wanted {company.pause(now:now)}
        contact=0;lastPickup=held
        let seen = present(frame, dotted:cursorMode, home:index, now:now,
                           only:self.edges.step == .sprinting ? index:nil,repeatY:self.edges.repeatY,text:text,mark:hint,
                           clicked:input.pressed & 7 != 0,artTool:tool,group:extras ? company:nil,finish:finish,
                           sparklePhase: safeDesk ? newYear.phase(engine) : nil)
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
        if extras {delay=ledges.moving(now) ? 0:min(delay,company.next)}
        if finish.active && panels[index]?.surface.animatingInk==true {delay=min(delay,1.0/60)}
        if cursorMode { delay = min(delay, 0.12) }
        if loads.needsFrames || chase.active { delay = min(delay,1.0/60) }
        if pendingMeme != nil || newYear == .waiting { delay = min(delay, 1.0/30) }
        if newYear == .playing { delay = min(delay, 1.0/60) }
        if stature != goal || menuDepth > 0 { delay = 0 }
        if !menus.open.isEmpty || menus.isExpecting(now: now) || surroundings.overDialog {
            delay = min(delay, 0.05)
        }
        if !cursorMode && wantsDot && retryCursorAt > now {
            delay = min(delay, retryCursorAt - now)
        }
        pulse.next(after: transitioning ? 0 : delay,
                   moving: transitioning || now - lastMoved < 0.35 || frame.velocity > 8 || stature != goal)
    }
    /// Nobody can see him. All that is left to do is to notice when an app no longer uses a
    /// cursor of its own.
    private func listen() {
        if reason == .video {
            let pointer = displayIndex(at: NSEvent.mouseLocation)
            if survey.plan.movies.activeDisplay(for: survey.process, pointer: pointer) != movieDisplay {
                refresh()
            } else {
                pulse.next(after: 0.20, moving: false)
            }
            return
        }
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
