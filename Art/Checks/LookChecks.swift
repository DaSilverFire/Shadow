import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// Exercise the + creator without touching a user's profiles or installing an app.
@MainActor enum LookChecks {
    static func check(_ files:[URL]) {
        let name = "local.shadow.tests.looks.\(UUID().uuidString)"
        let store = UserDefaults(suiteName:name)!
        defer { store.removePersistentDomain(forName:name) }
        let originals = Set(files.map(CatModel.name))
        precondition(PetLook.catalog.count == 32 && Set(PetLook.catalog.map(\.id)).count == 32)
        precondition(PetLook.catalog.allSatisfy { originals.contains($0.base) && !originals.contains($0.title) })
        precondition(PetLook.available(forDog:false,in:files).count == 16)
        precondition(PetLook.available(forDog:true,in:files).count == 16)
        let entries = PetSupply.shared.entries
        let gallery = PetSpecies.allCases.flatMap { LookOption.all(in: $0, entries: entries) }
        precondition(gallery.count == entries.count + PetLook.catalog.count)
        precondition(Set(gallery.map(\.id)).count == gallery.count)
        precondition(Set(gallery.compactMap(\.coat)) == Set(PetLook.catalog))
        precondition(Set(gallery.filter { $0.coat == nil }.map { $0.base.name }) == originals)
        for family in PetSpecies.allCases {
            let choices = LookOption.all(in: family, entries: entries)
            precondition(choices.allSatisfy { $0.base.family == family && $0.matches($0.title) })
            precondition(zip(choices, choices.dropFirst()).allSatisfy {
                $0.title.localizedStandardCompare($1.title) != .orderedDescending
            })
        }
        let shiba = gallery.filter { $0.matches("shiba") }
        precondition(shiba.count == 2 && Set(shiba.map(\.title)).count == 2)
        precondition(gallery.contains { $0.matches("SHADOW") && $0.title == "Black cat" })
        precondition(Set(Greeting.surprises.map{$0.kind(0)}) == [3,4,5,6,10,11,12,13])
        for t in 0..<16 {
            precondition(Greeting.surprise.kind(t) == Greeting.surprises[t%8].kind(0))
        }
        let prefs = Preferences(store:store)
        var saved: [String:PetProfile]=[:]
        for design in PetLook.catalog {
            autoreleasepool {
                let base = CatModel(url:files.first{CatModel.name($0)==design.base}!)!
                precondition(base.isDog==design.dog)
                precondition(design.face?.width==144 && design.face?.height==144)
                prefs.choose(design.dog ? .dog : .cat)
                let previous = prefs.cat
                prefs.createPet()
                var draft = PetProfile(nickname:"Pocket")
                draft.finish.selectLook(design)
                draft.welcome = .grab
                draft.finish.wardrobe.hat = .santa
                draft.finish.wardrobe.back = .angel
                draft.finish.beans = 0xD65A85
                draft.motion = .playful
                let pet = base.wearing(draft.finish)
                precondition(pet.design==design && !pet.finish.isPlain && pet.handle == base.handle)
                let set = OutfitSet.fresh[(Int(design.index)-1) % OutfitSet.fresh.count]
                var sharing = draft
                sharing.finish = sharing.finish.withOutfit(set.clothes)
                sharing.finish.wardrobe.hatTint = 0x7397B4
                let file = PetFile(name:"Pocket",template:design.base,profile:sharing)
                let encoded = try! JSONEncoder().encode(file)
                let decoded = try! JSONDecoder().decode(PetFile.self,from:encoded)
                let reopened = try! decoded.draft(files:files)
                precondition(reopened.model.design==design && reopened.profile.finish==sharing.finish)
                if design.dog {
                    var fur = PetFinish()
                    fur.selectLook(design)
                    checkMargins(base.wearing(fur), design.title)
                    checkMargins(reopened.model, design.title + " in " + set.id)
                }
                precondition(base.finish.isPlain && prefs.cat==previous && prefs.profile != draft)
                let first = pet.faceData()!
                var changed = draft.finish
                changed.coat = 0x60F1E9
                changed.otherEye = 0xCE57C0
                let next = pet.wearing(changed)
                precondition(first != next.faceData() && first == pet.faceData())
                precondition(base.faceData() != first)
                prefs.save(draft, on:base)
                prefs.customizing = false
                let id=prefs.cat
                precondition(!originals.contains(id) && prefs.base==design.base && prefs.isDog==design.dog)
                precondition(prefs.thumbnail(for:id) != nil && prefs.profile.welcome == .grab)
                precondition(prefs.label(for:id).contains(design.title))
                saved[id]=prefs.profile
                precondition(prefs.profile(for: design.base)==PetProfile())
                var clean=pet.finish
                clean.selectLook(nil)
                precondition(clean.look==nil && clean.wardrobe==draft.finish.wardrobe && clean.beans==draft.finish.beans)
            }
        }
        let loaded=Preferences(store:store)
        precondition(loaded.customIDs.count==32 && loaded.designs(in: .dog).count==16 && loaded.designs(in: .cat).count==16)
        for (id,profile) in saved {
            precondition(loaded.profile(for:id)==profile && loaded.thumbnail(for:id) != nil)
            loaded.removePet(id)
        }
        precondition(loaded.customIDs.isEmpty && Set(CatModel.files().map(CatModel.name))==originals)
        let old = try! JSONEncoder().encode(PetFinish())
        precondition(!String(decoding:old,as:UTF8.self).contains("lookKey"))
        let prior = try! JSONDecoder().decode(PetFinish.self,from:old)
        precondition(prior.isPlain && prior.look==nil)
        print("All 32 creator looks, thumbnails, distinct saved profiles, custom colours, outfits, legacy defaults and removal checked")
        print("Checked nose, ear and accessory clearance in all 16 dog looks, with and without outfits")
        // The mic can reach its widest point between the exported stills.
        // Check the actual 312 px tile on each side of the whippet's turn.
        let whippet = CatModel(url: files.first { CatModel.name($0) == "Flynn" }!)!
        var singer = PetFinish()
        singer.wearMeme(.solo)
        singer.keepMemeCoat = true
        let flynn = whippet.wearing(singer)
        precondition(flynn.meme == .solo)
        for yaw in [-1.57, -1.20, 1.20, 1.57] {
            checkMargins(flynn, "Flynn with microphone", shots: [
                (.idle, 19.0 / 60, yaw), (.run, 0.4, yaw), (.run, 0.52, yaw)
            ])
        }
        print("Lead Singer stays in frame on both sides of Flynn's idle and run")
        replayMargins(files)
        for key in ["Shadow","Biscuit"] {
            let pet = CatModel(url:files.first { CatModel.name($0)==key }!)!
            contacts(pet)
        }
    }

    /// The stills exported by PetCheck have to leave space for the entire
    /// profile, including a long snout. Ignore faint floor shadows.
    private static func checkMargins(_ pet: CatModel, _ label: String, shots: [(Clip, Double, Double)] = [
            (.idle, 0.08, -0.67), (.idle, 0.10, 1.57), (.idle, 0.31, 2.67),
            (.walk, 0.21, -1.14), (.run, 0.52, 1.20)
        ]) {
        let side = 312
        for (clip, phase, yaw) in shots {
            let image = StudioPreview.image(pet, clip: clip, yaw: yaw, pixels: side, phase: phase)!
            precondition(image.alphaInfo == .premultipliedFirst && image.bitsPerPixel == 32)
            let pixels = image.dataProvider!.data!
            let row = image.bytesPerRow
            // CatRenderer returns premultiplied BGRA in little-endian memory.
            let clear = withExtendedLifetime(pixels) {
                let bytes = CFDataGetBytePtr(pixels)!
                for i in 0..<side {
                    for j in 0..<3 {
                        let far = side - 1 - j
                        if bytes[i*row+j*4+3] > 80 || bytes[i*row+far*4+3] > 80
                            || bytes[j*row+i*4+3] > 80 || bytes[far*row+i*4+3] > 80 { return false }
                    }
                }
                return true
            }
            precondition(clear, "Cropped \(label), \(clip), phase \(phase), yaw \(yaw)")
        }
    }

    /// Small props can disappear entirely beyond a cropped image. Render with
    /// extra room and measure both sides of the nominal preview boundary.
    static func replayMargins(_ files: [URL]) {
        let checks: [(String, PetMeme, Double, Double)] = [
            ("Birch", .dive, .pi / 2, 0.684), ("Ember", .sing, .pi / 2, 0.834),
            ("Noodle", .twist, .pi / 4, 8.0 / 36), ("Noodle", .twist, 3 * .pi / 4, 8.0 / 36),
            ("Kodiak", .snoop, .pi / 2, 0.61), ("Flynn", .fetch, .pi / 2, 0.22),
            ("Onyx", .solo, 1.2, 0.42), ("Ash", .heist, .pi / 2, 0.833),
            ("Cedar", .buffet, .pi / 2, 0.89), ("Shadow", .cheer, 0.1, 0.52),
        ]
        let side = 224, edge = 48
        let width = side + 2 * edge
        let renderer = CatRenderer.shared!
        let canvas = renderer.canvas(wide: width, high: width)!
        for (name, style, angle, at) in checks {
            let base = CatModel(url: files.first { CatModel.name($0) == name }!)!
            var finish = PetFinish()
            finish.wearMeme(style)
            let pet = base.wearing(finish)
            for yaw in [-angle, angle] {
                let frame = StudioPreview.Framing(pet, .idle, yaw, replay: style.kind)
                let (pose, root) = frame.pose(pet, .idle, yaw, Double(side), 0.34, progress: at)
                let (rest, end) = frame.pose(pet, .idle, yaw, Double(side), 0.57, progress: 1)
                precondition(pose.reaction == style.kind && rest.reaction == 0 && pose.span > 0)
                precondition(root == end && pose.span == rest.span)
                let origin = CGPoint(x: root.x + Double(edge), y: root.y + Double(edge))
                precondition(renderer.draw(pet, pose, on: canvas, root: origin, pixels: 1, outline: !pet.hasPaleLine))
                let image = CatRenderer.image(canvas)!
                let row = image.bytesPerRow
                var margin = width
                (image.dataProvider!.data! as Data).withUnsafeBytes { bytes in
                    for y in 0..<width {
                        for x in 0..<width where bytes[y * row + x * 4 + 3] >= 128 {
                            margin = min(margin, x, y, width - 1 - x, width - 1 - y)
                        }
                    }
                }
                precondition(margin >= edge + 2 && margin < width, "Preview bounds for \(style.title), \(name), \(yaw)")
            }
        }
        print("Fixed camera and complete props through \(checks.count * 2) replay poses")
    }

    /// Exercise only the test window. Never post system events, move the real
    /// pointer or attach an input monitor. The album owns a separate engine.
    static func contacts(_ pet: CatModel, greetingOnly: Int32? = nil) {
        let size = pet.isDog ? CGSize(width:380,height:598) : CGSize(width:862,height:541)
        let window = NSWindow(contentRect:CGRect(origin:CGPoint(x:-17000,y:-12000), size:size),
                              styleMask:.borderless,backing:.buffered,defer:false)
        window.isReleasedWhenClosed=false
        let view=PlayView(album:CatAlbum(pet), sounds:Soundboard())
        view.portraitStyle=CatPortrait(size:pet.isDog ? 205:302,paws:UnitPoint(x:0.42,y:0.77),
                                       canPet:true,favorite:.kiss)
        window.contentView=view
        window.orderFrontRegardless()
        view.configure(sc_defaults(),command:nil,audible:false,running:true,reducedMotion:false)
        defer { view.stop();window.contentView=nil;window.close() }
        let stage=view.subviews.compactMap { $0 as? StageView }.first!
        // Observe the same companion that the ordinary AppKit handlers drive.
        let engine=Mirror(reflecting:view).children.first { $0.label=="engine" }!.value as! OpaquePointer
        func pose()->SCPortrait {
            var out=SCPortrait()
            sc_portrait(engine,&out)
            return out
        }
        func send(_ type:NSEvent.EventType,_ point:CGPoint,_ count:Int=1) {
            let e=NSEvent.mouseEvent(with:type,location:point,modifierFlags:[],
                timestamp:ProcessInfo.processInfo.systemUptime,windowNumber:window.windowNumber,
                context:nil,eventNumber:0,clickCount:count,pressure:1)!
            window.sendEvent(e)
            PetChecks.spin(0.023)
        }
        PetChecks.spin(0.62)
        if let expected = greetingOnly {
            let p = pose()
            let cheek = CGPoint(x: stage.root.x+p.head.x, y: stage.root.y-p.head.y)
            send(.leftMouseDown, cheek, 2)
            send(.leftMouseUp, cheek, 2)
            PetChecks.spin(0.12)
            precondition(sc_flourish_active(engine) == expected)
            return
        }
        let at=Petting.nose(pet,root:stage.root,pose:pose())!
        precondition(view.bounds.contains(at))
        send(.leftMouseDown,at)
        send(.leftMouseUp,at)
        PetChecks.spin(0.11)
        precondition(sc_flourish_active(engine)==Int32(SCFlourishSneeze.rawValue))
        PetChecks.spin(1.98)
        let start=Petting.nose(pet,root:stage.root,pose:pose())!
        send(.leftMouseDown,start)
        for i in 1...6 { send(.leftMouseDragged,CGPoint(x:start.x+Double(i)*2.1,y:start.y+Double(i)*3.7)) }
        send(.leftMouseUp,CGPoint(x:start.x+12.6,y:start.y+22.2))
        PetChecks.spin(0.15)
        precondition(sc_flourish_active(engine)==0 && pose().face.joy>0.5)
        let p=pose()
        let cheek=CGPoint(x:stage.root.x+p.head.x,y:stage.root.y-p.head.y)
        send(.leftMouseDown,cheek,2)
        send(.leftMouseUp,cheek,2)
        PetChecks.spin(0.12)
        precondition(sc_flourish_active(engine)==Int32(SCFlourishKiss.rawValue))
        print(pet.name,"portrait nose tap, drag, happy face and saved double click passed")
    }
}
