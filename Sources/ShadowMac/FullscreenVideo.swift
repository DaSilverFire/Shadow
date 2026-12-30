import AppKit
import IOKit.pwr_mgt
import MediaPlayer

/// A player may keep the display awake through a pause, or never hold a
/// display assertion at all. Only a positive pause for the same process
/// and surface can let the pet back into a full-screen movie.
struct FullscreenVideo {
    struct Surface: Hashable {
        let pid: pid_t
        let window: UInt
        let display: Int
    }
    enum Report: Equatable { case playing, paused, unknown }
    struct Evidence {
        var surface: Surface
        var report: Report
        var displayAwake = false
    }
    struct Decision: Equatable {
        var blocked: Set<Int> = []
        var paused: Set<Int> = []
        var player: [Int: pid_t] = [:]
        var sampling: Double {
            if !paused.isEmpty { return 0.16 }
            return blocked.isEmpty ? 1.25 : 0.48
        }
        func activeDisplay(for process: pid_t?, pointer: Int?) -> Int? {
            if let pointer, blocked.contains(pointer) { return pointer }
            guard let process else { return nil }
            return blocked.filter { player[$0] == process }.min()
        }
    }
    private struct Seen {
        var played = false
        var since: Double?
    }
    private var last: [Surface: Seen] = [:]
    mutating func apply(_ input: [Evidence], now: Double) -> Decision {
        var decision = Decision()
        var next: [Surface: Seen] = [:]
        for observation in input {
            let key = observation.surface
            var state = last[key] ?? Seen()
            let sole = !input.contains { $0.surface != key && $0.surface.pid == key.pid }
            let pause = observation.report == .paused && state.played && sole && !observation.displayAwake
            if !sole || observation.report == .unknown { state.played = false }
            else if observation.report == .playing { state.played = true }
            if pause { state.since = state.since ?? now } else { state.since = nil }
            next[key] = state
            decision.player[key.display] = key.pid
            if let since = state.since, now - since >= 0.32 {
                decision.paused.insert(key.display)
            } else {
                decision.blocked.insert(key.display)
            }
        }
        last = next
        return decision
    }

    // Match exact app families only. A full-display player can belong to
    // a renderer helper, particularly during a browser Space transition.
    private static let players: Set<String> = [
        "com.apple.quicktimeplayerx", "com.apple.tv", "com.apple.dvdplayer", "com.apple.avkit.player",
        "com.colliderli.iina", "org.videolan.vlc", "io.mpv", "io.mpv.mpv", "tv.plex.desktop",
        "tv.plex.plexhtpc", "com.plexapp.plex", "tv.emby.embytheater", "org.xbmc.kodi",
    ]
    static func player(_ bundle: String, registered: Set<String>? = nil) -> Bool {
        if players.contains(bundle.lowercased()) { return true }
        if let registered { return BrowserApps.matches(bundle, registered: registered) }
        return BrowserApps.contains(bundle)
    }

    // Compare with the actual monitor, never its usable work area. Allow
    // a few points of rounding at scaled edges, not a missing menu bar.
    static func covers(_ display: CGRect, with frame: CGRect, topInset: CGFloat = 0) -> Bool {
        guard !display.isEmpty, !frame.isEmpty else { return false }
        let margin = min(5, max(2, min(display.width, display.height) * 0.004))
        let expanded = frame.insetBy(dx: -margin, dy: -margin)
        if expanded.contains(display) { return true }
        // A full-screen window may start immediately below the camera
        // housing. Require the actual hardware inset on this display and
        // all three other edges. A menu-bar estimate isn't equivalent.
        guard topInset.isFinite, topInset > 0, topInset < display.height * 0.15,
              abs(frame.minY - display.minY - topInset) <= margin else { return false }
        return expanded.contains(CGRect(x: display.minX, y: display.minY + topInset,
                                        width: display.width, height: display.height - topInset))
    }

    /// A maximized window can fit below the camera as closely as a movie.
    /// Remember a presentation only for the same visible surface on this
    /// display. Do not transfer it between tabs' replacement windows.
    struct Presentation {
        var foreground: pid_t?
        var presenting: pid_t?
        var confirmed: Set<Surface> = []

        mutating func update(_ evidence: [Evidence], rows: [ScreenPlan.Window], screens: [CGRect]) {
            confirmed = Set(evidence.compactMap { item in
                let key = item.surface
                guard screens.indices.contains(key.display),
                      let row = rows.first(where: { $0.id == key.window && $0.owner == key.pid }),
                      row.layer == 0, !FullscreenVideo.covers(screens[key.display], with: row.frame)
                else { return nil }
                return key
            })
        }
    }

    static func candidates(
        _ rows: [ScreenPlan.Window], screens: [CGRect], topInsets: [CGFloat] = [], presenting: pid_t? = nil,
        matches: (pid_t) -> Bool
    ) -> [Surface] {
        candidates(rows, screens: screens, topInsets: topInsets,
                   presentation: Presentation(foreground: presenting, presenting: presenting), matches: matches)
    }

    /// Called only by the survey worker. The first full-size normal window
    /// on each display wins. Background displays count even in another app.
    static func candidates(
        _ rows: [ScreenPlan.Window], screens: [CGRect], topInsets: [CGFloat],
        presentation: Presentation, sameApp: (pid_t, pid_t) -> Bool = { $0 == $1 },
        matches: (pid_t) -> Bool
    ) -> [Surface] {
        var results: [Surface] = []
        var ambiguous = Set<Surface>()
        var owners: [pid_t: Bool] = [:]
        func videoOwner(_ id: pid_t) -> Bool {
            if let found = owners[id] { return found }
            let found = matches(id)
            owners[id] = found
            return found
        }
        for (index, display) in screens.enumerated() {
            let inset = topInsets.indices.contains(index) ? topInsets[index] : 0
            guard
                let first = rows.first(where: {
                    covers(display, with: $0.frame, topInset: inset)
                        && ($0.layer == 0 || ($0.layer > 0 && videoOwner($0.owner)))
                }), videoOwner(first.owner)
            else { continue }
            let key = Surface(pid: first.owner, window: first.id, display: index)
            results.append(key)
            if first.layer == 0 && !covers(display, with: first.frame) { ambiguous.insert(key) }
        }
        guard !ambiguous.isEmpty else { return results }
        // Presentation options apply to the foreground app as a whole.
        // Don't mistake a second, maximized window of that app for the
        // movie when a different display already explains those options.
        let definite = results.filter { !ambiguous.contains($0) }
        return results.filter { key in
            guard ambiguous.contains(key) else { return true }
            if let presenter = presentation.presenting, presenter > 0, sameApp(key.pid, presenter) {
                return !definite.contains { sameApp($0.pid, presenter) }
            }
            guard presentation.confirmed.contains(key) else { return false }
            if let front = presentation.foreground, front > 0, sameApp(key.pid, front) { return false }
            return true
        }
    }

    /// A browser may hand its fullscreen window to a renderer. Compare
    /// ownership only with the current presenter, never all open browsers.
    static func helper(_ child: String, of presenter: String) -> Bool {
        let root = presenter.lowercased(), name = child.lowercased()
        guard !root.isEmpty, name.hasPrefix(root + ".") else { return false }
        let suffix = name.dropFirst(root.count+1)
        return ["helper", "plugin-container", "webcontent", "gpu"].contains {
            suffix == $0 || suffix.hasPrefix($0 + ".")
        }
    }

    static func measure(_ rows: [ScreenPlan.Window], screens: [CGRect], topInsets: [CGFloat] = [], presenting: pid_t? = nil) -> [Evidence] {
        measure(rows, screens: screens, topInsets: topInsets,
                presentation: Presentation(foreground: presenting, presenting: presenting))
    }

    static func measure(_ rows: [ScreenPlan.Window], screens: [CGRect], topInsets: [CGFloat],
                        presentation: Presentation) -> [Evidence] {
        let visible = candidates(rows, screens: screens, topInsets: topInsets, presentation: presentation, sameApp: { pid, owner in
            if pid == owner { return true }
            guard let child = NSRunningApplication(processIdentifier: pid)?.bundleIdentifier,
                  let parent = NSRunningApplication(processIdentifier: owner)?.bundleIdentifier else { return false }
            return helper(child, of: parent)
        }) { pid in
            guard let app = NSRunningApplication(processIdentifier: pid) else { return false }
            if let id = app.bundleIdentifier, player(id) { return true }
            guard let url = app.bundleURL else { return false }
            if Bundle(url: url)?.object(forInfoDictionaryKey: "LSApplicationCategoryType") as? String
                == "public.app-category.video" { return true }
            // Some Chromium channels have a version-specific helper ID.
            // Resolve only a nested helper under a known app, never a PID
            // inferred from a media title, tab, or background audio session.
            guard url.pathExtension == "app", url.path.contains("/Contents/Frameworks/") else { return false }
            var parent = url.deletingLastPathComponent()
            while parent.path != "/" && !parent.path.isEmpty {
                if parent.pathExtension == "app", let id = Bundle(url: parent)?.bundleIdentifier {
                    return player(id)
                }
                parent.deleteLastPathComponent()
            }
            return false
        }
        guard !visible.isEmpty else { return [] }
        let awake = keepingScreenOn()
        let state = PlayerState.sample(allowed: Set(visible.map(\.pid)))
        return visible.map { candidate in
            Evidence(
                surface: candidate,
                report: state.flatMap { $0.owner == candidate.pid ? $0.report : nil } ?? .unknown,
                displayAwake: awake?.contains(candidate.pid) ?? true)
        }
    }
    static func keepingScreenOn() -> Set<pid_t>? {
        var reply: Unmanaged<CFDictionary>?
        let status = IOPMCopyAssertionsByProcess(&reply)
        guard status == kIOReturnSuccess, let reply else { return nil }
        var holders = Set<pid_t>()
        for (key, list) in reply.takeRetainedValue() as NSDictionary {
            guard let id = (key as? NSNumber)?.int32Value, let assertions = list as? [NSDictionary] else {
                continue
            }
            for assertion in assertions {
                guard let type = assertion[kIOPMAssertionTypeKey] as? String,
                    type == kIOPMAssertionTypePreventUserIdleDisplaySleep
                        || type == kIOPMAssertionTypeNoDisplaySleep,
                    (assertion[kIOPMAssertionLevelKey] as? NSNumber)?.intValue != 0
                else { continue }
                holders.insert(id)
            }
        }
        return holders
    }
}

/// Optional, read-only Now Playing state. This interface is not guaranteed
/// to be available. Never consult media descriptions, URLs, audio or images.
/// A missing API, timeout, zero ID or owner change leaves the display clear.
private struct PlayerState {
    let owner: pid_t
    let report: FullscreenVideo.Report
    private typealias Read =
        @convention(c) (DispatchQueue, @escaping @convention(block) (Int32) -> Void) -> Void
    private final class Reader {
        let owner, state: Read
        init?() {
            guard
                let library = dlopen(
                    "/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote",
                    RTLD_LAZY | RTLD_LOCAL)
            else { return nil }
            guard let pid = dlsym(library, "MRMediaRemoteGetNowPlayingApplicationPID"),
                let status = dlsym(library, "MRMediaRemoteGetNowPlayingApplicationPlaybackState")
            else {
                dlclose(library)
                return nil
            }
            owner = unsafeBitCast(pid, to: Read.self)
            state = unsafeBitCast(status, to: Read.self)
        }
    }
    private static let reader = Reader()
    private static let queue = DispatchQueue(label: "local.shadowcat.movie", qos: .utility)
    private static func read(_ request: Read, by deadline: DispatchTime) -> Int32? {
        let gate = DispatchSemaphore(value: 0)
        var value: Int32 = 0
        request(queue) { reply in
            value = reply
            gate.signal()
        }
        guard gate.wait(timeout: deadline) == .success else { return nil }
        return value
    }
    static func sample(allowed: Set<pid_t>) -> PlayerState? {
        guard !Thread.isMainThread, let reader else { return nil }
        let deadline = DispatchTime.now() + .milliseconds(90)
        guard let pid = read(reader.owner, by: deadline), pid > 0, allowed.contains(pid),
            let status = read(reader.state, by: deadline), read(reader.owner, by: deadline) == pid
        else { return nil }
        guard status >= 0 else { return nil }
        switch UInt(status) {
        case MPNowPlayingPlaybackState.playing.rawValue: return PlayerState(owner: pid, report: .playing)
        case MPNowPlayingPlaybackState.paused.rawValue: return PlayerState(owner: pid, report: .paused)
        default: return nil
        }
    }
}
