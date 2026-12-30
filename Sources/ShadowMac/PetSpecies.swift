import Foundation
import ShadowCore

/// A family governs gestures, sounds and saved designs. The rig alone only
/// describes how to draw the head, so a fox never inherits a dog's wardrobe.
enum PetSpecies: String, CaseIterable, Codable {
    case cat, dog, fox, rabbit
    case redPanda = "red panda"
    case raccoon, otter, ferret, squirrel, skunk, hamster
    case guineaPig = "guinea pig"
    case wolf, bear

    init(_ code: SCSpecies) {
        switch code {
        case SCSpeciesDog: self = .dog
        case SCSpeciesFox: self = .fox
        case SCSpeciesRabbit: self = .rabbit
        case SCSpeciesRedPanda: self = .redPanda
        case SCSpeciesRaccoon: self = .raccoon
        case SCSpeciesOtter: self = .otter
        case SCSpeciesFerret: self = .ferret
        case SCSpeciesSquirrel: self = .squirrel
        case SCSpeciesSkunk: self = .skunk
        case SCSpeciesHamster: self = .hamster
        case SCSpeciesGuineaPig: self = .guineaPig
        case SCSpeciesWolf: self = .wolf
        case SCSpeciesBear: self = .bear
        default: self = .cat
        }
    }

    var withArticle: String { (self == .otter ? "an " : "a ") + rawValue }
    var title: String {
        switch self {
        case .cat: return "Cats"
        case .dog: return "Dogs"
        case .fox: return "Foxes"
        case .rabbit: return "Rabbits"
        case .redPanda: return "Red pandas"
        case .raccoon: return "Raccoons"
        case .otter: return "Otters"
        case .ferret: return "Ferrets"
        case .squirrel: return "Squirrels"
        case .skunk: return "Skunks"
        case .hamster: return "Hamsters"
        case .guineaPig: return "Guinea pigs"
        case .wolf: return "Wolves"
        case .bear: return "Bears"
        }
    }
    var symbol: String {
        switch self {
        case .cat: return "cat"
        case .dog: return "dog"
        case .fox: return "pawprint"
        case .rabbit: return "hare"
        case .redPanda: return "leaf"
        case .raccoon: return "moon.stars"
        case .otter: return "water.waves"
        case .ferret: return "wind"
        case .squirrel: return "tree"
        case .skunk: return "sparkles"
        case .hamster: return "circle.dotted"
        case .guineaPig: return "leaf.circle"
        case .wolf: return "moon"
        case .bear: return "mountain.2"
        }
    }
    var lastKey: String { "last" + rawValue.capitalized }
    var favorite: String {
        switch self {
        case .cat: return "Shadow"
        case .dog: return "Biscuit"
        case .fox: return "Ember"
        case .rabbit: return "Clover"
        case .redPanda: return "Jun"
        case .raccoon: return "Bandit"
        case .otter: return "Brook"
        case .ferret: return "Noodle"
        case .squirrel: return "Hazel"
        case .skunk: return "Stripe"
        case .hamster: return "Nibbles"
        case .guineaPig: return "Crumble"
        case .wolf: return "Timber"
        case .bear: return "Honey"
        }
    }
    var affection: String {
        switch self {
        case .cat: return "Purring"
        case .dog: return "Wagging happily"
        case .fox: return "Nuzzling"
        case .rabbit: return "Nudging your hand"
        case .redPanda: return "Giving you a hug"
        case .raccoon: return "Washing little paws"
        case .otter: return "Cuddling little paws"
        case .ferret: return "Rubbing your hand"
        case .squirrel: return "Stashing a snack"
        case .skunk: return "Leaning in"
        case .hamster: return "Nibbling happily"
        case .guineaPig: return "Asking for scritches"
        case .wolf: return "Greeting the pack"
        case .bear: return "Giving a bear hug"
        }
    }
    var sounds: String {
        switch self {
        case .cat: return "Meows, purrs and soft movement sounds"
        case .dog: return "Barks, excited huffs and soft movement sounds"
        case .fox: return "Yips, soft chuckles and rustling paws"
        case .rabbit: return "Tiny sniffs, thumps and rustling paws"
        case .redPanda: return "Whistles, soft trills and rustling paws"
        case .raccoon: return "Chitters, paw pats and soft footsteps"
        case .otter: return "Whistles, quiet peeps and soft footsteps"
        case .ferret: return "Playful dooks, snuffles and rustling paws"
        case .squirrel: return "Chitters, chirps and light footsteps"
        case .skunk: return "Sniffs, rustles and little paw taps"
        case .hamster: return "Peeps, soft trills and quick footsteps"
        case .guineaPig: return "Whistles, trills and tiny patters"
        case .wolf: return "Howls, low huffs and footsteps"
        case .bear: return "Low grunts, soft trills and heavy steps"
        }
    }
    var treat: String {
        switch self {
        case .cat: return "Fish"
        case .dog: return "Biscuit"
        case .fox: return "Strawberry"
        case .rabbit: return "Carrot"
        case .redPanda: return "Bamboo shoot"
        case .raccoon: return "Apple"
        case .otter: return "Fish"
        case .ferret: return "Biscuit"
        case .squirrel: return "Apple"
        case .skunk: return "Strawberry"
        case .hamster: return "Apple"
        case .guineaPig: return "Carrot"
        case .wolf: return "Biscuit"
        case .bear: return "Fish"
        }
    }
    var greeting: String {
        switch self {
        case .cat: return "purr"
        case .dog: return "play bow"
        case .fox: return "cheek nuzzle"
        case .rabbit: return "forehead nudge"
        case .redPanda: return "branch hug"
        case .raccoon: return "paw wash"
        case .otter: return "paw cuddle"
        case .ferret: return "forehead rub"
        case .squirrel: return "snack stash"
        case .skunk: return "nose lean"
        case .hamster: return "cheek rub"
        case .guineaPig: return "chin scritch"
        case .wolf: return "pack greeting"
        case .bear: return "bear hug"
        }
    }
    /// A shared muzzle mesh, independent of the species' behavior.
    var canine: Bool { self != .cat && self != .rabbit }
    var woodland: Bool { self != .cat && self != .dog }
}

extension CatModel {
    var family: PetSpecies { PetSpecies(sc_model_species(handle)) }
    var dachshund: Bool {
        imported == nil && sc_wait_style(handle, Int32(SCWaitChase.rawValue), 0) == SCWaitLongDog.rawValue
    }
    static func family(named id: String) -> PetSpecies {
        // The packed header keeps one rig bit for older readers. Use the
        // catalog to build the picker without inflating every mesh.
        if let entry = grove[id] { return entry.family }
        if redPandas[id] != nil { return .redPanda }
        if raccoons[id] != nil { return .raccoon }
        if otters[id] != nil { return .otter }
        if ferrets[id] != nil { return .ferret }
        if foxes[id] != nil { return .fox }
        if rabbits[id] != nil { return .rabbit }
        return isDog(named: id) ? .dog : .cat
    }
    static let habitats: [String: (family: PetSpecies, breed: String)] = [
        "Lotus": (.otter, "Axolotl"),
        "Kiwi": (.ferret, "Gecko"),
        "Shelly": (.guineaPig, "Turtle"),
        "Oat": (.guineaPig, "Golden capybara"),
        "Clove": (.guineaPig, "Chestnut capybara"),
        "Nimbus": (.squirrel, "Silver chinchilla"),
        "Lilac": (.squirrel, "Violet chinchilla"),
        "Burr": (.hamster, "Salt and pepper hedgehog"),
        "Posy": (.hamster, "Apricot hedgehog"),
    ]
    static let hearth: [String: (family: PetSpecies, breed: String)] = habitats.merging([
        "Sola": (.cat, "Tiger"),
        "Lumi": (.cat, "Snow leopard"),
        "Leo": (.cat, "Lion"),
        "Dahlia": (.cat, "Smoke calico"),
        "Toast": (.cat, "Flame point"),
        "Scout": (.dog, "Border collie"),
        "Dottie": (.dog, "Lemon beagle"),
        "Flint": (.fox, "Smoky pearl fox"),
        "Cocoa": (.rabbit, "Chocolate Dutch"),
        "Chili": (.redPanda, "Cinnamon red panda"),
        "Bramble": (.raccoon, "Silver raccoon"),
        "Puddle": (.otter, "Golden river otter"),
        "Mint": (.ferret, "Silver mitt ferret"),
        "Briar": (.squirrel, "Mahogany squirrel"),
        "Plum": (.skunk, "Lavender skunk"),
        "Chips": (.hamster, "Cinnamon banded hamster"),
        "Toffee": (.guineaPig, "Chocolate tricolor"),
        "Luna": (.wolf, "Blue gray wolf"),
        "Orson": (.bear, "Spectacled bear"),
    ]) { original, _ in original }
    static let grove: [String: (family: PetSpecies, breed: String)] = hearth.merging([
        "Moss": (.cat, "Silver mackerel tabby"),
        "Pesto": (.cat, "Turkish Van"),
        "Copper": (.dog, "Beagle"),
        "Brie": (.dog, "Rough collie"),
        "Comet": (.fox, "Platinum fox"),
        "Auburn": (.fox, "Swift fox"),
        "Velvet": (.rabbit, "Castor rex"),
        "Olive": (.rabbit, "Himalayan rabbit"),
        "Russet": (.redPanda, "Deep red panda"),
        "Sorrel": (.redPanda, "Pale red panda"),
        "Marsh": (.raccoon, "Blond raccoon"),
        "Dusk": (.raccoon, "Black raccoon"),
        "Reed": (.otter, "Smooth-coated otter"),
        "Ripple": (.otter, "Spotted-necked otter"),
        "Taffy": (.ferret, "Champagne ferret"),
        "Smudge": (.ferret, "Black sable mitt ferret"),
        "Hazel": (.squirrel, "Red squirrel"),
        "Pecan": (.squirrel, "Eastern gray squirrel"),
        "Soot": (.squirrel, "Black squirrel"),
        "Stripe": (.skunk, "Striped skunk"),
        "Petal": (.skunk, "Spotted skunk"),
        "Mallow": (.skunk, "Hooded skunk"),
        "Nibbles": (.hamster, "Golden hamster"),
        "Sesame": (.hamster, "Winter white hamster"),
        "Boba": (.hamster, "Panda hamster"),
        "Crumble": (.guineaPig, "Tricolor guinea pig"),
        "Fudge": (.guineaPig, "Abyssinian guinea pig"),
        "Wisp": (.guineaPig, "Silkie guinea pig"),
        "Timber": (.wolf, "Gray wolf"),
        "Tundra": (.wolf, "Arctic wolf"),
        "Nova": (.wolf, "Black wolf"),
        "Honey": (.bear, "Brown bear"),
        "Bjorn": (.bear, "Polar bear"),
        "Berry": (.bear, "American black bear"),
    ]) { _, other in other }
    static let foxes = [
        "Ember": "Red fox", "Cinder": "Silver fox", "Frost": "Arctic fox", "Dune": "Fennec fox",
        "Sage": "Gray fox", "Rowan": "Cross fox", "Radar": "Bat-eared fox", "Birch": "Marble fox"
    ]
    static let rabbits = [
        "Clover": "Cinnamon rabbit", "Button": "Dutch rabbit", "Cloud": "Snow rabbit", "Maple": "Lop rabbit",
        "Pip": "Netherland dwarf", "Thistle": "Lionhead", "Freckles": "English Spot", "Truffle": "Harlequin"
    ]
    static let redPandas = [
        "Jun": "Himalayan red panda", "Saffron": "Chinese red panda", "Cedar": "Golden red panda"
    ]
    static let raccoons = [
        "Bandit": "Gray raccoon", "Nutmeg": "Cinnamon raccoon", "Ash": "Charcoal raccoon"
    ]
    static let otters = [
        "Brook": "River otter", "Kelp": "Small-clawed otter", "Skipper": "Sea otter"
    ]
    static let ferrets = [
        "Noodle": "Sable ferret", "Pearl": "Dark-eyed white ferret", "Churro": "Cinnamon ferret"
    ]
    var longEars: Bool {
        family == .rabbit && name != "Maple" && name != "Pip" || name == "Dune" || name == "Radar" || family == .squirrel
    }
}
