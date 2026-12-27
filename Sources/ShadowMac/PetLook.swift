import AppKit
import ShadowCore

/// Creator designs share a bundled pet's skeleton. An existing saved pet keeps
/// its own file identity if more designs are inserted or rearranged.
struct PetLook: Identifiable, Hashable {
    enum Collection: String, CaseIterable {
        case new = "New coats", classic = "Classics"
    }
    let id: String
    let index: Int32
    let title: String
    let base: String
    let dog: Bool
    let coat, iris, otherIris, accent, outline: UInt32
    var collection: Collection { index > 16 ? .new : .classic }

    static let catalog: [Self] = (1...sc_look_count()).map { index in
        let row = sc_look_info(index)
        return Self(id: String(cString: row.key), index: index, title: String(cString: row.title),
                    base: String(cString: row.base), dog: row.dog != 0, coat: row.coat,
                    iris: row.iris, otherIris: row.otherIris, accent: row.accent, outline: row.outline)
    }

    /// A small atlas keeps opening the creator independent of the number of rigs.
    private static let sheet = Bundle.main.url(forResource: "Looks", withExtension: "png",
                                               subdirectory: "Cats").flatMap { url -> CGImage? in
        guard let decoder = CGImageSourceCreateWithURL(url as CFURL, nil) else { return nil }
        return CGImageSourceCreateImageAtIndex(decoder, 0, nil)
    }
    private static let faces: [String: CGImage] = {
        guard let sheet else { return [:] }
        let side = sheet.width / 4
        var result: [String: CGImage] = [:]
        for look in catalog {
            let i = Int(look.index) - 1
            let area = CGRect(x: i % 4 * side, y: i / 4 * side, width: side, height: side)
            if area.maxY <= CGFloat(sheet.height) { result[look.id] = sheet.cropping(to: area) }
        }
        return result
    }()
    var face: CGImage? { Self.faces[id] }

    static func available(forDog dog: Bool, in files: [URL]) -> [PetLook] {
        let names = Set(files.map(CatModel.name))
        return catalog.filter { $0.dog == dog && names.contains($0.base) }
    }
}

extension PetFinish {
    var look: PetLook? {
        guard let lookKey else { return nil }
        return PetLook.catalog.first { $0.id == lookKey }
    }
    /// Changing the base restores its native coat and eyes. Preserve the user's
    /// clothes, accessories, feature edits, toe beans and reaction.
    mutating func selectLook(_ new: PetLook?) {
        if coat == look?.coat { coat = nil }
        if let old = look, old.iris != old.otherIris, otherEye == old.otherIris {
            otherEye = nil
        }
        lookKey = new?.id
        if let new, new.iris != new.otherIris, otherEye == nil, eyes == nil {
            otherEye = new.otherIris
        }
    }
}

extension CatModel {
    var design: PetLook? {
        guard let look = finish.look, look.base == name, look.dog == isDog else { return nil }
        return look
    }
}
