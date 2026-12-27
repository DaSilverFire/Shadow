import CoreGraphics
import Foundation

/// The thought cloud and small highlights surround a pre-rendered toy.
/// Build only the pieces needed for this dream. Coordinates are y up.
enum DreamInk {
    enum Piece: Hashable {
        case pearl, cloud, glint, droplet, subject, breath
    }

    struct Cut {
        let part: Piece
        let frames: [CGImage]
        var image: CGImage { frames[0] }
        let bounds: CGRect
    }

    private static let pen: UInt32 = 0x302138
    private static let milk: UInt32 = 0xfffdf4

    private struct Paint {
        let g: CGContext
        func ink(_ tone: UInt32, _ a: Double = 1) -> CGColor {
            CGColor(
                srgbRed: Double((tone >> 16) & 255) / 255, green: Double((tone >> 8) & 255) / 255,
                blue: Double(tone & 255) / 255, alpha: a)
        }
        func path(
            _ fill: UInt32?, _ line: UInt32? = nil, _ width: Double = 3,
            _ draw: (CGMutablePath) -> Void
        ) {
            let p = CGMutablePath()
            draw(p)
            if let fill {
                g.setFillColor(ink(fill))
                g.addPath(p)
                g.fillPath()
            }
            if let line {
                g.setStrokeColor(ink(line))
                g.setLineWidth(width)
                g.addPath(p)
                g.strokePath()
            }
        }
        func oval(
            _ x: Double, _ y: Double, _ w: Double, _ h: Double, _ tone: UInt32,
            _ stroke: UInt32? = nil, _ width: Double = 3
        ) {
            path(tone, stroke, width) {
                $0.addEllipse(in: CGRect(x: x - w / 2, y: y - h / 2, width: w, height: h))
            }
        }
        func star(_ x: Double, _ y: Double, _ r: Double, _ color: UInt32) {
            path(color) { p in
                p.move(to: CGPoint(x: x, y: y + r))
                for (a, b) in [(1.0, 0.0), (0.0, -1.0), (-1.0, 0.0), (0.0, 1.0)] {
                    p.addQuadCurve(
                        to: CGPoint(x: x + a * r * 0.8, y: y + b * r), control: CGPoint(x: x, y: y))
                }
            }
        }
    }

    private static func cut(_ part: Piece, _ width: Int, _ height: Int, draw: (Paint) -> Void) -> Cut? {
        let k = 2
        guard
            let g = CGContext(
                data: nil, width: width * k, height: height * k, bitsPerComponent: 8,
                bytesPerRow: width * k * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
        else { return nil }
        g.scaleBy(x: CGFloat(k), y: CGFloat(k))
        g.setLineJoin(.round)
        g.setLineCap(.round)
        draw(Paint(g: g))
        guard let image = g.makeImage() else { return nil }
        return Cut(part: part, frames: [image], bounds: CGRect(x: 0, y: 0, width: width, height: height))
    }

    static func pieces(for kind: DreamKind) -> [Cut] {
        let pearl = cut(.pearl, 24, 24) { p in
            p.oval(12, 12, 19, 19, 0xe9e4f5, pen, 3)
            p.oval(12, 14, 15, 13, milk)
        }
        let cloud = cut(.cloud, 120, 96) { p in
            func shape(_ path: CGMutablePath) {
                path.move(to: CGPoint(x: 25, y: 21))
                path.addCurve(
                    to: CGPoint(x: 18, y: 58), control1: CGPoint(x: -1, y: 20),
                    control2: CGPoint(x: -1, y: 54))
                path.addCurve(
                    to: CGPoint(x: 43, y: 80), control1: CGPoint(x: 16, y: 75),
                    control2: CGPoint(x: 28, y: 84))
                path.addCurve(
                    to: CGPoint(x: 83, y: 78), control1: CGPoint(x: 51, y: 97),
                    control2: CGPoint(x: 76, y: 95))
                path.addCurve(
                    to: CGPoint(x: 104, y: 57), control1: CGPoint(x: 95, y: 81),
                    control2: CGPoint(x: 106, y: 71))
                path.addCurve(
                    to: CGPoint(x: 98, y: 22), control1: CGPoint(x: 123, y: 52),
                    control2: CGPoint(x: 119, y: 25))
                path.addCurve(
                    to: CGPoint(x: 67, y: 13), control1: CGPoint(x: 94, y: 10),
                    control2: CGPoint(x: 79, y: 6))
                path.addCurve(
                    to: CGPoint(x: 25, y: 21), control1: CGPoint(x: 52, y: 1),
                    control2: CGPoint(x: 32, y: 5))
                path.closeSubpath()
            }
            p.path(0xe2def3, pen, 3.4, shape)
            p.g.saveGState()
            let outline = CGMutablePath()
            shape(outline)
            p.g.addPath(outline)
            p.g.clip()
            p.g.translateBy(x: 0, y: 5.5)
            p.g.addPath(outline)
            p.g.clip()
            if let gradient = CGGradient(
                colorsSpace: CGColorSpace(name: CGColorSpace.sRGB),
                colors: [p.ink(0xfff5df), p.ink(0xfffffb), p.ink(0xffffff)] as CFArray,
                locations: [0, 0.56, 1])
            {
                p.g.drawLinearGradient(
                    gradient, start: .zero, end: CGPoint(x: 0, y: 88),
                    options: [.drawsAfterEndLocation])
            }
            p.g.restoreGState()
            p.path(nil, pen, 3.4, shape)
            p.star(19, 48, 4.5, 0xffbc5a)
            p.star(102, 38, 4, 0xf4ad5d)
        }
        let twinkle = cut(.glint, 24, 26) { p in p.star(12, 13, 12, 0xf79537) }
        let drop = cut(.droplet, 22, 36) { p in
            p.path(0x5dc9f5, 0x243453, 2.9) { q in
                q.move(to: CGPoint(x: 10, y: 34))
                q.addCurve(
                    to: CGPoint(x: 2, y: 12), control1: CGPoint(x: 10, y: 24),
                    control2: CGPoint(x: 2, y: 21))
                q.addCurve(
                    to: CGPoint(x: 20, y: 11), control1: CGPoint(x: 2, y: 0),
                    control2: CGPoint(x: 19, y: -1))
                q.addCurve(
                    to: CGPoint(x: 10, y: 34), control1: CGPoint(x: 20, y: 19),
                    control2: CGPoint(x: 11, y: 25))
                q.closeSubpath()
            }
            p.oval(8, 14, 5, 8, 0xf1ffff)
            p.oval(13.5, 8.5, 3.7, 3.4, 0xbef5ff)
        }
        var content: [Cut?] = [pearl, pearl, cloud]
        let frames = DreamTiles.frames(kind)
        guard !frames.isEmpty else { return [] }
        let side: Double
        switch kind {
        case .fish: side = 88
        case .mouse, .disc: side = 84
        case .ball: side = 69
        case .yarn: side = 74
        case .butterfly: side = 80
        case .bone: side = 78
        case .carrot: side = 79
        case .berry: side = 73
        case .bamboo: side = 86
        case .apple: side = 74
        }
        content.append(
            Cut(part: .subject, frames: frames, bounds: CGRect(x: 0, y: 0, width: side, height: side)))
        if kind == .fish {
            content.append(cut(.breath, 12, 12) { p in p.oval(6, 6, 8, 8, 0xd5faff, 0x318bb7, 2.4) })
        }
        content.append(twinkle)
        if kind.food { content.append(drop) }
        return content.compactMap { $0 }
    }
}
