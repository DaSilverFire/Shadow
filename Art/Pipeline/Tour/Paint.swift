import AppKit
import CoreText
import ShadowCore

@testable import ShadowMac

typealias Hex = UInt32
let milk: Hex = 0xfff8e9
let ink: Hex = 0x251d2c
let gold: Hex = 0xffd65e
let coral: Hex = 0xff826c
let lilac: Hex = 0xb7b0f5
let sea: Hex = 0x85dbca

func clamp(_ x: Double) -> Double { min(1, max(0, x)) }
func ease(_ t: Double, _ a: Double, _ b: Double) -> Double {
    let x = clamp((t - a) / (b - a))
    return x * x * (3 - 2 * x)
}
func fade(_ t: Double, _ a: Double, _ b: Double) -> Double { 1 - ease(t, a, b) }
func kick(_ t: Double, _ a: Double, _ b: Double, _ c: Double) -> Double { ease(t, a, b) * fade(t, b, c) }
func pop(_ t: Double, _ a: Double, _ b: Double) -> Double {
    let x = clamp((t - a) / (b - a)) - 1
    return 1 + 2.4 * x * x * x + 1.4 * x * x
}
func mix(_ a: Double, _ b: Double, _ t: Double) -> Double { a + (b - a) * t }
func move(_ a: CGPoint, _ b: CGPoint, _ t: Double, arc: Double = 0) -> CGPoint {
    CGPoint(x: mix(a.x, b.x, t), y: mix(a.y, b.y, t) - 4 * arc * t * (1 - t))
}
func color(_ hex: Hex, _ opacity: Double = 1) -> CGColor {
    CGColor(
        srgbRed: Double(hex >> 16) / 255, green: Double((hex >> 8) & 255) / 255,
        blue: Double(hex & 255) / 255, alpha: clamp(opacity))
}
func tint(_ a: Hex, _ b: Hex, _ t: Double) -> Hex {
    func part(_ k: Int) -> Hex {
        Hex(mix(Double((a >> k) & 255), Double((b >> k) & 255), clamp(t)).rounded()) << k
    }
    return part(16) | part(8) | part(0)
}
func point(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: x, y: y) }

/// All art direction uses 1920 × 1080 page coordinates, measured from top left.
@MainActor final class Board {
    let c: CGContext
    let width: Int, height: Int
    let full = CGRect(x: 0, y: 0, width: 1920, height: 1080)
    static let srgb = CGColorSpace(name: CGColorSpace.sRGB)!
    init(_ w: Int = 1920, _ h: Int = 1080) {
        width = w
        height = h
        c = CGContext(
            data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: Self.srgb,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.scaleBy(x: Double(w) / 1920, y: Double(h) / 1080)
        c.translateBy(x: 0, y: 1080)
        c.scaleBy(x: 1, y: -1)
        c.interpolationQuality = .high
        c.setLineCap(.round)
        c.setLineJoin(.round)
    }
    func layer(_ alpha: Double = 1, _ body: () -> Void) {
        if alpha <= 0.0001 { return }
        c.saveGState()
        c.setAlpha(clamp(alpha))
        body()
        c.restoreGState()
    }
    func image(_ img: CGImage, _ box: CGRect) {
        c.saveGState()
        c.translateBy(x: box.minX, y: box.maxY)
        c.scaleBy(x: box.width / Double(img.width), y: -box.height / Double(img.height))
        c.draw(img, in: CGRect(x: 0, y: 0, width: img.width, height: img.height))
        c.restoreGState()
    }
    func fill(_ hex: Hex, _ opacity: Double = 1) {
        c.setFillColor(color(hex, opacity))
        c.fill(full)
    }
    func gradient(_ a: Hex, _ b: Hex, _ origin: CGPoint = point(0, 0), _ end: CGPoint = point(1920, 1080)) {
        let g = CGGradient(
            colorsSpace: Self.srgb, colors: [color(a), color(b)] as CFArray, locations: nil)!
        c.drawLinearGradient(
            g, start: origin, end: end, options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
    }
    func path(_ rect: CGRect, _ r: Double) -> CGPath {
        CGPath(roundedRect: rect, cornerWidth: r, cornerHeight: r, transform: nil)
    }
    func box(_ rect: CGRect, _ r: Double, _ hex: Hex, _ alpha: Double = 1) {
        c.addPath(path(rect, r))
        c.setFillColor(color(hex, alpha))
        c.fillPath()
    }
    func disc(_ x: Double, _ y: Double, _ r: Double, _ hex: Hex, _ alpha: Double = 1) {
        guard r > 0 else { return }
        c.setFillColor(color(hex, alpha))
        c.fillEllipse(in: CGRect(x: x - r, y: y - r, width: r * 2, height: r * 2))
    }
    func ring(_ x: Double, _ y: Double, _ r: Double, _ thick: Double, _ hex: Hex, _ alpha: Double = 1) {
        c.setStrokeColor(color(hex, alpha))
        c.setLineWidth(thick)
        c.strokeEllipse(in: CGRect(x: x - r, y: y - r, width: r * 2, height: r * 2))
    }
    func line(_ points: [CGPoint], _ width: Double, _ hue: Hex, _ alpha: Double = 1) {
        guard let first = points.first else { return }
        c.setStrokeColor(color(hue, alpha))
        c.setLineWidth(width)
        c.move(to: first)
        for v in points.dropFirst() { c.addLine(to: v) }
        c.strokePath()
    }
    func shine(_ x: Double, _ y: Double, _ r: Double, _ hue: Hex, _ spin: Double = 0) {
        guard r > 0 else { return }
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.rotate(by: spin)
        c.move(to: point(0, -r))
        for _ in 0..<4 {
            c.addCurve(
                to: point(r, 0), control1: point(0.13 * r, -0.29 * r), control2: point(0.27 * r, -0.13 * r))
            c.rotate(by: .pi / 2)
        }
        c.setFillColor(color(hue))
        c.fillPath()
        c.restoreGState()
    }
    func label(
        _ text: String, _ x: Double, _ y: Double, _ size: Double, _ hue: Hex = ink,
        weight: NSFont.Weight = .bold, center: Bool = false, maxWidth: Double = 2000, track: Double? = nil
    ) {
        let face = NSFont.systemFont(ofSize: size, weight: weight)
        let font =
            face.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: size) } ?? face
        let attributes: [NSAttributedString.Key: Any] = [
            .font: font, .foregroundColor: NSColor(cgColor: color(hue))!,
            .kern: track ?? (size >= 60 ? -size * 0.027 : -size * 0.011),
        ]
        let line = CTLineCreateWithAttributedString(
            NSAttributedString(string: text, attributes: attributes))
        let width = CTLineGetTypographicBounds(line, nil, nil, nil)
        let scale = min(1, maxWidth / max(1, width))
        c.saveGState()
        c.textMatrix = .identity
        c.translateBy(x: x - (center ? width * scale / 2 : 0), y: y)
        c.scaleBy(x: scale, y: -scale)
        c.textPosition = .zero
        CTLineDraw(line, c)
        c.restoreGState()
    }
    func heading(
        _ parts: [String], sub: [String], x: Double, y: Double, t: Double,
        dark: Bool = false, size: Double = 90, max: Double = 590
    ) {
        for (i, s) in parts.enumerated() {
            let v = Double(i)
            let w = ease(t, 0.04 + v * 0.072, 0.37 + v * 0.072)
            layer(w) {
                label(
                    s, x, y + size * 1.02 * v + 35 * (1 - w), size, dark ? milk : ink, weight: .heavy,
                    maxWidth: max)
            }
        }
        let base = y + Double(parts.count - 1) * size * 1.02 + 72
        let w = ease(t, 0.27, 0.61)
        layer(w) {
            for (i, s) in sub.enumerated() {
                label(
                    s, x + 3, base + Double(i) * 51 + 22 * (1 - w), 39, dark ? 0xdcd4f7 : 0x514257,
                    weight: .medium, maxWidth: max)
            }
        }
    }
    func cursor(_ p: CGPoint, _ r: Double = 13, _ tap: Double = 0, _ hue: Hex = gold) {
        let size = r * (1 - 0.23 * tap)
        if tap > 0.002 { ring(p.x, p.y, 1.13 * r + 1.65 * r * (1 - tap), r * 0.21, ink, tap * 0.62) }
        disc(p.x, p.y + 1, size * 1.35, ink, 0.20)
        disc(p.x, p.y, size * 1.27, milk)
        disc(p.x, p.y, size * 1.07, ink)
        disc(p.x, p.y, size * 0.71, hue)
    }
    func buffer() -> Data {
        Data(bytesNoCopy: c.data!, count: c.bytesPerRow * c.height, deallocator: .none)
    }
    func save(_ url: URL) throws { try FilmPage.write(c.makeImage()!, url) }
}

@MainActor final class Plate {
    let art: CGImage
    let fields: [String: CGRect]
    let width: Double, height: Double
    let id: String
    init(_ path: URL, _ name: String) throws {
        id = name
        let url = path.appendingPathComponent(name + ".png")
        guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
            let picture = CGImageSourceCreateImageAtIndex(source, 0, nil)
        else {
            throw CocoaError(.fileReadCorruptFile)
        }
        art = picture
        width = Double(picture.width) / 2
        height = Double(picture.height) / 2
        fields = try JSONDecoder().decode(
            [String: CGRect].self, from: Data(contentsOf: path.appendingPathComponent(name + ".json")))
    }
    func at(_ label: String) -> CGPoint {
        guard let box = fields[label] else { fatalError("No \(label) on \(id)") }
        return point(box.midX, box.midY)
    }
    func window(on b: Board, center: CGPoint, wide: Double, _ body: () -> Void) {
        let scale = wide / width
        b.c.saveGState()
        b.c.translateBy(x: center.x - width * scale / 2, y: center.y - height * scale / 2)
        b.c.scaleBy(x: scale, y: scale)
        let rect = CGRect(x: 0, y: 0, width: width, height: height)
        b.c.saveGState()
        b.c.setShadow(offset: CGSize(width: 0, height: -18), blur: 42, color: color(0x19122d, 0.23))
        b.box(rect, 24, 0xffffff)
        b.c.restoreGState()
        b.c.addPath(b.path(rect, 24))
        b.c.clip()
        b.image(art, rect)
        body()
        if height < 580 {
            for (i, hue) in [0xff6157, 0xffbd32, 0x28c940].enumerated() {
                b.disc(20 + Double(i) * 20, 28, 6.3, UInt32(hue))
            }
        }
        b.c.restoreGState()
    }
}
