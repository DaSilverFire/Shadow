import AppKit
import ShadowCore

@testable import ShadowMac

/// Tests run in a disposable library, including a new preference instance
/// after saving. They do not touch the logged-in user's pet files.
@MainActor enum ExchangeChecks {
    static func check(_ files: [URL]) throws {
        let home = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let library = PetLibrary(home.appendingPathComponent("Models"))
        let suite = "local.shadow.tests.import." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer {
            store.removePersistentDomain(forName: suite)
            try? FileManager.default.removeItem(at: home)
        }
        try FileManager.default.createDirectory(at: home, withIntermediateDirectories: true)
        let root = URL(fileURLWithPath: FileManager.default.currentDirectoryPath)
        let glb = root.appendingPathComponent("Art/Creator/Acorn.glb")
        let example = root.appendingPathComponent("Art/Creator/Fig.shadowpet")
        let prefs = Preferences(store: store, library: library)
        let first = try PetFile.read(example, starting: .cat).draft()
        precondition(first.model.name == "Clover" && first.model.movement == .fox)
        precondition(first.model.family == .rabbit && first.model.finish.coat == 0xc78449)
        precondition(first.profile.movement == .fox && first.profile.motion == .curious)
        let faces = files.filter { PetSpecies.allCases.map(\.favorite).contains(CatModel.name($0)) }
        var variants = 0
        for file in faces {
            try autoreleasepool {
                let model = CatModel(url: file)!
                for family in PetSpecies.allCases {
                    let recipe = PetProfile(nickname: "Amber", motion: .mellow, movement: family)
                    let casting = try model.customized(recipe)
                    precondition(casting.name == model.name && casting.movement == family)
                    let action = String(
                        cString: sc_model_clip(casting.motionHandle, Clip.purr.rawValue).title)
                    precondition(casting.label(.purr) == action)
                    let engine = sc_create(154)!
                    defer { sc_destroy(engine) }
                    sc_use_model(engine, casting.motionHandle)
                    var input = SCInput()
                    input.now = 0.25
                    input.pointer = SCPoint(x: 110, y: 200)
                    input.scale = 1
                    input.screen = SCDisplay(left: 0, top: 0, width: 942, height: 629)
                    for _ in 0..<45 {
                        input.now += 1.0 / 60
                        _ = sc_step(engine, sc_defaults(), input)
                    }
                    sc_request(engine, Clip.meow.rawValue)
                    input.now += 1.0 / 60
                    let result = sc_step(engine, sc_defaults(), input)
                    let board = Soundboard()
                    board.match(casting, speed: 1)
                    precondition(board.voice(for: result.cue) != nil)
                    let named = PetFile(name: "Amber", template: model.name, profile: recipe)
                    let made = try named.draft(files: files)
                    precondition(made.model.movement == family)
                    let png = StudioPreview.image(made.model, clip: .walk, yaw: 0.69, pixels: 196)
                    precondition(png?.height == 196 && model.family == CatModel.family(named: model.name))
                    variants += 1
                }
            }
        }
        precondition(variants == 36)
        var source = try PetFile.read(glb, starting: .cat)
        precondition(source.fit?.mode == .named && source.mesh?.named == true)
        source.movement = .redPanda
        var draft = try source.draft()
        prefs.preview(draft)
        precondition(prefs.cat == "Shadow" && prefs.customIDs.isEmpty)
        prefs.customizing = false
        precondition(prefs.cat == "Shadow" && prefs.incoming == nil)
        prefs.preview(draft)
        var profile = draft.profile
        profile.motion = .playful
        profile.welcome = .grab
        precondition(prefs.save(profile, on: draft.model))
        let id = prefs.cat
        let original = try library.file(id)
        precondition(
            prefs.thumbnail(for: id) != nil && FileManager.default.fileExists(atPath: original.path))
        let again = Preferences(store: store, library: library)
        precondition(again.cat == id && again.movement == .redPanda && again.family == .redPanda)
        precondition(again.profile.welcome == .grab && again.profile.motion == .playful)
        again.createPet()
        precondition(again.starter?.family == .redPanda && again.starter?.imported == nil)
        again.customizing = false
        precondition(again.cat == id && again.starter == nil)
        let fresh = try again.resolve(CatModel(url: draft.model.url)!)
        precondition(fresh.movement == .redPanda && fresh.imported?.fit == draft.model.imported?.fit)
        let bytes = try PetCheck.proof(draft.model)
        let restored = try PetCheck.proof(fresh)
        precondition(bytes == restored)
        let out = home.appendingPathComponent("Gift.shadowpet")
        let gift = PetFile(
            name: again.displayName, template: again.base, profile: again.profile,
            mesh: fresh.imported?.source)
        try gift.write(out)
        let text = try String(contentsOf: out, encoding: .utf8)
        precondition(!text.contains(id) && !text.contains("/Users/") && !text.contains("created"))
        draft = try PetFile.read(out, starting: .dog).draft()
        let reopened = try PetCheck.proof(draft.model)
        precondition(bytes == reopened)
        again.preview(draft)
        precondition(again.save(draft.profile, on: draft.model) && id != again.cat)
        let second = again.cat
        again.removePet(id)
        let remaining = try library.file(second)
        precondition(
            !FileManager.default.fileExists(atPath: original.path)
                && FileManager.default.fileExists(atPath: remaining.path))
        again.removePet(second)
        precondition(again.customIDs.isEmpty && !FileManager.default.fileExists(atPath: remaining.path))
        precondition(
            FileManager.default.fileExists(atPath: glb.path)
                && FileManager.default.fileExists(atPath: out.path))

        // Non-rigged meshes and negative OBJ indices. No material sidecars.
        let raw = Data(
            "v -1 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 1\nv 0 0 1 0 0 1\nf -4 -3 -2\nf -3 -4 -1\n".utf8)
        let unrigged = try PetOBJ.read(raw)
        precondition(!unrigged.named)
        for turns in 0...3 {
            for mode in [ModelFit.Mode.auto, .solid] {
                let skin = try unrigged.bind(to: fresh, fit: ModelFit(mode: mode, turns: turns))
                for point in skin.vertices {
                    let w = point.weights
                    precondition(Int(w.0) + Int(w.1) + Int(w.2) + Int(w.3) == 255)
                    precondition(point.bones.0 < 43 && point.position.2.isFinite)
                }
            }
        }
        precondition((try? unrigged.bind(to: fresh, fit: ModelFit(mode: .named))) == nil)
        precondition((try? PetOBJ.read(Data("v 0 0 0\nf -1 -7 993\n".utf8))) == nil)
        precondition((try? PetGLB.read(Data(repeating: 0, count: 100))) == nil)
        precondition((try? library.file("../outside")) == nil)
        let invalid = PetFile(name: "Unknown", template: "../Unknown")
        precondition((try? invalid.draft()) == nil)
        var mismatch = source
        mismatch.fit = ModelFit(mode: .auto, turns: -1)
        precondition((try? mismatch.draft()) == nil)
        var saturated = source
        saturated.eyes = "ZZZZZZ"
        precondition((try? saturated.draft()) == nil)
        print(
            "Imported, exported and reopened Acorn. Verified 36 movement combinations, auto fit, solid fit, cancellation, deletion and malformed files."
        )
    }
}
