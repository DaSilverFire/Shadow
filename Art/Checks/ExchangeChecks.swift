import AppKit
import ShadowCore

@testable import ShadowMac

/// Tests run in a disposable library, including a new preference instance
/// after saving. They do not touch the logged-in user's pet files.
@MainActor enum ExchangeChecks {
    /// Older releases reject an unknown movement anywhere in the dictionary.
    /// Exercise how an old client reads, edits and deletes the compatible rows.
    static func rollback() throws {
        enum OriginalFamily: String, Decodable { case cat, dog, fox, rabbit, panda = "red panda", raccoon }
        struct OldPet: Decodable { let movement: OriginalFamily? }
        let suite = "local.shadow.tests.profileRollback." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let original = "petProfiles.v1"
        let hybrid = PetProfile(nickname:"Mittens",template:"Shadow",movement:.otter)
        let early = [
            "custom-1":hybrid,
            "custom-2":PetProfile(nickname:"Dot",template:"Brook"),
            "custom-3":PetProfile(nickname:"Foxy",template:"Biscuit",movement:.fox),
            "custom-4":PetProfile(nickname:"Coil",template:"Pretzel",movement:.ferret),
            "Noodle":PetProfile(nickname:"Dook"),
        ]
        let before = try JSONEncoder().encode(early)
        precondition((try? JSONDecoder().decode([String:OldPet].self, from:before)) == nil)
        store.set(before, forKey: original)
        let current = Preferences(store:store)
        precondition(current.profiles == early && current.customIDs.count == 4)
        let previousData = store.data(forKey: original)!
        let old = try JSONDecoder().decode([String:OldPet].self, from:previousData)
        precondition(Set(old.keys)==["custom-1","custom-3"])
        precondition(old["custom-1"]?.movement == nil && old["custom-3"]?.movement == .fox)
        var edited = try JSONDecoder().decode([String:PetProfile].self, from:previousData)
        edited["custom-3"] = nil
        edited["custom-1"]?.nickname = "Mittens 🐾"
        store.set(try JSONEncoder().encode(edited), forKey:original)
        let again = Preferences(store:store)
        precondition(again.profiles["custom-1"]?.nickname == "Mittens 🐾")
        precondition(again.profiles["custom-1"]?.movement == .otter)
        precondition(again.profiles["custom-3"] == nil && again.profiles.count == 4)
        precondition(again.profiles["custom-4"] == early["custom-4"])
        edited["custom-1"]?.movement = .rabbit
        store.set(try JSONEncoder().encode(edited), forKey:original)
        precondition(Preferences(store:store).profiles["custom-1"]?.movement == .rabbit)
        edited["custom-1"] = nil
        store.set(try JSONEncoder().encode(edited), forKey:original)
        precondition(Preferences(store:store).profiles["custom-1"] == nil)
        precondition(PetProfileArchive.save([:],to:store))
        precondition(store.data(forKey:PetProfileArchive.extraKey) == nil)
        precondition(Preferences(store:store).profiles.isEmpty)
        print("Earlier pet libraries keep their edits across downgrades, new templates and motion overrides")
    }

    static func names(in home: URL) throws {
        let marks = String(repeating: "E\u{301}", count: 18)
        let paws = "abcdefghijklmnopq🐾"
        let night = "abcdefghijklmnopq🐈‍⬛"
        let families = String(repeating: "👨‍👩‍👧‍👦", count: 18)
        let galaxies = String(repeating: "🌌", count: 10)
        let pairs = [(paws, paws), ("ABCDEFGHIJKLMNO🌿🌿🌿", "ABCDEFGHIJKLMNO🌿🌿🌿"), (marks, marks),
            (galaxies, galaxies), ("\u{3000}Chai\u{3000}", "Chai"), ("\u{2003}Mika\u{2003}", "Mika"),
            (night+"Z", night), (families, families), ("🐈‍⬛", "🐈‍⬛"), ("A\nB", "A B"),
            ("A\u{202E}B","A B"), ("a\u{200C}b", "a\u{200C}b")]
        for (index,pair) in pairs.enumerated() {
            let draft = try PetFile(name:pair.0,template:"Shadow").draft()
            precondition(draft.profile.nickname == pair.1 && draft.profile.nickname.count <= 18)
            let file = home.appendingPathComponent("Named-\(index).shadowpet")
            try PetFile(name:draft.profile.nickname,template:"Shadow",profile:draft.profile).write(file)
            let restored = try PetFile.read(file, starting:.cat).draft()
            precondition(restored.profile.nickname == pair.1)
        }
        precondition(PetExchange.suggestedFilename(night) == night+".shadowpet")
        let long = PetExchange.suggestedFilename(families)
        precondition(long.utf8.count <= 255 && long == String(families.prefix(9)) + ".shadowpet")
        precondition(PetExchange.suggestedFilename("...") == "Pet.shadowpet")
        precondition(PetExchange.suggestedFilename("A/B:C\\D") == "A-B-C-D.shadowpet")
        precondition(PetProfile.limited("A" + String(repeating: "\u{301}", count: 260)).isEmpty)
        print("Verified 18-character names, joined emoji, input controls and safe export filenames")
    }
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
        try names(in: home)
        try rollback()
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
        precondition(variants == 196 && variants == PetSpecies.allCases.count * PetSpecies.allCases.count)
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
            "Imported, exported and reopened Acorn. Verified \(variants) movement combinations, auto fit, solid fit, cancellation, deletion and malformed files."
        )
    }
}
