import AppKit
import Combine
import ShadowCore
import SwiftUI

/// The settings preview has its own controller. Only this local view receives
/// the clicks addressed to it. The independent desktop panels cannot take focus.
struct PreviewCommand: Equatable {
    let clip: Clip
    var trick: Int32 = 0
    var side = 1.0
    let identifier = UUID()
}

/// Him on a page of ours, large and on show. He keeps his place, looks at the pointer, and
/// does something of his own now and then.
struct CatPortrait: Equatable {
    /// How big he is, as the size setting counts it.
    var size: Double
    /// Where his forepaws stand, in parts of the view from its top left.
    var paws = UnitPoint(x: 0.5, y: 0.85)
    /// He sleeps for as long as he is paused.
    var asleep = false
    var canPet = false
    var favorite = Greeting.surprise
}

struct Playground: NSViewRepresentable {
    let album: CatAlbum
    let sounds: Soundboard
    var options: SCOptions
    var audible: Bool
    var running: Bool
    var command: PreviewCommand?
    var reducedMotion: Bool
    var pointerMode: Int32
    var reaction: (Clip?) -> Void
    var dotStyle = DotStyle()
    var edges = EdgeHabits()
    var dreams = true
    var room: PlayControls? = nil
    var portrait: CatPortrait? = nil
    /// His line can be left out on a light page, if it is the pale one.
    var outline = true
    func makeNSView(context: Context) -> PlayView {
        let view = PlayView(album: album, sounds: sounds)
        let pettable = portrait?.canPet == true
        view.setAccessibilityElement(room == nil)
        view.setAccessibilityLabel(pettable ? "Pet your companion" : "Interactive preview. Move, click or scroll to play with your pet.")
        view.setAccessibilityRole(pettable ? .button : .image)
        if pettable {
            view.setAccessibilityHelp("Stroke the head or back. Tap the nose for a sneeze, a paw for a high five, or double-click for a trick.")
            view.toolTip = "Stroke to pet · Tap the nose to sneeze · Tap a paw to high five · Double-click for a trick"
        }
        return view
    }
    func updateNSView(_ view: PlayView, context: Context) {
        view.feedback = reaction
        view.pointerMode = pointerMode
        view.dotStyle = dotStyle
        view.edgeOptions = edges
        view.dreamsEnabled = dreams && !reducedMotion && running
        view.useRoom(room)
        view.portraitStyle = portrait
        view.outline = outline
        view.configure(
            options, command: command, audible: audible, running: running, reducedMotion: reducedMotion)
    }
    static func dismantleNSView(_ view: PlayView, coordinator: ()) { view.stop() }
}

final class PlayView: NSView {
    /// The Play tab, while it is open.
    private(set) static weak var current: PlayView?
    private let engine = sc_create(UInt64.random(in: 1...UInt64.max))!
    private var model: CatModel
    private var watching: AnyCancellable?
    private var fingers: NSObjectProtocol?
    private let stage = StageView(frame: .zero)
    var dotStyle: DotStyle {
        get { stage.dotStyle }
        set { stage.dotStyle = newValue }
    }
    var dreamsEnabled: Bool {
        get { stage.dreamsEnabled }
        set { stage.dreamsEnabled = newValue }
    }
    private var portrait = SCPortrait()
    private var room: PlayControls?
    private var props: PlayProps?
    private let toys = Toys()
    private let rounds = PlayRounds()
    private var onRoute = false
    private func leaveRoute() {
        if onRoute {
            sc_send(engine, SCErrand())
            onRoute = false
        }
    }
    /// 1 at his own size. He is still small when he comes back from a menu.
    private(set) var stature = 1.0
    /// Where this view was when he left it for the desktop, to be on a menu over it.
    private var lentAt: SCPoint?
    /// AppKit brings the arrow back as a menu closes, and only looks at whose cursor it
    /// should be once the mouse moves. Until then this view says so itself.
    private var insistUntil = 0.0
    var outline = true
    var portraitStyle: CatPortrait? {
        didSet { if portraitStyle != oldValue { pulse.quicken() } }
    }
    private var dozing = false
    func useRoom(_ controls: PlayControls?) {
        guard let controls else { return }
        let old = room
        room = controls
        sc_nap_after(engine, controls.napAfter)
        Self.current = self
        if props == nil {
            // A delayed Metal frame must not delay a release, a toss or
            // a direction change. Move the last finished pose while its
            // replacement renders, as the desktop overlay already does.
            stage.followPointer()
            let objects = PlayProps(frame: .zero)
            objects.fit(model)
            toys.family = model.movement
            stage.cover(with: objects.mouth)
            objects.didPlay = { [weak self] text in
                DispatchQueue.main.async { [weak self] in self?.room?.event(text) }
            }
            addSubview(objects, positioned: .below, relativeTo: stage)
            objects.setArea(bounds.size)
            props = objects
            addSubview(toys.floor, positioned: .below, relativeTo: stage)
            stage.cover(with: toys.cover)
            toys.setArea(bounds.size)
            addSubview(rounds.floor, positioned: .below, relativeTo: objects)
            stage.cover(with: rounds.cover)
            rounds.resize(bounds.size)
            rounds.report = { [weak self] score in
                DispatchQueue.main.async { [weak self] in self?.room?.progress(score) }
            }
            rounds.selection = { [weak self] items in
                DispatchQueue.main.async { [weak self] in self?.room?.liveToys(items) }
            }
            rounds.notice = objects.didPlay
            rounds.sound = { [weak self] cue in
                guard let self, self.audible else { return }
                self.sound.playRoom(cue, volume: self.room?.volume ?? self.sound.level)
            }
            toys.didPlay = { [weak self] text in
                DispatchQueue.main.async { [weak self] in self?.room?.event(text) }
            }
            toys.changed = { [weak self] now in
                DispatchQueue.main.async { [weak self] in self?.room?.toysChanged(now) }
            }
        }
        rounds.spontaneous = controls.autoplay
        if let old, old.action != controls.action, let request = controls.action, let props {
            rounds.action(request.kind, props: props, toys: toys, pointer: point ?? .zero)
            sc_lure(engine, SCLure())
            sample = MouseSample()
            tap = false
            pulse.quicken()
        }
        if let old, old.gift != controls.gift {
            toys.give(controls.gift.toy, pointer: point ?? CGPoint(x: bounds.midX, y: bounds.midY),
                      at: controls.gift.at)
            pulse.quicken()
        }
        if let old, old.reset != controls.reset {
            if let props { rounds.end(props, toys) }
            sc_lure(engine, SCLure())
            sample = MouseSample()
            tap = false
            pulse.quicken()
        }
        if let old, old.call != controls.call || old.volume != controls.volume {
            sc_volume_level(engine, controls.volume)
            pulse.quicken()
        }
    }
    private let sound: Soundboard
    private var area: NSTrackingArea?
    private lazy var pulse = Pulse { [weak self] in self?.render() }
    // A transparent representation keeps the cursor rect valid even when a
    // system version supplies a fallback arrow for an empty NSImage.
    private let blank = NSCursor(
        image: NSImage(size: NSSize(width: 16, height: 16), flipped: false) { r in
            NSColor.clear.setFill()
            r.fill(using: .copy)
            return true
        }, hotSpot: .zero)
    var pointerMode: Int32 = 2 {
        didSet {
            if oldValue != pointerMode {
                sc_retarget(engine, pointerMode, options.size)
                window?.invalidateCursorRects(for: self)
            }
        }
    }
    override func resetCursorRects() {
        if pointerMode != 0, portraitStyle == nil { addCursorRect(bounds, cursor: blank) }
    }
    override var mouseDownCanMoveWindow: Bool { false }
    // The first throw also works when the window was in the background.
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool {
        room != nil || portraitStyle?.canPet == true
    }
    private var options = sc_defaults()
    private var audible = false
    private var reducedMotion = false
    private var command: PreviewCommand?
    private var script: [Clip] = []
    private var playing: Clip? { script.first }
    private var time = 0.0
    private var last = 0.0
    private var lastEvent = 0.0
    private var lastMoved = 0.0
    private var point: NSPoint?
    private var sample = MouseSample()
    private var tap = false
    private var petting = Petting()
    private var trickTurn = 0
    private var nosePress: (point: CGPoint, time: Double)?
    var edgeOptions = EdgeHabits()
    private var border = EdgePlay()
    var feedback: ((Clip?) -> Void)?
    private var shownReaction: Clip?
    private var returnFrom: CGPoint?
    private var returnAt = 0.0
    private var lastRoot: CGPoint?
    private func announce(_ clip: Clip?) {
        let next: Clip?
        switch clip {
        case .walk, .run, .idle: next = nil
        default: next = clip
        }
        if shownReaction == next { return }
        shownReaction = next
        DispatchQueue.main.async { [weak self] in
            guard let self, self.shownReaction == next else { return }
            self.feedback?(next)
        }
    }
    private var inside = false
    private var allowed = false
    private var live = false
    private var oldSize = NSSize.zero

    init(album: CatAlbum, sounds: Soundboard) {
        model = album.model
        sound = sounds
        super.init(frame: .zero)
        sc_dog_bubbles(engine, 1)
        watching = album.$model.sink { [weak self] next in
            guard let self else { return }
            // The engine first, as it looks at the old one until it is told not to.
            self.border.stop(self.engine)
            sc_use_model(self.engine, next.motionHandle)
            let old = self.model
            self.model = next
            self.nosePress = nil
            if let props = self.props, old.url != next.url || old.movement != next.movement {
                self.rounds.end(props, self.toys)
                sc_lure(self.engine, SCLure())
            }
            if old.movement != next.movement {
                self.sound.match(next, speed: self.options.speed)
                self.toys.reset()
                self.sample = MouseSample()
                self.tap = false
                self.script.removeAll()
                sc_lure(self.engine, SCLure())
            }
            self.props?.fit(next)
            self.toys.family = next.movement
            if old.url != next.url, self.portraitStyle != nil { self.takeTheStage(from: old) }
            self.pulse.quicken()
        }
        fingers = NotificationCenter.default.addObserver(forName: TouchPad.begun, object: nil, queue: .main) {
            [weak self] _ in self?.pulse.quicken()
        }
        stage.autoresizingMask = [.width, .height]
        addSubview(stage)
        wantsLayer = true
        layer?.masksToBounds = true
    }
    required init?(coder: NSCoder) { return nil }
    deinit {
        if let fingers { NotificationCenter.default.removeObserver(fingers) }
        sc_destroy(engine)
    }
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let area { removeTrackingArea(area) }
        let tracking = NSTrackingArea(
            rect: .zero,
            options: [.activeInKeyWindow, .inVisibleRect, .mouseEnteredAndExited, .mouseMoved],
            owner: self, userInfo: nil)
        addTrackingArea(tracking)
        area = tracking
    }
    /// Before the first pointer event the paws belong on the projected floor.
    /// The camera fills the view and crops equally at both edges on wide displays.
    static func startingPoint(in bounds: CGRect, size: CGFloat) -> CGPoint {
        let cameraHeight = max(bounds.height, bounds.width / 3.2)
        return CGPoint(x: bounds.midX - 0.24 * size,
                       y: max(bounds.minY + 0.12 * bounds.height, bounds.midY - 0.26 * cameraHeight))
    }

    override func layout() {
        super.layout()
        stage.frame = bounds
        if oldSize != bounds.size {
            oldSize = bounds.size
            props?.setArea(bounds.size)
            toys.setArea(bounds.size)
            rounds.resize(bounds.size)
            if let p = point, room != nil {
                if lastEvent == 0 && !rounds.playing && lentAt == nil {
                    point = Self.startingPoint(in: bounds, size: options.size)
                } else {
                    point = CGPoint(x: min(bounds.maxX, max(0, p.x)), y: min(bounds.maxY, max(0, p.y)))
                }
            }
            render()
        }
    }
    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        refreshTimer()
        if window == nil, room != nil { stage.rest() }
    }
    func configure(
        _ options: SCOptions, command: PreviewCommand?, audible: Bool, running: Bool, reducedMotion: Bool
    ) {
        let sizeChanged = self.options.size != options.size
        self.options = options
        self.audible = audible
        sound.match(model, speed: options.speed)
        self.reducedMotion = reducedMotion
        props?.reduceMotion = reducedMotion
        toys.reduceMotion = reducedMotion
        rounds.reduced = reducedMotion
        allowed = running
        if command != self.command {
            self.command = command
            if let command, portraitStyle != nil || room != nil {
                if command.trick > 0 {
                    sc_trick(engine, command.trick, command.side)
                } else { sc_request(engine, command.clip.rawValue) }
                pulse.quicken()
            } else if let command {
                script = Self.performance(command.clip)
                comeBack()
                sound.preview(command.clip, allowed: audible)
                pulse.quicken()
            }
        }
        if sizeChanged && room == nil {
            live = false
            point = nil
        }
        refreshTimer()
        render()
    }
    /// From wherever the mouse took him, back to the middle to perform.
    private func comeBack() {
        time = 0
        live = false
        point = nil
        sample = MouseSample()
        returnFrom = lastRoot
        returnAt = ProcessInfo.processInfo.systemUptime
    }
    /// A clip on its own can begin or end mid-pose. Give it its natural company.
    static func performance(_ clip: Clip) -> [Clip] {
        switch clip {
        case .roll: return [.roll, .roll, .roll]
        case .sleep: return [.sit, .lie, .sleep, .wake]
        default: return [clip]
        }
    }
    private func refreshTimer() {
        guard let window, allowed else {
            stop()
            return
        }
        guard !pulse.running else { return }
        last = ProcessInfo.processInfo.systemUptime
        pulse.start(on: window.screen ?? NSScreen.main)
    }
    func stop() {
        pulse.stop()
        props?.stop()
        toys.letGo()
        rounds.release()
        sample = MouseSample()
        petting = Petting()
    }

    // ---- To the desktop and back ----------------------------------------------
    // A menu covers this view, and he belongs on top of it. So for as long as it is
    // open the one on the desktop carries on as him, from the very same step.
    private var corner: SCPoint? {
        guard let window else { return nil }
        let p = window.convertPoint(toScreen: convert(CGPoint(x: 0, y: bounds.height), to: nil))
        return SCPoint(x: p.x, y: -p.y)
    }
    /// He is in his room with the pointer, and has the dot with him.
    static func hasDot(at mouse: NSPoint) -> Bool {
        guard let room = current, room.inside, room.pointerMode != 0, room.lentAt == nil, let window = room.window,
            window.isVisible
        else { return false }
        return room.convert(room.bounds, to: nil).contains(window.convertPoint(fromScreen: mouse))
    }
    func lend(to other: OpaquePointer) -> SCPoint? {
        guard room != nil, pointerMode != 0, live, inside, allowed, lentAt == nil, let corner else {
            return nil
        }
        border.stop(engine)
        leaveRoute()
        sc_take_over(other, engine, corner)
        lentAt = corner
        stage.clear()
        return corner
    }
    func receive(from other: OpaquePointer, stature: Double) {
        guard let from = lentAt else { return }
        lentAt = nil
        border.stop(engine)
        sc_take_over(engine, other, SCPoint(x: -from.x, y: -from.y))
        self.stature = stature
        if let window {
            let now = convert(window.mouseLocationOutsideOfEventStream, from: nil)
            inside = bounds.contains(now)
            point = CGPoint(x: min(bounds.maxX, max(0, now.x)), y: min(bounds.maxY, max(0, now.y)))
        }
        sample = MouseSample()
        last = ProcessInfo.processInfo.systemUptime
        insistUntil = last + 0.5
        insist(last)
        pulse.quicken()
    }
    private func insist(_ now: Double) {
        guard now < insistUntil, inside, pointerMode != 0 else { return }
        blank.set()
    }

    private func react(_ event: NSEvent) {
        let now = ProcessInfo.processInfo.systemUptime
        lastEvent = now
        let place = convert(event.locationInWindow, from: nil)
        if place != point { lastMoved = now }
        point = place
        inside = bounds.contains(place)
        if let style = portraitStyle {
            if !style.canPet || style.asleep || reducedMotion || event.type == .leftMouseDown {
                nosePress = nil
            }
            if let press = nosePress, event.type == .leftMouseUp || event.type == .leftMouseDragged {
                let still = hypot(press.point.x - place.x,press.point.y - place.y) <= max(4,portrait.span*0.055)
                if still && now - press.time < 0.27 {
                    if event.type == .leftMouseUp {
                        nosePress = nil
                        sc_flourish(engine, Int32(SCFlourishSneeze.rawValue), place.x < stage.root.x ? -1 : 1)
                        pulse.quicken()
                    }
                    return
                }
                beginStroke(press.point, at: now)
            }
            if style.canPet && !style.asleep && !reducedMotion && event.type == .leftMouseDown {
                if event.clickCount < 2, let nose = Petting.nose(model,root:stage.root,pose:portrait),
                   hypot(place.x-nose.x,place.y-nose.y) <= max(6,portrait.span*0.125) {
                    petting = Petting()
                    nosePress = (place, now)
                    pulse.quicken()
                    return
                }
                let part = Petting.playSpot(place,root:stage.root,pose:portrait)
                if event.clickCount >= 2 || part != nil {
                    petting = Petting()
                    let kind: Int32
                    if event.clickCount >= 2 {
                        if let meme = model.meme, model.finish.useRegularReaction != true {
                            kind = meme.kind
                        } else {
                            kind = style.favorite.kind(trickTurn)
                        }
                        trickTurn = (trickTurn + 1) % Greeting.surprises.count
                    } else {
                        kind = Int32(part?.tail == true ? SCFlourishPlay.rawValue:SCFlourishWave.rawValue)
                    }
                    sc_flourish(engine,kind,part?.side ?? (place.x<stage.root.x ? -1:1))
                    pulse.quicken()
                    return
                }
            }
            let stroked = style.canPet && !style.asleep &&
                petting.touch(event.type, at: place, root: stage.root, pose: portrait, now: now)
            if !stroked && (event.type == .leftMouseDown || event.type == .rightMouseDown) { tap = true }
            pulse.quicken()
            return
        }
        var response = props != nil ? rounds.handle(event, at: place) : PlayProps.Response.ignored
        if let props, case .ignored = response, !props.isHidden {
            response = props.handle(event, at: place, now: now)
        }
        if props != nil, case .ignored = response, props?.held == SCHoldNothing, !rounds.playing {
            response = toys.handle(event, at: place)
        }
        switch response {
        case .ignored: sample.note(event)
        case .taken: break
        case .tapped: tap = true
        }
        if props != nil {
            if !inside {
                point = CGPoint(x: min(bounds.maxX, max(0, place.x)), y: min(bounds.maxY, max(0, place.y)))
            }
        }
        if !live {
            live = true
            script = []
            returnFrom = lastRoot
            returnAt = now
            sc_reset(engine)
        }
        pulse.quicken()
    }
    override func mouseEntered(with event: NSEvent) {
        inside = true
        react(event)
    }
    override func mouseExited(with event: NSEvent) {
        inside = false
        petting = Petting()
        lastEvent = ProcessInfo.processInfo.systemUptime
    }
    override func mouseMoved(with event: NSEvent) { react(event) }
    override func mouseDown(with event: NSEvent) { react(event) }
    override func rightMouseDown(with event: NSEvent) { react(event) }
    override func otherMouseDown(with event: NSEvent) { if event.buttonNumber == 2 { react(event) } }
    override func mouseUp(with event: NSEvent) { react(event) }
    override func rightMouseUp(with event: NSEvent) { react(event) }
    override func otherMouseUp(with event: NSEvent) { if event.buttonNumber == 2 { react(event) } }
    override func mouseDragged(with event: NSEvent) { react(event) }
    override func rightMouseDragged(with event: NSEvent) { react(event) }
    override func otherMouseDragged(with event: NSEvent) { react(event) }
    override func scrollWheel(with event: NSEvent) { react(event) }

    /// Put him on the page. The engine measures from the top left, and views from the bottom.
    private func show(_ f: SCOutput, dotted: Bool, now: Double, clicked: Bool = false) {
        let height = bounds.height
        let root = CGPoint(x: f.anchor.x, y: height - f.anchor.y)
        var spot = root
        if let from = returnFrom {
            let t = reducedMotion ? 1 : min(1, max(0, (now - returnAt) / 0.31))
            let k = t * t * (3 - 2 * t)
            spot = CGPoint(x: from.x + (root.x - from.x) * k, y: from.y + (root.y - from.y) * k)
            if t >= 1 { returnFrom = nil }
        }
        lastRoot = spot
        sc_portrait(engine, &portrait)
        props?.holdBall(&portrait, now: now)
        stage.show(
            model, portrait, f, dotted: dotted, at: spot, now: now, outline: outline || !model.hasPaleLine,
            // Large as he is on a page, a whole round of pictures would take too much memory.
            foresee: portraitStyle == nil ? { [engine] in Desktop.foresee(engine, $0) } : nil,
            repeatY: border.repeatY, clicked: clicked
        ) { CGPoint(x: $0.x, y: height - $0.y) }
    }

    // ---- On show ----------------------------------------------------------------
    /// The one before, on his way out.
    private final class Leaver {
        let engine = sc_create(1)!
        let model: CatModel
        let stage = StageView(frame: .zero)
        var portrait = SCPortrait()
        let until: Double
        init(_ model: CatModel, until: Double) {
            self.model = model
            self.until = until
        }
        deinit { sc_destroy(engine) }
    }
    private var leaver: Leaver? { willSet { if newValue !== leaver { leaver?.stage.removeFromSuperview() } } }

    /// Another cat now. He comes running in from the right while the one before leaves by
    /// the left, unless he was asleep.
    private func takeTheStage(from old: CatModel) {
        petting = Petting()
        guard let style = portraitStyle, bounds.width > 1 else { return }
        let awake = !dozing && !stage.isEmpty && !reducedMotion && allowed
        if awake {
            let gone = Leaver(old, until: ProcessInfo.processInfo.systemUptime + 1.6)
            sc_take_over(gone.engine, engine, SCPoint())
            sc_use_model(gone.engine, old.motionHandle)
            sc_show(gone.engine, 0, SCPoint())
            sc_send(
                gone.engine,
                SCErrand(
                    kind: Int32(SCErrandLeave.rawValue),
                    at: SCPoint(x: -1.4 * style.size, y: bounds.height * style.paws.y), look: SCPoint(), eye: SCPoint(),
                    pressed: 0))
            gone.stage.frame = bounds
            addSubview(gone.stage, positioned: .below, relativeTo: stage)
            leaver = gone
        }
        sc_reset(engine)
        if awake {
            sc_enter(engine, SCPoint(x: bounds.width + 1.1 * style.size, y: bounds.height * style.paws.y))
        }
        dozing = false
    }
    private func seeOff(_ gone: Leaver, _ style: CatPortrait, now: Double) {
        var o = options
        o.size = 108
        var input = SCInput()
        input.now = now
        input.scale = style.size / 108
        input.screen = SCDisplay(left: -9000, top: -9000, width: 20000, height: 20000)
        let f = sc_step(gone.engine, o, input)
        guard now < gone.until, f.anchor.x > -0.8 * style.size else {
            leaver = nil
            return
        }
        let height = bounds.height
        sc_portrait(gone.engine, &gone.portrait)
        gone.stage.show(gone.model, gone.portrait, f, dotted: false, outline: outline || !gone.model.hasPaleLine) {
            CGPoint(x: $0.x, y: height - $0.y)
        }
    }
    /// On show he only takes the clicks that land on him. The page around him has its own.
    override func hitTest(_ point: NSPoint) -> NSView? {
        guard let hit = super.hitTest(point) else { return nil }
        guard let style = portraitStyle else { return hit }
        let p = convert(point, from: superview)
        if style.canPet && Petting.contact(p, root: stage.root, pose: portrait) != nil { return hit }
        if style.canPet && Petting.playSpot(p,root:stage.root,pose:portrait) != nil { return hit }
        let feet = CGPoint(x: bounds.width * style.paws.x, y: bounds.height * (1 - style.paws.y))
        let him = CGRect(
            x: feet.x - 0.30 * style.size, y: feet.y - 0.10 * style.size, width: 0.95 * style.size,
            height: 0.95 * style.size)
        return him.contains(p) ? hit : nil
    }
    override func accessibilityPerformPress() -> Bool {
        guard let style = portraitStyle, style.canPet, !style.asleep else { return false }
        petting.pat()
        pulse.quicken()
        return true
    }
    private func beginStroke(_ point: CGPoint, at now: Double) {
        nosePress = nil
        _ = petting.touch(.leftMouseDown,at:point,root:stage.root,pose:portrait,now:now)
    }
    private func pose(_ style: CatPortrait, now: Double) {
        if let leaver { seeOff(leaver, style, now: now) }
        let height = bounds.height
        let mouse = window.map { convert($0.mouseLocationOutsideOfEventStream, from: nil) } ?? .zero
        if mouse != point {
            point = mouse
            lastMoved = now
        }
        sc_show(engine, style.asleep ? 0 : 1, SCPoint(x: mouse.x, y: height - mouse.y))
        if style.asleep != dozing {
            dozing = style.asleep
            sc_request(engine, dozing ? Clip.sleep.rawValue : Clip.perk.rawValue)
        }
        var o = options
        o.size = 108
        o.idleDelay = dozing ? 1 : 60
        var input = SCInput()
        input.now = now
        input.pointer = SCPoint(x: bounds.width * style.paws.x, y: height * style.paws.y)
        // He is cut off by the page, not held back by it.
        input.screen = SCDisplay(left: -9000, top: -9000, width: 20000, height: 20000)
        input.scale = style.size / 108
        input.pressed = tap ? 1 : 0
        tap = false
        sc_cursor_mode(engine, 2)
        if style.asleep || !style.canPet || reducedMotion { nosePress = nil }
        if let press = nosePress, now - press.time >= 0.27 { beginStroke(press.point,at:now) }
        if style.canPet, !style.asleep, let contact = petting.take(root: stage.root, pose: portrait) {
            sc_pet(engine, contact.side, contact.up, contact.back)
        }
        if style.asleep { petting = Petting() }
        sc_gesture(engine, TouchPad.gesture(here: !style.asleep && bounds.contains(mouse)))
        let f = sc_step(engine, o, input)
        if style.canPet { announce(Clip(rawValue: f.clip)) }
        sound.react(to: f, from: engine, allowed: audible)
        returnFrom = nil
        show(f, dotted: false, now: now)
        // While the mouse moves he follows it with his eyes.
        let watchful = (now - lastMoved < 0.4 && !dozing) || leaver != nil
        pulse.next(after: watchful ? 0 : min(f.nextTick, 1.0 / 20), moving: false)
    }
    private func render() {
        guard bounds.width > 1, bounds.height > 1, allowed else { return }
        let now = ProcessInfo.processInfo.systemUptime
        let dt = min(0.10, max(0, now - last))
        last = now
        if lentAt != nil {
            pulse.next(after: 0.05, moving: false)
            return
        }
        if let portraitStyle {
            pose(portraitStyle, now: now)
            return
        }
        insist(now)
        let magnification =
            room == nil ? min(2.55, min(bounds.width, bounds.height) / sc_tile_for_size(132)) : 1.0
        if room != nil && !live {
            live = true
            point = Self.startingPoint(in: bounds, size: options.size)
            sample = MouseSample()
            sc_reset(engine)
        }
        if room == nil && !inside && live && sample.held == 0 && now - lastEvent > 2.25 {
            comeBack()
        }
        let height = bounds.height
        if live, let point {
            let d = SCDisplay(left: 0, top: 0, width: bounds.width, height: height)
            let p = SCPoint(x: point.x, y: height - point.y)
            sc_gesture(engine, TouchPad.gesture(here: inside))
            stature += (1 - stature) * (reducedMotion ? 1 : 1 - exp(-dt / 0.07))
            if abs(1 - stature) < 0.002 { stature = 1 }
            var adjusted = options
            adjusted.size *= stature
            // The guide is a destination for the pet, never for the pointer.
            // The engine keeps the real hotspot and walks there with its normal gait.
            if let target = rounds.guide {
                let destination = SCPoint(x: target.x, y: height - target.y)
                let gaze = SCPoint(x: destination.x, y: destination.y + 140)
                let sizeLimit = min(110, min(bounds.width / 5.7, height / 3.6))
                adjusted.size = min(adjusted.size, max(50, sizeLimit))
                sc_send(engine, SCErrand(kind: Int32(SCErrandWatch.rawValue), at: destination,
                                         look: gaze, eye: gaze, pressed: 0))
                onRoute = true
            } else { leaveRoute() }
            let stageHeight = room == nil ? height : rounds.petHeight(height, elapsed: dt)
            let corner = window.map { $0.convertPoint(toScreen: convert(CGPoint.zero, to: nil)) } ?? .zero
            var clicked = false
            var f = sample.take(
                now: now, pointer: p, screen: d, scale: magnification, hold: props?.held ?? SCHoldNothing,
                place: { SCPoint(x: $0.x - corner.x, y: height + $0.y + corner.y) }
            ) { heard in
                var input = heard
                clicked = heard.pressed & 7 != 0
                // Here a press belongs to whatever is under the pointer first, and only what is left
                // of them was noted. That can be pulled across the floor.
                if props != nil { input.pressed = (input.pressed & 7) | (tap ? 1 : 0) }
                if room != nil {
                    input.screen.height = stageHeight
                    let open = inside && !reducedMotion && props?.fetching != true && props?.carrying != true
                        && toys.needsFrame == false && !rounds.playing && !rounds.needsFrames && !tap
                    border.prepare(engine,input,options:adjusted,home:d,displays:[],habits:edgeOptions,allowed:open)
                }
                return sc_step(engine, adjusted, input)
            }
            if room != nil { border.finish(engine,&f,now:now,size:adjusted.size*magnification) }
            if onRoute { f.marker = 1 }
            tap = false
            if let props {
                var picture = SCPortrait()
                sc_portrait(engine, &picture)
                let chase = props.isHidden ? nil : props.animate(f, picture: picture, now: now, elapsed: dt)
                let toy = toys.animate(f, now: now, elapsed: dt, preferred: rounds.focus?.classic)
                let other = rounds.tick(dt, frame: f, pointer: point, props: props, toys: toys)
                let selected = toy.kind == Int32(SCLureFood.rawValue) || (rounds.focus?.classic != nil && toy.kind != 0)
                let lure = chase ?? (selected ? toy : other ?? toy)
                sc_lure(engine, lure)
                // A toy in the playroom still works with the native arrow visible.
                sc_retarget(engine, lure.kind != 0 || props.carrying ? 2 : pointerMode, options.size)
            }
            #if SHADOW_AUDIT
                DesktopAudit.development?.preview(f.clip, f.frame)
            #endif
            announce(Clip(rawValue: f.clip))
            sound.react(to: f, from: engine, allowed: audible, volume: room?.volume ?? sound.level)
            show(f, dotted: pointerMode != 0 && inside, now: now, clicked: clicked)
            let busy =
                (props?.isHidden == false && props?.needsFrame == true) || toys.needsFrame || rounds.needsFrames || stature != 1 || returnFrom != nil
                || now < insistUntil
            pulse.next(
                after: busy ? 0 : stage.isPlaying ? 0.5 : f.nextTick,
                moving: now - lastMoved < 0.35 || f.velocity > 8 || busy)
            return
        }
        var selected = playing ?? .idle
        time += dt * options.speed
        if playing != nil && time > selected.seconds {
            script.removeFirst()
            time = 0
            selected = playing ?? .idle
        }
        announce(playing)
        let t = reducedMotion && playing == nil ? 0.13 : time / selected.seconds
        let heading = [.left, .right, .both, .meow, .wobble].contains(selected) ? 0 : 4
        var large = options
        large.size *= magnification
        let middle = SCPoint(x: bounds.midX, y: height / 2 + large.size * 0.32)
        let f = sc_act(engine, large, selected.rawValue, t, middle, -Double(heading) * .pi / 16, now)
        #if SHADOW_AUDIT
            DesktopAudit.development?.preview(selected.rawValue, f.frame)
        #endif
        show(f, dotted: false, now: now)
        let calm = playing == nil && returnFrom == nil
        pulse.next(after: calm ? (reducedMotion ? 0.25 : 1.0 / 30) : 0, moving: !calm)
    }
}
