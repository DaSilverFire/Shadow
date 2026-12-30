import AppKit
import Combine
import ShadowCore

/// Match the shared SCEffectID table. Keep the local synthesizer for
/// source builds and as a fallback if a resource is unavailable.
enum PetEffect: Int32, CaseIterable {
    case paw = 1, paws, roll, spin, land, pop, nibble, boop, leap, stretch
    case highPing, lowPing, tonic, third, fifth, sixth, chord, sniff
    case drumL, drumR, flam, question, clink, squeak, yipUp, yipDown, snow, shutter, leaves, flip, crunch, chime, dough
    case buzz, tin, bubble, rustle, twinkle, clap

    private var duration: Double {
        switch self {
        case .paw: return 0.085
        case .clap: return 0.095
        case .paws: return 0.151
        case .roll: return 0.31
        case .spin: return 0.64
        case .land: return 0.25
        case .pop: return 0.24
        case .nibble: return 0.19
        case .boop: return 0.17
        case .leap: return 0.27
        case .stretch: return 0.53
        case .highPing, .lowPing: return 0.178
        case .tonic, .third, .fifth, .sixth: return 0.158
        case .chord: return 0.33
        case .sniff: return 0.142
        case .drumL, .drumR: return 0.109
        case .flam, .clink, .snow, .leaves: return 0.263
        case .squeak, .yipDown, .yipUp, .flip, .dough: return 0.169
        case .question, .chime: return 0.389
        case .shutter, .crunch: return 0.121
        case .buzz: return 0.427
        case .tin, .twinkle: return 0.286
        case .bubble, .rustle: return 0.148
        }
    }

    func pcm(take: Int32 = 0) -> [Int16] {
        if let data = CompanionAudio.shared?.effect(rawValue, take:take) { return data }
        return fallback()
    }

    private func fallback() -> [Int16] {
        let rate = 24_000.0
        var noise: UInt32 = 128397
        var low = 0.0, velvet = 0.0
        var phase = 0.0
        var samples = [Int16]()
        let count = Int(duration * rate)
        let pitch: Double
        switch self {
        case .third: pitch = 329.628
        case .fifth: pitch = 391.995
        case .sixth: pitch = 440
        default: pitch = 261.626
        }
        samples.reserveCapacity(count)
        for i in 0..<count {
            let t = Double(i) / rate, f = t / duration
            noise = noise &* 1664525 &+ 1013904223
            let air = Double(noise) / 2147483648 - 1
            low += (air - low) * 0.26
            velvet += (low - velvet) * 0.083
            func wave(_ frequency: Double) -> Double {
                phase += 2 * .pi * frequency / rate
                return sin(phase)
            }
            func touch(_ start: Double, _ pitch: Double) -> Double {
                let age = t - start
                guard age > 0 else { return 0 }
                let thud = sin(2 * Double.pi * (age * pitch + 2.4 * (1 - exp(-68 * age))))
                let tone = 0.56 * thud + 1.3 * low + 0.16 * air
                return min(1, age * 460) * exp(-53 * age) * tone
            }
            let raw: Double
            switch self {
            case .paw:
                raw = 1140 * touch(0, 162)
            case .clap:
                // The pads meet together, followed by a softer brush
                // from the fur just after contact. One event per hop.
                let snap = (air - low) * min(1.0,t*1_400) * exp(-91*t)
                let palm = touch(0,464) + 0.52*touch(0.007,352)
                raw = 1_510*snap + 1_280*palm + 572*(low-velvet)*exp(-35*t)
            case .paws:
                raw = 1250 * (touch(0, 153) + 0.84 * touch(0.053, 128))
            case .roll:
                let brush = sin(Double.pi * f) * (0.77 + 0.23 * cos(f * 4 * .pi))
                raw = 1350 * brush * (0.46 * low + velvet + 0.09 * wave(180 - 80*f))
            case .spin:
                let sweep = 0.65 - 0.35 * cos(2 * Double.pi * (1.9*f + 1.8*f*f))
                raw = 1630 * sweep * sin(.pi*f) * (0.40*low + 0.93*velvet + 0.09*wave(185+140*f))
            case .land:
                raw = 1980 * touch(0, 87) + 800 * touch(0.079, 114)
                    + 760 * velvet * sin(.pi*f)
            case .pop:
                let snap = wave(122 + 748 * exp(-44*t)) * exp(-23*t)
                raw = 2350 * (snap + (0.68*air + 0.82*low)*exp(-83*t))
            case .nibble:
                let bites = touch(0, 298) + 0.86 * touch(0.083, 248)
                raw = 1340 * bites + 345 * air * pow(abs(sin(2 * .pi*f)), 3)
            case .boop:
                raw = 1370 * wave(420 + 365 * sin(.pi*f)) * sin(.pi*f) * exp(-10*t)
            case .leap:
                raw = 1130 * (low + 0.14 * wave(149 + 314 * f)) * sin(.pi*f)
            case .stretch:
                raw = 1090 * (0.47 * low + velvet + 0.065 * wave(189 + 93 * sin(.pi*f))) * pow(sin(.pi*f), 2)
            case .lowPing, .highPing:
                let shift = self == .lowPing ? 0.77 : 1.0
                let ping = wave(shift * (525 + 371 * sin(4.6*f) + 51 * sin(33*f)))
                raw = 1260 * ping * sin(.pi*f) * exp(-7*t)
            case .tonic, .third, .fifth, .sixth, .chord:
                // Short felt attack, a warm tine and a softer overtone.
                let a = 2 * Double.pi * pitch * t
                let note = sin(a) + 0.41 * sin(2.008*a) + 0.17 * sin(3.012*a)
                let harmony = self == .chord ? 0.66*sin(1.5*a) + 0.47*sin(2.5*a) : 0
                let damper = exp((self == .chord ? -13.0 : -23.0) * t)
                raw = (note + harmony) * 1220 * damper + 235*touch(0,174)
            case .sniff:
                raw = 1760 * (0.64 * low + 0.43 * velvet + 0.09 * wave(194 + 245*f)) * pow(sin(.pi*f), 2)
            case .drumL, .drumR, .flam:
                let root = self == .drumL ? 232.0 : 162.0
                let angle = 2 * Double.pi * (root*t + 0.61*(1-exp(-76*t)))
                let head = sin(angle) + 0.27*sin(1.564*angle) + 0.214*sin(2.41*angle)
                let pair = self == .flam ? 0.76*sin(angle*1.42) : 0
                raw = (head+pair)*exp(-24*t)*1340 + 1190*low*exp(-72*t)
            case .question:
                let step = 0.5 + 0.5*tanh((f-0.4)*9)
                let hmm = wave(291 + 221*step + 23*sin(f*10))
                raw = (hmm + 0.16*sin(phase*2.09)) * sin(.pi*f) * 944
            case .clink, .chime:
                let note = self == .chime ? 884.0 : 1460
                let a = Double.pi * 2 * note * t
                let glint = sin(a) + 0.47*sin(a*1.504) + 0.32*sin(a*2.29)
                raw = glint * 969 * exp(-11*t) + 312*air*exp(-106*t)
            case .squeak, .yipUp, .yipDown:
                let rise = self == .squeak ? 481.0 : self == .yipUp ? 306.0 : 197.0
                let base = self == .squeak ? 474.0 : self == .yipUp ? 732.0 : 531.0
                let chirp = wave(base + rise*sin(4.1*f) + 17*low)
                let tone = chirp + 0.37*sin(phase*2) + 0.43*low
                raw = tone * sin(.pi*f) * exp(-4*t) * 1184
            case .snow, .leaves:
                let flutter = self == .leaves ? 1+0.34*sin(139*t) : 1.0
                let high = self == .leaves ? 0.29*air : 0.93*velvet
                raw = (high + 0.54*low)*flutter*pow(sin(.pi*f),2)*1362
            case .shutter:
                let spring = exp(-128*abs(t-0.01)) + 0.87*exp(-121*abs(t-0.062))
                raw = spring * ((air-velvet)*1238 + 546*sin(t*5880))
            case .flip, .dough:
                let freq = self == .flip ? 286+292*f : 133+234*exp(-36*t)
                raw = (wave(freq)+0.41*low)*1350*exp(-12*t)
            case .crunch:
                let bites = exp(-127*abs(t-0.008)) + 0.76*exp(-158*abs(t-0.049))
                raw = (air*0.76+low*0.61)*bites*1677+799*touch(0,261)
            case .buzz:
                let tone = wave(193 + 57*sin(f*5.3) + 5*sin(t*189))
                let buzz = tone + 0.45*sin(2*phase) + 0.24*sin(3*phase) + 0.38*low
                raw = buzz * pow(sin(.pi*f), 1.6) * 649
            case .tin:
                let a = t * .pi * 2 * 504
                let lid = sin(a) + 0.48*sin(1.73*a) + 0.28*sin(2.61*a)
                raw = 759 * lid * exp(-15*t) + 656 * air * exp(-60*t)
            case .bubble:
                let blip = wave(414 + 613*(1-exp(-45*t)))
                raw = (blip + 0.23*low) * 1480 * exp(-24*t)
            case .rustle:
                let brush = 0.71*low + 0.52*velvet + 0.19*air
                raw = brush * sin(.pi*f) * 1516
            case .twinkle:
                let glint = wave(994 + 496*pow(f, 0.41))
                raw = (glint + 0.44*sin(phase*2)) * 930 * exp(-10*t)
            }
            let fade = min(1, Double(i)/34, Double(count-1-i)/142)
            samples.append(Int16((raw * fade).rounded()))
        }
        return samples
    }
}

/// Follow actual contact and phase crossings. An interrupted fall cannot
/// leave a scheduled landing sound behind. A held scroll makes one rustle.
struct EffectTiming {
    private var last: Clip?
    private var phase = 0.0
    private var burst = false
    private var gesture: Int32 = 0
    private var gestureTime = 0.0
    var trick = SCTrickSound()

    /// The sprint itself is quiet, even when it lasts a full minute.
    /// A single accent belongs to the actual contact in each landing.
    mutating func accent(_ kind: Int32, at time: Double) -> PetEffect? {
        let previous = kind == gesture && time >= gestureTime ? gestureTime:0
        defer { gesture = kind; gestureTime = time }
        func crossed(_ t:Double) -> Bool { previous<t && time>=t }
        switch kind {
        case Int32(SCFlourishHook.rawValue): return crossed(0.38) ? .paw:nil
        case Int32(SCFlourishWave.rawValue): return crossed(0.40) ? .boop:nil
        case Int32(SCFlourishHop.rawValue):
            if crossed(0.20) { return .leap }
            return crossed(0.50) ? .paw:nil
        case Int32(SCFlourishPlay.rawValue): return crossed(0.58) ? .paws:nil
        case Int32(SCFlourishSneeze.rawValue): return crossed(0.444) ? .leap : nil
        case Int32(SCFlourishCatch.rawValue):
            if crossed(0.432) { return .paws }
            return crossed(0.558) ? .land : nil
        case Int32(SCFlourishKiss.rawValue): return crossed(0.51) ? .boop : nil
        case Int32(SCFlourishGnarp.rawValue):
            if crossed(0.39) { return .highPing }
            return crossed(0.59) ? .lowPing:nil
        case Int32(SCFlourishGeeble.rawValue):
            if crossed(0.26) { return .lowPing }
            if crossed(0.46) { return .highPing }
            return crossed(0.724) ? .land:nil
        case Int32(SCFlourishKeys.rawValue):
            if crossed(0.188) || crossed(0.680) { return .fifth }
            if crossed(0.270) || crossed(0.598) { return .tonic }
            if crossed(0.352) || crossed(0.516) { return .sixth }
            if crossed(0.434) || crossed(0.762) { return .third }
            return crossed(0.846) ? .chord:nil
        case Int32(SCFlourishBanana.rawValue): return crossed(0.687) ? .sniff:nil
        case Int32(SCFlourishToast.rawValue):
            if crossed(0.409) { return .pop }
            return crossed(0.669) ? .land:nil
        case Int32(SCFlourishWow.rawValue): return crossed(0.48) ? .boop:nil
        case Int32(SCFlourishFetch.rawValue): return crossed(0.62) ? .paws:nil
        case Int32(SCFlourishSnoop.rawValue): return crossed(0.522) || crossed(0.632) ? .sniff:nil
        case Int32(SCFlourishBongo.rawValue):
            if crossed(0.826) { return .flam }
            if [0.178,0.303,0.418,0.543,0.681].contains(where: crossed) { return .drumL }
            return [0.238,0.358,0.473,0.612,0.731].contains(where: crossed) ? .drumR : nil
        case Int32(SCFlourishHuh.rawValue): return crossed(0.373) ? .question : nil
        case Int32(SCFlourishSip.rawValue):
            if crossed(0.362) { return .sniff }
            return crossed(0.668) ? .clink : nil
        case Int32(SCFlourishBonk.rawValue): return crossed(0.376) || crossed(0.646) ? .squeak : nil
        case Int32(SCFlourishSong.rawValue):
            if crossed(0.194) || crossed(0.491) { return .yipUp }
            return crossed(0.354) || crossed(0.641) ? .yipDown : nil
        case Int32(SCFlourishDive.rawValue):
            if crossed(0.203) { return .leap }
            return crossed(0.386) ? .snow : nil
        case Int32(SCFlourishPhone.rawValue): return crossed(0.587) ? .shutter : nil
        case Int32(SCFlourishLeaves.rawValue): return crossed(0.209) || crossed(0.647) ? .leaves : nil
        case Int32(SCFlourishStack.rawValue):
            if crossed(0.358) { return .flip }
            return crossed(0.597) ? .dough : nil
        case Int32(SCFlourishCarrot.rawValue):
            return crossed(0.278) || crossed(0.445) || crossed(0.612) ? .crunch : nil
        case Int32(SCFlourishMagic.rawValue):
            if crossed(0.341) { return .chime }
            return crossed(0.682) ? .paws : nil
        case Int32(SCFlourishMoon.rawValue): return crossed(0.283) || crossed(0.479) || crossed(0.674) ? .dough : nil
        case Int32(SCFlourishBamboo.rawValue):
            if crossed(0.253) || crossed(0.651) { return .nibble }
            return crossed(0.442) ? .crunch : nil
        case Int32(SCFlourishBee.rawValue):
            if crossed(0.121) { return .buzz }
            if crossed(0.373) { return .squeak }
            return crossed(0.735) ? .paws : nil
        case Int32(SCFlourishSushi.rawValue):
            if crossed(0.293) { return .flip }
            return crossed(0.63) ? .dough : nil
        case Int32(SCFlourishLantern.rawValue):
            if crossed(0.23) { return .third }
            if crossed(0.421) { return .fifth }
            return crossed(0.719) ? .twinkle : nil
        case Int32(SCFlourishBin.rawValue):
            if crossed(0.211) || crossed(0.33) { return .tin }
            return crossed(0.532) ? .pop : nil
        case Int32(SCFlourishCookie.rawValue):
            if crossed(0.232) { return .rustle }
            if crossed(0.519) { return .paws }
            return crossed(0.668) ? .crunch : nil
        case Int32(SCFlourishSplash.rawValue):
            return crossed(0.225) || crossed(0.423) || crossed(0.622) || crossed(0.76) ? .bubble : nil
        case Int32(SCFlourishSleuth.rawValue):
            if crossed(0.192) || crossed(0.401) { return .rustle }
            return crossed(0.644) ? .twinkle : nil
        case Int32(SCFlourishCheer.rawValue):
            return crossed(0.28) || crossed(0.40) || crossed(0.52) || crossed(0.64) || crossed(0.76) ? .clap : nil
        case Int32(SCFlourishSolo.rawValue):
            if crossed(0.273) { return .third }
            if crossed(0.446) { return .fifth }
            return crossed(0.712) ? .tonic : nil
        case Int32(SCFlourishDiver.rawValue):
            if crossed(0.435) { return .highPing }
            return crossed(0.685) ? .lowPing : nil
        case Int32(SCFlourishSpa.rawValue):
            if crossed(0.26) || crossed(0.45) { return .bubble }
            return crossed(0.785) ? .twinkle : nil
        case Int32(SCFlourishDisco.rawValue):
            if crossed(0.33) { return .drumL }
            if crossed(0.52) { return .drumR }
            return crossed(0.71) ? .flam : nil
        case Int32(SCFlourishTwist.rawValue):
            if crossed(0.27) { return .rustle }
            return crossed(0.70) ? .leap : nil
        case Int32(SCFlourishScholar.rawValue):
            if crossed(0.26) { return .paw }
            if crossed(0.46) { return .boop }
            return crossed(0.75) ? .question : nil
        case Int32(SCFlourishRanger.rawValue):
            if crossed(0.33) { return .paw }
            if crossed(0.46) { return .rustle }
            return crossed(0.62) ? .paw : nil
        case Int32(SCFlourishEmber.rawValue):
            if crossed(0.26) { return .rustle }
            return crossed(0.6) ? .twinkle : nil
        case Int32(SCFlourishDaisy.rawValue):
            if crossed(0.29) { return .leap }
            if crossed(0.43) { return .dough }
            return crossed(0.7) ? .rustle : nil
        case Int32(SCFlourishWire.rawValue):
            if crossed(0.32) { return .boop }
            if crossed(0.52) { return .boop }
            return crossed(0.76) ? .clap : nil
        case Int32(SCFlourishTrick.rawValue):
            if crossed(0.31) { return .flip }
            if crossed(0.49) { return .flip }
            return crossed(0.82) ? .twinkle : nil
        case Int32(SCFlourishFloat.rawValue):
            if crossed(0.27) { return .bubble }
            if crossed(0.43) { return .bubble }
            if crossed(0.56) { return .bubble }
            return crossed(0.77) ? .rustle : nil
        case Int32(SCFlourishTropics.rawValue):
            if crossed(0.23) { return .leaves }
            if crossed(0.54) { return .rustle }
            return crossed(0.71) ? .boop : nil
        case Int32(SCFlourishForage.rawValue):
            if crossed(0.21) { return .nibble }
            if crossed(0.32) { return .nibble }
            if crossed(0.43) { return .nibble }
            return crossed(0.77) ? .question : nil
        case Int32(SCFlourishRelay.rawValue):
            if crossed(0.36) { return .leaves }
            if crossed(0.54) { return .leaves }
            return crossed(0.71) ? .leap : nil
        case Int32(SCFlourishMarshal.rawValue):
            if crossed(0.25) { return .paws }
            if crossed(0.39) { return .paws }
            return crossed(0.62) ? .land : nil
        case Int32(SCFlourishRose.rawValue):
            if crossed(0.27) { return .paw }
            if crossed(0.44) { return .paw }
            return crossed(0.76) ? .twinkle : nil
        case Int32(SCFlourishPicnic.rawValue):
            if crossed(0.27) { return .nibble }
            if crossed(0.45) { return .crunch }
            return crossed(0.54) ? .nibble : nil
        case Int32(SCFlourishDash.rawValue):
            if crossed(0.26) { return .roll }
            if crossed(0.43) { return .paw }
            if crossed(0.61) { return .paw }
            return crossed(0.8) ? .land : nil
        case Int32(SCFlourishCinema.rawValue):
            if crossed(0.3) { return .pop }
            if crossed(0.47) { return .pop }
            return crossed(0.75) ? .pop : nil
        case Int32(SCFlourishParade.rawValue):
            if crossed(0.2) { return .drumL }
            if crossed(0.37) { return .drumR }
            if crossed(0.54) { return .drumL }
            return crossed(0.71) ? .drumR : nil
        case Int32(SCFlourishMidnight.rawValue):
            if crossed(0.29) { return .chime }
            return crossed(0.62) ? .twinkle : nil
        case Int32(SCFlourishWayfinder.rawValue):
            if crossed(0.22) { return .sniff }
            if crossed(0.36) { return .sniff }
            return crossed(0.55) ? .leaves : nil
        case Int32(SCFlourishBeekeeper.rawValue):
            if crossed(0.27) { return .bubble }
            if crossed(0.48) { return .nibble }
            return crossed(0.6) ? .nibble : nil
        case Int32(SCFlourishSnug.rawValue):
            if crossed(0.25) { return .rustle }
            if crossed(0.41) { return .dough }
            return crossed(0.71) ? .twinkle : nil
        case Int32(SCBrakeFinish): return crossed(0.27) ? .paws:nil
        case Int32(SCSlideFinish): return crossed(0.30) ? .roll:nil
        case Int32(SCBounceFinish): return crossed(0.55) ? .land:nil
        default: return nil
        }
    }

    mutating func next(_ frame: SCOutput, popped: Bool) -> PetEffect? {
        let clip = Clip(rawValue: frame.clip)
        let fresh = clip != last
        defer { last = clip; phase = frame.phase; burst = popped }
        if popped && !burst { return .pop }
        if frame.clip == Clip.left.rawValue || frame.clip == Clip.right.rawValue || frame.clip == Clip.both.rawValue {
            if frame.rings.0.age == 0 { return frame.rings.0.reach > 1 ? .paws : .paw }
        }
        guard let clip else { return nil }
        let time = frame.phase * clip.seconds
        func reached(_ at: Double) -> Bool { (fresh || phase * clip.seconds < at) && time >= at }
        switch clip {
        case .roll: return fresh ? .roll : nil
        case .spin, .trip, .teeter, .coin, .copter, .timber:
            let impact: Double
            switch clip {
            case .spin: impact = 1.94
            case .trip: impact = 1.78
            case .teeter: impact = 1.40
            case .coin: impact = 2.16
            case .copter: impact = 2.22
            default: impact = 2.48
            }
            if reached(impact) { return .land }
            return fresh ? .spin : nil
        case .eat: return reached(0.18) ? .nibble : nil
        case .boop: return reached(0.1) ? .boop : nil
        case .leap, .pounce: return reached(0.065) ? .leap : nil
        case .stretch: return reached(0.42) ? .stretch : nil
        default: return nil
        }
    }
}

/// Playback settings for the pet on screen. The room and the desktop
/// sometimes play below the master slider. Keep that ratio while a voice
/// is in progress, even if its per-cue or master volume changes.
struct PetSoundMix {
    let library: SoundLibrary
    let pet: String
    let master: Double

    func setting(_ id: String) -> SoundSetting {
        library.resolved(id, pet: pet)
    }

    func gain(_ setting: SoundSetting, scale: Double) -> Float {
        Float(min(1, max(0, master * scale * setting.level)))
    }
}

/// One cached take. Only a change of recording invalidates it. A gain edit
/// updates the existing player without restarting a note or consuming a take.
final class PetSoundPlayer {
    private let id: String
    private let fileID: String?
    private let player: NSSound
    private var scale = 1.0
    private var gain: Float = 0
    private var envelope: Float = 1

    init?(id: String, setting: SoundSetting, mix: PetSoundMix, stock: () -> Data?) {
        self.id = id
        self.fileID = setting.fileID
        if setting.fileID != nil, let data = mix.library.audio(id, pet: mix.pet),
           let sound = NSSound(data: data) {
            player = sound
        } else {
            guard let data = stock(), let sound = NSSound(data: data) else { return nil }
            player = sound
        }
    }

    var isPlaying: Bool { player.isPlaying }
    func stop() { player.stop() }

    func refresh(_ mix: PetSoundMix) -> Bool {
        let setting = mix.setting(id)
        guard setting.fileID == fileID else {
            stop()
            return false
        }
        if isPlaying {
            gain = mix.gain(setting, scale: scale)
            player.volume = gain * envelope
        }
        return true
    }

    func fade(_ fraction: Float) {
        envelope = fraction
        player.volume = gain * fraction
    }

    func start(_ mix: PetSoundMix, volume: Double, setting: SoundSetting) -> Bool {
        guard mix.master > 0, volume > 0, setting.level > 0 else { return false }
        scale = volume / mix.master
        gain = mix.gain(setting, scale: scale)
        envelope = 1
        player.currentTime = 0
        player.volume = gain
        return player.play()
    }
}

final class AnimationSounds {
    private let library: SoundLibrary
    private var changes: AnyCancellable?
    private(set) var master = 0.84
    var petID = "" {
        didSet { if oldValue != petID { clearCache() } }
    }
    var mix: PetSoundMix {
        PetSoundMix(library: library, pet: petID, master: master)
    }

    // The Studio preview also owns an effects player, separate from the
    // desktop and Play. It follows the same live library edits.
    init(library: SoundLibrary = .shared) {
        self.library = library
        changes = library.$revision.dropFirst().sink { [weak self] _ in self?.refresh() }
    }

    private var players = [EffectVoices.Key: PetSoundPlayer]()
    private var active = Set<EffectVoices.Key>()
    private var voices = EffectVoices()
    private var recent = [EffectVoices.Key]()
    private var timeline: [OpaquePointer: EffectTiming] = [:]

    func react(_ frame: SCOutput, from engine: OpaquePointer, volume: Double) {
        if timeline.count >= 8 && timeline[engine] == nil { timeline.removeAll(keepingCapacity: true) }
        var progress = 0.0
        let kind = sc_motion_progress(engine,&progress)
        var timing = timeline[engine] ?? EffectTiming()
        let accent = timing.accent(kind,at:progress)
        let trick = PetEffect(rawValue:sc_sound_trick(engine,&timing.trick))
        let action = timing.next(frame,popped:sc_pop_visible(engine) != 0)
        timeline[engine] = timing
        if let cue = action ?? accent ?? trick { play(cue, volume: volume) }
    }

    static func recording(_ cue: PetEffect, take: Int32) -> Data {
        let pcm = PetAudio.balanced(cue.pcm(take: take), soft: cue == .paw || cue == .paws || cue == .nibble)
        return PetAudio.wav(pcm, rate: Int(SCSoundRate))
    }

    func play(_ cue: PetEffect, volume: Double) {
        let mix = self.mix
        guard mix.master > 0, volume > 0 else { return }
        let now = ProcessInfo.processInfo.systemUptime
        active = active.filter { players[$0]?.isPlaying == true }
        guard let key = voices.choose(cue,now:now,volume:volume,active:active) else { return }
        let id = PetSoundID.effect(cue)
        let setting = mix.setting(id)
        guard setting.level > 0 else { return }
        if players[key] == nil {
            players[key] = PetSoundPlayer(id: id, setting: setting, mix: mix) {
                Self.recording(cue, take: key.take)
            }
        }
        guard let player = players[key], !player.isPlaying else { return }
        guard player.start(mix, volume: volume, setting: setting) else {
            players.removeValue(forKey:key)
            recent.removeAll { $0 == key }
            return
        }
        voices.started(key,at:now)
        active.insert(key)
        recent.removeAll { $0 == key }
        recent.append(key)
        if recent.count > 18, let discard = recent.firstIndex(where: { !active.contains($0) }) {
            players.removeValue(forKey:recent.remove(at:discard))
        }
    }

    func level(_ value: Double) {
        guard master != value else { return }
        master = value
        refresh()
    }

    private func refresh() {
        let current = mix
        players = players.filter { $0.value.refresh(current) }
        active.formIntersection(players.keys)
        recent.removeAll { players[$0] == nil }
    }

    func clearCache() {
        quiet()
        players.removeAll()
        recent.removeAll()
    }

    func quiet() {
        for key in active { players[key]?.stop() }
        active.removeAll(keepingCapacity:true)
        voices = EffectVoices()
        timeline.removeAll()
    }
}
