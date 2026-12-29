import AppKit
import ApplicationServices
import Carbon.HIToolbox

/// Main-thread state. A drawing program still gets a useful default when it
/// exposes no tools, or Shadow has no Accessibility access. Never request it.
final class ArtToolWatch {
    private static let apps: Set<String> = [
        "com.apple.pixelmator", "com.pixelmatorteam.pixelmator.x", "com.pixelmatorteam.pixelmator",
        "com.orama-interactive.pixelorama", "org.kde.krita", "org.krita", "com.adobe.photoshop",
        "com.adobe.photoshop.beta", "com.adobe.illustrator", "com.celsys.clipstudiopaint",
        "com.autodesk.sketchbook", "com.autodesk.sketchbookpro", "com.sketchbook.sketchbookpro",
        "com.seriflabs.affinityphoto", "com.seriflabs.affinityphoto2",
        "com.seriflabs.affinitydesigner", "com.seriflabs.affinitydesigner2",
        "com.soggywaffles.paintbrush", "jp.co.celsys.clipstudiopaint",
        "com.autodesk.mas.sketchbookpro", "com.sketchbook.sketchbook",
        "org.inkscape.inkscape", "org.gimp.gimp-2.10", "org.gimp.gimp-3.0"
    ]
    static func recognizes(_ bundleID: String) -> Bool { apps.contains(bundleID.lowercased()) }

    struct Target: Equatable {
        let pid: pid_t
        let bundle: String

        init?(_ pid: pid_t, _ bundle: String) {
            guard pid > 0, ArtToolWatch.recognizes(bundle) else { return nil }
            self.pid = pid
            self.bundle = bundle.lowercased()
        }

        var active: Bool {
            guard !IsSecureEventInputEnabled(), let app = NSRunningApplication(processIdentifier: pid),
                  app.isActive, !app.isTerminated else { return false }
            return app.bundleIdentifier?.lowercased() == bundle
        }

        var fallback: Int32 {
            bundle == "com.orama-interactive.pixelorama" || bundle == "org.inkscape.inkscape"
                || bundle == "com.adobe.illustrator" ? 2 : 1
        }
    }

    enum Result: Equatable { case tool(Int32), unknown, unavailable }
    typealias Probe = (Target, CGPoint?) -> Result
    private let probe: Probe
    private let canPublish: (Target) -> Bool
    private let queue = DispatchQueue(label: "Shadow.artTools", qos: .utility)
    private var generation: UInt = 0
    private var target: Target?
    private var running = false
    private var click: CGPoint?
    private var next = -Double.infinity
    private var retry = -Double.infinity
    private(set) var current: Int32 = 0
    // Explicit extra apps use the brush without querying their controls.
    // A zero from a recognized eraser is different from an unknown app.
    var automaticTool: Int32 { target == nil ? 1 : current }
    var changed: (() -> Void)?

    convenience init() {
        self.init(canPublish: { $0.active }, probe: Palette.read)
    }

    init(canPublish: @escaping (Target) -> Bool, probe: @escaping Probe) {
        self.canPublish = canPublish
        self.probe = probe
    }

    func follow(_ app: NSRunningApplication?) {
        followTarget(app.flatMap { Target($0.processIdentifier, $0.bundleIdentifier ?? "") })
    }

    func followTarget(_ nextTarget: Target?) {
        guard nextTarget != target else { return }
        generation &+= 1
        target = nextTarget
        current = nextTarget?.fallback ?? 0
        next = -.infinity
        retry = -.infinity
        click = nil
    }

    /// Called from the existing cursor tick. There is no input monitor or polling timer.
    /// A fresh press supersedes an outstanding selection query. During a slow
    /// reply only the latest press is retained, and switching apps discards it.
    func sample(at screenPoint: CGPoint, pressed: Bool, now: Double) {
        guard let target, now.isFinite, now >= retry else { return }
        if pressed, screenPoint.x.isFinite, screenPoint.y.isFinite {
            generation &+= 1
            click = screenPoint
        }
        guard !running, click != nil || now >= next else { return }
        let point = click
        click = nil
        running = true
        next = now + 0.85
        let stamp = generation
        queue.async { [weak self, probe] in
            let answer = probe(target, point)
            DispatchQueue.main.async { [weak self] in
                guard let self else { return }
                self.running = false
                guard stamp == self.generation else { return }
                switch answer {
                case .unavailable:
                    self.retry = now + 15
                case .unknown:
                    break
                case .tool(let tool):
                    guard tool != self.current, self.canPublish(target) else { return }
                    self.current = tool
                    self.changed?()
                }
            }
        }
    }

    /// Exact tool names and identifiers only. A brush size slider or pencil
    /// settings popover must never change the carried item.
    static func classify(_ label: String) -> Int32? {
        guard label.utf8.count <= 80 else { return nil }
        var s = label.lowercased().trimmingCharacters(in: .whitespacesAndNewlines)
        if s.count >= 4, s.hasSuffix(")"), s.suffix(4).hasPrefix(" (") { s.removeLast(4) }
        s = s.filter { $0 != " " && $0 != "-" && $0 != "_" }
        if s.hasSuffix("tool") { s.removeLast(4) }
        if s.hasPrefix("tool") { s.removeFirst(4) }
        switch s {
        case "brush", "paint", "paintbrush", "drawbrush", "airbrush", "mixerbrush",
             "freehandbrush", "watercolor", "kistoolbrush":
            return 1
        case "pencil", "pixelpencil", "pixelpaint", "pen", "drawwithpen", "inkpen",
             "freeformpen", "freehandpen", "graphite", "crayon", "sketchpencil":
            return 2
        case "eraser", "erase", "erasebrush", "smarterase", "rubber", "selection", "lasso",
             "colorpicker", "eyedropper", "type", "text", "move", "arrange", "zoom",
             "crop", "hand", "fill", "paintbucket", "gradient", "colorfill", "shapes":
            return 0
        default: return nil
        }
    }
}

/// Read only the roles of top-level controls and static labels on tool buttons.
/// Never inspect the document tree, text fields, window titles or image pixels.
private struct Palette {
    let pid: pid_t
    private let deadline = ProcessInfo.processInfo.systemUptime + 0.045
    private var available: Bool { ProcessInfo.processInfo.systemUptime < deadline }

    static func read(_ target: ArtToolWatch.Target, _ point: CGPoint?) -> ArtToolWatch.Result {
        guard target.active else { return .unknown }
        guard AXIsProcessTrusted() else { return .unavailable }
        let root = AXUIElementCreateApplication(target.pid)
        let palette = Palette(pid: target.pid)
        AXUIElementSetMessagingTimeout(root, 0.018)
        if let point {
            var hit: AXUIElement?
            if AXUIElementCopyElementAtPosition(root, Float(point.x), Float(point.y), &hit) == .success,
               let hit, let choice = palette.pressed(hit) { return .tool(choice) }
            return .unknown
        }
        guard let window = palette.element(root, kAXFocusedWindowAttribute) else { return .unknown }
        for item in palette.children(window, 24) where palette.available {
            if palette.isTools(item), let choice = palette.selection(in: item, depth: 0) {
                return .tool(choice)
            }
        }
        return .unknown
    }

    private func attribute(_ item: AXUIElement, _ key: String) -> CFTypeRef? {
        guard available else { return nil }
        AXUIElementSetMessagingTimeout(item, 0.018)
        var value: CFTypeRef?
        return AXUIElementCopyAttributeValue(item, key as CFString, &value) == .success ? value : nil
    }

    private func element(_ item: AXUIElement, _ key: String) -> AXUIElement? {
        guard let value = attribute(item, key), CFGetTypeID(value) == AXUIElementGetTypeID() else { return nil }
        return (value as! AXUIElement)
    }

    private func children(_ item: AXUIElement, _ limit: Int) -> [AXUIElement] {
        guard available else { return [] }
        AXUIElementSetMessagingTimeout(item, 0.018)
        var list: CFArray?
        guard AXUIElementCopyAttributeValues(item, kAXChildrenAttribute as CFString, 0, limit, &list) == .success,
              let children = list as? [AXUIElement] else { return [] }
        return children
    }

    private func role(_ item: AXUIElement) -> String {
        var owner: pid_t = 0
        guard AXUIElementGetPid(item, &owner) == .success, owner == pid else { return "" }
        return attribute(item, kAXRoleAttribute) as? String ?? ""
    }
    private func isTools(_ item: AXUIElement) -> Bool {
        let kind = role(item)
        if kind == kAXToolbarRole { return true }
        guard [kAXGroupRole, kAXRadioGroupRole].contains(kind),
              let id = attribute(item, kAXIdentifierAttribute) as? String else { return false }
        return ["tools","toolbox","toolpalette","toolbar","toolsbar","toolsidebar"].contains(id.lowercased())
    }
    private func name(_ button: AXUIElement) -> Int32? {
        guard !IsSecureEventInputEnabled() else { return nil }
        for key in [kAXIdentifierAttribute, kAXDescriptionAttribute, kAXHelpAttribute] {
            if let label = attribute(button, key) as? String, let value = ArtToolWatch.classify(label) {
                return value
            }
        }
        return nil
    }
    private func pressed(_ hit: AXUIElement) -> Int32? {
        let kind = role(hit)
        guard [kAXRadioButtonRole, kAXCheckBoxRole, kAXButtonRole].contains(kind) else { return nil }
        // Some custom tool strips present as an unnamed group instead of a
        // toolbar. In that case accept only a tool-specific control identifier.
        if let id = attribute(hit, kAXIdentifierAttribute) as? String, id.lowercased().contains("tool"),
           let value = ArtToolWatch.classify(id) { return value }
        var parent = hit
        for _ in 0..<4 {
            guard let next = element(parent,kAXParentAttribute) else { break }
            if isTools(next) { return name(hit) }
            guard [kAXGroupRole, kAXRadioGroupRole].contains(role(next)) else { break }
            parent = next
        }
        return nil
    }
    private func selection(in strip: AXUIElement, depth: Int) -> Int32? {
        for button in children(strip, depth == 0 ? 48 : 12) where available {
            let kind = role(button)
            if [kAXRadioButtonRole,kAXCheckBoxRole,kAXButtonRole].contains(kind) {
                let selected = (attribute(button, kAXSelectedAttribute) as? Bool) == true
                // Only radio/check buttons expose a numeric switch state.
                if selected || (kind != kAXButtonRole && (attribute(button, kAXValueAttribute) as? NSNumber)?.intValue == 1) {
                    if let choice = name(button) { return choice }
                }
            } else if depth == 0, [kAXGroupRole,kAXRadioGroupRole].contains(kind),
                      let choice = selection(in: button, depth: depth+1) { return choice }
        }
        return nil
    }
}
