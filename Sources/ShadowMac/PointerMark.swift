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

    var radius: Double { min(18, max(7, diameter)) / 2 }
    var innerRadius: Double { radius * min(90, max(55, innerPercent)) / 100 }
    var lineWidth: Double { min(innerRadius * 0.45, 1.2 * radius / 4.5) }
    private func color(_ value: UInt32, alpha: Double = 1) -> CGColor {
        CGColor(srgbRed: Double((value >> 16) & 255) / 255, green: Double((value >> 8) & 255) / 255,
                blue: Double(value & 255) / 255, alpha: alpha)
    }
    var rim: CGColor { color(outer ?? Self.cream, alpha: outer == nil ? 0.95 : 1) }
    var line: CGColor { color(outline ?? Self.ink) }
    var center: CGColor { color(inner ?? Self.gold) }
}

/// The very point a click goes to, while he is the pointer. It lies on top of him, or
/// his own paws would cover it.
final class PointerDot: NSView {
    private let edge = CALayer()
    private let core = CALayer()
    private var reading = false
    private var style = DotStyle()
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        paint()
        edge.addSublayer(core)
        edge.isHidden = true
        layer?.addSublayer(edge)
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
        edge.opacity = reading ? 0.58 : 1
        core.position = CGPoint(x: style.radius, y: style.radius)
        core.backgroundColor = reading ? nil : style.center
        core.borderColor = style.line
        core.borderWidth = reading ? 0.7 : style.lineWidth
    }

    /// Out of nothing much, to the size it has just been given.
    func bloom() {
        let grow = CABasicAnimation(keyPath: "transform.scale")
        grow.fromValue = 0.6
        grow.duration = 0.16
        grow.timingFunction = CAMediaTimingFunction(name: .easeOut)
        edge.add(grow, forKey: "bloom")
    }
    /// It grows a little while he is `away` from it, as there is nothing else to find
    /// the pointer by.
    func show(at point: CGPoint?, away: Double, typing: Bool = false, style: DotStyle = DotStyle()) {
        edge.isHidden = point == nil
        guard let point else { return }
        // A hollow locator leaves a letter beneath the pointer readable.
        if reading != typing || self.style != style {
            reading = typing
            self.style = style
            paint()
        }
        // On whole pixels, so that it is as sharp as the arrow was.
        let k = window?.backingScaleFactor ?? 2
        edge.position = CGPoint(
            x: ((point.x - style.radius) * k).rounded() / k + style.radius,
            y: ((point.y - style.radius) * k).rounded() / k + style.radius)
        let size = typing ? 1 : 1 + 0.5 * away
        edge.setAffineTransform(CGAffineTransform(scaleX: size, y: size))
    }
}

/// The pet's call. Drawn above the head to leave room for the ears.
final class SpeechBubble: NSView {
    var isDog = false { didSet { if oldValue != isDog { needsDisplay = true } } }
    var word: String { isDog ? "WOOF!" : "MEOW!" }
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
        let base = NSFont.systemFont(ofSize: 19, weight: .black)
        let font =
            NSFont(descriptor: base.fontDescriptor.withDesign(.rounded) ?? base.fontDescriptor, size: 19)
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
        alphaValue = min(1, f.speech * 1.6)
        guard frame != box else { return }
        let resized = frame.size != box.size
        frame = box
        if resized { needsDisplay = true }
    }
}
