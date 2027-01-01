import AppKit
import CoreText

/// Artwork and the subject use a common logical canvas. The menu, window,
/// exported PNG and pasteboard all get the same crop and typography.
enum PhotoArt {
    private static let paper = 0xfff9eb
    private static func bitmap(_ width: Int, _ height: Int) -> CGContext? {
        guard let sRGB = CGColorSpace(name: CGColorSpace.sRGB) else { return nil }
        return CGContext(
            data: nil, width: width, height: height, bitsPerComponent: 8,
            bytesPerRow: width * 4, space: sRGB, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
    }

    static func picture(_ shot: PhotoShot, pet: PhotoCutout, pixels: Int) -> CGImage? {
        let sticker = shot.scene.transparent
        let height = Int(Double(pixels) / shot.aspect)
        guard let c = bitmap(pixels, height) else { return nil }
        c.translateBy(x: 0, y: Double(height))
        let k = Double(height) / 480
        c.scaleBy(x: k, y: -k)
        c.interpolationQuality = .high
        let caption = shot.captionText
        let room = RoomPainter(c: c, w: 640, h: 480, night: false)
        let pic =
            sticker
            ? CGRect(x: 0, y: 0, width: 480, height: 480)
            : CGRect(x: 14, y: 14, width: 612, height: caption.isEmpty ? 452 : 394)
        if !sticker {
            room.rect(0, 0, 640, 480, 0, paper)
            background(shot.scene, c, bounds: pic, card: shot.newYear)
            if !caption.isEmpty { write(caption, in: room) }
        }
        let ratio = Double(pet.image.width) / Double(pet.image.height)
        let magnification = min(1, max(0.55, shot.size))
        let festive = shot.scene == .newYear
        let h =
            min(pic.height * (sticker ? 0.94 : festive ? 0.625 : 0.825), pic.width * (sticker ? 0.94 : 0.76) / ratio)
            * magnification
        let w = h * ratio
        let feet = pic.maxY - pic.height * (festive ? 0.09 : 0.133)
        let box: CGRect
        if shot.portrait && !sticker {
            // Follow the posed head. The top of the measured silhouette includes tall
            // ears and hats. Leave room for those, even when the bottom falls off the print.
            let wide = Double(pet.image.width), high = Double(pet.image.height)
            let x = min(wide * 0.88, max(wide * 0.12, pet.head.x))
            let y = min(high * 0.75, max(high * 0.19, pet.head.y))
            let scale = pic.height * (festive ? 0.71 : 1) * magnification / max(y / 0.62, pet.span * 1.78, high * 0.50)
            let top = max(pic.minY + pic.height * (festive ? 0.29 : 0.035), pic.maxY - (y + 0.69 * pet.span) * scale)
            box = CGRect(x: pic.midX - x * scale, y: top, width: wide * scale, height: high * scale)
        } else {
            box = CGRect(x: pic.midX - w / 2, y: sticker ? pic.midY - h / 2 : feet - h, width: w, height: h)
        }
        func draw(_ at: CGRect) {
            c.saveGState()
            c.translateBy(x: at.minX, y: at.maxY)
            c.scaleBy(x: 1, y: -1)
            c.draw(pet.image, in: CGRect(origin: .zero, size: at.size))
            c.restoreGState()
        }
        if sticker {
            // Die-cut paper follows the pet, including whiskers and headwear.
            // The checker in the UI is never printed onto the PNG.
            c.saveGState()
            // Interpolate the thin border cheaply. The original cutout
            // is overlaid once at full quality after the mask pass.
            c.interpolationQuality = .low
            for step in 0..<24 {
                let turn = Double(step) * .pi / 12
                draw(box.offsetBy(dx: 7 * cos(turn), dy: 7 * sin(turn)))
            }
            c.setBlendMode(.sourceIn)
            room.rect(0, 0, 480, 480, 0, 0xfffdf9)
            c.restoreGState()
        } else {
            c.saveGState()
            c.clip(to: pic)
            for contact in pet.contacts {
                room.at(box.minX + box.width * contact.x, box.minY + box.height * contact.y) {
                    c.scaleBy(x: max(0.01, box.width * contact.rx), y: max(0.01, box.height * contact.ry))
                    room.glow(0, 0, 1, 0x281431, contact.weight)
                }
            }
        }
        draw(box)
        if !sticker { c.restoreGState() }
        return c.makeImage()
    }

    /// The scene buttons are real miniature prints without a second pet.
    static func background(_ scene: PhotoScene, _ c: CGContext, bounds: CGRect, card: NewYearCard? = nil) {
        guard bounds.width > 0 && bounds.height > 0 else { return }
        c.saveGState()
        defer { c.restoreGState() }
        let location: PlayScene?
        switch scene {
        case .cabin: location = .sunroom
        case .coast: location = .coast
        case .meadow: location = .orchard
        case .moon: location = .pond
        case .newYear:
            (card ?? NewYearCard()).paint(in: bounds, on: c)
            return
        case .sticker: location = nil
        }
        if let location, RoomPlates.landscape(location, night: scene == .moon, in: bounds, on: c) {
            return
        }
        c.clip(to: bounds)
        c.translateBy(x: bounds.minX, y: bounds.minY)
        c.scaleBy(x: bounds.width / 612, y: bounds.height / 400)
        c.setLineCap(.round)
        c.setLineJoin(.round)
        let art = RoomPainter(c: c, w: 612, h: 400, night: scene == .moon)
        switch scene {
        case .moon: art.moonrise()
        case .meadow: art.meadow()
        case .coast: art.sundown()
        case .cabin:
            art.seat(
                x: 306, y: 354, space: .panel, scene: .orchard,
                look: Look(eye: SIMD3(1, 0.64, 0.32), dark: false))
        case .sticker, .newYear: break
        }
    }

    private static func write(_ text: String, in art: RoomPainter) {
        let c = art.c
        let ink = art.color(0x493143)
        let font = NSFont.systemFont(ofSize: 34, weight: .heavy)
        let type =
            font.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: 34) } ?? font
        let line = CTLineCreateWithAttributedString(
            NSAttributedString(
                string: text,
                attributes: [
                    .font: type, .foregroundColor: NSColor(cgColor: ink) ?? .black,
                ]))
        let rect = CTLineGetBoundsWithOptions(line, [.useGlyphPathBounds])
        let size = min(1, 446 / max(1, rect.width), 43 / max(1, rect.height))
        c.saveGState()
        c.translateBy(x: 320, y: 443)
        c.scaleBy(x: size, y: -size)
        c.textMatrix = .identity
        c.textPosition = CGPoint(x: -rect.midX, y: -rect.midY)
        CTLineDraw(line, c)
        c.restoreGState()
        for x in [50.0, 590.0] {
            art.paw(x, 446, 1.13, 0xbf6c45, 1)
            art.spark(x - 20, 437, 4.5, 0xe8a449)
            art.spark(x + 22, 446, 6, 0xe8a449)
        }
    }
}

extension RoomPainter {
    fileprivate func wave(
        _ x: Double, _ y: Double, _ length: Double, _ rise: Double, _ ink: Int, _ width: Double, _ a: Double
    ) {
        c.beginPath()
        c.move(to: CGPoint(x: x, y: y))
        c.addQuadCurve(to: CGPoint(x: x + length, y: y), control: CGPoint(x: x + length * 0.5, y: y + rise))
        c.setLineWidth(width)
        c.setStrokeColor(color(ink, a))
        c.strokePath()
    }
    fileprivate func pine(_ x: Double, _ y: Double, _ s: Double, _ ink: Int, _ tip: Int) {
        at(x, y, s) {
            rect(-4, -40, 8, 40, 2, ink)
            for i in 0..<4 {
                let spread = 32.0 - 5.5 * Double(i)
                let base = -15.0 - 18 * Double(i)
                fill([-spread, base, 0, base - 50, spread, base, spread * 0.25, base + 3], ink)
                fill([0, base - 50, -spread, base, -7, base - 17], tip, 0.68)
            }
        }
    }
    fileprivate func moonrise() {
        wash(0, 220, 0x252449, 0xce83a9)
        glow(294, 112, 196, 0xffc494, 0.68)
        for i in 0..<55 {
            let x = Double((i * i * 19 + i * 67 + 31) % 612)
            let y = Double((i * i * 31 + i * 19 + 11) % 147)
            oval(x, y, 1, 1, 0xffe4ac, 0.67)
        }
        for (x, y, r) in [
            (140.0, 118.0, 7.0), (399, 46, 5), (522, 51, 8), (350, 92, 3), (42, 90, 5), (213, 48, 6),
        ] {
            spark(x, y, r, 0xffebac)
        }
        glow(484, 111, 109, 0xffdc85, 0.65)
        skyLight(484, 111, 43)
        fill(
            [
                0, 205, 0, 120, 51, 155, 104, 125, 155, 160, 209, 137, 301, 176, 401, 120, 462, 165, 550,
                125, 612, 184, 612, 224,
            ], 0x756197)
        fill(
            [
                0, 145, 61, 137, 116, 185, 197, 160, 258, 209, 386, 182, 433, 161, 488, 189, 612, 141, 612,
                221, 0, 221,
            ], 0x494976)
        wash(206, 335, 0xae87ba, 0x544377)
        for i in 0..<13 {
            let y = 211 + Double(i) * 7
            let x = 485 + 5 * sin(Double(i) * 0.82)
            let l = 45.0 - Double(i) * 2.1
            stroke([x - l, y, x + l * 0.76, y], 0xffd5a2, 2.6, 0.76 - Double(i) * 0.043)
            stroke([101 + l, y + 4, 85 + l * 1.76, y + 4], 0xf5bce2, 1.5, 0.37)
        }
        fill([0, 179, 114, 198, 172, 221, 109, 230, 0, 239], 0x393a61)
        fill([612, 181, 532, 210, 551, 215, 612, 221], 0x393a61)
        for i in 0..<8 {
            pine(5 + Double(i) * 21, 217, 1.04 - Double(i) * 0.1, 0x38345f, 0x524878)
        }
        for (x, y, s) in [
            (12.0, 308.0, 2.08), (59, 299, 1.58), (104, 301, 0.92), (548, 302, 1.17), (589, 295, 1.78),
            (622, 301, 2.44),
        ] {
            pine(x, y, s, 0x26305c, 0x494876)
        }
        wash(297, 400, 0x734f69, 0xcf8a75)
        for y in [297.0, 317, 342, 372] {
            stroke([0, y, 612, y], 0x56394f, 3)
            stroke([0, y + 2, 612, y + 2], 0xffbd90, 1.4, 0.65)
        }
        for x in stride(from: 14.0, through: 615.0, by: 26) {
            let y = 306 + 83 * (sin(x * 8.4) * 0.5 + 0.5)
            stroke([x - 10, y, x + 19, y], 0xfec99c, 1.8, 0.35)
        }
        for x in [0.0, 306] {
            wave(x, 4, 306, 64, 0x231d43, 2.5, 1)
            for i in 0..<7 {
                let p = (Double(i) + 0.5) / 7
                let px = x + p * 306
                let py = 4 + 128 * p * (1 - p)
                let s = i % 2 == 0 ? 1.0 : 0.82
                stroke([px, py, px, py + 4], 0x362246, 3)
                glow(px, py + 9, 22, 0xff9957, 0.9)
                oval(px, py + 9, 4.8 * s, 6.1 * s, 0xffe097)
                oval(px - 0.6, py + 8, 2.3 * s, 4 * s, 0xfffce3)
            }
        }
        for (x, y, k) in [(58.0, 355.0, 1.0), (112, 364, 0.64), (558, 343, 0.83)] {
            at(x, y, k) {
                glow(0, -28, 74, 0xffb244, 0.73)
                oval(0, -1, 22, 5, 0x371f40, 0.4)
                rect(-14, -50, 28, 48, 7, 0xffc163)
                oval(0, -24, 8, 18, 0xfff2bc)
                wave(-10, -59, 20, -32, 0x402641, 3, 1)
                rect(-20, -4, 40, 7, 3, 0x432e50)
                for x in [-15.0, 15.0] { rect(x - 1.8, -49, 3.6, 48, 1.8, 0x49314b) }
                fill([-21, -47, -9, -62, 9, -62, 21, -47], 0x483050)
                rect(-22, -50, 44, 5, 2, 0x3b2948)
            }
        }
    }
    fileprivate func blossom(_ x: Double, _ y: Double, _ size: Double, _ petal: Int) {
        at(x, y, size, x * 0.12) {
            for n in 0..<5 {
                at(0, 0, 1, Double(n) * .pi * 0.4) { oval(0, -6, 4, 6, petal) }
            }
            oval(0, 0, 4, 4, 0xffb543)
        }
    }
    fileprivate func meadow() {
        wash(0, 250, 0x68c7df, 0xfff4cd)
        skyLight(381, 80, 44)
        cloud(425, 116, 0.98)
        cloud(141, 90, 1.12)
        cloud(299, 116, 0.65)
        oval(104, 265, 238, 109, 0x79c4a6)
        oval(520, 273, 244, 113, 0x61b59c)
        oval(392, 248, 195, 65, 0xaad385)
        wash(224, 400, 0x97c864, 0xffe79a)
        for side in [0.0, 612.0] {
            at(side, 0) {
                if side > 0 { c.scaleBy(x: -1, y: 1) }
                fill([0, 300, 30, 218, 59, 165, 54, 63, 68, 44, 91, 172, 54, 244, 46, 298], 0x854454)
                stroke([49, 233, 69, 181, 60, 120], 0xe6917c, 5)
                stroke([63, 157, 105, 130, 144, 59], 0x914756, 14)
                for (x, y, r) in [
                    (13.0, 135.0, 59.0), (80, 90, 59), (132, 68, 48), (180, 32, 38), (89, 8, 81),
                    (11, 18, 87),
                ] {
                    oval(x, y, r, r * 0.85, 0xe97a8f)
                    oval(x + 1, y - 12, r * 0.96, r * 0.75, 0xffadab)
                    oval(x - 3, y - 27, r * 0.78, r * 0.55, 0xffccc3)
                }
                for i in 0..<14 {
                    let x = Double(i) * 12
                    let y = 134 - x * 0.62 + 32 * sin(x * 1.9)
                    blossom(x, y, 0.56, 0xffe0cf)
                }
            }
        }
        for idx in 0..<72 {
            let x = Double((idx * 143 + idx * idx * 13) % 623)
            let y = Double((idx * 73 + idx * idx * 7) % 167) + 237
            guard x < 130 || x > 475 || y > 367 else { continue }
            let k = (y - 135) / 210
            stroke([x, y + 18 * k, x, y], 0x6b9e50, 3 * k, 0.79)
            blossom(x, y, k, [0xfffae2, 0xffad9e, 0xffd65b, 0xfffcde][idx % 4])
        }
        for (x, y) in [(180.0, 198.0), (526, 141), (88, 269), (437, 65), (155, 45)] {
            at(x, y, 1, x) { oval(0, 0, 3.5, 7, 0xffdfda) }
        }
    }
    fileprivate func sundown() {
        wash(0, 192, 0xe37987, 0xffdc8c)
        glow(146, 129, 104, 0xfff3aa, 0.76)
        oval(146, 136, 45, 45, 0xfff7bf)
        for (x, y, s) in [(12.0, 87.0, 1.3), (257, 44, 1.02), (545, 52, 1.19), (451, 108, 0.84)] {
            at(x, y, s) {
                rect(-48, 0, 96, 5, 2.5, 0xffd2ae, 0.76)
                rect(-27, -6, 58, 5, 3, 0xffddbb, 0.8)
                rect(57, 0, 18, 5, 2.5, 0xffd2ae, 0.76)
            }
        }
        for (x, y) in [(195.0, 92.0), (233, 79), (380, 131)] {
            wave(x, y, 11, -8, 0x814a59, 2.2, 1)
            wave(x + 11, y, 11, -8, 0x814a59, 2.2, 1)
        }
        wash(170, 310, 0x517b94, 0x6fcac2)
        for n in 0..<20 {
            let y = 173 + Double(n) * 5
            let x = 141 + 9 * cos(Double(n) * 4)
            let half = 38 + 25 * sin(y * 7)
            stroke([x - half, y, x + half, y], 0xffce88, 2.2, 0.94 - Double(n) * 0.028)
        }
        for idx in 0..<36 {
            let x = Double((idx * 161) % 625)
            let y = 179 + Double((idx * 47) % 105)
            stroke([x, y, x + 28, y], 0xb4e4df, 1.8, 0.68)
        }
        at(514, 183) {
            fill([-72, 0, -48, -15, -30, -16, -25, -21, 42, -15, 97, -23, 110, 0], 0x71495b)
            fill([-25, -18, -14, -119, 14, -119, 25, -18], 0xffeed5)
            fill([-22, -53, -19, -80, 19, -80, 22, -53], 0xe36252)
            rect(-22, -119, 44, 6, 2, 0x683c4f)
            rect(-15, -143, 30, 25, 4, 0x713751)
            fill([-22, -142, 0, -157, 22, -142], 0x824957)
            rect(-10, -139, 20, 16, 3, 0xffdf86)
            glow(0, -130, 38, 0xffcd63, 0.73)
            rect(-6, -39, 12, 19, 3, 0x743a4d)
        }
        wash(291, 400, 0xffce98, 0xffe7a4)
        for x in stride(from: -28.0, to: 640.0, by: 43) {
            oval(x, 289, 33, 9, 0xfff7d8)
            oval(x, 281, 32, 8, 0x92d3cb)
        }
        for idx in 0..<36 {
            let x = Double((idx * 113) % 625)
            let y = 312 + Double((idx * 37) % 82)
            oval(x, y, 2.3, 1.2, 0xe39974, 0.64)
        }
        for (x, y, k) in [(86.0, 347.0, 1.1), (552, 366, 0.86), (519, 324, 0.63)] {
            at(x, y, k, x * 0.005) {
                for n in 0..<5 {
                    at(0, 0, 1, Double(n) * .pi * 0.4) {
                        oval(0, -7.4, 6, 15, 0xe67557)
                        oval(0, -9.5, 4.8, 12, 0xff936d)
                        oval(0, -13.8, 1.5, 1.5, 0xffd48f)
                    }
                }
                oval(0, 0, 6, 6, 0xffac7b)
            }
        }
    }
}
