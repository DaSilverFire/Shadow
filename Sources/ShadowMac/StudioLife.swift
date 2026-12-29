import AppKit
import ShadowCore
import SwiftUI

/// Pose IDs belong to the model, independently of the selected outfit or the pet's name.
struct StudioTrick: Identifiable, Hashable {
    var id: Int32
    var name: String { String(cString: sc_trick_name(id)) }
    var icon: String {
        switch id {
        case 1: return "eye"
        case 2: return "hand.raised.fill"
        case 3: return "pawprint.fill"
        case 4: return "theatermasks.fill"
        case 5: return "star.fill"
        case 6: return "waveform.path"
        case 7: return "figure.mind.and.body"
        default: return "heart.fill"
        }
    }
    static let all = (1...sc_trick_count()).map { Self(id: $0) }
}

struct SavedLook: Identifiable, Codable, Equatable {
    var id = UUID()
    let pet: String
    let base: String
    let name: String
    let finish: PetFinish
    let accent: UInt32?
    var dye: Color { Look.tone(SIMD3<Double>(PetFinish.rgb(accent ?? finish.wardrobe.hatTint ?? finish.fabric))) }
}

/// Elapsed time is calculated from a fixed deadline. UI refreshes never advance the clock.
struct StudioSession: Equatable {
    enum Mode: String { case focus = "Focus", rest = "Break" }
    let mode: Mode
    let duration: TimeInterval
    private(set) var until: Date?
    private(set) var held: TimeInterval?
    var done: Bool { until == nil && held == nil }
    var paused: Bool { held != nil }

    init(_ mode: Mode, minutes: Int, at start: Date) {
        self.mode = mode
        duration = Double(min(120,max(1,minutes))) * 60
        until = start.addingTimeInterval(duration)
    }
    func seconds(_ now: Date) -> Double {
        min(duration, max(0, held ?? until?.timeIntervalSince(now) ?? 0))
    }
    func label(_ now: Date) -> String {
        let t = Int(ceil(seconds(now)))
        return String(format: "%d:%02d", t/60, t%60)
    }
    mutating func toggle(_ now: Date) {
        if let held {
            until = now.addingTimeInterval(held)
            self.held = nil
        } else if until != nil {
            let value = seconds(now)
            held = value > 0 ? value : nil
            until = nil
        }
    }
    mutating func finishIfDue(_ now: Date) -> Bool {
        guard let until, now >= until else { return false }
        self.until = nil
        return true
    }
}

/// Timers and looks belong to one preferences domain. The preview and tests use their own.
final class StudioLife: ObservableObject {
    private enum Key {
        static let looks = "studio.looks.v1"
        static let minutes = "studio.minutes"
        static let rotate = "studio.rotate"
        static let favorite = "studio.trick"
        static let occasional = "studio.occasional"
    }
    private let store: UserDefaults
    // Each save has its own encoding. Preserve newer designs this app cannot display.
    private var untouched: [Data] = []
    private(set) var locked = false
    @Published private(set) var session: StudioSession?
    @Published private(set) var saved: [SavedLook]
    @Published var minutes: Int {
        didSet { store.set(minutes, forKey: Key.minutes) }
    }
    @Published var favorite: Int32 {
        didSet { store.set(Int(favorite), forKey: Key.favorite) }
    }
    @Published var occasional: Bool {
        didSet { store.set(occasional, forKey: Key.occasional) }
    }
    @Published var rotation: Int {
        didSet {
            store.set(rotation, forKey: Key.rotate)
            scheduleVisit()
        }
    }
    @Published private(set) var deleted: SavedLook?
    private var alarm: Timer?
    private var visits: Timer?
    @Published var previewCue: PreviewCommand?
    var roomPreview = false
    var updateMenu: (() -> Void)?
    var celebrate: ((Int32) -> Void)?
    // A window and a menu panel can both hold drafts while another app has focus.
    private var photoDrafts = Set<UUID>()
    var composingPhoto: Bool { !photoDrafts.isEmpty }
    func beginPhoto(_ id: UUID) { photoDrafts.insert(id) }
    func endPhoto(_ id: UUID) { photoDrafts.remove(id) }
    var canVisit: (() -> Bool)?
    var onVisit: (() -> Bool)?
    static let intervals = [0,5,15,30,60]
    static let limit = 18
    init(store: UserDefaults) {
        self.store = store
        let raw = store.integer(forKey: Key.minutes)
        minutes = (1...120).contains(raw) ? raw : 25
        let id = store.integer(forKey: Key.favorite)
        favorite = (1...Int(sc_trick_count())).contains(id) ? Int32(id) : 2
        occasional = store.bool(forKey: Key.occasional)
        let interval = store.integer(forKey: Key.rotate)
        rotation = Self.intervals.contains(interval) ? interval : 0
        var seen = Set<UUID>()
        saved = []
        if let archive = store.object(forKey: Key.looks) {
            guard let rows = archive as? [Data] else { locked = true; return }
            for row in rows {
                guard let item = try? JSONDecoder().decode(SavedLook.self, from:row),
                      seen.insert(item.id).inserted, item.name == PetProfile.cleanName(item.name),
                      !item.name.isEmpty else { untouched.append(row); continue }
                saved.append(item)
            }
        }
    }
    deinit { alarm?.invalidate(); visits?.invalidate() }
    func looks(_ id: String, _ base: String) -> [SavedLook] {
        saved.filter { $0.pet == id && $0.base == base }
    }
    private func write(_ values: [SavedLook]) {
        guard !locked, let rows = try? values.map({ try JSONEncoder().encode($0) }) else { return }
        store.set(rows + untouched, forKey: Key.looks)
        saved = values
    }
    @discardableResult func save(_ label: String, for prefs: Preferences) -> Bool {
        let name = PetProfile.cleanName(label)
        guard !locked, prefs.profile.fit == nil, !name.isEmpty, looks(prefs.cat,prefs.base).count < Self.limit else { return false }
        let item = SavedLook(pet: prefs.cat, base: prefs.base, name: name, finish: prefs.profile.finish,
                             accent: prefs.profile.accent)
        write([item] + saved)
        return saved.first == item
    }
    func remove(_ item: SavedLook) {
        guard saved.contains(item) else { return }
        deleted = item
        write(saved.filter { $0.id != item.id })
    }
    func undo() {
        guard let item = deleted, looks(item.pet,item.base).count < Self.limit else { return }
        deleted = nil
        write([item]+saved)
    }
    func forget(_ id: String) {
        if deleted?.pet == id { deleted = nil }
        if saved.contains(where: { $0.pet == id }) { write(saved.filter { $0.pet != id }) }
    }

    /// An active timer wakes once per displayed menu minute, plus the deadline.
    func start(_ mode: StudioSession.Mode, at now: Date = Date()) {
        session = StudioSession(mode,minutes: mode == .rest ? 5 : minutes,at:now)
        update(at:now)
    }
    func toggle(at now: Date = Date()) {
        guard var s = session, !s.done else { return }
        if !s.finishIfDue(now) {
            s.toggle(now)
        } else { celebrate?(favorite) }
        session = s
        update(at:now)
    }
    func stop() {
        session = nil
        update(at:Date())
    }
    func update(at now: Date = Date()) {
        alarm?.invalidate()
        alarm = nil
        if var s = session, s.finishIfDue(now) {
            session = s
            celebrate?(favorite)
        }
        updateMenu?()
        guard let s = session, s.until != nil else { return }
        let seconds = s.seconds(now)
        let next = seconds - max(0,ceil(seconds/60)-1)*60
        let token = Timer(fire: Date().addingTimeInterval(max(0.05,next)), interval: 0, repeats: false) { [weak self] _ in self?.update() }
        alarm = token
        RunLoop.main.add(token, forMode: .common)
    }
    var timerStatus: String {
        guard let s = session else { return "" }
        if s.done { return s.mode.rawValue + " complete" }
        if s.paused { return s.mode.rawValue + " paused · " + s.label(Date()) }
        let left = max(1, Int(ceil(s.seconds(Date())/60)))
        return s.mode.rawValue + " · " + String(left) + " min left"
    }
    var badge: String {
        guard let s = session else { return "" }
        if s.done { return " ✓" }
        let value = max(1, Int(ceil(s.seconds(Date())/60)))
        return (s.paused ? " Ⅱ " : s.mode == .rest ? " ☕ " : " ") + "\(value)m"
    }
    /// The visit is deferred while writing, playing or editing. Never install a new body automatically.
    func scheduleVisit(retry: Bool = false) {
        visits?.invalidate()
        visits = nil
        guard rotation > 0, onVisit != nil else { return }
        let token = Timer(fire: Date().addingTimeInterval(retry ? 30 : Double(rotation)*60), interval: 0, repeats: false) { [weak self] _ in
            guard let self else { return }
            let ready = !self.composingPhoto && self.session?.until == nil && self.canVisit?() == true
            if ready { _ = self.onVisit?() }
            self.scheduleVisit(retry: !ready)
        }
        token.tolerance = 2
        visits = token
        RunLoop.main.add(token, forMode: .common)
    }
}

extension Preferences {
    var visitingPets: [String] {
        downloads.supply.files().map(CatModel.name).filter { favoritePets.contains($0) }
    }
    @discardableResult func visitNext() -> Bool {
        let pets = visitingPets
        guard let first = pets.first, !studio.composingPhoto, !customizing, !collectionOpen, !importing else { return false }
        let next = pets.firstIndex(of: cat).map { pets[($0+1)%pets.count] } ?? first
        guard next != cat else { return false }
        cat = next
        return true
    }
    func wearLook(_ item: SavedLook, model: CatModel) -> Bool {
        guard profile.fit == nil, model.imported == nil, item.pet == cat, item.base == base,
              model.name == base, !customizing, !creating,
              model.allowsCostumes || (item.finish.memeKey == nil && item.finish.setPieces == nil),
              item.finish.validSet(for: family),
              item.finish.lookKey == nil || item.finish.look?.base == base else { return false }
        var copy = profile
        copy.finish = item.finish
        copy.accent = item.accent
        return save(copy,on:model) && profile.finish == copy.finish && profile.accent == copy.accent
    }
}

/// Called on existing engine ticks. A quiet stretch allows at most one unsolicited performance.
struct DeskTricks {
    var earliest = 0.0
    var picked: (id: Int32, pet: String, deadline: Double)?
    var performed = false
    mutating func decide(now: Double, idle: Double, pet: String, automatic: Bool, pose: Int32,
                         stand: Double, permitted: Bool, input: Bool) -> Int32? {
        if idle < 0.12 || input { performed = false }
        if let request = picked {
            if now >= request.deadline || request.pet != pet || input { picked = nil; return nil }
            if permitted && idle >= 0.18 { return request.id }
            return nil
        }
        guard automatic, permitted, !input, !performed, now >= earliest,
              idle >= min(4,max(0.35,stand*0.55)), idle < min(9,stand-0.08) else { return nil }
        return pose
    }
    mutating func started(_ id: Int32, now: Double) {
        guard id > 0 else { return }
        if picked?.id == id { picked = nil }
        earliest = now + 90
        performed = true
    }
}
