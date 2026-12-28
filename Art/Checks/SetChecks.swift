import AppKit
import ShadowCore
@testable import ShadowMac

/// The mixer uses the same importer and wearer as the application.
@MainActor enum SetChecks {
    static func check(_ files: [URL]) {
        var pieces = 0, drawings = 0
        for set in PetMeme.allCases {
            autoreleasepool {
                let pet = CatModel(url: files.first { CatModel.name($0) == set.family.favorite }!)!
                var whole = PetFinish()
                whole.wearMeme(set)
                whole.keepMemeCoat = true
                let saved = try! JSONEncoder().encode(whole)
                precondition(!String(decoding: saved, as: UTF8.self).contains("setPieces"))
                var mix = PetFinish()
                mix.keepMemeCoat = true
                for slot in set.pieces {
                    mix.equip(slot, from: set)
                    let ready = mix.count(in: set) == set.pieces.count
                    precondition(mix.validSet(for: pet.family))
                    precondition(mix.meme(for: pet.family) == (ready ? set : nil))
                    if [.head, .detail, .back].contains(slot) {
                        var one = PetFinish()
                        one.equip(slot, from: set)
                        let item = SetShelf.item(pet.wearing(one), slot: slot)!
                        precondition(min(item.width, item.height) > 8 && max(item.width, item.height) < 480)
                        drawings += 1
                    }
                    pieces += 1
                }
                let assembled = pet.wearing(mix)
                precondition(assembled.meme == set && mix.setPieces == set.items)
                let proof = try! PetCheck.proof(pet.wearing(whole))
                let rebuilt = try! PetCheck.proof(assembled)
                precondition(proof == rebuilt, "Set rendering differs for \(set.title)")
                for slot in set.pieces {
                    var changed = whole
                    changed.equip(slot, from: nil)
                    precondition(pet.wearing(changed).meme == nil && changed.count(in: set) == set.pieces.count - 1)
                    let profile = PetProfile(nickname: "Solo", finish: changed, motion: .playful)
                    let file = PetFile(name: "Solo", template: pet.name, profile: profile)
                    let bytes = try! JSONEncoder().encode(file)
                    let reopened = try! JSONDecoder().decode(PetFile.self, from: bytes).draft(files: files)
                    precondition(reopened.profile.finish == changed && reopened.model.meme == nil)
                    changed.equip(slot, from: set)
                    precondition(pet.wearing(changed).meme == set)
                }
            }
        }
        precondition(PetMeme.allCases.count == 54 && drawings == 64 && pieces == 130)
        print("Rebuilt 54 complete sets, checked \(pieces) individual pieces, \(drawings) separate models and every missing piece")
        mixing(files)
        combinations()
        olderReaders()
        separateTricks(files)
    }

    /// Some sets borrow the motion of a plain Free Roam trick. The outfit
    /// controls the greeting. It must never gate the plain act or its cues.
    private static func separateTricks(_ files: [URL]) {
        let acts: [(PetMeme, Int32)] = [(.cheer, 17), (.solo, 19), (.diver, 25),
                                        (.spa, 26), (.disco, 27), (.twist, 28),
                                        (.scholar, 29), (.ranger, 31), (.ember, 33), (.daisy, 35), (.wire, 37), (.trick, 40), (.float, 41), (.tropics, 43), (.forage, 45), (.relay, 46), (.marshal, 47), (.rose, 48), (.picnic, 49), (.dash, 50), (.cinema, 51), (.parade, 52), (.midnight, 53), (.wayfinder, 54), (.beekeeper, 55), (.snug, 56)]
        for (style, act) in acts {
            let base = CatModel(url: files.first { CatModel.name($0) == style.family.favorite }!)!
            var outfit = PetFinish()
            outfit.wearMeme(style)
            let full = base.wearing(outfit)
            outfit.equip(style.pieces.last!, from: nil)
            let partial = base.wearing(outfit)
            precondition(base.meme == nil && partial.meme == nil && full.meme == style)
            func motion(_ pet: CatModel) -> [Data] {
                let engine = sc_create(341)!
                defer { sc_destroy(engine) }
                sc_use_model(engine, pet.motionHandle)
                var frame = SCRoamFrame()
                frame.move = Int32(SCRoamWatch.rawValue)
                frame.clip = Int32(SCIdle.rawValue)
                frame.meme = act
                frame.memeSide = 1
                frame.size = 96
                frame.anchor = SCPoint(x: -920, y: 365)
                return (1...30).map { i in
                    frame.memePhase = Double(i) / 31
                    let stamp = frame.memePhase * sc_roam_meme_seconds(act)
                    var picture = SCPortrait()
                    _ = sc_roam_pose(engine, frame, sc_defaults(), stamp, &picture)
                    var at = 0.0
                    precondition(sc_motion_progress(engine, &at) == style.kind && at == frame.memePhase)
                    precondition(picture.boneCount == 48 && sc_flourish_active(engine) == 0)
                    return withUnsafeBytes(of: picture.skin) { Data($0) }
                }
            }
            let bare = motion(base)
            precondition(Set(bare).count > 5 && bare == motion(partial) && bare == motion(full))
        }
        print("\(acts.count) plain Free Roam acts kept identical motion and cues with no set, part of a set and a full set")
    }

    /// Simulate a library rewritten by a reader that knows the ordinary
    /// wardrobe and the old full sets, but does not know setPieces.
    private static func olderReaders() {
        let domain = "local.shadow.tests.outfits." + UUID().uuidString
        let store = UserDefaults(suiteName: domain)!
        defer { store.removePersistentDomain(forName: domain) }
        var pep = PetProfile(nickname: "Pep")
        pep.finish.wardrobe.hat = .santa
        pep.finish.wardrobe.clothes = .nordic
        pep.finish.equip(.head, from: .cheer)
        pep.finish.equip(.clothes, from: .bongo)
        pep.finish.keepMemeCoat = true
        pep.finish.useRegularReaction = true
        var custom = pep
        custom.template = "Shadow"
        custom.created = Date(timeIntervalSinceReferenceDate: 121)
        custom.finish.equip(.clothes, from: .cheer)
        let id = "custom-test"
        let key = PetProfileArchive.classicKey
        let start = ["Shadow": pep, id: custom]
        // Build 55 wrote inline selections before the compatibility key existed.
        store.set(try! JSONEncoder().encode(start), forKey: key)
        precondition(PetProfileArchive.load(from: store) == start)
        var old = start
        old["Shadow"]?.finish.setPieces = nil
        old[id]?.finish.setPieces = nil
        old["Miso"] = PetProfile(nickname: "Other")
        store.set(try! JSONEncoder().encode(old), forKey: key)
        let restored = PetProfileArchive.load(from: store)
        precondition(restored["Shadow"] == pep && restored[id] == custom && restored["Miso"] == old["Miso"])
        // Explicit wardrobe edits, deleted designs and replacement pets win.
        old["Shadow"]?.finish.wearMeme(.gnarp)
        old[id]?.created = Date(timeIntervalSinceReferenceDate: 999)
        store.set(try! JSONEncoder().encode(old), forKey: key)
        precondition(PetProfileArchive.load(from: store) == old)
        precondition(PetProfileArchive.save(start, to: store))
        old[id] = nil
        old["Shadow"]?.finish = PetFinish()
        store.set(try! JSONEncoder().encode(old), forKey: key)
        precondition(PetProfileArchive.load(from: store) == old)
        precondition(PetProfileArchive.save(start, to: store))
        precondition(PetProfileArchive.save([:], to: store))
        precondition(PetProfileArchive.load(from: store).isEmpty)
        print("Recovered mixes across an older save and respected replacements, wardrobe edits and deletion")
    }

    static func selections(_ family: PetSpecies) -> [PetFinish] {
        let sets = PetMeme.allCases.filter { $0.family == family }
        var choices = [PetFinish()]
        for slot in SetPiece.allCases {
            let prior = choices
            for set in sets where set.pieces.contains(slot) {
                choices += prior.map { base in
                    var outfit = base
                    outfit.equip(slot, from: set)
                    return outfit
                }
            }
        }
        return choices
    }

    // Match each set's required pieces independently of the engine's
    // head/back shortcut. A backpack and hat can belong to the same set.
    private static func combinations() {
        var count = 0, active = 0, doubles = 0
        for family in PetSpecies.allCases {
            let sets = PetMeme.allCases.filter { $0.family == family }
            var seen = Set<[String: String]>()
            for var item in selections(family) {
                let keys = item.pieceKeys
                precondition(seen.insert(keys).inserted && item.validSet(for: family))
                let matches = sets.filter { set in set.items.allSatisfy { keys[$0.key] == $0.value } }
                let expected = matches.first { $0.pieces.contains(.head) } ?? matches.first
                precondition(item.meme(for: family) == expected)
                if matches.count > 1 {
                    precondition(Set(matches) == [.leaves, .phone] && expected == .leaves)
                    var changed = item
                    changed.equip(.head, from: nil)
                    precondition(changed.meme(for: family) == .phone)
                    doubles += 1
                }
                count += 1
                if expected != nil { active += 1 }
                item.wardrobe.hat = .santa
                item.wardrobe.glasses = .round
                item.wardrobe.back = .pack
                item.wardrobe.clothes = .nordic
                item.wear = .scarf
                item.coat = 0x839ab1
                let shown = item.appearance(for: family)
                let hidden = keys["head"] != nil || keys["detail"] != nil
                precondition(shown.wardrobe.hat == (hidden ? .none : .santa))
                precondition(shown.wardrobe.glasses == (keys["head"] == "toast" ? .none : .round))
                precondition(shown.wardrobe.back == (keys["back"] == nil ? .pack : .none))
                if keys["clothes"] == nil { precondition(shown.wardrobe.clothes == .nordic) }
                if keys["neck"] == nil { precondition(shown.wear == .scarf) }
                if expected == nil { precondition(shown.coat == item.coat) }
                item.keepMemeCoat = true
                precondition(item.appearance(for: family).coat == item.coat && item.meme(for: family) == expected)
                let bytes = try! JSONEncoder().encode(item)
                let restored = try! JSONDecoder().decode(PetFinish.self, from: bytes)
                precondition(restored == item && restored.meme(for: family) == expected)
            }
        }
        precondition((count, active, doubles) == (2704, 365, 1))
        print("Checked \(count) combinations, \(active) active reactions and \(doubles) pair of distinct full sets")
    }

    /// Optional longer pass. Use a padded surface to see if an ear, prop or
    /// effect would have escaped the editor. Keep the slot order and output
    /// stable so the Windows verifier can read the same set of poses.
    static func framing(_ files: [URL]) {
        let side = 224, pad = 54, renderer = CatRenderer.shared!
        let n = side + 2 * pad
        let canvas = renderer.canvas(wide: n, high: n)!
        var total = 0, active = 0, outfits = 0, minimum = n, outside = 0
        func measure() -> [Int] {
            let surface = canvas.surface
            surface.lock(options: .readOnly, seed: nil)
            defer { surface.unlock(options: .readOnly, seed: nil) }
            let pixels = surface.baseAddress.assumingMemoryBound(to: UInt8.self)
            var left = n, top = n, right = n, bottom = n, cropped = 0
            for y in 0..<n {
                let row = pixels + y * surface.bytesPerRow
                for x in 0..<n where row[x * 4 + 3] >= 192 {
                    left = min(left, x)
                    top = min(top, y)
                    right = min(right, n - 1 - x)
                    bottom = min(bottom, n - 1 - y)
                    if x < pad || x >= n-pad || y < pad || y >= n-pad { cropped += 1 }
                }
            }
            precondition(left < n, "Empty frame")
            outside += cropped
            let margin = min(left, top, right, bottom) - pad
            minimum = min(minimum, margin)
            return [cropped, margin, left-pad, top-pad, right-pad, bottom-pad]
        }
        for family in PetSpecies.allCases {
            let base = CatModel(url: files.first { CatModel.name($0) == family.favorite }!)!
            for (index, finish) in selections(family).enumerated() {
                let pet = base.wearing(finish)
                let kind = pet.meme?.kind ?? 0
                let steps = kind == 0 ? 2 : 9
                let name = family.rawValue.replacingOccurrences(of: " ", with: "_") + "_\(index)"
                let slots = SetPiece.allCases.map { finish.piece($0)?.rawValue ?? "_" }
                print("Combination", name, kind, slots.joined(separator: "."), separator: "\t")
                outfits += 1
                if kind != 0 { active += 1 }
                let views = [pet.meme?.heading ?? -0.475, Double.pi / 2, -Double.pi / 2, Double.pi * 1.25]
                for (angle, yaw) in views.enumerated() {
                    let camera = StudioPreview.Framing(pet, .idle, yaw, replay: kind)
                    for i in 0..<steps {
                        autoreleasepool {
                            let t = Double(i) / Double(steps)
                            let advance = kind == 0 ? t : t * sc_flourish_seconds(kind) / Clip.idle.seconds
                            let phase = (0.085 + advance).truncatingRemainder(dividingBy: 1)
                            let (pose, root) = camera.pose(pet, .idle, yaw, Double(side), phase, progress: t)
                            precondition(pose.reaction == (i == 0 ? 0 : kind))
                            let origin = CGPoint(x: root.x + Double(pad), y: root.y + Double(pad))
                            precondition(renderer.draw(pet, pose, on: canvas, root: origin, pixels: 1,
                                                       outline: !pet.hasPaleLine))
                            let m = measure()
                            print("Checked", "\(name)-\(angle)-\(i)", m[0], m[1], angle, i,
                                  m[2], m[3], m[4], m[5], camera.scale, separator: "\t")
                            total += 1
                        }
                    }
                }
            }
        }
        print("Outfits", outfits, "Active", active)
        print("Coverage", total, "poses. Outside", outside, "minimum margin", minimum)
        precondition(outfits == 2704 && active == 365 && total == 31852 && outside == 0 && minimum >= 2)
    }

    private static func mixing(_ files: [URL]) {
        let base = CatModel(url: files.first { CatModel.name($0) == "Shadow" }!)!
        var plain = PetFinish()
        plain.wardrobe.hat = .santa
        plain.wardrobe.clothes = .nordic
        plain.eyes = 0xffbc4c
        var mixed = plain
        mixed.wearMeme(.cheer)
        mixed.equip(.clothes, from: .bongo)
        let bow = base.wearing(mixed)
        precondition(bow.meme == nil && bow.setSilhouette == .cheer)
        precondition(bow.appearance.wardrobe.hat == .none && bow.appearance.wardrobe.clothTint == 0x1a9994)
        precondition(bow.appearance.eyes == plain.eyes)
        var coat = mixed.appearance(for: .cat)
        coat.wardrobe.clothes = .knit
        mixed.replace(.clothes, with: coat)
        precondition(mixed.setPieces == ["head": "cheer"] && mixed.wardrobe.clothes == .knit)
        let name = "local.shadow.tests.mixer." + UUID().uuidString
        let store = UserDefaults(suiteName: name)!
        defer { store.removePersistentDomain(forName: name) }
        let fav = PetProfile(nickname: "Jumper", finish: mixed)
        precondition(PetProfileArchive.save(["Shadow": fav], to: store))
        let saved = PetProfileArchive.load(from: store)["Shadow"]!
        precondition(saved.finish == mixed && saved.nickname == "Jumper")
        var next = saved.finish
        next.equip(.clothes, from: .cheer)
        let whole = base.wearing(next)
        precondition(whole.meme == .cheer)
        var switched = fav
        switched.finish = next
        switched.movement = .dog
        let different = try! base.customized(switched)
        precondition(different.setSilhouette == nil && different.meme == nil && different.appearance == next)
        next.wearMeme(nil)
        plain.wardrobe.clothes = .knit
        precondition(next == plain)
        for invalid in [[:], ["head": "solo"], ["head": "unknown"], ["detail": "cheer"],
                        ["back": "cheer"], ["notASlot": "cheer"], ["action": "cheer"]] {
            var broken = PetFinish()
            broken.setPieces = invalid
            let file = PetFile(name: "Bad", template: "Shadow", profile: PetProfile(finish: broken))
            precondition((try? file.draft(files: files)) == nil)
        }
        var both = mixed
        both.memeKey = "cheer"
        precondition(!both.validSet(for: .cat))
        LookChecks.contacts(bow, greetingOnly: Int32(SCFlourishKiss.rawValue))
        LookChecks.contacts(whole, greetingOnly: PetMeme.cheer.kind)
        var regular = whole.finish
        regular.useRegularReaction = true
        LookChecks.contacts(base.wearing(regular), greetingOnly: Int32(SCFlourishKiss.rawValue))
        print("Bow, jacket, ordinary rack, relaunch, invalid files, motion rules and three double-click choices passed")
    }
}
