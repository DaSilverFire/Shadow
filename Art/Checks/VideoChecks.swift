import AppKit

@testable import ShadowMac

/// No media permissions, private windows or actual Now Playing session.
@MainActor enum VideoChecks {
    static func check() {
        // Use a fixed handler set. Never consult this Mac's default browser.
        let browsers = BrowserApps.families.union(["org.example.surf", "org.example.surf"])
        for browser in browsers {
            precondition(FullscreenVideo.player(browser.uppercased(), registered: browsers))
        }
        for name in [
            "com.apple.Safari", "com.google.Chrome", "org.mozilla.firefox", "com.microsoft.edgemac",
            "com.apple.QuickTimePlayerX", "com.apple.TV", "org.videolan.vlc", "com.colliderli.iina",
            "com.google.Chrome.dev", "com.google.Chrome.helper.renderer", "com.apple.WebKit.WebContent",
            "com.brave.Browser", "com.brave.Browser.helper", "com.brave.Browser.helper.renderer",
            "com.brave.Browser.nightly", "com.microsoft.edgemac.Canary", "app.zen-browser.zen",
            "org.example.Surf", "org.example.surf.helper.renderer", "org.example.surf.plugin-container",
        ] {
            precondition(FullscreenVideo.player(name, registered: browsers))
        }
        for name in [
            "com.roblox.RobloxPlayer", "com.Roblox.RobloxStudio", "com.apple.Music",
            "com.apple.Safari.other", "local.player.helper.renderer", "com.google.Chrome.not-a-helper",
            "com.brave.Browser.other", "org.example.surfer", "org.example.surf.helperExtra",
        ] {
            precondition(!FullscreenVideo.player(name, registered: browsers))
        }
        let screens = [
            CGRect(x: 0, y: 0, width: 1728, height: 1117),
            CGRect(x: -1200, y: -155, width: 1200, height: 1500),
        ]
        let one = ScreenPlan.Window(id: 1, owner: 23, layer: 0, frame: screens[0])
        let two = ScreenPlan.Window(id: 2, owner: 41, layer: 0, frame: screens[1])
        let plain = ScreenPlan.Window(id: 3, owner: 42, layer: 0, frame: screens[1])
        let smaller = ScreenPlan.Window(
            id: 4, owner: 23, layer: 0, frame: screens[0].insetBy(dx: 0, dy: 15))
        func candidates(_ rows: [ScreenPlan.Window]) -> [FullscreenVideo.Surface] {
            FullscreenVideo.candidates(rows, screens: screens, matches: { $0 == 23 || $0 == 41 })
        }
        precondition(candidates([smaller, plain, two]).isEmpty)
        let floating = ScreenPlan.Window(id: 5, owner: 23, layer: 1, frame: screens[1])
        let raised = ScreenPlan.Window(id: 6, owner: 41, layer: 26, frame: screens[1])
        let utility = ScreenPlan.Window(id: 7, owner: 68, layer: 27, frame: screens[1])
        let scaled = ScreenPlan.Window(id: 8, owner: 23, layer: 0, frame: screens[1].insetBy(dx: 3, dy: 3))
        let maximized = ScreenPlan.Window(id: 9, owner: 23, layer: 0,
            frame: CGRect(x: 0, y: 24, width: screens[0].width, height: screens[0].height-24))
        precondition(candidates([maximized, utility, plain, two]).isEmpty)
        precondition(candidates([scaled]).first?.window == scaled.id)
        precondition(candidates([floating, plain]).first?.window == floating.id)
        precondition(candidates([utility, raised, plain]).first?.window == raised.id)
        precondition(candidates([utility]).isEmpty)
        let belowCamera = ScreenPlan.Window(id: 10, owner: 23, layer: 1,
            frame: CGRect(x: -1200, y: -117, width: 1200, height: 1462))
        let short = ScreenPlan.Window(id: 11, owner: 23, layer: 1,
            frame: CGRect(x: -1200, y: -117, width: 1200, height: 1400))
        let safeRows = [short, belowCamera]
        precondition(candidates(safeRows).isEmpty)
        var lookups = 0
        let identity = FullscreenVideo.candidates([one]+safeRows, screens: screens, topInsets: [0,38]) {
            pid in lookups += 1
            return pid == 23
        }
        precondition(identity.map(\.window) == [1,10] && lookups == 1)
        precondition(FullscreenVideo.candidates(safeRows, screens: screens, topInsets: [38,0],
                                              matches: { _ in true }).isEmpty)
        precondition(!FullscreenVideo.covers(screens[0], with: maximized.frame, topInset: 38))
        let pair = candidates([one, two])
        precondition(pair.count == 2 && pair[0].pid == 23 && pair[1].pid == 41)
        var video = FullscreenVideo()
        typealias Reading = FullscreenVideo.Evidence
        let first = pair[0]
        let second = pair[1]
        func tick(_ report: FullscreenVideo.Report, _ now: Double, awake: Bool = false)
            -> FullscreenVideo.Decision
        {
            video.apply(
                [
                    Reading(surface: first, report: report, displayAwake: awake),
                    Reading(surface: second, report: .playing),
                ], now: now)
        }
        precondition(tick(.unknown, 0).blocked == [0, 1])
        precondition(tick(.paused, 1).paused.isEmpty && tick(.paused, 3).paused.isEmpty)
        precondition(tick(.playing, 4).blocked == [0, 1])
        precondition(tick(.paused, 5, awake: true).blocked == [0, 1])
        precondition(tick(.paused, 6).blocked == [0, 1])
        let pause = tick(.paused, 6.5)
        precondition(pause.paused == [0] && pause.blocked == [1])
        precondition(pause.activeDisplay(for: 23, pointer: 0) == nil)
        precondition(pause.activeDisplay(for: 23, pointer: 1) == 1)
        precondition(pause.activeDisplay(for: 41, pointer: 0) == 1)
        precondition(pause.activeDisplay(for: 99, pointer: 0) == nil)
        precondition(tick(.playing, 6.51).blocked == [0, 1])
        _ = tick(.paused, 7)
        precondition(tick(.paused, 8).paused == [0])
        precondition(tick(.unknown, 8.1).blocked == [0, 1])
        precondition(tick(.paused, 8.2).blocked == [0, 1])
        precondition(tick(.paused, 8.8).blocked == [0, 1])
        stalledPlayer(first, window: one, screens: screens)
        // A pause in one browser tab cannot release two full-screen windows.
        let another = FullscreenVideo.Surface(pid: first.pid, window: 86, display: 1)
        for i in 0...3 {
            let same = video.apply(
                [
                    Reading(surface: first, report: .paused),
                    Reading(surface: another, report: .paused),
                ], now: 9 + Double(i))
            precondition(same.blocked == [0, 1] && same.paused.isEmpty)
        }
        let ended = video.apply([], now: 13)
        precondition(ended == FullscreenVideo.Decision())
        let replaced = FullscreenVideo.Surface(pid: 23, window: 91, display: 0)
        for i in 0...2 {
            let new = video.apply([Reading(surface: replaced, report: .paused)], now: 14 + Double(i))
            precondition(new.blocked == [0])
        }
        // A stable pause is scoped to one exact window on one display.
        var swap = FullscreenVideo()
        _ = swap.apply([Reading(surface: first, report: .playing)], now: 0)
        _ = swap.apply([Reading(surface: first, report: .paused)], now: 1)
        precondition(swap.apply([Reading(surface: first, report: .paused)], now: 1.4).paused == [0])
        precondition(swap.apply([Reading(surface: replaced, report: .paused)], now: 1.5).blocked == [0])
        precondition(swap.apply([Reading(surface: replaced, report: .paused)], now: 2).blocked == [0])
        precondition(swap.apply([Reading(surface: replaced, report: .unknown)], now: 3).blocked == [0])
        transitions(screens: screens)
        let name = "local.shadowcat.videotests." + UUID().uuidString
        let store = UserDefaults(suiteName: name)!
        defer { store.removePersistentDomain(forName: name) }
        let prefs = Preferences(store: store)
        let id = "com.apple.Safari"
        func route(_ guardOn: Bool, _ paused: Bool = false, _ game: Bool = false) -> DesktopRoute {
            DesktopRoute.choose(
                prefs, sleeping: false, identifier: id, detectedGame: game, customPointer: true,
                fullscreen: true, avoidVideo: guardOn, pausedVideo: paused)
        }
        for full in [true, false] {
            prefs.roaming.fullscreen = full
            for mode in GameMode.allCases {
                prefs.gameMode = mode
                for cursor in GamePointer.allCases {
                    prefs.follow(FollowedApp(id: id, name: "Browser", cursor: cursor)!)
                    for game in [true, false] {
                        let hidden = route(true, false, game)
                        precondition(
                            hidden.reason == .video && !hidden.allowsEdgePlay
                                && hidden.pointerMode(prefs) == 0)
                        precondition(!hidden.inGame && hidden.follower == nil)
                        precondition(route(false, true, game).follower == cursor)
                    }
                    prefs.stopFollowing(id)
                    precondition(route(false, true).reason == .active)
                }
            }
        }
        prefs.enabled = false
        precondition(route(true).reason == .disabled)
        print(
            "Video • both displays, focus changes, playing, delayed pause, resume, stale state, unknown state, exclusions and per-app safety"
        )
    }

    /// Simulated surfaces only. The worker sees no real applications or
    /// media. Each fixture is advanced by a new request from the main loop.
    private static func transitions(screens: [CGRect]) {
        typealias Row = ScreenPlan.Window
        let first = Row(id: 71, owner: 11, layer: 26, frame: screens[1])
        let second = Row(id: 82, owner: 12, layer: 1, frame: screens[1])
        let rows: [[Row]?] = [[], [first], nil, [], [second], [second], [], []]
        var index = 0, delivered = 0
        let source = ScreenSurvey(inspect: {
            precondition(!Thread.isMainThread)
            defer { index += 1 }
            return rows[min(index, rows.count-1)]
        }, playback: { windows, screens in
            FullscreenVideo.candidates(windows, screens: screens, matches: { _ in true }).map {
                FullscreenVideo.Evidence(surface: $0, report: $0.pid == 11 ? .playing : .unknown)
            }
        })
        defer { source.stop() }
        var history = [Set<Int>]()
        source.changed = { [weak source] _ in
            if let source { history.append(source.plan.movies.blocked) }
        }
        source.surveyed = { _, windows in
            precondition(windows.allSatisfy { $0.layer < 25 })
            delivered += 1
            return nil
        }
        func awaitScan(_ count: Int) {
            let deadline = Date(timeIntervalSinceNow: 2)
            while delivered < count && Date() < deadline {
                RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
            }
            precondition(delivered == count)
        }
        source.watch(11, on: screens)
        awaitScan(1)
        // Continuous hints must not continually reset the timer.
        source.lookAgain(after: 0.02)
        for _ in 0..<12 { source.lookAgain(after: 5) }
        awaitScan(2)
        precondition(source.plan.movies.blocked == [1] && source.plan.movies.player[1] == 11)
        source.watch(0, on: screens)
        // A nil inspection followed by one missing window cannot cause a
        // visible flash. A different PID/window then takes over the display.
        awaitScan(3)
        precondition(source.plan.movies.blocked == [1])
        source.lookAgain()
        awaitScan(4)
        precondition(source.plan.movies.player[1] == 12)
        source.watch(12, on: screens)
        awaitScan(5)
        precondition(source.plan.movies.activeDisplay(for: 12, pointer: 0) == 1)
        source.lookAgain()
        awaitScan(6)
        precondition(source.plan.movies.blocked == [1])
        awaitScan(7)
        precondition(source.plan.movies == FullscreenVideo.Decision())
        precondition(history.last == [] && history.dropLast().allSatisfy { $0 == [1] })
        source.changed = nil
        print("Fullscreen • raised layers, coalesced hints, failed sample, surface gap, focus change and confirmed exit")
    }

    /// A delayed callback must not let a stale pause outlive the player.
    private static func stalledPlayer(
        _ key: FullscreenVideo.Surface, window: ScreenPlan.Window, screens: [CGRect]
    ) {
        var step = 0
        let entered = DispatchSemaphore(value: 0)
        let finish = DispatchSemaphore(value: 0)
        let source = ScreenSurvey(
            inspect: { [window] },
            playback: { _, _ in
                step += 1
                if step == 4 {
                    entered.signal()
                    _ = finish.wait(timeout: .now() + 4)
                }
                return [FullscreenVideo.Evidence(surface: key, report: step == 1 ? .playing : .paused)]
            })
        func awaitState(_ condition: () -> Bool) -> Bool {
            let until = Date(timeIntervalSinceNow: 3.4)
            while Date() < until {
                if condition() { return true }
                RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
            }
            return false
        }
        source.watch(key.pid, on: screens)
        precondition(awaitState { source.plan.movies.paused.contains(key.display) })
        precondition(awaitState { entered.wait(timeout: .now()) == .success })
        precondition(awaitState { source.plan.movies.blocked.contains(key.display) })
        finish.signal()
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.64))
        precondition(source.plan.movies.paused.isEmpty && source.plan.movies.blocked == [key.display])
        source.stop()
        print("A blocked playback query expired the old pause and a late answer could not revive it")
    }
}
