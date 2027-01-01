import AppKit

/// Geometry and layers share the same local origin at the exact click point.
/// The dot uses the same layered fill in the editor and at the live hotspot.
enum CursorShape: String, CaseIterable, Codable {
    case circle = "Dot"
    case lozenge = "Diamond"
    case block = "Square"
    case star = "Spark"
    case petal = "Bloom"
    case heart = "Heart"
    case paw = "Paw"

    /// A normalized silhouette, y pointing up. No bitmap assets are needed.
    func path(_ radius: Double) -> CGPath {
        let r = radius
        let p = CGMutablePath()
        let box = CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r)
        switch self {
        case .circle: p.addEllipse(in: box)
        case .block: p.addRoundedRect(in: box, cornerWidth: 0.45 * r, cornerHeight: 0.45 * r)
        case .lozenge:
            p.move(to: CGPoint(x: 0, y: r))
            for i in 0..<4 {
                let a = .pi / 2 - Double(i) * Double.pi / 2
                func q(_ x: Double, _ y: Double) -> CGPoint {
                    CGPoint(x: r * (cos(a) * x - sin(a) * y), y: r * (sin(a) * x + cos(a) * y))
                }
                p.addQuadCurve(to: q(0.90, -0.14), control: q(1, -0.04))
                p.addLine(to: q(0.14, -0.90))
                p.addQuadCurve(to: q(0, -1), control: q(0.04, -1))
            }
            p.closeSubpath()
        case .star:
            p.move(to: CGPoint(x: 0, y: r))
            for i in 0..<4 {
                let a = .pi / 2 - Double(i) * Double.pi / 2
                let end = CGPoint(x: r * sin(a), y: -r * cos(a))
                p.addQuadCurve(
                    to: end,
                    control: CGPoint(x: r * 0.32 * (cos(a) + sin(a)), y: r * 0.32 * (sin(a) - cos(a))))
            }
            p.closeSubpath()
        case .petal:
            for i in 0..<6 {
                let angle = Double(i) * Double.pi / 3
                let x = r * 0.57 * cos(angle)
                let y = r * 0.57 * sin(angle)
                p.addEllipse(
                    in: CGRect(x: x - r * 0.43, y: y - r * 0.43, width: r * 0.86, height: r * 0.86))
            }
            p.addEllipse(in: box.insetBy(dx: r * 0.5, dy: r * 0.5))
        case .heart:
            p.move(to: CGPoint(x: 0, y: -0.98 * r))
            p.addCurve(
                to: CGPoint(x: -r, y: 0.32 * r), control1: CGPoint(x: -0.12 * r, y: -0.78 * r),
                control2: CGPoint(x: -r, y: -0.3 * r))
            p.addCurve(
                to: CGPoint(x: 0, y: 0.65 * r), control1: CGPoint(x: -r, y: 0.98 * r),
                control2: CGPoint(x: -0.36 * r, y: 1.16 * r))
            p.addCurve(
                to: CGPoint(x: r, y: 0.32 * r), control1: CGPoint(x: 0.36 * r, y: 1.16 * r),
                control2: CGPoint(x: r, y: 0.98 * r))
            p.addCurve(
                to: CGPoint(x: 0, y: -0.98 * r), control1: CGPoint(x: r, y: -0.3 * r),
                control2: CGPoint(x: 0.12 * r, y: -0.78 * r))
            p.closeSubpath()
        case .paw:
            p.move(to: CGPoint(x: 0, y: 0.27 * r))
            p.addCurve(
                to: CGPoint(x: -0.66 * r, y: -0.56 * r), control1: CGPoint(x: -0.38 * r, y: 0.27 * r),
                control2: CGPoint(x: -0.66 * r, y: -0.26 * r))
            p.addCurve(
                to: CGPoint(x: 0, y: -0.84 * r), control1: CGPoint(x: -0.66 * r, y: -0.99 * r),
                control2: CGPoint(x: -0.28 * r, y: -0.96 * r))
            p.addCurve(
                to: CGPoint(x: 0.66 * r, y: -0.56 * r), control1: CGPoint(x: 0.28 * r, y: -0.96 * r),
                control2: CGPoint(x: 0.66 * r, y: -0.99 * r))
            p.addCurve(
                to: CGPoint(x: 0, y: 0.27 * r), control1: CGPoint(x: 0.66 * r, y: -0.26 * r),
                control2: CGPoint(x: 0.38 * r, y: 0.27 * r))
            p.closeSubpath()
            for s in [-1.0, 1] {
                p.addEllipse(
                    in: CGRect(x: (0.286 * s - 0.205) * r, y: 0.435 * r, width: 0.41 * r, height: 0.544 * r)
                )
                p.addEllipse(
                    in: CGRect(x: (0.78 * s - 0.188) * r, y: 0.04 * r, width: 0.376 * r, height: 0.49 * r))
            }
        }
        return p
    }

    /// One cached high-resolution image per live cursor. Drawing at a
    /// fractional scale still leaves the hotspot at the center of the layer.
    func image(_ style: DotStyle, pixels: Int) -> CGImage? {
        let n = min(1024, max(12, pixels))
        guard
            let c = CGContext(
                data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 4 * n,
                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
        else { return nil }
        let r = Double(n) / 2
        c.translateBy(x: r, y: r)
        c.setAllowsAntialiasing(true)
        c.setShouldAntialias(true)
        c.setLineJoin(.round)
        let ratio = style.innerRadius / style.radius
        func fill(_ shape: CursorShape, _ radius: Double, _ ink: CGColor) {
            c.addPath(shape.path(radius))
            c.setFillColor(ink)
            c.fillPath()
        }
        // The cached enamel is lit once, at style/scale changes. Preserve a
        // solid center, even on the tiniest dot and over a white desktop.
        func lens(_ area: CGPath, _ span: Double, _ x: Double = 0, _ y: Double = 0) {
            c.saveGState()
            defer { c.restoreGState() }
            c.addPath(area)
            c.setFillColor(style.center)
            c.fillPath()
            c.addPath(area)
            c.clip()
            let white = CGColor(srgbRed:1,green:1,blue:1,alpha:1)
            let colors = [white.copy(alpha:0.55)!,white.copy(alpha:0.02)!,
                          style.line.copy(alpha:0)!, style.line.copy(alpha:0.32)!] as CFArray
            let light=CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,
                                 colors:colors,locations:[0,0.46,0.6,1])!
            c.drawLinearGradient(light, start:CGPoint(x:x-span*0.25,y:y+span),
                                end:CGPoint(x:x+span*0.17,y:y-span),options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
            c.translateBy(x:x,y:y)
            c.rotate(by:0.58)
            c.setFillColor(white.copy(alpha:0.92)!)
            c.fillEllipse(in:CGRect(x:-span*0.41,y:span*0.34,width:span*0.70,height:span*0.32))
            c.setFillColor(white.copy(alpha:0.44)!)
            c.fillEllipse(in:CGRect(x:span*0.46,y:-span*0.51,width:span*0.23,height:span*0.20))
        }
        let center = max(0.37,ratio - 0.76*style.lineWidth/style.radius)
        switch self {
        case .paw:
            let outline = r * (0.054 + 0.23 * (1 - ratio))
            let pad = path(r - outline)
            c.addPath(pad)
            c.setStrokeColor(style.rim)
            c.setLineWidth(2 * outline)
            c.strokePath()
            c.addPath(pad)
            c.setStrokeColor(style.line)
            c.setLineWidth(1.27 * outline)
            c.strokePath()
            lens(pad,r*0.56,0,-r*0.25)
        case .petal:
            fill(self,r,style.rim)
            fill(self,r*min(0.9,max(0.68,ratio)),style.line)
            for i in 0..<6 {
                let t=Double(i)*Double.pi/3
                let b=0.224*r
                let x=0.47*r*cos(t), y=0.47*r*sin(t)
                c.setFillColor(style.center)
                c.fillEllipse(in:CGRect(x:x-b,y:y-b,width:2*b,height:2*b))
            }
            fill(.circle,r*0.36,style.line)
            lens(CursorShape.circle.path(r*0.235),r*0.235)
        case .star:
            fill(self,r,style.rim)
            fill(self,r*ratio,style.line)
            lens(path(r*center),r*center*0.48)
        case .lozenge:
            fill(self,r,style.rim)
            fill(self,r*ratio,style.line)
            lens(path(r*center),r*center*0.75)
        case .heart:
            fill(self,r,style.rim)
            fill(self,r*ratio,style.line)
            lens(path(r*center),r*center*0.73,-0.19*r*center,0.18*r*center)
        case .block,.circle:
            fill(self,r,style.rim)
            fill(self,r*ratio,style.line)
            lens(path(r*center),r*center)
        }
        return c.makeImage()
    }
}

struct CursorDetails: Equatable, Codable {
    enum Motion: String, CaseIterable, Codable {
        case still = "Still"
        case pulse = "Pulse"
        case orbit = "Orbit"
        case spin = "Spin"
    }
    enum Trail: String, CaseIterable, Codable {
        case off = "Off"
        case comet = "Comet"
        case sparkle = "Stars"
        case prints = "Tracks"
        case shootingStar = "Shooting star"
    }
    enum Click: String, CaseIterable, Codable {
        case off = "Off"
        case wave = "Ripple"
        case star = "Spark"
        case heart = "Hearts"
    }
    var shape: CursorShape = .circle
    var animation: Motion = .still
    var trail: Trail = .off
    var click: Click = .off
    var animated: Bool { animation != .still || trail != .off || click != .off }
    enum Palette: String, CaseIterable {
        case honey = "Honey"
        case frost = "Frost"
        case matcha = "Matcha"
        case bubble = "Bubblegum"
        case dusk = "Twilight"
        case plum = "Plum"
        case ink = "Ink"
        case bright = "Beacon"
        var colors: (UInt32?, UInt32?, UInt32?) {
            switch self {
            case .honey: return (nil, nil, nil)
            case .frost: return (0xf5fbff, 0x102350, 0x53dfff)
            case .matcha: return (0xfaffec, 0x163935, 0x8aeda2)
            case .bubble: return (0xfff5ea, 0x6a193d, 0xff82ba)
            case .dusk: return (0xffd672, 0x28173b, 0xf4784f)
            case .plum: return (0xede8ff, 0x361849, 0xc799ff)
            case .ink: return (0x100c1e, 0xfffdf6, 0x211c2e)
            case .bright: return (0x111121, 0xe8ff29, 0xffffff)
            }
        }
    }
}
// Keep older builds able to read all the other cursor settings on downgrade.
extension CursorDetails {
    private enum Key: CodingKey { case shape, animation, trail, click, shootingStar }
    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        shape = try c.decode(CursorShape.self, forKey: .shape)
        animation = try c.decode(Motion.self, forKey: .animation)
        trail = try c.decode(Trail.self, forKey: .trail)
        click = try c.decode(Click.self, forKey: .click)
        if trail == .off, try c.decodeIfPresent(Bool.self, forKey: .shootingStar) == true {
            trail = .shootingStar
        }
    }
    func encode(to encoder: Encoder) throws {
        var c = encoder.container(keyedBy: Key.self)
        try c.encode(shape, forKey: .shape)
        try c.encode(animation, forKey: .animation)
        try c.encode(trail == .shootingStar ? .off : trail, forKey: .trail)
        try c.encode(click, forKey: .click)
        if trail == .shootingStar { try c.encode(true, forKey: .shootingStar) }
    }
}
extension DotStyle {
    var details: CursorDetails {
        get { ornaments ?? CursorDetails() }
        set { ornaments = newValue == CursorDetails() ? nil : newValue }
    }
    func shaped(_ shape: CursorShape) -> DotStyle {
        var copy = self
        copy.details.shape = shape
        return copy
    }
    func colored(_ palette: CursorDetails.Palette) -> DotStyle {
        var v = self
        (v.outer, v.outline, v.inner) = palette.colors
        return v
    }
}

/// A bounded set of vector layers. Core Animation runs the fades and accent
/// timing even when the pet's renderer is completely asleep. No event monitor,
/// pointer log, full-screen bitmap or additional display timer is needed.
@MainActor final class CursorAccents {
    let root = CALayer()
    private var tracks: [CAShapeLayer] = []
    private var meteor: ShootingStarTrail?
    private var touches: [CAShapeLayer] = []
    private var tracksIndex = 0, touchIndex = 0
    private let orbit = CALayer()
    private let moon = CAShapeLayer()
    private var prior: CGPoint?
    private var lastStamp = 0.0, lastStep = 0.0
    private var lastStyle: DotStyle?
    private(set) var active = false
    private(set) var madeTracks = 0, madeClicks = 0

    init() {
        root.isHidden = true
        root.zPosition = -1
        root.addSublayer(orbit)
        orbit.addSublayer(moon)
        orbit.isHidden = true
        moon.lineWidth = 0.88
    }
    func stop() {
        if !active { return }
        root.isHidden = true
        for p in tracks + touches { p.removeAllAnimations() }
        meteor?.clear()
        meteor?.layer.removeFromSuperlayer()
        orbit.removeAllAnimations()
        orbit.isHidden = true
        prior = nil
        lastStyle = nil
        active = false
    }
    private func particle(_ click: Bool) -> CAShapeLayer {
        let id = click ? touchIndex : tracksIndex
        if click { touchIndex = (id + 1) % 9 } else { tracksIndex = (id + 1) % 12 }
        if id < (click ? touches.count : tracks.count) { return click ? touches[id] : tracks[id] }
        let part = CAShapeLayer()
        part.opacity = 0
        part.lineJoin = .round
        part.lineCap = .round
        root.addSublayer(part)
        if click { touches.append(part) } else { tracks.append(part) }
        return part
    }
    private func fade(
        _ layer: CAShapeLayer, duration: Double, from: Double, to: Double, opacity: Double,
        drift: CGPoint = .zero
    ) {
        let fade = CABasicAnimation(keyPath: "opacity")
        fade.fromValue = opacity
        fade.toValue = 0
        let shrink = CABasicAnimation(keyPath: "transform.scale")
        shrink.fromValue = from
        shrink.toValue = to
        let group = CAAnimationGroup()
        group.animations = [shrink, fade]
        if drift != .zero {
            let move = CABasicAnimation(keyPath: "position")
            move.fromValue = layer.position
            move.toValue = CGPoint(x: layer.position.x + drift.x, y: layer.position.y + drift.y)
            group.animations?.append(move)
        }
        group.duration = duration
        group.timingFunction = CAMediaTimingFunction(name: .easeOut)
        layer.add(group, forKey: "fade")
    }
    func visit(_ point: CGPoint, style: DotStyle, click: Bool, scale: Double, time: Double) {
        let fx = style.details
        if lastStyle != style {
            stop()
            lastStyle = style
            active = true
            root.isHidden = false
            if fx.trail == .shootingStar {
                for p in tracks { p.removeFromSuperlayer() }
                tracks.removeAll()
                tracksIndex = 0
                let next = meteor ?? ShootingStarTrail()
                root.insertSublayer(next.layer, at: 0)
                meteor = next
            }
            if fx.animation == .orbit || (fx.animation == .spin && fx.shape == .circle) {
                let r = max(1.4, style.radius * 0.28)
                moon.path = CursorShape.circle.path(r)
                moon.position = CGPoint(x: style.radius * 1.66 + 1.2, y: 0)
                moon.fillColor = style.center
                moon.strokeColor = style.line
                moon.contentsScale = scale
                let a = CABasicAnimation(keyPath: "transform.rotation.z")
                a.fromValue = 0
                a.toValue = -Double.pi * 2
                a.duration = fx.animation == .orbit ? 3.7 : 2.2
                a.repeatCount = .infinity
                orbit.isHidden = false
                orbit.add(a, forKey: "moon")
            }
        }
        if !orbit.isHidden { orbit.position = point }
        if click && fx.click != .off {
            madeClicks &+= 1
            let wave = fx.click == .wave
            for i in 0..<(wave ? 1 : 3) {
                let part = particle(true)
                part.position = point
                part.contentsScale = scale
                part.lineWidth = wave ? 1.15 : 0.72
                part.strokeColor = wave ? style.center : style.line
                part.fillColor = wave ? nil : style.center
                if wave {
                    part.path = CursorShape.circle.path(8 + style.radius)
                    fade(part, duration: 0.36, from: 0.5, to: 1.9, opacity: 0.88)
                } else {
                    part.path = (fx.click == .heart ? CursorShape.heart : .star).path(i == 1 ? 5.4 : 3.7)
                    let drift = CGPoint(x: Double(i - 1) * 17, y: i == 1 ? 27 : 13)
                    fade(part, duration: 0.46, from: 0.85, to: 1.31, opacity: 0.94, drift: drift)
                }
            }
        }
        guard fx.trail != .off else { return }
        if fx.trail == .shootingStar {
            if meteor?.update(at: point, now: time, tint: style.center, strength: 1,
                              gap: ShootingStarTrail.clearance(style.radius), autonomous: true) == true {
                madeTracks &+= 1
            }
            return
        }
        guard let before = prior, time >= lastStamp, time - lastStamp < 0.125 else {
            prior = point
            lastStep = time
            lastStamp = time
            return
        }
        lastStamp = time
        let dx = point.x - before.x
        let dy = point.y - before.y
        let distance = hypot(dx, dy)
        let prints = fx.trail == .prints
        let gap: Double = prints ? 21 : fx.trail == .sparkle ? 11 : 5.5
        if distance > 135 {
            prior = point
            lastStep = time
            return
        }
        guard distance >= gap, time - lastStep >= (prints ? 0.037 : 0.015) else { return }
        let part = particle(false)
        let side = madeTracks % 2 == 0 ? 1.0 : -1.0
        madeTracks &+= 1
        let lateral = prints ? 3.25 * side : fx.trail == .sparkle ? 2 * side : 0
        let radius = max(2.2, min(5.3, style.radius * 0.72))
        part.contentsScale = scale
        part.fillColor = style.center
        part.strokeColor = style.line
        part.lineWidth = prints ? 0.28 : 0.44
        part.position = CGPoint(
            x: before.x - lateral * dy / distance, y: before.y + lateral * dx / distance)
        part.setAffineTransform(
            prints ? CGAffineTransform(rotationAngle: atan2(dy, dx) - .pi / 2) : .identity)
        if fx.trail == .comet {
            let length = min(distance, 25)
            let path = CGMutablePath()
            path.move(to: .zero)
            path.addLine(to: CGPoint(x: dx * length / distance, y: dy * length / distance))
            part.strokeColor = style.center
            part.lineWidth = radius * 1.16
            part.path = path
        } else {
            part.path = (prints ? CursorShape.paw : .star).path(radius * (prints ? 1.44 : 1))
        }
        fade(
            part, duration: prints ? 0.47 : fx.trail == .comet ? 0.17 : 0.34, from: 1,
            to: prints ? 0.67 : 0.32,
            opacity: prints ? 0.66 : 0.58)
        lastStep = time
        prior = point
    }
}
