import Foundation
import ShadowCore

/// A family governs gestures, sounds and saved designs. The rig alone only
/// describes how to draw the head, so a fox never inherits a dog's wardrobe.
enum PetSpecies: String, CaseIterable {
    case cat, dog, fox, rabbit

    init(_ code: SCSpecies) {
        switch code {
        case SCSpeciesDog: self = .dog
        case SCSpeciesFox: self = .fox
        case SCSpeciesRabbit: self = .rabbit
        default: self = .cat
        }
    }

    var title: String {
        switch self {
        case .cat: return "Cats"
        case .dog: return "Dogs"
        case .fox: return "Foxes"
        case .rabbit: return "Rabbits"
        }
    }
    var symbol: String {
        switch self {
        case .cat: return "cat"
        case .dog: return "dog"
        case .fox: return "pawprint"
        case .rabbit: return "hare"
        }
    }
    var lastKey: String { "last" + rawValue.capitalized }
    var favorite: String {
        switch self {
        case .cat: return "Shadow"
        case .dog: return "Biscuit"
        case .fox: return "Ember"
        case .rabbit: return "Clover"
        }
    }
    var affection: String {
        switch self {
        case .cat: return "Purring"
        case .dog: return "Wagging happily"
        case .fox: return "Nuzzling"
        case .rabbit: return "Nudging your hand"
        }
    }
    var sounds: String {
        switch self {
        case .cat: return "Meows, purrs and soft movement sounds"
        case .dog: return "Barks, excited huffs and soft movement sounds"
        case .fox: return "Yips, soft chuckles and rustling paws"
        case .rabbit: return "Tiny sniffs, thumps and rustling paws"
        }
    }
    var treat: String {
        switch self {
        case .cat: return "Fish"
        case .dog: return "Biscuit"
        case .fox: return "Strawberry"
        case .rabbit: return "Carrot"
        }
    }
    var greeting: String {
        switch self {
        case .cat: return "purr"
        case .dog: return "play bow"
        case .fox: return "cheek nuzzle"
        case .rabbit: return "forehead nudge"
        }
    }
    var canine: Bool { self == .dog || self == .fox }
}

extension CatModel {
    var family: PetSpecies { PetSpecies(sc_model_species(handle)) }
    static func family(named id: String) -> PetSpecies {
        // The packed header keeps one rig bit for older readers. Use the
        // catalog for the two new families without unpacking 30 meshes.
        if foxes[id] != nil { return .fox }
        if rabbits[id] != nil { return .rabbit }
        return isDog(named: id) ? .dog : .cat
    }
    static let foxes = [
        "Ember": "Red fox", "Cinder": "Silver fox", "Frost": "Arctic fox", "Dune": "Fennec fox"
    ]
    static let rabbits = [
        "Clover": "Cinnamon rabbit", "Button": "Dutch rabbit", "Cloud": "Snow rabbit", "Maple": "Lop rabbit"
    ]
    var longEars: Bool { family == .rabbit && name != "Maple" || name == "Dune" }
}
