import AppKit
import CoreGraphics
import Darwin

/// Tells when the pointer is at the Dock, or will be before the next refresh. The
/// Dock takes the pointer for itself on arrival, so Shadow has to be there first.
/// Points here are measured from the top left of the main display.
struct DockWatch {
    enum Side: Int32 { case top = 1, bottom = 2, left = 3, right = 4 }
    /// Where the Dock is now. One that hides itself is a line along its edge.
    var dock = CGRect.null
    var side = Side.bottom
    /// Whether the last answer was yes. Leaving takes a little more than arriving.
    private(set) var near = false
    private var last: (point: CGPoint, time: Double)?
    private var until = -Double.infinity

    /// How far ahead to look. A mouse reports often enough that the pointer can't
    /// get from outside this to the Dock without one report in between.
    static let ahead = 0.045
    static let margin = 10.0

    mutating func forget() {
        near = false
        last = nil
        until = -.infinity
    }
    /// Close enough to a display's edge for the Dock's position to matter at all.
    func isWorthAsking(_ p: CGPoint, display: CGRect, reach: Double = 420) -> Bool {
        p.x < display.minX + reach || p.x > display.maxX - reach || p.y > display.maxY - reach
    }
    mutating func approach(_ p: CGPoint, display: CGRect, now: Double) -> Bool {
        var next = p
        if let last, now > last.time, now - last.time < 0.1 {
            let steps = Self.ahead / max(now - last.time, 0.001)
            next.x += (p.x - last.point.x) * steps
            next.y += (p.y - last.point.y) * steps
        }
        // Two reports of one instant say nothing about speed. Keep the earlier one.
        if last == nil || now - (last?.time ?? 0) >= 0.001 { last = (p, now) }
        // Hold on a little, so that one slow report in a fast approach doesn't let go.
        if reaches(p, next) || touchesEdge(p, display) || touchesEdge(next, display) { until = now + 0.2 }
        near = now < until
        return near
    }
    private func reaches(_ from: CGPoint, _ to: CGPoint) -> Bool {
        guard !dock.isNull else { return false }
        let room = near ? Self.margin * 3 : Self.margin
        let zone = dock.insetBy(dx: -room, dy: -room)
        if zone.contains(from) || zone.contains(to) { return true }
        // A quick flick can pass right through a slim Dock.
        for i in 1..<8 {
            let k = Double(i) / 8
            if zone.contains(CGPoint(x: from.x + (to.x - from.x) * k, y: from.y + (to.y - from.y) * k)) {
                return true
            }
        }
        return false
    }
    /// The Dock moves to another display when the pointer pushes against its edge.
    private func touchesEdge(_ p: CGPoint, _ d: CGRect) -> Bool {
        let close = 4.0
        switch side {
        case .left: return p.x < d.minX + close
        case .right: return p.x > d.maxX - close
        case .bottom: return p.y > d.maxY - close
        case .top: return p.y < d.minY + close
        }
    }
}

/// Reads the Dock's position. Also says what is under the pointer.
final class Surroundings {
    private typealias Connection = @convention(c) () -> Int32
    private typealias ReadDock =
        @convention(c) (
            Int32, UnsafeMutablePointer<CGRect>, UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>
        ) -> Int32
    private let connection: Connection?
    private let readDock: ReadDock?
    private var askedDock = -Double.infinity
    private var askedWindow = -Double.infinity
    private var lastAsked = CGPoint.zero
    private var movedAt = -Double.infinity
    /// Measured from the top left of the main display, like everything here.
    var displays: [CGRect] = []
    var watch = DockWatch()
    private(set) var menus = MenuWatch()

    /// The window that would take a click here.
    private(set) var number = 0
    private(set) var level = 0
    /// WindowServer coordinates. Used only while confirming a title-bar drag.
    private(set) var frame: CGRect?
    private(set) var belongsToDock = false
    /// It lies over everything, from edge to edge, and high above menus. That is the screenshot
    /// tool or something like it, which needs the pointer for itself. A prompt is only a small
    /// window up there, and he belongs on top of it like the arrow. If something is in front of
    /// him all the same, he can't be the pointer there either.
    private(set) var takesOver = false
    // Screenshot can stay resident for several minutes after a capture. Only its
    // interactive layer needs the pointer. Its idle backdrop and thumbnail do not.
    private(set) var screenshot = false
    private(set) var guide: PointerGuide.Context?
    // A window change can replace a normal sheet with a protected system
    // surface. Wait for its own inspection before borrowing another cursor.
    private(set) var awaitingGuide = false
    static func captureTool(_ owner: String?) -> Bool {
        let id = owner?.lowercased()
        return id == "com.apple.screencaptureui" || id == "com.apple.screenshot.launcher"
    }
    // Region selection can belong to the command-line tool, which
    // does not necessarily have an NSRunningApplication or bundle ID.
    static func screenshotProcess(_ pid: pid_t) -> Bool {
        guard pid > 1 else { return false }
        var bytes = [CChar](repeating: 0, count: 4 * Int(MAXPATHLEN))
        let count = proc_pidpath(pid, &bytes, UInt32(4 * MAXPATHLEN))
        guard count > 0 else { return false }
        return bytes.withUnsafeBytes {
            let path = String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self)
            return path == "/usr/sbin/screencapture"
                || path == "/System/Library/CoreServices/screencaptureui.app/Contents/MacOS/screencaptureui"
        }
    }
    static func isSelector(owner: String?, level: Int, coversDisplay: Bool) -> Bool {
        // A selection started by screencapture can belong to a command-line
        // process without a bundle identifier. A display-sized system shield
        // above the screen saver also needs the pointer entirely to itself.
        level > ordinary && (captureTool(owner)
            || (coversDisplay && level >= Int(CGWindowLevelForKey(.screenSaverWindow))))
    }
    /// A modal alert or small elevated panel can arrive without activating its owner.
    /// Even in beside-arrow mode the pet needs its ordinary cursor level over one.
    private(set) var overDialog = false
    private var nextOrderCheck = 0.0
    private var lastOrderRequest = -Double.infinity
    /// Only AppKit's hit test needs the main thread. WindowServer can take
    /// hundreds of milliseconds to describe the window during a Space change.
    struct Reading {
        var level = 0
        var dock = false
        var dialog = false
        var covers = false
        var screenshot = false
        var guide: PointerGuide.Context?
        var frame: CGRect?
    }
    typealias Inspect = (Int, Int, [CGRect]) -> Reading
    private let inspect: Inspect
    private let worker = DispatchQueue(label: "local.shadowcat.window", qos: .userInitiated)
    private var revision: UInt64 = 0
    private var checking = false
    private var requested = false
    private var requestedAt = -Double.infinity
    var changed: (() -> Void)?
    /// Everything up to here is an ordinary part of the desktop: windows, the Dock and menus.
    static let ordinary = Int(CGWindowLevelForKey(.popUpMenuWindow)) + 2
    static func takesOver(level: Int, box: CGRect, displays: [CGRect]) -> Bool {
        guard level > ordinary else { return false }
        return displays.contains { d in
            let part = box.intersection(d)
            return !part.isNull && part.width * part.height > 0.9 * d.width * d.height
        }
    }

    init(inspect: @escaping Inspect = Surroundings.describe) {
        self.inspect = inspect
        let process = dlopen(nil, RTLD_LAZY)
        connection = dlsym(process, "CGSMainConnectionID").map { unsafeBitCast($0, to: Connection.self) }
        readDock = dlsym(process, "SLSGetDockRectWithOrientation").map {
            unsafeBitCast($0, to: ReadDock.self)
        }
        if let process { dlclose(process) }
    }
    func forget() {
        watch.forget()
        menus = MenuWatch()
        number = 0
        level = 0
        frame = nil
        belongsToDock = false
        takesOver = false
        screenshot = false
        guide = nil
        awaitingGuide = false
        overDialog = false
        lookAgain()
    }
    /// Levels usually say who is in front, though not always.
    static func above(_ window: Int, pet: Int) -> Bool {
        guard pet > 0, window > 0, pet != window else { return false }
        // Compare only IDs. A modal dialog may keep its window number while
        // changing its place in the stack. A hidden panel is not a pointer.
        guard let stack = CGWindowListCopyWindowInfo(
            [.optionOnScreenAboveWindow, .optionIncludingWindow], CGWindowID(pet)) as? [[String: Any]]
        else { return false }
        for info in stack {
            let number = info[kCGWindowNumber as String] as? Int
            if number == window { return false }
            if number == pet { return info[kCGWindowIsOnscreen as String] as? Bool ?? false }
        }
        return false
    }
    private var asked = 0
    /// Another app came to the front, and may have brought a window that belongs on top.
    func lookAgain() {
        if guide != nil { awaitingGuide = true }
        revision &+= 1
        requested = false
        requestedAt = -.infinity
        askedWindow = -.infinity
        nextOrderCheck = -.infinity
    }
    /// An alert can be ordered in after a visible panel has already been created.
    /// Reassert the normal AppKit order once and verify it before hiding the arrow.
    func confirmDialogOrder(_ panel: NSPanel, now: Double) {
        guard overDialog, takesOver, panel.isVisible, now - lastOrderRequest > 0.75 else { return }
        lastOrderRequest = now
        panel.orderFrontRegardless()
        // Keep the real arrow until the new order has been confirmed.
        lookAgain()
        check(window: number, pet: panel.windowNumber, now: now)
    }
    /// Whether the pointer is at the Dock or on its way there.
    func isAtDock(_ point: CGPoint, display: CGRect, now: Double) -> Bool {
        if point != lastAsked { movedAt = now }
        lastAsked = point
        // It only matters while the pointer is on its way, or there.
        if now - askedDock > (watch.near ? 0.03 : 0.1), watch.near || now - movedAt < 0.5,
            watch.isWorthAsking(point, display: display)
        {
            askedDock = now
            var rect = CGRect.zero
            var reason: Int32 = 0
            var side: Int32 = 0
            if let connection, let readDock, readDock(connection(), &rect, &reason, &side) == 0 {
                watch.dock = rect.width + rect.height > 0 ? rect : .null
                watch.side = DockWatch.Side(rawValue: side) ?? .bottom
            }
        }
        return watch.approach(point, display: display, now: now)
    }
    /// A button went down, here. A menu may come of it.
    func pressed(at point: CGPoint, bar: CGRect, now: Double) {
        menus.pressed(now: now, onBar: bar.contains(point), raised: MenuWatch.raisedWindows())
    }
    func lookForMenus(bar: CGRect, now: Double, moving: Bool) {
        guard menus.isDue(now: now, under: number, level: level, moving: moving) else { return }
        menus.update(now: now, raised: MenuWatch.raisedWindows(), bar: bar)
    }
    func isOnMenu(_ mouse: NSPoint, ceiling: Double, bar: CGRect) -> Bool {
        guard !menus.open.isEmpty else { return false }
        return menus.holds(CGPoint(x: mouse.x, y: ceiling - mouse.y), bar: bar) { [menus] in
            let number = NSWindow.windowNumber(
                at: NSPoint(x: $0.x, y: ceiling - $0.y), belowWindowWithWindowNumber: 0)
            // One of our own goes by another number here than in the list of windows.
            return menus.open[number] != nil
                || NSApp?.window(withWindowNumber: number)?.level.rawValue == MenuWatch.level
        }
    }
    /// Look at the window under the pointer. Often enough to notice one arriving
    /// above Shadow, seldom enough to cost nothing.
    func look(at mouse: NSPoint, now: Double, closely: Bool, him: Int = 0) {
        // A display tick and a burst of motion events can all ask whether a
        // Dock menu has closed. One hit test is enough for the same refresh.
        let due = closely ? 1.0 / 60 : overDialog || takesOver ? 0.08 : now - movedAt < 1 ? 0.12 : 0.4
        guard now - askedWindow > due else { return }
        askedWindow = now
        let found = NSWindow.windowNumber(at: mouse, belowWindowWithWindowNumber: 0)
        check(window: found, pet: him, now: now)
    }

    func check(window found: Int, pet him: Int, now: Double) {
        guard found != number || him != asked || now >= nextOrderCheck else { return }
        if found != number {
            awaitingGuide = found > 0 && (awaitingGuide || guide != nil || screenshot)
            guide = nil
        }
        if found != number || him != asked {
            lastOrderRequest = -.infinity
            level = 0
            frame = nil
            belongsToDock = false
            takesOver = false
            overDialog = false
        }
        revision &+= 1
        nextOrderCheck = now + 2
        asked = him
        number = found
        if found <= 0 { screenshot = false; guide = nil }
        requested = found > 0
        requestedAt = requested ? now : -.infinity
        startCheck()
    }

    /// Ask for another frame only until we know if this is an actual move.
    /// Keep a slow reply alive. Asking again must never invalidate it.
    private var lastDragQuery = -Double.infinity
    func followTitleBar(now: Double) {
        guard number > 0, !checking, !requested, now - lastDragQuery >= 1.0 / 30 else { return }
        lastDragQuery = now
        nextOrderCheck = -.infinity
        check(window: number, pet: asked, now: now)
    }

    /// Give a check of a departing Dock menu one moment to finish. A slow
    /// reply must never reserve the pointer indefinitely.
    func keepDock(now: Double) -> Bool {
        belongsToDock || (checking && now - requestedAt < 0.05)
    }

    /// One running query and at most one replacement. Never apply a reply
    /// from an older window, Space, panel or display layout.
    private func startCheck() {
        guard requested, !checking else { return }
        requested = false
        checking = true
        let stamp = revision
        worker.async { [weak self, inspect, number, asked, displays] in
            let reading = inspect(number, asked, displays)
            DispatchQueue.main.async { [weak self] in
                guard let self else { return }
                self.checking = false
                guard self.revision == stamp else {
                    self.startCheck()
                    return
                }
                self.requestedAt = -.infinity
                let different = self.awaitingGuide || self.level != reading.level || self.belongsToDock != reading.dock
                    || self.takesOver != reading.covers || self.overDialog != reading.dialog
                    || self.frame != reading.frame || self.screenshot != reading.screenshot || self.guide != reading.guide
                self.level = reading.level
                self.frame = reading.frame
                self.belongsToDock = reading.dock
                self.takesOver = reading.covers
                self.screenshot = reading.screenshot
                self.awaitingGuide = false
                self.guide = reading.guide
                self.overDialog = reading.dialog
                if reading.covers || reading.dialog || reading.guide != nil {
                    self.nextOrderCheck = ProcessInfo.processInfo.systemUptime + (reading.covers ? 0.075 : 0.16)
                }
                if different { self.changed?() }
            }
        }
    }

    private static func describe(_ found: Int, _ him: Int, _ displays: [CGRect]) -> Reading {
        var ids: [UnsafeRawPointer?] = [UnsafeRawPointer(bitPattern: found)]
        guard let list = CFArrayCreate(nil, &ids, 1, nil),
            let about = (CGWindowListCreateDescriptionFromArray(list) as? [[String: Any]])?.first,
            about[kCGWindowIsOnscreen as String] as? Bool != false
        else { return Reading() }
        let level = about[kCGWindowLayer as String] as? Int ?? 0
        var reading = Reading(level: level)
        if level == 0, let bounds = about[kCGWindowBounds as String] as? NSDictionary,
            let box = CGRect(dictionaryRepresentation: bounds), !displays.contains(where: { box.contains($0) }) {
            reading.frame = box
        }
        if level > Self.ordinary || (NSWindow.Level.modalPanel.rawValue..<NSWindow.Level.mainMenu.rawValue).contains(level),
            let bounds = about[kCGWindowBounds as String] as? NSDictionary,
            let box = CGRect(dictionaryRepresentation: bounds)
        {
            let full = Self.takesOver(level: level, box: box, displays: displays)
            reading.dialog = !full
            reading.covers = full || !Self.above(found, pet: him)
        }
        let owner = about[kCGWindowOwnerPID as String] as? pid_t ?? 0
        // The desktop picture can belong to the Dock as well. That is far below.
        let app = owner > 0 ? NSRunningApplication(processIdentifier: owner) : nil
        let bundle = app?.bundleIdentifier
        reading.dock = level > 0 && bundle?.lowercased() == "com.apple.dock"
        if level > 0, PointerGuide.desktopSurface(bundle) {
            // Keep the normal desktop renderer. Recheck the stacking order
            // if the system panel has come in above us.
            reading.dialog = true
            reading.covers = !Self.above(found, pet: him)
            return reading
        }
        if isSelector(owner: bundle, level: level, coversDisplay: reading.covers && !reading.dialog) {
            reading.screenshot = true
            reading.covers = true
            reading.dialog = false
        }
        if let dict = about[kCGWindowBounds as String] as? NSDictionary, let rect = CGRect(dictionaryRepresentation: dict) {
            reading.guide = PointerGuide.classify(owner: bundle, level: level, bounds: rect,
                full: Self.takesOver(level: level, box: rect, displays: displays),
                selector: reading.screenshot, elevated: reading.dialog,
                command: reading.screenshot && !captureTool(bundle) && screenshotProcess(owner))
        }
        return reading
    }
}
