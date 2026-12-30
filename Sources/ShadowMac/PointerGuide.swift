import AppKit
import ShadowCore

/// A click-through panel for selection and dialog surfaces. Desktop manages
/// cursor ownership separately and can fall back without losing the pet.
final class PointerGuide {
    enum Context: Equatable {
        case selection
        case field
        case dialog(CGRect) // WindowServer coordinates
        case systemOnly

        var canReplacePointer: Bool {
            switch self {
            case .selection, .dialog: return true
            case .field, .systemOnly: return false
            }
        }
    }

    /// Secure Input is also used by ordinary apps. It prevents typing
    /// reactions, but a pointer-only guide uses no keyboard or field data.
    static func resolve(_ window: Context?, shield: Bool, secureInput: Bool,
                        systemSession: Bool) -> Context? {
        if systemSession { return .systemOnly }
        if let window { return window }
        if shield { return .systemOnly }
        return secureInput ? .field : nil
    }

    // The Dock is at level 20, in the range also used for modal windows.
    // Apple’s notification panel is a desktop surface too. Its alert service
    // (UserNotificationCenter) is a different process and still needs a guide.
    static func desktopSurface(_ owner: String?) -> Bool {
        switch owner?.lowercased() {
        case "com.apple.dock", "com.apple.notificationcenterui", "com.apple.notificationcenter", "com.apple.controlcenter":
            return true
        default: return false
        }
    }

    static func permissionOwner(_ bundle: String?) -> Bool {
        switch bundle?.lowercased() {
        case "com.apple.usernotificationcenter", "com.apple.coreservicesuiagent", "com.apple.tccd":
            return true
        default: return false
        }
    }

    static func classify(owner: String?, level: Int, bounds: CGRect, full: Bool,
                         selector: Bool, elevated: Bool, command: Bool = false) -> Context? {
        if selector {
            return Surroundings.captureTool(owner) || command ? .selection : .systemOnly
        }
        if Loft.protected(owner) { return .systemOnly }
        guard !desktopSurface(owner) else { return nil }
        guard !full, elevated || permissionOwner(owner), bounds.width >= 180, bounds.height >= 72 else { return nil }
        return .dialog(bounds)
    }

    /// A small monitor or a wide sheet may leave less room on the sides
    /// than the normal portrait needs. Fit the widest free strip first.
    static func portraitSize(_ size: Double, in area: CGRect, dialog: CGRect?) -> Double {
        let preferred = min(66,max(32,size * 0.72))
        guard let box = dialog else { return preferred }
        let room = max(box.minX-area.minX,area.maxX-box.maxX,box.minY-area.minY,area.maxY-box.maxY)
        return min(preferred,max(24,(room*0.5-8)/0.78))
    }

    /// Keep the guide beside the live selection corner. The pointer is never
    /// moved. A nearby open side wins over the far end of a large rectangle.
    static func selectionPosition(at p: CGPoint, in area: CGRect, size: Double,
                                  dragStart: CGPoint?, cursorRadius: Double) -> CGPoint? {
        let margin = 0.80 * size + 2
        guard area.width > 2 * margin, area.height > 2 * margin else { return nil }
        let safe = area.insetBy(dx: margin, dy: margin)
        let gap = max(6, cursorRadius + 2)
        if let origin = dragStart, origin != p {
            let box = CGRect(x: min(p.x, origin.x), y: min(p.y, origin.y),
                             width: abs(p.x - origin.x), height: abs(p.y - origin.y))
            let exclusion = box.insetBy(dx: -margin, dy: -margin)
            let reach = size * 0.80 + gap
            // Keep the second axis close. Slide along the edge if the
            // selection reaches the top, bottom or side of the display.
            let x = min(safe.maxX - 1, max(safe.minX, p.x - size * 0.18))
            let y = min(safe.maxY - 1, max(safe.minY, p.y + size * 0.18))
            let choices = [CGPoint(x: x, y: p.y + reach), CGPoint(x: p.x - reach, y: y),
                           CGPoint(x: p.x + reach, y: y), CGPoint(x: x, y: p.y - reach)]
            if let spot = choices.first(where: { safe.contains($0) && !exclusion.contains($0) }) { return spot }
        }
        // Leave a little more room for ears when looking up at the pointer.
        // Preserve motion right from the first few points inside a corner.
        let nearX = min(p.x - area.minX, area.maxX - p.x)
        let nearY = min(p.y - area.minY, area.maxY - p.y)
        for above in [true, false] {
            let distance = above ? 0.72 * size + gap : 0.80 * size + max(8, gap)
            let diagonal = distance / sqrt(2.0)
            let dx = max(diagonal, margin + 1 - max(0, nearX - 8) * 0.5)
            let dy = max(diagonal, margin + 1 - max(0, nearY - 8) * 0.5)
            for x in [p.x - dx, p.x + dx] {
                let candidate = CGPoint(x: x, y: p.y + (above ? dy : -dy))
                if safe.contains(candidate) { return candidate }
            }
        }
        return nil
    }

    /// Use the closest free edge of a dialog, keeping all controls clear.
    static func position(at pointer: CGPoint, in area: CGRect, size: Double,
                         avoiding box: CGRect?) -> CGPoint? {
        let radius = size * 0.78
        let padding = radius + 7
        let safe = area.insetBy(dx: padding, dy: padding)
        guard safe.width > 0, safe.height > 0 else { return nil }
        let left = pointer.x - radius - 28, right = pointer.x + radius + 28
        let up = pointer.y + radius + 17, down = pointer.y - radius - 17
        var choices = [CGPoint(x:left,y:up),CGPoint(x:left,y:down),
                       CGPoint(x:right,y:up),CGPoint(x:right,y:down)]
        if let box {
            let sides = [CGPoint(x:box.minX-padding,y:pointer.y), CGPoint(x:box.maxX+padding,y:pointer.y),
                         CGPoint(x:pointer.x,y:box.maxY+padding),CGPoint(x:pointer.x,y:box.minY-padding)]
            choices = sides.sorted { a,b in
                hypot(a.x-pointer.x,a.y-pointer.y) < hypot(b.x-pointer.x,b.y-pointer.y)
            } + choices
        }
        let exclusion = box?.insetBy(dx: -radius-4, dy: -radius-4) ?? .null
        func clear(_ p: CGPoint) -> Bool {
            !exclusion.contains(p) && hypot(p.x-pointer.x,p.y-pointer.y) > radius+17
        }
        if let spot = choices.first(where: { safe.contains($0) && clear($0) }) { return spot }
        return choices.map { item in
            CGPoint(x:min(safe.maxX,max(safe.minX,item.x)),y:min(safe.maxY,max(safe.minY,item.y)))
        }.first(where: clear)
    }

    private(set) var panel: CompanionPanel?
    private var dragStart: CGPoint?
    private var lastOrder = -Double.infinity
    private var lastWindow = 0
    private let movement = SelectionMotion()
    private var lastCheck = -Double.infinity
    private var aboveTarget = false
    private var active = false

    private func setup(_ display: Display) -> CompanionPanel {
        if let panel, panel.frame == display.frame { return panel }
        // A selection may start on another display. Keep its global origin.
        let start = dragStart
        clear()
        dragStart = start
        let fresh = CompanionPanel(on: display)
        fresh.level = CompanionPanel.pointerLevel
        panel = fresh
        return fresh
    }

    func show(_ context: Context, at mouse: CGPoint, display: Display, ceiling: Double,
              model: CatModel, size: Double, pet: Bool, held: Bool, now: Double,
              target: Int, reduced: Bool, style: DotStyle = DotStyle(), theme: PointerTheme? = nil,
              customPointer: Bool = true) {
        guard context != .systemOnly else { clear(); return }
        let page = setup(display)
        if context != .selection || !pet { movement.reset() }
        let dialog: CGRect?
        switch context {
        case .dialog(let r):
            dialog = CGRect(x:r.minX, y:ceiling-r.maxY, width:r.width, height:r.height)
            dragStart = nil
        case .field:
            dragStart = nil
            dialog = nil
        case .selection:
            dialog = nil
            if held && dragStart == nil { dragStart = mouse }
            if !held { dragStart = nil }
        case .systemOnly: return
        }
        let scale = Self.portraitSize(size, in: display.frame, dialog: dialog)
        let spot = context == .selection
            ? Self.selectionPosition(at: mouse, in: display.frame, size: scale,
                                     dragStart: dragStart, cursorRadius: customPointer ? style.radius : 11)
            : Self.position(at: mouse, in: display.frame, size: scale, avoiding: dialog)
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        let hotspot = CGPoint(x:mouse.x-display.frame.minX, y:mouse.y-display.frame.minY)
        if pet, let center = spot {
            let yaw = center.x < mouse.x ? 0.57 : -0.57
            let phase = reduced ? 0.1 : now.truncatingRemainder(dividingBy: 3.6) / 3.6
            let pose = context == .selection
                ? movement.pose(model: model, at: mouse, center: center, size: scale, held: held, now: now, reduced: reduced)
                : model.portrait(.idle, phase:phase, yaw:yaw, size:scale)
            let root = CGPoint(x:center.x-display.frame.minX,y:center.y-display.frame.minY-scale*0.31)
            page.surface.showGuide(model, pose, at:root)
        } else {
            page.surface.hideGuidePet()
        }
        // Keep the saved shape, size and palette. Decorative motion stays
        // out of prompts so it never trails across controls or field text.
        var ink = style
        if context != .selection {
            ink.ornaments = nil
            ink.details.shape = style.details.shape
        }
        page.surface.showGuidePointer(at: customPointer ? hotspot : nil, style: ink, theme: theme, now: now)
        if !page.isVisible || target != lastWindow || now - lastOrder > 0.5 {
            page.orderFrontRegardless()
            lastCheck = -.infinity
            lastOrder = now
            lastWindow = target
        }
        active = true
    }

    /// Never ask the system to hide its cursor until our replacement is
    /// actually visible above the confirmed selection or ordinary dialog.
    func visiblePointer(above target: Int, now: Double) -> Bool {
        guard let page = panel, page.surface.guidePointer != nil,
              page.isShowing(now: now), target > 0, target == lastWindow else { return false }
        if now - lastCheck >= 0.12 {
            aboveTarget = Surroundings.above(target, pet: page.windowNumber)
            lastCheck = now
        }
        return aboveTarget
    }

    func suppressPointer(now: Double) {
        panel?.surface.showGuidePointer(at: nil, style: DotStyle(), theme: nil, now: now)
    }

    func clear() {
        guard active || panel != nil else { return }
        movement.reset()
        lastCheck = -.infinity
        aboveTarget = false
        panel?.hideCat()
        panel?.close()
        panel = nil
        active = false
        lastWindow = 0
        dragStart = nil
    }
}
