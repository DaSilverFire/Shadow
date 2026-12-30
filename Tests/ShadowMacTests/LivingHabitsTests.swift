import ShadowCore
import XCTest
@testable import ShadowMac

final class LivingHabitsTests: XCTestCase {
    func testPlayroomLessonsAndIsolation() {
        XCTAssertTrue(LivingBuild.conflicts("local.shadowcat.habitats133.preview070"))
        XCTAssertTrue(LivingBuild.conflicts("local.shadowcat.companion"))
        XCTAssertFalse(LivingBuild.conflicts(LivingBuild.previewID))
        XCTAssertFalse(LivingLayout.preview().pointerGames)
        var habit = LivingHabit()
        for move in [SCLiveHighFive, SCLiveLeapfrog] { habit.practice(move, at: 17) }
        XCTAssertEqual(habit.learned(.evening), .social)
        for move in [SCLivePounce, SCLiveOrbit] { habit.practice(move, at: 7) }
        XCTAssertEqual(habit.learned(.morning), .playful)
        for move in [SCLiveLedgePeek, SCLiveBalance] { habit.practice(move, at: 12) }
        XCTAssertEqual(habit.learned(.afternoon), .playful)
        XCTAssertNil(habit.learned(.night))
        for move in [SCLiveBoop, SCLiveDuet] { habit.practice(move, at: 23) }
        XCTAssertEqual(habit.learned(.night), .social)
        for move in [SCLiveSlide, SCLiveClimb] { habit.practice(move, at: 17) }
        XCTAssertEqual(habit.learned(.evening), .playful)
    }

    func testDayPartsAndEngineValues() {
        XCTAssertEqual(LivingRoutine.allCases.map(\.rawValue), [
            SCLiveAdaptive, SCLivePlayful, SCLiveCozy, SCLiveSocial, SCLiveClassic
        ].map { Int32($0.rawValue) })
        var habit = LivingHabit()
        for hour in 0...23 {
            let period: LivingPeriod = (5...10).contains(hour) ? .morning :
                (11...16).contains(hour) ? .afternoon : (17...21).contains(hour) ? .evening : .night
            XCTAssertEqual(LivingPeriod(hour: hour), period)
            XCTAssertEqual(habit.mode(at: hour), LivingRoutine.adaptive.rawValue)
        }
        for hour in [-1, 24, Int.max] {
            habit.practice(SCLiveTag, at: hour)
            XCTAssertEqual(habit.mode(at: hour), LivingRoutine.adaptive.rawValue)
        }
        XCTAssertFalse(habit.hasPractice)
    }

    func testAdaptiveNeedsTwoSimilarChoicesInTheSamePeriod() throws {
        var habit = LivingHabit()
        habit.practice(SCLiveTag, at: 5)
        habit.practice(SCLiveCuddle, at: 11)
        XCTAssertEqual(habit.pending(.morning), .social)
        XCTAssertNil(habit.learned(.morning))
        XCTAssertNil(habit.learned(.afternoon))
        // Closing the app between tries must not discard a lesson.
        let saved = try JSONEncoder().encode(habit)
        habit = try JSONDecoder().decode(LivingHabit.self, from: saved)
        habit.practice(SCLiveChase, at: 10)
        habit.practice(SCLiveSleepTogether, at: 16)
        XCTAssertEqual(habit.learned(.morning), .social)
        XCTAssertEqual(habit.learned(.afternoon), .social)
        XCTAssertNil(habit.pending(.morning))
        habit.practice(SCLiveZoomies, at: 17)
        habit.practice(SCLiveToy, at: 21)
        habit.practice(SCLiveBed, at: 22)
        habit.practice(SCLiveBoxNap, at: 4)
        XCTAssertEqual(habit.mode(at: 6), LivingRoutine.social.rawValue)
        XCTAssertEqual(habit.mode(at: 15), LivingRoutine.social.rawValue)
        XCTAssertEqual(habit.mode(at: 20), LivingRoutine.playful.rawValue)
        XCTAssertEqual(habit.mode(at: 0), LivingRoutine.cozy.rawValue)
        XCTAssertTrue(habit.valid)
    }

    func testNewStyleNeedsConfirmationAndPresetsPreserveLearning() {
        let spot = UUID()
        var habit = LivingHabit(favorite: spot)
        for _ in 0..<2 { habit.practice(SCLiveEat, at: 14) }
        habit.practice(SCLiveToy, at: 14)
        habit.practice(SCLiveTag, at: 14)
        XCTAssertEqual(habit.learned(.afternoon), .cozy)
        XCTAssertEqual(habit.pending(.afternoon), .social)
        habit.practice(SCLivePet, at: 14)
        XCTAssertNil(habit.pending(.afternoon))
        habit.practice(SCLiveScratch, at: 14)
        for routine in [LivingRoutine.cozy, .classic, .playful, .social] {
            habit.routine = routine
            let before = habit
            habit.practice(SCLiveJump, at: 14)
            XCTAssertEqual(habit, before)
            XCTAssertEqual(habit.mode(at: 14), routine.rawValue)
        }
        habit.routine = .adaptive
        XCTAssertEqual(habit.mode(at: 14), LivingRoutine.cozy.rawValue)
        habit.practice(SCLiveTunnel, at: 14)
        XCTAssertEqual(habit.learned(.afternoon), .playful)
        habit.routine = .classic
        habit.forget()
        XCTAssertEqual(habit, LivingHabit(favorite: spot, routine: .classic))
    }

    func testDuplicateFurnitureAndIndependentPets() throws {
        var room = LivingLayout.preview()
        let first = room.objects[0].id
        let second = PlacedItem(kind: .bed, x: 0.62, y: 0.8)
        room.objects.append(second)
        room.setHabit(LivingHabit(favorite: first), for: "Shadow")
        room.setHabit(LivingHabit(favorite: second.id, routine: .cozy), for: "custom-one")
        room.setHabit(LivingHabit(favorite: second.id), for: "custom-two")
        room.objects.swapAt(0, 2)
        room.objects[0].x = 0.29
        room.objects[0].screen = 1
        let saved = try JSONEncoder().encode(room)
        room = try JSONDecoder().decode(LivingLayout.self, from: saved)
        XCTAssertEqual(room.habit(for: "custom-one").favorite, second.id)
        XCTAssertEqual(room.habit(for: "Shadow").favorite, first)
        room.removeSpot(second.id)
        XCTAssertTrue(room.valid)
        XCTAssertEqual(room.habit(for: "custom-one"), LivingHabit(routine: .cozy))
        XCTAssertNil(room.habits?["custom-two"])
        XCTAssertEqual(room.habit(for: "Shadow").favorite, first)
        // A stale selection from a second window cannot revive deleted furniture.
        room.setHabit(LivingHabit(favorite: second.id), for: "custom-two")
        XCTAssertNil(room.habit(for: "custom-two").favorite)
    }

    func testOriginalLayoutAndLocalReopen() throws {
        let legacy = Data(#"{"enabled":false,"windows":true,"surprises":true,"pointerGames":false,"pickup":0,"occupants":[],"nature":{"Shadow":2},"objects":[],"cursor":{"trail":"Off","click":"Off","tint":0,"intensity":0.75}}"#.utf8)
        let suite = "local.shadowcat.tests.habits." + UUID().uuidString
        let store = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { store.removePersistentDomain(forName: suite) }
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        store.set(legacy, forKey: "living.desk.1")
        let book = LivingBook(store: store, folder: folder, demo: false)
        XCTAssertEqual(book.layout.nature["Shadow"], .energetic)
        XCTAssertNil(book.layout.habits)
        XCTAssertEqual(book.layout.habit(for: "Shadow"), LivingHabit())
        var habit = LivingHabit()
        habit.practice(SCLiveTag, at: 11)
        book.layout.setHabit(habit, for: "Shadow")
        let reopened = LivingBook(store: store, folder: folder, demo: false)
        XCTAssertEqual(reopened.layout, book.layout)
        XCTAssertEqual(reopened.layout.habit(for: "Shadow").pending(.afternoon), .social)
        reopened.layout.setHabit(LivingHabit(), for: "Shadow")
        XCTAssertNil(reopened.layout.habits)
        XCTAssertEqual(reopened.layout.nature["Shadow"], .energetic)
    }

    func testOnlyTheRemovedGuestLosesItsLessons() throws {
        let suite = "local.shadowcat.tests.habits." + UUID().uuidString
        let store = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { store.removePersistentDomain(forName: suite) }
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let book = LivingBook(store: store, folder: folder, demo: false)
        let guest = LivingSeat(nil, name: "Shadow", minutes: 5, repeatVisits: true)
        book.layout.occupants = [guest]
        let resident = LivingHabit(routine: .playful)
        book.layout.setHabit(resident, for: "Shadow")
        book.layout.setHabit(LivingHabit(routine: .cozy), for: guest.identity)
        book.remove(guest.id)
        XCTAssertEqual(book.layout.habits, ["Shadow": resident])
        XCTAssertEqual(LivingBook(store: store, folder: folder, demo: false).layout, book.layout)
    }

    func testInvalidLessonShapeAndNonLearnableValues() throws {
        for lessons in ["[]", "[{},{},{},{},{}]", #"[{"learned":4},{},{},{}]"#,
                        #"[{},{},{"pending":0},{}]"#, #"[{},{},{},{"learned":2,"pending":2}]"#] {
            let record = "{\"routine\":0,\"lessons\":" + lessons + "}"
            let habit = try JSONDecoder().decode(LivingHabit.self, from: Data(record.utf8))
            XCTAssertFalse(habit.valid)
            var layout = LivingLayout.preview()
            layout.setHabit(habit, for: "Shadow")
            XCTAssertNil(layout.habits)
            layout.habits = ["Shadow": habit]
            XCTAssertFalse(layout.valid)
        }
    }
}
