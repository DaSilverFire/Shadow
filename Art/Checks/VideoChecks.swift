import AppKit

@testable import ShadowMac

/// No media permissions, private windows or actual Now Playing session.
@MainActor enum VideoChecks {
    static func check() {
        for name in [
            "com.apple.Safari", "com.google.Chrome", "org.mozilla.firefox", "com.microsoft.edgemac",
            "com.apple.QuickTimePlayerX", "com.apple.TV", "org.videolan.vlc", "com.colliderli.iina",
        ] {
            precondition(FullscreenVideo.player(name))
        }
        for name in [
            "com.roblox.RobloxPlayer", "com.Roblox.RobloxStudio", "com.apple.Music",
            "com.apple.Safari.other",
        ] {
            precondition(!FullscreenVideo.player(name))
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
