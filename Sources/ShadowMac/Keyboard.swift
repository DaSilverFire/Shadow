import AppKit
import ShadowCore

/// The little keyboard he gets out when you type. It lies on the floor in front of him,
/// turned the way he is, and the keys under his paws light up as he hits them. Plain
/// vector layers, below him, and only worked out again when he moves.
final class Keyboard: NSView {
    private let whole = CALayer()
    private let edge = CAShapeLayer()
    private let side = CAShapeLayer()
    private let top = CAShapeLayer()
    private let keys = CAShapeLayer()
    private let hit = [CAShapeLayer(), CAShapeLayer()]
    private var made: (yaw: Double, span: Double) = (0, 0)
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    // On the floor before him, in the model's own measure: to his left, and away from him.
    private static let wide = 0.56, near = -0.64, far = -1.13, high = 0.076
    private static let columns = 9, rows = 3

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        func tone(_ r: Double, _ g: Double, _ b: Double, _ a: Double = 1) -> CGColor {
            CGColor(srgbRed: r, green: g, blue: b, alpha: a)
        }
        edge.strokeColor = tone(1, 0.97, 0.90, 0.92)
        edge.lineWidth = 5
        edge.fillColor = tone(1, 0.97, 0.90)
        side.fillColor = tone(0.62, 0.58, 0.55)
        top.fillColor = tone(0.93, 0.90, 0.85)
        top.strokeColor = tone(0.24, 0.21, 0.24)
        side.strokeColor = tone(0.24, 0.21, 0.24)
        keys.fillColor = tone(0.33, 0.30, 0.34)
        for part in [edge, side, top] { part.lineJoin = .round }
        for part in [side, top] { part.lineWidth = 1 }
        for part in [edge, side, top, keys] { whole.addSublayer(part) }
        for part in hit {
            part.fillColor = tone(1, 0.73, 0.25)
            whole.addSublayer(part)
        }
        whole.isHidden = true
        layer?.addSublayer(whole)
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }

    func show(_ p: SCPortrait, at root: CGPoint) {
        whole.isHidden = p.desk <= 0
        guard p.desk > 0 else { return }
        if made.yaw != p.yaw || made.span != p.span { make(p) }
        // It pops up out of nowhere, about its own middle.
        let k = 0.55 + 0.45 * p.desk
        let middle = Self.seen(p, 0, (Self.near + Self.far) / 2, 0)
        whole.position = CGPoint(x: root.x + middle.x * (1 - k), y: root.y + middle.y * (1 - k))
        whole.setAffineTransform(CGAffineTransform(scaleX: k, y: k))
        whole.opacity = Float(min(1, p.desk * 1.4))
        hit[0].isHidden = p.keys.0 < 0.5
        hit[1].isHidden = p.keys.1 < 0.5
    }
    func clear() { whole.isHidden = true }

    /// A point of the model, from his root, as it is seen. Up is up.
    private static func seen(_ p: SCPortrait, _ x: Double, _ y: Double, _ z: Double) -> CGPoint {
        let c = cos(p.yaw), s = sin(p.yaw)
        return CGPoint(
            x: (x * c - y * s) * p.span,
            y: (z * cos(p.elevation) + (x * s + y * c) * sin(p.elevation)) * p.span)
    }
    private func make(_ p: SCPortrait) {
        made = (p.yaw, p.span)
        func sheet(_ x0: Double, _ x1: Double, _ y0: Double, _ y1: Double, _ z: Double, _ corner: Double) -> CGPath {
            // Rounded on the floor, and then seen from above.
            let path = CGMutablePath()
            let turns = [(x1 - corner, y1 - corner, 0.0), (x0 + corner, y1 - corner, 90.0), (x0 + corner, y0 + corner, 180.0), (x1 - corner, y0 + corner, 270.0)]
            for (n, (cx, cy, from)) in turns.enumerated() {
                for i in 0...4 {
                    let a = (from + Double(i) * 22.5) * .pi / 180
                    let q = Self.seen(p, cx + corner * cos(a), cy + corner * sin(a), z)
                    n == 0 && i == 0 ? path.move(to: q) : path.addLine(to: q)
                }
            }
            path.closeSubpath()
            return path
        }
        let w = Self.wide, y0 = Self.far, y1 = Self.near, z = Self.high
        let above = sheet(-w, w, y0, y1, z, 0.09)
        let below = CGMutablePath()
        // What shows of its thickness: the same shape again at every height.
        for i in 0..<4 { below.addPath(sheet(-w, w, y0, y1, z * Double(i) / 4, 0.09)) }
        side.path = below
        top.path = above
        let around = CGMutablePath()
        around.addPath(below)
        around.addPath(above)
        edge.path = around
        let step = (x: 2 * (w - 0.07) / Double(Self.columns), y: (y1 - y0 - 0.12) / Double(Self.rows))
        func key(_ i: Int, _ j: Int) -> CGPath {
            let x = -w + 0.07 + step.x * (Double(i) + 0.5), y = y0 + 0.06 + step.y * (Double(j) + 0.5)
            return sheet(x - step.x * 0.38, x + step.x * 0.38, y - step.y * 0.36, y + step.y * 0.36, z + 0.006, 0.02)
        }
        let all = CGMutablePath()
        for i in 0..<Self.columns { for j in 0..<Self.rows { all.addPath(key(i, j)) } }
        keys.path = all
        for (n, x) in [0.200, -0.200].enumerated() {
            let i = Int((x + w - 0.07) / step.x)
            let path = CGMutablePath()
            for (a, b) in [(i, 1), (i, 0), (i + (n == 0 ? 1 : -1), 1)] { path.addPath(key(a, b)) }
            hit[n].path = path
        }
    }
}
