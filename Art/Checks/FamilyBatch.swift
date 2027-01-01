import AppKit
import Combine
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// Verifies both family picker routes and the real install pipeline without touching user data.
/// The optional --live-batch flag is only for a published catalog.
@main @MainActor enum FamilyBatch {
    typealias Entry = PetCatalog.Entry

    static func layout() {
        for (w,h) in [(380,598),(762,500),(862,541),(980,610),(1200,840),(2032,1000)] {
            let size=CGSize(width:w,height:h)
            for place in [FamilyDestination.pets,.library] {
                for twoRows in [false,true] {
                    let panel=w<500
                    let left=(place == .pets ? 36 : w-189)
                    let top = place == .pets ? (panel ? 369 : h-82-(twoRows ? 82:72)) : (panel ? 67:97)
                    let button=CGRect(x:left,y:top,width:154,height:40)
                    let plan=FamilyLayout(size:size,button:button,destination:place)
                    precondition(plan.columns==(panel ? 3:5) && plan.columns*plan.rows==15)
                    precondition(CGRect(origin:.zero,size:size).insetBy(dx:8,dy:8).contains(plan.frame))
                    precondition(plan.portrait>=38 && plan.itemWidth>83 && plan.cell>=64)
                    precondition(plan.frame.minY>=(panel ? 10:50))
                    for start in FamilyPicker.choices.indices {
                        let choice=FamilyPicker.choices
                        for (key,dx) in [(MoveCommandDirection.right,1),(.left,-1),(.up,-plan.columns),(.down,plan.columns)] {
                            let n=FamilyPicker.next(from:start,direction:key,columns:plan.columns)
                            precondition(n==(choice.indices.contains(start+dx) ? start+dx:start))
                        }
                    }
                }
            }
        }
        precondition(FamilyPicker.choices.compactMap{$0}==PetSpecies.allCases)
        for h in [200, 312, 400, 448, 490, 528, 584] {
            let size = CGSize(width: 380, height: h)
            let button = CGRect(x: 20, y: 90, width: 140, height: 40)
            let plan = FamilyLayout(size: size, button: button, destination: .library)
            precondition(plan.frame.minY >= 12 && plan.frame.maxY <= CGFloat(h - 12))
            precondition(plan.scrolls == (h < 403))
        }
        print("Checked 24 placements, seven clipped menu heights and all 15 keyboard destinations.")
    }

    static func wait(_ service:PetDownloads) async throws {
        let deadline=ProcessInfo.processInfo.systemUptime+150
        while service.current != nil {
            precondition(ProcessInfo.processInfo.systemUptime<deadline,"batch timeout")
            try await Task.sleep(nanoseconds:10_000_000)
        }
    }

    static func main() async throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout,nil)
        layout()
        let args=CommandLine.arguments
        let assets=URL(fileURLWithPath:args[1])
        let pack=URL(fileURLWithPath:args[2])
        let folder=URL(fileURLWithPath:args[3],isDirectory:true).appendingPathComponent(UUID().uuidString)
        let manager=FileManager.default
        let picked = folder.appendingPathComponent("Picked", isDirectory: true)
        try manager.createDirectory(at: picked, withIntermediateDirectories: true)
        let suite="local.shadow.libraryChecks."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer {store.removePersistentDomain(forName:suite);try? manager.removeItem(at:folder)}
        let supply = PetSupply(bundled: assets, root: picked)
        let prefs=Preferences(store:store,library:PetLibrary(folder.appendingPathComponent("Made")),supply:supply)
        let shelf=prefs.downloads
        let catalog=supply.catalog!
        let all=catalog.pets
        let preinstalled=shelf.installed
        let playroom = ["0.7.0", "0.7.1"].contains(catalog.version)
        let expected = playroom ? 118 : 109
        precondition(preinstalled.count == 12 && all.count == expected)
        let newPets: Set<String> = ["Lotus", "Kiwi", "Shelly", "Oat", "Clove", "Nimbus", "Lilac", "Burr", "Posy"]
        if playroom {
            precondition(Set(CatModel.habitats.keys) == newPets)
            let fresh = all.filter { newPets.contains($0.name) }
            precondition(fresh.count == 9 && fresh.allSatisfy(shelf.available))
            for entry in fresh {
                let expectedPet = CatModel.habitats[entry.name]!
                precondition(entry.breed == expectedPet.breed && entry.family == expectedPet.family)
                precondition(supply.face(entry.name) != nil)
            }
            shelf.beginSelection()
            shelf.toggleShown(fresh)
            precondition(shelf.selection == newPets && shelf.selectedPets.count == 9)
            shelf.endSelection()
            precondition(shelf.installed == preinstalled && shelf.current == nil)
            print("All nine Playroom entries are optional, discoverable and selectable together.")
        }
        precondition(FamilyPicker.availableFamilies(prefs:prefs,installed:preinstalled)==[.cat,.dog])
        for f in PetSpecies.allCases {
            precondition(supply.face(f.favorite) != nil)
            let prior=prefs.cat
            FamilyPicker.select(f,for:.library,prefs:prefs)
            precondition(prefs.collectionFamily==f && prefs.cat==prior)
            if f != .cat && f != .dog {
                prefs.collectionOpen=false
                FamilyPicker.select(f,for:.pets,prefs:prefs)
                precondition(prefs.collectionOpen && prefs.collectionFamily==f && prefs.cat==prior)
                precondition(shelf.installed==preinstalled && shelf.current==nil)
            }
        }
        prefs.collectionOpen=false
        prefs.cat="Mochi"
        FamilyPicker.select(.dog,for:.pets,prefs:prefs)
        precondition(prefs.family == .dog)
        prefs.cat="Frankie"
        FamilyPicker.select(.cat,for:.pets,prefs:prefs)
        precondition(prefs.cat=="Mochi")
        FamilyPicker.select(.dog,for:.pets,prefs:prefs)
        precondition(prefs.cat=="Frankie")
        FamilyPicker.select(nil,for:.pets,prefs:prefs)
        precondition(prefs.collectionOpen && prefs.collectionFamily==nil)
        let start=prefs.cat
        print("All 14 family portraits resolved. Missing families opened the correct filter without starting a transfer. Restored last pet.")

        func item(_ id:String) -> Entry { all.first{$0.name==id}! }
        let foxes=all.filter{$0.family == .fox}
        let mochi=item("Mochi")
        let mix=[item("Clover"),item("Honey"),item("Timber")]
        let firstThree=Set(mix.map(\.name))
        shelf.beginSelection()
        shelf.toggle(mochi)
        precondition(shelf.selection?.isEmpty==true)
        for pet in mix {shelf.toggle(pet)}
        shelf.toggleShown(foxes)
        precondition(shelf.selectedPets.count==mix.count+foxes.count)
        shelf.toggleShown(foxes)
        precondition(shelf.selection==firstThree)
        shelf.toggleShown(all)
        precondition(shelf.selectedPets.count == expected - 12 && shelf.selectedPets.allSatisfy{!$0.included})
        shelf.toggleShown(all)
        precondition(shelf.selection?.isEmpty==true)
        shelf.endSelection()
        precondition(shelf.selection==nil && prefs.cat==start)
        try shelf.choosePack(pack)
        shelf.beginSelection()
        shelf.toggleShown(mix+[mochi,mix[0]])
        precondition(shelf.selection==firstThree)
        shelf.installSelected(prefs:prefs)
        shelf.cancel()
        try await wait(shelf)
        precondition(shelf.installed==preinstalled && shelf.selection==firstThree && shelf.issue==nil)
        let interrupted=shelf.$installed.sink { ids in
            if ids.count==preinstalled.count+1 { shelf.cancel() }
        }
        shelf.installSelected(prefs:prefs)
        try await wait(shelf)
        interrupted.cancel()
        precondition(shelf.installed.count==13 && shelf.selection?.count==2)
        precondition(shelf.selectedPets.allSatisfy{!shelf.installed.contains($0.name)})
        var numbers=[Double]()
        let observer=shelf.$fraction.sink { numbers.append($0) }
        shelf.installSelected(prefs:prefs)
        shelf.install([item("Ember")],prefs:prefs,select:true)
        try await wait(shelf)
        observer.cancel()
        let values=Array(numbers.dropFirst())
        precondition(values.first==0 && values.last==1 && zip(values,values.dropFirst()).allSatisfy{$0<=$1})
        precondition(shelf.completed==2 && shelf.total==2 && shelf.selection==nil)
        precondition(shelf.installed==preinstalled.union(firstThree) && prefs.cat==start)
        precondition(!shelf.installed.contains("Ember") && prefs.collectionOpen)
        precondition(FamilyPicker.availableFamilies(prefs:prefs,installed:shelf.installed)==[.cat,.dog,.rabbit,.bear,.wolf])
        print("Mixed choices, filtered selection, \(expected - 12) available, immediate and partial cancellation, 2-item resume and duplicate protection passed.")

        let partial=folder.appendingPathComponent("truncated-data.shadowpack")
        let other=[item("Ash"),item("Churro"),item("Jun")]
        manager.createFile(atPath:partial.path,contents:Data("SHDWLIB1".utf8))
        let fp=try FileHandle(forWritingTo:partial)
        try fp.truncate(atOffset:UInt64(catalog.size))
        let valid=try supply.extract(other[0],from:pack)
        try fp.seek(toOffset:UInt64(other[0].offset!))
        try fp.write(contentsOf:valid)
        try fp.close()
        try shelf.choosePack(partial)
        shelf.beginSelection()
        shelf.toggleShown(other+mix)
        precondition(shelf.selectedPets.count==3)
        shelf.installSelected(prefs:prefs)
        try await wait(shelf)
        precondition(shelf.installed.count==16 && shelf.issue != nil && shelf.selection==["Churro","Jun"])
        precondition(supply.file("Ash") != nil && supply.file("Churro")==nil && supply.file("Jun")==nil)
        try shelf.choosePack(pack)
        shelf.installSelected(prefs:prefs)
        try await wait(shelf)
        precondition(shelf.installed.count==18 && shelf.issue==nil && prefs.cat==start)
        let again=PetSupply(bundled:assets,root:supply.root)
        precondition(Set(again.files().map(CatModel.name))==shelf.installed)
        print("A damaged member preserved the first verified pet. Retry installed only unfinished pets. Cold reopen passed.")

        let looks = PetSpecies.allCases.flatMap { LookOption.all(in: $0, entries: all) }
        let pieces = PetSpecies.allCases.flatMap { OutfitPiece.all(for: $0) }
        precondition(looks.count == all.count + PetLook.catalog.count && Set(looks.map(\.id)).count == looks.count)
        precondition(looks.allSatisfy { $0.matches($0.base.name) && supply.face($0.base.name) != nil })
        precondition(Set(pieces.map(\.id)).count == pieces.count)
        for set in PetMeme.allCases {
            let items = pieces.filter { $0.style == set }
            precondition(items.count == set.pieces.count && !items.isEmpty)
            var wearing = PetFinish()
            for part in items {
                precondition(part.matches(set.title) && part.matches(part.name) && part.matches(part.slot.category))
                precondition(wearing.meme(for: set.family) == nil)
                part.toggle(&wearing)
                precondition(part.worn(wearing))
            }
            precondition(wearing.meme(for: set.family) == set)
            for part in items {
                part.toggle(&wearing)
                precondition(wearing.meme(for: set.family) == nil)
            }
            precondition(wearing.pieceKeys.isEmpty)
        }
        let coat = looks.first { $0.coat?.id == "aby" }!
        precondition(coat.base.name == "Chai" && shelf.available(coat.base))
        shelf.beginSelection()
        shelf.toggle(coat.base)
        shelf.toggle(item("Ember"))
        shelf.prepare(coat.base, prefs: prefs)
        try await wait(shelf)
        precondition(shelf.installed.contains("Chai") && shelf.selection == ["Ember"])
        precondition(prefs.cat == start && prefs.collectionOpen && shelf.issue == nil)
        shelf.endSelection()
        print("Verified \(looks.count) looks, \(pieces.count) pieces, \(PetMeme.allCases.count) full reactions and editor downloads without losing the library selection.")

        if args.contains("--live-batch") {
            shelf.pack=nil
            precondition(supply.localPack(nil)==nil)
            let group=[item("Hazel"),item("Stripe"),item("Berry"),item("Nibbles")]
            shelf.beginSelection()
            shelf.toggleShown(group)
            shelf.installSelected(prefs:prefs)
            try await wait(shelf)
            precondition(shelf.issue==nil && shelf.selection==nil && shelf.completed==group.count, shelf.issue ?? "partial batch")
            for pet in group {
                let actual=try Data(contentsOf:supply.file(pet.name)!)
                let expected=try supply.extract(pet,from:pack)
                precondition(actual==expected)
            }
            precondition(prefs.cat==start && prefs.collectionOpen)
            print("Four live range downloads matched the local pack, with no change to the active pet.")
        }
        try shelf.choosePack(pack)
        shelf.beginSelection()
        shelf.toggleShown(all)
        shelf.installSelected(prefs:prefs)
        try await wait(shelf)
        precondition(shelf.installed.count == expected && shelf.selection==nil && shelf.fraction==1 && prefs.cat==start)
        shelf.beginSelection()
        precondition(shelf.selection==nil)
        precondition(Set(PetSupply(bundled:assets,root:supply.root).files().map(CatModel.name))==shelf.installed)
        precondition(shelf.current == nil && shelf.issue == nil && shelf.pending.isEmpty)
        if playroom {
            let installed = supply.files()
            for name in newPets.sorted() {
                let entry = item(name)
                let design = PetFile(name: "Test " + name, template: name)
                let pet = try design.draft(files: installed)
                precondition(pet.model.name == name && pet.model.family == entry.family)
                precondition(pet.model.movement == entry.family && !shelf.available(entry))
                let alternate: PetSpecies = entry.family == .hamster ? .otter : .hamster
                var copy = design
                copy.movement = alternate
                let other = try copy.draft(files: installed)
                precondition(other.model.name == name && other.model.family == entry.family)
                precondition(other.model.movement == alternate && pet.model.movement == entry.family)
            }
            precondition(prefs.cat == start && prefs.incoming == nil)
            print("Nine stock designs and nine movement overrides kept their own bodies and did not select a pet.")
        }
        print("Full library passed. All \(expected) verified, no active download, no duplicate entries and no desktop switch.")
    }
}
