import AppKit
import CoreGraphics
import Darwin

/// Hides the arrow while Shadow is the pointer, and gives it back. Nothing is
/// installed in the system, and the mouse is never captured, moved or sent events.
/// If Shadow quits or crashes, macOS undoes every request made here by itself.
///
/// The window server has three rules that matter. Each was found by measuring it,
/// and `script/test_pointer.sh` checks them again on the Mac it runs on.
///
/// 1. Only the app in front may hide the arrow, unless an app has said that it sets
///    the pointer from the background. `prepare` says so for our own connection.
/// 2. An app can reserve the pointer in part of the screen. The Dock does it as soon
///    as the pointer arrives, and from then on every other request is ignored.
///    `shelter` makes the same reservation first. It lasts only while the pointer is
///    at the Dock, because anywhere else it would cost you the screenshot crosshair.
/// 3. A request made while someone else is in charge is remembered, but nobody looks
///    at it again until the pointer changes hands. `release` makes it change hands,
///    so a game that hid its own pointer in the meantime still finds it hidden.
final class CursorLease {
    private typealias Connection = @convention(c) () -> Int32
    private typealias Property = @convention(c) (Int32, Int32, CFString, CFTypeRef) -> Int32
    private typealias ReadVisibility = @convention(c) () -> UInt32
    private typealias ForceShow = @convention(c) (Int32) -> Int32
    private typealias SetPointer = @convention(c) (Int32, Int32) -> Int32
    private typealias MakeRegion = @convention(c) (CGRect) -> Unmanaged<CFTypeRef>?
    private typealias Reserve = @convention(c) (Int32, CFTypeRef?) -> Int32
    private typealias ReserveDrag = @convention(c) (Int32, UnsafePointer<UInt8>) -> Int32

    private let connection: Connection?
    private let property: Property?
    private let visibility: ReadVisibility?
    private let forceShow: ForceShow?
    private let setPointer: SetPointer?
    private let makeRegion: MakeRegion?
    private let reserve: Reserve?
    private let reserveDrag: ReserveDrag?
    private let name = "SetsCursorInBackground" as CFString

    private var prepared = false
    private var connectionID: Int32 = 0
    private var preparedAt = -Double.infinity
    private var revokedAt = -Double.infinity
    private var guardian: DispatchSourceTimer?
    private var lifeline: DispatchSourceTimer?
    private var lastContest = 0.0
    private var refusedSince: Double?
    /// When it is worth asking again after `acquire` has given up.
    private(set) var retryAfter = 0.0
    private(set) var renewals = 0
    /// The arrow is ours to hide, though another app can hold it for a moment.
    private(set) var owned = false
    private(set) var sheltering = false
    /// Times the arrow was brought back because the app had stopped responding.
    private(set) var rescues = 0

    init() {
        let process = dlopen(nil, RTLD_LAZY)
        func find<T>(_ symbol: String, _ type: T.Type) -> T? {
            dlsym(process, symbol).map { unsafeBitCast($0, to: type) }
        }
        connection = find("CGSMainConnectionID", Connection.self)
        property = find("CGSSetConnectionProperty", Property.self)
        visibility = find("CGCursorIsVisible", ReadVisibility.self)
        forceShow = find("CGSForceShowCursor", ForceShow.self)
        setPointer = find("CGSSetSystemDefinedCursor", SetPointer.self)
        makeRegion = find("CGRegionCreateWithRect", MakeRegion.self)
        reserve = find("SLSSetCursorRegionLock", Reserve.self)
        reserveDrag = find("SLSSetCursorDragLock", ReserveDrag.self)
        if let process { dlclose(process) }
    }
    private var clock: Double { ProcessInfo.processInfo.systemUptime }
    var pointerIsVisible: Bool? { visibility.map { $0() != 0 } }

    /// Without the optional connection call the system pointer is left alone.
    func prepare() -> Bool {
        if prepared { return true }
        // The window server applies the change a moment later than it is made.
        guard let connection, let property, clock - revokedAt > 0.06 else { return false }
        let id = connection()
        guard id != 0, property(id, id, name, kCFBooleanTrue) == 0 else { return false }
        connectionID = id
        prepared = true
        preparedAt = clock
        return true
    }

    /// True when the arrow is gone. A refused request is withdrawn at once, so that
    /// they can't pile up and hide the arrow for longer than Shadow means to.
    private func hide() -> Bool {
        guard CGDisplayHideCursor(CGMainDisplayID()) == .success else { return false }
        if pointerIsVisible != true { return true }
        CGDisplayShowCursor(CGMainDisplayID())
        return false
    }
    /// Try to become the pointer. False means that nothing has changed on screen.
    func claim(now: Double, preserveShape: Bool = false) -> Bool {
        if owned { return true }
        guard now >= retryAfter else { return false }
        guard prepare() else {
            retryAfter = now + (connection == nil || property == nil ? 30 : 0.1)
            return false
        }
        // Whoever set the pointer last is in charge of it. See rule 3.
        if !preserveShape { _ = setPointer?(connectionID, 0) }
        guard hide() else {
            // The permission takes a few milliseconds to arrive. That is no refusal.
            retryAfter = clock - preparedAt < 0.15 ? now : now + 0.2
            return false
        }
        owned = true
        refusedSince = nil
        extendLifeline()
        return true
    }
    /// Call for every picture while Shadow is the pointer. It answers false when
    /// another app has held on to the arrow, and by then the arrow is back for good.
    func acquire(now: Double, preserveShape: Bool = false) -> Bool {
        guard owned else { return claim(now: now, preserveShape: preserveShape) }
        reassert()
        extendLifeline()
        guard let since = refusedSince else { return true }
        // A moment is a handover. Longer than that, someone needs the arrow.
        if clock - since < 0.3 { return true }
        release(revoke: true, preserveShape: preserveShape)
        retryAfter = now + 0.2
        return false
    }
    /// A verified selector can already own the cursor region when the
    /// user switches from the system pointer to a custom one. Reserve just
    /// this display before claiming, and unwind it on a refused claim.
    func followSelection(in area: CGRect, now: Double) {
        if !owned {
            guard now >= retryAfter, prepare() else { return }
            if !sheltering, let reserve, let region = makeRegion?(area)?.takeRetainedValue() {
                sheltering = reserve(connectionID, region) == 0
            }
        } else if !sheltering {
            shelter(area)
        }
        if !acquire(now: now, preserveShape: true) && sheltering {
            _ = reserve?(connectionID, nil)
            sheltering = false
        }
    }
    /// Hide the arrow again if something has just shown it. Asking costs a few
    /// microseconds, so this can run for every mouse movement.
    @discardableResult func reassert() -> Bool {
        guard owned else { return false }
        guard pointerIsVisible == true else {
            refusedSince = nil
            return false
        }
        renewals += 1
        lastContest = max(lastContest, clock)
        if hide() {
            refusedSince = nil
            watchClosely()
        } else if refusedSince == nil {
            refusedSince = clock
        }
        return true
    }
    /// The pointer is about to change hands, as it does when a window of ours closes and the
    /// app behind it comes to the front. That app sets its arrow, so look out for it.
    func brace(for seconds: Double = CursorLease.wary) {
        guard owned else { return }
        lastContest = max(lastContest, clock + seconds - Self.wary)
        watchClosely()
    }
    /// How long to go on looking after the arrow was last seen.
    static let wary = 0.25
    /// An app can show the arrow at every step. Between two refreshes that would be
    /// a visible flicker, so look every millisecond until it stops.
    private func watchClosely() {
        guard guardian == nil else { return }
        let timer = DispatchSource.makeTimerSource(flags: .strict, queue: .main)
        timer.schedule(deadline: .now() + 0.001, repeating: 0.001, leeway: .microseconds(200))
        timer.setEventHandler { [weak self] in
            guard let self else { return }
            if !self.owned || self.refusedSince != nil || self.clock - self.lastContest > Self.wary {
                self.guardian?.cancel()
                self.guardian = nil
            } else {
                self.reassert()
            }
        }
        timer.resume()
        guardian = timer
    }

    /// Reserve the pointer inside `area` before the Dock can, or let it go. `area` is
    /// measured from the top left of the main display. `buttons` are those held down:
    /// the Dock makes a second reservation when an icon is dragged.
    func shelter(_ area: CGRect?, buttons: Int = 0) {
        guard owned, let reserve else { return }
        if let area, let region = makeRegion?(area)?.takeRetainedValue() {
            _ = reserve(connectionID, region)
            sheltering = true
            if buttons != 0, let reserveDrag {
                let held = (0..<32).map { UInt8(buttons >> $0 & 1) }
                _ = reserveDrag(connectionID, held)
            }
        } else if sheltering {
            _ = reserve(connectionID, nil)
            sheltering = false
        }
    }

    /// Should Shadow ever hang, no other app could be counted on to bring the arrow
    /// back. This does it from another thread, and costs nothing until then.
    private func extendLifeline() {
        if let lifeline {
            lifeline.schedule(deadline: .now() + 3, leeway: .milliseconds(200))
            return
        }
        let timer = DispatchSource.makeTimerSource(queue: .global(qos: .userInitiated))
        timer.schedule(deadline: .now() + 3, leeway: .milliseconds(200))
        timer.setEventHandler { [weak self, id = connectionID, forceShow, reserve] in
            _ = reserve?(id, nil)
            if let forceShow { _ = forceShow(id) } else { CGDisplayShowCursor(CGMainDisplayID()) }
            DispatchQueue.main.async { self?.rescues += 1 }
        }
        timer.resume()
        lifeline = timer
    }

    /// Give the arrow back. With `revoke` the pointer also goes back to whichever app
    /// it belongs to, together with that app's own wish to have it hidden or shown.
    /// Screenshot has already chosen a crosshair or camera. Do not replace
    /// that shape with an arrow when withdrawing our own hide request.
    func release(revoke: Bool = false, preserveShape: Bool = false) {
        guardian?.cancel()
        guardian = nil
        lifeline?.cancel()
        lifeline = nil
        let held = owned
        if held {
            owned = false
            refusedSince = nil
            if revoke && !preserveShape { _ = setPointer?(connectionID, 0) }
            if let forceShow {
                _ = forceShow(connectionID)
            } else {
                CGDisplayShowCursor(CGMainDisplayID())
            }
            if sheltering {
                _ = reserve?(connectionID, nil)
                sheltering = false
            }
        }
        if revoke && prepared {
            _ = property?(connectionID, connectionID, name, kCFBooleanFalse)
            prepared = false
            revokedAt = clock
            // This request is refused, and that is what makes the server look for
            // the app that should be in charge now.
            if held && !preserveShape { _ = setPointer?(connectionID, 0) }
        }
    }
    deinit { release(revoke: true) }
}
