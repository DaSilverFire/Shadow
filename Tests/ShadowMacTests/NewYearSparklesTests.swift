import AppKit
import ShadowCore
import XCTest
@testable import ShadowMac

final class NewYearSparklesTests: XCTestCase {
    func testOnlyTheRequestedJumpIsDecorated() {
        let jump = NewYearSparkles.jump
        var action = NewYearSparkles.off
        action.advance(picked: jump, previous: 0, playing: jump, allowed: true)
        XCTAssertEqual(action, .off)
        action = .waiting
        action.advance(picked: jump, previous: jump, playing: jump, allowed: true)
        XCTAssertEqual(action, .waiting)
        action.advance(picked: nil, previous: jump, playing: 0, allowed: true)
        XCTAssertEqual(action, .off)
        action = .waiting
        action.advance(picked: jump, previous: 0, playing: jump, allowed: true)
        XCTAssertEqual(action, .playing)
        action.advance(picked: nil, previous: jump, playing: jump, allowed: false)
        XCTAssertEqual(action, .off)
        action.advance(picked: nil, previous: jump, playing: jump, allowed: true)
        XCTAssertEqual(action, .off)
    }

    func testSparklesFollowTheLiveJumpAtAllSpeeds() throws {
        let model = try TestCat.model()
        for speed in [0.5, 1.0, 2.0] {
            let engine = try XCTUnwrap(sc_create(72))
            defer { sc_destroy(engine) }
            sc_use_model(engine, model.motionHandle)
            sc_cursor_mode(engine, 2)
            var input = SCInput()
            input.pointer = SCPoint(x: 600, y: 420)
            input.screen = SCDisplay(left: 0, top: 0, width: 1280, height: 800)
            input.scale = 1
            var options = sc_defaults()
            options.speed = speed
            options.idleDelay = 60
            let jump = NewYearSparkles.jump
            var action = NewYearSparkles.waiting
            var poses = [Double]()
            var soundboard = SCTrickSound()
            var cues = [Int32]()
            for i in -30...220 {
                let previous = sc_trick_active(engine)
                if i == 0 { sc_trick(engine, jump, -1) }
                input.now += 1.0 / 60
                _ = sc_step(engine, options, input)
                guard i >= 0 else { continue }
                action.advance(picked: i == 0 ? jump : nil, previous: previous,
                               playing: sc_trick_active(engine), allowed: true)
                let t = action.phase(engine)
                let cue = sc_sound_trick(engine, &soundboard)
                if cue > 0 { cues.append(cue) }
                if let t {
                    XCTAssertEqual(t, soundboard.phase)
                    XCTAssertGreaterThan(t, poses.last ?? -1)
                    poses.append(t)
                }
            }
            XCTAssertEqual(action, .off)
            XCTAssertEqual(Double(poses.count), sc_trick_seconds(jump) * 60 / speed, accuracy: 1)
            XCTAssertEqual(cues, [SCFXLeap, SCFXTwinkle, SCFXLand].map { Int32($0.rawValue) })
        }
    }

    func testBurstReusesLayersAndClearsWithoutInput() {
        let view = JumpSparks(frame: CGRect(x: 0, y: 0, width: 320, height: 240))
        let head = CGPoint(x: 160, y: 110)
        for _ in 0..<3 {
            view.show(phase: 0.53, head: head, tile: 150)
            XCTAssertFalse(view.isHidden)
            XCTAssertNil(view.hitTest(head))
            XCTAssertEqual(view.layer?.sublayers?.filter { !$0.isHidden }.count, 30)
            view.show(phase: 0.8, head: head, tile: 150)
            XCTAssertLessThanOrEqual(view.layer?.sublayers?.count ?? 0, 30)
            view.clear()
            XCTAssertTrue(view.isHidden)
        }
    }
}
