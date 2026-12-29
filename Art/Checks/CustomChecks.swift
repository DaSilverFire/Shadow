import AppKit
import ShadowCore
@testable import ShadowMac

/// Shareable recipes and saved pets should describe the same appearance on
/// either platform. Write only to the caller's private verification folder.
@main @MainActor enum CustomChecks {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let input = URL(fileURLWithPath:CommandLine.arguments[1])
        let temp = URL(fileURLWithPath:CommandLine.arguments[2])
        try FileManager.default.createDirectory(at:temp,withIntermediateDirectories:false)
        let suite = "local.shadow.creator.verify." + UUID().uuidString
        let store = UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        let encoder = JSONEncoder()
        let decoder = JSONDecoder()
        let plain = PetFinish()
        let text = String(decoding:try encoder.encode(plain),as:UTF8.self)
        precondition(!text.contains("regions") && !text.contains("proportions"))
        let old = try decoder.decode(PetFinish.self,from:Data(text.utf8))
        precondition(old == plain && old.isPlain)
        let fields = ["light","dark","head","muzzle","nose","ears","innerEars","chest","belly",
                      "back","frontLegs","backLegs","frontPaws","backPaws","tail"]
        let sizes = ["build","chest","belly","hips","legs","paws","tail","head","ears"]
        var dictionary = try JSONSerialization.jsonObject(with:encoder.encode(plain)) as! [String:Any]
        let regions = Dictionary(uniqueKeysWithValues:fields.enumerated().map { ($1, 0x4043ac + 0x083f0f * $0) })
        let dimensions = Dictionary(uniqueKeysWithValues:sizes.enumerated().map { ($1,$0%2 == 0 ? 100 : -100) })
        dictionary["regions"] = regions
        dictionary["proportions"] = dimensions
        func read(_ source:[String:Any]) throws -> PetFinish {
            try decoder.decode(PetFinish.self,from:JSONSerialization.data(withJSONObject:source))
        }
        var changed = try read(dictionary)
        changed.coat = 0x472055
        changed.eyes = 0x3587be
        changed.otherEye = 0xddbc37
        changed.beans = 0xffb5d0
        changed.wardrobe.mark = .spots
        changed.wardrobe.markTint = 0x794339
        let roundTrip = try JSONSerialization.jsonObject(with:encoder.encode(changed)) as! [String:Any]
        precondition(roundTrip["regions"] as? [String:Int] == regions)
        precondition(roundTrip["proportions"] as? [String:Int] == dimensions)
        precondition(!changed.isPlain)
        var neutral = changed
        neutral.bodyShape = BodyShape()
        neutral.furColors = FurColors()
        precondition(neutral.regions == nil && neutral.proportions == nil && neutral.coat == changed.coat)
        for set in OutfitSet.fresh + OutfitSet.winter {
            let item = changed.withOutfit(set.clothes)
            precondition(item.bodyShape == changed.bodyShape && item.furColors == changed.furColors)
        }
        let profiles = ["Shadow":PetProfile(nickname:"Acorn",finish:changed)]
        precondition(PetProfileArchive.save(profiles,to:store))
        let saved = PetProfileArchive.load(from:store)
        precondition(saved["Shadow"]?.finish == changed)
        let prefs = Preferences(store:store)
        precondition(prefs.studio.save("Orchid",for:prefs))
        let restored = Preferences(store:store)
        precondition(restored.studio.looks("Shadow","Shadow").first?.finish == changed)
        for name in ["Shadow","Biscuit","Clover","Frankie","Mochi","Flynn"] {
            let url = input.appendingPathComponent(name+".cat")
            let file = PetFile(name:"Test",template:name,profile:PetProfile(nickname:"Test",finish:changed))
            let dest = temp.appendingPathComponent(name+".shadowpet")
            try file.write(dest)
            let again = try decoder.decode(PetFile.self,from:Data(contentsOf:dest))
            let draft = try again.draft(files:[url])
            precondition(draft.model.finish == changed && draft.profile.finish == changed)
        }
        var partial = plain
        partial.bodyShape.build = -100
        let sparse = try JSONSerialization.jsonObject(with:encoder.encode(partial)) as! [String:Any]
        precondition(sparse["proportions"] as? [String:Int] == ["build":-100])
        for key in sizes {
            for n in [-101,101,Int.max] {
                dictionary["proportions"] = [key:n]
                precondition((try? read(dictionary)) == nil)
            }
        }
        dictionary["proportions"] = nil
        for key in fields {
            dictionary["regions"] = [key:0x1000000]
            let invalid = try read(dictionary)
            let file = PetFile(name:"Test",template:"Shadow",profile:PetProfile(finish:invalid))
            precondition((try? file.draft(files:[input.appendingPathComponent("Shadow.cat")])) == nil)
        }
        print("15 pigment and 9 shape keys, old and sparse profiles, 12 wardrobe presets, saved pet, Studio look, six shares and 42 rejected edits")
    }
}
