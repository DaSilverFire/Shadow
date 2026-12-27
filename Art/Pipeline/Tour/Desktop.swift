import AppKit
import ShadowCore

@testable import ShadowMac

extension Board {
    func horizon(_ y: Double, _ high: Double, _ angle: Double, _ hue: Hex) {
        c.move(to: point(-2, 1082))
        for i in (0...120) {
            let u = Double(i) / 120
            let x = 1924 * u - 2
            let v = sin(7.7 * u + angle) + 0.22 * sin(14.8 * u + angle * 2) + 0.17 * cos(20.5 * u - angle)
            c.addLine(to: point(x, y + high * v))
        }
        c.addLine(to: point(1922, 1082))
        c.closePath()
        c.setFillColor(color(hue))
        c.fillPath()
    }
    func tree(_ x: Double, _ y: Double, _ h: Double, _ hue: Hex) {
        c.saveGState()
        c.translateBy(x: x, y: y)
        c.scaleBy(x: h / 100, y: h / 100)
        box(CGRect(x: -2, y: -26, width: 4, height: 27), 2, hue)
        for i in 0..<3 {
            let base = -50 + 19 * Double(i)
            let w = 15 + 5 * Double(i)
            c.move(to: point(0, base - 48))
            c.addCurve(
                to: point(w, base), control1: point(5, base - 37), control2: point(w * 0.61, base - 13))
            c.addQuadCurve(to: point(-w, base), control: point(0, base + 6))
            c.addCurve(
                to: point(0, base - 48), control1: point(-w * 0.61, base - 13),
                control2: point(-5, base - 37))
            c.setFillColor(color(hue))
            c.fillPath()
        }
        c.restoreGState()
    }
    func landscape(_ t: Double, dark: Bool = false) {
        let k = t * 0.011
        if dark {
            gradient(0x201c39, 0x605888, point(739, 0), point(876, 1049))
            for i in 0..<129 {
                let a = Double(i)
                let x = Double(i * 1319 % 1917) + 3 * cos(0.53 * t + a)
                let y = Double((i * 1017 + i * i * 3) % 976)
                let r = 1.8 + 1.2 * sin(a * 1.3)
                disc(x, y, r, milk, 0.31 + 0.22 * cos(0.94 * t + a))
            }
        } else {
            gradient(0xffd38c, 0xffebd1, point(680, 80), point(921, 998))
            disc(1666, 329 - 3 * t, 184, 0xfff4be)
            bloom(1666, 329 - 3 * t, 372, 0xfff8d8, 0.48)
            for j in 0..<4 {
                let x = Double(j * 631 - 55) + t * (9 + Double(j % 2) * 6)
                let y = 266 + Double(j % 2) * 108
                line([point(x, y), point(x + 208, y)], 25, 0xfff5d8, 0.64)
                line([point(x + 59, y - 27), point(x + 120, y - 27)], 52, 0xfff5d8, 0.64)
            }
        }
        horizon(674, 130, 2.01 + k, dark ? 0x484368 : 0xe7ad89)
        horizon(766, 86, 4.13 - k, dark ? 0x37335c : 0xab9c88)
        let distant: Hex = dark ? 0x2b2a49 : 0x638d83
        horizon(862, 70, 0.67 + k, distant)
        for j in 0..<39 {
            let f = Double(j)
            tree(f * 52, 891 + 52 * cos(f * 0.7), 130 + 46 * sin(1.56 * f), distant)
        }
        let front: Hex = dark ? 0x17172d : 0x336463
        horizon(1005, 68, 4.7 - k, front)
        for j in 0..<13 {
            let f = Double(j)
            tree(f * 155, 1090 + 54 * sin(f * 1.51), 163 + 125 * abs(cos(f * 2.37)), front)
        }
        for j in [-1.0, 1.0] {
            let x = 960 + j * 874
            tree(x, 1080, 491, front)
            tree(x - j * 121, 1080, 343, front)
        }
    }
    func paper(_ r: CGRect, _ radius: Double, _ tone: Hex, shadow: Double = 0.16) {
        c.saveGState()
        c.setShadow(offset: CGSize(width: 0, height: -14), blur: 34, color: color(0x291a41, shadow))
        box(r, radius, tone)
        c.restoreGState()
    }
    func buttons(_ p: CGPoint) {
        for (i, hue) in [0xff675d, 0xffc23e, 0x3ac97e].enumerated() {
            disc(p.x + 31.5 * Double(i), p.y, 10.5, Hex(hue))
        }
    }
    func printPicture(_ x: Double, _ y: Double, _ index: Int, _ t: Double) {
        // An invented postcard for the film's demonstration desktop.
        layer {
            c.translateBy(x: x, y: y)
            let box = CGRect(x: 0, y: 0, width: 709, height: 414)
            c.addPath(path(box, 20))
            c.clip()
            let dark = index == 1
            let sun: Hex = dark ? 0xffeeb1 : 0xfff8d8
            boxPanel(box, dark ? 0x535087 : 0xfda181)
            let sx = dark ? 543.0 : 172.0
            disc(sx, 132, 68, sun)
            if dark {
                disc(sx - 26, 108, 56, 0x535087)
                for i in 0..<54 {
                    let q = Double(i)
                    let x = Double((i * 173) % 709)
                    let y = Double((i * i * 19) % 214)
                    if hypot(x - sx, y - 132) > 95 { disc(x, y, 2, sun, 0.65 + 0.28 * sin(t + q)) }
                }
                shine(241, 94, 10, sun)
            } else {
                line([point(291, 104), point(382, 104)], 16, 0xffdac5)
                line([point(376, 104), point(409, 104)], 37, 0xffdac5)
                line([point(430, 106), point(461, 106)], 12, 0xffdac5)
            }
            @MainActor func mountain(
                _ start: Double, _ base: Double, _ width: Double, _ high: Double, _ tone: Hex
            ) {
                let path = CGMutablePath()
                path.move(to: point(start, base))
                path.addLine(to: point(start + width * 0.41, base - high * 0.89))
                path.addLine(to: point(start + width * 0.47, base - high * 0.85))
                path.addLine(to: point(start + width * 0.55, base - high))
                path.addLine(to: point(start + width * 0.59, base - high * 0.91))
                path.addLine(to: point(start + width, base))
                path.closeSubpath()
                c.addPath(path)
                c.setFillColor(color(tone))
                c.fillPath()
                c.saveGState()
                c.addPath(path)
                c.clip()
                c.move(to: point(start, base - high * 1.2))
                c.addLine(to: point(start + width, base - high * 1.2))
                for i in 0...22 {
                    let x = 1 - Double(i) / 22
                    c.addLine(to: point(start + width * x, base - high * (0.67 + 0.07 * cos(54 * x))))
                }
                c.setFillColor(color(sun, 0.83))
                c.fillPath()
                c.restoreGState()
            }
            mountain(173, 289, 589, 199, dark ? 0x8b81b7 : 0xb06476)
            mountain(-138, 312, 619, 154, dark ? 0x423d71 : 0x965065)
            boxPanel(CGRect(x: -2, y: 272, width: 748, height: 161), dark ? 0x8e90c5 : 0xfad1a7)
            for i in 0..<17 {
                let u = Double(i)
                let xx = sx + 54 * sin(u * 2.25 + 0.61 * t)
                line(
                    [point(xx - u * 1.75, 276 + 8 * u), point(xx + 17 + u * 1.75, 276 + 8 * u)], 3.5, sun,
                    0.65)
            }
            let forest: Hex = dark ? 0x29284b : 0x573450
            for i in 0..<8 {
                let u = Double(i)
                tree(563 + u * 29, 417 - 6 * u, 118 + 16 * u + 72 * cos(1.7 * u), forest)
                tree(u * 29, 414, 132 - 16 * u + 45 * sin(1.3 * u), forest)
            }
            boxPanel(CGRect(x: -2, y: 400, width: 789, height: 40), forest)
        }
    }
    func boxPanel(_ r: CGRect, _ tone: Hex) {
        c.setFillColor(color(tone))
        c.fill(r)
    }
}

/// A desktop-sized input replay with an illustrative notes window and a
/// scrollable stack of postcards. The pet and its seat use the actual engine.
@MainActor final class DeskTake {
    static let magnify = 1.8
    let actor: PointerTake
    let keyboard = Keyboard(frame: .zero)
    let splashes = PointerMark(frame: .zero)
    let words = "Leave a seat for Shadow."
    let field = CGRect(x: 288, y: 728, width: 597, height: 89)
    var seat: SCPoint?
    var typed = 0
    init(_ cast: Players) {
        let m = Self.magnify
        actor = PointerTake(cast.pet("Shadow"), point(1230 / m, 684 / m), width: 1920 / m, height: 1080 / m)
    }

    // Render the vector layers below the animal without needing a display.
    func floorArt(_ b: Board) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        let root = actor.output.anchor
        keyboard.show(actor.pose, at: point(root.x, -root.y))
        splashes.update(actor.output) { point($0.x, -$0.y) }
        b.layer {
            b.c.scaleBy(x: 1, y: -1)
            for view in [keyboard as NSView, splashes] {
                for l in view.layer?.sublayers ?? [] where !l.isHidden && l.opacity > 0 {
                    b.layer(Double(l.opacity)) {
                        b.c.translateBy(x: l.position.x, y: l.position.y)
                        b.c.concatenate(l.affineTransform())
                        for case let part as CAShapeLayer in l.sublayers ?? []
                        where !part.isHidden && part.opacity > 0 {
                            part.render(in: b.c)
                        }
                    }
                }
            }
        }
    }
    func location(_ t: Double) -> CGPoint {
        var p = point(1230, 684)
        p = move(p, point(334, 501), ease(t, 0.05, 1.47), arc: 127)
        p = move(p, point(333, 610), ease(t, 2.01, 2.54), arc: -5)
        p = move(p, point(1417, 577), ease(t, 3.14, 4.19), arc: 75)
        p = move(p, point(1393, 314), ease(t, 5.55, 6.07), arc: 13)
        p = move(p, point(1252, 418), ease(t, 6.33, 7.05), arc: 28)
        p = move(p, point(495, 775), ease(t, 7.22, 8.24), arc: 23)
        return p
    }
    func seek(_ n: Int) {
        while actor.tick < n {
            actor.tick += 1
            let f = actor.tick
            let t = Double(f) / 60
            let m = Self.magnify
            let pos = location(t)
            let p = point(pos.x / m, pos.y / m)
            let click = [95, 161, 369, 504].contains(f)
            let down =
                (369..<426).contains(f) || (95..<103).contains(f) || (161..<168).contains(f)
                || (504..<511).contains(f)
            let scroll = (270..<283).contains(f) ? 19.0 : 0
            typed = Int(clamp((t - 8.54) / 2.85) * Double(words.count))
            sc_tell(actor.engine, SCWorld(tricks: 0, music: 0, tired: 0, typed: UInt32(typed)))
            if typed >= 3 {
                if seat == nil {
                    let area = field.applying(CGAffineTransform(scaleX: 1 / m, y: 1 / m))
                    seat = WritingField.box(area).seat(
                        root: actor.output.anchor, pointer: SCPoint(x: p.x, y: p.y),
                        size: actor.options.size, screen: actor.input.screen, nearText: true)
                }
                if let seat { sc_make_room(actor.engine, seat) }
            }
            actor.step(p, down: down, press: click ? 1 : 0, scroll: scroll)
        }
        if n == 719 { precondition(seat != nil && typed == words.count) }
    }

    func paint(_ b: Board, _ cast: Players, _ t: Double) {
        b.landscape(t)
        let focus = ease(t, 7.1, 8.2)
        let match =
            t < 3.03 ? "Every click gets a paw." : t < 7.28 ? "Scroll, drag and roll." : "Room to type."
        let r = t < 3.03 ? 0.0 : t < 7.28 ? 3.03 : 7.28
        b.layer(ease(t, r, r + 0.26)) {
            b.label(match, 960, 160 + 16 * (1 - ease(t, r, r + 0.3)), 83, ink, weight: .heavy, center: true)
        }
        let slide = ease(t, 6.33, 7.05)
        func pictures() {
            b.layer {
                b.c.translateBy(x: 1023 - 141 * slide, y: 266 + 104 * slide)
                b.paper(CGRect(x: 0, y: 0, width: 759, height: 527), 35, milk, shadow: 0.21)
                b.buttons(point(47, 46))
                b.label("Postcards", 379, 58, 32, ink, weight: .bold, center: true)
                let lift = ease(t, 4.50, 4.96) * 443
                b.c.addPath(b.path(CGRect(x: 25, y: 88, width: 709, height: 414), 20))
                b.c.clip()
                b.printPicture(25, 88 - lift, 0, t)
                if lift > 0 { b.printPicture(25, 531 - lift, 1, t) }
            }
        }
        func note() {
            b.paper(CGRect(x: 212, y: 284, width: 748, height: 611), 37, 0xfffcf4)
            b.buttons(point(258, 327))
            b.label("Weekend plans", 291, 420, 58, ink, weight: .heavy)
            for (i, s) in ["Pack the snacks", "Pick a trail"].enumerated() {
                let y = 501 + 109 * Double(i)
                let a = i == 0 ? 1.575 : 2.68
                let v = ease(t, a, a + 0.17)
                b.ring(333, y, 26, 4, tint(0xd9cbc7, 0x258479, v))
                b.disc(333, y, 26 * v, 0x258479)
                b.layer(v) {
                    b.line([point(321, y), point(330, y + 9), point(346, y - 9)], 5.4, milk)
                }
                b.label(s, 387, y + 14, 40, tint(ink, 0x72646a, v), weight: .semibold)
                b.line([point(288, y + 55), point(879, y + 55)], 2, ink, 0.08)
            }
            b.box(field.insetBy(dx: -4, dy: -4), 23, 0x34867e, focus * ease(t, 8.35, 8.43))
            b.box(field, 19, 0xf4eee5)
            let content = String(words.prefix(typed))
            if t < 8.4 {
                b.label("Add a note", 316, 787, 37, 0x9d9290, weight: .regular)
            } else {
                if !content.isEmpty { b.label(content, 316, 787, 36, ink, weight: .medium, track: 0) }
                if t < 11.4 || t > 11.79 {
                    let face = NSFont.systemFont(ofSize: 36, weight: .medium)
                    let font = NSFont(descriptor: face.fontDescriptor.withDesign(.rounded)!, size: 36)!
                    let len = (content as NSString).size(withAttributes: [.font: font]).width
                    b.box(CGRect(x: 318 + len, y: 749, width: 3, height: 44), 1, 0x318075)
                }
            }
        }
        if t < 8.4 {
            note()
            pictures()
        } else {
            pictures()
            note()
        }
        let p = location(t)
        let m = Self.magnify
        b.layer {
            b.c.scaleBy(x: m, y: m)
            floorArt(b)
            actor.draw(b, cast)
        }
        if typed == 0 { b.cursor(p, 10.8, actor.input.held == 0 ? 0 : 0.5) }
    }
}
