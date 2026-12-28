import AppKit
import CoreText
import ShadowCore

@testable import ShadowMac

// Offline film and contact sheets. The engine runs at 60 Hz throughout,
// including on frames omitted by --proof. No window capture or audio output.
@main @MainActor enum Grove {
    static let output = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
    static let studio = CatRenderer.shared!
    static let large = studio.canvas(wide: 864, high: 864)!
    static let small = studio.canvas(wide: 496, high: 496)!
    static let files = CatModel.files()
    static let sky = CGRect(x: 0, y: 0, width: 1280, height: 720)
    nonisolated static let ink: UInt32 = 0x242033
    nonisolated static let cream: UInt32 = 0xfff8e7
    nonisolated static let sun: UInt32 = 0xffce50
    static var sounds = [Int32]()
    static let shots = [215, 206, 306, 306, 214, 227, 232, 240, 187]
    static let firstPet = ["Hazel", "Stripe", "Nibbles"]
    static let secondPet = ["Crumble", "Tundra", "Honey"]
    static let wardrobe: [PetMeme] = [.ranger, .daisy, .ember]

    static func model(_ name: String) -> CatModel {
        CatModel(url: files.first { CatModel.name($0) == name }!)!
    }
    static func color(_ hex: UInt32, _ opacity: CGFloat = 1) -> CGColor {
        let c = PetFinish.rgb(hex)
        return CGColor(srgbRed: CGFloat(c.x), green: CGFloat(c.y), blue: CGFloat(c.z), alpha: opacity)
    }
    static func surface(_ scale: Int = 1) -> CGContext {
        let ctx = CGContext(
            data: nil, width: 1280 * scale, height: 720 * scale, bitsPerComponent: 8,
            bytesPerRow: 5120 * scale, space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.interpolationQuality = .high
        ctx.scaleBy(x: CGFloat(scale), y: CGFloat(scale))
        return ctx
    }
    static func save(_ c: CGContext, _ name: String) throws {
        try NSBitmapImageRep(cgImage: c.makeImage()!).representation(using: .png, properties: [:])!
            .write(to: output.appendingPathComponent(name + ".png"))
    }
    static func words(
        _ ctx: CGContext, _ text: String, _ x: Double, _ y: Double,
        _ size: Double, _ maxWidth: Double, tint: UInt32 = ink,
        weight: NSFont.Weight = .heavy, left: Bool = false, tracking: Double = 0
    ) {
        let font = NSFont.systemFont(ofSize: size, weight: weight)
        let round =
            font.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: size) } ?? font
        let caption = NSAttributedString(
            string: text,
            attributes: [
                .font: round, .kern: tracking, .foregroundColor: NSColor(cgColor: color(tint))!,
            ])
        let line = CTLineCreateWithAttributedString(caption)
        let length = CTLineGetTypographicBounds(line, nil, nil, nil)
        let k = min(1, maxWidth / max(0.01, length))
        ctx.saveGState()
        ctx.translateBy(x: left ? x : x - length * k / 2, y: y)
        ctx.scaleBy(x: k, y: k)
        ctx.textMatrix = .identity
        ctx.textPosition = .zero
        CTLineDraw(line, ctx)
        ctx.restoreGState()
    }
    static func pill(_ c: CGContext, _ r: CGRect, _ radius: Double, _ hue: UInt32, _ alpha: Double = 1) {
        c.setFillColor(color(hue, alpha))
        c.addPath(CGPath(roundedRect: r, cornerWidth: radius, cornerHeight: radius, transform: nil))
        c.fillPath()
    }
    static func spot(
        _ c: CGContext, _ x: Double, _ y: Double, _ r: Double,
        _ tint: UInt32, _ alpha: Double = 1
    ) {
        c.setFillColor(color(tint, alpha))
        c.fillEllipse(in: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r))
    }
    static func star(_ c: CGContext, _ x: Double, _ y: Double, _ r: Double, _ tint: UInt32) {
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.setFillColor(color(tint))
        c.move(to: CGPoint(x: 0, y: r))
        for _ in 0..<4 {
            c.addQuadCurve(to: CGPoint(x: r, y: 0), control: CGPoint(x: r * 0.13, y: r * 0.13))
            c.rotate(by: -.pi / 2)
        }
        c.closePath()
        c.fillPath()
        c.restoreGState()
    }
    static func gradient(_ c: CGContext, _ a: UInt32, _ b: UInt32) {
        let bar = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(a), color(b)] as CFArray, locations: nil)!
        c.drawLinearGradient(bar, start: CGPoint(x: 0, y: 0), end: CGPoint(x: 0, y: 720), options: [])
    }
    static func cloud(_ c: CGContext, _ x: Double, _ y: Double, _ k: Double) {
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.scaleBy(x: k, y: k)
        pill(c, CGRect(x: -92, y: 0, width: 184, height: 32), 16, cream)
        spot(c, -41, 25, 25, cream)
        spot(c, 3, 42, 42, cream)
        spot(c, 53, 19, 19, cream)
        c.restoreGState()
    }
    static func landscape(_ c: CGContext, night: Bool = false) {
        if night {
            gradient(c, 0x565187, 0x222337)
            for i in 0..<47 {
                let x = Double((i * 337 + 29) % 1220 + 30)
                let y = Double((i * i * 37 + i * 83 + 27) % 536 + 157)
                if i % 8 == 0 {
                    star(c, x, y, 10, 0xffe19a)
                } else {
                    spot(c, x, y, Double(1 + i % 3), cream, 0.51)
                }
            }
        } else {
            gradient(c, 0xffedc5, 0x9dd9ff)
            cloud(c, 458, 562, 0.61)
            cloud(c, 1119, 527, 1.04)
            cloud(c, 885, 411, 0.52)
        }
        let tones: [UInt32] = night ? [0x43437b, 0x363665, 0x2b2d4f] : [0x8dbbb0, 0x64a697, 0x327C79]
        for n in 0...2 {
            c.beginPath()
            c.move(to: .zero)
            let level = Double(221 - 70 * n)
            for i in 0...80 {
                let x = Double(i) * 16
                let spread = Double(n) * 2.45
                let y = level + 45 * sin(x * 0.007 + spread) + 16 * cos(x * 0.015 + spread)
                c.addLine(to: CGPoint(x: x, y: y))
            }
            c.addLine(to: CGPoint(x: 1280, y: 0))
            c.closePath()
            c.setFillColor(color(tones[n]))
            c.fillPath()
            for i in 0..<16 {
                let x = Double((i * 187 + 89 * n) % 1330 - 20)
                let h = Double((i * 47 + 31 * n) % 121 + 75)
                let y =
                    level + 45 * sin(x * 0.007 + Double(n) * 2.45) + 16 * cos(x * 0.015 + Double(n) * 2.45)
                    - 15
                if i % 3 == 0 {
                    pill(
                        c, CGRect(x: x - h * 0.17, y: y, width: h * 0.34, height: h * 0.82), h * 0.17,
                        tones[n])
                } else {
                    for k in 0..<3 {
                        let w = h * Double(4 - k) * 0.060
                        let base = y + h * Double(k) * 0.245
                        c.beginPath()
                        c.move(to: CGPoint(x: x - w, y: base))
                        c.addLine(to: CGPoint(x: x + 3, y: base + h * 0.52))
                        c.addLine(to: CGPoint(x: x + w, y: base))
                        c.closePath()
                        c.fillPath()
                    }
                }
            }
        }
    }
    static func badge(_ c: CGContext, _ title: String, _ y: Double, dark: Bool = false) {
        let span = 60 + Double(title.count) * 14
        pill(c, CGRect(x: 640 - span / 2, y: y, width: span, height: 45), 22.5, dark ? sun : ink)
        words(c, title, 640, y + 14, 20, span - 34, tint: dark ? ink : cream, weight: .bold, tracking: 2)
    }
    static func filmCard(_ c: CGContext, _ number: Int) {
        let hues: [UInt32] = [
            0xffcd58, 0xa7dcff, 0xc5dfed, 0xfce5bc, 0xffdb90, 0x242033, 0xffde98, 0xace6de, 0xffcf57,
        ]
        let dark = number == 5
        let text = dark ? cream : ink
        c.setFillColor(color(hues[number]))
        c.fill(sky)
        switch number {
        case 0, 8:
            gradient(c, 0xffbe46, 0xffde74)
            spot(c, 951, 371, 288, 0xfff2c0)
            spot(c, 951, 371, 256, 0xffe995)
            star(c, 692, 564, 19, ink)
            star(c, 1173, 388, 17, ink)
            star(c, 1089, 601, 17, 0xffa844)
            star(c, 713, 194, 12, 0xffffff)
            pill(c, CGRect(x: 76, y: 580, width: 206, height: 54), 27, ink)
            words(c, "Shadow   0.4.3", 179, 597, 23, 173, tint: cream, weight: .bold)
            if number == 0 {
                words(c, "Room", 68, 370, 168, 587, left: true, tracking: -6)
                words(c, "to roam", 70, 233, 154, 576, left: true, tracking: -4.5)
                words(c, "A pet for your spare screen", 82, 131, 36, 511, weight: .semibold, left: true)
            } else {
                words(c, "Shadow", 71, 363, 148, 571, left: true, tracking: -6)
                words(c, "90 pets. 14 families.", 80, 278, 48, 551, weight: .bold, left: true, tracking: -1)
                words(c, "For Mac and Windows", 82, 183, 35, 548, weight: .semibold, left: true)
            }
        case 1:
            landscape(c)
            words(c, "A softer", 63, 562, 79, 518, left: true, tracking: -2)
            words(c, "landing", 63, 486, 86, 537, left: true, tracking: -3)
            for (x, y, w) in [(605.0, 310.0, 590.0), (-74.0, 114.0, 578.0)] {
                let rect = CGRect(x: x, y: -38, width: w, height: y + 38)
                pill(c, rect.offsetBy(dx: 6, dy: -8), 31, ink, 0.34)
                pill(c, rect, 31, cream)
                pill(c, CGRect(x: x + 8, y: -63, width: w - 16, height: y + 3), 22, 0xffeac5)
                for (j, col) in [UInt32(0xf17171), 0xf6b522, 0x5cc28f].enumerated() {
                    spot(c, x + 33 + Double(j) * 24, y - 30, 7, col)
                }
                pill(c, CGRect(x: x + 114, y: y - 39, width: w - 170, height: 19), 10, 0xece3d7)
                for j in 0..<3 {
                    pill(
                        c,
                        CGRect(
                            x: x + 47, y: y - 120 - Double(j) * 38, width: [w * 0.64, w * 0.8, w * 0.5][j],
                            height: 16), 8, 0xd6af74, 0.47)
                }
            }
        case 2, 3:
            let titles =
                number == 2
                ? ["Pop the bubbles", "Bat the feather"] : ["Catch a butterfly", "Hide in a box"]
            let colors: [UInt32] = number == 2 ? [0xc8eaff, 0xf8cbd7] : [0xd7ebb7, 0xffde90]
            c.setFillColor(color(cream))
            c.fill(sky)
            badge(c, "FREE ROAM", 616)
            words(c, number == 2 ? "Time to play" : "Wait for it…", 640, 518, 82, 1150, tracking: -2.5)
            for j in 0...1 {
                let x = Double(j) * 618 + 30
                pill(c, CGRect(x: x, y: 32, width: 602, height: 451), 44, colors[j])
                words(c, titles[j], x + 301, 79, 36, 535, weight: .bold, tracking: -0.7)
                star(c, x + 56, 415, 12, 0xffffff)
                star(c, x + 532, 370, 9, 0xffffff)
            }
        case 4, 5, 6:
            if dark {
                landscape(c, night: true)
            } else {
                gradient(c, number == 4 ? 0xffefc2 : 0xffddcd, number == 4 ? 0xfac766 : 0xffbdb6)
            }
            badge(c, number == 6 ? "WARDROBE" : "NEW FRIENDS", 614, dark: dark)
            let title =
                number == 6 ? "Dress for the part" : number == 4 ? "Small paws" : "Big personalities"
            words(c, title, 640, 512, 81, 1160, tint: text, tracking: -2.8)
            for j in 0..<3 {
                let x = Double(j) * 411 + 229
                let names =
                    number == 4 ? firstPet : number == 5 ? secondPet : ["Copper", "Velvet", "Comet"]
                let name = names[j]
                let line =
                    number == 6 ? wardrobe[j].title : CatModel.family(named: name).rawValue.capitalized
                spot(c, x, 323, 162, 0xffffff, dark ? 0.24 : 0.47)
                words(c, name, x, 106, 42, 370, tint: text)
                words(c, line, x, 63, 24, 354, tint: text, weight: .medium)
            }
        default:
            gradient(c, 0xb7e2ed, 0x92decf)
            pill(c, CGRect(x: 73, y: 564, width: 232, height: 48), 24, ink)
            words(c, "CUSTOM MOTION", 189, 580, 19, 210, tint: cream, weight: .bold, tracking: 1.4)
            words(c, "Give them", 67, 414, 96, 550, left: true, tracking: -3.5)
            words(c, "a wave", 67, 312, 114, 541, left: true, tracking: -4)
            words(c, "Edit a pose or import a clip.", 75, 224, 34, 526, weight: .semibold, left: true)
            spot(c, 923, 394, 268, cream, 0.73)
            words(c, "Mittens", 927, 169, 35, 327)
            pill(c, CGRect(x: 81, y: 101, width: 1118, height: 8), 4, 0x2c494a, 0.44)
        }
    }

    static func accent(_ cue: PetEffect, _ sample: Int, _ gain: Double = 1) {
        guard sample >= 0 && sample < sounds.count else { return }
        for (j, v) in cue.pcm().prefix(sounds.count - sample).enumerated() {
            sounds[sample + j] += Int32(Double(v) * gain)
        }
    }

    // Read only the illustrator's layers made for this shot.
    static func layer(_ view: ToyLayer, _ ctx: CGContext) {
        for part in view.layer?.sublayers ?? [] where !part.isHidden && part.opacity > 0 {
            guard let image = part.contents as! CGImage? else { continue }
            ctx.saveGState()
            ctx.setAlpha(CGFloat(part.opacity))
            ctx.translateBy(x: part.position.x, y: part.position.y)
            ctx.concatenate(part.affineTransform())
            let box = part.bounds
            ctx.draw(
                image,
                in: CGRect(
                    x: -part.anchorPoint.x * box.width, y: -part.anchorPoint.y * box.height,
                    width: box.width, height: box.height))
            ctx.restoreGState()
        }
    }
    static func render(_ c: CGContext, _ pet: CatModel, _ p: SCPortrait, _ center: CGPoint, _ size: Double)
    {
        let w = 1.93 * size
        let width = size > 190 ? 864.0 : 496.0
        let tile = size > 190 ? large : small
        precondition(p.boneCount == 48)
        precondition(
            studio.draw(
                pet, p, on: tile, root: CGPoint(x: width * 0.50, y: width * 0.692),
                pixels: width / w, outline: !pet.hasPaleLine))
        c.draw(
            CatRenderer.image(tile)!,
            in: CGRect(x: center.x - w * 0.5, y: center.y - w * 0.308, width: w, height: w))
    }

    @MainActor final class Guest {
        let pet: CatModel
        let engine = sc_create(43)!
        let route = sc_roam_create(4082)!
        let art = RoamArt()
        let stage: CGRect
        let item: Int32
        let size: Double
        let style: PetMeme?
        let custom: Bool
        var rhythm = EffectTiming()
        var options = SCRoamOptions()
        var landed = false
        var wasFlying = false
        var finished: SCRoamFrame?
        var pose = SCPortrait()

        init(
            _ name: String, _ rect: CGRect, _ unit: Double, _ location: CGPoint,
            act: Int32 = 0, toy: SCRoamToy = SCRoamNone, jump: Bool = false,
            outfit: PetMeme? = nil, imported: CatModel? = nil
        ) {
            item = Int32(toy.rawValue)
            stage = rect
            size = unit
            style = outfit
            custom = imported != nil
            var animal = imported ?? model(name)
            if let set = outfit {
                var finish = PetFinish()
                for piece in set.pieces { finish.equip(piece, from: set) }
                animal = animal.wearing(finish)
                precondition(animal.meme == set)
            }
            pet = animal
            sc_use_model(engine, animal.motionHandle)
            options.windows = 1
            options.play = 1
            options.tricks = 1
            options.nextToy = item
            // Portraits use a close crop on a larger virtual desktop. The real
            // route retains the same clearance rules as the desktop.
            let pad = act > 0 ? unit * 1.2 : 0
            let work = SCDisplay(
                left: -pad, top: -pad, width: rect.width + 2 * pad, height: rect.height + 2 * pad)
            let anchor = SCPoint(x: location.x, y: rect.height - location.y)
            let angle = jump ? 0.78 : toy == SCRoamNone ? -0.19 : location.x < rect.width / 2 ? 0.55 : -0.55
            sc_roam_start(route, work, unit, anchor, angle)
            if jump {
                var shelf = SCRoamSurface(
                    key: 72, box: SCDisplay(left: 605, top: 410, width: 590, height: 310), perch: 1)
                sc_roam_observe(route, &shelf, 1, 0)
                sc_roam_try(route, Int32(SCRoamJump.rawValue))
            } else if act > 0 {
                sc_roam_memes(route, Int32(sc_model_species(animal.motionHandle).rawValue))
                precondition(sc_roam_try_meme(route, act) != 0)
            } else if toy != SCRoamNone {
                sc_roam_try(route, Int32((toy == SCRoamBall ? SCRoamToss : SCRoamChase).rawValue))
            }
        }
        deinit {
            sc_destroy(engine)
            sc_roam_destroy(route)
        }

        func perform(_ c: CGContext?, time: Double, frame: Int, start: Int, quiet: Bool) {
            let clock = start + frame
            let sample = clock * 400
            if custom || style != nil {
                if let look = style {
                    let q = min(1, max(0, (time - 0.35) / sc_flourish_seconds(look.kind)))
                    sc_model_flourish(
                        pet.motionHandle, look.kind, q, 1, 0.1 + time / 4,
                        look == .daisy ? 0.275 : look.heading, size, &pose)
                    if let sound = rhythm.accent(look.kind, at: q), !quiet { accent(sound, sample, 1.27) }
                } else {
                    let q = min(time / 4, 1)
                    sc_model_portrait(
                        pet.motionHandle, Int32(SCIdle.rawValue), q, 0.64 + 0.265 * sin(time * 1.57), size,
                        &pose)
                    if frame == 91 { accent(.boop, sample) }
                }
                if let c {
                    render(c, pet, pose, CGPoint(x: stage.midX, y: stage.midY), size)
                }
                return
            }
            var f = finished ?? sc_roam_advance(route, 1.0 / 60, 1.0, SCPoint(x: 617, y: 800), options)
            if finished != nil {
                f.age += 1.0 / 60
                f.phase = (f.phase + 0.90 / 240).truncatingRemainder(dividingBy: 1)
            }
            if f.meme > 0 && f.memePhase == 1 { finished = f }
            precondition(f.size == size && f.sink == 0)
            _ = sc_roam_pose(engine, f, sc_defaults(), f.age, &pose)
            if f.meme > 0 {
                var phase = 0.0
                let code = sc_motion_progress(engine, &phase)
                if let effect = rhythm.accent(code, at: phase), !quiet { accent(effect, sample, 1.44) }
            }
            if !quiet && f.item != 0 {
                if f.item == Int32(SCRoamBubbles.rawValue) && [51, 143, 248].contains(frame) {
                    accent(.bubble, sample, 1.3)
                }
                if f.item == Int32(SCRoamBox.rawValue) && [82, 229, 270].contains(frame) {
                    accent(.rustle, sample, 1.25)
                }
                if f.item == Int32(SCRoamFeather.rawValue) && [46, 194].contains(frame) {
                    accent(.flip, sample, 0.78)
                }
                if f.item == Int32(SCRoamButterfly.rawValue) && frame == 223 { accent(.twinkle, sample) }
            }
            if f.activity == SCRoamJump {
                if !wasFlying && f.air > 0.002 && !landed {
                    wasFlying = true
                    accent(.leap, sample, 0.82)
                }
                if f.contact > 0 && !landed {
                    landed = true
                    accent(.land, sample, 1.15)
                }
            }
            guard let c else { return }
            let point = CGPoint(x: f.anchor.x, y: stage.height - f.anchor.y)
            c.saveGState()
            c.translateBy(x: stage.minX, y: stage.minY)
            if item > 0 {
                c.addPath(
                    CGPath(
                        roundedRect: CGRect(origin: .zero, size: stage.size), cornerWidth: 40,
                        cornerHeight: 40, transform: nil))
                c.clip()
            }
            if f.air > 0 || f.contact > 0 || item > 0 {
                art.paint(
                    f, pose: pose, family: pet.family, root: point,
                    in: CGRect(origin: .zero, size: stage.size))
                layer(art.back, c)
            }
            render(c, pet, pose, point, size)
            if f.air > 0 || f.contact > 0 || item > 0 { layer(art.front, c) }
            c.restoreGState()
        }
    }

    static func guests(_ shot: Int) throws -> [Guest] {
        switch shot {
        case 0: return [Guest("Shadow", sky, 409, CGPoint(x: 944, y: 208), act: 17)]
        case 1: return [Guest("Copper", sky, 199, CGPoint(x: 248, y: 133), jump: true)]
        case 2, 3:
            let toys = shot == 2 ? [SCRoamBubbles, SCRoamFeather] : [SCRoamButterfly, SCRoamBox]
            let cast = shot == 2 ? ["Velvet", "Moss"] : ["Auburn", "Jun"]
            return (0...1).map { j in
                Guest(
                    cast[j], CGRect(x: 30 + j * 618, y: 32, width: 602, height: 451), 153,
                    CGPoint(x: j == 0 ? 152 : 450, y: 214), toy: toys[j])
            }
        case 4, 5:
            let names = shot == 4 ? firstPet : secondPet
            let acts: [Int32] = shot == 4 ? [45, 47, 50] : [51, 53, 55]
            return (0..<3).map { j in
                Guest(names[j], sky, 256, CGPoint(x: Double(j) * 411 + 229, y: 224), act: acts[j])
            }
        case 6:
            return ["Copper", "Velvet", "Comet"].enumerated().map { j, name in
                Guest(
                    name, CGRect(x: Double(j) * 411 + 229, y: 226, width: 0, height: 0), 235, .zero,
                    outfit: wardrobe[j])
            }
        case 7:
            let file = URL(fileURLWithPath: "Art/Creator/Mittens.shadowpet")
            let friend = try PetFile.read(file, starting: .cat).draft(files: files).model
            return [Guest("", CGRect(x: 923, y: 279, width: 0, height: 0), 347, .zero, imported: friend)]
        default: return [Guest("Shadow", sky, 403, CGPoint(x: 936, y: 213), act: 1)]
        }
    }
    static func playhead(_ ctx: CGContext, _ t: Double) {
        let x = 81 + 1118 * t
        pill(ctx, CGRect(x: 81, y: 101, width: max(1, 1118 * t), height: 8), 4, ink)
        for pos in [0.0, 0.17, 0.32, 0.45, 0.57, 0.77, 1.0] {
            ctx.saveGState()
            ctx.translateBy(x: 81 + 1118 * pos, y: 105)
            ctx.rotate(by: .pi / 4)
            pill(ctx, CGRect(x: -9, y: -9, width: 18, height: 18), 3, pos < t ? ink : cream)
            ctx.restoreGState()
        }
        spot(ctx, x, 105, 18, ink)
        spot(ctx, x, 105, 10, sun)
    }
    /// Print the same model portraits at double density for the release page.
    static func album() throws {
        let c = surface(2)
        c.setFillColor(color(cream))
        c.fill(sky)
        let names = firstPet + secondPet
        let colors: [UInt32] = [0xffd487, 0xc9ddff, 0xffc3b5, 0xc1ebe3, 0xdad1ff, 0xffdf8d]
        let turns = [0.95, -0.53, -0.31, 0.56, 0.30, -0.52]
        let sizes = [193.0, 194, 214, 217, 193, 208]
        for (i, name) in names.enumerated() {
            let who = model(name)
            let col = Double(i % 3)
            let row = Double(i / 3)
            let rect = CGRect(x: 14 + 422 * col, y: 365 - 351 * row, width: 408, height: 341)
            let cx = rect.midX
            pill(c, rect, 34, colors[i])
            spot(c, cx, rect.minY + 211, 116, cream, 0.53)
            let dx = i % 2 == 0 ? -1.0 : 1.0
            star(c, cx + dx * 138, rect.minY + 241, 14, cream)
            star(c, cx - dx * 126, rect.minY + 174, 8, cream)
            let q = who.portrait(.idle, phase: 0.163, yaw: turns[i], size: sizes[i])
            render(c, who, q, CGPoint(x: cx, y: rect.minY + 133), sizes[i])
            words(c, name, cx, rect.minY + 54, 40, 351, tracking: -0.9)
            words(c, who.family.rawValue.capitalized, cx, rect.minY + 22, 22, 320, weight: .semibold)
        }
        try save(c, "NewPets043")
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        if CommandLine.arguments.contains("--album") {
            try album()
            return
        }
        let proof = CommandLine.arguments.contains("--proof")
        let total = shots.reduce(0, +)
        sounds = Array(repeating: 0, count: total * 400)
        let c = surface()
        var start = 0
        var last: CGImage?
        for (number, duration) in shots.enumerated() {
            let actors = try guests(number)
            let base = surface()
            filmCard(base, number)
            let wallpaper = base.makeImage()!
            for frame in 0..<duration {
                let time = Double(frame) / 60.0
                let render =
                    !proof
                    || [0, 22, 48, 72, 101, 127, 145, 170, 201, 236, 267, duration - 1].contains(frame)
                try autoreleasepool {
                    if render { c.draw(wallpaper, in: sky) }
                    for (j, actor) in actors.enumerated() {
                        actor.perform(
                            render ? c : nil, time: time, frame: frame, start: start,
                            quiet: actors.count > 2 && j != number % 3)
                    }
                    if !render { return }
                    if number == 7 { playhead(c, Double(frame) / Double(duration - 1)) }
                    if !proof, let previous = last, frame < 13 {
                        let u = Double(frame + 1) / 13.0
                        let t = u * u * (3 - 2 * u)
                        c.saveGState()
                        c.addRect(sky)
                        let radius = t * 1172
                        c.addEllipse(
                            in: CGRect(
                                x: 295 - radius, y: 365 - radius, width: 2 * radius, height: 2 * radius))
                        c.clip(using: .evenOdd)
                        c.draw(previous, in: sky)
                        c.restoreGState()
                    }
                    if frame == duration - 1 { last = c.makeImage() }
                    if proof {
                        try save(c, String(format: "shot-%02d-%03d", number, frame))
                    } else {
                        FileHandle.standardOutput.write(
                            Data(bytesNoCopy: c.data!, count: c.bytesPerRow * c.height, deallocator: .none))
                    }
                }
            }
            start += duration
        }
        if !proof {
            let peak = max(1, Int(sounds.map { abs($0) }.max()!))
            let gain = min(2.4, 25100 / Double(peak))
            let pcm = sounds.map { Int16(clamping: Int(Double($0) * gain)) }
            try PetAudio.wav(pcm, rate: 24000).write(to: output.appendingPathComponent("Grove.wav"))
        }
    }
}
