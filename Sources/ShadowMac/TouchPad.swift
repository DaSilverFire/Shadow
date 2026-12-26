import AppKit
import IOKit
import ShadowCore

/// Where the fingers are on the trackpad. macOS tells only the app in front about a pinch or
/// a swipe, so this asks the pad itself, by the system's own library for it. It needs no
/// permission, and it can only look on: every gesture does what it always does.
///
/// Nothing is kept. Each report goes to `SCFingers`, which remembers where the fingers that
/// are down right now came down, and says no more than "a pinch, this far". Without the
/// library, or without a trackpad, there are simply no gestures.
final class TouchPad {
    private(set) static weak var current: TouchPad?
    static let begun = Notification.Name("ShadowTouchPadBegun")
    /// The latest gesture, for a cat in a window of ours. Without the pointer on his page it is
    /// not meant for him.
    static func gesture(here: Bool) -> SCGesture {
        var g = current?.gesture ?? SCGesture()
        if !here {
            g.kind = Int32(SCGestureNone.rawValue)
            g.live = 0
        }
        return g
    }
    /// Something begins. Called on the main thread, for a cat who is resting.
    private let noticed: () -> Void
    private var pads: [UnsafeMutableRawPointer] = []
    private var list: CFArray?
    private var arrivals: IONotificationPortRef?
    private var iterators: [io_iterator_t] = []
    private var restarting = false

    // ---- What the reports go into, on a thread of the library's ------------------
    final class Hand {
        let fingers = sc_fingers_create()
        var lock = os_unfair_lock()
        var wide = 130.0, high = 80.0
        var pad: UnsafeMutableRawPointer?
        var serial: UInt32 = 0
        var noticed: (() -> Void)?
    }
    /// The library hands over nothing but the pad, so there can only be one of these.
    static let hand = Hand()
    private typealias Report = @convention(c) (
        UnsafeMutableRawPointer?, UnsafeRawPointer?, Int32, Double, Int32
    ) -> Int32
    private static let report: Report = { pad, touches, count, _, _ in
        TouchPad.take(pad, touches, Int(count), at: ProcessInfo.processInfo.systemUptime)
        return 0
    }
    /// How the library lays out one touch: its number, what it is doing, and where it is, in
    /// parts of the pad from the lower left corner.
    enum Layout {
        static let stride = 96, number = 16, state = 20, x = 32, y = 36, long = 60
        /// On the glass, and not just over it or on the way off.
        static let down: ClosedRange<Int32> = 4...5
        /// As wide as this, in millimetres, it is the ball of a hand.
        static let palm: Float = 24
    }
    static func finger(_ touches: UnsafeRawPointer, _ i: Int, wide: Double, high: Double) -> SCFinger? {
        let t = touches + i * Layout.stride
        guard Layout.down.contains(t.load(fromByteOffset: Layout.state, as: Int32.self)),
            t.load(fromByteOffset: Layout.long, as: Float.self) < Layout.palm
        else { return nil }
        let x = Double(t.load(fromByteOffset: Layout.x, as: Float.self))
        let y = Double(t.load(fromByteOffset: Layout.y, as: Float.self))
        guard x.isFinite, y.isFinite else { return nil }
        return SCFinger(
            id: t.load(fromByteOffset: Layout.number, as: Int32.self), x: x * wide, y: (1 - y) * high)
    }
    static func take(_ pad: UnsafeMutableRawPointer?, _ touches: UnsafeRawPointer?, _ count: Int, at time: Double) {
        let hand = hand
        var down = [SCFinger]()
        if let touches, count > 0, count <= 32 {
            for i in 0..<count {
                if let f = finger(touches, i, wide: hand.wide, high: hand.high) { down.append(f) }
            }
        }
        os_unfair_lock_lock(&hand.lock)
        // One pad at a time. The other has to wait until this one is clear.
        if hand.pad == nil, !down.isEmpty { hand.pad = pad }
        guard hand.pad == pad else {
            os_unfair_lock_unlock(&hand.lock)
            return
        }
        if down.isEmpty { hand.pad = nil }
        sc_fingers_frame(hand.fingers, time, down, Int32(down.count))
        let now = sc_fingers_read(hand.fingers).serial
        let fresh = now != hand.serial
        hand.serial = now
        let tell = fresh ? hand.noticed : nil
        os_unfair_lock_unlock(&hand.lock)
        if let tell { DispatchQueue.main.async(execute: tell) }
    }
    var gesture: SCGesture {
        let hand = Self.hand
        os_unfair_lock_lock(&hand.lock)
        defer { os_unfair_lock_unlock(&hand.lock) }
        return sc_fingers_read(hand.fingers)
    }
    /// The system makes a scroll of what the fingers do, so it can't be a pinch.
    func scrolled(_ event: NSEvent) {
        guard event.type == .scrollWheel, event.hasPreciseScrollingDeltas, event.momentumPhase.isEmpty else { return }
        let hand = Self.hand
        os_unfair_lock_lock(&hand.lock)
        sc_fingers_scrolled(hand.fingers)
        os_unfair_lock_unlock(&hand.lock)
    }

    // ---- The library --------------------------------------------------------------
    private struct Library {
        let list: @convention(c) () -> Unmanaged<CFArray>?
        let listen: @convention(c) (UnsafeMutableRawPointer, Report) -> Void
        let ignore: @convention(c) (UnsafeMutableRawPointer, Report) -> Void
        let start: @convention(c) (UnsafeMutableRawPointer, Int32) -> Int32
        let stop: @convention(c) (UnsafeMutableRawPointer) -> Int32
        let size: (@convention(c) (UnsafeMutableRawPointer, UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>) -> Int32)?
        init?() {
            guard
                let handle = dlopen(
                    "/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport", RTLD_LAZY)
            else { return nil }
            func find<T>(_ name: String, _ type: T.Type) -> T? {
                dlsym(handle, name).map { unsafeBitCast($0, to: type) }
            }
            guard
                let list = find("MTDeviceCreateList", (@convention(c) () -> Unmanaged<CFArray>?).self),
                let listen = find(
                    "MTRegisterContactFrameCallback", (@convention(c) (UnsafeMutableRawPointer, Report) -> Void).self),
                let ignore = find(
                    "MTUnregisterContactFrameCallback", (@convention(c) (UnsafeMutableRawPointer, Report) -> Void).self),
                let start = find("MTDeviceStart", (@convention(c) (UnsafeMutableRawPointer, Int32) -> Int32).self),
                let stop = find("MTDeviceStop", (@convention(c) (UnsafeMutableRawPointer) -> Int32).self)
            else { return nil }
            (self.list, self.listen, self.ignore, self.start, self.stop) = (list, listen, ignore, start, stop)
            size = find(
                "MTDeviceGetSensorSurfaceDimensions",
                (@convention(c) (UnsafeMutableRawPointer, UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>)
                    -> Int32).self)
        }
    }
    private static let library = Library()

    init(noticed: @escaping () -> Void) {
        self.noticed = noticed
        Self.hand.noticed = noticed
        begin()
        lookOut()
        Self.current = self
    }
    deinit {
        end()
        for i in iterators { IOObjectRelease(i) }
        if let arrivals { IONotificationPortDestroy(arrivals) }
    }
    var isListening: Bool { !pads.isEmpty }

    private func begin() {
        guard let library = Self.library, let all = library.list()?.takeRetainedValue() else { return }
        list = all // the pads are only there for as long as this is
        for i in 0..<CFArrayGetCount(all) {
            guard let raw = CFArrayGetValueAtIndex(all, i) else { continue }
            let pad = UnsafeMutableRawPointer(mutating: raw)
            var w: Int32 = 0, h: Int32 = 0
            if let size = library.size, size(pad, &w, &h) == 0, w > 0, h > 0 {
                // The top of a mouse is one as well, and somebody's hand is always on it.
                guard w > h else { continue }
                Self.hand.wide = Double(w) / 100
                Self.hand.high = Double(h) / 100
            }
            library.listen(pad, Self.report)
            if library.start(pad, 0) == 0 { pads.append(pad) } else { library.ignore(pad, Self.report) }
        }
    }
    private func end() {
        guard let library = Self.library else { return }
        for pad in pads {
            library.ignore(pad, Self.report)
            _ = library.stop(pad)
        }
        pads = []
        list = nil
        let hand = Self.hand
        os_unfair_lock_lock(&hand.lock)
        hand.pad = nil
        sc_fingers_frame(hand.fingers, ProcessInfo.processInfo.systemUptime, nil, 0)
        os_unfair_lock_unlock(&hand.lock)
    }
    /// A trackpad was connected or went away, or the Mac slept. Ask for all of them again.
    func restart() {
        guard !restarting else { return }
        restarting = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.8) { [weak self] in
            guard let self else { return }
            self.restarting = false
            self.end()
            self.begin()
        }
    }
    private func lookOut() {
        guard let port = IONotificationPortCreate(kIOMainPortDefault) else { return }
        arrivals = port
        IONotificationPortSetDispatchQueue(port, .main)
        let me = Unmanaged.passUnretained(self).toOpaque()
        let changed: IOServiceMatchingCallback = { me, found in
            var any = false
            while case let one = IOIteratorNext(found), one != 0 {
                IOObjectRelease(one)
                any = true
            }
            if any, let me { Unmanaged<TouchPad>.fromOpaque(me).takeUnretainedValue().restart() }
        }
        for kind in [kIOFirstMatchNotification, kIOTerminatedNotification] {
            var found: io_iterator_t = 0
            guard
                IOServiceAddMatchingNotification(
                    port, kind, IOServiceMatching("AppleMultitouchDevice"), changed, me, &found) == KERN_SUCCESS
            else { continue }
            // What is there already is no news.
            while case let one = IOIteratorNext(found), one != 0 { IOObjectRelease(one) }
            iterators.append(found)
        }
    }
}
