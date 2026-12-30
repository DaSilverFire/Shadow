import AppKit

/// Local browser identification for the playback indicator and fullscreen
/// survey only. This list never authorizes an audio tap. No page is opened.
enum BrowserApps {
    static let families: Set<String> = [
        "com.apple.safari", "com.apple.safaritechnologypreview", "com.apple.webkit.gpu",
        "com.apple.webkit.webcontent", "com.google.chrome", "com.google.chrome.beta",
        "com.google.chrome.canary", "com.google.chrome.dev", "org.chromium.chromium",
        "org.mozilla.firefox", "org.mozilla.firefoxdeveloperedition", "org.mozilla.nightly",
        "com.microsoft.edgemac", "com.microsoft.edgemac.beta", "com.microsoft.edgemac.dev",
        "com.microsoft.edgemac.canary", "com.brave.browser", "com.brave.browser.beta",
        "com.brave.browser.nightly", "com.brave.browser.dev", "com.vivaldi.vivaldi",
        "com.vivaldi.vivaldisnapshot", "com.operasoftware.opera", "com.operasoftware.operagx",
        "company.thebrowser.browser", "company.thebrowser.dia", "com.kagi.kagimacos",
        "com.kagi.kagimacos.rc", "com.vivaldi.vivaldi.snapshot", "com.operasoftware.opera.next",
        "com.operasoftware.opera.developer", "app.zen-browser.zen", "com.duckduckgo.macos.browser", "org.mozilla.librewolf",
        "net.waterfox.waterfox", "org.floorp.floorp", "app.sigmaos.sigmaos", "com.pushplaylabs.sidekick",
    ]
    static func matches(_ id: String, registered: Set<String>) -> Bool {
        let key = id.lowercased()
        guard !key.isEmpty else { return false }
        if registered.contains(key) { return true }
        // Allow nested renderer helpers but not arbitrary prefix matches.
        for suffix in [".helper", ".plugin-container", ".webcontent", ".gpu", ".app.", ".webapp."] {
            if let split = key.range(of: suffix), registered.contains(String(key[..<split.lowerBound])) {
                let after = key[split.upperBound...]
                if suffix.last == "." ? !after.isEmpty : after.isEmpty || after.first == "." { return true }
            }
        }
        return false
    }

    private static let lock = NSLock()
    private static var nextRefresh = 0.0
    private static var cached = families
    static func identifiers() -> Set<String> {
        let now = ProcessInfo.processInfo.systemUptime
        lock.lock()
        if now < nextRefresh {
            let result = cached
            lock.unlock()
            return result
        }
        nextRefresh = now + 60
        let initial = cached
        lock.unlock()
        if Thread.isMainThread {
            DispatchQueue.global(qos: .utility).async { _ = refresh() }
            return initial
        }
        return refresh()
    }
    private static func refresh() -> Set<String> {
        func registered(_ scheme: String) -> Set<String> {
            let target = URL(string: scheme + "://example.invalid/")!
            return Set(NSWorkspace.shared.urlsForApplications(toOpen: target).compactMap {
                Bundle(url:$0)?.bundleIdentifier?.lowercased()
            })
        }
        let ids = families.union(registered("https").intersection(registered("http")))
        lock.lock()
        cached = ids
        lock.unlock()
        return ids
    }
    static func contains(_ id: String) -> Bool {
        matches(id, registered: identifiers())
    }
}
