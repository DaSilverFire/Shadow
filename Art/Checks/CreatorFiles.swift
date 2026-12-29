// Standalone verification, linked against a testable ShadowMac.
// CreatorFiles Assets/Cats Art/Creator/Workshop
// Always use a fresh defaults domain. Fixtures are read-only.
import AppKit
import ShadowCore
@testable import ShadowMac

@main @MainActor enum CreatorFiles {
    typealias Object = [String: Any]

    struct Fixture {
        let url: URL
        let file: PetFile
        let draft: PetDraft
    }

    static func example(_ name: String, on base: String, samples: URL, assets: URL) throws -> Fixture {
        let url = samples.appendingPathComponent(name + ".shadowpet")
        let body = assets.appendingPathComponent(base + ".cat")
        let bytes = try PetFile.data(from: url)
        let recipe = try PetFile.read(url, starting: .cat)
        precondition(recipe.name == name && recipe.template == base && recipe.version == 2)
        let draft = try recipe.draft(files: [body])
        let art = draft.profile.finish.workshop
        precondition(art.valid && art.fits(draft.model) && !art.dabs.isEmpty && !art.parts.isEmpty)
        precondition(art.face != FaceSculpt() && !draft.profile.finish.isPlain)
        precondition(art.topology == draft.model.paintID && draft.model.finish == recipe.finish)
        let export = PetFile(name: draft.profile.nickname, template: base, profile: draft.profile)
        let encoded = try JSONEncoder().encode(export)
        let decoded = try PetFile.decode(encoded)
        let reopened = try decoded.draft(files: [body])
        precondition(decoded.version == 2 && decoded.supportedRecipe)
        precondition(reopened.profile == draft.profile && reopened.model.finish == draft.model.finish)
        precondition(reopened.profile.finish.workshop == art)
        let original = try PetFile.decode(bytes)
        precondition(original.finish == decoded.finish && original.movement == decoded.movement)
        return Fixture(url: body, file: recipe, draft: draft)
    }

    static func invalidFiles(_ valid: Fixture) throws -> Int {
        let data = try JSONEncoder().encode(valid.file)
        let original = try JSONSerialization.jsonObject(with: data) as! Object
        let base = original["finish"] as! Object
        let workshop = base["creator"] as! Object
        let face = workshop["face"] as! Object
        let parts = workshop["parts"] as! [Object]
        let ink = workshop["dabs"] as! [Object]
        var count = 0

        func reject(_ bad: Object, _ reason: String) throws {
            let bytes = try JSONSerialization.data(withJSONObject: bad)
            do {
                let file = try PetFile.decode(bytes)
                _ = try file.draft(files: [valid.url])
            } catch is PetFileError {
                count += 1
                return
            } catch is DecodingError {
                count += 1
                return
            }
            fatalError("Accepted invalid recipe " + reason)
        }

        func badStyle(_ style: Object, _ label: String) throws {
            var finish = base
            finish["creator"] = style
            var bad = original
            bad["finish"] = finish
            try reject(bad, label)
        }

        for version in [0, 1, 3] {
            var bad = original
            bad["version"] = version
            try reject(bad, "creator with version \(version)")
        }
        // A valid external triangle is still incompatible with a stock
        // template's paint addresses and accessory mounts.
        var v = SCVertex()
        v.normal = (0, 0, 1)
        var u = v, w = v
        u.position = (1, 0, 0)
        w.position = (0, 1, 0)
        let mesh = try PetMeshSource(vertices: [v, u, w], triangles: [0, 1, 2])
        var external = original
        external["mesh"] = try JSONSerialization.jsonObject(with: JSONEncoder().encode(mesh))
        external["fit"] = try JSONSerialization.jsonObject(with: JSONEncoder().encode(ModelFit()))
        try reject(external, "custom mesh with Workshop parts")
        var plain = base
        plain.removeValue(forKey: "creator")
        var bad = original
        bad["finish"] = plain
        try reject(bad, "v2 with no design")
        try badStyle([:], "empty creator")
        for key in ["mascot", "anthro"] {
            var finish = base
            finish[key] = ["species": 2]
            var file = original
            file["finish"] = finish
            do {
                _ = try PetFile.decode(JSONSerialization.data(withJSONObject: file))
                fatalError("Unsupported body was silently dropped")
            } catch PetFileError.unsupportedDesign { count += 1 }
        }

        for field in ["cheeks", "muzzleWidth", "muzzleLength", "nose", "eyeSpacing",
                      "eyeSize", "eyeHeight", "earSpread", "earTilt"] {
            for value in [-101, 101] {
                var changed = face
                changed[field] = value
                var style = workshop
                style["face"] = changed
                try badStyle(style, field)
            }
        }
        for (key, value) in ["mount": 0, "shape": 8, "color": 0x1000000, "size": 161,
                             "x": -101, "y": 101, "depth": -101, "tilt": 181] {
            var piece = parts[0]
            piece[key] = value
            var style = workshop
            style["parts"] = [piece]
            try badStyle(style, key)
        }
        var style = workshop
        var basePiece = parts[0]
        basePiece["shape"] = 0
        style["parts"] = [basePiece, basePiece]
        try badStyle(style, "two bases on the same mount")
        var extra = basePiece
        extra["shape"] = 3
        style["parts"] = Array(repeating: extra, count: 25)
        try badStyle(style, "part limit")
        style = workshop
        style.removeValue(forKey: "topology")
        try badStyle(style, "paint without a mesh revision")
        for token in ["0", "FFFFFFFFFFFFFFFF", "0000000000000000"] {
            style["topology"] = token
            try badStyle(style, "wrong mesh revision")
        }
        style = workshop
        style["dabs"] = Array(repeating: ink[0], count: CreatorStyle.limit + 1)
        try badStyle(style, "stroke limit")
        let invalid: Object = ["triangle": Int(Int32.max), "u": -0.1, "v": 0.99,
                               "radius": 0.001, "angle": 4.0, "opacity": 1.1,
                               "softness": -0.1, "layer": 4, "color": 0x1000000, "shape": 4]
        for (key, value) in invalid {
            var dab = ink[0]
            if key == "v" { dab["u"] = 0.5 }
            dab[key] = value
            style["dabs"] = [dab]
            try badStyle(style, key)
        }
        return count
    }

    static func savedLooks(_ items: [Fixture], previous: PetDraft, store: UserDefaults) throws {
        let active = items[0]
        let id = "custom-" + UUID().uuidString
        var profile = active.draft.profile
        profile.created = Date(timeIntervalSinceReferenceDate: 12345)
        var initial = [id: profile, "Shadow": previous.profile]
        initial["Shadow"]?.template = nil
        initial["Shadow"]?.movement = nil
        // A pre-Workshop archive contains ordinary v1 profiles only.
        let old = ["Shadow": initial["Shadow"]!]
        let data = try JSONEncoder().encode(old)
        store.set(data, forKey: PetProfileArchive.classicKey)
        precondition(PetProfileArchive.load(from: store) == old)
        for other in items.dropFirst() {
            initial["custom-" + UUID().uuidString] = other.draft.profile
        }
        let sibling = "custom-" + UUID().uuidString
        var duplicate = profile
        duplicate.nickname = "Eclipse Light"
        duplicate.finish.workshop.clearPaint()
        initial[sibling] = duplicate
        precondition(PetProfileArchive.save(initial, to: store))
        precondition(PetProfileArchive.load(from: store) == initial)
        store.set(id, forKey: "cat")
        let prefs = Preferences(store: store)
        precondition(prefs.profile == profile && prefs.base == active.file.template)
        precondition(prefs.studio.save("First", for: prefs))
        var second = profile
        var edits = second.finish.workshop
        edits.face.cheeks = -47
        edits.parts[0].color = 0xe66a38
        edits.dabs[0].mirror.toggle()
        // Eclipse already has a collar. Add one item in each remaining
        // mount to exercise the preset precedence and restoration rules.
        for mount in 1...4 where !edits.parts.contains(where: { $0.mount == mount }) {
            edits.parts.append(WearPart.make(mount, 0))
        }
        second.finish.workshop = edits
        precondition(prefs.save(second, on: active.draft.model))
        precondition(prefs.studio.save("Second", for: prefs))
        let saved = prefs.studio.looks(id, prefs.base)
        precondition(saved.count == 2)
        let first = saved[1], last = saved[0]
        precondition(first.finish == profile.finish && last.finish == second.finish)
        for turn in 0..<8 {
            let reopened = Preferences(store: store)
            let next = turn.isMultiple(of: 2) ? first : last
            let model = try reopened.resolve(active.draft.model.bareBody)
            precondition(reopened.wearLook(next, model: model))
            let again = PetProfileArchive.load(from: store)
            precondition(again[id]?.finish == next.finish && again[id]?.created == profile.created)
            precondition(again[sibling] == duplicate && again["Shadow"] == old["Shadow"])
            precondition(reopened.studio.looks(id, reopened.base) == saved)
        }
        let restored = Preferences(store: store)
        restored.studio.remove(last)
        precondition(restored.studio.looks(id, restored.base) == [first])
        restored.studio.undo()
        let afterUndo = Preferences(store: store)
        precondition(afterUndo.studio.looks(id, afterUndo.base) == saved)
        precondition(afterUndo.profile.finish == second.finish)
        let template = active.draft.model.bareBody
        for collection in HearthOutfit.all {
            let alternate = collection.look(for: afterUndo)
            let model = try afterUndo.resolve(template)
            precondition(afterUndo.wearLook(alternate, model: model))
            let appearance = afterUndo.profile.finish
            precondition(appearance.workshop == edits)
            let visible = Set(appearance.visibleCreatorParts.map(\.mount))
            precondition(visible.contains(3)) // The custom collar survives clothing changes.
            precondition(!visible.contains(1))
            precondition(visible.contains(2) == (appearance.wardrobe.glasses == .none))
            precondition(visible.contains(4) == (appearance.wardrobe.back == .none))
        }
        let current = try afterUndo.resolve(template)
        precondition(afterUndo.wearLook(last, model: current))
        precondition(afterUndo.profile.finish.visibleCreatorParts == edits.parts)
        precondition(PetProfileArchive.load(from: store)[id] == second)
        var cleared = afterUndo.profile
        cleared.finish.workshop = CreatorStyle()
        precondition(cleared.finish.creator == nil)
        let v1 = PetFile(name: "Classic", template: prefs.base, profile: cleared)
        precondition(v1.version == 1 && v1.supportedRecipe)
        precondition(PetProfileArchive.save([:], to: store))
        precondition(PetProfileArchive.load(from: store).isEmpty)
    }

    static func main() throws {
        precondition(CommandLine.arguments.count == 3, "CreatorFiles Assets/Cats Art/Creator/Workshop")
        NSApplication.shared.setActivationPolicy(.prohibited)
        let assets = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let samples = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
        let fixtures = try [
            example("Eclipse", on: "Shadow", samples: samples, assets: assets),
            example("Valentine", on: "Biscuit", samples: samples, assets: assets),
            example("Stardust", on: "Clover", samples: samples, assets: assets)
        ]
        let rejects = try invalidFiles(fixtures[0])
        for turn in [-FurDab.halfTurn,-Double.pi,Double.pi,FurDab.halfTurn] {
            var f=fixtures[0].file
            f.finish!.creator!.dabs[0].angle=turn
            let bytes=try JSONEncoder().encode(f)
            let loaded=try PetFile.decode(bytes)
            _ = try loaded.draft(files:[fixtures[0].url])
            precondition(loaded.finish?.creator?.dabs.first?.angle == turn)
        }
        for angle in [FurDab.halfTurn.nextUp,-FurDab.halfTurn.nextUp] {
            var mark=fixtures[0].file.finish!.creator!.dabs[0]
            mark.angle=angle
            precondition(!mark.valid)
        }
        print("Both 180 degree endpoints and the corresponding binary32 values round-tripped.")
        let oldURL = samples.deletingLastPathComponent().appendingPathComponent("WildStudio/Sprout.shadowpet")
        let old = try PetFile.read(oldURL, starting: .cat)
        let draft = try old.draft(files: [fixtures[0].url])
        let roundTrip = PetFile(name: draft.profile.nickname, template: old.template, profile: draft.profile)
        precondition(old.version == 1 && roundTrip.version == 1 && old.finish == roundTrip.finish)
        precondition(roundTrip.finish?.creator == nil && roundTrip.finish?.groom != nil)
        let suite = "local.shadow.creator.files." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        try savedLooks(fixtures, previous: draft, store: store)
        print("CreatorFiles PASS • 3 Workshop recipes, Sprout v1, \(rejects) rejected fixtures, 8 look switches, delete and undo, \(HearthOutfit.all.count) presets")
    }
}
