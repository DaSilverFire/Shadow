// Standalone helper for the testable Mac module. Supply private scratch
// storage and an app with the packaged Cats and Sounds resources. Silent.
import AppKit
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main @MainActor enum SoundPageChecks {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout, nil)
        let out = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
        let root = out.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        let suite = "local.shadowcat.librarytest." + UUID().uuidString
        let defaults = UserDefaults(suiteName: suite)!
        defer { defaults.removePersistentDomain(forName: suite) }
        let prefs = Preferences(store: defaults, library: PetLibrary(root.appendingPathComponent("Pets")))
        let store = SoundLibrary(root: root.appendingPathComponent("Settings"))
        let model = CatModel(url: Bundle.main.resourceURL!.appendingPathComponent("Cats/Shadow.cat"))!
        let dog = CatModel(url: Bundle.main.resourceURL!.appendingPathComponent("Cats/Biscuit.cat"))!
        let sounds = Soundboard(library: store)
        precondition(!prefs.sound)
        var voices = Set<String>()
        for family in PetSpecies.allCases {
            let list = SoundChoice.choices(for: family)
            precondition(list.count == PetEffect.allCases.count + 2 && Set(list.map(\.id)).count == list.count)
            precondition(Set(list.compactMap(\.effect)) == Set(PetEffect.allCases))
            for choice in list.prefix(2) { precondition(voices.insert(choice.id).inserted) }
        }
        precondition(voices.count == 28)
        for effect in PetEffect.allCases { precondition(Soundboard.auditionData(effect: effect).count > 44) }
        sounds.match(dog, speed: 1)
        precondition(sounds.auditionData(cue: Int32(SCVoiceMeow.rawValue)) == nil)
        let bark = sounds.auditionData(cue: Int32(SCVoiceBark.rawValue))!
        let uri = root.appendingPathComponent("Test.wav")
        try bark.write(to: uri)
        let converted = try SoundFileImport.read(uri)
        try FileManager.default.removeItem(at: uri)
        sounds.match(model, speed: 1)
        sounds.petID = prefs.cat
        let voice = SoundChoice.choices(for: .cat)[0]
        let other = SoundChoice.choices(for: .dog)[0]
        let standard = sounds.auditionData(cue: voice.cue!)!
        precondition(standard != converted)
        try store.replace(converted, name: "Tiny woof.wav", cue: voice.id, pet: "")
        try store.setLevel(0.42, cue: voice.id, pet: "")
        try store.setLevel(0.24, cue: voice.id, pet: "Shadow")
        try store.useOriginal(voice.id, pet: "Shadow")
        precondition(store.audio(voice.id, pet: "Shadow") == nil)
        precondition(store.audio(voice.id, pet: "Custom-2") == converted)
        precondition(store.resolved(other.id, pet: "Biscuit") == SoundSetting())
        let mix = PetSoundMix(library: store, pet: "Shadow", master: 0.5)
        precondition(abs(mix.gain(mix.setting(voice.id), scale: 0.9) - 0.108) < 0.0001)
        precondition(SoundAudition().start(standard, id: voice.id, level: 0) == false)
        try store.restore(voice.id, pet: "Shadow")
        try store.setLevel(0.62, cue: PetSoundID.effect(.paw), pet: "")
        try store.setLevel(0.0, cue: PetSoundID.effect(.roll), pet: "")
        try store.flush()
        let reopened = SoundLibrary(root: root.appendingPathComponent("Settings"))
        precondition(reopened.resolved(voice.id, pet: "Shadow").level == 0.42)
        precondition(reopened.audio(voice.id, pet: "Shadow") == converted)
        print("Passed", voices.count, "voices,", PetEffect.allCases.count, "effects, imports, levels, restoration, cold launch and silent guard")
        let window = NSPanel(contentRect: .zero, styleMask: [.borderless,.nonactivatingPanel],
                             backing: .buffered, defer: false)
        window.alphaValue = 0
        window.ignoresMouseEvents = true
        window.hasShadow = false
        window.isReleasedWhenClosed = false
        defer { window.orderOut(nil); window.contentView = nil; window.close() }
        func wait(_ s: Double = 0.17) { RunLoop.main.run(until: Date(timeIntervalSinceNow: s)) }
        func save(_ name: String) throws {
            wait(0.35)
            let view = window.contentView!
            view.layoutSubtreeIfNeeded()
            view.displayIfNeeded()
            let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
            view.cacheDisplay(in: view.bounds, to: rep)
            try rep.representation(using: .png, properties: [:])!.write(to: out.appendingPathComponent(name + ".png"))
            print("Rendered", name, view.bounds)
        }
        func click(_ x: Double, _ y: Double) {
            let pt = CGPoint(x: x, y: window.contentView!.bounds.height-y)
            for type: NSEvent.EventType in [.leftMouseDown,.leftMouseUp] {
                window.sendEvent(NSEvent.mouseEvent(with: type, location: pt, modifierFlags: [],
                                  timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                                  context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseDown ? 1 : 0)!)
            }
            wait()
        }
        for (width,height,dark) in [(862,541,true),(380,616,false),(762,500,false),(380,616,true)] {
            let panel = width == 380
            let tag = "\(width)-" + (dark ? "night" : "day")
            let style = Look(eye: SIMD3(1,0.804,0.292),dark: dark)
            let page = SoundLibraryPage(prefs: prefs, sounds: sounds, panel: panel, close: {}, library: store)
                .frame(width: CGFloat(width), height: CGFloat(height))
                .background(style.page)
                .environment(\.look, style).environment(\.colorScheme, dark ? .dark : .light)
            let view = NSHostingView(rootView: page)
            view.frame = NSRect(x: 0, y: 0, width: width, height: height)
            window.contentView = view
            window.setContentSize(view.frame.size)
            window.orderBack(nil)
            wait(0.3)
            try save("Shared-" + tag)
            click(panel ? 263 : 281, panel ? 128 : 137)
            try save("Personal-" + tag)
            let prior = store.resolved(voice.id, pet: prefs.cat)
            let before = store.resolved(voice.id, pet: "")
            let newX = width == 862 ? 589.0 : panel ? 248.0 : 487.0
            click(newX, panel ? 351 : 295)
            wait(0.35)
            let after = store.resolved(voice.id, pet: prefs.cat)
            print("Gesture", tag, prior.level, after.level, "shared", store.resolved(voice.id, pet: "").level)
            if prior != after { try save("Adjusted-" + tag) }
            precondition(prior.level != after.level && after.name == prior.name)
            precondition(before == store.resolved(voice.id, pet: ""))
            try store.restore(voice.id, pet: prefs.cat)

        }
        for (w,h) in [(762,500),(380,616)] {
            let inPanel = w == 380
            let style = Look(eye: SIMD3(1,0.804,0.292),dark: !inPanel)
            let full = CompanionSettings(place: inPanel ? .panel : .window, prefs: prefs,
                                         album: CatAlbum(model), sounds: sounds, running: false)
                .frame(width: CGFloat(w), height: CGFloat(h))
                .environment(\.look, style).environment(\.colorScheme, inPanel ? .light : .dark)
            let host = NSHostingView(rootView: full)
            host.frame = NSRect(x: 0, y: 0, width: w, height: h)
            window.contentView = host
            window.setContentSize(host.frame.size)
            window.orderBack(nil)
            wait(0.45)
            click(inPanel ? 231 : 558, inPanel ? 87 : 84)
            try save("Reactions-\(w)")
            click(inPanel ? 278 : 638, inPanel ? 400 : 375)
            try save("Opened-\(w)")
        }
        precondition(!NSApp.isActive && !prefs.sound)
        print("PASS")
    }
}
