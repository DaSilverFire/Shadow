import AppKit

/// A handle and a temporary tool use different geometry. Both are centered on
/// the original click point, even when the visible artwork is asymmetric.
enum CursorGlyph: Equatable {
    case tip(PointerTheme, link: Bool)
    case arrow(CursorArrow)
    case tool(CursorTool)

    var side: Double {
        switch self {
        case .tip: return 64
        case .arrow: return ArrowInk.side
        case .tool: return 52
        }
    }
    func image(style: DotStyle, scale: Double) -> CGImage {
        switch self {
        case .tip(let theme, let link): return theme.image(link: link, style: style, density: scale)
        case .arrow(let role): return ArrowInk.image(role, style: style, scale: scale)
        case .tool(.link): return LinkInk.image(style, side: side, scale: scale, includeDot: true)
        case .tool(let role): return ToolInk.image(role, style: style, side: side, scale: scale)
        }
    }
}

enum CursorTool: String, CaseIterable {
    case link, grab, grabbing, zoomIn, zoomOut, precise, cell, help, copy, alias, menu, unavailable, busy,
        remove

    init?(resource: String) {
        switch resource.lowercased() {
        case "pointinghand": self = .link
        case "openhand": self = .grab
        case "closedhand": self = .grabbing
        case "zoomin": self = .zoomIn
        case "zoomout": self = .zoomOut
        case "cross": self = .precise
        case "cell": self = .cell
        case "help": self = .help
        case "copy": self = .copy
        case "makealias": self = .alias
        case "contextualmenu": self = .menu
        case "notallowed": self = .unavailable
        case "busybutclickable": self = .busy
        case "poof": self = .remove
        default: return nil
        }
    }
}

/// Leave the whole live dot to PointerDot, including its shape and animation.
/// A standalone sample uses the same circle artwork at the original diameter.
enum LinkInk {
    static func image(_ style: DotStyle, side: Double, scale: Double, includeDot: Bool) -> CGImage {
        ToolInk.image(.link, style: style, side: side, scale: scale, includeDot: includeDot)
    }
}

/// Draw in logical points around the click, positive y down. The rim and
/// keyline follow DotStyle even for inverted ink and bright contrast palettes.
private struct ToolInk {
    let c: CGContext
    let style: DotStyle
    var rim: CGColor { style.rim }
    var ink: CGColor { style.line }
    var gold: CGColor { style.center }

    // The Beacon and Inkwell fills sit very close to their outlines.
    // Borrow the contrasting rim for the inside of the paw or stamp.
    private var detail: CGColor {
        func light(_ color: CGColor) -> CGFloat {
            guard let v = color.components, v.count >= 3 else { return 0 }
            return 0.21 * v[0] + 0.72 * v[1] + 0.07 * v[2]
        }
        let base = light(gold)
        let contrast = abs(light(ink) - base)
        return contrast < 0.24 && abs(light(rim) - base) > contrast ? rim : ink
    }

    static func image(
        _ role: CursorTool, style: DotStyle, side: Double, scale: Double,
        includeDot: Bool = true
    ) -> CGImage {
        let n = Int((side * min(6, max(1, scale))).rounded())
        let density = Double(n) / side
        let page = CGContext(
            data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: n * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        page.translateBy(x: Double(n) / 2, y: Double(n) / 2)
        page.scaleBy(x: density, y: density)
        if role == .link && includeDot {
            let r = style.radius
            if let dot = CursorShape.circle.image(style, pixels: Int(ceil(4 * r * density))) {
                page.interpolationQuality = .high
                page.draw(dot, in: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r))
            }
        }
        let unit = role == .link ? 1 : min(1.12, max(0.92, style.arrows.span / 24))
        page.scaleBy(x: unit, y: -unit)
        page.setLineCap(.round)
        page.setLineJoin(.round)
        ToolInk(c: page, style: style).draw(role)
        return page.makeImage()!
    }

    private func p(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: x, y: y) }
    private func oval(_ x: Double, _ y: Double, _ rx: Double, _ ry: Double) -> CGPath {
        CGPath(ellipseIn: CGRect(x: x - rx, y: y - ry, width: 2 * rx, height: 2 * ry), transform: nil)
    }
    private func disc(_ r: Double) -> CGPath { oval(0, 0, r, r) }
    private func box(_ r: Double, _ corner: Double) -> CGPath {
        CGPath(
            roundedRect: CGRect(x: -r, y: -r, width: r * 2, height: r * 2),
            cornerWidth: corner, cornerHeight: corner, transform: nil)
    }
    private func line(_ a: CGPoint, _ b: CGPoint) -> CGPath {
        let path = CGMutablePath()
        path.addLines(between: [a, b])
        return path
    }
    private func arc(_ radius: Double, _ start: Double, _ end: Double) -> CGPath {
        let path = CGMutablePath()
        path.addArc(center: .zero, radius: radius, startAngle: start, endAngle: end, clockwise: false)
        return path
    }
    private func pen(_ path: CGPath, _ color: CGColor, _ width: Double) {
        c.addPath(path)
        c.setLineWidth(width)
        c.setStrokeColor(color)
        c.strokePath()
    }
    private func fill(_ path: CGPath, _ color: CGColor) {
        c.addPath(path)
        c.setFillColor(color)
        c.fillPath()
    }
    private func stroke(_ path: CGPath, _ width: Double) {
        pen(path, rim, width + 4.45)
        pen(path, ink, width + 2.5)
        pen(path, gold, width)
    }
    private func enamel(_ path: CGPath) {
        pen(path, rim, 5.1)
        pen(path, ink, 2.95)
        fill(path, gold)
        let b = path.boundingBoxOfPath
        c.saveGState()
        c.addPath(path)
        c.clip()
        let inks = [rim.copy(alpha: 0.43)!, gold.copy(alpha: 0)!, ink.copy(alpha: 0)!, ink.copy(alpha: 0.23)!]
        let surface = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: inks as CFArray, locations: [0, 0.34, 0.63, 1])!
        c.drawLinearGradient(
            surface, start: p(b.midX - b.width * 0.22, b.minY), end: p(b.midX + b.width * 0.18, b.maxY),
            options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
        c.restoreGState()
    }
    private func gleam(_ radius: Double) {
        pen(arc(radius, 3.53, 4.16), rim, 1.04)
    }
    private func star(_ x: Double, _ y: Double, _ r: Double) -> CGPath {
        let path = CGMutablePath()
        path.move(to: p(x, y - r))
        path.addQuadCurve(to: p(x + r, y), control: p(x + r * 0.18, y - r * 0.18))
        path.addQuadCurve(to: p(x, y + r), control: p(x + r * 0.18, y + r * 0.18))
        path.addQuadCurve(to: p(x - r, y), control: p(x - r * 0.18, y + r * 0.18))
        path.addQuadCurve(to: p(x, y - r), control: p(x - r * 0.18, y - r * 0.18))
        path.closeSubpath()
        return path
    }
    private func draw(_ role: CursorTool) {
        switch role {
        case .link:
            let r = style.radius + 4.25
            stroke(arc(r, 2.50, 3.78), 1.75)
            stroke(arc(r, -0.40, 0.64), 1.75)
            pen(arc(r, 3.25, 3.60), rim, 0.84)
            let glint = star(r * 0.88, -r * 0.88 - 1.6, 2.0)
            pen(glint, rim, 3.15)
            pen(glint, ink, 1.8)
            fill(glint, gold)
        case .grab: openPaw()
        case .grabbing: curledPaw()
        case .zoomIn, .zoomOut:
            stroke(line(p(5.3, 5.3), p(11, 11)), 4.0)
            pen(line(p(8.8, 9.7), p(10.5, 11.4)), ink.copy(alpha: 0.34)!, 1.0)
            enamel(disc(8))
            fill(disc(5.6), ink)
            fill(disc(4.65), rim)
            gleam(6.8)
            pen(line(p(-2.8, 0), p(2.8, 0)), ink, 1.75)
            if role == .zoomIn { pen(line(p(0, -2.8), p(0, 2.8)), ink, 1.75) }
        case .precise:
            let ticks = CGMutablePath()
            for a in [-1.0, 1.0] {
                ticks.addLines(between: [p(a * 6.1, 0), p(a * 10.6, 0)])
                ticks.addLines(between: [p(0, a * 6.1), p(0, a * 10.6)])
            }
            stroke(ticks, 1.55)
            enamel(disc(1.85))
            fill(oval(-0.67, -0.7, 0.63, 0.55), rim)
        case .cell:
            let cross = CGMutablePath()
            cross.addLines(between: [
                p(-3, -9.5), p(3, -9.5), p(3, -3), p(9.5, -3), p(9.5, 3), p(3, 3),
                p(3, 9.5), p(-3, 9.5), p(-3, 3), p(-9.5, 3), p(-9.5, -3), p(-3, -3),
            ])
            cross.closeSubpath()
            enamel(cross)
            pen(box(1.9, 0.65), detail, 1.18)
            pen(line(p(-1.5, -8.1), p(0.7, -8.1)), rim, 1.1)
        case .busy:
            stroke(arc(8.35, -1.27, 3.04), 2.6)
            pen(arc(8.35, 0.14, 0.70), rim, 1.0)
            let head = star(-6.9, -5.6, 3.1)
            pen(head, rim, 3.7)
            pen(head, ink, 2.1)
            fill(head, gold)
            enamel(disc(2.8))
            gleam(1.55)
        case .unavailable:
            let ban = CGMutablePath()
            ban.addEllipse(in: CGRect(x: -8.45, y: -8.45, width: 16.9, height: 16.9))
            ban.move(to: p(-5.98, -5.98))
            ban.addLine(to: p(5.98, 5.98))
            stroke(ban, 2.65)
            pen(arc(8.45, 3.86, 4.48), rim, 1)
        case .help, .copy, .alias, .menu, .remove:
            badge(role)
        }
    }

    // Four toes open toward the viewer, then curl inward for dragging.
    private func openPaw() {
        c.rotate(by: -0.12)
        let paw = CGMutablePath()
        paw.move(to: p(0, -8))
        paw.addCurve(to: p(6, -6.35), control1: p(2, -13.4), control2: p(6.9, -11.5))
        paw.addCurve(to: p(10.35, 0.1), control1: p(10.6, -9.5), control2: p(13.3, -4))
        paw.addCurve(to: p(0, 10), control1: p(8.8, 2.3), control2: p(9.25, 10.3))
        paw.addCurve(to: p(-10.35, 0.1), control1: p(-9.25, 10.3), control2: p(-8.8, 2.3))
        paw.addCurve(to: p(-6, -6.35), control1: p(-13.3, -4), control2: p(-10.6, -9.5))
        paw.addCurve(to: p(0, -8), control1: p(-6.9, -11.5), control2: p(-2, -13.4))
        paw.closeSubpath()
        enamel(paw)
        for s in [-1.0, 1.0] {
            fill(oval(s * 3, -6.30, 1.85, 2.67), detail)
            c.saveGState()
            c.translateBy(x: s * 8.05, y: -2.84)
            c.rotate(by: s * 0.47)
            fill(oval(0, 0, 1.66, 2.45), detail)
            c.restoreGState()
        }
        let pad = CGMutablePath()
        pad.move(to: p(-5, 3.4))
        pad.addCurve(to: p(0, -2.1), control1: p(-4.2, 1.6), control2: p(-2.6, -2.1))
        pad.addCurve(to: p(5, 3.4), control1: p(2.6, -2.1), control2: p(4.2, 1.6))
        pad.addCurve(to: p(0, 6.5), control1: p(6.6, 7.55), control2: p(3.4, 8.4))
        pad.addCurve(to: p(-5, 3.4), control1: p(-3.4, 8.4), control2: p(-6.6, 7.55))
        fill(pad, detail)
        let shine = detail == rim ? gold : rim
        fill(oval(-3.55, -7.2, 0.72, 0.94), shine)
        fill(oval(-8.65, -3.3, 0.72, 0.88), shine)
        pen(line(p(-2.5, 2.95), p(-1.25, 1.35)), shine, 1.18)
    }
    private func curledPaw() {
        c.rotate(by: -0.12)
        let paw = CGMutablePath()
        paw.move(to: p(0, -6.38))
        paw.addCurve(to: p(5.51, -4.74), control1: p(1.69, -8.64), control2: p(5.03, -8.21))
        paw.addCurve(to: p(9.49, 1.02), control1: p(9.1, -5.94), control2: p(11.67, -2.09))
        paw.addCurve(to: p(0, 9.77), control1: p(8.1, 5.24), control2: p(7.1, 9.8))
        paw.addCurve(to: p(-9.49, 1.02), control1: p(-7.1, 9.8), control2: p(-8.1, 5.24))
        paw.addCurve(to: p(-5.51, -4.74), control1: p(-11.67, -2.09), control2: p(-9.1, -5.94))
        paw.addCurve(to: p(0, -6.38), control1: p(-5.03, -8.21), control2: p(-1.69, -8.64))
        paw.closeSubpath()
        enamel(paw)
        let pad = CGMutablePath()
        pad.move(to: p(-4.8, 3.69))
        pad.addCurve(to: p(0, -1.16), control1: p(-4.1, 1.2), control2: p(-2.35, -1.16))
        pad.addCurve(to: p(4.8, 3.69), control1: p(2.35, -1.16), control2: p(4.1, 1.2))
        pad.addCurve(to: p(0, 6.47), control1: p(6.2, 7.76), control2: p(3.3, 8.08))
        pad.addCurve(to: p(-4.8, 3.69), control1: p(-3.3, 8.08), control2: p(-6.2, 7.76))
        fill(pad, detail)
        for s in [-1.0, 1.0] {
            c.saveGState()
            c.scaleBy(x: s, y: 1)
            let fold = CGMutablePath()
            fold.move(to: p(10.04, -0.46))
            fold.addCurve(to: p(4.32, 1.97), control1: p(9.68, 2.98), control2: p(6.28, 4.70))
            fold.addCurve(to: p(0, -1.3), control1: p(2.15, 3.29), control2: p(0, 1.59))
            fill(fold, gold)
            let lip = CGMutablePath()
            lip.move(to: p(9.68, -0.31))
            lip.addQuadCurve(to: p(4.33, 1.72), control: p(6.78, 2.49))
            lip.addCurve(to: p(0, -1.3), control1: p(3.23, 0.46), control2: p(0.64, 1.45))
            lip.addCurve(to: p(4.32, 1.97), control1: p(0, 1.59), control2: p(2.15, 3.29))
            lip.addCurve(to: p(10.04, -0.46), control1: p(6.28, 4.70), control2: p(9.68, 2.98))
            fill(lip, ink.copy(alpha: 0.145)!)
            pen(fold, detail, 1.33)

            let crease = CGMutablePath()
            crease.move(to: p(3.72, 2.21))
            crease.addCurve(to: p(5.82, -3.75), control1: p(4.99, 1.28), control2: p(5.55, -0.52))
            crease.addQuadCurve(to: p(4.77, 2.52), control: p(6.64, -0.22))
            fill(crease, detail)
            c.restoreGState()
        }
        let center = CGMutablePath()
        center.move(to: p(-0.68,-1.21))
        center.addQuadCurve(to: p(0,-5.34), control: p(-0.72,-4.02))
        center.addQuadCurve(to: p(0.68,-1.21), control: p(0.72,-4.02))
        fill(center, detail)
        pen(line(p(-2.52, 4.8), p(-1.8, 3.84)), detail == rim ? gold : rim, 1.12)
        let glint = CGMutablePath()
        glint.move(to: p(-3.75,-4.21))
        glint.addQuadCurve(to: p(-2.48,-5.8), control:p(-3.49,-5.36))
        pen(glint,rim,1.21)
    }
    private func badge(_ role: CursorTool) {
        let size = min(7, max(4, style.radius))
        enamel(disc(size))
        gleam(size - 1.3)
        let shift = 5 + size * 0.78
        c.translateBy(x: shift, y: shift)
        if role == .copy || role == .menu {
            enamel(box(6.3, 2.7))
            pen(line(p(-4.4, -5.05), p(-2.45, -5.05)), rim, 0.78)
        } else {
            enamel(disc(6.9))
            gleam(5.55)
        }
        let glyph = CGMutablePath()
        switch role {
        case .help:
            glyph.move(to: p(-2.10, -1.99))
            glyph.addCurve(to: p(0, 0.85), control1: p(-0.95, -6.15), control2: p(5.0, -2.55))
            glyph.addLine(to: p(0, 1.16))
            fill(oval(0, 3.6, 1.03, 1.03), detail)
        case .copy:
            glyph.addLines(between: [p(-3.55, 0), p(3.55, 0)])
            glyph.addLines(between: [p(0, -3.55), p(0, 3.55)])
        case .remove:
            glyph.addLines(between: [p(-2.64, -2.64), p(2.64, 2.64)])
            glyph.addLines(between: [p(-2.64, 2.64), p(2.64, -2.64)])
        case .menu:
            for y in [-3.0, 0, 3.0] { glyph.addLines(between: [p(-3.4, y), p(3.4, y)]) }
        case .alias:
            glyph.move(to: p(-3.8, 2.85))
            glyph.addQuadCurve(to: p(0.9, -1.15), control: p(-3.1, -1.15))
            glyph.addLine(to: p(3.6, -1.15))
            glyph.move(to: p(0.95, -3.8))
            glyph.addLine(to: p(3.6, -1.15))
            glyph.addLine(to: p(0.95, 1.65))
        default: break
        }
        pen(glyph, detail, role == .menu ? 1.65 : 1.95)
    }
}
