import AppKit
import ShadowCore

/// Rings on the floor where a paw lands. These are plain vector layers, and moving one
/// costs no redraw.
final class PointerMark: NSView {
    private var rings: [Ring] = []
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    private final class Ring {
        let root = CALayer()
        let edge = CAShapeLayer()
        let shade = CAShapeLayer()
        let light = CAShapeLayer()
        let ink = CAShapeLayer()
        var at = SCPoint()
        init() {
            for part in [shade, edge, light, ink] { root.addSublayer(part) }
            edge.fillColor = nil
            edge.strokeColor = NSColor(white: 0.97, alpha: 1).cgColor
            edge.shadowOpacity = 0.22
            edge.shadowRadius = 1
            edge.shadowOffset = .zero
            shade.fillColor = NSColor.black.cgColor
            for (part, tone, width) in [(light, 1.0, 4.6), (ink, 0.10, 2.3)] {
                part.strokeColor = NSColor(white: tone, alpha: 1).cgColor
                part.lineWidth = width
                part.lineCap = .round
                part.fillColor = nil
            }
        }
        /// Six short strokes thrown outward from the paw.
        func splash(_ way: SCPoint, _ unit: Double, _ age: Double) -> CGPath {
            let path = CGMutablePath()
            let base = atan2(-way.y, way.x)
            for i in 0..<6 {
                let a = base + (Double(i) - 2.5) * 0.56
                let near = (13.5 + 10 * age) * unit
                let far = near + (6.6 + Double(i % 2) * 2.4) * (1 - 0.6 * age) * unit
                path.move(to: CGPoint(x: cos(a) * near, y: sin(a) * near * 0.72))
                path.addLine(to: CGPoint(x: cos(a) * far, y: sin(a) * far * 0.72))
            }
            return path
        }
        func show(_ r: SCRing, unit: Double, at p: CGPoint) {
            let k = unit * r.reach
            let open = 1 - pow(1 - r.age, 3)
            let radius = (8 + 34 * open) * k
            let oval = CGPath(
                ellipseIn: CGRect(x: -radius, y: -radius * 0.34, width: radius * 2, height: radius * 0.68),
                transform: nil)
            root.position = p
            edge.path = oval
            shade.path = oval
            edge.lineWidth = 2.5 * (1 - r.age) + 0.5
            edge.opacity = Float(1 - r.age)
            shade.opacity = Float(0.08 * (1 - r.age))
            let burst = max(0, 1 - r.age / 0.42)
            for part in [light, ink] { part.opacity = Float(burst > 0.55 ? 1 : burst / 0.55) }
            if burst > 0 {
                let lines = splash(r.way, k, r.age / 0.42)
                light.path = lines
                ink.path = lines
            }
        }
    }

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.masksToBounds = false
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }

    static func active(_ f: SCOutput) -> [SCRing] { [f.rings.0, f.rings.1, f.rings.2] }

    /// `place` converts desktop coordinates to this view.
    func update(_ f: SCOutput, place: (SCPoint) -> CGPoint) {
        let unit = f.tile / sc_tile_for_size(108)
        var used = 0
        for r in Self.active(f) where r.age >= 0 {
            if used == rings.count {
                let ring = Ring()
                rings.append(ring)
                layer?.insertSublayer(ring.root, at: 0)
            }
            rings[used].root.isHidden = false
            rings[used].show(r, unit: unit, at: place(r.at))
            used += 1
        }
        for ring in rings[used...] { ring.root.isHidden = true }
    }
    func clear() { for ring in rings { ring.root.isHidden = true } }
}

/// Shared by the desktop, window and menu. Sizes are in logical Mac points.
struct DotStyle: Equatable, Codable {
    static let cream: UInt32 = 0xfff7e6, ink: UInt32 = 0x1a141f, gold: UInt32 = 0xffba40
    var outer: UInt32?
    var outline: UInt32?
    var inner: UInt32?
    var diameter = 9.0
    var innerPercent = 80.0
    // The optional record keeps dot preferences from 3.2 readable.
    var text: TextPointer?
    var arrowSettings: ArrowStyle?
    var ornaments: CursorDetails?
    var arrows: ArrowStyle {
        get { arrowSettings ?? ArrowStyle() }
        set { arrowSettings = newValue == ArrowStyle() ? nil : newValue }
    }
    var writing: TextPointer {
        get { text ?? TextPointer() }
        set { text = newValue == TextPointer() ? nil : newValue }
    }

    var radius: Double { min(18, max(7, diameter)) / 2 }
    var innerRadius: Double { radius * min(90, max(55, innerPercent)) / 100 }
    var lineWidth: Double { min(innerRadius * 0.45, 1.2 * radius / 4.5) }
    /// Stay round and keep both colours, even between closely spaced letters.
    func textScale(selecting: Bool) -> Double {
        let hover = min(9, max(6, 1.44 * radius))
        return (selecting ? hover * 0.68 : hover) / (2 * radius)
    }
    private func color(_ value: UInt32, alpha: Double = 1) -> CGColor {
        CGColor(srgbRed: Double((value >> 16) & 255) / 255, green: Double((value >> 8) & 255) / 255,
                blue: Double(value & 255) / 255, alpha: alpha)
    }
    var rim: CGColor { color(outer ?? Self.cream, alpha: outer == nil ? 0.95 : 1) }
    var line: CGColor { color(outline ?? Self.ink) }
    var center: CGColor { color(inner ?? Self.gold) }
}

/// A text selection can leave the field before the button comes up. Keep
/// the same point for the whole drag. Only the existing aggregate count
/// can hide the point. Never examine a key or the text being edited.
struct TextMouse {
    enum Phase { case plain, hover, selecting, hidden }
    private var lastPoint: CGPoint?
    private var lastCount: UInt32?
    private var selecting = false
    private var hidden = false
    private var mouseUsed = false

    mutating func wake() { mouseUsed = true }

    mutating func sample(
        at point: CGPoint, overText: Bool, count: UInt32?, buttons: UInt32,
        pressed: UInt32 = 0, scrolled: Bool = false
    ) -> Phase {
        let moved = mouseUsed || lastPoint != point || buttons != 0 || pressed != 0 || scrolled
        mouseUsed = false
        lastPoint = point
        let typed = count != nil && lastCount != nil && count != lastCount
        lastCount = count
        selecting = buttons & 1 != 0 && (selecting || overText)
        if moved || count == nil || !overText { hidden = false }
        else if typed { hidden = true }
        if selecting { return .selecting }
        if !overText { return .plain }
        return hidden ? .hidden : .hover
    }
}

/// The text mouse pointer. This never changes an app's insertion caret.
struct TextPointer: Equatable, Codable {
    enum Kind: String, CaseIterable, Codable {
        case dot = "My dot", beam = "I-beam", slim = "Slim", ends = "Split", ring = "Ring"
        var usesBeam: Bool { self != .dot && self != .ring }
    }
    var kind = Kind.dot
    var color: UInt32?
    var height = 20.0
    var weight = 1.5
    var width: Double { min(3,max(1,weight)) }
    var length: Double { min(32,max(14,height)) }
    var ink: CGColor {
        let c = PetFinish.rgb(color ?? DotStyle.ink)
        return CGColor(srgbRed:Double(c.x),green:Double(c.y),blue:Double(c.z),alpha:1)
    }
    var outline: CGColor {
        let c = PetFinish.rgb(color ?? DotStyle.ink)
        return c.x*0.25 + c.y*0.66 + c.z*0.09 > 0.56
            ? CGColor(gray:0.05,alpha:0.98) : CGColor(gray:1,alpha:0.98)
    }
    /// A flared pair of nibs leaves the insertion point open in Split.
    /// A continuous hairline marks that exact point in the other styles.
    var path: CGPath {
        let p=CGMutablePath(), r=length/2
        for s in [-1.0,1.0] {
            let y = r*s
            p.move(to:CGPoint(x:0,y:kind == .ends ? s*min(3.3,0.39*r) : 0))
            p.addLine(to:CGPoint(x:0,y:y))
            if kind != .slim {
                let w=min(5.2,r*0.41)
                for d in [-1.0,1.0] {
                    p.move(to:CGPoint(x:0,y:y-s*r*0.21))
                    p.addQuadCurve(to:CGPoint(x:d*w,y:y-s*0.28),
                                   control:CGPoint(x:d*w*0.23,y:y+s*0.46))
                }
            }
        }
        return p
    }
    var caps: CGPath {
        let path=CGMutablePath()
        for s in [-1.0,1.0] {
            let y=(length/2 - (kind == .slim ? 0.3 : 0.75))*s
            let w=kind == .slim ? 1.14 : (kind == .ends ? 1.84:1.62)
            let h=kind == .slim ? 1.55 : w
            path.move(to:CGPoint(x:0,y:y+h))
            path.addQuadCurve(to:CGPoint(x:w,y:y),control:CGPoint(x:w*0.46,y:y+h*0.42))
            path.addQuadCurve(to:CGPoint(x:0,y:y-h),control:CGPoint(x:w*0.46,y:y-h*0.42))
            path.addQuadCurve(to:CGPoint(x:-w,y:y),control:CGPoint(x:-w*0.46,y:y-h*0.42))
            path.addQuadCurve(to:CGPoint(x:0,y:y+h),control:CGPoint(x:-w*0.46,y:y+h*0.42))
            path.closeSubpath()
        }
        return path
    }

}

/// The very point a click goes to, while he is the pointer. It lies on top of him, or
/// his own paws would cover it.
final class PointerDot: NSView {
    /// A new Metal frame can still be pending when the cursor is already
    /// present on this layer. Account for all three pointer render paths.
    var isShowing: Bool { !edge.isHidden || !beam.isHidden || !handle.isHidden }
    // A selection is measured at the exact event location. Normal desktop
    // rendering can round the dot edge to a whole pixel, a selection cannot.
    func selection(at point: CGPoint?, style: DotStyle, theme: PointerTheme?, now: Double) {
        show(at: point, away: 0, style: style, mark: theme.map { .tip($0, link: false) }, time: now)
        if let point, !edge.isHidden { edge.position = point }
    }
    var selectionPoint: CGPoint? {
        if !handle.isHidden && handle.contents != nil { return handle.position }
        return edge.isHidden ? nil : edge.position
    }
    private let edge = CALayer()
    private let core = CALayer()
    private var reading = false
    private var style = DotStyle()
    private let beam = CAShapeLayer()
    private let stroke = CAShapeLayer()
    private let bezel = CAShapeLayer()
    private let inlay = CAShapeLayer()
    private let jewel = CAShapeLayer()
    private let ringGlint = CAShapeLayer()
    private var lastBeam: TextPointer?
    private var backing = 0.0
    private let handle = CALayer()
    private var lastHandle: (CursorGlyph, DotStyle, Double)?
    private var spinning = false
    private let shape = CALayer()
    private var custom: (CursorShape, Double)?
    private var animation = CursorDetails.Motion.still
    private(set) var accents: CursorAccents?
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        paint()
        edge.addSublayer(core)
        core.addSublayer(ringGlint)
        core.masksToBounds = true
        shape.isHidden = true
        shape.actions = ["contents":NSNull(), "position":NSNull(), "bounds":NSNull(), "hidden":NSNull()]
        edge.addSublayer(shape)
        edge.isHidden = true
        layer?.addSublayer(edge)
        beam.isHidden = true
        for line in [beam, stroke] {
            line.fillColor = nil
            line.lineJoin = .round
            line.lineCap = .round
            line.actions = ["path": NSNull(), "position": NSNull(), "hidden": NSNull(), "opacity": NSNull()]
        }
        layer?.addSublayer(beam)
        beam.addSublayer(stroke)
        for layer in [bezel,inlay,jewel,ringGlint] {
            layer.actions = ["path":NSNull(), "fillColor":NSNull(), "strokeColor":NSNull(), "hidden":NSNull()]
            layer.lineJoin = .round
        }
        beam.addSublayer(bezel)
        beam.addSublayer(inlay)
        beam.addSublayer(jewel)
        handle.isHidden = true
        handle.actions = ["contents":NSNull(), "position":NSNull(), "hidden":NSNull(), "bounds":NSNull()]
        layer?.addSublayer(handle)
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }

    private func paint() {
        for (disc, r) in [(edge, style.radius), (core, style.innerRadius)] {
            disc.bounds = CGRect(x: 0, y: 0, width: 2 * r, height: 2 * r)
            disc.cornerRadius = r
        }
        edge.backgroundColor = reading ? nil : style.rim
        edge.borderColor = style.rim
        edge.borderWidth = reading ? style.radius - style.innerRadius : 0
        edge.opacity = reading ? 0.90 : 1
        core.position = CGPoint(x: style.radius, y: style.radius)
        core.backgroundColor = reading ? nil : style.center
        core.borderColor = style.line
        core.borderWidth = reading ? 0.96 : style.lineWidth*0.76
        // Keep the original two layers and pulse animation, with one cached
        // image clipped to the colored core. Never rasterize during movement.
        let ratio = style.innerRadius/style.radius
        core.contentsRect = CGRect(x:(1-ratio)/2,y:(1-ratio)/2,width:ratio,height:ratio)
        core.contents = reading ? nil : CursorShape.circle.image(style,pixels:108)
        ringGlint.isHidden = !reading
        if reading {
            let path=CGMutablePath()
            path.addArc(center:CGPoint(x:style.innerRadius,y:style.innerRadius),
                        radius:max(0.35,style.innerRadius-1.28),startAngle:0.66,endAngle:2.92,clockwise:false)
            ringGlint.fillColor=nil
            ringGlint.strokeColor=style.center
            ringGlint.lineCap = .round
            ringGlint.lineWidth=0.9
            ringGlint.path=path
        }
    }

    private func tip(_ style: DotStyle, at point: CGPoint?, density: Double, normal: Bool,
                     click: Bool, time: Double) {
        let details = style.details
        let moving = normal && details.animated && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        let next = moving ? details.animation : .still
        let kind: CursorShape = normal ? details.shape : .circle
        let changed = custom?.0 != kind || custom?.1 != density || self.style != style
        if changed || animation != next {
            custom = (kind,density)
            animation = next
            shape.removeAllAnimations()
            core.removeAnimation(forKey:"breathing")
            let original = kind == .circle
            shape.isHidden = original
            core.isHidden = !original
            if !original {
                let d = 2*style.radius
                shape.position = CGPoint(x:style.radius,y:style.radius)
                shape.bounds = CGRect(x:0,y:0,width:d,height:d)
                shape.contentsScale = density
                shape.contents = kind.image(style,pixels:Int(ceil(d*density*2)))
            } else { shape.contents = nil }
            if next == .pulse {
                let a = CABasicAnimation(keyPath:"transform.scale")
                a.fromValue = 1
                a.toValue = 0.78
                a.duration = 1.24
                a.autoreverses = true
                a.repeatCount = .infinity
                a.timingFunction = CAMediaTimingFunction(name:.easeInEaseOut)
                (original ? core : shape).add(a,forKey:"breathing")
            } else if next == .spin && !original {
                let a = CABasicAnimation(keyPath:"transform.rotation.z")
                a.fromValue = 0
                a.toValue = -Double.pi*2
                a.duration = 4.9
                a.repeatCount = .infinity
                shape.add(a,forKey:"rotate")
            }
        }
        if moving, let point, next == .orbit || (next == .spin && kind == .circle)
            || details.click != .off || details.trail != .off {
            if accents == nil {
                let fx = CursorAccents()
                layer?.insertSublayer(fx.root,below:beam)
                accents = fx
            }
            accents?.visit(point,style:style,click:click,scale:density,time:time)
        } else { accents?.stop() }
    }

    /// Out of nothing much, to the size it has just been given.
    func bloom() {
        if NSWorkspace.shared.accessibilityDisplayShouldReduceMotion { return }
        let grow = CABasicAnimation(keyPath: "transform.scale")
        grow.fromValue = 0.6
        grow.duration = 0.16
        grow.timingFunction = CAMediaTimingFunction(name: .easeOut)
        edge.add(grow, forKey: "bloom")
    }
    /// It grows a little while he is `away` from it, as there is nothing else to find
    /// the pointer by.
    func show(at point: CGPoint?, away: Double, typing: Bool = false, style: DotStyle = DotStyle(),
              textCursor: TextMouse.Phase = .plain, mark: CursorGlyph? = nil,
              clicked: Bool = false, time: Double = 0) {
        let normal = point != nil && textCursor == .plain && !typing && (mark == nil || mark == .tool(.link))
        let scale = window?.backingScaleFactor ?? 2
        if style.ornaments != nil || custom != nil {
            tip(style,at:point,density:scale,normal:normal,click:clicked,time:time)
            if !normal || style.details.shape == .circle {
                if self.style == style && !reading && edge.backgroundColor == nil { paint() }
            }
        }
        let busy = point != nil && mark == .tool(.busy)
            && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        if busy != spinning {
            spinning = busy
            if busy {
                let turn = CABasicAnimation(keyPath: "transform.rotation.z")
                turn.fromValue = 0
                turn.toValue = -2 * Double.pi
                turn.duration = 0.94
                turn.repeatCount = .infinity
                handle.add(turn, forKey: "waiting")
            } else {
                handle.removeAnimation(forKey: "waiting")
            }
        }
        let linking = mark == .tool(.link) && textCursor == .plain && !typing
        if let point, let mark, mark != .tool(.link) {
            let density = window?.backingScaleFactor ?? 2
            edge.isHidden = true
            beam.isHidden = true
            if lastHandle?.0 != mark || lastHandle?.1 != style || lastHandle?.2 != density {
                handle.setAffineTransform(.identity)
                handle.bounds = CGRect(x: 0, y: 0, width: mark.side, height: mark.side)
                handle.contents = mark.image(style: style, scale: density)
                handle.contentsScale = density
                lastHandle = (mark,style,density)
            }
            handle.position = point
            handle.isHidden = false
            return
        }
        handle.isHidden = !linking || point == nil
        let writing = style.writing
        let overText = textCursor != .plain
        let point = textCursor == .hidden ? nil : point
        let showBeam = point != nil && overText && writing.kind.usesBeam
        edge.isHidden = point == nil || showBeam
        beam.isHidden = !showBeam
        guard let point else { return }
        let k = window?.backingScaleFactor ?? 2
        if showBeam {
            if lastBeam != writing || backing != k || jewel.fillColor != style.center {
                lastBeam = writing
                backing = k
                let path = writing.path
                for line in [beam,stroke] {
                    line.contentsScale = k
                    line.path = path
                    line.bounds = CGRect(x:-12,y:-20,width:24,height:40)
                }
                stroke.position = .zero
                stroke.strokeColor = writing.ink
                stroke.lineWidth = writing.width
                for cap in [bezel,inlay,jewel] {
                    cap.bounds=beam.bounds
                    cap.position = .zero
                    cap.contentsScale=k
                    cap.path=writing.caps
                    cap.lineWidth = cap === bezel ? 3.1 : 1.36
                }
                bezel.fillColor=writing.ink
                bezel.strokeColor=writing.outline
                inlay.strokeColor=writing.ink
                inlay.fillColor=writing.ink
                jewel.fillColor=style.center
                jewel.strokeColor=nil
                beam.strokeColor = writing.outline
                beam.lineWidth = writing.width + 2.0
            }
            beam.position = point
            beam.opacity = typing ? 0.68 : 1
            return
        }
        // A hollow locator leaves a letter beneath the pointer readable.
        let hollow = overText ? writing.kind == .ring : typing
        if reading != hollow || self.style != style {
            reading = hollow
            self.style = style
            paint()
        }
        if normal && style.details.shape != .circle {
            edge.backgroundColor = nil
            edge.borderWidth = 0
        }
        if overText && writing.kind == .dot {
            // Never snap to a letter boundary or offset the hotspot at 1×.
            edge.removeAnimation(forKey: "bloom")
            edge.position = point
            let scale = style.textScale(selecting: textCursor == .selecting)
            edge.setAffineTransform(CGAffineTransform(scaleX: scale, y: scale))
            return
        }
        // On whole pixels, so that it is as sharp as the arrow was.
        edge.position = normal && style.details.shape != .circle ? point : CGPoint(
            x: ((point.x - style.radius) * k).rounded() / k + style.radius,
            y: ((point.y - style.radius) * k).rounded() / k + style.radius)
        let size = hollow ? 1 : 1 + 0.5 * away
        edge.setAffineTransform(CGAffineTransform(scaleX: size, y: size))
        if linking, let mark {
            if lastHandle?.0 != mark || lastHandle?.1 != style || lastHandle?.2 != k {
                handle.bounds = CGRect(x: 0, y: 0, width: mark.side, height: mark.side)
                handle.contents = LinkInk.image(style, side: mark.side, scale: k, includeDot: false)
                handle.contentsScale = k
                lastHandle = (mark,style,k)
            }
            handle.position = edge.position
            handle.setAffineTransform(edge.affineTransform())
        }
    }
}

/// The pet's call. Drawn above the head to leave room for the ears.
final class SpeechBubble: NSView {
    var family = PetSpecies.cat { didSet { if oldValue != family { needsDisplay = true } } }
    var isDog: Bool {
        get { family == .dog }
        set { family = newValue ? .dog : .cat }
    }
    var word: String {
        switch family {
        case .cat: return "MEOW!"
        case .dog: return "WOOF!"
        case .fox: return "YIP!"
        case .rabbit: return "SNIFF!"
        case .redPanda: return "CHIRP!"
        case .raccoon: return "CHIT!"
        case .otter: return "TWEE!"
        case .ferret: return "DOOK!"
        case .squirrel: return "CHIK!"
        case .skunk: return "SNUFF!"
        case .hamster: return "PEEP!"
        case .guineaPig: return "WHEEK!"
        case .wolf: return "AROO!"
        case .bear: return "GRR!"
        }
    }
    static let size = NSSize(width: 104, height: 58)
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override func draw(_ dirtyRect: NSRect) {
        guard let c = NSGraphicsContext.current?.cgContext else { return }
        c.clear(bounds)
        let k = bounds.width / Self.size.width
        c.scaleBy(x: k, y: k)
        // An uneven outline, as if inked by hand.
        let body = CGMutablePath()
        let center = CGPoint(x: 52, y: 37)
        for i in 0...72 {
            let a = Double(i) / 72 * 2 * .pi
            let wave = 1 + 0.022 * sin(3 * a + 0.7) + 0.016 * sin(5 * a + 2.1)
            let power = 0.72
            let x = copysign(pow(abs(cos(a)), power), cos(a)) * 45 * wave
            let y = copysign(pow(abs(sin(a)), power), sin(a)) * 16.5 * wave
            let p = CGPoint(x: center.x + x, y: center.y + y)
            i == 0 ? body.move(to: p) : body.addLine(to: p)
        }
        body.closeSubpath()
        body.addEllipse(in: CGRect(x: 38, y: 9.5, width: 8.6, height: 7.4))
        body.addEllipse(in: CGRect(x: 44.5, y: 2.2, width: 5.6, height: 5))
        c.setLineJoin(.round)
        c.addPath(body)
        c.setStrokeColor(NSColor(white: 1, alpha: 0.96).cgColor)
        c.setLineWidth(6.2)
        c.strokePath()
        c.addPath(body)
        c.setFillColor(.white)
        c.setStrokeColor(NSColor(white: 0.07, alpha: 1).cgColor)
        c.setLineWidth(2.3)
        c.drawPath(using: .fillStroke)
        let size: Double = word.count > 5 ? 16 : 19
        let base = NSFont.systemFont(ofSize: size, weight: .black)
        let font =
            NSFont(descriptor: base.fontDescriptor.withDesign(.rounded) ?? base.fontDescriptor, size: size)
            ?? base
        let text = NSAttributedString(
            string: word,
            attributes: [.font: font, .foregroundColor: NSColor(white: 0.07, alpha: 1), .kern: 0.6])
        let extent = text.size()
        c.translateBy(x: center.x, y: center.y)
        c.rotate(by: 0.035)
        text.draw(at: NSPoint(x: -extent.width / 2, y: -extent.height / 2 - 0.4))
    }
    /// Pops in from his mouth and shrinks away again. It stays inside `area`.
    func say(_ f: SCOutput, aloud: Bool, within area: CGRect, place: (SCPoint) -> CGPoint) {
        if isHidden == aloud { isHidden = !aloud }
        guard aloud else { return }
        let unit = f.tile / sc_tile_for_size(108)
        let width = Self.size.width * max(0.75, unit) * (0.45 + 0.55 * f.speech)
        let height = width * Self.size.height / Self.size.width
        let crown = place(f.crown)
        let box = CGRect(
            x: min(max(crown.x - width * 0.45, area.minX + 4), area.maxX - width - 4),
            y: min(crown.y, area.maxY - height - 2), width: width, height: height
        ).integral
        alphaValue = min(1, f.speech * 3.85)
        guard frame != box else { return }
        let resized = frame.size != box.size
        frame = box
        if resized { needsDisplay = true }
    }
}
