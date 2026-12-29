import AppKit
import Foundation
import ShadowCore

@testable import ShadowMac

/// Validate the actual staged Mac resources and player inputs without starting an audio device.
@main @MainActor enum SoundChecks {
    static func verify(_ raw: [Int16], soft: Bool) {
        precondition(raw.first == 0 && raw.last == 0)
        let samples = PetAudio.balanced(raw, soft: soft)
        var peak = 0
        for x in samples { peak = max(peak, abs(Int(x))) }
        precondition(peak > 800 && peak <= (soft ? 9200 : 12800))
        let data = PetAudio.wav(samples, rate: Int(SCSoundRate))
        precondition(data.count == 44 + 2 * samples.count)
        precondition(NSSound(data: data) != nil)
    }

    static func gates() {
        var mixer = EffectVoices()
        func next(_ cue: PetEffect, _ time: Double, _ playing: Set<EffectVoices.Key> = []) -> EffectVoices.Key? {
            mixer.choose(cue, now: time, volume: 0.84, active: playing)
        }
        precondition(mixer.choose(.paw, now: 1, volume: 0, active: []) == nil)
        let a = next(.paw, 1)!
        precondition(a.take == 0 && next(.paw, 1) == a)
        mixer.started(a, at: 1)
        precondition(next(.paw, 1.079) == nil && next(.tonic, 1.031) == nil)
        precondition(next(.tonic, 1.033) != nil)
        let b = next(.paw, 1.081, [a])!
        precondition(b.take == 1)
        mixer.started(b, at: 1.081)
        let c = next(.paw, 1.162, [a,b])!
        precondition(c.take == 2 && next(.paw, 1.162, [a,b,c]) == nil)
        mixer.started(c, at: 1.162)
        precondition(next(.paw, 1.25, [b,c]) == a)
        precondition(next(.paw, 1.25, [a,c]) == b)
        let busy = Set(PetEffect.allCases.prefix(6).map { EffectVoices.Key(effect: $0, take: 0) })
        precondition(next(.chime, 2, busy) == nil)
        var notes = Set<EffectVoices.Key>()
        for i in 0..<6 {
            let now = 3 + Double(i) * 0.034
            let key = next(i % 2 == 0 ? .third : .fifth, now, notes)!
            mixer.started(key, at: now)
            precondition(notes.insert(key).inserted)
        }
        precondition(next(.chord, 3.21, notes) == nil)
        print("Passed mute, failed starts, 32/80 ms gates, round robin, busy takes and six-note ceiling")
    }

    /// Exercise the actual pose clock, Swift cue priority and rate limits together.
    /// Muting midway must suppress the last contact of each trick.
    static func performances(_ model: CatModel) {
        let score: [[PetEffect]] = [
            [.rustle,.lowPing,.highPing], [.clap,.paw], [.paw,.paw,.paws], [.rustle,.paw],
            [.leap,.twinkle,.land], [.rustle,.boop], [.question,.paws], [.third,.chord]
        ]
        precondition(sc_trick_count() == score.count)
        var count = 0
        for hz in [30,60,120] {
            for speed in [0.5,1,2] {
                for (i, expected) in score.enumerated() {
                    let kind = Int32(i+1)
                    for mute in [false,true] {
                        let engine = sc_create(47)!
                        defer { sc_destroy(engine) }
                        sc_use_model(engine, model.motionHandle)
                        sc_cursor_mode(engine, 2)
                        sc_show(engine, 1, SCPoint(x: 225, y: 140))
                        var input = SCInput()
                        input.pointer = SCPoint(x: 250, y: 330)
                        input.screen = SCDisplay(left: 0, top: 0, width: 1800, height: 900)
                        input.scale = 2
                        var options = sc_defaults()
                        options.idleDelay = 60
                        options.speed = speed
                        var timing = EffectTiming()
                        var mixer = EffectVoices()
                        var heard = [PetEffect]()
                        let duration = sc_trick_seconds(kind) / speed
                        for j in (-hz/2)...Int(ceil((duration+0.1)*Double(hz))) {
                            if j == 0 { sc_trick(engine, kind, -1) }
                            input.now += 1 / Double(hz)
                            let frame = sc_step(engine, options, input)
                            if j < 0 { continue }
                            if mute && Double(j) / Double(hz) >= duration * 0.55 {
                                timing = EffectTiming()
                                mixer = EffectVoices()
                                continue
                            }
                            var progress = 0.0
                            let motion = sc_motion_progress(engine, &progress)
                            let accent = timing.accent(motion, at: progress)
                            let trick = PetEffect(rawValue: sc_sound_trick(engine, &timing.trick))
                            let action = timing.next(frame, popped: sc_pop_visible(engine) != 0)
                            guard let cue = action ?? accent ?? trick else { continue }
                            let voice = mixer.choose(cue, now: input.now, volume: 0.84, active: [])!
                            mixer.started(voice, at: input.now)
                            heard.append(voice.effect)
                        }
                        precondition(heard == (mute ? Array(expected.dropLast()) : expected),
                                     "\(kind) at \(hz) Hz, \(speed)x, mute \(mute), heard \(heard)")
                        count += 1
                    }
                }
            }
        }
        print(count, "Studio runs through Swift, including mid-trick mute")
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        gates()
        let bank = CompanionAudio.shared!
        let board = Soundboard()
        board.level = 0
        defer { board.quiet() }
        precondition(PetEffect.allCases.count == 39 && SCSoundTakes == 3 && SCSoundRate == 24000)
        var distinct = Set<Data>()
        for (i, cue) in PetEffect.allCases.enumerated() {
            precondition(cue.rawValue == Int32(i + 1))
            board.playRoom(cue, volume: 0)
            for take in 0..<Int32(SCSoundTakes) {
                let samples = bank.effect(cue.rawValue, take: take)!
                precondition(samples == cue.pcm(take: take))
                precondition(distinct.insert(samples.withUnsafeBytes { Data($0) }).inserted)
                verify(samples, soft: [.paw,.paws,.nibble].contains(cue))
            }
        }
        print("Decoded", distinct.count, "distinct staged effects through NSSound")
        let root = URL(fileURLWithPath: CommandLine.arguments[1])
        performances(try requireModel(root.appendingPathComponent("Shadow.cat")))
        let files = try FileManager.default.contentsOfDirectory(at: root, includingPropertiesForKeys: nil)
            .filter { $0.pathExtension == "cat" }
        var seen = Set<Int32>()
        let source = root.deletingLastPathComponent().appendingPathComponent("Sounds/meow.wav")
        let classic = PetAudio.playback(try Data(contentsOf: source))!
        precondition(classic.count == 44 + 30720 * 2 && NSSound(data: classic) != nil)
        var cats = 0
        var calls = 0
        let cues = [SCVoiceMeow,SCVoicePurr,SCVoiceBark,SCVoicePant,SCVoiceYip,SCVoiceChuckle,
                    SCVoiceSniff,SCVoiceThump,SCVoiceTwitter,SCVoiceTrill,SCVoiceChitter,SCVoicePatter,
                    SCVoiceWhistle,SCVoicePeep,SCVoiceDook,SCVoiceRustle,SCVoiceHowl,SCVoiceHuff,
                    SCVoiceGrunt,SCVoiceHum]
        for url in files.sorted(by: { $0.path < $1.path }) {
            try autoreleasepool {
                let pet = try requireModel(url)
                board.match(pet, speed: 1)
                board.preview(.meow, allowed: true)
                board.preview(.purr, allowed: false)
                let family = Int32(sc_model_species(pet.motionHandle).rawValue)
                let first = seen.insert(family).inserted
                let before = calls
                for id in cues {
                    let cue = Int32(id.rawValue)
                    let voice = board.voice(for: cue)
                    let one = bank.voice(cue, pet: pet, speed: 1)
                    precondition((voice == nil) == (one == nil), pet.name)
                    guard let raw = one else { continue }
                    verify(raw, soft: voice == .purr)
                    calls += 1
                    if first {
                        for speed in [0.5,2.0] {
                            let samples = bank.voice(cue, pet: pet, speed: speed)!
                            precondition(samples.count == Int((Double(raw.count) / speed).rounded()))
                            verify(samples, soft: voice == .purr)
                        }
                    }
                }
                precondition(calls == before + 2, pet.name)
                if pet.movement == .cat {
                    for speed in [0.5, 1, 2] {
                        board.match(pet, speed: speed)
                        precondition(board.voiceRecording(for: Int32(SCVoiceMeow.rawValue)) == classic, pet.name)
                        let purr = Int32(SCVoicePurr.rawValue)
                        let raw = bank.voice(purr, pet: pet, speed: speed)!
                        let expected = PetAudio.wav(PetAudio.balanced(raw, soft: true), rate: Int(SCSoundRate))
                        precondition(board.voiceRecording(for: purr) == expected, pet.name)
                    }
                    cats += 1
                } else {
                    precondition(board.voiceRecording(for: Int32(SCVoiceMeow.rawValue)) == nil)
                }
            }
        }
        precondition(cats >= 18)
        print(cats, "cats used the original 32 kHz meow at 0.5x, 1x and 2x. Purr still follows the bank.")
        precondition(seen.count == 14 && files.count >= 109)
        print(files.count, "pets,", seen.count, "families,", calls, "matched voices and 56 speed checks")
    }

    static func requireModel(_ url: URL) throws -> CatModel {
        guard let pet = CatModel(url: url) else { throw CocoaError(.fileReadCorruptFile) }
        return pet
    }
}
