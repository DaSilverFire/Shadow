import Foundation
import ShadowCore

/// Sparse, optional v1 template fields. A neutral edit leaves the saved recipe unchanged.
struct GroomStyle: Codable, Equatable {
    var head = 0, tail = 0, pattern = 0, fluff = 0
    var pigment: UInt32?
    init() {}
    init(from decoder: Decoder) throws {
        let c = try decoder.singleValueContainer()
        let map = try c.decode([String:Int].self)
        func bounded(_ name:String, max:Int) throws -> Int {
            let value = map[name] ?? 0
            guard (0...max).contains(value) else {
                throw DecodingError.dataCorruptedError(in:c,debugDescription:"Invalid groom field " + name)
            }
            return value
        }
        head = try bounded("head",max:4)
        tail = try bounded("tail",max:4)
        pattern = try bounded("pattern",max:6)
        fluff = try bounded("fluff",max:100)
        if map["pigment"] != nil { pigment=UInt32(try bounded("pigment",max:0xffffff)) }
    }
    func encode(to encoder:Encoder) throws {
        var fields = ["head":head,"tail":tail,"pattern":pattern,"fluff":fluff].filter { $0.value != 0 }
        if let pigment { fields["pigment"]=Int(pigment) }
        var c = encoder.singleValueContainer()
        try c.encode(fields)
    }
    var native: SCGroomStyle {
        SCGroomStyle(head:Int32(head),tail:Int32(tail),pattern:Int32(pattern),pigment:pigment.map(Int32.init) ?? -1,fluff:Int32(fluff))
    }
}

extension PetFinish {
    var styling:GroomStyle {
        get { groom ?? GroomStyle() }
        set { groom = newValue == GroomStyle() ? nil : newValue }
    }
}
