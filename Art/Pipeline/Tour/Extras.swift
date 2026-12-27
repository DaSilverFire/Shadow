import AppKit
import ShadowCore

@testable import ShadowMac

/// The native cues and their frame timings keep the soundtrack in step with the toys.
@MainActor enum Foley {
    static func export(_ path: URL) throws {
        try FileManager.default.createDirectory(at: path, withIntermediateDirectories: true)
        for item in PetEffect.allCases {
            try PetAudio.wav(item.pcm(), rate: 24000).write(to: path.appendingPathComponent("\(item).wav"))
        }
        let pet = Players(path).pet("Shadow")
        try PetAudio.purr(pet, speed: 1)!.write(to: path.appendingPathComponent("purr.wav"))
        try PuppyVoice.wav(bark: true, dog: "Biscuit", speed: 1).write(
            to: path.appendingPathComponent("puppy.wav"))
        try WildVoice.wav(.trill, pet: "Jun", speed: 1)!.write(to: path.appendingPathComponent("hug.wav"))
        try WildVoice.wav(.patter, pet: "Bandit", speed: 1)!.write(
            to: path.appendingPathComponent("patter.wav"))
        var cues = ""
        for (wear, time) in [(PetMeme.fierce, 30.10), (.bin, 30.26), (.buffet, 33.10), (.heist, 33.26)] {
            var sequence = EffectTiming()
            let duration = sc_flourish_seconds(wear.kind)
            for i in 0...240 {
                let u = Double(i) / 240
                if let sound = sequence.accent(wear.kind, at: u) {
                    cues += "\(time+u*duration) \(sound) \(wear.family == .redPanda ? -0.48:0.48)\n"
                }
            }
        }
        try cues.write(to: path.appendingPathComponent("cues.txt"), atomically: true, encoding: .utf8)
    }
}

/// A companion clip for comparing the same launch, release, wait cursor
/// and release on six very different tails. Use production CALayer contents.
@MainActor enum WheelDemo {
    static func paint(_ path: URL, proof: Bool) throws {
        let cast = Players(path)
        let names = ["Shadow", "Biscuit", "Radar", "Thistle", "Jun", "Bandit"]
        let palette: [Hex] = [0xffde7b, 0xffbfac, 0xc2dec4, 0xe9cdff, 0xffba76, 0xa9d5ec]
        let actors = names.map { LoadingTake(cast.pet($0)) }
        let b = Board(proof ? 1152 : 1920, proof ? 648 : 1080)
        for n in 0..<480 {
            try autoreleasepool {
                let t = Double(n) / 60
                let running = (t >= 0.57 && t < 4.12) || (t >= 4.97 && t < 7.29)
                for actor in actors { actor.step(running, spin: t >= 4.97) }
                if n == 281 || n == 479 {
                    precondition(actors.allSatisfy { !$0.chase.active })
                }
                if proof
                    && ![
                        0, 29, 38, 42, 45, 49, 53, 58, 64, 85, 139, 215, 247, 254, 260, 268, 282, 322, 354,
                        397, 440, 479,
                    ].contains(n)
                {
                    return
                }
                b.fill(ink)
                for (i, actor) in actors.enumerated() {
                    let x = Double(i % 3) * 640 + 320
                    let y = Double(i / 3) * 540 + 270
                    b.layer {
                        let area = CGRect(x: x - 320, y: y - 270, width: 640, height: 540)
                        b.c.clip(to: area)
                        b.boxPanel(area, palette[i])
                        b.disc(x, y - 19, 196, 0xfff8eb, 0.41)
                        b.c.translateBy(x: x, y: y - 19)
                        b.c.scaleBy(x: 1, y: -1)
                        actor.paint(b.c, point: .zero, diameter: 660)
                    }
                    let radius = 7.2 * ease(actor.chase.spread, 0.71, 0.97)
                    if radius > 0.34 { b.cursor(point(x, y - 19), radius) }
                    b.label(names[i], x, y + 225, 39, ink, weight: .heavy, center: true)
                }
                if proof {
                    try b.save(path.appendingPathComponent("wheel-\(String(format:"%03d",n)).png"))
                } else {
                    try FileHandle.standardOutput.write(contentsOf: b.buffer())
                }
            }
        }
    }
}

/// The second pass samples the live engine at 240 Hz and plays it at
/// 60 fps so every moment of the release and reunion can be inspected.
@MainActor enum SlowMotion {
    static func paint(_ path: URL, proof: Bool) throws {
        let cast = Players(path)
        let names = ["Shadow", "Jun"]
        let pets = names.map { LoadingTake(cast.pet($0)) }
        let b = Board(proof ? 1152 : 1920, proof ? 648 : 1080)
        for i in 0..<720 {
            try autoreleasepool {
                let t = Double(i) / 60
                let slow = i >= 240
                let on = (t > 0.37 && t < 2.88) || (t > 4.42 && t < 9.10)
                for a in pets { a.step(on, dt: slow ? 1 / 240 : 1 / 60) }
                if i == 239 || i == 719 { precondition(pets.allSatisfy { !$0.chase.active }) }
                if proof && i % 27 != 0 { return }
                b.fill(0xffd859)
                b.boxPanel(CGRect(x: 960, y: 0, width: 960, height: 1080), 0xb3deda)
                for (k, a) in pets.enumerated() {
                    let x = 480.0 + Double(k) * 960
                    b.disc(x, 528, 364, 0xfffcf4, 0.42)
                    b.layer {
                        b.c.translateBy(x: x, y: 528)
                        b.c.scaleBy(x: 1, y: -1)
                        a.paint(b.c, point: .zero, diameter: 1324)
                    }
                    b.label(names[k], x, 1000, 63, ink, weight: .heavy, center: true)
                }
                b.box(CGRect(x: 776, y: 62, width: 368, height: 81), 40, ink)
                b.label(
                    slow ? "Quarter speed" : "Real time", 960, 117, 42, milk, weight: .bold, center: true)
                if proof {
                    try b.save(path.appendingPathComponent("slime-\(String(format:"%03d",i)).png"))
                } else {
                    try FileHandle.standardOutput.write(contentsOf: b.buffer())
                }
            }
        }
    }
}
