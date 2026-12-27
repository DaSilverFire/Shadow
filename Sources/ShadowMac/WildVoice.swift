import Foundation

/// Soft, local Foley for the two new families. Beats follow the live call or
/// nuzzle, while the pitch stays independent of playback speed.
enum WildVoice {
    static func wav(_ voice: Soundboard.Voice, pet: String, speed: Double) -> Data? {
        let rate = 24_000.0
        let tempo = min(2, max(0.5, speed))
        let calling = voice == .sniff || voice == .yip
        let length = Int(rate * (calling ? 1.10 : 2.18) / tempo)
        var signal = [Double](repeating: 0, count: length)
        var seed: UInt32 = 0x39a285
        let pitch: Double
        switch pet {
        case "Dune", "Button": pitch = 1.115
        case "Frost", "Cloud": pitch = 1.06
        case "Cinder", "Maple": pitch = 0.884
        default: pitch = 1
        }
        func note(_ at: Double, _ duration: Double, _ hz: Double, _ gain: Double) {
            let first = Int(at * rate / tempo)
            let count = min(length - first, Int(duration * rate / max(0.83, tempo)))
            guard count > 0 else { return }
            var low = 0.0, smooth = 0.0, wave = 0.0, last = 0.0
            for j in 0..<count {
                let t = Double(j) / rate, u = Double(j) / Double(count)
                seed = seed &* 1664525 &+ 1013904223
                let air = Double(seed) / 2147483648 - 1
                low += (air - low) * 0.47
                smooth += (low - smooth) * 0.13
                let snuff = low - smooth
                let warm = sin(.pi * u)
                let value: Double
                switch voice {
                case .yip, .chuckle:
                    let bend = exp(-pow((u-0.31)*4.3,2))
                    let quiver = 0.023 * sin(189*t) + 0.055 * smooth
                    let rise = voice == .yip ? 0.44 : 0.23
                    wave += 2 * .pi / rate * hz * pitch * (0.88 + rise * bend - 0.29*u + quiver)
                    let tone = sin(wave) + 0.49*sin(2*wave+0.31) + 0.16*sin(3*wave)
                    let rattle = voice == .chuckle ? 0.27*sin(145*t) : 0.075*sin(101*t)
                    value = (tone*(0.84+rattle) + snuff*(0.63-0.46*bend))
                        * min(1, u*8.5) * pow(1-u, 1.54) * min(1, (1-u)*9)
                case .sniff:
                    let resonance = sin(t*2*Double.pi*hz*pitch)
                    value = (0.72*snuff+smooth*1.33+0.027*resonance) * pow(warm, 1.64)
                case .thump:
                    wave += 2 * .pi / rate * (hz * pitch + 142 * exp(-156*t))
                    let body = sin(wave) + 0.28*sin(1.94*wave)
                    value = min(1,t*610) * (body*exp(-35*t) + 1.13*low*exp(-107*t) + smooth*warm*0.44)
                default: return
                }
                last += (value - last) * (voice == .sniff ? 0.49 : 0.74)
                signal[j+first] += gain * last * min(1, Double(count-1-j) / 92)
            }
        }
        let level: Double
        switch voice {
        case .yip:
            note(0.213, 0.261, 745, 1)
            note(0.51, 0.268, 614, 0.85)
            level = 2260
        case .chuckle:
            note(0.467, 0.214, 402, 0.74)
            note(0.644, 0.215, 531, 1)
            note(0.803, 0.232, 417, 0.79)
            note(1.519, 0.196, 492, 0.83)
            note(1.708, 0.241, 371, 0.71)
            level = 1580
        case .sniff:
            note(0.204, 0.158, 330, 1)
            note(0.485, 0.146, 390, 0.82)
            note(0.727, 0.129, 317, 0.57)
            level = 1250
        case .thump:
            note(0.446, 0.221, 104, 0.88)
            note(0.602, 0.174, 135, 0.66)
            note(1.56, 0.243, 97, 1)
            level = 1590
        default: return nil
        }
        let normalize = level / max(0.001, signal.lazy.map(abs).max() ?? 1)
        return PetAudio.wav(signal.map { Int16(($0 * normalize).rounded()) }, rate: Int(rate))
    }
}
