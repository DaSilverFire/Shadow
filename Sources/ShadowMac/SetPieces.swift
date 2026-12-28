import ShadowCore

/// Stable wire keys for independently wearable parts. The source set is
/// significant even when two jackets use the same underlying cloth pattern.
enum SetPiece: String, CaseIterable {
    case head, detail, back, clothes, neck

    private var slot: Int32 {
        switch self {
        case .head: return Int32(SCSetHead.rawValue)
        case .detail: return Int32(SCSetDetail.rawValue)
        case .back: return Int32(SCSetBack.rawValue)
        case .clothes: return Int32(SCSetClothes.rawValue)
        case .neck: return Int32(SCSetNeck.rawValue)
        }
    }
    var category: String {
        switch self {
        case .head: return "Head"
        case .detail: return "Detail"
        case .back: return "Back"
        case .clothes: return "Clothes"
        case .neck: return "Neck"
        }
    }
    var yaw: Double {
        switch self {
        case .head: return -0.28
        case .detail: return 0.74
        case .back: return -2.19
        case .clothes: return -0.81
        case .neck: return -0.41
        }
    }
    func name(in set: PetMeme) -> String? {
        sc_set_piece_name(set.kind, slot).map { String(cString: $0) }
    }
}

extension PetMeme {
    static let byKind = Dictionary(uniqueKeysWithValues: allCases.map { ($0.kind, $0) })
    var pieces: [SetPiece] { SetPiece.allCases.filter { $0.name(in: self) != nil } }
    var items: [String: String] {
        Dictionary(uniqueKeysWithValues: pieces.map { ($0.rawValue, rawValue) })
    }
}

extension PetFinish {
    /// Existing complete outfits keep their v1 encoding. Expand only when
    /// changing a piece, leaving the ordinary wardrobe underneath intact.
    var pieceKeys: [String: String] {
        if let setPieces { return setPieces }
        return memeKey.flatMap(PetMeme.init(rawValue:))?.items ?? [:]
    }

    func validSet(for family: PetSpecies) -> Bool {
        if let key = memeKey { return setPieces == nil && PetMeme(rawValue: key)?.family == family }
        guard let setPieces else { return true }
        guard !setPieces.isEmpty, setPieces.count <= SetPiece.allCases.count else { return false }
        return setPieces.allSatisfy { slot, key in
            guard let set = PetMeme(rawValue: key), set.family == family, let piece = SetPiece(rawValue: slot)
            else { return false }
            return piece.name(in: set) != nil
        }
    }

    func piece(_ slot: SetPiece) -> PetMeme? {
        if let key = memeKey, let set = PetMeme(rawValue: key) {
            return slot.name(in: set) == nil ? nil : set
        }
        return setPieces?[slot.rawValue].flatMap(PetMeme.init(rawValue:))
    }

    var parts: SCSetParts {
        if let key = memeKey, let style = PetMeme(rawValue: key) { return sc_set_all(style.kind) }
        return SCSetParts(head: piece(.head)?.kind ?? 0, detail: piece(.detail)?.kind ?? 0,
                          back: piece(.back)?.kind ?? 0, clothes: piece(.clothes)?.kind ?? 0,
                          neck: piece(.neck)?.kind ?? 0)
    }

    func count(in style: PetMeme) -> Int {
        style.pieces.filter { piece($0) == style }.count
    }

    mutating func equip(_ slot: SetPiece, from style: PetMeme?) {
        if let style, slot.name(in: style) == nil { return }
        var keys = pieceKeys
        if let style, keys.values.contains(where: { PetMeme(rawValue: $0)?.family != style.family }) { return }
        keys[slot.rawValue] = style?.rawValue
        if keys.isEmpty {
            wearMeme(nil)
        } else {
            memeKey = nil
            setPieces = keys
        }
    }

    mutating func replace(_ rack: PetStudio.Rack, with item: Self) {
        var w = wardrobe
        switch rack {
        case .hats:
            equip(.head, from: nil)
            equip(.detail, from: nil)
            w.hat = item.wardrobe.hat
            w.hatTint = item.wardrobe.hatTint
        case .clothes:
            let source = piece(.clothes)
            equip(.clothes, from: nil)
            w.clothes = item.wardrobe.clothes
            if source == nil || source?.paint(Self()).wardrobe.clothes == w.clothes {
                w.clothTint = item.wardrobe.clothTint
            }
        case .neck:
            equip(.neck, from: nil)
            wear = item.wear
            pattern = item.pattern
            fabric = item.fabric
            charm = item.charm
        case .back:
            equip(.back, from: nil)
            w.back = item.wardrobe.back
            w.backTint = item.wardrobe.backTint
        case .glasses:
            if piece(.head) == .toast { equip(.head, from: nil) }
            if memeKey != nil {
                setPieces = pieceKeys
                memeKey = nil
            }
            w.glasses = item.wardrobe.glasses
            w.eyeTint = item.wardrobe.eyeTint
        case .sets, .pieces: return
        }
        wardrobe = w
    }

    func mixedAppearance(for family: PetSpecies) -> Self {
        guard setPieces != nil, validSet(for: family) else { return self }
        var result = self
        if let complete = meme(for: family) {
            let tint = complete.paint(self)
            result.coat = tint.coat
            result.eyes = tint.eyes
            result.otherEye = tint.otherEye
            result.glint = tint.glint
            result.glintColor = tint.glintColor
        }
        var layer = wardrobe
        if piece(.head) != nil || piece(.detail) != nil { layer.hat = .none }
        if piece(.head) == .toast { layer.glasses = .none }
        if piece(.back) != nil { layer.back = .none }
        if let jacket = piece(.clothes) {
            let style = jacket.paint(PetFinish()).wardrobe
            layer.clothes = style.clothes
            layer.clothTint = style.clothTint
        }
        if let neck = piece(.neck) {
            let style = neck.paint(PetFinish())
            result.wear = style.wear
            result.charm = style.charm
            result.fabric = style.fabric
            result.pattern = style.pattern
        }
        result.wardrobe = layer
        return result
    }
}

extension CatModel {
    /// A partial outfit needs the correct framing even with no greeting.
    var setSilhouette: PetMeme? {
        guard allowsCostumes else { return nil }
        return finish.piece(.head) ?? finish.piece(.detail) ?? finish.piece(.back) ?? meme
    }
    var wearsMic: Bool { allowsCostumes && finish.piece(.detail) == .solo }
}
