import AppKit
import ShadowCore

@testable import ShadowMac

extension Scene {
    /// The chipmunk file is also distributed in the creator kit.
    func create(_ t: Double) {
        b.gradient(0x242033, 0x40335c)
        b.bloom(1247, 406, 616, 0x7069ab, 0.59)
        let saved = t >= 8.58
        let second = t >= 3.20
        let share = t >= 6.81
        let title =
            share
            ? ["Share", "your pet."]
            : (second ? ["Choose how", "they move."] : ["Bring your", "own pet."])
        let lines =
            share
            ? ["Export a .shadowpet", "and send it to a friend."]
            : (second
                ? ["Give Acorn a cat’s walk", "or a red panda’s", "branch hug."]
                : ["Drop in a GLB, OBJ", "or shared Shadow pet."])
        let begin = share ? 6.81 : second ? 3.20 : 0
        let stop = share ? 12.0 : second ? 6.81 : 3.20
        b.layer(fade(t, stop - 0.21, stop)) {
            b.c.beginTransparencyLayer(auxiliaryInfo: nil)
            b.heading(title, sub: lines, x: 95, y: 417, t: t - begin, dark: true, size: 84, max: 477)
            b.c.endTransparencyLayer()
        }
        b.sparks(222, 234, t, 26, gold, 0.14)
        b.sparks(502, 831, t + 1, 21, lilac)
        let flow: [(Double, String)] = [
            (0, "file"), (1.29, "model"), (2.94, "moves"), (4.37, "hug"),
            (5.32, "holding"), (8.58, "saved"),
        ]
        let index = flow.lastIndex(where: { $0.0 <= t })!
        let p = cast.page(flow[index].1)
        let width = 1203 + 17 * sin(0.30 * t)
        let center = point(1246, 538)
        let from = point(235, 837)
        let to = point(974, 537)
        let grab = move(from, to, ease(t, 0.47, 1.28), arc: 92)
        p.window(on: b, center: center, wide: width) {
            if index == 0 {
                cast.pose(b, "Shadow", .idle, t / 5, -0.42, point(651, 431), 307)
            } else if saved {
                cast.pose(b, "Phlox", .idle, t / 4, -0.74 + 0.49 * ease(t, 8.6, 9.61), point(647, 421), 283)
            } else {
                let together = index == 4
                let key = index >= 3 ? "Phlox" : "Acorn"
                let clip: Clip = together ? .purr : .walk
                let yaw =
                    -0.83 + 0.57 * ease(t, 1.45, 2.64) - 0.65 * ease(t, 3.19, 4.60) + 0.70
                    * ease(t, 4.75, 5.61)
                let when = together ? min(t - 5.32, clip.seconds - 0.01) : t - 1.27
                preview(p, key, "Acorn", clip, when, yaw)
            }
            if index > 0 {
                let at = point((to.x - center.x) * 862 / width + 431, 270)
                let shareSpot = cast.page("holding").at("Export pet")
                if !saved {
                    let glow = kick(t, 7.0, 7.33, 8.14)
                    b.ring(shareSpot.x, shareSpot.y, 24 + 3 * glow, 2.4, gold, glow)
                }
                b.follow(
                    t, from: at,
                    to: [
                        Cue(2.94, cast.page("model").at("Moves like"), 0.76, 38),
                        Cue(4.37, cast.page("moves").at("Move like a red panda"), 0.89),
                        Cue(5.32, cast.page("hug").at("Try Branch hug")),
                        Cue(7.38, point(shareSpot.x + 17, shareSpot.y + 16), 0.59),
                        Cue(8.58, cast.page("holding").at("Create")),
                    ])
            }
        }
        let fadeOut = fade(t, 1.27, 1.48)
        if fadeOut > 0 {
            b.layer(fadeOut) {
                b.c.translateBy(x: grab.x, y: grab.y)
                b.c.rotate(by: -0.044 * kick(t, 0.50, 0.91, 1.30))
                b.c.setShadow(offset: CGSize(width: 0, height: -6), blur: 18, color: color(ink, 0.26))
                b.box(CGRect(x: -106, y: -39, width: 251, height: 76), 23, milk)
                b.c.setShadow(offset: .zero, blur: 0, color: nil)
                b.label("Acorn.glb", -61, 12, 37, ink, weight: .bold)
                b.cursor(point(122, 19), 11, kick(t, 0.34, 0.48, 0.60))
            }
        }
    }

    func settings(_ t: Double) {
        let choose = t >= 4.35
        let progress = ease(t, 1.74, 2.51)
        let id = Int((9 + 7 * progress).rounded())
        let flow: [(Double, String)] = [
            (0, "prefs"), (1.1, "dot-\(id)"), (3.10, "dot-wide"), (3.85, "pref-dot"),
            (4.62, "in-games"), (5.58, "follow"), (6.5, "in-games"), (6.89, "crosshair"),
        ]
        let i = flow.lastIndex(where: { $0.0 <= t })!
        let p = cast.page(flow[i].1)
        let shift = ease(t, 3.8, 4.55)
        b.gradient(tint(0xfff6da, 0xd7edff, shift), tint(0xffcaa6, 0xa9aafa, shift))
        let width = 1248 + 18 * ease(t, 0, 1.6)
        let center = point(699, 541)
        b.sparks(1649, 261, t + 1, 38, milk)
        if choose {
            b.heading(
                ["Your", "call."], sub: ["Choose where to", "follow, roam or use", "a crosshair."], x: 1391,
                y: 423,
                t: t - 4.35, size: 96, max: 445)
        } else {
            b.heading(
                ["Just right."], sub: ["Size the dot and", "your pet separately.", "Pick your colors."],
                x: 1391, y: 477, t: t, size: 92, max: 426)
        }
        let dotHue = tint(gold, 0x38d7a2, ease(t, 3.1, 3.23))
        p.window(on: b, center: center, wide: width) {
            let guide = [
                Cue(1.1, cast.page("prefs").at("Cursor dot"), 0.77, 27),
                Cue(1.74, point(402, 410), 0.38, 5),
                Cue(2.51, point(533, 410), 0.77, 0),
                Cue(3.10, cast.page("dot-16").at("Inner · Mint"), 0.34),
                Cue(3.85, cast.page("dot-wide").at("Done"), 0.52, 28),
                Cue(4.62, cast.page("pref-dot").at("Games & Apps"), 0.51),
                Cue(5.58, cast.page("in-games").at("Follow in selected apps"), 0.46),
                Cue(6.5, cast.page("follow").at("Behavior"), 0.44),
                Cue(6.89, cast.page("in-games").at("Crosshair"), 0.36),
            ]
            b.follow(t, from: point(273, 194), to: guide, size: 5.6 + progress * 2.1, hue: dotHue)
        }
    }

    func menu(_ t: Double) {
        b.landscape(t, dark: true)
        let plate = cast.page("panel")
        b.heading(
            ["Keep them", "close."], sub: ["Even in the menu bar."], x: 504, y: 439, t: t, dark: true,
            size: 98, max: 615)
        b.sparks(788, 232, t, 30, gold)
        b.sparks(1143, 661, t + 2, 24, lilac)
        let s = zoom.sample(t)
        let m = cast.pet("Bandit")
        var p = SCPortrait()
        sc_model_sprint(m.motionHandle, s.phase, s.intensity, s.yaw, zoom.size, s.end, s.endPhase, &p)
        cast.render(b, m, p, at: point(s.anchor.x, s.anchor.y), size: zoom.size, line: true)
        if let y = s.repeatY, abs(y + s.anchor.y - 540) < 880 {
            cast.render(b, m, p, at: point(s.anchor.x, s.anchor.y + y), size: zoom.size, line: true)
        }
        let wide = 557.0
        let mid = point(1503, 532 - 49 * (1 - pop(t, -0.12, 0.5)))
        plate.window(on: b, center: mid, wide: wide) {
            let lay = t - 1.55
            let active = lay >= 0 && lay < Clip.purr.seconds
            let clip: Clip = active ? .purr : .idle
            let yaw = -0.29 + 0.33 * ease(t, 0.92, 1.46) - 0.4 * ease(t, 3.11, 4.0)
            cast.pose(b, "Bandit", clip, (active ? lay : t) / clip.seconds, yaw, point(200, 311), 137)
            let contact = point(201 + sin(lay * 7) * 26, 208 - 10 * cos(lay * 7))
            let stroke = move(point(317, 98), contact, kick(t, 0.52, 1.55, 5.99), arc: 12)
            b.cursor(stroke, 5.5, kick(t, 1.45, 1.57, 1.92))
        }
    }
}
