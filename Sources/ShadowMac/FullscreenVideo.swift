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

    static func player(_ bundle: String) -> Bool {
        let name = bundle.lowercased()
        return [
            "com.apple.quicktimeplayerx", "com.apple.tv", "com.apple.dvdplayer", "com.apple.avkit.player",
            "com.colliderli.iina", "org.videolan.vlc", "io.mpv", "io.mpv.mpv", "tv.plex.desktop",
            "tv.plex.plexhtpc", "com.plexapp.plex", "tv.emby.embytheater", "org.xbmc.kodi",
            "com.apple.safari", "com.apple.safaritechnologypreview", "com.apple.webkit.gpu",
            "com.google.chrome", "com.google.chrome.canary", "com.google.chrome.beta",
            "org.chromium.chromium",
            "org.mozilla.firefox", "org.mozilla.firefoxdeveloperedition", "org.mozilla.nightly",
            "com.microsoft.edgemac", "com.microsoft.edgemac.beta", "com.brave.browser",
            "com.vivaldi.vivaldi",
            "com.operasoftware.opera", "com.operasoftware.operagx", "company.thebrowser.browser",
            "company.thebrowser.dia", "com.kagi.kagimacos", "app.zen-browser.zen",
            "com.duckduckgo.macos.browser",
        ].contains(name) || name.hasPrefix("com.apple.safari.webapp.")
            || name.hasPrefix("com.google.chrome.app.")
    }

    /// Called only by the survey worker. The first full-size normal window
    /// on each display wins. Background displays count even in another app.
    static func candidates(
        _ rows: [ScreenPlan.Window], screens: [CGRect],
        matches: (pid_t) -> Bool
    ) -> [Surface] {
        var results: [Surface] = []
        for (index, display) in screens.enumerated() {
            guard
                let first = rows.first(where: {
                    $0.frame.insetBy(dx: -2, dy: -2).contains(display)
                        && ($0.layer == 0 || ($0.layer > 0 && matches($0.owner)))
                }), matches(first.owner)
            else { continue }
            results.append(Surface(pid: first.owner, window: first.id, display: index))
        }
        return results
    }

    static func measure(_ rows: [ScreenPlan.Window], screens: [CGRect]) -> [Evidence] {
        let visible = candidates(rows, screens: screens) { pid in
            guard let app = NSRunningApplication(processIdentifier: pid) else { return false }
            if let id = app.bundleIdentifier, player(id) { return true }
            guard let url = app.bundleURL, let info = Bundle(url: url) else { return false }
            return info.object(forInfoDictionaryKey: "LSApplicationCategoryType") as? String
                == "public.app-category.video"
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
