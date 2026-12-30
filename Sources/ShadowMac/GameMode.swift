import Foundation

/// A cursor choice must belong to a specific app.
enum GamePointer: String, Codable, CaseIterable {
    case game, dot
    var title: String { self == .game ? "App cursor" : "My dot" }
    var symbol: String { self == .game ? "cursorarrow" : "circle.inset.filled" }
    func mode(pinned: Bool) -> Int32 {
        self == .game ? 0 : (pinned ? 1 : 2)
    }
}

struct FollowedApp: Codable, Equatable, Identifiable {
    let id: String
    let name: String
    var cursor: GamePointer = .game

    init?(id: String, name: String, cursor: GamePointer = .game) {
        guard !id.isEmpty, id != Bundle.main.bundleIdentifier else { return nil }
        self.id = id
        self.name = name.isEmpty ? id : name
        self.cursor = cursor
    }
    init?(url: URL) {
        guard url.pathExtension.lowercased() == "app",
            let id = Bundle(url: url)?.bundleIdentifier
        else { return nil }
        self.init(id: id, name: url.deletingPathExtension().lastPathComponent)
    }
}

/// Every unlisted game gets a safe default. Following a cursor is never
/// a global setting and is never inferred from the game detection list.
enum GameMode: String, CaseIterable {
    case away, crosshair
    var title: String { self == .away ? "Free Roam" : "Crosshair" }
    var detail: String {
        switch self {
        case .away: return "Play on a spare display or wait offscreen."
        case .crosshair: return "Stay still at your chosen spot in games."
        }
    }
    var symbol: String { self == .away ? "display.2" : "scope" }
}

extension GameSight {
    var mode: GameMode {
        get { enabled ? .crosshair : .away }
        set { enabled = newValue == .crosshair }
    }
    mutating func resetDesign() {
        var fresh = GameSight()
        fresh.enabled = enabled
        fresh.games = games
        self = fresh
    }
}

struct DesktopRoute: Equatable {
    var reason: Suspension
    var follower: GamePointer?
    var inGame = false
    var drawing = false

    var allowsEdgePlay: Bool { reason == .active && follower == nil }
    func pointerMode(_ prefs: Preferences) -> Int32 {
        guard reason == .active else { return 0 }
        return follower?.mode(pinned: prefs.pinned) ?? (prefs.pointerTheme == nil ? prefs.pointerMode : 2)
    }
    static func choose(
        _ prefs: Preferences, sleeping: Bool, identifier: String?, detectedGame: Bool, customPointer: Bool,
        fullscreen: Bool = false, avoidVideo: Bool = false, pausedVideo: Bool = false
    ) -> DesktopRoute {
        if !prefs.enabled { return DesktopRoute(reason: .disabled) }
        if sleeping { return DesktopRoute(reason: .screen) }
        if avoidVideo { return DesktopRoute(reason: .video) }
        guard let identifier else { return DesktopRoute(reason: .active) }
        if prefs.exclusions[identifier] != nil { return DesktopRoute(reason: .excluded) }
        let game = detectedGame || prefs.gameSight.games[identifier] != nil
        // These Apple surfaces are part of normal desktop use, even when
        // they cover the screen. Respect the user's pointer mode and theme.
        // Only an identified live selector may take the guide route.
        if !game && (Surroundings.captureTool(identifier) || PointerGuide.desktopSurface(identifier)
                     || PointerGuide.permissionOwner(identifier)) {
            return DesktopRoute(reason: .active)
        }
        if prefs.pointerTheme != nil {
            // Never substitute a pointer for a game's sight or a precision tool.
            if game { return DesktopRoute(reason:.game,inGame:true) }
            if customPointer { return DesktopRoute(reason:.ownCursor) }
            if fullscreen && !pausedVideo && prefs.roaming.fullscreen { return DesktopRoute(reason:.fullscreen) }
            if ArtToolWatch.recognizes(identifier) || prefs.extraDrawingApps[identifier] != nil {
                return DesktopRoute(reason:.active,follower:.game)
            }
            return DesktopRoute(reason:.active)
        }
        // Art programs own their precision cursor, even on a full-screen canvas.
        // Keep app exclusions, game safety, video protection and explicit cursor choices.
        if !game, !identifier.isEmpty, prefs.drawingMode != .off,
           ArtToolWatch.recognizes(identifier) || prefs.extraDrawingApps[identifier] != nil {
            return DesktopRoute(reason: .active, follower: prefs.followedApps[identifier]?.cursor ?? .game,
                                drawing: true)
        }
        if !identifier.isEmpty, let rule = prefs.followedApps[identifier] {
            return DesktopRoute(reason: .active, follower: rule.cursor, inGame: game)
        }
        if game { return DesktopRoute(reason: .game, inGame: true) }
        if pausedVideo { return DesktopRoute(reason: .active) }
        if fullscreen && prefs.roaming.fullscreen { return DesktopRoute(reason: .fullscreen) }
        if customPointer { return DesktopRoute(reason: .ownCursor) }
        return DesktopRoute(reason: .active)
    }
}
