import AppKit
import ApplicationServices
import ShadowCore

/// All coordinates here have the engine's downward Y axis, in points. A display can be
/// left of the main one or above it. A seat is the root on the floor, below the head.
enum WritingField: Equatable {
    case box(CGRect)
    case otherControl
    case unknown
    case secure

    /// Query the focused control, never its value, children, selection, title or surrounding text.
    /// Some apps have no accessible text field and most installs have no Accessibility access.
    /// Don't ask for it. Only this optional lookup runs off the main thread.
    static func inApp(_ pid: pid_t, ceiling: Double) -> Self {
        guard pid > 0, AXIsProcessTrusted() else { return .unknown }
        let app = AXUIElementCreateApplication(pid)
        AXUIElementSetMessagingTimeout(app, 0.055)
        func attribute(_ element: AXUIElement, _ key: String) -> CFTypeRef? {
            var answer: CFTypeRef?
            guard AXUIElementCopyAttributeValue(element, key as CFString, &answer) == .success else { return nil }
            return answer
        }
        guard let focus = attribute(app, kAXFocusedUIElementAttribute),
            CFGetTypeID(focus) == AXUIElementGetTypeID() else { return .unknown }
        let field = focus as! AXUIElement
        AXUIElementSetMessagingTimeout(field, 0.055)
        guard let role = attribute(field, kAXRoleAttribute) as? String else { return .unknown }
        if [kAXButtonRole, kAXCheckBoxRole, kAXRadioButtonRole, kAXSliderRole, kAXMenuItemRole].contains(role) {
            return .otherControl
        }
        guard [kAXTextAreaRole, kAXTextFieldRole, kAXComboBoxRole].contains(role) else { return .unknown }
        if attribute(field, kAXSubroleAttribute) as? String == kAXSecureTextFieldSubrole { return .secure }
        var at = CGPoint.zero
        var size = CGSize.zero
        guard let point = attribute(field, kAXPositionAttribute), CFGetTypeID(point) == AXValueGetTypeID(),
            let dims = attribute(field, kAXSizeAttribute), CFGetTypeID(dims) == AXValueGetTypeID(),
            AXValueGetValue(point as! AXValue, .cgPoint, &at),
            AXValueGetValue(dims as! AXValue, .cgSize, &size),
            at.x.isFinite, at.y.isFinite, size.width.isFinite, size.height.isFinite,
            size.width >= 4, size.height >= 4 else { return .unknown }
        return .box(CGRect(x: at.x, y: at.y - ceiling, width: size.width, height: size.height))
    }

    /// Leave room for the ears above, the tail on either side and the little keyboard in front.
    /// Only step out when the current silhouette (or the pointer under the paws) covers the field.
    func seat(root: SCPoint, pointer: SCPoint, size: Double, screen: SCDisplay, nearText: Bool) -> SCPoint? {
        let visible = CGRect(x: screen.left, y: screen.top, width: screen.width, height: screen.height)
        // Facing the keyboard the tip of the tail extends further to the right.
        let head = size * 0.56 + 6, tail = size * 0.74 + 6
        let top = size * 1.08 + 6, base = size * 0.23 + 6
        let here = CGPoint(x: root.x, y: root.y)
        let tip = CGPoint(x: pointer.x, y: pointer.y)
        let left = visible.minX + head, right = visible.maxX - tail
        let high = visible.minY + top, low = visible.maxY - base
        guard left < right, high < low else { return nil }
        let x = min(right, max(left, here.x)), y = min(low, max(high, here.y))
        func nearest(_ box: CGRect) -> SCPoint? {
            let sides = [
                CGPoint(x: x, y: box.minY - base), CGPoint(x: x, y: box.maxY + top),
                CGPoint(x: box.minX - tail, y: y), CGPoint(x: box.maxX + head, y: y),
            ]
            // A step into the depth of the screen covers more ground.
            func cost(_ p: CGPoint) -> Double { hypot(p.x - here.x, (p.y - here.y) * 1.36) }
            return sides.filter { (left...right).contains($0.x) && (high...low).contains($0.y) }
                .min { cost($0) < cost($1) }.map { SCPoint(x: $0.x, y: $0.y) }
        }
        switch self {
        case .secure, .otherControl: return nil
        case .box(let box):
            let occupied = CGRect(x: here.x - tail, y: here.y - top, width: 2 * tail, height: top + base)
            guard visible.intersects(box), box.intersects(occupied) || box.contains(tip) else { return nil }
            if let outside = nearest(box) { return outside }
        case .unknown:
            guard nearText else { return nil }
        }
        // A full-screen document has no outside. Keep the writing line clear instead.
        // Allow for multi-line chat boxes when the only hint is the I-beam.
        let half = max(56, size * 0.58)
        return nearest(CGRect(x: tip.x - 176, y: tip.y - half, width: 352, height: half * 2))
    }
}

/// Uses the same aggregate counter as the typing animation. A burst gets one short,
/// asynchronous geometry lookup. A pointer move, tap or app switch cancels stale replies.
final class TypingSpace {
    var parkedForWriting: Bool { parked != nil }
    func recentlyTyped(_ now: Double) -> Bool { now-lastHit < 1.4 }
    typealias Lookup = (pid_t, Double) -> WritingField
    private let queue = DispatchQueue(label: "Shadow.typingSpace", qos: .utility)
    private let lookup: Lookup
    private var generation: UInt = 0
    private var previous: UInt32?
    private var lastHit = -Double.infinity
    private var recentText = -Double.infinity
    private var pressedAt = -Double.infinity
    private var run = 0
    private var near = SCPoint()
    private var field: WritingField?
    private var asked = false
    private var parked: SCPoint?
    private var dimensions = 0.0
    private var display = CGPoint.zero
    private var start = SCPoint()

    init(lookup: @escaping Lookup = WritingField.inApp) { self.lookup = lookup }

    /// The trackpad keeps the last gesture's kind and serial after lift-off.
    /// Only the live gesture or a tap just delivered can preempt typing.
    static func available(after gesture: SCGesture, now: Double) -> Bool {
        gesture.live == 0 && (gesture.kind == 0 || now - gesture.at > 0.7)
    }

    func clear() {
        generation &+= 1
        previous = nil
        run = 0
        lastHit = -.infinity
        recentText = -.infinity
        pressedAt = -.infinity
        field = nil
        asked = false
        parked = nil
    }

    func step(_ input: SCInput, count: UInt32, root: SCPoint, size: Double, screen: SCDisplay,
              ceiling: Double, textCursor: @autoclosure () -> Bool) -> SCPoint? {
        let now = input.now
        let click = input.pressed & 1 != 0
        let origin = CGPoint(x: screen.left, y: screen.top)
        if input.held != 0 || input.pressed != 0 || abs(input.scroll) > 0.001 ||
            hypot(input.pointer.x - near.x, input.pointer.y - near.y) > 4 || dimensions != size || display != origin
        {
            let lastClick = pressedAt
            clear()
            near = input.pointer
            dimensions = size
            display = origin
            if click || input.held & 1 != 0 {
                pressedAt = click ? now : lastClick
                if textCursor() { recentText = now }
            }
            previous = count
            return nil
        }
        defer { previous = count }
        let delta = count &- (previous ?? count)
        if delta > 0 && delta < 40 {
            if now - lastHit > 1.4 {
                run = 0
                asked = false
                field = nil
                generation &+= 1
            }
            run += min(12, Int(delta))
            lastHit = now
            if textCursor() { recentText = now }
            // Start the query on the second press, before the fourth qualifies as typing.
            if run >= 2 && !asked {
                asked = true
                let stamp = generation
                start = root
                let pid = NSWorkspace.shared.frontmostApplication?.processIdentifier ?? 0
                queue.async { [weak self, lookup] in
                    let answer = lookup(pid, ceiling)
                    DispatchQueue.main.async { [weak self] in
                        guard let self, self.generation == stamp else { return }
                        self.field = answer
                    }
                }
            }
        }
        if run >= 4, let field, now - lastHit < 1.4 {
            self.field = nil
            if field == .secure || field == .otherControl { parked = nil }
            else if let seat = field.seat(root: start, pointer: input.pointer, size: size, screen: screen,
                                         nearText: now - recentText < 4 || now - pressedAt < 3.5) {
                parked = seat
            }
        }
        // The field is still there during a pause in typing. Wait here until the mouse is used.
        return parked
    }
}
