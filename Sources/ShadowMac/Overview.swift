import CoreGraphics
import Darwin
import Foundation

/// Mission Control, the desktop without its windows and the like belong to the Dock as well,
/// and it takes the pointer for them within a few milliseconds. The window server lets every
/// app know as they come and go, just in time. If a future macOS doesn't, nothing is heard.
enum Overview {
    /// Called on the main thread, at once.
    static var changed: (() -> Void)?
    /// Found by listening while Mission Control opened. It comes before the Dock has the pointer.
    static let signal: UInt32 = 1508
    private typealias Heard = @convention(c) (UInt32, UnsafeMutableRawPointer?, Int, UnsafeMutableRawPointer?) -> Void
    private typealias Listen = @convention(c) (Int32, Heard, UInt32, UnsafeMutableRawPointer?) -> Int32
    private static let heard: Heard = { _, _, _, _ in
        // Every millisecond counts, so don't wait for a turn of the run loop.
        if Thread.isMainThread { Overview.changed?() } else { DispatchQueue.main.async { Overview.changed?() } }
    }
    static let isHeard: Bool = {
        let process = dlopen(nil, RTLD_LAZY)
        defer { if let process { dlclose(process) } }
        guard let connection = dlsym(process, "CGSMainConnectionID"),
            let listen = dlsym(process, "SLSRegisterConnectionNotifyProc")
        else { return false }
        let id = unsafeBitCast(connection, to: (@convention(c) () -> Int32).self)()
        return unsafeBitCast(listen, to: Listen.self)(id, heard, signal, nil) == 0
    }()
}
