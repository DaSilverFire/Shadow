import Foundation

/// Two quiet, locally made sound effects. A little pressure, a rough vibrating
/// source and three changing resonances give a short yap. Breath alone for the
/// huffs in the play bow. Generate once, and only if sound has been turned on.
enum PuppyVoice {
    private static let rate = 24_000.0

    private struct Resonance {
        var a = 0.0, b = 0.0
        mutating func sample(_ source: Double, center: Double, width: Double) -> Double {
            let r = exp(-Double.pi * width / rate)
            let c = 2 * Double.pi * center / rate
            let next = 2 * r * cos(c) * a - r * r * b + source * (1 - r) * sin(c)
            b = a
            a = next
            return a
        }
    }

    static func wav(bark: Bool, dog: String, speed: Double) -> Data {
        let voice: Double
        switch dog {
        case "Bruno": voice = 0.72
        case "Frankie", "Pretzel": voice = 1.11
        case "Schnitzel", "Flynn": voice = 1.04
        case "Onyx": voice = 0.86
        case "Skye": voice = 1.02
        case "Kodiak": voice = 0.77
        case "Koda": voice = 0.86
        case "Pepper": voice = 1.06
        case "Sunny": voice = 0.91
        case "Ranger": voice = 0.81
        case "Dash": voice = 0.955
        case "Bean": voice = 0.901
        case "Yuzu": voice = 1.071
        case "Fifi": voice = 1.16
        default: voice = 1.0
        }
        // Follow the jaw beats without shifting pitch as the animation rate changes.
        let tempo = min(2, max(0.5, speed))
        let length = Int(rate * (bark ? 0.96 : 1.66) / tempo)
        var samples = [Double](repeating: 0, count: length)
        var seed: UInt32 = 0x836b1
        func noise() -> Double {
            seed = 1664525 &* seed &+ 1013904223
            return Double(seed) / 2147483648 - 1
        }
        func pulse(at: Double, seconds: Double, pitch: Double, strength: Double) {
            var throat = Resonance(), muzzle = Resonance(), air = Resonance()
            var cycle = 0.0, jitter = 0.0, last = 0.0, flutter = 0.0
            let startFrame = Int(at * rate / tempo)
            let count = min(length - startFrame, Int(seconds * rate / max(0.86, tempo)))
            for j in 0..<count {
                let u = Double(j) / Double(count), t = Double(j) / rate
                let open = exp(-pow((u - 0.265) * 4.2, 2))
                let start = min(1, u * (bark ? 8.7 : 5.6))
                let envelope = start * pow(1 - u, bark ? 1.65 : 1.36) * min(1, (1 - u) * 6)
                let breath = noise()
                flutter += (breath - flutter) * 0.07
                let fundamental = pitch * voice * (0.86 + 0.37 * open - 0.27 * u + jitter + 0.05 * sin(159 * t))
                cycle += fundamental / rate
                if cycle >= 1 {
                    cycle -= 1
                    jitter = noise() * 0.083
                }
                let voiced = pow(max(0, sin(cycle * 2 * .pi)), 3.0)
                let raw = bark ? voiced * (1 + 0.6 * flutter) + breath * (0.055 + 0.25 * u)
                    : 0.24 * breath + flutter * 0.64 + 0.135 * voiced * open
                let source = raw - (bark ? 0.81 : 0.05) * last
                last = raw
                let a = throat.sample(source, center: (588 + 290 * open) * voice, width: bark ? 306 : 530)
                let b = muzzle.sample(source, center: (1198 + 332 * open) * sqrt(voice), width: 481)
                let c = air.sample(source, center: 2640 - 525 * u, width: 740)
                let color = bark ? 1.12 * a + 0.67 * b + 0.21 * c : 1.14 * a + 0.63 * b + 0.13 * c
                let value = bark ? tanh(6.4 * color) : color
                samples[startFrame + j] += value * envelope * strength
            }
        }
        if bark {
            pulse(at: 0.119, seconds: 0.27, pitch: 403, strength: 1)
            pulse(at: 0.482, seconds: 0.31, pitch: 355, strength: 0.83)
        } else {
            pulse(at: 0.18, seconds: 0.197, pitch: 185, strength: 0.90)
            pulse(at: 0.469, seconds: 0.235, pitch: 203, strength: 1)
            pulse(at: 0.96, seconds: 0.178, pitch: 196, strength: 0.74)
            pulse(at: 1.21, seconds: 0.251, pitch: 179, strength: 0.84)
        }
        let gain = (bark ? 3120.0 : 1450.0) / max(0.001, samples.map(abs).max() ?? 1)
        return PetAudio.wav(samples.map { Int16(($0 * gain).rounded()) }, rate: Int(rate))
    }
}
