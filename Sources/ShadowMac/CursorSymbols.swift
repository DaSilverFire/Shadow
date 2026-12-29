import AppKit

/// A handle and a temporary tool use different geometry. Both are centered on
/// the original click point, even when the visible artwork is asymmetric.
enum CursorGlyph: Equatable {
    case tip(PointerTheme, link:Bool)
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
        case .tip(let theme,let link): return theme.image(link:link,style:style,density:scale)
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

/// The live control draws only the brackets. Its dot remains the very same
/// layer with the same colors, scale and hotspot on either side of the link.
enum LinkInk {
    static func image(_ style: DotStyle, side: Double, scale: Double, includeDot: Bool) -> CGImage {
        let n = Int((side * min(6, max(1, scale))).rounded())
        let density = Double(n) / side
        let page = CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: n*4,
                             space: CGColorSpace(name:CGColorSpace.sRGB)!,
                             bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        page.translateBy(x: Double(n)/2, y: Double(n)/2)
        page.scaleBy(x: density, y: density)
        if includeDot {
            for (r,ink) in [(style.radius,style.rim), (style.innerRadius,style.line),
                            (style.innerRadius-style.lineWidth,style.center)] {
                page.setFillColor(ink)
                page.fillEllipse(in:CGRect(x:-r,y:-r,width:2*r,height:2*r))
            }
        }
        let gap = style.radius + 3.25
        let arc = Double.pi * 25 / 180
        page.setLineCap(.round)
        for (w,color) in [(3.45,style.rim),(2.31,style.line),(1.11,style.center)] {
            page.setLineWidth(w)
            page.setStrokeColor(color)
            for mid in [0.0,Double.pi] {
                page.addArc(center:.zero,radius:gap,startAngle:mid-arc,endAngle:mid+arc,clockwise:false)
                page.strokePath()
            }
        }
        return page.makeImage()!
    }
}

/// Original, small vector drawings. Only the dot preferences provide colors.
private struct ToolInk {
    let c: CGContext
    let style: DotStyle

    static func image(_ role: CursorTool, style: DotStyle, side: Double, scale: Double) -> CGImage {
        let n = Int((side * min(6, max(1, scale))).rounded())
        let density = Double(n) / side
        let paper = CGContext(
            data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: n * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        paper.translateBy(x: Double(n) * 0.5, y: Double(n) * 0.5)
        let size = density * min(1.12, max(0.92, style.arrows.span / 24))
        paper.scaleBy(x: size, y: -size)
        paper.setLineCap(.round)
        paper.setLineJoin(.round)
        ToolInk(c: paper, style: style).draw(role)
        return paper.makeImage()!
    }

    private func pen(_ path: CGPath, _ color: CGColor, _ width: Double) {
        c.addPath(path)
        c.setLineWidth(width)
        c.setStrokeColor(color)
        c.strokePath()
    }
    private func solid(_ path: CGPath, _ color: CGColor) {
        c.addPath(path)
        c.setFillColor(color)
        c.fillPath()
    }
    private func outline(_ path: CGPath, width: Double = 1.7) {
        pen(path, style.rim, width + 3.4)
        pen(path, style.line, width + 1.6)
        pen(path, style.center, width)
    }
    private func disk(_ radius: Double) -> CGPath {
        CGPath(
            ellipseIn: CGRect(x: -radius, y: -radius, width: radius * 2, height: radius * 2), transform: nil
        )
    }
    private func token(_ path: CGPath) {
        pen(path, style.rim, 3.8)
        pen(path, style.line, 2.0)
        solid(path, style.center)
    }
    private func lines(_ segments: [[CGPoint]]) -> CGPath {
        let path = CGMutablePath()
        for run in segments { path.addLines(between: run) }
        return path
    }
    private func p(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: x, y: y) }

    private func draw(_ role: CursorTool) {
        switch role {
        case .zoomIn, .zoomOut:
            outline(lines([[p(4.8, 4.8), p(10.6, 10.6)]]), width: 2.6)
            token(disk(6.8))
            let sign = CGMutablePath()
            sign.addLines(between: [p(-3.4, 0), p(3.4, 0)])
            if role == .zoomIn { sign.addLines(between: [p(0, -3.4), p(0, 3.4)]) }
            pen(sign, style.line, 1.75)
        case .link: break // LinkInk keeps the dot at its native size.
        case .grab, .grabbing:
            hand(role)
        case .precise, .cell:
            let ticks = CGMutablePath()
            for sign in [-1.0, 1.0] {
                ticks.addLines(between: [p(sign * 4.9, 0), p(sign * 9.1, 0)])
                ticks.addLines(between: [p(0, sign * 4.9), p(0, sign * 9.1)])
            }
            outline(ticks, width: 1.35)
            if role == .cell {
                token(CGPath(rect: CGRect(x: -2.1, y: -2.1, width: 4.2, height: 4.2), transform: nil))
            } else {
                token(disk(1.45))
            }
        case .unavailable:
            outline(disk(7.25), width: 2.1)
            outline(lines([[p(-4.7, -4.7), p(4.7, 4.7)]]), width: 1.7)
        case .busy:
            let arc = CGMutablePath()
            arc.addArc(center: .zero, radius: 8, startAngle: -1.20, endAngle: 3.72, clockwise: false)
            outline(arc, width: 2)
            token(disk(2.1))
        case .help, .copy, .alias, .menu, .remove:
            let size = min(7, style.radius)
            token(disk(size))
            let offset = 4 + size * 0.85
            c.translateBy(x: offset, y: offset)
            token(disk(5.6))
            let path = CGMutablePath()
            switch role {
            case .copy:
                path.addLines(between: [p(-2.9, 0), p(2.9, 0)])
                path.addLines(between: [p(0, -2.9), p(0, 2.9)])
            case .remove:
                path.addLines(between: [p(-2, -2), p(2, 2)])
                path.addLines(between: [p(2, -2), p(-2, 2)])
            case .menu:
                for y in [-2.3, 0, 2.3] { path.addLines(between: [p(-2.8, y), p(2.8, y)]) }
            case .help:
                path.move(to: p(-1.9, -2.0))
                path.addCurve(to: p(0.45, 0.25), control1: p(-1.4, -4.45), control2: p(4.6, -2.9))
                path.addQuadCurve(to: p(0, 1.1), control: p(0, 0.4))
                path.addLines(between: [p(0, 3.15), p(0, 3.2)])
            case .alias:
                path.move(to: p(-2.9, 2.5))
                path.addQuadCurve(to: p(2.5, -1.8), control: p(-2.6, -1.8))
                path.addLines(between: [p(0.25, -3.25), p(2.7, -1.9), p(1, 0.45)])
            default: break
            }
            pen(path, style.line, 1.55)
        }
    }

    /// Open hand and closed dragging hand remain separate tool cursors.
    private func hand(_ role: CursorTool) {
        let palm = CGMutablePath()
        let detail = CGMutablePath()
        if role == .grab {
            palm.move(to: p(-5.6, 0))
            palm.addLine(to: p(-7.25, -6.25))
            palm.addCurve(to: p(-4.48, -7.1), control1: p(-7.85, -8.6), control2: p(-5.2, -9.0))
            palm.addLine(to: p(-2.6, -2.05))
            palm.addLine(to: p(-3.2, -9.05))
            palm.addCurve(to: p(-0.2, -9.2), control1: p(-3.35, -11.25), control2: p(-0.4, -11.8))
            palm.addLine(to: p(0.4, -2.45))
            palm.addLine(to: p(1.3, -8.6))
            palm.addCurve(to: p(4.28, -8.3), control1: p(1.5, -10.8), control2: p(4.47, -10.4))
            palm.addLine(to: p(3.86, -1.63))
            palm.addLine(to: p(5.85, -6.15))
            palm.addCurve(to: p(8.45, -5.2), control1: p(6.8, -8.0), control2: p(9, -6.8))
            palm.addLine(to: p(6.85, 1.25))
            palm.addCurve(to: p(4.7, 7.7), control1: p(6.62, 4.25), control2: p(6, 6.4))
            palm.addLine(to: p(4.7, 9))
            palm.addLine(to: p(-2.9, 9))
            palm.addLine(to: p(-2.9, 7.55))
            palm.addQuadCurve(to: p(-10, 0.6), control: p(-6.6, 5.2))
            palm.addCurve(to: p(-7.7, -1.4), control1: p(-11.45, -1.5), control2: p(-9.35, -3.3))
            palm.addLine(to: p(-5.25, 0.9))
            detail.move(to: p(-4, 0.5))
            detail.addQuadCurve(to: p(-1.8, 3.35), control: p(-1.6, 1.25))
        } else {
            palm.move(to: p(-6.5, -2.55))
            palm.addLine(to: p(-6.5, -4.7))
            palm.addCurve(to: p(-3.05, -5.1), control1: p(-6.55, -7.1), control2: p(-3.35, -7.1))
            palm.addCurve(to: p(0.8, -5.6), control1: p(-2.7, -7.85), control2: p(0.65, -7.7))
            palm.addCurve(to: p(4.25, -4.65), control1: p(2.4, -7.15), control2: p(4.2, -6.05))
            palm.addCurve(to: p(7.3, -3.1), control1: p(5.55, -5.4), control2: p(7.3, -4.95))
            palm.addCurve(to: p(4.35, 5.6), control1: p(7.45, 0.55), control2: p(6.7, 3.35))
            palm.addLine(to: p(4.35, 7))
            palm.addLine(to: p(-3.95, 7))
            palm.addLine(to: p(-3.95, 5.8))
            palm.addCurve(to: p(-8.55, -0.33), control1: p(-6.1, 4.25), control2: p(-8.55, 2.7))
            palm.addQuadCurve(to: p(-6.5, -2.55), control: p(-8.9, -2.75))
            detail.move(to: p(-6.45, -2.55))
            detail.addLine(to: p(-1.72, -2.0))
            detail.addCurve(to: p(-4, 1.3), control1: p(1.25, -1.35), control2: p(-0.4, 1.65))
            for x in [-3.05, 0.8, 4.25] {
                detail.addLines(between: [p(x, x < 3 ? -5.25 : -4.6), p(x, -2.55)])
            }
        }
        palm.closeSubpath()
        token(palm)
        pen(detail, style.line, 1.12)
    }
}
