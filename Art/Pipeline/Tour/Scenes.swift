import AppKit
import ShadowCore

@testable import ShadowMac

extension Scene {
    func welcome(_ t: Double) {
        b.gradient(0xffeaa2, 0xffbb44)
        let foot = point(1354, 795 + 157 * (1 - pop(t, -0.21, 0.58)))
        let w = 0.82 + 0.18 * pop(t, -0.16, 0.68)
        b.sun(point(1375, 521), 410 * w, t, 0xffedaf)
        let first = point(69, 702)
        let second = point(970, 410)
        let third = point(1095, 555)
        var dot = move(first, second, ease(t, -0.14, 0.87), arc: 226)
        dot = move(dot, third, ease(t, 0.94, 1.72), arc: 50)
        dot = move(dot, point(931, 679), ease(t, 1.99, 2.83), arc: 27)
        dot = move(dot, point(986, 432), ease(t, 3.05, 3.8), arc: 18)
        let y = ease(t, -0.36, 0.20)
        b.layer(y) {
            b.label("Shadow", 124, 550 + 40 * (1 - y), 208, ink, weight: .heavy, maxWidth: 793)
        }
        let k = ease(t, 0.35, 0.85)
        b.layer(k) {
            b.label("A pet for your pointer.", 134, 643 + 28 * (1 - k), 61, ink, weight: .semibold)
        }
        b.sparks(257, 306, t, 40 * w, milk, -0.19)
        b.sparks(1634, 221, t + 2, 30 * w, milk, 0.2)
        b.shine(1227, 904, 21 * w, milk)
        let yaw = -0.68 + 0.51 * ease(t, 0.18, 1.39) - 0.49 * ease(t, 2.1, 2.84) + 0.36 * ease(t, 2.95, 3.9)
        let clip: Clip = t > 1.77 && t < 1.77 + Clip.left.seconds ? .left : .idle
        let phase = clip == .left ? (t - 1.77) / clip.seconds : t / clip.seconds
        cast.pose(b, "Shadow", clip, phase, yaw, foot, 633 + 5 * t)
        b.rays(third, clamp((t - 1.91) / 0.43), milk, 1.21)
        b.cursor(dot, 21, kick(t, 1.77, 1.92, 2.13))
    }

    func loading(_ t: Double, _ frame: Int) {
        b.gradient(0x312b50, 0x1e192b)
        b.bloom(1360, 494, 640, 0x9882ff, 0.39)
        b.disc(1332, 528, 359 + 4 * sin(1.9 * t), 0xc6bffb, 0.91)
        b.heading(
            ["Worth", "the wait."],
            sub: ["Watch for two tricks", "when an app opens", "or the cursor is busy."],
            x: 157, y: 419, t: t, dark: true, size: 121, max: 673)
        b.sparks(858, 253, t, 26, gold, 0.22)
        b.sparks(1710, 854, t + 3, 32, lilac)
        while tick < frame {
            tick += 1
            let time = Double(tick) / 60
            wait.step((time > 0.2 && time < 3.25) || (time > 3.92 && time < 5.53), spin: time >= 3.92)
        }
        b.layer {
            b.c.translateBy(x: 1332, y: 528)
            b.c.scaleBy(x: 1, y: -1)
            wait.paint(b.c, point: .zero, diameter: 1210)
        }
        let radius = 15 * ease(wait.chase.spread, 0.71, 0.97)
        if radius > 0.5 { b.cursor(point(1332, 531), radius) }
    }

    func roster(_ t: Double) {
        let names = ["Shadow", "Biscuit", "Radar", "Thistle", "Jun", "Bandit"]
        let tags = ["Cats", "Dogs", "Foxes", "Rabbits", "Red pandas", "Raccoons"]
        let times = [0, 1.18, 2.37, 3.56, 4.80, 6.24]
        let colors: [Hex] = [0xffdea0, 0xffbfaa, 0xf4bead, 0xe3c4ff, 0xffbfa4, 0x9fdae4]
        let index = times.lastIndex(where: { $0 <= t })!
        let age = t - times[index]
        let accent = tint(colors[max(0, index - 1)], colors[index], ease(age, 0, 0.42))
        b.gradient(0xfff9ee, accent, point(0, 320), point(1820, 1270))
        b.sparks(169, 256, t, 34, 0xff947e)
        b.heading(
            ["44 pets.", "Six families."], sub: ["Pick a face to bring", "a new friend home."],
            x: 98, y: 485, t: t, size: 89, max: 478)
        let p = cast.page("home-" + names[index])
        let center = point(1245 + 112 * (1 - pop(t, -0.12, 0.72)), 539)
        p.window(on: b, center: center, wide: 1198 + 15 * sin(t * 0.36)) {
            let yaw = -0.65 + 0.51 * ease(age, 0, 0.81) - 0.22 * ease(age, 0.9, 1.5)
            let clip: Clip = index == 5 ? .purr : (index == 3 ? .listen : .idle)
            let size = [301.0, 299, 279, 282, 280, 281][index]
            cast.pose(
                b, names[index], clip, (age + 0.16) / clip.seconds, yaw, point(656, 431),
                size * (0.86 + 0.14 * pop(age, 0, 0.29)))
            let track = names.indices.dropFirst().map { i in
                Cue(times[i], cast.page("home-" + names[i - 1]).at(tags[i]), 0.54)
            }
            b.follow(t, from: point(315, 339), to: track)
        }
    }

    func mischief(_ t: Double) {
        let second = t >= 3
        let u = second ? t - 3 : t
        let a = second ? "Saffron/buffet" : "Jun/fierce"
        let d = second ? "Nutmeg/heist" : "Bandit/bin"
        b.gradient(second ? 0xd2f1be : 0xffdfac, second ? 0x91ddbe : 0xffbb7e)
        b.layer {
            let split = 964 - 39 * sin(t * 1.6)
            b.c.move(to: point(split + 56, 0))
            b.c.addLine(to: point(1920, 0))
            b.c.addLine(to: point(1920, 1080))
            b.c.addLine(to: point(split - 56, 1080))
            b.c.closePath()
            b.c.clip()
            b.gradient(second ? 0xffcbc7 : 0xbadfff, second ? 0xff9a98 : 0x9eaff5)
        }
        let title = second ? "Who took the cookie?" : "Costumes with character."
        b.label(title, 960, 166, 89, ink, weight: .heavy, center: true)
        for (j, key) in [a, d].enumerated() {
            let at = Double(j)
            let x = 495 + 917 * at
            let pet = cast.pet(key)
            let length = sc_flourish_seconds(pet.meme!.kind)
            let f = clamp((u - 0.10 - at * 0.16) / length)
            let yaw = (0.38 + 0.10 * cos(1.97 * t)) * (1 - 2 * at)
            b.disc(x, 543, 313 + 4 * cos(t * 2.8 + at), milk, 0.34)
            b.sparks(x - 304 + 597 * at, 346, t + at, 31, milk)
            cast.pose(
                b, key, .idle, 0.15 + u / 4, yaw, point(x, 748 + 72 * (1 - pop(u, -0.08, 0.3))), 536,
                action: f)
            b.label(pet.meme!.title, x, 965, 55, ink, weight: .bold, center: true)
        }
    }

    func preview(_ p: Plate, _ key: String, _ title: String, _ clip: Clip, _ t: Double, _ yaw: Double) {
        let box = p.fields["Preview of " + title]!
        let phase = t / clip.seconds
        let stamp = StudioPreview.image(
            cast.pet(key), clip: clip, yaw: yaw, pixels: 824, phase: phase - floor(phase))!
        b.image(stamp, box)
    }

    func studio(_ t: Double) {
        b.gradient(0xfff6e6, 0xf9b6a2)
        b.heading(
            ["Make it", "yours."],
            sub: ["Start with the plus.", "Pick a coat and", "try on an outfit."],
            x: 1350, y: 402, t: t, size: 91, max: 501)
        b.sparks(1669, 258, t, 34, milk)
        let cues: [(Double, String, String)] = [
            (0.0, "home-Shadow", "Create a cat"), (0.69, "build", "Black smoke"),
            (1.57, "smoke", "Outfit"), (2.16, "outfit", "In bloom"),
            (2.87, "meadow", "Stargazer"), (3.60, "stars", "Turn right"),
            (4.30, "turned", "Create"), (5.34, "my-cat", ""),
        ]
        let index = cues.lastIndex(where: { $0.0 <= t })!
        let p = cast.page(cues[index].1)
        let track = cues.indices.dropLast().map { i in
            Cue(cues[i + 1].0, cast.page(cues[i].1).at(cues[i].2), i == 0 ? 0.59 : 0.45, 9)
        }
        p.window(on: b, center: point(677, 540 + 61 * (1 - pop(t, 0, 0.52))), wide: 1236) {
            let key = index >= 5 ? "Atlas/smoke/Stargazer" : index == 4 ? "Atlas/smoke/In bloom"
                : index >= 2 ? "Atlas/smoke" : "Shadow"
            if index == 0 || index == 7 {
                cast.pose(b, key, .idle, t / 4, -0.4 + 0.15 * sin(t * 2), point(651, 427), 301)
            } else {
                let yaw = -0.42 + 0.08 * ease(t, 1.57, 1.81) - 0.28 * ease(t, 2.16, 2.54)
                    + (.pi / 6) * ease(t, 4.30, 4.62)
                preview(p, key, "My cat", index <= 2 ? .sit : .idle, t, yaw)
            }
            b.follow(t, from: point(261, 392), to: track)
        }
    }

    func room(_ t: Double, _ frame: Int) {
        b.gradient(0x514872, 0x1e192d)
        b.bloom(854, 594, 969, 0xa7a2fb, 0.41)
        let v = ease(t, 0, 0.39)
        b.layer(v) {
            b.label(
                "A quick game of fetch.", 960, 121 + 22 * (1 - v), 70, milk, weight: .heavy, center: true)
        }
        b.sparks(1622, 217, t, 35, gold)
        b.sparks(235, 857, 2 + t, 28, lilac, 0.18)
        fetch.seek(frame)
        let p = cast.page(frame < FetchTake.mouseFrame ? "room" : "room-mouse")
        p.window(on: b, center: point(960, 594), wide: 1300 + 38 * sin(t * 0.5)) {
            fetch.paint(b, cast)
        }
    }
}
