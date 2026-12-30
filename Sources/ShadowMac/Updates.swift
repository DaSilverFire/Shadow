import AppKit
import Combine
import Foundation
#if SHADOW_BUNDLE_UPDATES && !canImport(Sparkle)
#error("The distribution build must link Sparkle.")
#endif
#if canImport(Sparkle)
import Sparkle
#endif

/// GitHub may publish a Windows release with a different Mac version.
/// Only use the catalog to locate a feed. Sparkle verifies the feed,
/// compares build numbers and authenticates the Mac download.
struct MacReleases {
    static let site = URL(string: "https://github.com/DaSilverFire/Shadow/releases")!
    static let index = URL(string: "https://api.github.com/repos/DaSilverFire/Shadow/releases?per_page=20")!
    static let feedName = "Shadow-macOS.xml"

    struct Release: Equatable {
        let version: String
        let tag: String
        let feed: URL?
    }

    private struct Listing: Decodable {
        let tag_name: String
        let draft: Bool
        let prerelease: Bool
        let assets: [Asset]
        struct Asset: Decodable {
            let name: String
            let state: String
        }
    }

    private static func parts(_ string: String) -> [Int]? {
        let fields = string.split(separator: ".", omittingEmptySubsequences: false)
        guard (2...4).contains(fields.count),
              fields.allSatisfy({ (1...6).contains($0.count) && $0.utf8.allSatisfy { (48...57).contains($0) } })
        else { return nil }
        // The public labels used 3.x through Play. The next series starts
        // at 0.4.0, with 1.0.0.0 reserved for the first stable release.
        // Sort labels within their series. Sparkle still requires a newer
        // signed build number before offering the actual update.
        let numbers = fields.map { Int($0)! }
        let series: Int
        if numbers[0] == 1 && numbers.count == 4 {
            series = 2
        } else if numbers[0] == 0 && numbers[1] >= 4 {
            series = 1
        } else {
            series = 0
        }
        return [series] + numbers + Array(repeating: 0, count: 4 - numbers.count)
    }

    static func older(_ lhs: String, than rhs: String) -> Bool {
        // Locally installed alpha builds precede the matching public version.
        // Keep the GitHub listing parser strict about public asset names.
        func rank(_ version: String) -> [Int]? {
            let alpha = version.hasSuffix("a")
            let label = alpha ? String(version.dropLast()) : version
            guard let components = parts(label) else { return nil }
            return components + [alpha ? 0 : 1]
        }
        guard let a = rank(lhs), let b = rank(rhs) else { return false }
        return a.lexicographicallyPrecedes(b)
    }

    static func latest(in data: Data) throws -> Release? {
        guard data.count <= 2_000_000 else { throw URLError(.dataLengthExceedsMaximum) }
        let listings = try JSONDecoder().decode([Listing].self, from: data)
        var best: Release?
        let prefix = "Shadow-", suffix = "-macOS-universal.dmg"
        for row in listings where !row.draft && !row.prerelease {
            let tag = row.tag_name
            guard tag.hasPrefix("v"), parts(String(tag.dropFirst())) != nil else { continue }
            let names = row.assets.filter { $0.state == "uploaded" }.map(\.name)
            let feed = names.contains(feedName) ? site.appendingPathComponent("download")
                .appendingPathComponent(tag).appendingPathComponent(feedName) : nil
            for name in names where name.hasPrefix(prefix) && name.hasSuffix(suffix) {
                let version = String(name.dropFirst(prefix.count).dropLast(suffix.count))
                guard parts(version) != nil else { continue }
                if let old = best, !older(old.version, than: version) {
                    guard parts(old.version) == parts(version), old.feed == nil, feed != nil else { continue }
                }
                best = Release(version: version, tag: tag, feed: feed)
            }
        }
        return best
    }

    /// No cookies, credentials, machine identifier or pet preferences.
    static func fetch(automatic: Bool) async throws -> Release? {
        let config = URLSessionConfiguration.ephemeral
        config.httpCookieStorage = nil
        config.urlCredentialStorage = nil
        config.urlCache = nil
        config.httpShouldSetCookies = false
        config.timeoutIntervalForRequest = 15
        config.timeoutIntervalForResource = 30
        config.allowsExpensiveNetworkAccess = !automatic
        config.allowsConstrainedNetworkAccess = !automatic
        let session = URLSession(configuration: config)
        defer { session.invalidateAndCancel() }
        var request = URLRequest(url: index)
        request.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept")
        request.setValue("ShadowUpdates", forHTTPHeaderField: "User-Agent")
        let (data, response) = try await session.data(for: request)
        guard let http = response as? HTTPURLResponse, http.statusCode == 200,
              http.url?.scheme == "https", http.url?.host == "api.github.com"
        else { throw URLError(.badServerResponse) }
        return try latest(in: data)
    }
}

@MainActor
final class ShadowUpdates: NSObject, ObservableObject {
    static let shared = ShadowUpdates()
    static let dailyKey = "shadow.dailyUpdateCheck"
    static let lastKey = "shadow.lastUpdateCheck"
    static let interval: TimeInterval = 86_400

    let version: String
    let build: String
    @Published private(set) var daily: Bool
    @Published private(set) var checked: Date?
    @Published private(set) var looking = false
    @Published private(set) var available: String?
    @Published private(set) var message: String?
    private let store: UserDefaults
    private let lookup: (Bool) async throws -> MacReleases.Release?
    private var task: Task<Void, Never>?
    private var timer: Timer?
    private var automaticTask = false
    private var mayInterrupt: () -> Bool = { true }
    private var wantsAlert = false
    private var selectedFeed: URL?
    #if canImport(Sparkle)
    private var controller: SPUStandardUpdaterController?
    #endif

    init(store: UserDefaults = .standard, bundle: Bundle = .main,
         lookup: @escaping (Bool) async throws -> MacReleases.Release? = MacReleases.fetch) {
        self.store = store
        self.lookup = lookup
        version = bundle.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "Development"
        build = bundle.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? "Local"
        checked = store.object(forKey: Self.lastKey) as? Date
        // No saved choice on a clean install or an upgrade means daily. Never
        // overwrite a deliberate opt-out or turn installation on with checks.
        daily = !LivingBuild.preview && (store.object(forKey: Self.dailyKey) == nil || store.bool(forKey: Self.dailyKey))
        super.init()
    }

    func start(whenIdle: @escaping () -> Bool) {
        mayInterrupt = whenIdle
        #if canImport(Sparkle)
        // Only Shadow schedules background checks. Keep Sparkle’s timer off.
        // Sparkle handles presentation and the complete update transaction.
        if controller == nil {
            let engine = SPUStandardUpdaterController(startingUpdater: false,
                updaterDelegate: self, userDriverDelegate: nil)
            engine.updater.userAgentString = "ShadowUpdates"
            engine.updater.sendsSystemProfile = false
            engine.startUpdater()
            controller = engine
        }
        #endif
        schedule()
    }

    func stop() {
        timer?.invalidate()
        timer = nil
        task?.cancel()
        task = nil
        looking = false
        wantsAlert = false
    }

    func cancelCheck() {
        stop()
        schedule()
    }

    func enableDaily(_ value: Bool) {
        guard !LivingBuild.preview,value != daily else { return }
        daily = value
        store.set(value, forKey: Self.dailyKey)
        if !value && automaticTask { stop() }
        schedule()
    }

    private func schedule(retry: Bool = false) {
        timer?.invalidate()
        timer = nil
        guard daily else { return }
        let elapsed = max(0, checked.map { Date().timeIntervalSince($0) } ?? Self.interval)
        let delay = retry ? 3600 : max(45, Self.interval - elapsed)
        let next = Timer(timeInterval: delay, repeats: false) { [weak self] _ in
            Task { @MainActor in
                guard let self, self.daily else { return }
                guard !self.looking else { self.schedule(retry: true); return }
                self.check(automatic: true)
            }
        }
        next.tolerance = min(300, delay * 0.1)
        RunLoop.main.add(next, forMode: .common)
        timer = next
    }

    func check(automatic: Bool = false, alert: Bool = false) {
        if LivingBuild.preview {
            wantsAlert=alert
            report("Preview build", "This preview stays on its current version. Use your regular copy of Shadow to check for releases.")
            return
        }
        guard !automatic || daily else { return }
        if !mayInterrupt() {
            if automatic { schedule(retry: true); return }
            wantsAlert = alert
            report("Finish editing first", "Save or cancel any pet changes and return to Shadow before checking for updates.")
            return
        }
        if looking {
            if !automatic && automaticTask {
                stop()
                schedule()
            } else { return }
        }
        #if canImport(Sparkle)
        if let engine = controller, engine.updater.sessionInProgress {
            if !automatic && engine.updater.canCheckForUpdates { engine.checkForUpdates(nil) }
            else if automatic { schedule(retry: true) }
            return
        }
        #endif
        automaticTask = automatic
        wantsAlert = alert
        looking = true
        message = nil
        task = Task { [weak self, lookup] in
            do {
                try Task.checkCancellation()
                let release = try await lookup(automatic)
                guard !Task.isCancelled, let self else { return }
                self.resolve(release, automatic: automatic)
            } catch {
                guard !Task.isCancelled, let self else { return }
                self.endLookup(success: false)
                if !automatic { self.report("Can’t check for updates", "Check your connection and try again. Your copy is unchanged.") }
            }
        }
    }

    private func endLookup(success: Bool) {
        if success {
            checked = Date()
            store.set(checked, forKey: Self.lastKey)
        }
        looking = false
        task = nil
        automaticTask = false
        schedule(retry: !success)
    }

    private func resolve(_ release: MacReleases.Release?, automatic: Bool) {
        guard let release else {
            endLookup(success: false)
            if !automatic { report("No Mac release found", "Try again later. Your copy is unchanged.") }
            return
        }
        endLookup(success: true)
        if let feed = release.feed {
            #if canImport(Sparkle)
            if let engine = controller, engine.updater.canCheckForUpdates {
                selectedFeed = feed
                wantsAlert = false
                if automatic {
                    // A silent probe only changes the Updates badge. Never
                    // open a window, download the app or restart during play.
                    engine.updater.checkForUpdateInformation()
                } else {
                    engine.checkForUpdates(nil)
                }
                return
            }
            #endif
        }
        let newer = MacReleases.older(version, than: release.version)
        if newer || version == "Development" {
            if !automatic {
                report("Mac download available", "Shadow \(release.version) is on GitHub. No signed in-app update is available for this copy.")
            }
        } else {
            available = nil
            if !automatic {
                let ahead = MacReleases.older(release.version, than: version)
                let description = ahead ? "Your Mac has \(version). The latest public Mac download is \(release.version)."
                                        : "Shadow \(version) is the latest Mac download."
                report(ahead ? "You’re ahead of the public release" : "You’re up to date", description)
            }
        }
    }

    private func report(_ title: String, _ detail: String) {
        message = detail
        guard wantsAlert else { return }
        wantsAlert = false
        let alert = NSAlert()
        alert.messageText = title
        alert.informativeText = detail
        alert.addButton(withTitle: "OK")
        NSApp.activate()
        alert.runModal()
    }
}

#if canImport(Sparkle)
extension ShadowUpdates: SPUUpdaterDelegate {
    func feedURLString(for updater: SPUUpdater) -> String? { selectedFeed?.absoluteString }

    func updater(_ updater: SPUUpdater, didFindValidUpdate item: SUAppcastItem) {
        available = item.displayVersionString
        message = "Shadow \(item.displayVersionString) is available."
    }

    func updaterDidNotFindUpdate(_ updater: SPUUpdater, error: Error) {
        available = nil
        message = "You’re up to date."
    }

    func updater(_ updater: SPUUpdater, didAbortWithError error: Error) {
        message = "The update didn’t finish. Your copy is unchanged."
    }

    func updaterShouldRelaunchApplication(_ updater: SPUUpdater) -> Bool { mayInterrupt() }
}
#endif
