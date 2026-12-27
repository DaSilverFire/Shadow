import Foundation
import ShadowCore

/// A family governs gestures, sounds and saved designs. The rig alone only
/// describes how to draw the head, so a fox never inherits a dog's wardrobe.
enum PetSpecies: String, CaseIterable, Codable {
    case cat, dog, fox, rabbit
    case redPanda = "red panda"
    case raccoon

    init(_ code: SCSpecies) {
        switch code {
        case SCSpeciesDog: self = .dog
        case SCSpeciesFox: self = .fox
        case SCSpeciesRabbit: self = .rabbit
        case SCSpeciesRedPanda: self = .redPanda
        case SCSpeciesRaccoon: self = .raccoon
        default: self = .cat
        }
    }

    var title: String {
        switch self {
        case .cat: return "Cats"
        case .dog: return "Dogs"
        case .fox: return "Foxes"
        case .rabbit: return "Rabbits"
        case .redPanda: return "Red pandas"
        case .raccoon: return "Raccoons"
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
        }
    }
    /// A shared muzzle mesh, independent of the species' behavior.
    var canine: Bool { self == .dog || self == .fox || self == .redPanda || self == .raccoon }
    var woodland: Bool { self != .cat && self != .dog }
}

extension CatModel {
    var family: PetSpecies { PetSpecies(sc_model_species(handle)) }
    static func family(named id: String) -> PetSpecies {
        // The packed header keeps one rig bit for older readers. Use the
        // catalog to build the picker without inflating every mesh.
        if redPandas[id] != nil { return .redPanda }
        if raccoons[id] != nil { return .raccoon }
        if foxes[id] != nil { return .fox }
        if rabbits[id] != nil { return .rabbit }
        return isDog(named: id) ? .dog : .cat
    }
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
    var longEars: Bool {
        family == .rabbit && name != "Maple" && name != "Pip" || name == "Dune" || name == "Radar"
    }
}
