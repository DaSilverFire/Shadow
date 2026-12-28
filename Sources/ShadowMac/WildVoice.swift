import Foundation

/// Soft, local Foley for the woodland families. Beats follow the live call or
/// nuzzle, while the pitch stays independent of playback speed.
enum WildVoice {
    static func wav(_ voice: Soundboard.Voice, pet: String, speed: Double) -> Data? {
        let rate = 24_000.0
        let tempo = min(2, max(0.5, speed))
        let duration: Double
        switch voice {
        case .howl, .grunt, .sniff, .yip, .twitter, .chitter, .whistle, .dook: duration = 1.10
        case .hum, .huff, .trill, .patter, .peep, .rustle: duration = 2.60
        default: duration = 2.18
        }
        let length = Int(rate * duration / tempo)
        var signal = [Double](repeating: 0, count: length)
        var seed: UInt32 = 0x39a285
        let pitch: Double
        switch pet {
        case "Dune", "Button", "Pip", "Radar", "Pearl", "Kelp": pitch = 1.115
        case "Hazel", "Petal", "Nibbles", "Wisp", "Pecan": pitch = 1.12
        case "Timber", "Fudge", "Stripe", "Honey": pitch = 0.91
        case "Bjorn", "Nova": pitch = 0.83
        case "Churro", "Skipper": pitch = 0.917
        case "Frost", "Cloud", "Cedar", "Nutmeg", "Freckles", "Birch": pitch = 1.06
        case "Cinder", "Maple", "Saffron", "Ash", "Thistle", "Rowan": pitch = 0.884
        case "Truffle", "Sage": pitch = 0.957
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
                case .twitter, .trill:
                    let trill = voice == .trill
                    let glide = 0.84 + 0.35 * sin(.pi * u) - 0.13 * u
                    let ripple = sin(2 * .pi * (trill ? 21 : 13) * t)
                    wave += 2 * .pi / rate * hz * pitch * (glide + 0.039 * ripple + 0.021 * smooth)
                    let flute = sin(wave) + 0.21 * sin(2 * wave + 0.5) + 0.048 * sin(3 * wave)
                    let breath = trill ? 0.42 + 0.22 * ripple : 0.66 + 0.048 * ripple
                    value = (flute * breath + 0.27 * snuff) * pow(warm, 1.25) * (1.2 - 0.66 * u)
                case .howl, .grunt, .hum:
                    let lift = voice == .howl ? 0.38 * (1 - exp(-11 * u)) - 0.32 * pow(u, 3) : 0.08 * sin(7*u)
                    let rough = voice == .howl ? 0.014 : 0.054
                    wave += 2 * .pi / rate * hz * pitch * (1 + lift + rough*sin(32*t) + 0.023*low)
                    let open = sin(wave) + 0.36*sin(2*wave+0.2) + 0.18*sin(3*wave+0.5)
                    let throat = voice == .grunt ? 0.38 * sin(wave/2) + 0.7 * low : 0.12 * low
                    value = (open + throat + 0.16*snuff) * pow(warm, voice == .grunt ? 0.63 : 1.34)
                case .huff:
                    wave += 2 * .pi / rate * pitch * hz * (1.23 - 0.52 * u)
                    value = (0.16*sin(wave) + 0.79*snuff + 1.1*smooth) * warm * (1.45-u)
                case .whistle, .peep:
                    let glide = 0.83 + 0.31 * sin(.pi * u) + 0.016 * sin(92*t) + 0.017*smooth
                    wave += 2 * .pi / rate * hz * pitch * glide
                    let lip = sin(wave) + 0.16 * sin(2*wave + 0.3) + 0.059 * sin(3*wave)
                    value = (lip + 0.37 * snuff) * pow(warm, voice == .peep ? 1.8 : 0.91)
                case .dook:
                    let chirr = 1.04 + 0.14 * sin(23 * t) - 0.36 * u + 0.014 * low
                    wave += 2 * .pi / rate * hz * pitch * chirr
                    let chord = sin(wave) + 0.68*sin(2*wave + 0.49) + 0.21*sin(3*wave)
                    value = (chord + 0.62 * low) * min(1,t*239) * pow(1-u,1.43)
                case .rustle:
                    let shuffle = 0.55 + 0.25*sin(93*t) + 0.2*sin(27*t)
                    value = (snuff + 2.7*smooth + 0.057*sin(2 * .pi * hz * t)) * warm * shuffle
                case .chitter:
                    let flutter = sin(.pi * 67 * t)
                    wave += 2 * .pi / rate * hz * pitch * (1.32 - 0.65 * u + 0.08 * flutter + 0.061 * low)
                    let reed = sin(wave) + 0.44 * sin(2 * wave) + 0.22 * sin(3 * wave + 0.8)
                    value = (reed + 0.58 * low) * (0.62 + 0.33 * flutter) * min(1, 14 * u) * pow(1 - u, 1.28)
                case .patter:
                    // Rounded wet taps followed by a soft swish between the paws.
                    wave += 2 * .pi / rate * hz * pitch * (0.72 + 0.89 * exp(-54*t))
                    let contact = (0.68 * sin(wave) + 0.42 * low) * exp(-48*t)
                    value = min(1, t * 680) * (contact + (0.34 * snuff + 0.72 * smooth) * warm)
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
        case .howl:
            note(0.125, 0.87, 385, 1)
            level = 1590
        case .huff:
            note(0.48, 0.34, 174, 1)
            note(1.31, 0.50, 146, 0.79)
            level = 1200
        case .grunt:
            note(0.195, 0.255, 134, 1)
            note(0.54, 0.324, 105, 0.8)
            level = 1670
        case .hum:
            note(0.6, 0.72, 118, 0.73)
            note(1.48, 0.69, 107, 1)
            level = 1160
        case .whistle:
            note(0.154,0.362,833,1)
            note(0.547,0.269,1045,0.76)
            level = 1590
        case .peep:
            note(0.626,0.248,654,0.74)
            note(1.41,0.296,572,0.86)
            level = 1220
        case .dook:
            note(0.143,0.147,415,1)
            note(0.343,0.161,474,0.9)
            note(0.611,0.163,418,0.88)
            note(0.799,0.114,359,0.69)
            level = 1720
        case .rustle:
            note(0.394,0.661,172,0.87)
            note(1.283,0.643,183,1.0)
            level = 1460
        case .twitter:
            note(0.197, 0.208, 1_044, 0.79)
            note(0.486, 0.293, 874, 1)
            level = 1630
        case .trill:
            note(0.550, 0.491, 483, 0.91)
            note(1.516, 0.533, 405, 1)
            level = 1450
        case .chitter:
            note(0.183, 0.161, 611, 0.94)
            note(0.370, 0.206, 697, 1)
            note(0.689, 0.254, 482, 0.86)
            level = 1910
        case .patter:
            note(0.662, 0.253, 297, 0.76)
            note(1.013, 0.242, 246, 1)
            note(1.382, 0.277, 307, 0.82)
            note(1.757, 0.329, 228, 0.79)
            level = 1520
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
