import AppKit
import Foundation
import ShadowCore

@testable import ShadowMac

/// No output audio. Measure the buffers given to NSSound and the frame
/// presented by the live bubble view, including held keys and reversals.
@main @MainActor enum VolumeChecks {
    static func rms(_ samples: [Int16]) -> Double {
        sqrt(samples.reduce(0.0) { $0 + Double($1) * Double($1) } / Double(samples.count))
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source = URL(fileURLWithPath: CommandLine.arguments[1])
        let suite = "shadow.tests.volume." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let call = SpeechBubble(frame: NSRect(origin: .zero, size: SpeechBubble.size))
        for family in PetSpecies.allCases {
            call.family = family
            precondition((call.word == "MEOW!") == (family == .cat))
            precondition((call.word == "WOOF!") == (family == .dog))
        }
        let prefs = Preferences(store: store)
        precondition(!prefs.sound && prefs.effectVolume == 0.84)
        prefs.effectVolume = 0.47
        precondition(Preferences(store: store).effectVolume == 0.47)
        store.removeObject(forKey: "effectsLevel")
        var levels = [Double]()
        var ceiling = 0
        for cue in PetEffect.allCases {
            let raw = cue.pcm()
            let soft = [PetEffect.paw, .paws, .nibble].contains(cue)
            let balanced = PetAudio.balanced(raw, soft: soft)
            let change = 20 * log10(0.84 * rms(balanced) / (0.62 * rms(raw)))
            let peak = Int(balanced.map(abs).max()!)
            precondition(peak <= (soft ? 9200 : 12800) && balanced.count == raw.count)
            precondition(balanced.first == 0 && balanced.last == 0 && change > 0, "\(cue) \(change)")
            precondition(NSSound(data: PetAudio.wav(balanced, rate: 24000)) != nil)
            levels.append(change)
            ceiling = max(ceiling, peak)
        }
        precondition(PetAudio.playback(Data(repeating: 0, count: 80)) == nil)
        for key in ["meow", "purr"] {
            let original = try Data(contentsOf: source.appendingPathComponent("Sounds/" + key + ".wav"))
            let enhanced = PetAudio.playback(original, soft: key == "purr")!
            precondition(NSSound(data: enhanced) != nil)
            let peak = enhanced.dropFirst(44).withUnsafeBytes {
                $0.bindMemory(to: Int16.self).map(abs).max()!
            }
            precondition(peak <= 12800 && peak > 3000)
            print(key, "peak", peak)
        }
        let bubble = SpeechBubble(frame: NSRect(origin: .zero, size: SpeechBubble.size))
        let engine = sc_create(17)!
        let model = CatModel(url: source.appendingPathComponent("Cats/Shadow.cat"))!
        defer {
            sc_destroy(engine)
            withExtendedLifetime(model) {}
        }
        sc_use_model(engine, model.handle)
        sc_cursor_mode(engine, 2)
        var input = SCInput()
        input.screen = SCDisplay(left: 0, top: 0, width: 1024, height: 768)
        input.pointer = SCPoint(x: 537, y: 392)
        input.scale = 1
        var calls = 0
        var widths = [Double]()
        for level in [-1.0, 0.10, 0.25, 0.75, 1.0, 0.54, 0.12, 0.0] {
            if level >= 0 { sc_volume_level(engine, level) }
            for j in 0..<44 {
                input.now += 1.0 / 120.0
                let frame = sc_step(engine, sc_defaults(), input)
                if frame.cue >= 0 { calls += 1 }
                bubble.say(
                    frame, aloud: frame.speech > 0.01, within: CGRect(x: 0, y: 0, width: 1024, height: 768)
                ) {
                    CGPoint(x: $0.x, y: 768 - $0.y)
                }
                if level >= 0 && j > 1 {
                    precondition(!bubble.isHidden)
                    precondition(bubble.frame.maxX <= 1024 && bubble.frame.minX >= 0)
                }
            }
            if level >= 0 { widths.append(bubble.frame.width) }
        }
        precondition(calls == 1 && widths[0] < widths[1] && widths[1] < widths[2] && widths[2] < widths[3])
        precondition(widths[3] > widths[4] && widths[4] > widths[5] && widths[5] > widths[6])
        print("Bubble widths", widths, "in one uninterrupted call")
        print(
            "Effects", levels.count, "median gain", levels.sorted()[levels.count / 2], "dB. Peak", ceiling,
            "of", Int16.max)
    }
}
