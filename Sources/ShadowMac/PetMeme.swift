import ShadowCore

/// Stable keys live in the local profile. Applying the costume is a drawing
/// operation, so taking one off restores the pet even after a relaunch.
enum PetMeme: String, CaseIterable {
    case gnarp, keyboard, banana, toast, geeble, wow, fetch, snoop
    case bongo, huh, fine, bonk, sing, dive, phone, leaves, pancake, tax, magic, moon
    case buffet, fierce, sushi, lantern, bin, heist, suds, sleuth
    case cheer, solo, diver, spa, disco, twist

    var family: PetSpecies {
        PetSpecies(SCSpecies(rawValue: UInt32(sc_meme_species(kind))))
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
        case .bongo: gesture = SCFlourishBongo
        case .huh: gesture = SCFlourishHuh
        case .fine: gesture = SCFlourishSip
        case .bonk: gesture = SCFlourishBonk
        case .sing: gesture = SCFlourishSong
        case .dive: gesture = SCFlourishDive
        case .phone: gesture = SCFlourishPhone
        case .leaves: gesture = SCFlourishLeaves
        case .pancake: gesture = SCFlourishStack
        case .tax: gesture = SCFlourishCarrot
        case .magic: gesture = SCFlourishMagic
        case .moon: gesture = SCFlourishMoon
        case .buffet: gesture = SCFlourishBamboo
        case .fierce: gesture = SCFlourishBee
        case .sushi: gesture = SCFlourishSushi
        case .lantern: gesture = SCFlourishLantern
        case .bin: gesture = SCFlourishBin
        case .heist: gesture = SCFlourishCookie
        case .suds: gesture = SCFlourishSplash
        case .sleuth: gesture = SCFlourishSleuth
        case .cheer: gesture = SCFlourishCheer
        case .solo: gesture = SCFlourishSolo
        case .diver: gesture = SCFlourishDiver
        case .spa: gesture = SCFlourishSpa
        case .disco: gesture = SCFlourishDisco
        case .twist: gesture = SCFlourishTwist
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
        case .bongo: return "Bongo Beat"
        case .huh: return "Huh?"
        case .fine: return "This Is Fine"
        case .bonk: return "Bonk"
        case .sing: return "Fox Says"
        case .dive: return "Snow Dive"
        case .phone: return "Phone Thief"
        case .leaves: return "Leaf Mode"
        case .pancake: return "Pancake Bun"
        case .tax: return "Carrot Tax"
        case .magic: return "Hat Trick"
        case .moon: return "Moon Bunny"
        case .buffet: return "Bamboo Buffet"
        case .fierce: return "Very Fierce"
        case .sushi: return "On a Roll"
        case .lantern: return "Lantern Walk"
        case .bin: return "Trash Panda"
        case .heist: return "Snack Bandit"
        case .suds: return "Wash Day"
        case .sleuth: return "Night Shift"
        case .cheer: return "Clap Club"
        case .solo: return "Lead Singer"
        case .diver: return "Pearl Diver"
        case .spa: return "Spa Otter"
        case .disco: return "Disco Dook"
        case .twist: return "Pretzel Twist"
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
        case .bongo: return "Drum solo"
        case .huh: return "Double take"
        case .fine: return "Tea break"
        case .bonk: return "Squeaky bop"
        case .sing: return "Mic check"
        case .dive: return "Face first"
        case .phone: return "Sneaky selfie"
        case .leaves: return "Hide and seek"
        case .pancake: return "Butter flip"
        case .tax: return "Three bites"
        case .magic: return "Ta-da!"
        case .moon: return "Mochi bounce"
        case .buffet: return "Snap and chew"
        case .fierce: return "Bee surprise"
        case .sushi: return "Sushi balance"
        case .lantern: return "Firefly dance"
        case .bin: return "Peekaboo"
        case .heist: return "Cookie catch"
        case .suds: return "Bubble bath"
        case .sleuth: return "Clue hunt"
        case .cheer: return "Happy Claps"
        case .solo: return "Power Howl"
        case .diver: return "Pebble Toss"
        case .spa: return "Spa Day"
        case .disco: return "War Dance"
        case .twist: return "Pretzel Mode"
        }
    }
    var heading: Double {
        switch self {
        case .keyboard, .toast, .wow: return -0.12
        case .banana: return -0.36
        case .snoop: return -1.04
        case .geeble: return -0.57
        case .bongo: return -0.225
        case .huh: return -0.082
        case .fine: return -0.274
        case .bonk: return -0.426
        case .sing: return -0.341
        case .dive: return -0.706
        case .phone: return -0.198
        case .leaves: return -0.423
        case .pancake: return -0.314
        case .tax: return -0.55
        case .magic: return -0.306
        case .moon: return -0.432
        case .buffet: return -0.38
        case .fierce: return -0.201
        case .sushi: return -0.294
        case .lantern: return -0.426
        case .bin: return -0.265
        case .heist: return -0.31
        case .suds: return -0.342
        case .sleuth: return -0.26
        case .cheer: return -0.10
        case .solo: return -0.524
        case .diver: return -0.08
        case .spa: return -0.15
        case .disco: return -0.50
        case .twist: return 1.15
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
        case .cheer:
            w.clothes = .varsity
            w.clothTint = 0xc41e48
            item.wear = .none
        case .solo:
            w.clothes = .spectrum
            w.clothTint = 0x302257
            item.wear = .none
        case .diver:
            w.clothes = .sailor
            w.clothTint = 0x1a7594
            item.wear = .none
        case .spa:
            w.clothes = .knit
            w.clothTint = 0x85e1cc
            item.wear = .none
        case .disco:
            w.clothes = .comet
            w.clothTint = 0x483898
            item.wear = .none
        case .twist:
            w.clothes = .none
            item.wear = .bandana
            item.pattern = .plaid
            item.fabric = 0xd33938
        case .bongo:
            w.clothes = .varsity
            w.clothTint = 0x1a9994
            item.wear = .none
        case .huh:
            item.wear = .bow
            item.fabric = 0x6a53cc
        case .fine:
            w.clothes = .argyle
            w.clothTint = 0x307d79
            item.wear = .none
        case .bonk:
            item.wear = .bandana
            item.pattern = .chevron
            item.fabric = 0xe74430
        case .sing:
            w.clothes = .tux
            w.clothTint = 0x513aa3
            item.wear = .bow
            item.fabric = 0xff6877
        case .dive:
            w.clothes = .nordic
            w.clothTint = 0xc83342
            item.wear = .scarf
            item.fabric = 0x61d4ef
        case .phone:
            w.clothes = .explorer
            w.clothTint = 0x4f598d
            w.back = .none
            item.wear = .none
        case .leaves:
            item.wear = .scarf
            item.pattern = .plaid
            item.fabric = 0x2d9770
        case .pancake:
            w.clothes = .check
            w.clothTint = 0xbe3a34
            item.wear = .none
        case .tax:
            w.clothes = .overalls
            w.clothTint = 0x508e60
            item.wear = .none
        case .magic:
            w.clothes = .tux
            w.clothTint = 0x282040
            item.wear = .bow
            item.fabric = 0xf55380
        case .moon:
            w.clothes = .stars
            w.clothTint = 0x4f5ca6
            item.wear = .none
        case .buffet:
            w.clothes = .overalls
            w.clothTint = 0x357953
            item.wear = .none
        case .fierce:
            w.clothes = .bee
            w.clothTint = 0xffb729
            item.wear = .none
        case .sushi:
            w.clothes = .check
            w.clothTint = 0xd34a37
            item.wear = .none
        case .lantern:
            w.clothes = .stars
            w.clothTint = 0x374d87
            item.wear = .none
        case .bin:
            w.clothes = .rain
            w.clothTint = 0x2c887d
            item.wear = .none
        case .heist:
            w.clothes = .knit
            w.clothTint = 0x293953
            item.wear = .none
        case .suds:
            w.clothes = .sailor
            w.clothTint = 0x3e93cb
            item.wear = .none
        case .sleuth:
            w.clothes = .explorer
            w.clothTint = 0x9a643e
            item.wear = .none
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
            case .bongo: item.coat = 0xeda35a
            case .huh: item.coat = 0xf9efda
            case .fine: item.coat = 0xdf9156
            case .bonk: item.coat = 0xeeb453
            case .sing: item.coat = 0xf48540
            case .dive: item.coat = 0xe5ecff
            case .phone: item.coat = 0xd59775
            case .leaves: item.coat = 0xef8742
            case .pancake: item.coat = 0xf5e5c3
            case .tax: item.coat = 0xf5f3ed
            case .magic: item.coat = 0x985b95
            case .moon: item.coat = 0xaeccf4
            case .buffet, .fierce, .sushi, .lantern, .bin, .heist, .suds, .sleuth,
                 .cheer, .solo, .diver, .spa, .disco, .twist:
                // Keep the markings that identify this particular animal.
                item.coat = nil
            }
        }
        return item
    }
}

extension PetFinish {
    func meme(for species: PetSpecies) -> PetMeme? {
        if setPieces != nil {
            guard validSet(for: species) else { return nil }
            return PetMeme.byKind[sc_set_complete(parts)]
        }
        guard let key = memeKey, let item = PetMeme(rawValue: key), item.family == species else { return nil }
        return item
    }

    mutating func wearMeme(_ choice: PetMeme?) {
        memeKey = choice?.rawValue
        setPieces = nil
        if choice == nil {
            keepMemeCoat = nil
            useRegularReaction = nil
        }
    }

    func appearance(for species: PetSpecies) -> PetFinish {
        if setPieces != nil { return mixedAppearance(for: species) }
        return meme(for: species)?.paint(self) ?? self
    }
}

extension CatModel {
    var meme: PetMeme? { allowsCostumes ? finish.meme(for: family) : nil }
    var appearance: PetFinish { allowsCostumes ? finish.appearance(for: family) : finish }
}
