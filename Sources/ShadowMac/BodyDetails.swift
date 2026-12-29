import Foundation
import ShadowCore

/// The recipe stores only non-neutral values. A missing brush or region
/// always means to use the pet's existing coat, including creator designs.
struct FurColors: Codable, Equatable {
    var light, dark, head, muzzle, nose, ears, innerEars: UInt32?
    var chest, belly, back, frontLegs, backLegs, frontPaws, backPaws, tail: UInt32?

    var valid: Bool {
        [light, dark, head, muzzle, nose, ears, innerEars, chest, belly, back,
         frontLegs, backLegs, frontPaws, backPaws, tail].allSatisfy { ($0 ?? 0) <= 0xffffff }
    }

    func pigments(coat: UInt32?) -> SCFurColors {
        func rgb(_ value: UInt32?) -> Int32 { value.map { Int32($0 & 0xffffff) } ?? -1 }
        return SCFurColors(coat:rgb(coat), light:rgb(light), dark:rgb(dark), head:rgb(head),
            muzzle:rgb(muzzle), nose:rgb(nose), ears:rgb(ears), innerEars:rgb(innerEars),
            chest:rgb(chest), belly:rgb(belly), back:rgb(back), frontLegs:rgb(frontLegs),
            backLegs:rgb(backLegs), frontPaws:rgb(frontPaws), backPaws:rgb(backPaws), tail:rgb(tail))
    }
}

struct BodyShape: Codable, Equatable {
    var build = 0, chest = 0, belly = 0, hips = 0, legs = 0, paws = 0, tail = 0
    var head = 0, ears = 0

    init() {}
    private static let fields: [(String, WritableKeyPath<BodyShape, Int>)] = [
        ("build",\.build),("chest",\.chest),("belly",\.belly),("hips",\.hips),
        ("legs",\.legs),("paws",\.paws),("tail",\.tail),("head",\.head),("ears",\.ears)
    ]
    init(from decoder: Decoder) throws {
        let container = try decoder.singleValueContainer()
        let values = try container.decode([String:Int].self)
        for (name,key) in Self.fields {
            let value = values[name] ?? 0
            guard (-100...100).contains(value) else {
                throw DecodingError.dataCorruptedError(in:container, debugDescription:"Invalid body adjustment")
            }
            self[keyPath:key] = value
        }
    }

    func encode(to encoder: Encoder) throws {
        var values = [String:Int]()
        for (name,key) in Self.fields where self[keyPath:key] != 0 {
            values[name] = self[keyPath:key]
        }
        var container = encoder.singleValueContainer()
        try container.encode(values)
    }

    var form: SCBodyShape {
        SCBodyShape(build:Int32(build),chest:Int32(chest),belly:Int32(belly),hips:Int32(hips),
                    legs:Int32(legs),paws:Int32(paws),tail:Int32(tail))
    }

    var fitted: Bool { build != 0 || chest != 0 || belly != 0 || hips != 0 || legs != 0 || paws != 0 || tail != 0 }
}

extension PetFinish {
    var furColors: FurColors {
        get { regions ?? FurColors() }
        set { regions = newValue == FurColors() ? nil : newValue }
    }
    var bodyShape: BodyShape {
        get { proportions ?? BodyShape() }
        set { proportions = newValue == BodyShape() ? nil : newValue }
    }
}
