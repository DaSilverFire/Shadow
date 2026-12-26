// Ordinary mouse target in its own test app. All received events are counted
// by NSView, no global monitors. No input synthesis or accessibility rights.
import AppKit

final class Surface: NSView {
    var primary = 0, secondary = 0, middle = 0, dragged = 0, wheel = 0
    var agreement = 0, clicks = 0, peakError = 0.0
    var label = NSTextField(labelWithString: "")
    var caption = NSTextField(labelWithString: "")
    var target = NSPoint.zero
    var fullscreen = NSButton(title: "Toggle Full Screen", target: nil, action: nil)
    @objc func enter() { window?.toggleFullScreen(nil) }
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = NSColor(calibratedRed: 0.78, green: 0.84, blue: 0.93, alpha: 1).cgColor
        for text in [label, caption] {
            text.textColor = NSColor(calibratedWhite: 0.125, alpha: 1)
            text.font = .monospacedSystemFont(ofSize: 15, weight: .medium)
            addSubview(text)
        }
        fullscreen.target = self
        fullscreen.action = #selector(enter)
        addSubview(fullscreen)
        refresh()
    }
    required init?(coder: NSCoder) { return nil }
    override func layout() {
        super.layout()
        label.frame = NSRect(x: 22, y: bounds.height - 44, width: bounds.width - 44, height: 24)
        caption.frame = NSRect(x: 22, y: bounds.height - 74, width: bounds.width - 44, height: 24)
        fullscreen.frame = NSRect(x: bounds.width - 207, y: 15, width: 186, height: 36)
    }
    override func draw(_ dirtyRect: NSRect) {
        super.draw(dirtyRect)
        NSColor(white: 0.24, alpha: 0.5).setStroke()
        let p = NSBezierPath()
        for dx in [-1, 1] {
            for dy in [-1, 1] {
                p.appendOval(
                    in: CGRect(
                        x: bounds.midX + CGFloat(dx) * 145 - 16,
                        y: bounds.midY + CGFloat(dy) * 69 - 16, width: 32, height: 32))
            }
        }
        p.stroke()
        NSColor.systemIndigo.setFill()
        NSBezierPath(ovalIn: NSRect(x: target.x - 3, y: target.y - 3, width: 6, height: 6)).fill()
    }
    func refresh() {
        label.stringValue =
            "Left \(primary)    Right \(secondary)    Middle \(middle)    Drag \(dragged)    Scroll \(wheel)"
        caption.stringValue =
            "Target agreement \(agreement)/\(clicks)    Largest difference \(String(format:"%.2f",peakError)) pt"
        needsDisplay = true
    }
    func check(_ event: NSEvent) {
        target = convert(event.locationInWindow, from: nil)
        clicks += 1
        // App-directed UI test actions may leave the separate hardware cursor
        // at a different location. Measure actual target coordinates instead.
        let dx = abs(target.x - bounds.midX) - 145
        let dy = abs(target.y - bounds.midY) - 69
        let delta = hypot(dx, dy)
        peakError = max(peakError, delta)
        if delta <= 1 { agreement += 1 }
        refresh()
    }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func mouseDown(with event: NSEvent) {
        primary += 1
        check(event)
    }
    override func rightMouseDown(with event: NSEvent) {
        secondary += 1
        check(event)
    }
    override func otherMouseDown(with event: NSEvent) {
        middle += 1
        check(event)
    }
    override func mouseDragged(with event: NSEvent) {
        dragged += 1
        target = convert(event.locationInWindow, from: nil)
        refresh()
    }
    override func scrollWheel(with event: NSEvent) {
        wheel += 1
        refresh()
    }
}

final class ProbeDelegate: NSObject, NSApplicationDelegate {
    var window: NSWindow?
    func applicationDidFinishLaunching(_ note: Notification) {
        let rect = NSRect(x: 0, y: 0, width: 668, height: 434)
        let win = NSWindow(
            contentRect: rect, styleMask: [.titled, .closable, .resizable, .miniaturizable],
            backing: .buffered, defer: false)
        window = win
        win.title = Bundle.main.infoDictionary?["CFBundleName"] as? String ?? "Pointer Test"
        win.isReleasedWhenClosed = false
        win.collectionBehavior = [.fullScreenPrimary]
        win.contentView = Surface(frame: rect)
        win.center()
        NSApp.activate(ignoringOtherApps: true)
        win.makeKeyAndOrderFront(nil)
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
}
let app = NSApplication.shared
let delegate = ProbeDelegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()
