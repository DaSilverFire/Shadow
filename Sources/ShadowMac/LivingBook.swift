import AppKit
import Combine
import Foundation
import ShadowCore
import UniformTypeIdentifiers

/// Keep the development profile separate even when launched from a mounted image.
enum LivingBuild {
    static let previewID = "local.shadowcat.playroom135.preview070"
    static func conflicts(_ id: String?) -> Bool {
        id=="local.shadowcat.companion" || id=="local.shadowcat.habitats133.preview070" || id=="local.shadowcat.setup109.preview060" || id=="local.shadowcat.living95.preview060"
            || id=="local.shadowcat.soundlibrary107.preview060"
            || id=="local.shadowcat.lift105.preview060" || id=="local.shadowcat.imprint103.preview060" || id=="local.shadowcat.undercover101.preview060"
            || id=="local.shadowcat.wallpaper97.preview060" || id=="local.shadowcat.paper99.preview060"
    }
    static var preview: Bool {Bundle.main.bundleIdentifier == previewID}
    static var regularRunning: Bool {
        NSWorkspace.shared.runningApplications.contains {
            !$0.isTerminated && conflicts($0.bundleIdentifier)
        }
    }
    static var storage: PetLibrary {
        guard preview else {return PetLibrary()}
        return PetLibrary(PetSupply.shared.root.deletingLastPathComponent().appendingPathComponent("Models"))
    }
}

enum PetNature: Int32, Codable, CaseIterable, Identifiable {
    case natural, shy, energetic, chaotic, affectionate, lazy, curious
    var id: Self { self }
    var title:String { ["Natural","Shy","Energetic","Chaotic","Affectionate","Lazy","Curious"][Int(rawValue)] }
    var note:String {
        switch self {
        case .natural:return "An easy mix of naps, exploring and play."
        case .shy:return "Takes small steps and keeps a little distance."
        case .energetic:return "Loves a run and is quick to play."
        case .chaotic:return "Eager to sprint and start a little trouble."
        case .affectionate:return "Stays close and seeks out a friend."
        case .lazy:return "Takes the scenic route to a nap."
        case .curious:return "Checks out windows, toys and new places."
        }
    }
}
enum RoomItem: Int32, Codable, CaseIterable, Identifiable {
    case bed=1, post, bowl, tunnel, toys, box
    var id:Self {self}
    var title:String { ["Bed","Post","Bowl","Tunnel","Toy box","Box"][Int(rawValue-1)] }
    var full:String { ["Cushion bed","Scratching post","Food bowl","Play tunnel","Toy box","Cardboard box"][Int(rawValue-1)] }
    var move:SCLivingEvent { [SCLiveBed,SCLiveScratch,SCLiveEat,SCLiveTunnel,SCLiveToy,SCLiveBoxNap][Int(rawValue-1)] }
    var initial:Double {self == .bowl ? 0.82:self == .post ? 0.95:1}
}
enum CarryButton:Int,Codable,CaseIterable,Identifiable {
    case off=0, middle=4, side=8, far=16
    var id:Self {self}
    var title:String {
        switch self {case .off:return "Off";case .middle:return "Middle";case .side:return "Button 4";case .far:return "Button 5"}
    }
}
enum TrailKind:String,Codable,CaseIterable,Identifiable {
    case off="Off", glow="Glow", dust="Stardust", paws="Paw prints", ribbon="Ribbon"
    case shootingStar="Shooting star"
    var id:Self {self}
}
enum ClickKind:String,Codable,CaseIterable,Identifiable {
    case off="Off", ripple="Ripple", stars="Stars", hearts="Hearts", paw="Paw"
    var id:Self {self}
}
struct CursorFinish: Codable, Equatable {
    var trail:TrailKind = .off
    var click:ClickKind = .off
    var tint:UInt32=0xffc354
    var intensity:Double=0.75
    var active:Bool {trail != .off || click != .off}
}

// An older version should still load the room, occupants and click effect.
extension CursorFinish {
    private enum Key: CodingKey { case trail, click, tint, intensity, shootingStar }
    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        trail = try c.decode(TrailKind.self, forKey: .trail)
        click = try c.decode(ClickKind.self, forKey: .click)
        tint = try c.decode(UInt32.self, forKey: .tint)
        intensity = try c.decode(Double.self, forKey: .intensity)
        if trail == .off, try c.decodeIfPresent(Bool.self, forKey: .shootingStar) == true {
            trail = .shootingStar
        }
    }
    func encode(to encoder: Encoder) throws {
        var c = encoder.container(keyedBy: Key.self)
        try c.encode(trail == .shootingStar ? .off : trail, forKey: .trail)
        try c.encode(click, forKey: .click)
        try c.encode(tint, forKey: .tint)
        try c.encode(intensity, forKey: .intensity)
        if trail == .shootingStar { try c.encode(true, forKey: .shootingStar) }
    }
}

struct PlacedItem: Codable, Identifiable, Equatable {
    var id=UUID()
    var kind: RoomItem
    var screen=0
    var x:Double
    var y:Double
    var size:Double=1
    var ledge=false
    var key:UInt {LivingIdentity.number(id.uuidString)}
    var valid:Bool {(0..<8).contains(screen) && (0...1).contains(x) && (0...1).contains(y) && (0.5...1.6).contains(size)}
}
enum LivingIdentity {
    // Stable and local. These identifiers never leave the simulation.
    static func number(_ text:String)->UInt {
        max(1,text.utf8.reduce(UInt(2166136261)){($0 ^ UInt($1)) &* 16777619})
    }
}

struct LivingSeat: Codable, Equatable, Identifiable {
    let id:UUID
    let member:String?
    let name:String
    var guestTemplate:String?
    var duration:Int
    var started:Date
    var repeatVisits:Bool
    var guest:Bool {member==nil}
    var identity:String {member ?? id.uuidString}
    init(_ member:String?, name:String, minutes:Int=0, repeatVisits:Bool=false, now:Date=Date()) {
        id=UUID(); self.member=member;self.name=name;duration=minutes;started=now;self.repeatVisits=repeatVisits
    }
    func phase(_ date:Date)->(active:Bool,remaining:Double?) {
        if duration==0 {return (true,nil)}
        let seconds=Double(duration)*60
        let elapsed=max(0,date.timeIntervalSince(started))
        let age=repeatVisits ? elapsed.truncatingRemainder(dividingBy:seconds+900) : elapsed
        if age<seconds {return (true,seconds-age)}
        return (false,repeatVisits ? seconds+900-age:nil)
    }
}
struct LivingLayout: Codable, Equatable {
    var enabled=false, windows=true, surprises=true, pointerGames=false
    var pickup=CarryButton.off
    var occupants:[LivingSeat]=[]
    var nature:[String:PetNature]=[:]
    /// Optional so every 0.6 room still opens. A separate entry per design
    /// keeps a guest and a pet with the same name from sharing a routine.
    var habits:[String:LivingHabit]?
    var objects:[PlacedItem]=[]
    var cursor=CursorFinish()
    var valid:Bool {
        if let habits {
            guard habits.count<=2048, habits.allSatisfy({ id, habit in
                !id.isEmpty && id.utf8.count<=512 && habit.valid
            }) else {return false}
        }
        return occupants.count<=2 && Set(occupants.map(\.identity)).count==occupants.count &&
        occupants.allSatisfy { [0,5,15,30,60].contains($0.duration) && $0.name.utf8.count<=512 } &&
        objects.count<=12 && Set(objects.map(\.id)).count==objects.count &&
        objects.allSatisfy(\.valid) && (0.25...1).contains(cursor.intensity) && cursor.tint<=0xffffff
    }
    static func preview() -> Self {
        var active=Self()
        active.occupants=[LivingSeat("Biscuit",name:"Biscuit")]
        active.objects=[PlacedItem(kind:.bed,x:0.19,y:0.88),PlacedItem(kind:.toys,x:0.80,y:0.88)]
        active.nature["Biscuit"] = .curious
        return active
    }
}

/// A private desk layout shared by the full-size and menu-bar controls. Guests
/// are copied as validated inert recipes. No access to the sending computer.
final class LivingBook: ObservableObject {
    private let defaults:UserDefaults
    private let folder:URL
    private static let storeKey="living.desk.1"
    private var wake:Timer?
    var changed:(()->Void)?
    @Published var layout:LivingLayout {
        didSet {
            guard oldValue != layout else {return}
            if layout.valid,let bytes=try? JSONEncoder().encode(layout) {defaults.set(bytes,forKey:Self.storeKey)}
            if oldValue.occupants != layout.occupants { refreshVisits() }
            changed?()
        }
    }
    @Published private(set) var visitRevision:UInt64=0
    @Published var desktopSession=false {didSet {if desktopSession != oldValue {changed?()}}}
    @Published var warning:String?
    @Published var tab=LivingTab.company
    @Published var roomOpen=LivingBuild.preview
    private(set) var guests=[UUID:CatModel]()
    private(set) var active=Set<UUID>()
    init(store:UserDefaults,folder:URL,demo:Bool=LivingBuild.preview) {
        self.defaults=store; self.folder=folder
        if let data=store.data(forKey:Self.storeKey),let current=try? JSONDecoder().decode(LivingLayout.self,from:data),
           current.valid {layout=current}
        else {layout=demo ? .preview():LivingLayout()}
        refreshVisits()
    }
    deinit {wake?.invalidate()}
    var optedIn:Bool { !LivingBuild.preview || desktopSession }
    var activeDesktop:Bool { optedIn && layout.enabled }
    var effects:CursorFinish {optedIn ? layout.cursor:CursorFinish()}
    func refreshVisits(now:Date=Date()) {
        wake?.invalidate()
        var delay:TimeInterval?
        var here=Set<UUID>()
        for seat in layout.occupants {
            let result=seat.phase(now)
            if result.active {here.insert(seat.id)}
            if let next=result.remaining {delay=min(delay ?? .infinity,next)}
        }
        if here != active {
            active=here;visitRevision &+= 1
            guests=guests.filter {here.contains($0.key)}
        }
        guard let delay else {return}
        let t=Timer(timeInterval:max(0.05,delay),repeats:false){[weak self] _ in
            self?.refreshVisits();self?.changed?()
        }
        t.tolerance=0.25;wake=t;RunLoop.main.add(t,forMode:.common)
    }
    private func url(_ id:UUID)->URL {folder.appendingPathComponent(id.uuidString).appendingPathExtension("shadowpet")}
    func schedule(_ id:UUID,minutes:Int,repeatVisits:Bool) {
        guard let i=layout.occupants.firstIndex(where:{$0.id==id}),[0,5,15,30,60].contains(minutes) else {return}
        var seat=layout.occupants[i];seat.started=Date();seat.duration=minutes;seat.repeatVisits=repeatVisits && minutes>0
        layout.occupants[i]=seat
    }
    func invite(_ url:URL,prefs:Preferences,minutes:Int=15) throws {
        guard layout.occupants.count<2,[5,15,30,60].contains(minutes),url.pathExtension.lowercased()==PetFile.type else {throw PetFileError.format}
        let data=try PetFile.data(from:url)
        let recipe=try PetFile.decode(data)
        guard prefs.downloads.supply.file(recipe.template) != nil else {throw PetFileError.missing}
        let visitor=try recipe.draft(files:prefs.downloads.supply.files())
        var seat=LivingSeat(nil,name:recipe.name.isEmpty ? recipe.template:recipe.name,minutes:minutes,repeatVisits:true)
        seat.guestTemplate=recipe.template
        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
        try data.write(to:self.url(seat.id),options:.withoutOverwriting)
        guests[seat.id]=visitor.model
        layout.occupants.append(seat)
    }
    func swapLead(from previous:String,to next:String,prefs:Preferences) {
        guard let i=layout.occupants.firstIndex(where:{$0.member==next}) else {return}
        let prior=layout.occupants[i]
        guard prefs.downloads.supply.file(prefs.profile(for:previous).template ?? previous) != nil else {
            remove(prior.id);return
        }
        let seat=LivingSeat(previous,name:prefs.name(for:previous),minutes:prior.duration,
                            repeatVisits:prior.repeatVisits,now:prior.started)
        layout.occupants[i]=seat
    }
    func add(_ id:String,prefs:Preferences) {
        guard id != prefs.cat,layout.occupants.count<2,!layout.occupants.contains(where:{$0.member==id}) else {return}
        layout.occupants.append(LivingSeat(id,name:prefs.name(for:id)))
    }
    func remove(_ id:UUID) {
        guard let seat=layout.occupants.first(where:{$0.id==id}) else {return}
        layout.occupants.removeAll {$0.id==id}
        if seat.guest {
            guests[id]=nil
            layout.nature.removeValue(forKey:seat.identity)
            layout.setHabit(LivingHabit(),for:seat.identity)
            let file=url(id)
            if FileManager.default.fileExists(atPath:file.path) {
                do {try FileManager.default.removeItem(at:file)}
                catch {warning="The guest left, but the private copy could not be removed."}
            }
        }
    }
    func load(_ seat:LivingSeat,prefs:Preferences) throws ->CatModel {
        if let id=seat.member {
            let p=prefs.profile(for:id)
            guard let u=prefs.downloads.supply.file(p.template ?? id),let model=CatModel(url:u) else {throw PetFileError.missing}
            return try model.customized(p,source:p.fit == nil ? nil:try prefs.library.read(id))
        }
        if let g=guests[seat.id] {return g}
        let recipe=try PetFile.read(url(seat.id),starting:.cat)
        let visitor=try recipe.draft(files:prefs.downloads.supply.files())
        guests[seat.id]=visitor.model
        return visitor.model
    }
}

extension Preferences {
    func livingChoices() ->[String] {
        let current=Set(living.layout.occupants.compactMap(\.member)+[cat])
        return (customIDs + downloads.supply.files().map(CatModel.name)).filter {
            !current.contains($0) && downloads.supply.file(profile(for:$0).template ?? $0) != nil
        }
    }
}
