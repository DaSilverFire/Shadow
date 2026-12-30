import CoreAudio
import XCTest

@testable import ShadowMac

/// Only fake stages, a monotonic clock and in-memory selections. These tests
/// do not attach a process, start a device or request system audio access.
final class BeatLifecycleTests: XCTestCase {
    func testStopDuringApprovalCannotStartIO() {
        let lease = BeatLease()
        var stages = [String]()
        let result = lease.install([
            {
                stages.append("approval")
                // Music is disabled while the permission sheet is pending.
                lease.revoke()
                return noErr
            },
            { stages.append("format"); return noErr },
            { stages.append("start"); return noErr },
        ])
        XCTAssertEqual(result, .cancelled)
        XCTAssertEqual(stages, ["approval"])
        XCTAssertFalse(lease.acceptsBuffer)
    }

    func testCancellationBetweenEveryHardwareStage() {
        for cancelledAt in -1..<5 {
            let lease = BeatLease()
            if cancelledAt < 0 { lease.revoke() }
            var visited = [Int]()
            let operations: [() -> OSStatus] = (0..<5).map { stage in
                {
                    visited.append(stage)
                    if stage == cancelledAt { lease.revoke() }
                    return noErr
                }
            }
            XCTAssertEqual(lease.install(operations), .cancelled)
            XCTAssertEqual(visited, Array(0..<(cancelledAt + 1)))
            lease.revoke()
            XCTAssertFalse(lease.acceptsBuffer)
        }
    }

    func testOldLeaseCannotProcessAfterSourceChange() {
        let first = BeatLease()
        XCTAssertEqual(first.install([{ noErr }]), .ready)
        XCTAssertTrue(first.acceptsBuffer)
        first.revoke()
        let replacement = BeatLease()
        XCTAssertEqual(replacement.install([{ noErr }]), .ready)
        XCTAssertTrue(replacement.acceptsBuffer)
        XCTAssertFalse(first.acceptsBuffer)
    }

    func testKnownTransientFailuresRecoverWithoutAnOutputChange() {
        for code in [kAudioHardwareBadObjectError, kAudioHardwareBadDeviceError, kAudioHardwareNotRunningError] {
            for stage in 0..<5 {
                var recovery = BeatRecovery()
                let lease = BeatLease()
                var calls = 0
                let operations: [() -> OSStatus] = (0..<5).map { index in
                    { calls += 1; return stage == index ? code : noErr }
                }
                let failure = lease.install(operations)
                XCTAssertEqual(failure, .retry)
                XCTAssertEqual(calls, stage + 1)
                recovery.failed(failure, now: 5)
                XCTAssertFalse(recovery.blocked)
                XCTAssertTrue(recovery.waiting)
                XCTAssertFalse(recovery.due(at: 5.74))
                XCTAssertTrue(recovery.due(at: 5.75))
                XCTAssertFalse(recovery.due(at: 5.76))
                XCTAssertEqual(lease.install([{ noErr }]), .ready)
                XCTAssertFalse(recovery.waiting)
            }
        }
    }

    func testDenialsAndUnknownResultsNeverReopenOnRouteChanges() {
        for code in [kAudioDevicePermissionsError, kAudioHardwareIllegalOperationError,
                     kAudioHardwareUnspecifiedError, -54] {
            var recovery = BeatRecovery()
            let result = BeatLease().install([{ code }])
            XCTAssertEqual(result, .blocked)
            recovery.failed(result, now: 0)
            for instant in [0.32, 4, 12, 60, 120] {
                recovery.routeChanged()
                XCTAssertTrue(recovery.blocked)
                XCTAssertFalse(recovery.waiting)
                XCTAssertFalse(recovery.due(at: instant))
            }
        }
    }

    func testRetryBudgetAndRecoveryOnActualCallbacks() {
        var recovery = BeatRecovery()
        var t = 0.0
        for wait in [0.75, 1.5, 3] {
            recovery.failed(.retry, now: t)
            t += wait
            XCTAssertFalse(recovery.due(at: t - 0.01))
            XCTAssertTrue(recovery.due(at: t))
        }
        recovery.failed(.retry, now: t)
        XCTAssertFalse(recovery.waiting)
        XCTAssertFalse(recovery.due(at: 3600))
        recovery.routeChanged()
        recovery.failed(.retry, now: 3600)
        XCTAssertTrue(recovery.due(at: 3600.75))
        XCTAssertFalse(recovery.stalled(at: 3601, started: 3600.75, callback: 3600.95))
        recovery.failed(.retry, now: 3602)
        XCTAssertTrue(recovery.due(at: 3602.75))
    }

    func testSilenceIsNotAStall() {
        var recovery = BeatRecovery()
        XCTAssertFalse(recovery.stalled(at: 102.99, started: 100, callback: nil))
        XCTAssertTrue(recovery.stalled(at: 103, started: 100, callback: nil))
        for tick in 1...200 {
            let t = 103 + Double(tick) * 0.32
            XCTAssertFalse(recovery.stalled(at: t, started: 103, callback: t - 0.05))
        }
        XCTAssertTrue(recovery.stalled(at: 170, started: 103, callback: 167))
    }

    func testPlayerOptInIsExplicitAndNamed() throws {
        let player = try XCTUnwrap(FollowedApp(id: "test.example.browser", name: "Browser"))
        let other = try XCTUnwrap(FollowedApp(id: "test.example.other", name: "Other"))
        var config = GameRhythm()
        config.player = player
        let stored = try JSONDecoder().decode(GameRhythm.self, from: JSONEncoder().encode(config))
        XCTAssertNil(stored.playerAutomatic)
        XCTAssertFalse(stored.detectsBeats(in: player))
        config.playerAutomatic = false
        XCTAssertFalse(config.detectsBeats(in: player))
        config.playerAutomatic = true
        XCTAssertTrue(config.detectsBeats(in: player))
        XCTAssertFalse(config.detectsBeats(in: other))
        config.player = nil
        XCTAssertFalse(config.detectsBeats(in: player))
    }
}
