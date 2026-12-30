import CoreAudio
import XCTest

@testable import ShadowMac

final class MusicWatchTests: XCTestCase {
    // Virtual time, simulated process properties and listener failures.
    // These tests neither start a player nor connect to Core Audio.
    private final class Fixture {
        typealias Key = MusicWatch.Selector
        let system = AudioObjectID(kAudioObjectSystemObject)
        let player: AudioObjectID = 27
        let listKey = kAudioHardwarePropertyProcessObjectList
        let inputKey = kAudioProcessPropertyIsRunningInput
        let outputKey = kAudioProcessPropertyIsRunningOutput
        var now = 0.0
        var ids: Set<AudioObjectID>? = [27]
        var names: [AudioObjectID: String] = [27: "com.apple.Music"]
        var output: [AudioObjectID: Bool] = [27: true]
        var input: [AudioObjectID: Bool] = [27: false]
        var disabled = Set<Key>()
        var active: [AudioObjectID: [Key: () -> Void]] = [:]
        var additions = 0, removals = 0, surveys = 0
        var changes = [Bool]()
        var timer: (time: Double, action: () -> Void)?
        lazy var session = MusicWatch.Session(backend) { [unowned self] in changes.append($0) }
        var backend: MusicWatch.Backend {
            MusicWatch.Backend(
                now: { [unowned self] in now },
                after: { [unowned self] delay, action in
                    XCTAssertNil(timer)
                    timer = (now + delay, action)
                    return { [unowned self] in timer = nil }
                },
                list: { [unowned self] in surveys += 1; return ids },
                bundle: { [unowned self] in names[$0] },
                flag: { [unowned self] id, key in
                    XCTAssertTrue(key == inputKey || key == outputKey)
                    return key == inputKey ? input[id] : output[id]
                },
                listen: { [unowned self] id, key, action in
                    guard !disabled.contains(key) else { return nil }
                    XCTAssertNil(active[id]?[key])
                    active[id, default: [:]][key] = action
                    additions += 1
                    return { [unowned self] in
                        XCTAssertNotNil(active[id]?.removeValue(forKey: key))
                        removals += 1
                    }
                }, browser: { BrowserApps.matches($0, registered: BrowserApps.families.union(["test.fixture.browser"])) })
        }
        func advance(_ duration: Double) {
            let end = now + duration
            var events = 0
            while let deadline = timer, deadline.time <= end {
                events += 1
                precondition(events < 1000)
                timer = nil
                now = deadline.time
                deadline.action()
            }
            now = end
        }
        func fire(_ key: Key, id: AudioObjectID? = nil) {
            let callback = active[id ?? system]?[key]
            XCTAssertNotNil(callback)
            callback?()
        }
        func finish() {
            session.stop()
            XCTAssertNil(timer)
            XCTAssertEqual(additions, removals)
        }
    }

    func testWebPlayerHelpers() {
        for name in ["com.apple.WebKit.GPU", "com.apple.WebKit.WebContent", "com.apple.Safari.WebApp.123",
                     "com.apple.SafariTechnologyPreview", "com.google.Chrome.beta.helper.renderer",
                     "org.chromium.Chromium.helper", "com.brave.Browser.nightly.helper", "org.mozilla.firefox",
                     "com.microsoft.edgemac.Dev.helper", "com.kagi.kagimacOS.RC", "app.zen-browser.zen",
                     "com.apple.Music", "com.spotify.client", "org.videolan.vlc"] {
            XCTAssertTrue(MusicWatch.isPlayer(name, browser: { BrowserApps.matches($0, registered: BrowserApps.families) }), name)
        }
        for name in ["", "com.apple.MusicNotes", "com.google.ChromeRemoteDesktop", "com.apple.WebKit.Networking",
                     "com.hnc.Discord", "com.bitgapp.eqmac", "com.apple.FaceTime", "us.zoom.xos"] {
            XCTAssertFalse(MusicWatch.isPlayer(name, browser: { BrowserApps.matches($0, registered: BrowserApps.families) }), name)
        }
    }

    func testBraveWebAndRegisteredBrowserHelpers() {
        for bundle in ["com.brave.Browser", "com.brave.Browser.helper", "com.brave.Browser.beta.helper.gpu",
                       "com.brave.Browser.Dev.helper.renderer", "com.brave.Browser.nightly.helper",
                       "test.fixture.browser", "test.fixture.browser.helper.renderer"] {
            let f = Fixture()
            f.names[f.player] = bundle
            f.session.start()
            f.advance(2.51)
            XCTAssertEqual(f.changes, [true], bundle)
            f.finish()
        }
    }

    func testUnrelatedProcessChurnDoesNotStarveStartOrStop() {
        let f = Fixture()
        f.session.start()
        f.names[42] = "com.hnc.Discord"
        for pass in 0...1 {
            if pass == 1 {
                f.output[f.player] = false
                f.fire(f.outputKey, id: f.player)
            }
            for n in 0..<27 {
                f.ids = n.isMultiple(of: 2) ? [f.player, 42] : [f.player]
                f.fire(f.listKey)
                f.advance(0.1)
            }
            XCTAssertEqual(f.changes, pass == 0 ? [true] : [true, false])
        }
        XCTAssertNil(f.active[42])
        f.finish()
    }

    func testChimesAndShortGapsStayQuiet() {
        let f = Fixture()
        f.session.start()
        f.advance(1)
        f.output[f.player] = false
        f.fire(f.outputKey, id: f.player)
        f.advance(4)
        XCTAssertTrue(f.changes.isEmpty)
        f.output[f.player] = true
        f.fire(f.outputKey, id: f.player)
        f.advance(2.49)
        XCTAssertTrue(f.changes.isEmpty)
        f.advance(0.2)
        XCTAssertEqual(f.changes, [true])
        f.output[f.player] = false
        f.fire(f.outputKey, id: f.player)
        f.advance(1)
        f.output[f.player] = true
        f.fire(f.outputKey, id: f.player)
        f.advance(4)
        XCTAssertEqual(f.changes, [true])
        f.finish()
    }

    func testInputAloneVetoesAndRestartsBravePlayback() {
        let f = Fixture()
        f.names[f.player] = "com.brave.Browser.helper"
        f.input[f.player] = true
        f.session.start()
        f.advance(5)
        XCTAssertTrue(f.changes.isEmpty)
        for value in [false, true, false] {
            f.input[f.player] = value
            f.fire(f.inputKey, id: f.player)
            f.advance(2.6)
            XCTAssertEqual(f.changes.last, !value)
        }
        XCTAssertEqual(f.changes, [true, false, true])
        f.finish()
    }

    func testIndependentPlayersAndRemovedProcessListeners() {
        let f = Fixture()
        f.input[f.player] = true
        f.ids = [f.player, 42]
        f.names[42] = "com.apple.WebKit.GPU"
        f.input[42] = false
        f.output[42] = true
        f.session.start()
        f.advance(2.51)
        XCTAssertEqual(f.changes, [true])
        f.ids = [f.player]
        f.fire(f.listKey)
        f.advance(0.1)
        XCTAssertTrue(f.active[42]?.isEmpty == true)
        XCTAssertEqual(f.removals, 2)
        f.advance(2.5)
        XCTAssertEqual(f.changes, [true, false])
        f.finish()
    }

    func testMissingListBundleAndFlagsRecoverWithoutEvents() {
        let f = Fixture()
        f.ids = nil
        f.names[f.player] = nil
        f.input[f.player] = nil
        f.output[f.player] = nil
        f.session.start()
        f.ids = [f.player]
        f.advance(0.4)
        f.names[f.player] = ""
        f.advance(0.8)
        f.names[f.player] = "com.brave.Browser.helper"
        f.advance(1.5)
        f.output[f.player] = true
        f.advance(4)
        XCTAssertTrue(f.changes.isEmpty)
        f.input[f.player] = false
        f.advance(5)
        XCTAssertEqual(f.changes, [true])
        f.ids = nil
        f.fire(f.listKey)
        f.advance(0.22)
        XCTAssertNotNil(f.active[f.player]?[f.outputKey])
        f.ids = [f.player]
        f.advance(3)
        XCTAssertEqual(f.changes, [true])
        f.finish()
    }

    func testPollingSurvivesFailedSubscriptionsAndSilentDeviceChanges() {
        let f = Fixture()
        f.disabled = [f.listKey, f.outputKey, f.inputKey]
        f.session.start()
        f.advance(3)
        XCTAssertEqual(f.changes, [true])
        f.disabled = []
        f.advance(2)
        XCTAssertNotNil(f.active[f.player]?[f.inputKey])
        f.output[f.player] = false
        f.advance(8)
        XCTAssertEqual(f.changes, [true, false])
        f.output[f.player] = true
        f.fire(kAudioHardwarePropertyDefaultOutputDevice)
        f.advance(2.7)
        XCTAssertEqual(f.changes, [true, false, true])
        f.output[f.player] = false
        f.fire(kAudioHardwarePropertyDefaultSystemOutputDevice)
        f.advance(2.7)
        XCTAssertEqual(f.changes, [true, false, true, false])
        f.finish()
    }

    func testRestartRebindsReusedIDsAndCoalescesBurst() {
        let f = Fixture()
        f.session.start()
        let count = f.additions
        for _ in 0..<500 { f.fire(f.listKey) }
        f.fire(kAudioHardwarePropertyServiceRestarted)
        f.advance(0.09)
        XCTAssertEqual(f.surveys, 2)
        XCTAssertEqual(f.removals, count)
        XCTAssertEqual(f.additions, 2 * count)
        f.advance(2.42)
        XCTAssertEqual(f.changes, [true])
        f.names[f.player] = "com.apple.FaceTime"
        f.fire(f.listKey)
        f.advance(2.61)
        XCTAssertEqual(f.changes, [true, false])
        XCTAssertTrue(f.active[f.player]?.isEmpty == true)
        f.finish()
    }

    func testStopDropsAlreadyDeliveredWork() {
        let f = Fixture()
        f.session.start()
        let old = f.active[f.player]?[f.outputKey]
        let stale = f.timer?.action
        f.finish()
        old?()
        stale?()
        f.advance(20)
        f.finish()
        XCTAssertEqual(f.surveys, 1)
        XCTAssertTrue(f.changes.isEmpty)
    }

    func testStopDoesNotWaitForCoreAudioOrPublishAfterwards() {
        let started = DispatchSemaphore(value: 0)
        let released = DispatchSemaphore(value: 0)
        let cleaned = expectation(description: "Removed system subscriptions")
        cleaned.expectedFulfillmentCount = 4
        let watch = MusicWatch(make: { _ in
            MusicWatch.Backend(
                now: { 0 }, after: { _, _ in {} },
                list: {
                    XCTAssertFalse(Thread.isMainThread)
                    started.signal()
                    XCTAssertEqual(released.wait(timeout: .now() + 2), .success)
                    return []
                }, bundle: { _ in nil }, flag: { _, _ in nil },
                listen: { _, _, _ in
                    XCTAssertFalse(Thread.isMainThread)
                    return { cleaned.fulfill() }
                })
        }, changed: { XCTFail("Delivered after stop") })
        XCTAssertEqual(started.wait(timeout: .now() + 2), .success)
        watch.stop()
        watch.stop()
        released.signal()
        wait(for: [cleaned], timeout: 3)
        XCTAssertFalse(watch.playing)
    }
}
