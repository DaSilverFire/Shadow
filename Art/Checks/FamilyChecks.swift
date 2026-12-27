import AppKit
import ShadowCore
@testable import ShadowMac

/// One local fixture per run, independent of the installed companion.
@MainActor enum FamilyChecks {
    static func check(_ files:[URL]) {
        let name = "local.shadow.tests.families." + UUID().uuidString
        let store = UserDefaults(suiteName:name)!
        defer { store.removePersistentDomain(forName: name) }
        let prefs = Preferences(store:store)
        let sizes:[PetSpecies:Int] = [.cat:6,.dog:6,.fox:4,.rabbit:4,.redPanda:4,.raccoon:4]
        var designs:[PetSpecies:String] = [:]
        let base = Dictionary(uniqueKeysWithValues: files.map { (CatModel.name($0),$0) })
        precondition(PetMeme.allCases.count == 28)
        precondition(Set(PetMeme.allCases.map(\.kind)) == Set(Int32(14)...41))
        precondition(Set(PetMeme.allCases.map(\.action)).count == 28)
        for family in PetSpecies.allCases {
            prefs.choose(family)
            precondition(prefs.base == family.favorite)
            let actor = CatModel(url: base[family.favorite]!)!
            let home = PetMeme.allCases.filter { $0.family == family }
            precondition(home.count == sizes[family] && actor.family == family)
            for look in PetMeme.allCases {
                var clothes = PetFinish()
                clothes.coat=0x973654
                clothes.eyes=0xeda241
                clothes.wardrobe.hat = .santa
                let was=clothes
                clothes.wearMeme(look)
                let costumed=actor.wearing(clothes)
                let valid = home.contains(look)
                precondition(costumed.meme == (valid ? look : nil))
                if !valid { precondition(costumed.appearance == clothes) }
                clothes.keepMemeCoat = true
                let own=actor.wearing(clothes)
                precondition(own.appearance.coat == was.coat && own.appearance.eyes == was.eyes)
                clothes.wearMeme(nil)
                precondition(clothes == was)
                var shot = SCPortrait()
                sc_model_flourish(actor.handle, look.kind, 0.47,-1,0.125,-0.34,108,&shot)
                precondition(shot.reaction == (valid ? look.kind : 0))
            }
            let saved = home.last!
            var profile = PetProfile(nickname:"Field test",motion:.playful)
            profile.finish.wearMeme(saved)
            profile.finish.keepMemeCoat = true
            profile.finish.useRegularReaction = true
            profile.welcome = .wave
            prefs.createPet()
            prefs.save(profile,on:actor)
            let id = prefs.cat
            precondition(prefs.designs(in: family)==[id])
            precondition(prefs.thumbnail(for:id) != nil)
            designs[family]=id
            let frames = (0..<3).map { ToyArt.snack(family,part:$0).image }
            precondition(Set(frames.map { ($0.dataProvider!.data! as Data) }).count == 3)
        }
        let saved = Preferences(store:store)
        for family in PetSpecies.allCases + PetSpecies.allCases.reversed() {
            saved.choose(family)
            precondition(saved.family == family && saved.cat == designs[family])
            precondition(saved.profile.finish.meme(for:family)?.family == family)
            precondition(saved.profile.finish.keepMemeCoat == true)
            precondition(saved.profile.finish.useRegularReaction == true && saved.profile.welcome == .wave)
            precondition(saved.thumbnail(for:saved.cat) != nil)
            precondition(Set(PetSpecies.allCases.filter{!saved.designs(in:$0).isEmpty}).count == 6)
        }
        for (family,id) in designs {
            saved.choose(family)
            saved.removePet(id)
            precondition(saved.cat==family.favorite && saved.designs(in: family).isEmpty)
        }
        precondition(Preferences(store:store).customIDs.isEmpty)
        print("Verified six independent profiles, 28 reaction IDs, family isolation, three-stage treats and removal")
    }
}
