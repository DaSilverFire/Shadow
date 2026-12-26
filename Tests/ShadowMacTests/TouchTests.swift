import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// The trackpad's side of gestures. What they mean is the engine's, and tested there.
final class TouchTests: XCTestCase {
    /// Touches the way the library lays them out in memory.
    private func reported(_ touches: [(number: Int32, state: Int32, x: Float, y: Float, long: Float)]) -> Data {
        var data = Data(count: max(1, touches.count) * TouchPad.Layout.stride)
        data.withUnsafeMutableBytes { raw in
            for (i, t) in touches.enumerated() {
                let at = i * TouchPad.Layout.stride
                raw.storeBytes(of: t.number, toByteOffset: at + TouchPad.Layout.number, as: Int32.self)
                raw.storeBytes(of: t.state, toByteOffset: at + TouchPad.Layout.state, as: Int32.self)
                raw.storeBytes(of: t.x, toByteOffset: at + TouchPad.Layout.x, as: Float.self)
                raw.storeBytes(of: t.y, toByteOffset: at + TouchPad.Layout.y, as: Float.self)
                raw.storeBytes(of: t.long, toByteOffset: at + TouchPad.Layout.long, as: Float.self)
            }
        }
        return data
    }
    func testOnlyFingersThatAreDownCount() throws {
        let data = reported([(3, 4, 0.5, 0.25, 9), (4, 5, 0.1, 1, 9), (5, 2, 0.5, 0.5, 9), (6, 7, 0.5, 0.5, 9), (7, 5, 0.5, 0.5, 31), (8, 5, .nan, 0.5, 9)])
        data.withUnsafeBytes { raw in
            let all = (0..<6).map { TouchPad.finger(raw.baseAddress!, $0, wide: 120, high: 80) }
            XCTAssertEqual(all[0]?.id, 3)
            XCTAssertEqual(all[0]?.x ?? 0, 60, accuracy: 1e-4)
            XCTAssertEqual(all[0]?.y ?? 0, 60, accuracy: 1e-4) // measured from the top
            XCTAssertEqual(all[1]?.y ?? 9, 0, accuracy: 1e-4)
            // Over the glass, on the way off, the ball of a hand, and nonsense.
            for i in 2..<6 { XCTAssertNil(all[i], "\(i)") }
        }
    }
    func testAPinchIsNoticedAndPassedOn() throws {
        let heard = expectation(description: "noticed")
        let pad = TouchPad {
            XCTAssertTrue(Thread.isMainThread)
            heard.fulfill()
        }
        XCTAssertEqual(pad.gesture.kind, Int32(SCGestureNone.rawValue))
        // The real one would only get in the way here.
        let glass = UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1)
        let other = UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1)
        defer {
            glass.deallocate()
            other.deallocate()
        }
        let start = ProcessInfo.processInfo.systemUptime
        for i in 0...30 {
            let far = Float(0.06 + 0.10 * Double(i) / 30)
            let data = reported([(1, 5, 0.5 - far, 0.5, 9), (2, 5, 0.5 + far, 0.5, 9)])
            data.withUnsafeBytes { TouchPad.take(glass, $0.baseAddress!, 2, at: start + Double(i) / 120) }
            // Somebody touches another trackpad meanwhile. That one has to wait.
            data.withUnsafeBytes { TouchPad.take(other, $0.baseAddress!, 1, at: start + Double(i) / 120) }
        }
        let now = pad.gesture
        XCTAssertEqual(now.kind, Int32(SCGesturePinch.rawValue))
        XCTAssertEqual(now.live, 1)
        XCTAssertEqual(now.zoom, log(0.16 / 0.06), accuracy: 0.01)
        XCTAssertEqual(now.at, start, accuracy: 0.3)
        XCTAssertEqual(TouchPad.gesture(here: true).serial, now.serial)
        let elsewhere = TouchPad.gesture(here: false)
        XCTAssertEqual(elsewhere.kind, Int32(SCGestureNone.rawValue))
        XCTAssertEqual(elsewhere.serial, now.serial)
        TouchPad.take(glass, nil, 0, at: start + 0.3)
        XCTAssertEqual(pad.gesture.live, 0)
        wait(for: [heard], timeout: 1)
    }
    func testComesAndGoesWithoutATrace() {
        for _ in 0..<3 {
            var pad: TouchPad? = TouchPad {}
            XCTAssertTrue(TouchPad.current === pad)
            pad?.restart()
            pad = nil
            XCTAssertNil(TouchPad.current)
        }
        XCTAssertEqual(TouchPad.gesture(here: true).kind, Int32(SCGestureNone.rawValue))
    }
    func testGesturesCanBeSwitchedOff() throws {
        let name = "local.shadowcat.tests.touch"
        let store = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { store.removePersistentDomain(forName: name) }
        let first = Preferences(store: store)
        XCTAssertTrue(first.gestures)
        first.gestures = false
        XCTAssertFalse(Preferences(store: store).gestures)
    }
}
