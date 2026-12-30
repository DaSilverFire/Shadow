import AppKit
import ShadowCore

/// A normal, click-through panel for system UIs that supply their own cursor.
/// It never owns, moves, hides or substitutes the cursor.
final class PointerGuide {
    enum Context: Equatable {
        case selection
        case field
        case dialog(CGRect) // WindowServer coordinates
        case systemOnly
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

    static func classify(owner: String?, level: Int, bounds: CGRect, full: Bool,
                         selector: Bool, elevated: Bool, command: Bool = false) -> Context? {
        if selector {
            return Surroundings.captureTool(owner) || command ? .selection : .systemOnly
        }
        if Loft.protected(owner) { return .systemOnly }
        let permission = ["com.apple.UserNotificationCenter", "com.apple.CoreServicesUIAgent",
                          "com.apple.usernotificationcenter", "com.apple.tccd"].contains(owner ?? "")
        guard !full, elevated || permission, bounds.width >= 180, bounds.height >= 72 else { return nil }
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

    // Keep the crosshair, its coordinate label and the entire dialog
    // unobstructed. The pet sits outside the rectangle during a drag.
    static func position(at pointer: CGPoint, in area: CGRect, size: Double,
                         avoiding box: CGRect?, dragStart: CGPoint?) -> CGPoint? {
        let radius = size * 0.78
        let padding = radius + 7
        let safe = area.insetBy(dx: padding, dy: padding)
        guard safe.width > 0, safe.height > 0 else { return nil }
        let left = pointer.x - radius - 28
        let right = pointer.x + radius + 28
        let up = pointer.y + radius + 17
        let down = pointer.y - radius - 17
        var choices = [CGPoint(x:left,y:up),CGPoint(x:left,y:down),
                       CGPoint(x:right,y:up),CGPoint(x:right,y:down)]
        if let box {
            choices = [CGPoint(x:box.minX-padding,y:pointer.y), CGPoint(x:box.maxX+padding,y:pointer.y),
                       CGPoint(x:pointer.x,y:box.maxY+padding),CGPoint(x:pointer.x,y:box.minY-padding)] + choices
        }
        var exclusion = box?.insetBy(dx: -radius-4, dy: -radius-4) ?? .null
        if let origin = dragStart {
            let selection = CGRect(x:min(origin.x,pointer.x),y:min(origin.y,pointer.y),
                width:abs(origin.x-pointer.x),height:abs(origin.y-pointer.y))
            exclusion = selection.insetBy(dx: -radius-3, dy: -radius-3)
            // If a drag reaches a display edge, try the nearest free side.
            let sides = [CGPoint(x:selection.minX-padding,y:pointer.y),
                         CGPoint(x:selection.maxX+padding,y:pointer.y),
                         CGPoint(x:pointer.x,y:selection.minY-padding),
                         CGPoint(x:pointer.x,y:selection.maxY+padding)]
            choices += sides.sorted { a,b in
                hypot(a.x-pointer.x,a.y-pointer.y) < hypot(b.x-pointer.x,b.y-pointer.y)
            }
        }
        let candidates = choices.map { item in
            CGPoint(x:min(safe.maxX,max(safe.minX,item.x)),y:min(safe.maxY,max(safe.minY,item.y)))
        }.filter { p in hypot(p.x-pointer.x,p.y-pointer.y) > radius+17 }
        if let outside = candidates.first(where: { !exclusion.contains($0) }) { return outside }
        // With a nearly full-screen selection there may be no outside.
        // Keep the pet beside the live corner, but never cover a dialog.
        return box == nil ? candidates.first : nil
    }

    private(set) var panel: CompanionPanel?
    private var dragStart: CGPoint?
    private var lastOrder = -Double.infinity
    private var lastWindow = 0
    private var marker = CALayer()
    private var active = false

    private func setup(_ display: Display) -> CompanionPanel {
        if let panel, panel.frame == display.frame { return panel }
        clear()
        let fresh = CompanionPanel(on: display)
        fresh.level = CompanionPanel.pointerLevel
        let mount = CALayer()
        mount.zPosition = 200
        // Leave the crosshair axes clear. The saved dot occupies the centre.
        let arcs = CGMutablePath()
        for quarter in 0..<4 {
            let base = CGFloat(quarter) * .pi / 2
            let start = base + .pi / 12
            arcs.move(to: CGPoint(x: 11 * cos(start), y: 11 * sin(start)))
            arcs.addArc(center: .zero, radius: 11, startAngle: start, endAngle: base + 5 * .pi / 12, clockwise: false)
        }
        for width in [4.0, 1.8] {
            let circle = CAShapeLayer()
            circle.path = arcs
            circle.fillColor = nil
            circle.strokeColor = width > 2 ? CGColor(gray:0.06,alpha:0.91) : CGColor(gray:1,alpha:0.96)
            circle.lineWidth = width
            circle.contentsScale = fresh.backingScaleFactor
            mount.addSublayer(circle)
        }
        fresh.surface.layer?.addSublayer(mount)
        marker = mount
        panel = fresh
        return fresh
    }

    func show(_ context: Context, at mouse: CGPoint, display: Display, ceiling: Double,
              model: CatModel, size: Double, pet: Bool, held: Bool, now: Double,
              target: Int, reduced: Bool, style: DotStyle = DotStyle(), theme: PointerTheme? = nil) {
        guard context != .systemOnly else { clear(); return }
        let page = setup(display)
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
        let spot = Self.position(at: mouse, in: display.frame, size: scale, avoiding: dialog, dragStart: dragStart)
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        marker.position = CGPoint(x:mouse.x-display.frame.minX, y:mouse.y-display.frame.minY)
        marker.isHidden = context != .selection || theme != nil
        let extent = max(11,style.radius+5) / 11
        marker.setAffineTransform(CGAffineTransform(scaleX: extent, y: extent))
        if pet, let center = spot {
            let yaw = center.x < mouse.x ? 0.57 : -0.57
            let phase = reduced ? 0.1 : now.truncatingRemainder(dividingBy: 3.6) / 3.6
            let pose = model.portrait(.idle, phase:phase, yaw:yaw, size:scale)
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
        page.surface.showGuidePointer(at: marker.position, style: ink, theme: theme, now: now)
        if !page.isVisible || target != lastWindow || now - lastOrder > 0.5 {
            page.orderFrontRegardless()
            lastOrder = now
            lastWindow = target
        }
        active = true
    }

    func clear() {
        guard active || panel != nil else { return }
        marker.removeFromSuperlayer()
        panel?.hideCat()
        panel?.close()
        panel = nil
        active = false
        lastWindow = 0
        dragStart = nil
    }
}
