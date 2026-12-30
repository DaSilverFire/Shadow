import Foundation
import ShadowCore

/// The raw values also pass through sc_living_habit on both platforms.
enum LivingRoutine: Int32, Codable, CaseIterable, Identifiable {
    case adaptive = 0, playful, cozy, social, classic

    var id: Self { self }
    var title: String {
        switch self {
        case .adaptive: return "Adaptive"
        case .playful: return "Playful"
        case .cozy: return "Cozy"
        case .social: return "Social"
        case .classic: return "Classic"
        }
    }

    static func style(of move: SCLivingEvent) -> Self? {
        switch move {
        case SCLiveChase, SCLiveWrestle, SCLiveCuddle, SCLiveGroom, SCLiveSteal,
             SCLiveSleepTogether, SCLiveCompete, SCLiveTag, SCLiveHighFive, SCLiveLeapfrog, SCLiveBoop, SCLiveDuet:
            return .social
        case SCLiveBed, SCLiveBoxNap, SCLiveEat, SCLivePet:
            return .cozy
        case SCLiveLift, SCLiveToss, SCLiveJump, SCLiveFall, SCLiveStartle, SCLiveMimic,
             SCLiveZoomies, SCLiveKnock, SCLiveDizzy, SCLiveScratch, SCLiveTunnel, SCLiveToy,
             SCLiveLedgePeek, SCLiveBalance, SCLivePounce, SCLiveOrbit, SCLiveClimb, SCLiveSlide:
            return .playful
        default: return nil
        }
    }
}

enum LivingPeriod: Int, CaseIterable, Identifiable {
    case morning, afternoon, evening, night
    var id: Self { self }
    init?(hour: Int) {
        switch hour {
        case 5...10: self = .morning
        case 11...16: self = .afternoon
        case 17...21: self = .evening
        case 22...23, 0...4: self = .night
        default: return nil
        }
    }
    var title: String {
        switch self {
        case .morning: return "Morning"
        case .afternoon: return "Afternoon"
        case .evening: return "Evening"
        case .night: return "Night"
        }
    }
    var icon: String {
        switch self {
        case .morning: return "sunrise.fill"
        case .afternoon: return "sun.max.fill"
        case .evening: return "sunset.fill"
        case .night: return "moon.stars.fill"
        }
    }
    /// The baseline preference before a player teaches an alternative.
    /// An available food bowl also gets a breakfast visit in the morning.
    var usual: LivingRoutine {
        switch self {
        case .morning, .afternoon: return .playful
        case .evening: return .social
        case .night: return .cozy
        }
    }
}

/// No activity log or dates. Each local time period has a learned preference
/// and, at most, one unconfirmed change from the practice room.
struct LivingHabit: Codable, Equatable {
    var favorite: UUID?
    var routine: LivingRoutine = .adaptive

    private struct Lesson: Codable, Equatable {
        var learned: LivingRoutine?
        var pending: LivingRoutine?

        var valid: Bool {
            [learned, pending].allSatisfy { $0 != .adaptive && $0 != .classic } &&
            (pending == nil || pending != learned)
        }

        mutating func practice(_ style: LivingRoutine) {
            if pending == style {
                learned = style
                pending = nil
            } else {
                pending = learned == style ? nil : style
            }
        }
    }
    private var lessons = Array(repeating: Lesson(), count: LivingPeriod.allCases.count)

    init(favorite: UUID? = nil, routine: LivingRoutine = .adaptive) {
        self.favorite = favorite
        self.routine = routine
    }

    var valid: Bool {
        lessons.count == LivingPeriod.allCases.count && lessons.allSatisfy(\.valid)
    }
    var hasPractice: Bool { lessons.contains { $0.learned != nil || $0.pending != nil } }
    var hasLearned: Bool { lessons.contains { $0.learned != nil } }
    func learned(_ period: LivingPeriod) -> LivingRoutine? {
        guard lessons.indices.contains(period.rawValue) else { return nil }
        return lessons[period.rawValue].learned
    }
    func pending(_ period: LivingPeriod) -> LivingRoutine? {
        guard lessons.indices.contains(period.rawValue) else { return nil }
        return lessons[period.rawValue].pending
    }
    func mode(at hour: Int) -> Int32 {
        if routine != .adaptive { return routine.rawValue }
        return (LivingPeriod(hour: hour).flatMap { learned($0) } ?? .adaptive).rawValue
    }
    mutating func practice(_ move: SCLivingEvent, at hour: Int) {
        guard routine == .adaptive, let period = LivingPeriod(hour: hour),
              let style = LivingRoutine.style(of: move), lessons.indices.contains(period.rawValue) else { return }
        lessons[period.rawValue].practice(style)
    }
    mutating func forget() {
        lessons = Array(repeating: Lesson(), count: LivingPeriod.allCases.count)
    }
}

extension LivingLayout {
    func habit(for id: String) -> LivingHabit { habits?[id] ?? LivingHabit() }

    mutating func setHabit(_ habit: LivingHabit, for id: String) {
        guard !id.isEmpty, id.utf8.count <= 512, habit.valid else { return }
        var updated = habit
        if let key = habit.favorite, !objects.contains(where: { $0.id == key }) {
            updated.favorite = nil
        }
        if updated == LivingHabit() {
            habits?.removeValue(forKey: id)
            if habits?.isEmpty == true { habits = nil }
        } else {
            guard habits?[id] != nil || (habits?.count ?? 0) < 2048 else { return }
            if habits == nil { habits = [:] }
            habits?[id] = updated
        }
    }

    /// A favorite follows the exact piece when moved, renamed or reordered.
    /// Removing it must never transfer the preference to a similar object.
    mutating func removeSpot(_ id: UUID) {
        objects.removeAll { $0.id == id }
        guard let current = habits else { return }
        for (key, var habit) in current where habit.favorite == id {
            habit.favorite = nil
            setHabit(habit, for: key)
        }
    }
}
