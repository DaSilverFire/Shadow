import ShadowCore

/// Stable keys live in the local profile. Applying the costume is a drawing
/// operation, so taking one off restores the pet even after a relaunch.
enum PetMeme: String, CaseIterable {
    case gnarp, keyboard, banana, toast, geeble, wow, fetch, snoop

    var dog: Bool {
        switch self {
        case .gnarp, .keyboard, .banana, .toast: return false
        default: return true
        }
    }
    var kind: Int32 {
        let gesture: SCFlourish
        switch self {
        case .gnarp: gesture = SCFlourishGnarp
        case .keyboard: gesture = SCFlourishKeys
        case .banana: gesture = SCFlourishBanana
        case .toast: gesture = SCFlourishToast
        case .geeble: gesture = SCFlourishGeeble
        case .wow: gesture = SCFlourishWow
        case .fetch: gesture = SCFlourishFetch
        case .snoop: gesture = SCFlourishSnoop
        }
        return Int32(gesture.rawValue)
    }
    var title: String {
        switch self {
        case .gnarp: return "Gnarp Gnarp"
        case .keyboard: return "Keyboard Cat"
        case .banana: return "Banana Cat"
        case .toast: return "Bread Cat"
        case .geeble: return "Geeble"
        case .wow: return "Doge"
        case .fetch: return "No Take, Only Throw"
        case .snoop: return "Long Nose"
        }
    }
    var action: String {
        switch self {
        case .gnarp: return "Alien chirp"
        case .keyboard: return "Piano solo"
        case .banana: return "Big tears"
        case .toast: return "Toaster pop"
        case .geeble: return "Space paddle"
        case .wow: return "Much wow"
        case .fetch: return "Keep away"
        case .snoop: return "Let me do it"
        }
    }
    var heading: Double {
        switch self {
        case .keyboard, .toast, .wow: return -0.12
        case .banana: return -0.36
        case .snoop: return -1.04
        case .geeble: return -0.57
        default: return -0.26
        }
    }
    func paint(_ base: PetFinish) -> PetFinish {
        var item = base
        // An outfit can sit over any original or creator design. Store the
        // underlying wardrobe unmodified when a headpiece needs the space.
        var w = item.wardrobe
        w.hat = .none
        w.glasses = .none
        if self == .geeble || self == .snoop || self == .banana { w.back = .none }
        switch self {
        case .gnarp:
            w.clothes = .stars
            w.clothTint = 0x6347cc
            item.wear = .none
        case .geeble:
            item.wear = .collar
            item.fabric = 0x7240bf
            item.charm = .star
        case .keyboard:
            w.clothes = .knit
            w.clothTint = 0x38bddf
        case .banana:
            w.clothes = .rain
            w.clothTint = 0xffce29
            item.wear = .none
        case .toast:
            item.wear = .none
        case .wow:
            item.wear = .bandana
            item.fabric = 0x287a95
            item.pattern = .dots
        case .fetch:
            w.clothes = .varsity
            w.clothTint = 0x275fc8
            item.wear = .none
        case .snoop:
            item.wear = .bandana
            item.pattern = .edge
            item.fabric = 0xe13531
        }
        item.wardrobe = w
        if base.keepMemeCoat != true {
            switch self {
            case .gnarp, .geeble:
                item.coat = self == .gnarp ? 0x88ed59 : 0x6be397
                item.eyes = self == .gnarp ? 0x7deeff : 0xffc544
                item.otherEye = item.eyes
                item.glint = .star
                item.glintColor = 0xfffbd8
            case .wow: item.coat = 0xe9943e
            case .snoop: item.coat = 0xffefd4
            case .keyboard: item.coat = 0xff9e46
            case .banana: item.coat = 0xfff5de
            case .fetch: item.coat = 0xe6ab69
            case .toast: item.coat = 0xdca375
            }
        }
        return item
    }
}

extension PetFinish {
    func meme(dog: Bool) -> PetMeme? {
        guard let key = memeKey, let item = PetMeme(rawValue: key), item.dog == dog else { return nil }
        return item
    }

    mutating func wearMeme(_ choice: PetMeme?) {
        memeKey = choice?.rawValue
        if choice == nil {
            keepMemeCoat = nil
            useRegularReaction = nil
        }
    }

    func appearance(dog: Bool) -> PetFinish {
        meme(dog: dog)?.paint(self) ?? self
    }
}

extension CatModel {
    var meme: PetMeme? { finish.meme(dog: isDog) }
    var appearance: PetFinish { finish.appearance(dog: isDog) }
}
