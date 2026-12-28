import AppKit
import ShadowCore
@testable import ShadowMac

/// One local fixture per run, independent of the installed companion.
@MainActor enum FamilyChecks {
    private static func menuIcons() {
        for scale in [1, 2, 3] {
            let w = 20 * scale, h = 18 * scale
            var seen = Set<Data>()
            for family in PetSpecies.allCases {
                let image = MenuBar.icon(for: family)
                precondition(image.isTemplate && image.size == NSSize(width: 20, height: 18))
                precondition(image === MenuBar.icon(for: family))
                let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                    space: CGColorSpace(name: CGColorSpace.sRGB)!,
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
                c.scaleBy(x: CGFloat(scale), y: CGFloat(scale))
                NSGraphicsContext.saveGraphicsState()
                NSGraphicsContext.current = NSGraphicsContext(cgContext: c, flipped: false)
                image.draw(in: CGRect(origin: .zero, size: image.size))
                NSGraphicsContext.restoreGraphicsState()
                let pixels = c.data!.assumingMemoryBound(to: UInt8.self)
                let alpha = Data((0..<(w*h)).map { pixels[$0*4+3] })
                let solid = alpha.filter { $0 > 128 }.count
                precondition((w*h/5 ... w*h*4/5).contains(solid))
                precondition(seen.insert(alpha).inserted)
            }
        }
        print("Fourteen distinct menu bar templates at 1x, 2x and 3x")
    }

    static func check(_ files:[URL]) {
        menuIcons()
        SetChecks.check(files)
        let name = "local.shadow.tests.families." + UUID().uuidString
        let store = UserDefaults(suiteName:name)!
        defer { store.removePersistentDomain(forName: name) }
        let prefs = Preferences(store:store)
        let sizes:[PetSpecies:Int] = [.cat:8,.dog:8,.fox:5,.rabbit:5,.redPanda:5,.raccoon:5,.otter:3,.ferret:3,
            .squirrel:2,.skunk:2,.hamster:2,.guineaPig:2,.wolf:2,.bear:2]
        var designs:[PetSpecies:String] = [:]
        let base = Dictionary(uniqueKeysWithValues: files.map { (CatModel.name($0),$0) })
        precondition(PetMeme.allCases.count == 54)
        precondition(Set(PetMeme.allCases.map(\.kind)) == Set(Int32(14)...67))
        precondition(Set(PetMeme.allCases.map(\.action)).count == 54)
        for family in PetSpecies.allCases {
            prefs.choose(family)
            precondition(prefs.base == family.favorite)
            precondition(prefs.makeTitle == (family == .otter ? "Create an otter" : "Create a " + family.rawValue))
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
            precondition(Set(PetSpecies.allCases.filter{!saved.designs(in:$0).isEmpty}).count == 14)
        }
        for (family,id) in designs {
            saved.choose(family)
            saved.removePet(id)
            precondition(saved.cat==family.favorite && saved.designs(in: family).isEmpty)
        }
        precondition(Preferences(store:store).customIDs.isEmpty)
        print("Verified fourteen independent profiles, 54 reaction IDs, family isolation, three-stage treats and removal")
    }
}
