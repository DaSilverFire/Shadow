import SwiftUI

enum PlayScene: String, CaseIterable, Identifiable {
    case sunroom, orchard, coast
    var id: Self { self }
    var name: String {
        switch self {
        case .sunroom: return "Sunroom"
        case .orchard: return "Orchard"
        case .coast: return "Seaside"
        }
    }
    var icon: String {
        switch self {
        case .sunroom: return "house.fill"
        case .orchard: return "tree.fill"
        case .coast: return "water.waves"
        }
    }
    var next: Self {
        switch self {
        case .sunroom: return .orchard
        case .orchard: return .coast
        case .coast: return .sunroom
        }
    }
}

/// A still backing for the stage. Animation and input live on the transparent
/// view above it, so paw, pointer and toy motion need no scenery redraws.
struct PlayScenery: View, Equatable {
    let scene: PlayScene
    let night: Bool
    var body: some View {
        Canvas(opaque: true) { context, size in
            guard size.width > 0, size.height > 0 else { return }
            context.withCGContext { c in
                let scale = min(size.height / 448, max(0.68, size.width / 495))
                c.scaleBy(x: scale, y: scale)
                let art = PlayPainter(c: c, w: size.width / scale, h: size.height / scale, night: night)
                art.draw(scene)
            }
        }.accessibilityHidden(true).allowsHitTesting(false)
    }
}

private struct PlayPainter {
    let c: CGContext
    let w, h: Double
    let night: Bool
    private var compact: Bool { w < 640 }
    private var floor: Double { min(228, max(175, h * 0.445)) }
    private var ink: Int { tone(0x744334, 0x1b1a32) }
    private var gold: Int { tone(0xffb244, 0xf5b951) }

    private func tone(_ day: Int, _ dark: Int) -> Int { night ? dark : day }
    private func color(_ n: Int, _ a: Double = 1) -> CGColor {
        CGColor(
            srgbRed: Double(n >> 16 & 255) / 255, green: Double(n >> 8 & 255) / 255,
            blue: Double(n & 255) / 255, alpha: a)
    }
    private func oval(_ x: Double, _ y: Double, _ rx: Double, _ ry: Double, _ n: Int, _ a: Double = 1) {
        c.setFillColor(color(n, a))
        c.fillEllipse(in: CGRect(x: x - rx, y: y - ry, width: rx * 2, height: ry * 2))
    }
    private func rect(
        _ x: Double, _ y: Double, _ width: Double, _ height: Double,
        _ radius: Double, _ n: Int, _ a: Double = 1
    ) {
        let box = CGRect(x: x, y: y, width: width, height: height)
        c.setFillColor(color(n, a))
        if radius > 0 {
            c.addPath(CGPath(roundedRect: box, cornerWidth: radius, cornerHeight: radius, transform: nil))
            c.fillPath()
        } else {
            c.fill(box)
        }
    }
    private func path(_ coords: [Double]) {
        c.beginPath()
        for i in stride(from: 0, to: coords.count - 1, by: 2) {
            let p = CGPoint(x: coords[i], y: coords[i + 1])
            if i == 0 { c.move(to: p) } else { c.addLine(to: p) }
        }
    }
    private func fill(_ points: [Double], _ n: Int, _ a: Double = 1) {
        path(points)
        c.closePath()
        c.setFillColor(color(n, a))
        c.fillPath()
    }
    private func stroke(_ points: [Double], _ n: Int, _ line: Double = 2, _ a: Double = 1) {
        path(points)
        c.setLineWidth(line)
        c.setStrokeColor(color(n, a))
        c.strokePath()
    }
    private func wash(_ y: Double, _ end: Double, _ a: Int, _ b: Int, _ alpha: Double = 1) {
        c.saveGState()
        defer { c.restoreGState() }
        c.clip(to: CGRect(x: 0, y: y, width: w, height: end - y))
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(a, alpha), color(b, alpha)] as CFArray, locations: [0, 1])!
        c.drawLinearGradient(g, start: CGPoint(x: 0, y: y), end: CGPoint(x: 0, y: end), options: [])
    }
    private func at(_ x: Double, _ y: Double, _ scale: Double = 1, _ angle: Double = 0, _ draw: () -> Void)
    {
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.rotate(by: angle)
        c.scaleBy(x: scale, y: scale)
        draw()
        c.restoreGState()
    }
    private func spark(_ x: Double, _ y: Double, _ r: Double, _ n: Int, _ a: Double = 1) {
        at(x, y, r) {
            fill(
                [0, -1, 0.22, -0.24, 0.79, 0, 0.22, 0.24, 0, 1, -0.22, 0.24, -0.79, 0, -0.22, -0.24], n, a)
        }
    }
    private func paw(_ x: Double, _ y: Double, _ scale: Double, _ n: Int, _ alpha: Double) {
        at(x, y, scale, -0.18) {
            oval(-4, 3, 6, 5, n, alpha)
            oval(4, 3, 6, 5, n, alpha)
            oval(0, 0, 7, 5, n, alpha)
            for i in 0..<4 { oval(-10.5 + 7 * Double(i), i == 0 || i == 3 ? -5 : -10, 2.7, 3.9, n, alpha) }
        }
    }
    func draw(_ scene: PlayScene) {
        c.setLineCap(.round)
        c.setLineJoin(.round)
        c.clip(to: CGRect(x: 0, y: 0, width: w, height: h))
        switch scene {
        case .sunroom: interior()
        case .orchard: garden()
        case .coast: seaside()
        }
        // Clear space for the titlebar, with a soft transition into the scene.
        let top = tone(scene == .sunroom ? 0xffeac0 : 0xe3f5fc, 0x262239)
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(top, 0.97), color(top, 0.90), color(top, 0)] as CFArray, locations: [0, 0.49, 1])!
        c.drawLinearGradient(g, start: .zero, end: CGPoint(x: 0, y: 112), options: [])
    }
    private func sky(_ y: Double, _ depth: Double) {
        wash(y, y + depth, tone(0x7ac9f3, 0x212447), tone(0xfceacb, 0x71649b))
    }
    private func skyLight(_ x: Double, _ y: Double, _ r: Double) {
        oval(x, y, r * 1.6, r * 1.6, 0xfff4ca, 0.13)
        oval(x, y, r * 1.23, r * 1.23, 0xfff4ca, 0.21)
        oval(x, y, r, r, 0xfff6c8)
        if night {
            for (dx, dy, rr) in [(-0.32, 0.28, 0.23), (0.13, 0.40, 0.12), (0.32, -0.43, 0.16)] {
                oval(x + r * dx, y + r * dy, r * rr, r * rr, 0xe5ce9f, 0.56)
            }
        }
    }
    private func stars(_ width: Double, _ start: Double, _ depth: Double) {
        guard night else { return }
        for i in 0..<Int(width / 14) {
            let x = (Double(i) * 47.39).truncatingRemainder(dividingBy: width)
            let y = start + (Double(i) * 23.78).truncatingRemainder(dividingBy: depth)
            if i % 5 == 0 { spark(x, y, 3.3, 0xffefa4, 0.95) } else { oval(x, y, 1.1, 1.1, 0xffedcf, 0.75) }
        }
    }
    private func cloud(_ x: Double, _ y: Double, _ scale: Double) {
        at(x, y, scale) {
            let n = tone(0xfffaf0, 0x8577a9)
            oval(10, 1, 43, 9, n)
            oval(0, -9, 21, 18, n)
            oval(22, -8, 16, 12, n)
            oval(-24, -5, 13, 9, n)
        }
    }

    // MARK: Sunroom
    private func interior() {
        let y = floor
        wash(0, y + 1, tone(0xffedce, 0x393553), tone(0xf8d19d, 0x5a4662))
        for x in stride(from: 3.0, to: w, by: 39.0) {
            rect(x, 0, 18, y, 0, tone(0xfffcdf, 0xeebbf1), night ? 0.045 : 0.17)
        }
        wash(y, h, tone(0xd69361, 0x473955), tone(0xffdca0, 0x755b70))
        let edge = tone(0xa96648, 0x2d213e)
        var level = y + 24.0
        var space = 31.0
        var i = 0
        while level < h {
            stroke([0, level, w, level], edge, 1.3, 0.30)
            stroke([0, level + 1.6, w, level + 1.6], 0xffebc9, 1.5, night ? 0.08 : 0.37)
            for x in stride(from: Double((i * 83 + 35) % 171), to: w, by: 181.0) {
                stroke([x, level, x + (x - w / 2) * 0.042, min(h, level + space)], edge, 1.4, 0.22)
                rect(x + 27, level + 8, 32, 2, 1, edge, 0.13)
                rect(x + 51, level + 13, 13, 1.6, 0.8, edge, 0.13)
            }
            level += space
            space *= 1.22
            i += 1
        }
        rect(0, y - 14, w, 15, 0, edge)
        rect(0, y - 16, w, 12, 0, tone(0xffedcf, 0x967087))
        rect(0, y - 16, w, 3, 0, tone(0xfff7db, 0xbb96a0))
        rect(0, y + 1, w, 6, 0, ink, 0.12)
        let x = w * (compact ? 0.22 : 0.27)
        let scale = compact ? 0.89 : 1.05
        at(x, y - 33, scale) { casement() }
        let light = tone(0xfff6bf, 0xaaa8ff)
        for shift in [0.0, 64.0] {
            fill(
                [
                    x - 47 + shift, y + 3, x + 10 + shift, y + 3, x + 139 + shift, y + 87, x + 60 + shift,
                    y + 87,
                ], light, night ? 0.09 : 0.37)
        }
        let s = min(1.13, w / 710)
        if !compact {
            at(w * 0.73, y - 76, s) { shelf() }
        } else {
            at(w * 0.67, y - 80, 0.87) { portrait() }
        }
        if w > 845 { at(w * 0.505, y - 88, 0.91) { portrait() } }
        at(w - 46, y + 12, compact ? 0.82 : 1.05) { plant() }
        if !compact { at(34, y + 18, 0.75) { plant() } }
        let ry = (h - y) * 0.349
        let rx = min(w * 0.365, ry * 3.22)
        let cy = y + (h - y) * 0.487
        oval(w / 2, cy + 6, rx, ry, tone(0xbd7950, 0x31253b), 0.62)
        oval(w / 2, cy + 2, rx, ry, tone(0xcc6e45, 0x946074))
        oval(w / 2, cy, rx, ry, tone(0xf79d68, 0xb47084))
        oval(w / 2, cy, rx - 7, ry - 5, tone(0xffdfab, 0xedb597))
        oval(w / 2, cy, rx - 11, ry - 8, tone(0xf9ab79, 0xad637b))
        oval(w / 2, cy, rx - 25, ry - 17, tone(0xffbc87, 0x985976))
        for j in 0..<50 {
            let t = Double(j) * 2 * Double.pi / 50
            at(
                w / 2 + (rx - 17) * cos(t), cy + (ry - 12) * sin(t), 1,
                atan2((ry - 12) * cos(t), -(rx - 17) * sin(t))
            ) {
                rect(-3, -0.9, 6, 1.8, 0.9, tone(0xffefc4, 0xfad5c1), 0.85)
            }
        }
        for side in [-1.0, 1] { paw(w / 2 + side * rx * 0.70, cy, 0.96, tone(0xd97451, 0x754462), 0.39) }
    }
    private func casement() {
        let a = tone(0xb87443, 0x392a49)
        let b = tone(0xfff4d8, 0xc29693)
        rect(-89, -118, 178, 130, 34, ink, 0.17)
        rect(-85, -121, 170, 128, 34, a)
        rect(-84, -121, 168, 123, 33, b)
        c.saveGState()
        c.addPath(
            CGPath(
                roundedRect: CGRect(x: -75, y: -113, width: 150, height: 115), cornerWidth: 26,
                cornerHeight: 26, transform: nil))
        c.clip()
        sky(-114, 118)
        at(-75, -113) { stars(150, 3, 80) }
        skyLight(32, -76, 14)
        if !night {
            cloud(-43, -69, 0.62)
            cloud(64, -55, 0.49)
        }
        oval(-49, 9, 88, 50, tone(0x86bdb0, 0x54568b))
        oval(46, 8, 99, 42, tone(0x80b876, 0x414576))
        for j in 0..<12 {
            let x = Double(j) * 16 - 86.0
            let z = Double(j * 9 % 11)
            oval(x, z - 4, 18, 19 + z, tone(0x578d67, 0x343a63))
        }
        rect(-3, -119, 6, 131, 0, b)
        rect(-86, -50, 174, 5, 1, b)
        c.restoreGState()
        for sign in [-1.0, 1] {
            c.saveGState()
            c.scaleBy(x: sign, y: 1)
            let curtain = tone(0xe88758, 0x89566a)
            let edge = tone(0xc26347, 0x643d61)
            fill([94, -119, 54, -118, 62, -92, 74, -62, 65, -16, 58, -1, 92, 0], edge)
            fill([89, -117, 56, -117, 63, -91, 77, -63, 69, -22, 66, -1, 87, 0], curtain)
            stroke([72, -112, 77, -83, 81, -66], 0xffebce, 3, 0.38)
            rect(72, -66, 20, 9, 3, gold)
            oval(76, -56, 4, 6, gold)
            c.restoreGState()
        }
        rect(-102, -126, 204, 6, 3, a)
        for sign in [-1.0, 1] { oval(sign * 103, -123, 6, 6, gold) }
        rect(-97, 1, 194, 11, 5, a)
        rect(-98, -2, 196, 8, 4, b)
    }
    private func portrait() {
        let wood = tone(0xb46846, 0x382b4d)
        rect(-37, -37, 74, 80, 10, ink, 0.17)
        rect(-36, -40, 72, 77, 8, wood)
        rect(-31, -35, 62, 67, 5, tone(0xfff0cc, 0xe7c6af))
        rect(-25, -29, 50, 55, 2, tone(0xa7ccc2, 0x697090))
        oval(0, 4, 15, 15, 0x26203a)
        fill([-15, 0, -13, -18, -3, -7, 4, -8, 12, -18, 15, 1], 0x26203a)
        oval(-6, 4, 2.3, 3.5, 0xffcf55)
        oval(6, 4, 2.3, 3.5, 0xffcf55)
        oval(0, 22, 18, 11, 0x26203a)
        spark(-17, -18, 4, 0xffedb6)
    }
    private func shelf() {
        let wood = tone(0xa9613d, 0x352843)
        rect(-100, 5, 200, 10, 4, ink, 0.18)
        for x in [-65.0, 65] { rect(x, 7, 10, 21, 4, wood) }
        rect(-96, -1, 192, 12, 5, wood)
        rect(-96, -3, 192, 7, 3, tone(0xe19b62, 0xbd8270))
        for (i, n) in [0xd6674c, 0x438782, 0xfcbe53, 0x8180ab].enumerated() {
            let height = Double(32 + (i * 7) % 17)
            let x = -73 + Double(i) * 14
            at(x, -4, 1, i == 3 ? -0.25 : 0) {
                rect(-6, -height, 12, height, 2, n)
                rect(-5, -height + 6, 10, 2, 1, 0xffefc9, 0.68)
                rect(-5, -6, 10, 2, 1, 0xffefc9, 0.68)
            }
        }
        at(24, -5, 0.65) { plant() }
        at(64, -19) {
            oval(0, 0, 17, 17, wood)
            oval(0, 0, 14, 14, tone(0xffffde, 0xffca78))
            stroke([0, -9, 0, 0, 7, 3], ink, 2.4)
            oval(0, 0, 2, 2, ink)
        }
    }
    private func plant() {
        oval(0, 1, 39, 6, ink, 0.2)
        for i in 0..<9 {
            let k = Double(i - 4)
            let t = k * 0.35
            let v = Double(66 + (i * 29) % 39)
            at(0, -29, 1, t * 0.79) {
                let leaf = tone(i % 2 == 0 ? 0x428978 : 0x639a65, i % 2 == 0 ? 0x366168 : 0x527375)
                let stalk = tone(0x326452, 0x2e4859)
                stroke([0, 0, 1, -v * 0.8], stalk, 3)
                oval(1, -v * 0.65, 11.8, v * 0.31, leaf)
                stroke([0, -v * 0.46, 1, -v * 0.86], 0xbcdb8a, 1.6, 0.43)
            }
        }
        let pot = tone(0xe77447, 0xae6664)
        fill([-27, -42, 27, -42, 20, -4, 14, 0, -14, 0, -20, -4], tone(0xb9583a, 0x70415c))
        fill([-25, -41, 21, -41, 14, -6, 7, -3, -15, -3, -19, -8], pot)
        rect(-30, -46, 60, 12, 4, tone(0xef9265, 0xc78579))
        rect(-16, -27, 29, 3, 1.5, 0xffe0a6, 0.9)
        rect(-15, -20, 26, 3, 1.5, 0xffe0a6, 0.9)
    }

    // MARK: Outside
    private func garden() {
        let y = floor
        sky(0, y + 12)
        stars(w, 56, y - 70)
        skyLight(w * 0.69, y - 92, 23)
        if !night {
            cloud(w * 0.30, y - 88, 0.83)
            cloud(w * 0.83, y - 45, 0.68)
        }
        oval(w * 0.27, y + 8, w * 0.53, 75, tone(0x98c795, 0x5b5880))
        oval(w * 0.84, y + 26, w * 0.68, 94, tone(0x7bb47d, 0x404e76))
        for j in 0..<Int(w / 25) + 1 {
            let x = Double(j) * 25
            let z = Double(j * 31 % 21)
            oval(x, y - 12, 26, 22 + z, tone(0x4b8d68, 0x2c435e))
        }
        for j in 0..<2 { rect(0, y - 31 + 26 * Double(j), w, 9, 0, tone(0xe8bcc0, 0x745f78)) }
        for x in stride(from: 1.0, to: w, by: 37) {
            let n = tone(0xffedd4, 0xb28c91)
            fill([x, y + 11, x, y - 36, x + 11, y - 46, x + 22, y - 36, x + 22, y + 11], n)
            oval(x + 11, y - 26, 2, 2, ink, 0.4)
        }
        wash(y, h, tone(0xaacd74, 0x395969), tone(0xd9e497, 0x517572))
        oval(w / 2, (y + h) / 2, w * 0.44, (h - y) * 0.421, tone(0xf5e7a3, 0x98b6a6), 0.24)
        for i in 0..<57 {
            let x = Double((i * 587) % 1009) / 1009 * w
            let b = y + Double((i * 17) % 103) / 103 * (h - y)
            stroke([x - 3, b - 3, x, b, x + 4, b - 5], tone(0x6ea05a, 0x253e57), 1.5, 0.4)
        }
        for side in [false, true] {
            let x = side ? w - 34 : 42.0
            at(x, y + 21, side ? 0.89 : 1.03) {
                oval(0, 0, 68, 13, ink, 0.23)
                stroke([0, -15, -8, -76, 18, -122], ink, 25)
                stroke([-7, -53, -45, -95], ink, 13)
                stroke([0, -12, 3, -53], 0xdd9b60, 5, 0.40)
                for (dx, dy, r) in [(-28.0, -115.0, 54.0), (33, -99, 45), (14, -148, 61), (-52, -81, 37)] {
                    oval(dx, dy, r, r, tone(0x397958, 0x214755))
                    oval(dx - 2, dy - 8, r * 0.98, r * 0.85, tone(0x659c54, 0x366460))
                    oval(dx - 10, dy - 18, r * 0.67, r * 0.55, tone(0x97bb64, 0x47756d))
                }
                for (x, y) in [(19.0, -86.0), (-28, -132), (43, -122), (-12, -166), (-49, -78)] {
                    oval(x, y, 9, 9, tone(0xe05f48, 0xba5c62))
                    oval(x - 3, y - 3, 2.4, 2.4, 0xffdfb4)
                    stroke([x, y - 8, x + 3, y - 14], ink, 2.4)
                }
            }
            for i in 0..<12 {
                let x = Double((i * 29) % 105)
                let b = Double((i * 53) % 127)
                bloom(side ? w - x : x, h - 15 - b, 0.57 + Double(i % 3) * 0.22, i % 3)
            }
        }
        for i in 0..<15 { bloom(Double(i) * w / 14, y + Double(i * 7 % 25), 0.52, i % 3) }
    }
    private func bloom(_ x: Double, _ y: Double, _ s: Double, _ kind: Int) {
        at(x, y, s) {
            stroke([0, 2, 0, -16], tone(0x538457, 0x336051), 2.6)
            for j in 0..<5 {
                let t = Double(j) * 1.256
                oval(
                    cos(t) * 6, -16 + sin(t) * 6, 4.6, 4.6,
                    night ? 0xe8b7cb : [0xfff9dc, 0xf79a92, 0xffcf50][kind])
            }
            oval(0, -16, 4.3, 4.3, 0xffae39)
        }
    }
    private func seaside() {
        let y = floor
        sky(0, y)
        stars(w, 47, y - 73)
        skyLight(w * 0.62, y - 93, 26)
        if !night {
            cloud(w * 0.28, y - 87, 0.8)
            cloud(w * 0.81, y - 106, 0.95)
        }
        wash(y - 58, y + 53, tone(0x489eb4, 0x2e466a), tone(0x8ddcd3, 0x447887))
        for i in 0..<51 {
            let x = Double(i * 197 % 1001) * w / 1001
            let b = y - 54 + Double(i * 71 % 89)
            rect(x, b, Double(i % 4) * 6 + 10, 2, 1, 0xfffcda, 0.18 + Double(i % 4) * 0.09)
        }
        let sand = tone(0xffd494, 0x917181)
        wash(y + 42, h, sand, tone(0xffebbd, 0x655164))
        for x in stride(from: -38.0, to: w + 80, by: 74) {
            let d = 6 * sin(x / 48)
            oval(x, y + 39 + d, 70, 21, tone(0xfffced, 0x97b1c8))
            oval(x, y + 47 + d, 71, 21, sand)
        }
        at(w * 0.80, y - 24, 0.77) {
            fill([-49, -5, 47, -5, 31, 10, -35, 10], tone(0xd25644, 0xc66a77))
            rect(-2, -66, 4, 62, 1, ink)
            fill([4, -66, 38, -13, 4, -13], 0xffefc2)
            fill([-6, -46, -33, -13, -6, -13], 0xffc563)
        }
        at(w * 0.13, y - 13, compact ? 0.76 : 0.98) {
            oval(0, 3, 85, 16, tone(0x68818b, 0x3a3952))
            fill([-24, 0, -15, -83, 15, -83, 24, 0], tone(0xfff5d8, 0xb7a1b0))
            for j in 0..<2 {
                let b = -22 - 36 * Double(j)
                let r = 22.0 - 4 * Double(j)
                fill([-r, b, r, b, r - 2, b - 14, -r + 2, b - 14], tone(0xd95a45, 0xab516f))
            }
            rect(-7, -19, 14, 19, 5, ink)
            rect(-22, -87, 44, 7, 3, ink)
            rect(-13, -108, 26, 21, 2, 0xffe58a)
            fill([-19, -107, 0, -122, 19, -107], tone(0xd95a45, 0xab516f))
            if night { fill([12, -106, w * 0.36, -129, w * 0.36, -68, 12, -91], 0xffefa2, 0.27) }
            oval(0, -97, 27, 27, 0xffe789, 0.17)
        }
        for i in 0..<38 {
            let x = Double(i * 173 % 947) * w / 947
            let b = y + 65 + Double(i * 19 % 97) * (h - y - 64) / 97
            oval(x, b, 3, 1.6, ink, 0.19)
            if i % 8 == 0 {
                at(x, b, 1, 0.45) {
                    for j in 0..<5 {
                        at(0, 0, 1, Double(j) * 1.2566) {
                            fill([-4, 2, 0, -14, 4, 2], tone(0xf08862, 0xe09980))
                            oval(0, -6, 1.3, 1.3, 0xffd8ac)
                        }
                    }
                }
            }
        }
    }
}
