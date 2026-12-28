import AppKit
import ShadowCore

/// The loose toy in Play. Everything here is in the room's coordinates. A thrown
/// ball can become a target for the same animal that follows the desktop pointer.
final class PlayProps: NSView {
    #if DEBUG
        // Kept for older offscreen page fixtures. There are no documents in Play.
        private(set) static weak var current: PlayProps?
        static var author = ""
        static let opened = ""
    #endif
    private let ball = NSImage(named: "Tangerine")
    private var yarn = Yarn()
    private var press: CGPoint?
    private var lastRoot: SCPoint?
    private var pressedAt = 0.0
    private var beganAt = 0.0
    private var pointer = CGPoint.zero
    private var ready = false
    var reduceMotion = false
    var didPlay: ((String) -> Void)?
    var dog = false {
        didSet {
            guard oldValue != dog else { return }
            setAccessibilityLabel(dog ? "Tennis ball" : "Ball of yarn")
            setArea(bounds.size, reset: true)
        }
    }

    /// The part of the ball in front of the muzzle comes above the pet but below the pointer.
    let mouth = ToyLayer(frame: .zero)
    private var chaseUntil = 0.0
    private var carriedAt: Double?
    private var releasedAt: Double?
    private var lip: SIMD4<Float>?
    private var catchPoint = CGPoint.zero
    private var leaveAloneUntil = 0.0
    private(set) var held = SCHoldNothing
    var needsFrame: Bool { yarn.moving || press != nil || carriedAt != nil || chaseUntil > 0 }
    var fetching: Bool { chaseUntil > 0 }
    var center: CGPoint { yarn.center }
    var carrying: Bool { carriedAt != nil }
    func put(at point: CGPoint) {
        guard ready else { return }
        stop()
        yarn.place(at: point)
        needsDisplay = true
    }
    func toss(toward target: CGPoint) {
        guard ready, held == SCHoldNothing else { return }
        stop()
        yarn.aim(at: target, gently: reduceMotion)
        let now = ProcessInfo.processInfo.systemUptime
        leaveAloneUntil = now + 0.85
        chaseUntil = now + 5
        needsDisplay = true
    }

    func fit(_ pet: CatModel) {
        dog = pet.movement.canine
        lip = dog ? DreamLip(pet)?.rest : nil
    }

    /// Tuck the tongue as the ball reaches the teeth. Let the normal
    /// expression resume over a few frames after the toy drops.
    func holdBall(_ p: inout SCPortrait, now: Double) {
        guard dog else { return }
        let amount: Double
        if let carriedAt {
            amount = min(1, max(0, (now - carriedAt) / 0.11))
        } else if let releasedAt {
            amount = max(0, min(1, 1 - (now - releasedAt) / 0.16))
            if amount == 0 { self.releasedAt = nil }
        } else { return }
        let grip = Float(amount * amount * (3 - 2 * amount))
        p.face.jaw += (0.82 - p.face.jaw) * grip
        p.face.articulation += (1 - p.face.articulation) * grip
    }

    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        setAccessibilityElement(true)
        setAccessibilityRole(.button)
        setAccessibilityLabel("Ball of yarn")
        setAccessibilityHelp("Toss the ball")
        #if DEBUG
            Self.current = self
        #endif
    }
    required init?(coder: NSCoder) { return nil }
    override func accessibilityPerformPress() -> Bool {
        guard ready, held == SCHoldNothing, !carrying else { return false }
        let way = CGVector(dx: yarn.spot.x < bounds.midX ? 1 : -1, dy: 0.11)
        if !reduceMotion { yarn.swat(at: yarn.spot, way: way, unit: 1, both: false) }
        chaseUntil = ProcessInfo.processInfo.systemUptime + 9
        didPlay?(dog ? "Fetch!" : "Yarn tossed")
        return true
    }
    override func accessibilityFrame() -> NSRect {
        let r = yarn.radius + 3
        let area = NSRect(x: center.x - r, y: center.y - r, width: r * 2, height: r * 2)
        return window?.convertToScreen(convert(area, to: nil)) ?? .zero
    }

    func setArea(_ size: CGSize, reset: Bool = false) {
        guard size.width > 120, size.height > 120, reset || !ready || bounds.size != size else { return }
        stop()
        frame = CGRect(origin: .zero, size: size)
        mouth.frame = frame
        yarn.resize(CGRect(x: 0, y: 0, width: size.width, height: size.height - 52), reset: reset)
        ready = true
        needsDisplay = true
    }
    private func yarnRegion() -> CGRect {
        let r = yarn.radius + 7
        var rect = CGRect(x: yarn.spot.x - r, y: yarn.spot.y - 10, width: 2 * r, height: 2 * r + yarn.hop + 12)
        if !dog {
            for p in yarn.thread { rect = rect.union(CGRect(x: p.x - 4, y: p.y - 4, width: 8, height: 8)) }
        }
        return rect.integral
    }
    func stop() {
        releasedAt = nil
        press = nil
        lastRoot = nil
        held = SCHoldNothing
        yarn.release(gently: true)
        chaseUntil = 0
        leaveAloneUntil = 0
        if carrying {
            mouth.show("caught", false)
            carriedAt = nil
            needsDisplay = true
        }
    }

    enum Response { case ignored, taken, tapped }

    /// A quick tap bats the ball. Hold or drag to pick it up, then flick to throw it.
    @discardableResult func handle(_ event: NSEvent, at p: CGPoint, now: Double) -> Response {
        let timestamp = event.timestamp > 0 ? event.timestamp : now
        let previous = pointer
        pointer = p
        switch event.type {
        case .leftMouseDown:
            guard !event.modifierFlags.contains(.control), !carrying,
                yarn.contains(p, includeThread: !dog) else { return .ignored }
            press = p
            chaseUntil = 0
            pressedAt = now
            beganAt = timestamp
            return .taken
        case .leftMouseDragged:
            guard let press else { return .ignored }
            if hypot(press.x - p.x, press.y - p.y) > 4 { take() }
            if held == SCHoldBall { yarn.drag(p, at: timestamp) }
        case .leftMouseUp:
            guard press != nil else { return .ignored }
            press = nil
            guard held == SCHoldBall else { return .tapped }
            held = SCHoldNothing
            // The last mouse-up may be delivered in the same batch as
            // every drag. The next draw still needs to see that release.
            setNeedsDisplay(yarnRegion())
            if hypot(previous.x - p.x, previous.y - p.y) > 1 {
                yarn.drag(p, at: timestamp)
            }
            yarn.release(gently: reduceMotion, at: timestamp)
            setNeedsDisplay(yarnRegion())
            if yarn.speed > 60 {
                chaseUntil = now + 9
                didPlay?(dog ? "Fetch!" : "Yarn tossed")
            }
            #if SHADOW_AUDIT
                DesktopAudit.development?.toy(yarn.speed > 60 ? "throw" : "place")
            #endif
        default: break
        }
        return .ignored
    }
    private func take() {
        guard press != nil, held == SCHoldNothing else { return }
        held = SCHoldBall
        yarn.pickUp(pointer, from: press, at: beganAt)
        didPlay?(dog ? "Let go to throw" : "Yarn")
        #if SHADOW_AUDIT
            DesktopAudit.development?.toy("grab")
        #endif
    }

    private func flip(_ p: SCPoint) -> CGPoint { CGPoint(x: p.x, y: bounds.height - p.y) }

    /// Carry it back from the point of contact. Only draw the ball over the face
    /// when the muzzle is toward us. A few frames of lift soften pickup and release.
    private func bringBack(_ f: SCOutput, picture p: SCPortrait, elapsed: Double, now: Double) {
        let root = flip(f.anchor), feet = flip(f.paws)
        let bite = (lip ?? SIMD4(0, -1.44, 1.183, 1)) + SIMD4(0, -0.106, -0.13, 0)
        let relative = p.projectFacePoint(bite, minimumFacing: -2) ?? CGPoint(x: p.head.x, y: -p.head.y)
        let at = CGPoint(x: root.x + relative.x, y: root.y + relative.y)
        let lift = min(1, elapsed / 0.18)
        let t = lift * lift * (3 - 2 * lift)
        let spot = CGPoint(x: catchPoint.x + (at.x - catchPoint.x) * t,
                           y: catchPoint.y + (at.y - catchPoint.y) * t)
        let distance = hypot(f.paws.x - f.hotspot.x, f.paws.y - f.hotspot.y)
        let arrive = elapsed > 0.38 && distance < 22 && f.clip != Clip.pounce.rawValue
        let drop = arrive || elapsed > 3.2 || f.clip == Clip.spin.rawValue
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        if drop {
            carriedAt = nil
            releasedAt = now
            mouth.show("caught", false)
            yarn.drop(from: at, at: feet, gently: reduceMotion)
            setNeedsDisplay(yarnRegion())
            leaveAloneUntil = now + 0.8
            didPlay?("Another throw?")
        } else {
            let radius = 0.225 * p.span
            let scale = (yarn.radius * (1 - t) + radius * t) / 19
            mouth.place("ball", of: ToyArt.tennis, "caught", at: spot, scale: scale, turn: -0.52,
                        opacity: max(0, min(1, 1 + cos(p.yaw) * 1.85 * t)))
        }
        CATransaction.commit()
    }

    func animate(_ f: SCOutput, picture: SCPortrait, now: Double, elapsed dt: Double) -> SCLure? {
        if let picked = carriedAt {
            lastRoot = f.anchor
            bringBack(f, picture: picture, elapsed: now - picked, now: now)
            return SCLure()
        }
        if press != nil && now - pressedAt > 0.22 { take() }
        let previous = yarnRegion()
        let wasMoving = yarn.moving
        let unit = f.tile / sc_tile_for_size(108)
        if now > chaseUntil { chaseUntil = 0 }
        let chasing = chaseUntil > 0 && press == nil
        let paw = flip(f.paws)
        let landed = f.clip == Clip.pounce.rawValue && f.phase >= 0.5 && f.phase <= 0.84
            && hypot(paw.x - yarn.spot.x, paw.y - yarn.spot.y) < yarn.radius + 30 * unit
        if chasing && landed {
            chaseUntil = 0
            if dog {
                catchPoint = center
                carriedAt = now
                setNeedsDisplay(previous)
                bringBack(f, picture: picture, elapsed: 0, now: now)
                return SCLure()
            }
            let direction = CGVector(dx: f.paws.x - f.anchor.x, dy: f.anchor.y - f.paws.y)
            yarn.swat(at: yarn.spot, way: direction, unit: unit, both: false)
            didPlay?("Caught it!")
        }

        let aiming = hypot(pointer.x - center.x, pointer.y - center.y) < yarn.radius + 34
        if let lastRoot, dt > 0, !aiming, held == SCHoldNothing, !chasing, now > leaveAloneUntil {
            let ahead = CGVector(dx: f.paws.x - f.anchor.x, dy: f.anchor.y - f.paws.y)
            let chest = CGPoint(x: flip(f.anchor).x + ahead.dx * 0.143, y: flip(f.anchor).y + ahead.dy * 0.143)
            let body = CGVector(dx: (f.anchor.x - lastRoot.x) / dt, dy: (lastRoot.y - f.anchor.y) / dt / Yarn.tilt)
            if yarn.nudge(chest: chest, velocity: body, reach: 15 * unit) {
                didPlay?(dog ? "Ball rolling" : "Batting the yarn")
            }
        }
        lastRoot = f.anchor
        if !landed {
            for ring in PointerMark.active(f) where ring.age == 0 {
                let way = CGVector(dx: ring.way.x, dy: -ring.way.y)
                if yarn.swat(at: flip(ring.at), way: way, unit: unit, both: ring.reach > 1.2) {
                    if dog { chaseUntil = now + 9 }
                    didPlay?(dog ? "Fetch!" : "Batting the yarn")
                    #if SHADOW_AUDIT
                        DesktopAudit.development?.toy("bat")
                    #endif
                }
            }
        }
        yarn.step(elapsed: dt)
        if wasMoving || yarn.moving {
            setNeedsDisplay(previous)
            setNeedsDisplay(yarnRegion())
        }
        if chaseUntil > 0 {
            let target = SCPoint(x: yarn.spot.x, y: bounds.height - yarn.spot.y)
            return SCLure(kind: Int32(SCLurePrey.rawValue), at: target, high: 0)
        }
        return nil
    }

    override func draw(_ dirtyRect: NSRect) {
        guard ready, let c = NSGraphicsContext.current?.cgContext else { return }
        // AppKit has already cleared this transparent backing. Clearing the
        // destination too would erase the room and target in a shared context.
        if !carrying, dirtyRect.intersects(yarnRegion()) { drawYarn(in: c) }
    }

    private func drawYarn(in c: CGContext) {
        c.saveGState()
        defer { c.restoreGState() }
        let pts = yarn.thread
        if !dog, pts.count > 2 {
            let path = NSBezierPath()
            path.lineCapStyle = .round
            path.lineJoinStyle = .round
            path.move(to: pts[0])
            for i in 1..<(pts.count - 1) {
                let end = CGPoint(x: (pts[i].x + pts[i + 1].x) * 0.5, y: (pts[i].y + pts[i + 1].y) * 0.5)
                path.curve(to: end, controlPoint1: pts[i], controlPoint2: pts[i])
            }
            path.line(to: pts.last!)
            path.lineWidth = 4.2
            NSColor(white: 1, alpha: 0.68).setStroke()
            path.stroke()
            path.lineWidth = 2.2
            NSColor(srgbRed: 0.95, green: 0.48, blue: 0.17, alpha: 1).setStroke()
            path.stroke()
        }
        let r = yarn.radius
        // The shadow stays on the floor and softens as the ball leaves it.
        c.setFillColor(NSColor.black.withAlphaComponent(0.13 / (1 + yarn.hop / 26)).cgColor)
        let spread = r * (1 + yarn.hop / 120)
        c.fillEllipse(
            in: CGRect(
                x: yarn.spot.x - spread + yarn.hop * 0.3, y: yarn.spot.y - spread * 0.34,
                width: spread * 2, height: spread * 0.68))
        c.translateBy(x: yarn.center.x, y: yarn.center.y)
        c.rotate(by: yarn.angle)
        if dog {
            let diameter = 2.42 * r
            c.draw(ToyArt.tennis.image, in: CGRect(x: -diameter/2, y: -diameter/2, width: diameter, height: diameter))
            return
        }
        c.setFillColor(NSColor(white: 1, alpha: 0.95).cgColor)
        c.fillEllipse(in: CGRect(x: -r - 1.5, y: -r - 1.5, width: 2 * r + 3, height: 2 * r + 3))
        let inset = r * 1.15
        ball?.draw(
            in: NSRect(x: -inset, y: -inset, width: 2 * inset, height: 2 * inset),
            from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: false,
            hints: [.interpolation: NSImageInterpolation.high.rawValue])
    }
}
