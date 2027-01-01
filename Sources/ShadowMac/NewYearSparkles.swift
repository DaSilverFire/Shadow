import AppKit
import ShadowCore

/// Only the explicit menu request can decorate a jump. The animation
/// engine owns the clock, including speed changes and input interruptions.
enum NewYearSparkles {
    case off, waiting, playing
    static let jump = Int32(SCTrickStarJump.rawValue)

    mutating func advance(picked: Int32?, previous: Int32, playing: Int32, allowed: Bool) {
        if self == .waiting {
            guard picked == Self.jump else { self = .off; return }
            if previous == 0 && playing == Self.jump { self = .playing }
        }
        if self == .playing && (!allowed || playing != Self.jump) { self = .off }
    }

    func phase(_ engine: OpaquePointer) -> Double? {
        guard self == .playing else { return nil }
        // This read-only cursor reports the exact normalized pose phase.
        // It does not enqueue a sound or consume the soundboard's events.
        var pose = SCTrickSound()
        _ = sc_sound_trick(engine, &pose)
        return pose.kind == Self.jump ? pose.phase : nil
    }
}

/// Two small comets rise while the pet crouches, burst just before the
/// apex and scatter ribbons that tumble down as the paws touch ground.
final class JumpSparks: NSView {
    private var shapes = [CAShapeLayer]()
    private var origin: CGPoint?
    private static let palette: [CGColor] = [0xFFCF60, 0xFF769E, 0x42E3D3, 0xFFF6CA].map(LivingInk.color)
    private static let ribbon = CGPath(roundedRect: CGRect(x: -1, y: -0.28, width: 2, height: 0.56),
                                       cornerWidth: 0.22, cornerHeight: 0.22, transform: nil)
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        setAccessibilityElement(false)
        autoresizingMask = [.width, .height]
    }
    required init?(coder: NSCoder) { return nil }
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    func clear() {
        guard origin != nil else { return }
        origin = nil
        isHidden = true
    }

    func show(phase: Double, head: CGPoint, tile: Double) {
        guard (0..<1).contains(phase), tile.isFinite, tile > 0 else { clear(); return }
        if origin == nil { origin = head }
        guard let origin else { return }
        let unit = max(44, min(132, tile / 1.54))
        var used = 0
        func mark(_ point: CGPoint, _ radius: Double, _ angle: Double, _ alpha: Double,
                  _ color: Int, _ path: CGPath, _ fold: Double = 1) {
            guard alpha > 0.01, bounds.contains(point) else { return }
            if used == shapes.count {
                let shape = CAShapeLayer()
                shape.bounds = CGRect(x: -1.2, y: -1.2, width: 2.4, height: 2.4)
                shape.shadowColor = CGColor(gray: 0, alpha: 1)
                shape.shadowRadius = 0.19
                shape.shadowOffset = CGSize(width: 0, height: -0.1)
                shape.shadowOpacity = 0.31
                layer?.addSublayer(shape)
                shapes.append(shape)
            }
            let shape = shapes[used]
            used += 1
            shape.isHidden = false
            shape.position = point
            shape.fillColor = Self.palette[color]
            shape.path = path
            shape.shadowPath = path
            shape.opacity = Float(min(1, alpha))
            shape.setAffineTransform(CGAffineTransform(rotationAngle: angle).scaledBy(x: radius, y: radius * fold))
        }
        let star = LivingInk.symbol(1)
        for sign in [-1.0, 1.0] {
            let tint = sign < 0 ? 1 : 2
            let burst = sign < 0 ? 0.382 : 0.431
            let x = origin.x + sign * unit * 0.52
            let y = origin.y + unit * (sign < 0 ? 0.39 : 0.32)
            let t = (phase - burst) / 0.525
            if t < 0 {
                // A tapering trail of embers follows each curving rocket.
                for i in (0...5).reversed() {
                    let u = 1 + (phase - burst - Double(i) * 0.016) / 0.234
                    if u <= 0 { continue }
                    let w = 1 - u
                    let at = CGPoint(x: x - sign * unit * 0.23 * w, y: y - unit * 0.59 * w * w)
                    mark(at, max(1, unit * (i == 0 ? 0.054 : 0.022) / (1 + Double(i) * 0.25)),
                         sign * u * 2, min(1, 5 * u) * (1 - 0.15 * Double(i)), i == 0 ? 3 : tint,
                         i == 0 ? star : LivingInk.symbol(0))
                }
            } else if t < 1 {
                let spread = 1 - pow(1 - t, 4)
                let fade = min(1, (1 - t) * 3)
                mark(CGPoint(x: x, y: y), unit * (0.06 + 0.10 * sin(min(t * 8, .pi))),
                     -sign * t, 1 - 3.1 * t, 3, star)
                for i in 0..<14 {
                    let a = (Double(i) + sign * 0.33) * .pi / 7
                    let r = (i.isMultiple(of: 2) ? 0.305 : 0.19) * unit * spread
                    let drift = sin(t * 8 + 3 * a) * unit * 0.036 * t
                    let at = CGPoint(x: x + cos(a) * r + drift,
                                     y: y + sin(a) * r - (0.42 + 0.13 * sin(6 * a)) * t * t * unit)
                    let strip = i.isMultiple(of: 2)
                    let angle = strip ? a + sign * 7 * t * t : 0.32 * sin(a + t * 9)
                    let size = max(1.9, unit * (strip ? 0.044 : 0.036))
                    mark(at, size, angle, fade * min(1, t * 15), i % 3 == 0 ? 0 : strip ? tint : 3,
                         strip ? Self.ribbon : star, strip ? 0.35 + 0.65 * abs(cos(t * 11 + a)) : 1)
                }
            }
        }
        for i in used..<shapes.count { shapes[i].isHidden = true }
        isHidden = used == 0
    }
}
