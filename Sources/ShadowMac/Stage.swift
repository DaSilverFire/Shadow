import AppKit
import Darwin
import ShadowCore

/// All of him on one surface: his keyboard and the marks on the floor, then Shadow, then
/// the dot where a click goes, then what he has to say. It reaches the screen as one picture, so no part
/// of it can trail behind another, and nothing in it can receive a click.
final class StageView: NSView {
    private var friends:LivingLayers?
    private var trail:LivingInk?
    private var fireworks: JumpSparks?
    func clearSparkles() { fireworks?.clear() }
    var animatingInk:Bool {trail?.animating == true}
    func decorate(_ scene:LivingScene?,style:CursorFinish,point:CGPoint,click:Bool,
                  now:Double,reduced:Bool,place:(SCPoint)->CGPoint) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer {CATransaction.commit()}
        if let scene,scene.wanted {
            if friends==nil {friends=LivingLayers(self,primary:cat)}
            friends?.show(scene,primary:cat,place:place)
        } else {friends?.clear();cat.occludeBelow(nil)}
        // A visible dot can already be drawing this exact trail. Preserve the
        // Living Desktop click effect without drawing a second shooting star.
        var style = style
        if style.trail == .shootingStar, dotStyle.details.trail == .shootingStar, dot.accents?.active == true {
            style.trail = .off
        }
        if style.active {
            if trail==nil {
                let v=LivingInk(frame:bounds);v.autoresizingMask=[.width,.height]
                addSubview(v,positioned:.below,relativeTo:dot);trail=v
            }
            trail?.update(at:point,click:click,now:now,style:style,reduced:reduced,dotRadius:dotStyle.radius)
        } else {trail?.clear()}
    }
    private let keyboard = Keyboard(frame: .zero)
    private let marks = PointerMark(frame: .zero)
    private let cat = CatView(frame: .zero)
    private var scenery: RoamArt?
    var artTool: Int32 {
        get { cat.artTool }
        set { if cat.artTool != newValue { cat.artTool = newValue } }
    }
    func followPointer() { cat.followsPointer = true }
    private let dot = PointerDot(frame: .zero)
    var dotStyle = DotStyle()
    var textCursor = TextMouse.Phase.plain
    var pointerMark: CursorGlyph?
    var dreamsEnabled = true
    var dreaming: DreamKind? { cat.dreaming }
    private let bubble = SpeechBubble(frame: NSRect(origin: .zero, size: SpeechBubble.size))
    /// Only the dot is here, and he is somewhere else.
    private var alone = false
    var isEmpty: Bool { cat.isEmpty && !alone && !dot.isShowing && scenery == nil && friends?.visible != true && !animatingInk }
    /// Where his root was drawn last, in this view.
    private(set) var root = CGPoint.zero

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        for view in [keyboard, marks, cat, dot] {
            view.frame = bounds
            view.autoresizingMask = [.width, .height]
            addSubview(view)
        }
        addSubview(bubble)
        bubble.isHidden = true
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    /// What he does plays by itself. Nothing has to be drawn until that changes.
    var isPlaying: Bool { cat.isPlaying }
    /// Put something in front of him, though not of the dot, or of what he says.
    func cover(with view: NSView) { addSubview(view, positioned: .above, relativeTo: cat) }

    /// `place` converts a point of the engine's to this view. He is `dotted` while the
    /// arrow is hidden. `spot` is for when he is shown on his way to his root. With
    /// `foresee` he can be left to himself once he is fast asleep.
    func show(
        _ model: CatModel, _ portrait: SCPortrait, _ f: SCOutput, dotted: Bool, speaks: Bool = true,
        at spot: CGPoint? = nil, now: Double = 0, outline: Bool = true, foresee: Reel.Foresight? = nil,
        repeatY: Double? = nil, chase: LoadingChase? = nil, cushion:CGFloat=0,
        roaming: SCRoamFrame? = nil, work: SCDisplay? = nil,
        covers: [SCDisplay]? = nil, clicked: Bool = false, sparklePhase: Double? = nil,
        place: (SCPoint) -> CGPoint
    ) {
        alone = false
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        root = spot ?? place(f.anchor)
        var drawAt = CGPoint(x:root.x,y:root.y+cushion)
        cat.paperCut = nil
        if let scene = roaming, let work {
            let art = scenery ?? RoamArt()
            if scenery == nil {
                addSubview(art.back, positioned: .below, relativeTo: cat)
                cover(with: art.front)
                scenery = art
                cat.clipsToBounds = true
            }
            let corner = place(SCPoint(x: work.left, y: work.top + work.height))
            let clip = CGRect(origin: corner, size: CGSize(width: work.width, height: work.height))
            art.paint(scene, pose: portrait, family: model.movement, root: root, in: clip,
                      longEars: model.movement == .dog ? sc_paper_prick_ears(model.handle) != 0 : model.longEars,
                      covers: covers, live: cat.followsPointer,
                      links: Int(sc_tail_joints(model.motionHandle)), model: model)
            if scene.activity == SCRoamDive || scene.activity == SCRoamEmerge {
                let paper = sc_roam_paper(scene)
                cat.paperCut = PaperCut(scene, paper)
                drawAt.x += paper.dx * scene.size
                drawAt.y -= paper.dy * scene.size
            }
            var visible = clip
            if scene.activity == SCRoamDive || scene.activity == SCRoamEmerge {
                let lip = min(clip.maxX, max(clip.minX, root.x + scene.direction * 0.94 * scene.size))
                if scene.direction > 0 {
                    visible.size.width = lip - clip.minX
                } else {
                    visible.origin.x = lip
                    visible.size.width = clip.maxX - lip
                }
            }
            if cat.frame != visible { cat.frame = visible }
            drawAt.x -= visible.minX
            drawAt.y -= visible.minY
        } else {
            endRoam()
        }
        if let sparklePhase {
            if fireworks == nil {
                let layer = JumpSparks(frame: bounds)
                addSubview(layer, positioned: .below, relativeTo: cat)
                fireworks = layer
            }
            let head = CGPoint(x: drawAt.x + portrait.head.x, y: drawAt.y - portrait.head.y)
            fireworks?.show(phase: sparklePhase, head: head, tile: f.tile)
        } else { fireworks?.clear() }
        keyboard.show(portrait, at: root)
        marks.update(f, place: place)
        if let scene = roaming, scene.sink >= 0.999 {
            cat.clear()
        } else if cat.artTool == 0, f.breath > 0, f.opacity >= 1, chase == nil, let foresee {
            if !cat.leave(model, portrait, f, at: drawAt, now: now,
                          allowDreams: speaks && dreamsEnabled && f.clip == Clip.sleep.rawValue,
                          foresee: foresee) {
                cat.show(model, portrait, at: drawAt, outline: outline)
            }
        } else {
            cat.takeBack()
            cat.show(model, portrait, at: drawAt, opacity: f.opacity, outline: outline, repeatY:repeatY, chase:chase)
        }
        let typing = f.clip == Clip.type.rawValue && f.marker > 0.8
        dot.show(at: dotted ? place(f.hotspot) : nil, away: f.marker, typing: typing, style: dotStyle,
                 textCursor: typing && textCursor == .plain ? .hover : textCursor, mark: pointerMark,
                 clicked: clicked, time: now)
        bubble.family = model.movement
        bubble.say(f, aloud: speaks && f.speech > 0.01, within: bounds, place: place)
    }
    /// The selection pet and cursor layers can be shown independently.
    func showGuide(_ model: CatModel, _ pose: SCPortrait, at point: CGPoint) {
        root = point
        cat.show(model, pose, at: point, opacity: 1, outline: true)
    }

    func showGuidePointer(at point: CGPoint?, style: DotStyle, theme: PointerTheme?, now: Double) {
        dot.selection(at: point, style: style, theme: theme, now: now)
    }
    func hideGuidePet() { cat.clear() }
    var guidePointer: CGPoint? { dot.selectionPoint }
    var guidePetVisible: Bool { !cat.isEmpty }
    /// He is at home in a window of ours, and the dot by itself is the pointer.
    private var lastHeld: UInt32 = 0
    func showDot(at p: CGPoint, held: UInt32 = 0, now: Double = 0) {
        let fresh = !alone
        if fresh { clear() }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        dot.show(at: p, away: 1.6, style: dotStyle, textCursor: textCursor, mark: pointerMark,
                 clicked: !fresh && (held & ~lastHeld & 7) != 0, time: now)
        lastHeld = held
        if fresh && textCursor == .plain && pointerMark == nil { dot.bloom() }
        CATransaction.commit()
        alone = true
    }
    private func endRoam() {
        guard let scenery else { return }
        scenery.clear()
        self.scenery = nil
        cat.frame = bounds
        cat.clipsToBounds = false
    }
    func clear() {
        friends?.clear();trail?.clear()
        clearPrimary()
    }
    func clearPrimary() {
        alone = false
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        fireworks?.clear()
        keyboard.clear()
        endRoam()
        marks.clear()
        cat.clear()
        dot.show(at: nil, away: 0)
        bubble.isHidden = true
    }
    /// Give back the surfaces, when he will not be seen for a while.
    func rest() {
        clear()
        friends?.remove();friends=nil;trail?.removeFromSuperview();trail=nil
        fireworks?.removeFromSuperview()
        fireworks = nil
        cat.rest()
    }
}

/// A see-through window as large as a display, one for each display he is on. It stays
/// where it is and only the picture in it moves, which costs far less than moving a
/// window with him. Clicks go through it, and it can never take focus.
final class CompanionPanel: NSPanel {
    let surface: StageView
    init(on display: Display) {
        surface = StageView(frame: NSRect(origin: .zero, size: display.frame.size))
        surface.followPointer()
        super.init(
            contentRect: display.frame, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered,
            defer: false)
        contentView = surface
        isOpaque = false
        backgroundColor = .clear
        ignoresMouseEvents = true
        hasShadow = false
        hidesOnDeactivate = false
        becomesKeyOnlyIfNeeded = true
        isReleasedWhenClosed = false
        isMovable = false
        isExcludedFromWindowsMenu = true
        animationBehavior = .none
        level = Self.besideLevel
        collectionBehavior = [
            .canJoinAllSpaces, .canJoinAllApplications, .fullScreenAuxiliary,
            .stationary, .ignoresCycle, .fullScreenDisallowsTiling,
        ]
        setAccessibilityElement(false)
        setFrame(display.frame, display: false)
        letScreenshotsThrough()
    }
    /// The public pointer level follows the current desktop Space.
    static let pointerLevel = NSWindow.Level(rawValue: Int(CGWindowLevelForKey(.cursorWindow)))
    /// While the arrow is there as well.
    static let besideLevel = NSWindow.Level(rawValue: NSWindow.Level.statusBar.rawValue - 1)

    /// The screenshot tool takes the window under its camera, which would always be this
    /// one. It steps over windows that carry this mark, as it does over its own.
    private func letScreenshotsThrough() {
        typealias Connection = @convention(c) () -> Int32
        typealias Mark = @convention(c) (Int32, UInt32, CFString, CFTypeRef) -> Int32
        let process = dlopen(nil, RTLD_LAZY)
        defer { if let process { dlclose(process) } }
        guard windowNumber > 0, let connection = dlsym(process, "CGSMainConnectionID"),
            let mark = dlsym(process, "CGSSetWindowProperty")
        else { return }
        _ = unsafeBitCast(mark, to: Mark.self)(
            unsafeBitCast(connection, to: Connection.self)(), UInt32(windowNumber),
            "IgnoreForScreencaptureWindowSelection" as CFString, kCFBooleanTrue)
    }

    /// Whether he can be seen on this Space. The answer comes from another process, so
    /// it is kept until a second has passed or the Space has changed.
    private var seenAt = -Double.infinity
    private var seen = false
    func isShowing(now: Double, switching: Bool = false) -> Bool {
        guard isVisible, !surface.isEmpty else { return false }
        // The same stationary panel spans both Spaces. A membership query
        // during the slide can wait on the Dock. Verify again at the end.
        // A new panel or a security prompt always needs a real first check.
        if switching && seen { return true }
        if now - seenAt > 1 || !seen {
            seen = isOnActiveSpace
            seenAt = now
        }
        return seen
    }
    func lookAgain() { seenAt = -.infinity }
    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }
    override func constrainFrameRect(_ frameRect: NSRect, to screen: NSScreen?) -> NSRect { frameRect }
    func hideCat() {
        seen = false
        if isVisible { orderOut(nil) }
        surface.clear()
    }
}
