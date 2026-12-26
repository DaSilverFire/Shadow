import AppKit
import CoreGraphics
import Darwin

/// The window that asks for an administrator's password lies above every other one, whatever
/// their level. macOS has a floor of its own for it. While it is open, the one who is the
/// pointer has to be on that floor as well, or nobody could see where a click goes.
///
/// He is only something to look at up there: clicks and keys go to that window as if he
/// weren't there. He never goes any higher, so the lock screen covers him as it should. The
/// calls aren't documented. Without them he steps aside there, and the arrow comes back.
enum Loft {
    static let owner = "com.apple.SecurityAgent"
    /// As the window server counts its floors: 0 for the desktop, 300 for the lock screen.
    private static let floor: Int32 = 200
    private typealias Create = @convention(c) (Int32, Int32, Int32) -> Int32
    private typealias Raise = @convention(c) (Int32, Int32, Int32) -> Int32
    private typealias Show = @convention(c) (Int32, CFArray) -> Int32
    private typealias Move = @convention(c) (Int32, Int32, CFArray, Int32) -> Int32
    private static let move: ((NSWindow) -> Bool)? = {
        let process = dlopen(nil, RTLD_LAZY)
        defer { if let process { dlclose(process) } }
        func find<T>(_ name: String, _ type: T.Type) -> T? { dlsym(process, name).map { unsafeBitCast($0, to: type) } }
        guard let connection = find("CGSMainConnectionID", (@convention(c) () -> Int32).self)?(), connection != 0,
            let create = find("SLSSpaceCreate", Create.self), let raise = find("SLSSpaceSetAbsoluteLevel", Raise.self),
            let show = find("SLSShowSpaces", Show.self),
            let move = find("SLSSpaceAddWindowsAndRemoveFromSpaces", Move.self)
        else { return nil }
        let space = create(connection, 1, 0)
        guard space != 0, raise(connection, space, floor) == 0 else { return nil }
        guard show(connection, [space] as CFArray) == 0 else { return nil }
        return { move(connection, space, [$0.windowNumber] as CFArray, 7) == 0 }
    }()
    /// There is no way back down for a window. Whoever is up there gets a new one afterwards.
    static func lift(_ window: NSWindow) -> Bool {
        guard let move, window.windowNumber > 0 else { return false }
        return move(window)
    }
    /// The window is open, even if another app has come to the front since.
    static var isNeeded: Bool {
        guard let agent = NSRunningApplication.runningApplications(withBundleIdentifier: owner).first else { return false }
        let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        return all.contains { $0[kCGWindowOwnerPID as String] as? pid_t == agent.processIdentifier }
    }
}
