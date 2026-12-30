import AppKit
import ShadowCore

/// A foreground window and an optional stack of landing surfaces.
/// There is no screen image, text, app name or window title here.
struct ScreenPlan: Equatable {
    var primary: Int?
    var fullscreen = Set<Int>()
    // Other apps can occupy the spare screen without owning keyboard focus.
    var occupied = Set<Int>()
    var movies = FullscreenVideo.Decision()

    struct Window {
        let id: UInt
        let owner: pid_t
        let layer: Int
        let frame: CGRect
    }
    static func arrange(_ rows: [Window], app: pid_t, screens: [CGRect]) -> ScreenPlan {
        var plan = ScreenPlan()
        var best = 0.0
        for w in rows where w.layer == 0 {
            for (index, screen) in screens.enumerated() {
                let overlap = screen.intersection(w.frame)
                if overlap.isNull { continue }
                let area = overlap.width * overlap.height
                // Compare against the whole display. A window maximized below
                // the menu bar only covers the usable part of the display.
                if overlap.width >= screen.width - 2 && overlap.height >= screen.height - 2 {
                    plan.occupied.insert(index)
                    if w.owner == app { plan.fullscreen.insert(index) }
                }
                if w.owner == app && area > best {
                    best = area
                    plan.primary = index
                }
            }
        }
        if let block = plan.fullscreen.min(), !plan.fullscreen.contains(plan.primary ?? -1) {
            plan.primary = block
        }
        return plan
    }
    static func surfaces(
        _ windows: [Window], inside work: SCDisplay, excluding app: pid_t, ceiling: Double
    ) -> [SCRoamSurface] {
        let frame = CGRect(x: work.left, y: ceiling + work.top, width: work.width, height: work.height)
        var surfaces: [SCRoamSurface] = []
        for w in windows where w.frame.intersects(frame) {
            let box = SCDisplay(
                left: w.frame.minX, top: w.frame.minY - ceiling,
                width: w.frame.width, height: w.frame.height)
            surfaces.append(
                SCRoamSurface(key: w.id, box: box, perch: w.layer == 0 && w.owner != app ? 1 : 0))
            if surfaces.count == 64 { break }
        }
        return surfaces
    }
}

/// All WindowServer calls stay off the pointer thread. A foreground or
/// display change invalidates pending work. Slower surveys never pile up.
final class ScreenSurvey {
    typealias Window = ScreenPlan.Window
    private let queue = DispatchQueue(label: "local.shadowcat.spare", qos: .utility)
    private let inspect: () -> [Window]?
    typealias Playback = ([Window], [CGRect]) -> [FullscreenVideo.Evidence]
    private let playback: ([Window], [CGRect], [CGFloat], FullscreenVideo.Presentation) -> [FullscreenVideo.Evidence]
    private var presentation = FullscreenVideo.Presentation()
    private var topInsets = [CGFloat]()
    private var screens = [CGRect]()
    private var timer: Timer?
    private var expiry: Timer?
    private static let pauseLifetime = 0.66
    private var generation: UInt64 = 0
    private var inFlight = false
    private var again = false
    private var interval = 1.25
    private var settlingUntil = -Double.infinity
    private var missing = Set<Int>()
    private var video = FullscreenVideo()
    private(set) var process: pid_t?
    private(set) var plan = ScreenPlan()
    var changed: ((pid_t) -> Void)?
    var surveyed: ((pid_t, [Window]) -> Double?)?

    init(inspect: @escaping () -> [Window]? = ScreenSurvey.windows) {
        self.inspect = inspect
        self.playback = FullscreenVideo.measure
    }
    init(inspect: @escaping () -> [Window]?, playback: @escaping Playback) {
        self.inspect = inspect
        self.playback = { rows, displays, _, _ in playback(rows, displays) }
    }
    deinit {
        expiry?.invalidate()
        timer?.invalidate()
    }

    func watch(_ owner: pid_t?, on areas: [CGRect], topInsets insets: [CGFloat] = []) {
        let sameDisplays = areas == screens && insets == topInsets
        guard process != owner || !sameDisplays else { return }
        generation &+= 1
        timer?.invalidate()
        timer = nil
        // Changing focus must not expose a movie on a second monitor.
        let keepMovies = owner != nil && sameDisplays
        let movies = keepMovies ? plan.movies : FullscreenVideo.Decision()
        let occupied = keepMovies ? plan.occupied : []
        if !keepMovies {
            video = FullscreenVideo()
            presentation = FullscreenVideo.Presentation()
            missing.removeAll()
            expiry?.invalidate()
            expiry = nil
        }
        process = owner
        screens = areas
        topInsets = insets
        plan = ScreenPlan(occupied: occupied, movies: movies)
        interval = 1.25
        again = false
        if owner != nil { lookAgain() }
    }
    func stop() { watch(nil, on: []) }

    /// Protect a paused movie again if the media service stalls. This
    /// independent deadline still fires while the survey worker is busy.
    private func expirePause() {
        expiry?.invalidate()
        expiry = nil
        video = FullscreenVideo()
        guard let owner = process, !plan.movies.paused.isEmpty else { return }
        plan.movies.blocked.formUnion(plan.movies.paused)
        plan.movies.paused.removeAll()
        changed?(owner)
    }
    private func renewPause(_ paused: Bool, remaining: Double) {
        expiry?.invalidate()
        expiry = nil
        guard paused else { return }
        let fire = Timer(timeInterval: remaining, repeats: false) { [weak self] _ in self?.expirePause() }
        expiry = fire
        RunLoop.main.add(fire, forMode: .common)
    }
    func lookAgain(after delay: Double = 0) {
        guard process != nil else { return }
        // A Space or app switch can precede the actual full-screen window.
        // Catch the end of the transition without polling fast at idle.
        settlingUntil = ProcessInfo.processInfo.systemUptime + 0.72
        schedule(after: delay)
    }
    private func schedule(after delay: Double) {
        guard process != nil else { return }
        // Coalesce hints toward the earliest scan. Repeated clicks and a
        // completing background query must never push a pending hint back.
        if delay > 0, let timer, timer.isValid, timer.fireDate.timeIntervalSinceNow <= delay { return }
        timer?.invalidate()
        timer = nil
        if delay <= 0 {
            measure()
        } else {
            let wake = Timer(timeInterval: delay, repeats: false) { [weak self] _ in
                self?.timer = nil
                self?.measure()
            }
            wake.tolerance = min(0.13, delay * 0.12)
            timer = wake
            RunLoop.main.add(wake, forMode: .common)
        }
    }
    private func measure() {
        guard let owner = process else { return }
        guard !inFlight else {
            again = true
            return
        }
        let revision = generation
        let displays = screens
        let insets = topInsets
        let options = NSApp?.currentSystemPresentationOptions ?? []
        presentation.foreground = owner
        presentation.presenting = options.contains(.fullScreen) || options.contains(.hideMenuBar) ? owner : nil
        let context = presentation
        inFlight = true
        queue.async { [weak self, inspect, playback] in
            let sampled = ProcessInfo.processInfo.systemUptime
            let windows = autoreleasepool { inspect() }
            // A floating video can be above the menu bar. Never turn those
            // extra layers into furniture ledges or ordinary app windows.
            let rows = windows.map { $0.filter { $0.layer < 25 } }
            let result = rows.map { ScreenPlan.arrange($0, app: owner, screens: displays) }
            let evidence = windows.map { playback($0, displays, insets, context) }
            DispatchQueue.main.async { [weak self] in
                guard let self else { return }
                self.inFlight = false
                if revision == self.generation, var result, let rows, let evidence {
                    let now = ProcessInfo.processInfo.systemUptime
                    let remaining = Self.pauseLifetime - (now - sampled)
                    let fresh = remaining > 0 ? evidence : evidence.map {
                        FullscreenVideo.Evidence(surface: $0.surface, report: .unknown)
                    }
                    if remaining > 0 {
                        self.presentation.update(fresh, rows: rows, screens: displays)
                    }
                    result.movies = self.video.apply(fresh, now: now)
                    // WindowServer can briefly drop a surface while replacing
                    // it. Confirm a disappearance once. Never carry a pause or
                    // its history into the gap or a replacement window.
                    let previous = self.plan.movies.player
                    let absent = Set(previous.keys).subtracting(result.movies.player.keys)
                    // A delayed snapshot cannot confirm an exit. Wait for
                    // fresh geometry before restoring the pointer follower.
                    let gone = remaining > 0 ? absent.subtracting(self.missing) : absent
                    for display in gone {
                        result.movies.blocked.insert(display)
                        result.movies.player[display] = previous[display]
                    }
                    self.missing = remaining > 0 ? gone : []
                    self.renewPause(!result.movies.paused.isEmpty, remaining: remaining)
                    if self.plan != result {
                        self.plan = result
                        self.changed?(owner)
                    }
                    if revision == self.generation {
                        let settling = now < self.settlingUntil && result.movies.player.isEmpty
                        let cadence = gone.isEmpty ? (settling ? 0.18 : 1.25) : 0.12
                        self.interval = min(cadence, result.movies.sampling, self.surveyed?(owner, rows) ?? 1.25)
                    }
                } else if revision == self.generation {
                    self.expirePause()
                    self.interval = 0.32
                }
                guard self.process != nil, !self.inFlight else { return }
                if self.again {
                    self.again = false
                    self.schedule(after: 0)
                } else {
                    self.schedule(after: self.interval)
                }
            }
        }
    }
    private static func windows() -> [Window]? {
        guard
            let list = CGWindowListCopyWindowInfo(
                [.optionOnScreenOnly, .excludeDesktopElements],
                kCGNullWindowID) as? [[String: Any]]
        else { return nil }
        let me = ProcessInfo.processInfo.processIdentifier
        let ceiling = Int(CGWindowLevelForKey(.screenSaverWindow))
        return list.prefix(384).compactMap { row in
            guard let owner = row[kCGWindowOwnerPID as String] as? pid_t, owner > 0, owner != me,
                let layer = row[kCGWindowLayer as String] as? Int, layer >= 0, layer < ceiling,
                let id = row[kCGWindowNumber as String] as? UInt, id != 0,
                let bounds = row[kCGWindowBounds as String] as? NSDictionary,
                let rect = CGRect(dictionaryRepresentation: bounds), rect.width > 23, rect.height > 11,
                (row[kCGWindowAlpha as String] as? Double ?? 1) > 0.05
            else { return nil }
            return Window(id: id, owner: owner, layer: layer, frame: rect)
        }
    }
}
