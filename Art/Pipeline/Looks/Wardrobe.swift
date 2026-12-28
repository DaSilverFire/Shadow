import AppKit
import ShadowCore

@testable import ShadowMac

/// Build reusable, local v1 recipes together with their real Metal previews.
@main @MainActor enum Wardrobe {
    struct Entry: Decodable {
        var set, title, action, species, template: String
        var kind: Int32
        var slots: [String: String]
    }
    static let angles = [-0.33, 1.31, -2.35]
    static let side = 168
    static func part(_ pet: CatModel, _ slot: SetPiece) throws -> Data {
        let n = side
        let card = CGContext(
            data: nil, width: 4 * n, height: n, bitsPerComponent: 8, bytesPerRow: 16 * n,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        let prop = [.head, .detail, .back].contains(slot) ? SetShelf.item(pet, slot: slot) : nil
        for i in 0..<4 {
            let box = CGRect(x: i * n, y: 0, width: n, height: n)
            let c = PetFinish.rgb(i % 2 == 0 ? 0xffedd0 : 0xd9e4fd)
            card.setFillColor(CGColor(red: CGFloat(c.x), green: CGFloat(c.y), blue: CGFloat(c.z), alpha: 1))
            card.fill(box)
            if i == 0, let prop {
                let scale = CGFloat(n - 30) / CGFloat(max(prop.width, prop.height))
                let w = CGFloat(prop.width) * scale
                let h = CGFloat(prop.height) * scale
                card.draw(prop, in: CGRect(x: box.midX - w / 2, y: box.midY - h / 2, width: w, height: h))
            } else {
                guard
                    let image = StudioPreview.image(
                        pet, clip: i == 0 ? .sit : .idle,
                        yaw: i == 0 ? slot.yaw : angles[i - 1], pixels: n * 2, phase: 0.17)
                else { throw PetFileError.storage }
                card.interpolationQuality = .high
                card.draw(image, in: box)
            }
        }
        guard let image = card.makeImage(),
            let data = NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
        else { throw PetFileError.storage }
        return data
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        let out = URL(fileURLWithPath: args[1], isDirectory: true)
        let list = try JSONDecoder().decode(
            [Entry].self, from: Data(contentsOf: URL(fileURLWithPath: args[2])))
        let files = CatModel.files()
        let all = args.contains("--all")
        let requested = list.filter { all || $0.kind >= 48 }
        var count = 0
        for folder in ["Full", "Pieces"] {
            try FileManager.default.createDirectory(
                at: out.appendingPathComponent(folder), withIntermediateDirectories: true)
        }
        for item in requested {
            try autoreleasepool {
                guard let set = PetMeme(rawValue: item.set), set.title == item.title, set.kind == item.kind,
                    item.action == set.action, set.family.rawValue == item.species,
                    let url = files.first(where: { CatModel.name($0) == item.template }),
                    let base = CatModel(url: url), base.family == set.family
                else { throw PetFileError.profile }
                for slot in [nil as SetPiece?] + set.pieces.map(Optional.some) {
                    try autoreleasepool {
                        let selected = slot.map { [$0] } ?? set.pieces
                        let label = slot.flatMap { item.slots[$0.rawValue] } ?? item.title
                        let stem =
                            (slot == nil ? "Full/" : "Pieces/") + item.set + "-"
                            + (slot?.rawValue ?? "full")
                        let address = out.appendingPathComponent(stem)
                        var finish = PetFinish()
                        for piece in selected {
                            precondition(item.slots[piece.rawValue] == piece.name(in: set))
                            finish.equip(piece, from: set)
                        }
                        let profile = PetProfile(nickname: PetProfile.cleanName(label), finish: finish)
                        let recipe = PetFile(name: profile.nickname, template: base.name, profile: profile)
                        let dest = address.appendingPathExtension(PetFile.type)
                        precondition(!FileManager.default.fileExists(atPath: dest.path))
                        try recipe.write(dest)
                        let ready = try PetFile.read(dest, starting: .cat).draft(files: files)
                        let pet = ready.model
                        precondition(
                            ready.profile.finish == finish
                                && pet.meme == (selected.count == set.pieces.count ? set : nil))
                        let pixels = try slot.map { try part(pet, $0) } ?? PetCheck.proof(pet)
                        try pixels.write(
                            to: address.appendingPathExtension("png"), options: .withoutOverwriting)
                        count += 1
                    }
                }
                print("Verified", item.set, base.name, item.slots.count, "items")
                fflush(stdout)
            }
        }
        precondition(count == (all ? 184 : 73))
        print("Saved and reopened", count, "wearable files with their previews.")
    }
}
