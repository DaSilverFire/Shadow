import AppKit

@testable import ShadowMac

/// Never acquires the real pointer, launches a game or touches a user's settings.
@MainActor enum GameModeChecks {
    static func check() {
        for mode in GameMode.allCases {
            precondition(NSImage(systemSymbolName: mode.symbol, accessibilityDescription: nil) != nil)
        }
        for scale in [SizeGuide.pet, .dot, .inner, .sight, .beam, .ink] {
            precondition(Set(scale.labels).count == scale.stops.count)
            precondition(scale.stops == scale.stops.sorted())
            for (i, stop) in scale.stops.enumerated() {
                precondition(scale.index(for: stop) == i)
            }
            var prior = 0
            for x in stride(from: scale.range.lowerBound, through: scale.range.upperBound, by: 0.5) {
                let i = scale.index(for: x)
                precondition(i >= prior && scale.label(x) == scale.labels[i])
                prior = i
            }
        }

        let suite = "local.shadowcat.games.check.\(UUID().uuidString)"
        let defaults = UserDefaults(suiteName: suite)!
        defer { defaults.removePersistentDomain(forName: suite) }
        let id = "local.test.game"
        let prefs = Preferences(store: defaults)
        func route(_ game: Bool, _ custom: Bool = false, asleep: Bool = false) -> DesktopRoute {
            DesktopRoute.choose(
                prefs, sleeping: asleep, identifier: id, detectedGame: game, customPointer: custom)
        }

        precondition(prefs.gameMode == .away && prefs.gamePause)
        precondition(route(true).reason == .game && route(false, true).reason == .ownCursor)
        precondition(route(false).allowsEdgePlay)
        prefs.size = 94
        prefs.dotStyle.diameter = 13
        prefs.dotStyle.innerPercent = 70
        let original = prefs.gameSight.appearance
        var changes = 0
        prefs.onChange = { changes += 1 }
        for normal in [Int32(0), 1, 2] {
            prefs.pointerMode = normal
            for mode in GameMode.allCases {
                prefs.gameSight.games = [:]
                let old = prefs.gameMode
                changes = 0
                prefs.gameMode = mode
                precondition(changes == (mode == old ? 0 : 1), "One route per game selection")
                let desktop = route(false)
                precondition(desktop.pointerMode(prefs) == normal && desktop.reason == .active)
                let target = route(true)
                precondition(!target.allowsEdgePlay && target.inGame && target == route(true, true))
                precondition(
                    target.reason == .game && target.follower == nil && target.pointerMode(prefs) == 0)
                precondition(prefs.gameSight.enabled == (mode == .crosshair))
                let custom = route(false, true)
                precondition(custom.reason == .ownCursor && !custom.inGame && !custom.allowsEdgePlay)
                for cursor in GamePointer.allCases {
                    let roblox = FollowedApp(id: "com.roblox.RobloxPlayer", name: "Roblox", cursor: cursor)!
                    prefs.follow(roblox)
                    let test = Preferences(store: defaults)
                    precondition(test.followedList == [roblox])
                    func scope(_ name: String, _ game: Bool, _ full: Bool) -> DesktopRoute {
                        DesktopRoute.choose(
                            test, sleeping: false, identifier: name, detectedGame: game,
                            customPointer: true, fullscreen: full)
                    }
                    for full in [false, true] {
                        let player = scope(roblox.id, true, full)
                        precondition(player.reason == .active && player.follower == cursor && player.inGame)
                        precondition(
                            !player.allowsEdgePlay
                                && player.pointerMode(test) == cursor.mode(pinned: test.pinned))
                        precondition(scope(roblox.id, false, full).follower == cursor)
                        precondition(scope("local.test.shooter", true, full) == target)
                        precondition(scope("com.Roblox.RobloxStudio", false, full).follower == nil)
                        precondition(scope(roblox.id + ".other", false, full).follower == nil)
                    }
                    test.exclusions[roblox.id] = roblox.name
                    precondition(scope(roblox.id, true, true).reason == .excluded)
                    test.exclusions = [:]
                    test.enabled = false
                    precondition(scope(roblox.id, true, true).reason == .disabled)
                    test.enabled = true
                    prefs.stopFollowing(roblox.id)
                    precondition(Preferences(store: defaults).followedApps.isEmpty && route(true) == target)
                    precondition(route(false) == desktop)
                }
                prefs.gameSight.games[id] = "Test"
                precondition(route(false) == target && route(false, true) == target)
                prefs.exclusions[id] = "Excluded"
                precondition(route(false).reason == .excluded && route(true, true).follower == nil)
                precondition(route(true, asleep: true).reason == .screen)
                prefs.enabled = false
                precondition(route(true).reason == .disabled && route(false, true).pointerMode(prefs) == 0)
                prefs.enabled = true
                prefs.exclusions.removeAll()
                precondition(route(false) == target)
                let next = Preferences(store: defaults)
                precondition(
                    next.pointerMode == normal && next.gameMode == mode
                        && next.gameSight.games[id] == "Test")
                precondition(
                    next.size == 94 && next.dotStyle.diameter == 13 && next.dotStyle.innerPercent == 70)
                precondition(next.gameSight.appearance == original)
                precondition(
                    GameGate.reason(
                        application: .current, settings: next,
                        displayAsleep: false, ownCursor: true) == .active)
            }
        }
        let one = FollowedApp(id: "test.one", name: "Same title")!
        let two = FollowedApp(id: "test.two", name: "Same title", cursor: .dot)!
        prefs.follow(two)
        prefs.follow(one)
        prefs.gameSight.enabled = true
        prefs.gameSight.size = 45
        prefs.gameSight.resetDesign()
        precondition(prefs.gameMode == .crosshair && prefs.gameSight.size == 28)
        prefs.gameSight.enabled = false
        precondition(prefs.gameMode == .away && prefs.gameSight.games[id] == "Test")
        precondition(Preferences(store: defaults).followedList == [one, two])
        prefs.stopFollowing(one.id)
        precondition(Preferences(store: defaults).followedList == [two])
        prefs.stopFollowing(two.id)
        // Older versions offered a broad opt-in. Never convert it into
        // implicit consent for any app, including manually tagged games.
        for dot in [true, false] {
            defaults.set(dot, forKey: "cursorOnly")
            defaults.set(false, forKey: "gamePause")
            var old = GameSight(enabled: true, size: 32)
            old.games[id] = "Test"
            let data = try! JSONEncoder().encode(old)
            var record = try! JSONSerialization.jsonObject(with: data) as! [String: Any]
            record["follow"] = dot ? "dot" : "game"
            record["includeCustomPointers"] = true
            defaults.set(try! JSONSerialization.data(withJSONObject: record), forKey: "gameSight.v1")
            let legacy = Preferences(store: defaults)
            precondition(legacy.gameMode == .crosshair && legacy.gameSight.size == 32)
            legacy.gameSight.enabled = false
            precondition(legacy.gameMode == .away && legacy.followedList.isEmpty)
            precondition(legacy.gameSight.games[id] == "Test")
            precondition(Preferences(store: defaults).gameMode == .away)
        }
        print(
            "Named sizes, exact app selection, game fallback, exclusions, saved cursors and migration passed"
        )
    }
}
