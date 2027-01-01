import AppKit
import ShadowCore

/// A pet inherits shared settings until a personality is chosen.
struct PetMotion: Equatable, Codable {
    var speed: Double
    var sensitivity: Double
    var delay: Double
    var napAfter: Double

    static let standard = Self(speed: 1, sensitivity: 1, delay: 15, napAfter: 60)
    static let mellow = Self(speed: 0.8, sensitivity: 0.7, delay: 8, napAfter: 35)
    static let curious = Self(speed: 1.05, sensitivity: 1.2, delay: 15, napAfter: 60)
    static let playful = Self(speed: 1.3, sensitivity: 1.55, delay: 25, napAfter: 100)

    /// Both intervals start at the last movement. Leave time to lower the head.
    static func naps(after sit: Double) -> ClosedRange<Double> {
        (min(60, max(1, sit)) / 5).rounded(.up) * 5 + 5 ... 300
    }
    static func nap(_ seconds: Double, after sit: Double) -> Double {
        let range = naps(after: sit)
        return min(range.upperBound, max(range.lowerBound, seconds.isFinite ? seconds : 60))
    }

    var safe: Self {
        let limits = sc_sanitize(SCOptions(size: 108, speed: speed, sensitivity: sensitivity, idleDelay: delay))
        return Self(speed: limits.speed, sensitivity: limits.sensitivity, delay: max(1, limits.idleDelay),
                    napAfter: Self.nap(napAfter, after: limits.idleDelay))
    }
}

/// A created pet stores a recipe referencing its original rig. Two pets may
/// have the same name or share a rig without sharing edits.
struct PetProfile: Equatable, Codable {
    var nickname = ""
    var finish = PetFinish()
    var accent: UInt32?
    var motion: PetMotion?
    var template: String?
    var created: Date?
    var movement: PetSpecies?
    var fit: ModelFit?
    var favorite: Greeting?
    var animations: [PetAction]?
    var welcome: Greeting {
        get { favorite ?? .surprise }
        set { favorite = newValue == .surprise ? nil:newValue }
    }

    static let nameLimit = 18
    static let nameByteLimit = 512
    // Joiners connect letters and emoji inside one visible character.
    // Foundation includes them in controlCharacters along with line breaks.
    private static let joiners = CharacterSet(charactersIn: "\u{200C}\u{200D}")
    private static let breaks = CharacterSet.controlCharacters.union(.newlines).subtracting(joiners)
    private static let ends = CharacterSet.whitespacesAndNewlines.union(joiners)

    static func limited(_ value: String, bytes: Int = nameByteLimit) -> String {
        let prefix = value.prefix(nameLimit)
        if prefix.utf8.count <= bytes { return String(prefix) }
        var result = "", remaining = bytes
        for character in prefix {
            remaining -= character.utf8.count
            if remaining < 0 { break }
            result.append(character)
        }
        return result
    }

    static func cleanName(_ value: String) -> String {
        let name = value.components(separatedBy: breaks).joined(separator: " ")
            .trimmingCharacters(in: ends)
        return limited(name).trimmingCharacters(in: ends)
    }

    func clean(for id: String) -> Self {
        var profile = self
        let name = Self.cleanName(nickname)
        if !profile.finish.furColors.valid { profile.finish.regions = nil }
        profile.nickname = name == id ? "" : name
        profile.motion = motion?.safe
        profile.animations = try? PetAction.checked(animations)
        if let fit, !fit.valid { profile.fit = ModelFit() }
        return profile
    }

    func theme(_ original: SIMD3<Double>) -> SIMD3<Double> {
        guard let rgb = accent ?? finish.look?.accent else { return original }
        return Look.readable(SIMD3<Double>(PetFinish.rgb(rgb)))
    }
}

/// The 0.4.0 reader decodes the whole profile dictionary at once. An
/// unfamiliar movement would make even a favorite saved years ago vanish.
/// Keep existing templates editable there, with their own gait as a fallback.
/// The public .shadowpet format still carries the full choice in one file.
struct PetProfileArchive: Codable {
    static let classicKey = "petProfiles.v1"
    static let extraKey = "petProfiles.riverside.v1"
    private static let outfitsKey = "petProfiles.outfits.v1"
    // A reader from 0.6.1 rejects the entire dictionary on an unknown hat.
    // Keep the new choice outside all shared dictionaries, including mixes.
    private static let orangeKey = "petProfiles.orange.v1"
    private struct Orange: Codable {
        let template: String?
        let created: Date?
        let tint: UInt32?
    }
    // Even one unknown enum value can stop older readers from opening
    // every pet. Remove Gala choices before writing any shared dictionary.
    // The original recipe and individually stored SavedLook rows stay whole.
    private static let galaKey = "petProfiles.gala.v1"
    private struct Gala: Codable {
        let template: String?
        let created: Date?
        private var pieces = PetFinish.Wardrobe()
        private var clockWear: PetFinish.Wear?

        init?(takingFrom profile: inout PetProfile) {
            template = profile.template
            created = profile.created
            var w = profile.finish.wardrobe
            if w.hat == .fireworks || w.hat == .sparkler {
                pieces.hat = w.hat
                pieces.hatTint = w.hatTint
                w.hat = .none
                w.hatTint = nil
            }
            if w.clothes == .gala {
                pieces.clothes = w.clothes
                pieces.clothTint = w.clothTint
                w.clothes = .none
                w.clothTint = nil
            }
            if w.glasses == .year {
                pieces.glasses = w.glasses
                pieces.eyeTint = w.eyeTint
                w.glasses = .none
                w.eyeTint = nil
            }
            if w.back == .confetti || w.back == .firework {
                pieces.back = w.back
                pieces.backTint = w.backTint
                w.back = .none
                w.backTint = nil
            }
            if profile.finish.charm == .clock {
                clockWear = profile.finish.wear
                profile.finish.charm = .none
            }
            guard !pieces.isPlain || clockWear != nil else { return nil }
            profile.finish.wardrobe = w
        }

        func restore(into profile: inout PetProfile) {
            guard profile.template == template, profile.created == created else { return }
            // Honor each slot changed in an older installation independently.
            var w = profile.finish.wardrobe
            if w.hat == .none, w.hatTint == nil, pieces.hat == .fireworks || pieces.hat == .sparkler {
                w.hat = pieces.hat
                w.hatTint = pieces.hatTint
            }
            if w.clothes == .none, w.clothTint == nil, pieces.clothes == .gala {
                w.clothes = pieces.clothes
                w.clothTint = pieces.clothTint
            }
            if w.glasses == .none, w.eyeTint == nil, pieces.glasses == .year {
                w.glasses = pieces.glasses
                w.eyeTint = pieces.eyeTint
            }
            if w.back == .none, w.backTint == nil, pieces.back == .confetti || pieces.back == .firework {
                w.back = pieces.back
                w.backTint = pieces.backTint
            }
            if let clockWear, profile.finish.charm == .none, profile.finish.wear == clockWear {
                profile.finish.charm = .clock
            }
            profile.finish.wardrobe = w
        }
    }

    // 0.4.2 decodes all families together. Protect its two archives from
    // future enum cases and keep editor tracks through an older app's save.
    private static let groveKey = "petProfiles.grove.v1"
    private struct Grove: Codable {
        var bodies: [String: PetProfile] = [:]
        var layers: [String: Layer] = [:]
        struct Layer: Codable {
            let template: String?
            let created: Date?
            var movement: PetSpecies?
            var animations: [PetAction]?
            var finish: PetFinish?
        }
        mutating func separate(_ value: PetProfile, id: String) -> PetProfile? {
            if CatModel.grove[value.template ?? id] != nil {
                bodies[id] = value
                return nil
            }
            var base = value
            var layer = Layer(template: base.template, created: base.created, animations: base.animations)
            base.animations = nil
            switch base.movement {
            case .squirrel, .skunk, .hamster, .guineaPig, .wolf, .bear:
                layer.movement = base.movement
                base.movement = nil
            default: break
            }
            if base.finish.pieceKeys.values.contains(where: {
                PetMeme(rawValue:$0).map { $0.kind >= PetMeme.scholar.kind } ?? false
            }) {
                layer.finish = base.finish
                base.finish.setPieces = nil
                base.finish.memeKey = nil
            }
            if layer.movement != nil || layer.animations != nil || layer.finish != nil { layers[id] = layer }
            return base
        }
        func restore(into entries: inout [String: PetProfile]) {
            entries.merge(bodies) { old, _ in old }
            for (id, layer) in layers {
                guard var profile = entries[id], layer.template == profile.template,
                      layer.created == profile.created else { continue }
                if profile.movement == nil { profile.movement = layer.movement }
                if profile.animations == nil { profile.animations = layer.animations }
                if var underlying = layer.finish {
                    underlying.setPieces = nil
                    underlying.memeKey = nil
                    if underlying == profile.finish, let finish = layer.finish,
                       finish.validSet(for: CatModel.family(named: profile.template ?? id)) { profile.finish = finish }
                }
                entries[id] = profile
            }
        }
    }

    private var additions: [String: PetProfile] = [:]
    private var moves: [String: PetSpecies] = [:]

    // Older apps rewrite both profile dictionaries when editing just one
    // pet. Their encoders discard setPieces, including on untouched pets.
    // Keep that layer in a key they leave alone. Only reapply it to the
    // same pet with exactly the same underlying wardrobe.
    private struct MixedOutfit: Equatable, Codable {
        let template: String?
        let created: Date?
        let finish: PetFinish

        init?(_ profile: PetProfile) {
            guard profile.finish.setPieces != nil, profile.fit == nil else { return nil }
            template = profile.template
            created = profile.created
            finish = profile.finish
        }

        func restored(on profile: PetProfile, id: String) -> PetFinish? {
            guard profile.template == template, profile.created == created, profile.fit == nil,
                  finish.setPieces != nil, profile.finish.setPieces == nil,
                  finish.validSet(for: CatModel.family(named: template ?? id)) else { return nil }
            var underlying = finish
            underlying.setPieces = nil
            return underlying == profile.finish ? finish : nil
        }
    }

    private static func saveOutfits(_ outfits: [String: MixedOutfit], to store: UserDefaults) -> Bool {
        if outfits.isEmpty {
            store.removeObject(forKey: outfitsKey)
        } else {
            guard let bytes = try? JSONEncoder().encode(outfits) else { return false }
            store.set(bytes, forKey: outfitsKey)
        }
        return true
    }

    private static func newBody(_ name: String) -> Bool {
        CatModel.otters[name] != nil || CatModel.ferrets[name] != nil || CatModel.riversideDogs[name] != nil
    }
    private static func newMove(_ family: PetSpecies?) -> Bool {
        family == .otter || family == .ferret
    }

    static func save(_ profiles: [String: PetProfile], to store: UserDefaults) -> Bool {
        var classic = [String: PetProfile]()
        var extra = Self()
        var grove = Grove()
        var compatible = profiles
        var gala = [String: Gala]()
        var oranges = [String: Orange]()
        for (id, original) in profiles {
            var profile = original
            if let layer = Gala(takingFrom: &profile) {
                gala[id] = layer
                compatible[id] = profile
            }
            guard profile.finish.wardrobe.hat == .orange else { continue }
            oranges[id] = Orange(template: profile.template, created: profile.created,
                                 tint: profile.finish.wardrobe.hatTint)
            compatible[id]?.finish.wardrobe.hat = .none
            compatible[id]?.finish.wardrobe.hatTint = nil
        }
        for (id, original) in compatible {
            guard var profile = grove.separate(original, id:id) else { continue }
            if newBody(profile.template ?? id) {
                extra.additions[id] = profile
            } else {
                if newMove(profile.movement) {
                    extra.moves[id] = profile.movement
                    profile.movement = nil
                }
                classic[id] = profile
            }
        }
        let encoder = JSONEncoder()
        guard let prior = try? encoder.encode(classic), let more = try? encoder.encode(extra),
              let modern = try? encoder.encode(grove),
              let hats = try? encoder.encode(oranges),
              let party = try? encoder.encode(gala),
              saveOutfits(compatible.compactMapValues(MixedOutfit.init), to: store) else { return false }
        if gala.isEmpty { store.removeObject(forKey: galaKey) }
        else { store.set(party, forKey: galaKey) }
        if oranges.isEmpty { store.removeObject(forKey: orangeKey) }
        else { store.set(hats, forKey: orangeKey) }
        if grove.bodies.isEmpty && grove.layers.isEmpty { store.removeObject(forKey: groveKey) }
        else { store.set(modern, forKey: groveKey) }
        if extra.moves.isEmpty && extra.additions.isEmpty {
            store.removeObject(forKey: extraKey)
        } else {
            store.set(more, forKey: extraKey)
        }
        store.set(prior, forKey: classicKey)
        return true
    }

    static func load(from store: UserDefaults) -> [String: PetProfile] {
        let decoder = JSONDecoder()
        var profiles = store.data(forKey: classicKey).flatMap {
            try? decoder.decode([String: PetProfile].self, from: $0)
        } ?? [:]
        let earlyPreview = profiles.contains { newBody($0.value.template ?? $0.key) || newMove($0.value.movement) }
        if let data = store.data(forKey: extraKey), let extra = try? decoder.decode(Self.self, from: data) {
            profiles.merge(extra.additions) { visible, _ in visible }
            // If the older app removed a pet, leave it removed. A new,
            // explicit movement choice in that app also takes precedence.
            for (id, family) in extra.moves where profiles[id]?.movement == nil {
                profiles[id]?.movement = family
            }
        }
        if let data = store.data(forKey: groveKey), let grove = try? decoder.decode(Grove.self, from: data) {
            grove.restore(into:&profiles)
        }
        let stored = store.data(forKey: outfitsKey).flatMap {
            try? decoder.decode([String: MixedOutfit].self, from: $0)
        } ?? [:]
        var recovered = false
        for (id, outfit) in stored {
            guard let profile = profiles[id], let finish = outfit.restored(on: profile, id: id) else { continue }
            profiles[id]?.finish = finish
            recovered = true
        }
        let current = profiles.compactMapValues(MixedOutfit.init)
        let saved = store.data(forKey: orangeKey).flatMap {
            try? decoder.decode([String: Orange].self, from: $0)
        } ?? [:]
        for (id, hat) in saved {
            guard let profile = profiles[id], profile.template == hat.template,
                  profile.created == hat.created, profile.finish.wardrobe.hat == .none else { continue }
            profiles[id]?.finish.wardrobe.hat = .orange
            profiles[id]?.finish.wardrobe.hatTint = hat.tint
        }
        if let data = store.data(forKey: galaKey), let layers = try? decoder.decode([String: Gala].self, from: data) {
            for (id, layer) in layers {
                guard var profile = profiles[id] else { continue }
                layer.restore(into: &profile)
                profiles[id] = profile
            }
        }
        // A preview may have saved the new cases to the original key. Make
        // those libraries safe for rollback even without a subsequent edit.
        if earlyPreview || recovered {
            _ = save(profiles, to: store)
        } else {
            // Cover inline mixes from build 55 on first open. Forget a
            // deleted pet or an outfit explicitly changed in the older app.
            if current != stored { _ = saveOutfits(current, to: store) }
        }
        return profiles
    }
}

extension CatModel {
    /// The same pose and framing as the packaged menu icons. Render once on Save.
    func faceData() -> Data? {
        guard let image = faceImage() else { return nil }
        return NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
    }
    func faceImage() -> CGImage? {
        let side = 144
        let tall = longEars || setSilhouette != nil || finish.wardrobe.hat != .none || finish.wardrobe.ears == .tall
        var scale = imported != nil ? 0.99 : setSilhouette != nil ? 1.21 : tall ? 1.34 : 1.62
        var center = tall ? 0.64 : faceCenter
        var eyeLineX = 0.50
        // The silhouette belongs to the visible template, even when a
        // custom design has a different name or a different movement rig.
        if imported == nil {
            switch Self.name(url) {
            // Keep the entire profile, including a long fin, plume or tail,
            // in the picker. Measurements are fractions of its 144 pt tile.
            case "Lotus":
                scale = 0.89; eyeLineX = 0.325; center = tall ? 0.56 : 0.50
            case "Kiwi":
                scale = 0.88; eyeLineX = 0.30; center = tall ? 0.54 : 0.445
            case "Shelly":
                scale = min(scale, 1.20); eyeLineX = 0.34; center = tall ? 0.59 : 0.53
            case "Burr", "Posy":
                scale = min(scale,1.36); eyeLineX = 0.37; center = tall ? 0.59 : 0.545
            case "Oat", "Clove":
                scale = min(scale, tall ? 1.21 : 1.37)
                eyeLineX = 0.39
                center = tall ? 0.455 : 0.375
            case "Nimbus", "Lilac":
                scale = min(scale, 1.02); eyeLineX = 0.455; center = 0.40
            default: break
            }
        }
        let p = portrait(.sit, phase: 0.02, yaw: -0.42, size: Double(side) * scale)
        let root = imported == nil
            ? CGPoint(x: Double(side) * eyeLineX - p.head.x, y: Double(side) * center - p.head.y)
            : CGPoint(x: Double(side) * 0.54, y: Double(side) * 0.83)
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide: side, high: side),
            studio.draw(self, p, on: canvas, root: root, pixels: 1),
            let image = CatRenderer.image(canvas)
        else { return nil }
        return image
    }
}
