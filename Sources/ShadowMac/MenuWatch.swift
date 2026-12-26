import AppKit
import CoreGraphics

/// Knows which menus are open, in any app, and whether the pointer is on one. Menus
/// come with a click, so windows are only looked over after one, or while one is
/// showing, or when the pointer turns out to be on something as high as a menu.
/// Points here are measured from the top left of the main display.
struct MenuWatch {
    struct Window {
        let level: Int
        let box: CGRect
        var own = false
    }
    /// Menus, and panels that came out of the menu bar, like Control Center.
    private(set) var open: [Int: CGRect] = [:]
    private var before: Set<Int>?  // what was there already is no menu of this click's
    private var fromBar = false
    private var pressedAt = -Double.infinity
    private var askedAt = -Double.infinity

    static let level = Int(CGWindowLevelForKey(.popUpMenuWindow))
    static let patience = 0.8

    mutating func pressed(now: Double, onBar: Bool, raised: [Int: Window]) {
        before = Set(raised.keys).subtracting(open.keys)
        fromBar = onBar
        pressedAt = now
        askedAt = now
    }
    /// A click may have opened one that isn't up yet.
    func isExpecting(now: Double) -> Bool { now - pressedAt < Self.patience }
    /// Whether it is time to look over the windows. `under` is the one the pointer is on.
    func isDue(now: Double, under: Int, level: Int, moving: Bool) -> Bool {
        if before == nil { return true }
        if level == Self.level, open[under] == nil, before?.contains(under) == false { return true }
        if isExpecting(now: now) { return now - askedAt > 0.04 }
        return !open.isEmpty && now - askedAt > (moving ? 0.12 : 0.4)
    }
    mutating func update(now: Double, raised: [Int: Window], bar: CGRect) {
        askedAt = now
        guard let before else {
            // The very first look only says what is always there.
            self.before = Set(raised.keys)
            return
        }
        let fresh = isExpecting(now: now) && fromBar
        open = raised.filter { id, w in
            // Of our own windows only menus are looked at, and they may already be up by
            // the time we hear of them.
            if open[id] != nil || w.own { return true }
            guard !before.contains(id), w.box.width > 24, w.box.height > 12 else { return false }
            return w.level == Self.level || (fresh && Self.hangs(w.box, from: bar))
        }.mapValues(\.box)
    }
    /// Something that opened right below the menu bar. Notification Center covers the
    /// whole display and mostly shows nothing there, so that one doesn't count.
    private static func hangs(_ box: CGRect, from bar: CGRect) -> Bool {
        box.minY < bar.maxY + 30 && box.maxY > bar.maxY + 24 && box.width < 800
            && box.intersects(bar.insetBy(dx: 0, dy: -30))
    }
    /// On a menu, or so close that he would cover its first lines: at the corner where
    /// it was clicked open, or on the menu bar right above it. `touches` tells whether a
    /// click at some point would land on a menu. They have a wide border of nothing, so
    /// their frames only say when it is worth asking.
    func holds(_ p: CGPoint, bar: CGRect, touches: (CGPoint) -> Bool) -> Bool {
        let onBar = bar.contains(p)
        let below = CGPoint(x: p.x, y: bar.maxY + 10)
        guard open.values.contains(where: { $0.insetBy(dx: -8, dy: -8).contains(onBar ? below : p) }) else {
            return false
        }
        return touches(p) || touches(onBar ? below : CGPoint(x: p.x + 7, y: p.y + 7))
    }

    /// Every window that floats above ordinary ones and below him. Of our own, only menus.
    static func raisedWindows() -> [Int: Window] {
        let all =
            CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID)
            as? [[String: Any]] ?? []
        let own = ProcessInfo.processInfo.processIdentifier
        var found: [Int: Window] = [:]
        for w in all {
            let mine = w[kCGWindowOwnerPID as String] as? pid_t == own
            guard let layer = w[kCGWindowLayer as String] as? Int, layer > 0, layer < level + 2,
                layer == level || !mine,
                w[kCGWindowAlpha as String] as? Double ?? 1 > 0.01,
                let number = w[kCGWindowNumber as String] as? Int,
                let bounds = w[kCGWindowBounds as String] as? NSDictionary,
                let box = CGRect(dictionaryRepresentation: bounds)
            else { continue }
            found[number] = Window(level: layer, box: box, own: mine)
        }
        return found
    }
}
