import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

final class NewYearCardTests: XCTestCase {
    func testYearTracksTheLocalHolidayAndRemainsAvailable() throws {
        let midnight = try XCTUnwrap(ISO8601DateFormatter().date(from: "2027-01-01T00:00:00Z"))
        let west = try XCTUnwrap(TimeZone(secondsFromGMT: -5 * 3600))
        let east = try XCTUnwrap(TimeZone(secondsFromGMT: 12 * 3600))
        XCTAssertEqual(NewYearCard.year(at: midnight, zone: west), 2027)
        XCTAssertEqual(NewYearCard.year(at: midnight, zone: east), 2027)
        XCTAssertEqual(NewYearCard.year(at: midnight.addingTimeInterval(185 * 86400), zone: west), 2027)
        let december = try XCTUnwrap(ISO8601DateFormatter().date(from: "2027-12-01T00:00:00Z"))
        XCTAssertEqual(NewYearCard.year(at: december, zone: east), 2028)
        XCTAssertEqual(NewYearCard.year(at: december, zone: west), 2027)
        XCTAssertTrue(PhotoScene.allCases.contains(.newYear))
        XCTAssertFalse(PhotoScene.newYear.transparent)
        XCTAssertEqual(PhotoShot().scene, .moon)
    }

    func testFireworksAreBoundedAndDeterministic() {
        let capacity = Int(SCNewYearLimit)
        var marks = Array(repeating: SCNewYearMark(), count: capacity + 1)
        func scene(_ t: Double, _ year: Int32 = 2027, bursts: Int32 = 0) -> Data {
            let n = Int(sc_new_year_draw(&marks, Int32(capacity), t, year, bursts))
            XCTAssertGreaterThan(n, 0)
            XCTAssertLessThan(n, capacity)
            return marks.withUnsafeBytes { Data($0.prefix(n * MemoryLayout<SCNewYearMark>.stride)) }
        }
        let first = scene(0)
        XCTAssertEqual(scene(6), first)
        XCTAssertEqual(scene(.nan), first)
        XCTAssertNotEqual(scene(0, 2028), first)
        XCTAssertNotEqual(scene(0, bursts: 1), first)
        XCTAssertEqual(sc_new_year_draw(nil, 16, 0, 2027, 0), 0)
        let edge = marks[8].kind
        XCTAssertEqual(sc_new_year_draw(&marks, 8, 0, 2027, 0), 8)
        XCTAssertEqual(marks[8].kind, edge)
        for n in 0..<60 {
            let t = Double(n)/10
            let a = scene(t)
            XCTAssertEqual(a, scene(t))
            XCTAssertNotEqual(a, scene(t + 0.1))
        }
    }

    @MainActor func testFrozenFrameSurvivesExportAndOtherScenes() throws {
        let model = try TestCat.model()
        let lens = PhotoLens()
        var shot = PhotoShot(caption: "New beginnings")
        let regular = try XCTUnwrap(lens.image(model, shot: shot))
        shot.scene = .newYear
        let still = try XCTUnwrap(lens.image(model, shot: shot))
        shot.newYear.seek(1.7)
        let paused = try XCTUnwrap(lens.image(model, shot: shot))
        let frozen = shot
        XCTAssertNotEqual(still.dataProvider?.data as Data?, paused.dataProvider?.data as Data?)
        let png = try XCTUnwrap(lens.png(model, shot: shot))
        let result = try XCTUnwrap(NSBitmapImageRep(data: png))
        XCTAssertEqual(result.pixelsWide, 2048)
        XCTAssertEqual(result.pixelsHigh, 1536)
        XCTAssertEqual(frozen, shot)
        XCTAssertEqual(paused.dataProvider?.data as Data?, lens.image(model, shot: shot)?.dataProvider?.data as Data?)
        shot.scene = .moon
        XCTAssertEqual(regular.dataProvider?.data as Data?, lens.image(model, shot: shot)?.dataProvider?.data as Data?)
        shot.scene = .newYear
        shot.newYear.seek(NewYearCard.duration)
        XCTAssertEqual(shot.newYear.time, 0)
        XCTAssertEqual(still.dataProvider?.data as Data?, lens.image(model, shot: shot)?.dataProvider?.data as Data?)
    }
}
