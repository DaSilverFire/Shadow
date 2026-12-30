import AppKit
import Combine
import Foundation
import ShadowCore

enum WindowPage: Int, CaseIterable {
    case cats, play, settings, studio
    #if DEBUG || SHADOW_AUDIT
        // Retain the offscreen art inspection fixture for the renderer tests only.
        case sheet
    #endif
    static let allCases: [WindowPage] = [.cats, .play, .studio, .settings]
}
enum Suspension: String, Equatable {
    case active = "On your desktop"
    case disabled = "Paused"
    case game = "Away while you play"
    case screen = "Display asleep"
    case excluded = "Making way for this app"
    case ownCursor = "Making way for its cursor"
    case fullscreen = "Making way for fullscreen"
    case video = "Keeping video clear"
    /// Another app has the pointer, and he runs off or watches.
    var isMakingWay: Bool { self == .game || self == .excluded || self == .ownCursor || self == .fullscreen || self == .video }
}

final class Preferences: ObservableObject {
    private let store: UserDefaults
    var playStore: UserDefaults { store }
    lazy var living:LivingBook = {
        let book=LivingBook(store:store,folder:library.directory.deletingLastPathComponent().appendingPathComponent("Visitors"))
        book.changed={ [weak self] in self?.onChange?() }
        return book
    }()
    let studio: StudioLife
    let library: PetLibrary
    let downloads: PetDownloads
    @Published var favoritePets: Set<String> {
        didSet { store.set(favoritePets.sorted(),forKey:"favoritePets.v1") }
    }
    @Published var collectionOpen = false {
        didSet { if !collectionOpen { pendingPet = nil } }
    }
    @Published var collectionFamily: PetSpecies?
    @Published var pendingPet: PetFile?
    @Published var restoreID: String? {
        didSet { store.set(restoreID,forKey:"restorePetID.v1") }
    }
    @Published private(set) var incoming: PetDraft?
    @Published var importing = false
    @Published var fileIssue: String?
    @Published var playScene: PlayScene = .sunroom {
        didSet { store.set(playScene.rawValue, forKey: "playScene") }
    }
    @Published var independentPlay = true {
        didSet { store.set(independentPlay, forKey: "independentPlay") }
    }
    /// Invert the system appearance in Play only. Both surfaces share the same room.
    @Published var playInverted = false {
        didSet { store.set(playInverted, forKey: "playInverted") }
    }
    @Published var roaming = RoamSettings() {
        didSet {
            if roaming != oldValue, let data = try? JSONEncoder().encode(roaming) {
                write(data, "roaming.v1")
            }
        }
    }
    @Published var pointerTheme: PointerTheme? {
        didSet {
            if let pointerTheme { store.set(pointerTheme.rawValue, forKey:"lastSolo.v1") }
            write(pointerTheme?.rawValue ?? "", "soloPointer.v1")
        }
    }
    @Published var themeSize: Double {
        didSet { write(themeSize,"soloSize.v1") }
    }
    var cursorChoice: Int32 {
        get { pointerTheme == nil ? pointerMode : 3 }
        set {
            if newValue == 3 {
                pointerTheme = PointerTheme(rawValue:store.string(forKey:"lastSolo.v1") ?? "") ?? .ink
            } else {
                pointerMode = newValue
                pointerTheme = nil
            }
        }
    }
    @Published var cursorOnly: Bool { didSet { write(cursorOnly, "cursorOnly") } }
    @Published var pinned: Bool { didSet { write(pinned, "pinned") } }
    @Published var dotStyle: DotStyle {
        didSet {
            if dotStyle != oldValue, let data = try? JSONEncoder().encode(dotStyle) {
                write(data, "dotStyle.v1")
            }
        }
    }
    var pointerMode: Int32 {
        get { cursorOnly ? (pinned ? 1 : 2) : 0 }
        set {
            if newValue != 0 && pinned != (newValue == 1) { pinned = newValue == 1 }
            if cursorOnly != (newValue != 0) { cursorOnly = newValue != 0 }
        }
    }
    @Published var cursorAvailable = true
    @Published var enabled: Bool { didSet { write(enabled, "enabled") } }
    @Published var size: Double { didSet { write(size, "size") } }
    @Published var speed: Double { didSet { write(speed, "speed") } }
    @Published var sensitivity: Double { didSet { write(sensitivity, "sensitivity") } }
    @Published var delay: Double { didSet { write(delay, "sitAfter") } }
    @Published private var napAfter: Double { didSet { write(napAfter, "napAfter") } }
    @Published var effectVolume: Double {
        didSet { if effectVolume != oldValue { write(effectVolume, "effectsLevel") } }
    }
    @Published var drawingMode: DrawingMode {
        didSet { if drawingMode != oldValue { write(drawingMode.rawValue, "drawingTool.v1") } }
    }
    @Published var extraDrawingApps: [String:String] {
        didSet { if extraDrawingApps != oldValue { write(extraDrawingApps, "drawingApps.v1") } }
    }
    @Published var sound: Bool { didSet { write(sound, "sound") } }
    var gamePause: Bool { followedApps.isEmpty }
    @Published private(set) var followedApps: [String: FollowedApp] = [:] {
        didSet {
            if oldValue != followedApps, let data = try? JSONEncoder().encode(followedApps) {
                write(data, "followedApps.v1")
            }
        }
    }
    var followedList: [FollowedApp] {
        followedApps.values.sorted {
            let order = $0.name.localizedStandardCompare($1.name)
            return order == .orderedSame ? $0.id < $1.id : order == .orderedAscending
        }
    }
    func follow(_ app: FollowedApp) {
        guard !app.id.isEmpty, app.id != Bundle.main.bundleIdentifier else { return }
        followedApps[app.id] = app
    }
    func stopFollowing(_ id: String) { followedApps.removeValue(forKey: id) }
    var gameMode: GameMode {
        get { gameSight.mode }
        set { gameSight.mode = newValue }
    }
    /// Ephemeral foreground state, never a change to the desktop setting.
    @Published var gameFollower: GamePointer?
    @Published var edges: EdgeHabits {
        didSet {
            if edges != oldValue, let data = try? JSONEncoder().encode(edges) {
                write(data, "edges.v1")
            }
        }
    }
    @Published var gameSight: GameSight {
        didSet {
            if gameSight != oldValue, let data = try? JSONEncoder().encode(gameSight.safe) {
                write(data, "gameSight.v1")
            }
        }
    }
    @Published var exclusions: [String: String] { didSet { write(exclusions, "exclusions") } }
    /// What he takes an interest in, besides the mouse.
    @Published var tricks: Bool { didSet { write(tricks, "tricks") } }
    @Published var typing: Bool { didSet { write(typing, "typing") } }
    @Published var rhythm = GameRhythm() {
        didSet {
            if oldValue != rhythm, let data=try? JSONEncoder().encode(rhythm) {
                write(data,"gameRhythm.v1")
            }
        }
    }
    @Published var music: Bool { didSet { write(music, "music") } }
    @Published var power: Bool { didSet { write(power, "power") } }
    @Published var gestures: Bool { didSet { write(gestures, "gestures") } }
    /// The selected ID is a file stem or a private ID for a saved design.
    @Published var cat: String {
        didSet {
            if cat != oldValue {
                customizing = false
                living.swapLead(from:oldValue,to:cat,prefs:self)
            }
            store.set(cat, forKey: family.lastKey)
            write(cat, "cat")
        }
    }
    @Published var page = WindowPage.cats { didSet { if page != .cats { customizing = false; collectionOpen=false } } }
    @Published var customizing = false { didSet {
        if !customizing { creating = false; incoming = nil; starter = nil }
    } }
    @Published private(set) var creating = false
    private(set) var starter: CatModel?
    var openEditor: (() -> Void)?
    @Published private(set) var profiles: [String: PetProfile] = [:]
    private var faces: [String: NSImage] = [:]
    var customIDs: [String] {
        profiles.keys.filter { $0.hasPrefix("custom-") && profiles[$0]?.template != nil }.sorted {
            (profiles[$0]?.created ?? .distantPast, $0) < (profiles[$1]?.created ?? .distantPast, $1)
        }
    }
    func designs(in family: PetSpecies) -> [String] {
        customIDs.filter { id in
            guard let p = profiles[id], let stem = p.template else { return false }
            return group(p, base:stem) == family
        }
    }
    private func group(_ p: PetProfile, base: String) -> PetSpecies {
        if p.fit != nil, let moves = p.movement { return moves }
        return CatModel.family(named:base)
    }
    var makeTitle: String { "Create " + family.withArticle }
    var family: PetSpecies { group(profile,base:base) }
    var movement: PetSpecies { profile.movement ?? family }
    var base: String { profile.template ?? cat }
    var isDog: Bool { movement.canine }
    var displayName: String { name(for: cat) }
    var profile: PetProfile { profile(for: cat) }
    func profile(for id: String) -> PetProfile { profiles[id] ?? PetProfile() }
    func name(for id: String) -> String {
        let chosen = profiles[id]?.nickname ?? ""
        return chosen.isEmpty ? (profiles[id]?.template ?? id) : chosen
    }
    func label(for id: String) -> String {
        let named = name(for: id)
        if let p = profiles[id], let base = p.template, p.fit != nil {
            return named + " · Imported · " + group(p,base:base).title
        }
        if let look = profiles[id]?.finish.look { return named + " · " + look.title }
        if let stem = profiles[id]?.template {
            return named + " · Custom " + CatModel.family(named: stem).rawValue
        }
        if let breed = CatModel.breeds[id] { return "\(named) · \(breed)" }
        return named == id ? id : "\(named) · \(id)"
    }
    func choose(_ next: PetSpecies) {
        guard next != family else { return }
        let files = downloads.supply.files().map(CatModel.name)
        let group = files.filter { CatModel.family(named: $0) == next } + designs(in:next)
        let last = store.string(forKey: next.lastKey) ?? next.favorite
        if let id = group.first(where: { $0 == last }) ?? group.first {
            let template = profile(for:id).template ?? id
            if files.contains(template) { cat = id }
            else { restoreID=id; collectionFamily=CatModel.family(named:template); collectionOpen=true }
        } else { collectionFamily=next; collectionOpen=true }
    }
    func customize() {
        collectionOpen=false
        incoming = nil
        starter = nil
        creating = false
        page = .cats
        openEditor?()
        customizing = true
    }
    func createPet() {
        collectionOpen=false
        incoming = nil
        starter = nil
        if profile.fit != nil {
            let installed = downloads.supply.files().filter { CatModel.family(named:CatModel.name($0)) == family }
            if let url = installed.first(where:{ CatModel.name($0) == family.favorite }) ?? installed.first {
                starter = CatModel(url:url)
            } else {
                // A pet may use the gait of a family with no local bodies.
                // Start from its own geometry instead of dropping its mesh.
                do { try duplicate() } catch { fileIssue = error.localizedDescription }
                return
            }
        }
        page = .cats
        openEditor?()
        creating = true
        customizing = true
    }
    func duplicate(_ visible: CatModel? = nil, edit: PetProfile? = nil, clips: [PetAction]? = nil) throws {
        let model: CatModel
        if let visible { model = visible }
        else {
            guard let url = downloads.supply.file(base), let body = CatModel(url:url) else { throw PetFileError.missing }
            model = try resolve(body)
        }
        var recipe = edit ?? profile
        recipe.nickname = newName()
        recipe.created = nil
        recipe.template = CatModel.name(model.url)
        if let clips {
            var book = PoseBook(actions:recipe.animations ?? [])
            book.append(clips)
            recipe.animations = try PetAction.checked(book.actions)
        }
        preview(PetDraft(model:try model.customized(recipe), profile:recipe, origin:clips == nil ? .copy : .clips))
    }
    func preview(_ draft: PetDraft) {
        collectionOpen=false
        page = .cats
        starter = nil
        incoming = draft
        creating = true
        openEditor?()
        customizing = true
    }

    /// Apply a saved design to a local template. Reload mesh data only when
    /// crossing to another saved design, never on an animation tick.
    func resolve(_ baseModel: CatModel, reusing current: String? = nil) throws -> CatModel {
        let source = profile.fit != nil && (cat != current || baseModel.imported == nil)
            ? try library.read(cat) : nil
        return try baseModel.customized(profile,source:source)
    }
    func newName() -> String {
        let used = Set(customIDs.map(name(for:)))
        let stem = "My " + family.rawValue
        var name = stem, suffix = 2
        while used.contains(name) {
            name = "\(stem) \(suffix)"
            suffix += 1
        }
        return name
    }
    func removePet(_ id: String) {
        guard id.hasPrefix("custom-"), let template = profiles[id]?.template else { return }
        let backed = profiles[id]?.fit != nil
        if cat == id { cat = template }
        if let seat=living.layout.occupants.first(where:{$0.member == id}) {living.remove(seat.id)}
        storeProfile(PetProfile(), for: id)
        studio.forget(id)
        if backed { library.remove(id) }
        faces[id] = nil
        store.removeObject(forKey: "petFace.\(id)")
    }
    func thumbnail(for id: String) -> NSImage? {
        if let image = faces[id] { return image }
        guard profiles[id]?.finish.isPlain == false || profiles[id]?.fit != nil,
            let data = store.data(forKey: "petFace.\(id)"), let image = NSImage(data: data) else { return nil }
        faces[id] = image
        return image
    }
    @discardableResult
    func save(_ draft: PetProfile, on pet: CatModel) -> Bool {
        let base = CatModel.name(pet.url)
        let making = creating
        let id = making ? "custom-" + UUID().uuidString : (profile.template == nil ? base : cat)
        var p = draft.clean(for: id)
        if making || profiles[id]?.template != nil {
            guard incoming != nil || pet.family == (making ? family : CatModel.family(named:self.base)) else { return false }
            p.template = base
            p.created = profiles[id]?.created ?? Date()
            if p.nickname.isEmpty { p.nickname = making ? newName() : name(for: id) }
        } else {
            // Movement overrides and external geometry belong to a private copy.
            p.movement = nil
            p.fit = nil
        }
        if p.fit != nil {
            guard let mesh = pet.imported, mesh.fit == p.fit else { fileIssue = PetFileError.rig.localizedDescription; return false }
            if making {
                do { try library.store(mesh.source,for:id) }
                catch { fileIssue = PetFileError.storage.localizedDescription; return false }
            }
        }
        if p.finish != profile(for: id).finish || p.template != profiles[id]?.template ||
            p.fit != profiles[id]?.fit || p.movement != profiles[id]?.movement {
            let data = p.finish.isPlain && p.fit == nil ? nil : pet.wearing(p.finish).faceData()
            store.set(data, forKey: "petFace.\(id)")
            faces[id] = nil
        }
        storeProfile(p, for: id)
        if making { cat = id }
        else if p.fit != nil { store.set(id,forKey:family.lastKey) }
        return true
    }
    private func storeProfile(_ p: PetProfile, for id: String) {
        guard p != profile(for: id) else { return }
        var next = profiles
        next[id] = p == PetProfile() ? nil : p
        guard PetProfileArchive.save(next, to: store) else { return }
        profiles = next
        onChange?()
    }
    @Published var suspension = Suspension.active
    /// He is on another display, watching what goes on.
    @Published var watching = false
    @Published private(set) var roamStatus: String?
    func reportRoaming(_ status: String?) {
        if roamStatus != status { roamStatus = status }
    }
    var status: String {
        if suspension == .game && gameSight.enabled { return "Game crosshair" }
        if suspension == .active, let gameFollower {
            return gameFollower == .dot && cursorAvailable ? "Following your dot" : "Beside the cursor"
        }
        if watching && suspension.isMakingWay {
            return roaming.enabled && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
                ? roamStatus ?? "Free Roam on a spare display" : "Watching from a spare display"
        }
        return suspension.rawValue
    }
    var onChange: (() -> Void)?

    init(store: UserDefaults = .standard, library: PetLibrary = PetLibrary(), supply: PetSupply = .shared) {
        studio = StudioLife(store: store)
        downloads = PetDownloads(supply:supply)
        favoritePets = Set(store.stringArray(forKey:"favoritePets.v1") ?? [])
        restoreID = store.string(forKey:"restorePetID.v1")
        self.store = store
        self.library = library
        playScene = PlayScene(rawValue: store.string(forKey: "playScene") ?? "") ?? .sunroom
        playInverted = store.bool(forKey: "playInverted")
        independentPlay = store.object(forKey: "independentPlay") as? Bool ?? true
        roaming = store.data(forKey: "roaming.v1").flatMap {
            try? JSONDecoder().decode(RoamSettings.self, from: $0)
        } ?? RoamSettings()
        let defaults = sc_defaults()
        // The previous one-second default cut off the opening idle. Retain a
        // deliberately longer wait from the earlier single-slider version.
        let previous = store.double(forKey: "delay")
        let sit = previous > defaults.idleDelay ? previous : PetMotion.standard.delay
        store.register(defaults: [
            "cursorOnly": true, "pinned": false, "enabled": true, "size": defaults.size,
            "speed": defaults.speed,
            "sensitivity": defaults.sensitivity, "sitAfter": sit, "napAfter": PetMotion.standard.napAfter,
            "sound": false, "cat": "Shadow",
            "tricks": true, "typing": true, "music": true, "power": true, "gestures": true,
        ])
        let o = sc_sanitize(
            SCOptions(
                size: store.double(forKey: "size"), speed: store.double(forKey: "speed"),
                sensitivity: store.double(forKey: "sensitivity"), idleDelay: store.double(forKey: "sitAfter")))
        pointerTheme = PointerTheme(rawValue:store.string(forKey:"soloPointer.v1") ?? "")
        let tipSize = store.double(forKey:"soloSize.v1")
        themeSize = (8...14).contains(tipSize) ? tipSize : 10
        pinned = store.bool(forKey: "pinned")
        dotStyle = store.data(forKey: "dotStyle.v1").flatMap { try? JSONDecoder().decode(DotStyle.self, from: $0) }
            ?? DotStyle()
        cursorOnly = store.bool(forKey: "cursorOnly")
        enabled = store.bool(forKey: "enabled")
        size = o.size
        speed = o.speed
        sensitivity = o.sensitivity
        delay = o.idleDelay
        napAfter = store.double(forKey: "napAfter")
        drawingMode = DrawingMode(rawValue: store.string(forKey: "drawingTool.v1") ?? "") ?? .auto
        extraDrawingApps = store.dictionary(forKey: "drawingApps.v1") as? [String:String] ?? [:]
        sound = store.bool(forKey: "sound")
        let level = store.object(forKey: "effectsLevel") as? Double ?? 0.84
        effectVolume = level.isFinite ? min(1, max(0, level)) : 0.84
        edges = store.data(forKey:"edges.v1").flatMap { try? JSONDecoder().decode(EdgeHabits.self, from:$0) } ?? EdgeHabits()
        // Older records contain global follow flags. A previous global
        // choice is not a selection of any particular app.
        gameSight = store.data(forKey: "gameSight.v1").flatMap {
            try? JSONDecoder().decode(GameSight.self, from: $0)
        }?.safe ?? GameSight()
        if let data = store.data(forKey: "followedApps.v1"),
           let saved = try? JSONDecoder().decode([String: FollowedApp].self, from: data) {
            followedApps = saved.filter { key, value in
                key == value.id && !key.isEmpty && key != Bundle.main.bundleIdentifier
            }
        }
        exclusions = store.dictionary(forKey: "exclusions") as? [String: String] ?? [:]
        tricks = store.bool(forKey: "tricks")
        typing = store.bool(forKey: "typing")
        music = store.bool(forKey: "music")
        rhythm = store.data(forKey:"gameRhythm.v1").flatMap { try? JSONDecoder().decode(GameRhythm.self,from:$0) } ?? GameRhythm()
        power = store.bool(forKey: "power")
        gestures = store.bool(forKey: "gestures")
        cat = store.string(forKey: "cat") ?? "Shadow"
        for (id, pet) in PetProfileArchive.load(from: store) { profiles[id] = pet.clean(for: id) }
    }
    private func write(_ value: Any, _ name: String) {
        store.set(value, forKey: name)
        onChange?()
    }
    var sharedMotion: PetMotion {
        PetMotion(speed: speed, sensitivity: sensitivity, delay: delay, napAfter: PetMotion.nap(napAfter, after: delay))
    }
    private func tune(_ key: WritableKeyPath<PetMotion, Double>, _ value: Double) {
        var p = profile
        p.motion?[keyPath: key] = value
        storeProfile(p.clean(for: cat), for: cat)
    }
    var activeSpeed: Double {
        get { profile.motion?.speed ?? speed }
        set { if profile.motion == nil { speed = newValue } else { tune(\.speed, newValue) } }
    }
    var activeSensitivity: Double {
        get { profile.motion?.sensitivity ?? sensitivity }
        set { if profile.motion == nil { sensitivity = newValue } else { tune(\.sensitivity, newValue) } }
    }
    var activeDelay: Double {
        get { profile.motion?.delay ?? delay }
        set { if profile.motion == nil { delay = newValue } else { tune(\.delay, newValue) } }
    }
    var activeNap: Double {
        get { profile.motion?.napAfter ?? PetMotion.nap(napAfter, after: delay) }
        set {
            let value = PetMotion.nap(newValue, after: activeDelay)
            if profile.motion == nil { napAfter = value } else { tune(\.napAfter, value) }
        }
    }
    var options: SCOptions {
        let motion = profile.motion ?? sharedMotion
        return sc_sanitize(SCOptions(size: size, speed: motion.speed, sensitivity: motion.sensitivity, idleDelay: motion.delay))
    }
    func resetMotion() {
        let d = sc_defaults()
        size = d.size
        if profile.motion != nil {
            var p = profile
            p.motion = nil
            storeProfile(p, for: cat)
            return
        }
        speed = d.speed
        sensitivity = d.sensitivity
        delay = PetMotion.standard.delay
        napAfter = PetMotion.standard.napAfter
    }
}

final class Soundboard {
    enum Voice { case meow, purr, bark, pant, yip, chuckle, sniff, thump, twitter, trill, chitter, patter, whistle, peep, dook, rustle, howl, huff, grunt, hum }
    private var changes: AnyCancellable?
    private var effects: [Voice: PetSoundPlayer] = [:]
    private var fading: PetSoundPlayer?
    private let motion: AnimationSounds

    var petID: String {
        get { motion.petID }
        set {
            guard newValue != petID else { return }
            clearVoices()
            motion.petID = newValue
        }
    }
    var level: Double {
        get { motion.master }
        set {
            guard newValue != level else { return }
            motion.level(newValue)
            refreshVoices()
        }
    }

    init(library: SoundLibrary = .shared) {
        motion = AnimationSounds(library: library)
        changes = library.$revision.dropFirst().sink { [weak self] _ in self?.refreshVoices() }
    }

    private func refreshVoices() {
        let current = motion.mix
        effects = effects.filter { $0.value.refresh(current) }
        if effects[.purr] == nil { purring = nil }
        if fading?.refresh(current) == false { fading = nil }
    }

    private func clearVoices() {
        quietVoices()
        effects.removeAll()
    }

    private var pet: CatModel?
    private var family: PetSpecies { pet?.movement ?? .cat }
    private var purring: OpaquePointer?
    private var speed = 1.0
    func match(_ pet: CatModel, speed: Double) {
        guard self.pet?.motionHandle != pet.motionHandle || self.speed != speed else { return }
        clearVoices()
        motion.clearCache()
        self.pet = pet
        self.speed = speed
    }
    /// Reject a delayed cue from a pet that has just left the page.
    func voice(for cue: Int32) -> Voice? {
        switch family {
        case .squirrel:
            if cue == Int32(SCVoiceChitter.rawValue) { return .chitter }
            if cue == Int32(SCVoiceTwitter.rawValue) { return .twitter }
        case .skunk:
            if cue == Int32(SCVoiceSniff.rawValue) { return .sniff }
            if cue == Int32(SCVoiceRustle.rawValue) { return .rustle }
        case .hamster:
            if cue == Int32(SCVoiceTwitter.rawValue) { return .twitter }
            if cue == Int32(SCVoicePeep.rawValue) { return .peep }
        case .guineaPig:
            if cue == Int32(SCVoiceWhistle.rawValue) { return .whistle }
            if cue == Int32(SCVoiceTrill.rawValue) { return .trill }
        case .wolf:
            if cue == Int32(SCVoiceHowl.rawValue) { return .howl }
            if cue == Int32(SCVoiceHuff.rawValue) { return .huff }
        case .bear:
            if cue == Int32(SCVoiceGrunt.rawValue) { return .grunt }
            if cue == Int32(SCVoiceHum.rawValue) { return .hum }
        case .otter:
            if cue == Int32(SCVoiceWhistle.rawValue) { return .whistle }
            if cue == Int32(SCVoicePeep.rawValue) { return .peep }
        case .ferret:
            if cue == Int32(SCVoiceDook.rawValue) { return .dook }
            if cue == Int32(SCVoiceRustle.rawValue) { return .rustle }
        case .redPanda:
            if cue == Int32(SCVoiceTwitter.rawValue) { return .twitter }
            if cue == Int32(SCVoiceTrill.rawValue) { return .trill }
        case .raccoon:
            if cue == Int32(SCVoiceChitter.rawValue) { return .chitter }
            if cue == Int32(SCVoicePatter.rawValue) { return .patter }
        case .fox:
            if cue == Int32(SCVoiceYip.rawValue) { return .yip }
            if cue == Int32(SCVoiceChuckle.rawValue) { return .chuckle }
        case .rabbit:
            if cue == Int32(SCVoiceSniff.rawValue) { return .sniff }
            if cue == Int32(SCVoiceThump.rawValue) { return .thump }
        case .dog:
            if cue == Int32(SCVoiceBark.rawValue) { return .bark }
            if cue == Int32(SCVoicePant.rawValue) { return .pant }
        case .cat:
            if cue == Int32(SCVoiceMeow.rawValue) { return .meow }
            if cue == Int32(SCVoicePurr.rawValue) { return .purr }
        }
        return nil
    }
    func preview(_ clip: Clip, allowed: Bool) {
        guard clip == .purr || clip == .meow else { return }
        let cue: SCVoiceCue
        switch family {
        case .squirrel: cue = clip == .meow ? SCVoiceChitter : SCVoiceTwitter
        case .skunk: cue = clip == .meow ? SCVoiceSniff : SCVoiceRustle
        case .hamster: cue = clip == .meow ? SCVoiceTwitter : SCVoicePeep
        case .guineaPig: cue = clip == .meow ? SCVoiceWhistle : SCVoiceTrill
        case .wolf: cue = clip == .meow ? SCVoiceHowl : SCVoiceHuff
        case .bear: cue = clip == .meow ? SCVoiceGrunt : SCVoiceHum
        case .otter: cue = clip == .meow ? SCVoiceWhistle : SCVoicePeep
        case .ferret: cue = clip == .meow ? SCVoiceDook : SCVoiceRustle
        case .fox: cue = clip == .meow ? SCVoiceYip : SCVoiceChuckle
        case .rabbit: cue = clip == .meow ? SCVoiceSniff : SCVoiceThump
        case .redPanda: cue = clip == .meow ? SCVoiceTwitter : SCVoiceTrill
        case .raccoon: cue = clip == .meow ? SCVoiceChitter : SCVoicePatter
        case .dog: cue = clip == .meow ? SCVoiceBark : SCVoicePant
        case .cat: cue = clip == .meow ? SCVoiceMeow : SCVoicePurr
        }
        play(cue: Int32(cue.rawValue), allowed: allowed)
    }
    func playRoom(_ cue: PetEffect, volume: Double) {
        motion.play(cue, volume: volume * 0.9)
    }
    func react(to frame: SCOutput, from engine: OpaquePointer, allowed: Bool, volume levelOverride: Double? = nil) {
        let volume = levelOverride ?? level
        if allowed { motion.react(frame, from: engine, volume: volume) }
        if purring == engine && (frame.clip != Clip.purr.rawValue || !allowed) {
            purring = nil
            // Fade an interrupted throat sound promptly. No timer runs during
            // normal playback. Other hidden windows cannot interrupt this one.
            if let old = effects[.purr], old.isPlaying {
                effects[.purr] = nil
                fading?.stop()
                fading = old
                for i in 1...5 {
                    DispatchQueue.main.asyncAfter(deadline: .now() + Double(i) * 0.012) { [weak self, weak old] in
                        guard let self, let old, self.fading === old else { return }
                        old.fade(Float(5 - i) / 5)
                        if i == 5 {
                            old.stop()
                            self.fading = nil
                        }
                    }
                }
            }
        }
        guard allowed, frame.cue >= 0 else { return }
        if play(cue: frame.cue, allowed: true, volume: volume), frame.cue == Int32(SCVoicePurr.rawValue) {
            purring = engine
        }
    }
    /// Play the original 0.4.4 meow at its native rate, independent of
    /// animation speed and actor pitch. Keep the bank as a fallback.
    func voiceRecording(for cue: Int32) -> Data? {
        guard let voice = voice(for: cue) else { return nil }
        if voice == .meow,
           let url = Bundle.main.url(forResource: "meow", withExtension: "wav", subdirectory: "Sounds"),
           let data = try? Data(contentsOf: url), let wav = PetAudio.playback(data) {
            return wav
        }
        guard let pet, let pcm = CompanionAudio.shared?.voice(cue, pet: pet, speed: speed) else { return nil }
        return PetAudio.wav(PetAudio.balanced(pcm, soft: voice == .purr), rate: Int(SCSoundRate))
    }
    /// The audition player needs the original, even when a replacement
    /// is active. Use the same recording and fallback chain as playback.
    func auditionData(cue: Int32) -> Data? {
        guard let voice = voice(for: cue) else { return nil }
        if let original = voiceRecording(for: cue) { return original }
        let data: Data
        if let pet, family.woodland {
            guard let raw = WildVoice.wav(voice, pet: pet.actor?.name ?? pet.name, speed: speed) else { return nil }
            data = raw
        } else if family == .dog, let dog = pet?.actor?.name ?? pet?.name {
            data = PuppyVoice.wav(bark: voice == .bark, dog: dog, speed: speed)
        } else if voice == .purr, let pet, let purr = PetAudio.purr(pet, speed: speed) {
            data = purr
        } else {
            let name = voice == .meow ? "meow" : "purr"
            guard let url = Bundle.main.url(forResource: name, withExtension: "wav", subdirectory: "Sounds"),
                  let raw = try? Data(contentsOf: url) else { return nil }
            data = raw
        }
        return PetAudio.playback(data, soft: voice == .purr) ?? data
    }

    static func auditionData(effect: PetEffect) -> Data {
        AnimationSounds.recording(effect, take: 0)
    }

    @discardableResult
    private func play(cue: Int32, allowed: Bool, volume levelOverride: Double? = nil) -> Bool {
        let volume = levelOverride ?? level
        guard allowed, level > 0, volume > 0, cue >= 0, let voice = voice(for: cue) else { return false }
        let id = PetSoundID.voice(family, cue)
        let current = motion.mix
        let setting = current.setting(id)
        guard setting.level > 0 else { return false }
        if effects[voice] == nil {
            effects[voice] = PetSoundPlayer(id: id, setting: setting, mix: current) { auditionData(cue: cue) }
        }
        guard let sound = effects[voice] else { return false }
        if sound.isPlaying {
            // A new breath can arrive one refresh before the previous
            // player's completion callback. Its tail is already silent.
            guard voice == .purr else { return false }
            sound.stop()
        }
        guard sound.start(current, volume: volume, setting: setting) else {
            effects[voice] = nil
            return false
        }
        return true
    }

    private func quietVoices() {
        purring = nil
        fading?.stop()
        fading = nil
        effects.values.forEach { $0.stop() }
    }

    func quiet() {
        quietVoices()
        motion.quiet()
    }
}
