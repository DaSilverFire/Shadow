import AppKit
import ShadowCore

@testable import ShadowMac

/// Run against a bundle with just the starter library. No app or system
/// settings are touched. Use MakeMotion.py --test to supply the fixtures.
@main @MainActor enum Editor043 {
    static func expectFailure(_ op: () throws -> Void) {
        do {
            try op()
            preconditionFailure("Invalid data accepted")
        } catch {}
    }

    static func sample(_ model: CatModel, _ clip: Clip, _ phase: Double) -> Data {
        var p = model.portrait(clip, phase: phase, yaw: -0.41, size: 106)
        precondition(p.boneCount == 48)
        return withUnsafeBytes(of: &p.skin) { Data($0.prefix(48 * 12 * 4)) }
    }

    static func checkArchive(_ actions: [PetAction]) throws {
        enum OldFamily: String, Decodable {
            case cat, dog, fox, rabbit, redPanda = "red panda", raccoon, otter, ferret
        }
        struct Old: Decodable { let movement: OldFamily? }
        let suite = "local.shadow.test.actions." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        var hybrid = PetProfile(nickname: "Pear", template: "Shadow", movement: .wolf, animations: actions)
        hybrid.created = Date(timeIntervalSinceReferenceDate: 120)
        var mixed = PetProfile(nickname: "Mint", template: "Biscuit", animations: actions)
        mixed.finish.equip(.head, from: .ranger)
        mixed.finish.equip(.clothes, from: .wow)
        var new = PetProfile(nickname: "Snack", template: "Nibbles", movement: .hamster)
        new.finish.wearMeme(.picnic)
        let original = [
            "custom-a": hybrid, "custom-b": mixed, "custom-c": new,
            "Shadow": PetProfile(animations: actions),
            "custom-d": PetProfile(template: "Noodle", movement: .skunk),
        ]
        precondition(PetProfileArchive.save(original, to: store))
        let bytes = store.data(forKey: PetProfileArchive.classicKey)!
        let old = try JSONDecoder().decode([String: Old].self, from: bytes)
        precondition(old.count == 3 && old["custom-a"]?.movement == nil)
        precondition(PetProfileArchive.load(from: store) == original)
        var oldSave = try JSONDecoder().decode([String: PetProfile].self, from: bytes)
        precondition(oldSave.values.allSatisfy { $0.animations == nil })
        oldSave["custom-b"]?.nickname = "New name"
        store.set(try JSONEncoder().encode(oldSave), forKey: PetProfileArchive.classicKey)
        let merged = PetProfileArchive.load(from: store)
        precondition(
            merged["custom-b"]?.nickname == "New name" && merged["custom-b"]?.finish == mixed.finish)
        precondition(
            merged["custom-a"] == hybrid && merged["custom-c"] == new
                && merged["custom-b"]?.animations == actions)
        oldSave["custom-b"]?.finish.wearMeme(.wow)
        oldSave["custom-a"] = nil
        store.set(try JSONEncoder().encode(oldSave), forKey: PetProfileArchive.classicKey)
        let again = PetProfileArchive.load(from: store)
        precondition(again["custom-a"] == nil && again["custom-b"]?.finish.memeKey == "wow")
        precondition(PetProfileArchive.save([:], to: store) && PetProfileArchive.load(from: store).isEmpty)
        print("Older profile reader, movement fallback, newer sets, saved poses, edits and deletion passed")
    }
    static func testClips(_ path: URL, _ temp: URL) throws -> [CatModel] {
        func fixture(_ name: String) -> URL { path.appendingPathComponent(name + ".glb") }
        for name in ["times", "target", "access", "nan", "sparse", "unknown"] {
            expectFailure { _ = try PetAction.readClips(fixture(name)) }
        }
        let one = try PetAction.readClips(fixture("Hello"))
        let two = try PetAction.readClips(fixture("two"))
        precondition(one.count == 1 && one[0].clip == .idle && two[0] == one[0] && two[1].slot == nil)
        let middle = PetKey.interpolated(in: one[0].frames, at: 0.32)
        precondition(middle[.tilt] < -0.47 && middle[.pawL] > 0.7 && middle[.earR] > 0.16)
        let file = try PetFile.read(fixture("AcornWave"), starting: .wolf)
        let bound = try file.draft()
        precondition(bound.model.movement == .wolf && bound.model.imported != nil)
        precondition(bound.profile.animations?.count == 1 && bound.model.actor?.keyedActions?.count == 1)
        let save = temp.appendingPathComponent("Shared.shadowpet")
        try PetFile(name: "Test", template: file.template, profile: bound.profile, mesh: file.mesh).write(
            save)
        let again = try PetFile.read(save, starting: .fox).draft()
        precondition(again.profile.animations == bound.profile.animations)
        for clip in Clip.allCases {
            for at in [0.0, 0.32, 0.73, 0.999] {
                precondition(sample(again.model, clip, at) == sample(bound.model, clip, at))
            }
        }
        let fromFile = try PetAction.readClips(save)
        precondition(fromFile == again.profile.animations)
        let old = try PetFile.read(path.appendingPathComponent("Mittens.shadowpet"), starting: .dog).draft()
        precondition(old.model.movement == .cat && old.profile.animations?.first?.clip == .idle)
        let player = try old.model.customized(PetProfile(animations: one))
        try checkArchive(two)
        print(
            "Linear, stepped and cubic GLB, mesh and clip-only import, duplicate actions, bad inputs and portable re-import passed"
        )
        return [player, old.model, again.model]
    }

    static func validate() throws {
        let frames = [PetKey(0), PetKey(0.4, ["nod": 0.62]), PetKey(1)]
        let base = PetAction(name: "Tilt", slot: "idle", frames: frames)
        for (i, keys) in [
            [PetKey(0)], [PetKey(0.01), PetKey(1)], [PetKey(0), PetKey(0.5)],
            [PetKey(0), PetKey(0.5), PetKey(0.499), PetKey(1)],
            [PetKey(0), PetKey(0.3), PetKey(0.3000001), PetKey(1)],
            [PetKey(0, ["leg": 0.2]), PetKey(1)], [PetKey(0, ["hop": Double.nan]), PetKey(1)],
            [PetKey(0, ["nod": 1.2]), PetKey(1)],
        ].enumerated() {
            var a = base
            a.frames = keys
            a.name = "Case \(i)"
            expectFailure { _ = try PetAction.checked([a]) }
        }
        expectFailure { _ = try PetAction.checked([base, base]) }
        var a = base
        a.slot = "script"
        expectFailure { _ = try PetAction.checked([a]) }
        a.slot = nil
        a.frames = (0...180).map { PetKey(Double($0) / 180) }
        expectFailure { _ = try PetAction.checked(Array(repeating: a, count: 23)) }
        expectFailure { _ = try PetAction.checked(Array(repeating: a, count: 65)) }
        a.frames.append(PetKey(1))
        expectFailure { _ = try PetAction.checked([a]) }
        let ids = Set(Clip.allCases.map(\.actionID))
        precondition(ids.count == 59 && PoseLane.allCases.count == 26)
        for clip in Clip.allCases {
            for curve in PoseCurve.allCases {
                var action = base
                action.slot = clip.actionID
                action.frames[0].curve = curve
                let keys = try PetAction.native([action])
                precondition(
                    keys.count == 3 && keys.first!.curve == curve.code && keys[1].clip == clip.rawValue)
            }
        }
    }

    static func checkEditing(_ body: CatModel, _ dest: URL) throws -> [CatModel] {
        let whole = try body.customized(PetProfile())
        var book = PoseBook()
        book.phase = 0.32
        book.edit { $0[.tilt] = -0.47 }
        precondition(book.selected == 1 && book.frames.count == 3)
        book.add()
        precondition(book.frames.count == 4 && book.phase > 0.32)
        book.removeKey()
        precondition(book.frames.count == 3 && book.phase == 0.32)
        let original = book.current!
        book.example(.wink)
        precondition(book.free == [0] && book.actions.count == 2 && book.current != original)
        book.use(0)
        precondition(book.current == original && book.free == [1])
        book.use(nil)
        precondition(book.current == nil && book.free.count == 2)
        book.append([original, original])
        precondition(book.current == original && book.free.count == 3)
        var profile = PetProfile(animations: book.actions)
        var changed = try whole.customized(profile)
        precondition(sample(changed, .idle, 0.32) != sample(whole, .idle, 0.32))
        for c in Clip.allCases where c != .idle {
            for t in [0.02, 0.17, 0.39, 0.51, 0.81, 0.99] {
                precondition(sample(changed, c, t) == sample(whole, c, t))
            }
        }
        precondition(sc_motion_key_count(changed.motionHandle, Clip.idle.rawValue) == 3)
        let released = { [weak old = changed.actor] in old == nil }
        profile.animations?[2].strength = 0.25
        changed = try changed.customized(profile)
        precondition(released() && changed.actor?.motionSource === whole.bareBody)
        profile.animations = nil
        changed = try changed.customized(profile)
        precondition(changed.actor == nil && sample(changed, .idle, 0.32) == sample(whole, .idle, 0.32))
        var result = [CatModel]()
        for sample in PoseBook.Example.allCases {
            var new = PoseBook()
            new.example(sample)
            let profile = PetProfile(nickname: "Try", animations: new.actions)
            result.append(try whole.customized(profile))
        }
        for family in PetSpecies.allCases {
            let plan = PetProfile(movement: family, animations: [original])
            let swap = try changed.customized(plan)
            let classic = try changed.customized(PetProfile(movement: family))
            precondition(swap.movement == family && swap.actor?.motionSource != nil)
            precondition(sample(swap, .idle, 0.32) != sample(classic, .idle, 0.32))
            precondition(sample(swap, .run, 0.61) == sample(classic, .run, 0.61))
            let restored = try swap.customized(PetProfile(movement: family))
            precondition(restored.movement == family && restored.actor?.motionSource == nil)
            precondition(sample(restored, .idle, 0.32) == sample(classic, .idle, 0.32))
        }
        print(
            "Insertion, interpolation, removal, assignment, presets, strength, ownership and unedited actions passed for 14 movement styles"
        )
        return result
    }

    static func board(_ pets: [CatModel], _ dest: URL) throws {
        let side = 148
        let width = side * 8
        let height = side * pets.count
        let c = CGContext(
            data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        for (i, pet) in pets.enumerated() {
            for (j, yaw) in [0.0, -0.54, -1.55, 2.87, 1.52, 0.32, -0.4, 0.12].enumerated() {
                autoreleasepool {
                    let at = [0.12, 0.26, 0.32, 0.35, 0.41, 0.55, 0.63, 0.81][j]
                    let rect = CGRect(
                        x: j * side, y: (pets.count - i - 1) * side, width: side, height: side)
                    c.setFillColor(
                        (j % 2 == 0
                            ? NSColor(calibratedRed: 1, green: 0.92, blue: 0.76, alpha: 1)
                            : NSColor(calibratedRed: 0.8, green: 0.86, blue: 1, alpha: 1)).cgColor)
                    c.fill(rect)
                    let image = StudioPreview.image(
                        pet, clip: .idle, yaw: yaw, pixels: side * 2, phase: at)!
                    c.interpolationQuality = .high
                    c.draw(image, in: rect)
                }
            }
        }
        let data = NSBitmapImageRep(cgImage: c.makeImage()!).representation(using: .png, properties: [:])!
        try data.write(to: dest)
    }

    static func appImport(_ folder: URL, _ out: URL) async throws {
        let suite = "shadow.test.open." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let storage = PetLibrary(out.appendingPathComponent("Tests"))
        let prefs = Preferences(store: store, library: storage)
        let current = prefs.cat
        func open(_ file: String, bodyOnly: Bool = false) async throws -> PetDraft {
            PetExchange.load(folder.appendingPathComponent(file), into: prefs, bodyOnly: bodyOnly)
            for _ in 0..<600 {
                if !prefs.importing { break }
                try await Task.sleep(nanoseconds: 15_000_000)
            }
            guard let draft = prefs.incoming, prefs.creating, prefs.customizing, prefs.fileIssue == nil
            else {
                preconditionFailure(prefs.fileIssue ?? "Missing draft")
            }
            return draft
        }
        let copy = try await open("Hello.glb")
        precondition(copy.origin == .clips && copy.profile.animations?.count == 1)
        precondition(prefs.cat == current && prefs.customIDs.isEmpty)
        prefs.customizing = false
        let body = try await open("AcornWave.glb", bodyOnly: true)
        precondition(body.model.imported != nil && body.profile.animations == nil)
        prefs.customizing = false
        let file = try await open("AcornWave.glb")
        var plan = file.profile
        plan.movement = .wolf
        let wolf = try file.model.customized(plan)
        precondition(prefs.save(plan, on: wolf))
        let wolfID = prefs.cat
        precondition(prefs.family == .wolf && prefs.customIDs == [wolfID])
        let fresh = Preferences(store: store, library: storage)
        let first = try fresh.resolve(CatModel(url: fresh.downloads.supply.file(fresh.base)!)!)
        precondition(first.movement == .wolf && first.actor?.keyedActions == file.profile.assignedActions)
        try fresh.duplicate(first)
        guard let duplicate = fresh.incoming else { preconditionFailure() }
        precondition(
            duplicate.origin == .copy && duplicate.model.imported?.source === first.imported?.source)
        var changed = duplicate.profile
        changed.animations = nil
        precondition(fresh.save(changed, on: try! duplicate.model.customized(changed)))
        let second = fresh.cat
        precondition(second != wolfID && fresh.profile.animations == nil)
        precondition(fresh.profile(for: wolfID).animations != nil && fresh.customIDs.count == 2)
        fresh.removePet(second)
        fresh.cat = wolfID
        fresh.createPet()
        if !fresh.downloads.installed.contains("Timber") {
            precondition(fresh.incoming?.model.imported != nil)
        }
        fresh.customizing = false
        fresh.removePet(wolfID)
        precondition(fresh.customIDs.isEmpty)
        print(
            "Clip-only, body-only and combined app imports, duplicate without overwriting, offline wolf movement and fresh launch passed"
        )
    }

    static func main() async throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout, nil)
        let fixtures = URL(fileURLWithPath: CommandLine.arguments[1])
        let out = URL(fileURLWithPath: CommandLine.arguments[2])
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
        try validate()
        try await appImport(fixtures, out)
        let examples = try testClips(fixtures, out)
        let rehearsals = try checkEditing(examples[0], out)
        try board(examples + rehearsals, out.appendingPathComponent("Poses.png"))
        print("Validated all slots and curves, rendered 72 example frames")
    }
}
