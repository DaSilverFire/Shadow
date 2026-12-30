import AppKit
import CoreGraphics

/// Recognize system authentication separately from Secure Input in ordinary
/// apps. No private Space placement, screen contents or field inspection.
enum Loft {
    static let owner = "com.apple.SecurityAgent"
    static func protected(_ bundle: String?) -> Bool {
        guard let id = bundle?.lowercased() else { return false }
        return id == owner.lowercased() || id == "com.apple.loginwindow"
            || id == "com.apple.localauthentication.uiagent"
            || id == "com.apple.authorizationhost" || id == "com.apple.screensaver.engine"
    }
    /// The window is open, even if another app has come to the front since.
    static var isNeeded: Bool {
        guard let agent = NSRunningApplication.runningApplications(withBundleIdentifier: owner).first else { return false }
        let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        return all.contains { $0[kCGWindowOwnerPID as String] as? pid_t == agent.processIdentifier }
    }
}
