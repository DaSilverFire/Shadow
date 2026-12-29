import SwiftUI
import ImageIO

enum PlayScene: String, CaseIterable, Identifiable {
    case sunroom, orchard, coast, alpine, pond
    var id: Self { self }
    var name: String {
        switch self {
        case .sunroom: return "Sunroom"
        case .orchard: return "Orchard"
        case .coast: return "Seaside"
        case .alpine: return "Alpine"
        case .pond: return "Pond"
        }
    }
    var icon: String {
        switch self {
        case .sunroom: return "house.fill"
        case .orchard: return "tree.fill"
        case .coast: return "water.waves"
        case .alpine: return "mountain.2.fill"
        case .pond: return "leaf.fill"
        }
    }
    var next: Self {
        switch self {
        case .sunroom: return .orchard
        case .orchard: return .coast
        case .coast: return .alpine
        case .alpine: return .pond
        case .pond: return .sunroom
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
                let art = RoomPainter(c: c, w: size.width / scale, h: size.height / scale, night: night)
                art.draw(scene)
            }
        }.accessibilityHidden(true).allowsHitTesting(false)
    }
}

/// A baked camera for each miniature set. Only still room art is cached.
/// The live Metal view owns all pet animation, toys and input.
enum RoomPlates {
    static var catalog: [String] {
        (PlayScene.allCases.map(\.rawValue) + ["alcove", "accents"]).flatMap { key in
            ["day","night"].map { "\(key)-\($0)." + (key == "alcove" || key == "accents" ? "png":"jpg") }
        }
    }

    static let folder: URL = {
        let root = (Bundle.main.resourceURL ?? Bundle.main.bundleURL).appendingPathComponent("Rooms")
        #if DEBUG
        // Bare SwiftPM and offscreen renderer tools can run from the checkout.
        // Packaged apps, including the isolated preview, use their resources only.
        if Bundle.main.bundleURL.pathExtension != "app" {
            return URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
                .deletingLastPathComponent().appendingPathComponent("Art/Rooms")
        }
        #endif
        return root
    }()

    private static let cache: NSCache<NSString, CGImage> = {
        let c = NSCache<NSString, CGImage>()
        c.name = "Shadow · room art"
        c.totalCostLimit = 32 * 1024 * 1024
        c.countLimit = 14
        return c
    }()

    static func image(_ name: String, night: Bool, height: CGFloat) -> CGImage? {
        let target = [180, 384, 640, 960].first(where: { CGFloat($0) >= height }) ?? 1200
        let key = "\(name)-" + (night ? "night" : "day")
        let id = "\(key)/\(target)" as NSString
        if let image = cache.object(forKey: id) { return image }
        let transparent = name == "alcove" || name == "accents"
        let file = folder.appendingPathComponent(key).appendingPathExtension(transparent ? "png" : "jpg")
        let size = target * (transparent ? 8 : 16) / 5
        let options: [CFString: Any] = [
            kCGImageSourceCreateThumbnailFromImageAlways: true,
            kCGImageSourceShouldCacheImmediately: true,
            kCGImageSourceThumbnailMaxPixelSize: size
        ]
        guard let source = CGImageSourceCreateWithURL(file as CFURL, nil),
              let result = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary)
        else { return nil }
        // Full-size photo exports are one-shot and should never evict a small panel.
        if height <= 1200 {
            cache.setObject(result, forKey: id, cost: result.bytesPerRow * result.height)
        }
        return result
    }

    /// Upper-left logical coordinates in the SwiftUI, postcard and film contexts.
    static func paint(_ image: CGImage, in rect: CGRect, on c: CGContext) {
        c.saveGState()
        c.interpolationQuality = .high
        c.translateBy(x: rect.minX, y: rect.maxY)
        c.scaleBy(x: 1, y: -1)
        c.draw(image, in: CGRect(origin: .zero, size: rect.size))
        c.restoreGState()
    }

    @discardableResult
    static func landscape(_ scene: PlayScene, night: Bool, in bounds: CGRect, on c: CGContext) -> Bool {
        let height = max(bounds.height, bounds.width / 3.2)
        guard height > 0, let view = image(scene.rawValue, night: night,
                                       height: height * hypot(c.ctm.c,c.ctm.d)) else { return false }
        c.saveGState()
        c.clip(to: bounds)
        paint(view, in: CGRect(x: bounds.midX-height*1.6, y: bounds.midY-height*0.5,
                               width: height*3.2, height: height), on: c)
        c.restoreGState()
        return true
    }

    /// Cutouts of the same modeled objects decorate the small library and settings headers.
    static func accent(shelf: Bool, night: Bool, on c: CGContext) -> Bool {
        guard let sheet = image("accents", night: night, height: 520) else { return false }
        let split = sheet.width / 3
        let r = CGRect(x: shelf ? split : 0, y: sheet.height / 5,
                       width: shelf ? sheet.width - split : split, height: sheet.height * 3 / 5)
        guard let cutout = sheet.cropping(to: r) else { return false }
        let width: CGFloat = shelf ? 206 : 102
        let height = width * r.height / r.width
        paint(cutout, in: CGRect(x: -width/2, y: -height * (shelf ? 0.70 : 0.5),
                                 width: width, height: height), on: c)
        return true
    }

    static func alcove(_ scene: PlayScene, night: Bool, in r: CGRect, on c: CGContext) -> Bool {
        guard r.height > 0, let room = image("alcove", night: night,
                                            height: r.height * hypot(c.ctm.c,c.ctm.d)) else { return false }
        // Thin joints between the modeled floorboards let a little light through.
        // Back them with the same timber tone on transparent and opaque surfaces.
        c.saveGState()
        c.setFillColor(night ? CGColor(srgbRed:0.28,green:0.15,blue:0.21,alpha:1)
                             : CGColor(srgbRed:0.65,green:0.34,blue:0.21,alpha:1))
        c.fill(r)
        c.restoreGState()
        // The mullions, string lights and pleated curtains have real alpha.
        // Place a second camera behind the opening without stretching the landscape.
        let viewHeight = r.height * 0.64
        let view = CGRect(x: r.midX-viewHeight*1.6, y: r.minY+r.height*0.055,
                          width: viewHeight*3.2, height: viewHeight)
        c.saveGState()
        c.clip(to: CGRect(x:r.minX+r.width*0.28, y:r.minY+r.height*0.06,
                          width:r.width*0.44, height:r.height*0.41))
        let ok = landscape(scene == .sunroom ? .orchard : scene, night: night, in: view, on: c)
        c.restoreGState()
        guard ok else { return false }
        paint(room, in:r, on:c)
        return true
    }
}

struct RoomPainter {
    let c: CGContext
    let w, h: Double
    let night: Bool
    private var compact: Bool { w < 640 }
    private var floor: Double { min(228, max(175, h * 0.445)) }
    private var ink: Int { tone(0x744334, 0x1b1a32) }
    private var gold: Int { tone(0xffb244, 0xf5b951) }

    func tone(_ day: Int, _ dark: Int) -> Int { night ? dark : day }
    func color(_ n: Int, _ a: Double = 1) -> CGColor {
        CGColor(
            srgbRed: Double(n >> 16 & 255) / 255, green: Double(n >> 8 & 255) / 255,
            blue: Double(n & 255) / 255, alpha: a)
    }
    func oval(_ x: Double, _ y: Double, _ rx: Double, _ ry: Double, _ n: Int, _ a: Double = 1) {
        c.setFillColor(color(n, a))
        c.fillEllipse(in: CGRect(x: x - rx, y: y - ry, width: rx * 2, height: ry * 2))
    }
    func rect(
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
    func path(_ coords: [Double]) {
        c.beginPath()
        for i in stride(from: 0, to: coords.count - 1, by: 2) {
            let p = CGPoint(x: coords[i], y: coords[i + 1])
            if i == 0 { c.move(to: p) } else { c.addLine(to: p) }
        }
    }
    func fill(_ points: [Double], _ n: Int, _ a: Double = 1) {
        path(points)
        c.closePath()
        c.setFillColor(color(n, a))
        c.fillPath()
    }
    func stroke(_ points: [Double], _ n: Int, _ line: Double = 2, _ a: Double = 1) {
        path(points)
        c.setLineWidth(line)
        c.setStrokeColor(color(n, a))
        c.strokePath()
    }
    func wash(_ y: Double, _ end: Double, _ a: Int, _ b: Int, _ alpha: Double = 1) {
        c.saveGState()
        defer { c.restoreGState() }
        c.clip(to: CGRect(x: 0, y: y, width: w, height: end - y))
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(a, alpha), color(b, alpha)] as CFArray, locations: [0, 1])!
        c.drawLinearGradient(g, start: CGPoint(x: 0, y: y), end: CGPoint(x: 0, y: end), options: [])
    }
    func at(_ x: Double, _ y: Double, _ scale: Double = 1, _ angle: Double = 0, _ draw: () -> Void)
    {
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.rotate(by: angle)
        c.scaleBy(x: scale, y: scale)
        draw()
        c.restoreGState()
    }
    func spark(_ x: Double, _ y: Double, _ r: Double, _ n: Int, _ a: Double = 1) {
        at(x, y, r) {
            fill(
                [0, -1, 0.22, -0.24, 0.79, 0, 0.22, 0.24, 0, 1, -0.22, 0.24, -0.79, 0, -0.22, -0.24], n, a)
        }
    }
    func paw(_ x: Double, _ y: Double, _ scale: Double, _ n: Int, _ alpha: Double) {
        at(x, y, scale, -0.18) {
            oval(-4, 3, 6, 5, n, alpha)
            oval(4, 3, 6, 5, n, alpha)
            oval(0, 0, 7, 5, n, alpha)
            for i in 0..<4 { oval(-10.5 + 7 * Double(i), i == 0 || i == 3 ? -5 : -10, 2.7, 3.9, n, alpha) }
        }
    }
    func draw(_ scene: PlayScene) {
        if RoomPlates.landscape(scene, night: night, in: CGRect(x: 0, y: 0, width: w, height: h), on: c) {
            return
        }
        // A source-only renderer fixture can still run without the app resource bundle.
        c.setLineCap(.round)
        c.setLineJoin(.round)
        c.clip(to: CGRect(x: 0, y: 0, width: w, height: h))
        switch scene {
        case .sunroom: interior()
        case .orchard: garden()
        case .coast: seaside()
        case .alpine, .pond: hearthLandscape(scene)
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
    func skyLight(_ x: Double, _ y: Double, _ r: Double) {
        oval(x, y, r * 1.6, r * 1.6, 0xfff4ca, 0.13)
        oval(x, y, r * 1.23, r * 1.23, 0xfff4ca, 0.21)
        oval(x, y, r, r, 0xfff6c8)
        if night {
            for (dx, dy, rr) in [(-0.32, 0.28, 0.23), (0.13, 0.40, 0.12), (0.32, -0.43, 0.16)] {
                oval(x + r * dx, y + r * dy, r * rr, r * rr, 0xe5ce9f, 0.56)
            }
        }
    }
    func stars(_ width: Double, _ start: Double, _ depth: Double) {
        guard night else { return }
        for i in 0..<Int(width / 14) {
            let x = (Double(i) * 47.39).truncatingRemainder(dividingBy: width)
            let y = start + (Double(i) * 23.78).truncatingRemainder(dividingBy: depth)
            if i % 5 == 0 { spark(x, y, 3.3, 0xffefa4, 0.95) } else { oval(x, y, 1.1, 1.1, 0xffedcf, 0.75) }
        }
    }
    func cloud(_ x: Double, _ y: Double, _ scale: Double) {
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
        let x = w * (compact ? 0.258 : 0.27)
        let scale = min(compact ? 0.49 : 0.59, (y - 60) / 230)
        at(x, y - 31, scale) { bay(.sunroom) }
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
            // Keep the painting between the window and shelf as the window grows.
            let artScale = min(1.01, max(0.65, (w*0.23 - 117) / 43))
            at(w * 0.505, y - 88, artScale) { portrait() }
        } else {
            at(w * 0.659, y - 80, 0.95) { portrait() }
        }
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
    /// A small gouache of Shadow at the lookout. Everything inside the
    /// mount is clipped, right down to the highlights along the tail.
    func portrait() {
        if RoomPlates.accent(shelf:false, night:night, on:c) { return }
        let frame = tone(0x864432,0x32233e)
        let light = tone(0xf2ac67,0xb97567)
        let metal = tone(0xffdb82,0xf3bb78)
        let mount = tone(0xffefd2,0xf1d4bc)
        func gradient(_ bounds: CGRect, _ stops: [Int]) {
            let colors = stops.map { color($0) } as CFArray
            let g = CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,colors:colors,locations:nil)!
            c.saveGState()
            c.clip(to:bounds)
            c.drawLinearGradient(g,start:CGPoint(x:bounds.minX,y:bounds.minY),
                                 end:CGPoint(x:bounds.minX,y:bounds.maxY),options:[])
            c.restoreGState()
        }
        func paint(_ path: CGPath, _ n: Int, _ opacity: Double = 1) {
            c.addPath(path)
            c.setFillColor(color(n,opacity))
            c.fillPath()
        }
        func brush(_ path: CGPath, _ n: Int, _ width: Double, _ opacity: Double = 1) {
            c.addPath(path)
            c.setStrokeColor(color(n,opacity))
            c.setLineWidth(width)
            c.strokePath()
        }
        func p(_ x:Double,_ y:Double) -> CGPoint { CGPoint(x:x,y:y) }

        stroke([-27,-35,0,-53,27,-35],frame,1.24,0.73)
        oval(0,-53,2.45,2.45,frame)
        oval(-0.3,-53.6,1.56,1.51,metal)
        rect(-42,-34,86,81,5,ink,0.098)
        rect(-41,-35,85,80,4,ink,0.16)
        rect(-41,-39,82,81,4,frame)
        rect(-39.6,-38.6,79.2,78.1,2.9,tone(0xc87442,0x774352))
        fill([-38,-37,38,-37,33,-32,-33,-32],light)
        fill([-38,-37,-33,-32,-33,32,-38,37],light,0.76)
        stroke([-35,34,-35,-34,34,-34],mount,0.85,0.69)
        stroke([34,-33.5,34,34,-34,34],frame,1.03,0.80)
        for sx in [-1.0,1] {
            for sy in [-1.0,1] {
                stroke([39*sx,37*sy,34*sx,32*sy],frame,0.72,0.48)
            }
        }
        rect(-34,-33,68,66,1.8,metal)
        rect(-32.7,-31.7,65.4,63.4,1.3,frame)
        rect(-31.8,-30.7,63.6,61.4,1.1,mount)
        rect(-28.6,-27.9,57.2,55.9,0.69,tone(0xc98954,0xb99088))

        let paper = CGRect(x:-28,y:-27.2,width:56,height:54.55)
        c.saveGState()
        defer { c.restoreGState() }
        c.clip(to:paper)
        gradient(paper, night ? [0x212140,0x48407b,0xa477a0,0xffb688]
                              : [0x263960,0x5368a0,0xe69c94,0xffd386])

        let moon = tone(0xffebaf,0xffefcb)
        for r in 0..<7 {
            oval(-15,-14,8.4+Double(r)*1.17,8.4+Double(r)*1.17,moon,0.031)
        }
        let crescent = CGMutablePath()
        crescent.move(to:p(-12.4,-21.4))
        crescent.addCurve(to:p(-7.52,-11.7),control1:p(-16.95,-17.2),control2:p(-13.15,-10.3))
        crescent.addCurve(to:p(-22.1,-15.9),control1:p(-11.29,-4.3),control2:p(-21.1,-7))
        crescent.addCurve(to:p(-12.4,-21.4),control1:p(-22.6,-20.7),control2:p(-16.51,-23.3))
        paint(crescent,moon)
        for (x,y,r) in [(-21.6,-1.0,1.72),(-1.4,-20.4,2.43),(20.8,-13.6,2.1),(3.0,-14.5,0.98),(16.4,-20.7,1.21)] {
            spark(x,y,r,moon,0.98)
        }
        for (x,y) in [(-24.0,-22.0),(-5.1,-5.0),(11.7,-17.4),(23,-0.5),(-11,0.7),(-4,-11.6),(7.3,-22.9)] {
            oval(x,y,0.50,0.5,moon,0.82)
        }
        let cloud = CGMutablePath()
        cloud.move(to:p(-30,4.6))
        cloud.addQuadCurve(to:p(-18,4.2),control:p(-24,1.4))
        cloud.addQuadCurve(to:p(-5,5.1),control:p(-9,1.0))
        cloud.addLine(to:p(-31,5.7))
        paint(cloud,0xffd1aa,0.73)
        stroke([13,2.93,26,2.41,29,3],0xffd3bb,1.1,0.52)
        fill([-29,14,-23,8,-17,12,-10,7,0,15,15,11,22,6,29,10,29,29,-29,29],
             tone(0x85668a,0x735384))
        fill([-29,12,-23,11,-14,17,-3,14,7,16,16,11,23,13,29,9,29,29,-29,29],0x3f3c67)
        let shore = CGMutablePath()
        shore.move(to:p(-31,24))
        shore.addCurve(to:p(29,17.4),control1:p(-14,18.7),control2:p(15,23.6))
        shore.addLine(to:p(29,30))
        shore.addLine(to:p(-30,30))
        paint(shore,0x23223e)
        for x in [-25.6,-21.3,22.3,26.6] {
            let y = x < 0 ? (x < -24 ? 13.1:16.3) : (x < 24 ? 12.6:8.7)
            fill([x,y,x-2.6,y+6,x-1.32,y+5.7,x-3.51,y+9,x-1.97,y+8.6,x-4.0,24,
                  x+4,24,x+1.97,y+8.6,x+3.51,y+9,x+1.32,y+5.7,x+2.6,y+6],0x25233f)
        }

        let fur = 0x161324
        let tail = CGMutablePath()
        tail.move(to:p(4,19))
        tail.addCurve(to:p(-15,17.6),control1:p(-3,24.9),control2:p(-14.6,22.82))
        tail.addCurve(to:p(-11.4,12.2),control1:p(-16.13,13.4),control2:p(-12.87,11.36))
        brush(tail,0xffca89,4.61,0.81)
        brush(tail,fur,3.86)
        let cat = CGMutablePath()
        cat.move(to:p(-3.8,21))
        cat.addCurve(to:p(-1.1,8.6),control1:p(-5.2,17.6),control2:p(-4.8,11.5))
        cat.addQuadCurve(to:p(-6.2,-0.1),control:p(-7.05,6.25))
        cat.addLine(to:p(-5.33,-10.7))
        cat.addQuadCurve(to:p(-3.93,-11.12),control:p(-5.28,-12.95))
        cat.addLine(to:p(1.33,-6.59))
        cat.addQuadCurve(to:p(8.01,-6.97),control:p(4.37,-7.57))
        cat.addLine(to:p(12.76,-12.9))
        cat.addQuadCurve(to:p(14.09,-12.19),control:p(14.03,-14.37))
        cat.addLine(to:p(15.45,-2.05))
        cat.addQuadCurve(to:p(11.04,8.51),control:p(17.49,5.93))
        cat.addCurve(to:p(15.2,21.69),control1:p(15.5,12.53),control2:p(17.77,18.69))
        cat.addQuadCurve(to:p(-3.8,21),control:p(6,24.13))
        cat.closeSubpath()
        brush(cat,0xffcd8f,1.08,0.9)
        paint(cat,fur)
        for x in [0.1,8.4] {
            oval(x,1.42,2.16,2.63,0xffc846)
            oval(x,1.63,1.28,1.85,fur)
            oval(x-0.56,0.24,0.53,0.52,0xfff6d1)
        }
        for x in [2.6,7.0] {
            let paw = CGMutablePath()
            paw.move(to:p(x-1.31,17.4))
            paw.addCurve(to:p(x+1.37,20.89),control1:p(x-2.1,21.04),control2:p(x-1.0,22.05))
            brush(paw,0x746686,0.72)
        }
        for x in [-22.43,-18.12,17.72,19.59,23.74] {
            oval(x,23.86+1.56*sin(x*2.4),0.58,0.52,metal)
        }
    }
    func shelf() {
        if RoomPlates.accent(shelf:true, night:night, on:c) { return }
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
    func plant() {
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
