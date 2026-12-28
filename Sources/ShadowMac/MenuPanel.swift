import AppKit
import SwiftUI

/// The whole app, dropped down from its cat in the menu bar. It has the pages of the window,
/// as high as each of them needs, and goes away as soon as you turn to something else.
final class MenuPanel: NSPanel, NSWindowDelegate {
    static let width = 380.0
    static let corner = 20.0
    private let activity = WindowActivity()
    private let transport: Transport
    private let content = NSView()
    private var host: NSView?
    private var outside: Any?
    /// The top edge and the middle of the panel stay where they are while its height changes.
    private var hangsFrom = NSPoint.zero
    private var area = NSRect.zero
    private var wanted = 541.0
    var didClose: (() -> Void)?

    init(prefs: Preferences, album: CatAlbum, sounds: Soundboard, transport: Transport) {
        self.transport = transport
        super.init(
            contentRect: NSRect(x: 0, y: 0, width: Self.width, height: 541),
            styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        title = "Shadow"
        isOpaque = false
        backgroundColor = .clear
        hasShadow = true
        hidesOnDeactivate = false
        isReleasedWhenClosed = false
        isMovable = false
        isExcludedFromWindowsMenu = true
        animationBehavior = .none
        level = .statusBar
        collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .transient, .ignoresCycle]
        delegate = self
        content.wantsLayer = true
        content.layer?.cornerRadius = Self.corner
        content.layer?.cornerCurve = .continuous
        content.layer?.masksToBounds = true
        contentView = content
        let grown: (Double) -> Void = { [weak self] in self?.fit($0) }
        let pages = NSHostingView(
            rootView: AppPages(
                place: .panel, album: album, sounds: sounds, prefs: prefs, activity: activity, transport: transport
            )
            .frame(width: Self.width).fixedSize(horizontal: false, vertical: true)
            .background(
                GeometryReader { g in
                    Color.clear.onAppear { grown(g.size.height) }
                        .onChange(of: g.size.height) { _, high in grown(high) }
                }))
        pages.sizingOptions = []
        pages.safeAreaRegions = []
        content.addSubview(pages)
        host = pages
        fit(pages.fittingSize.height)
    }
    override var canBecomeKey: Bool { true }

    private func fit(_ high: Double) {
        guard high > 60, abs(high - wanted) > 0.5 || abs((host?.frame.height ?? 0) - high) > 0.5 else { return }
        wanted = high
        host?.frame = NSRect(x: 0, y: 0, width: Self.width, height: high)
        place(animated: isVisible)
    }
    /// Centred below a point, but never past the edges of the display.
    static func frame(high: Double, below top: NSPoint, in area: NSRect) -> NSRect {
        let high = min(high, max(200, top.y - area.minY - 8)).rounded()
        let x = min(max(top.x - width / 2, area.minX + 8), area.maxX - width - 8)
        return NSRect(x: x.rounded(), y: (top.y - high).rounded(), width: width, height: high)
    }
    private func place(animated: Bool) {
        let next = Self.frame(high: wanted, below: hangsFrom, in: area)
        // The page hangs from the top edge, whatever the height is at the moment.
        host?.autoresizingMask = [.minYMargin]
        host?.setFrameOrigin(NSPoint(x: 0, y: content.bounds.height - wanted))
        guard animated, !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else {
            setFrame(next, display: true)
            host?.setFrameOrigin(NSPoint(x: 0, y: next.height - wanted))
            invalidateShadow()
            return
        }
        NSAnimationContext.runAnimationGroup {
            $0.duration = 0.18
            $0.timingFunction = CAMediaTimingFunction(name: .easeOut)
            animator().setFrame(next, display: true)
        } completionHandler: { [weak self] in self?.invalidateShadow() }
    }

    // ---- Coming and going ------------------------------------------------------
    /// Below the cat in the menu bar, and always inside the display.
    func drop(from button: NSStatusBarButton) {
        guard let bar = button.window, let screen = bar.screen ?? NSScreen.main else { return }
        area = screen.visibleFrame
        hangsFrom = NSPoint(x: bar.frame.midX, y: min(bar.frame.minY, screen.visibleFrame.maxY) - 6)
        activity.panelHeight = Self.frame(high: AppPages.height(.cats), below: hangsFrom, in: area).height
        place(animated: false)
        activity.visible = true
        alphaValue = 0
        makeKeyAndOrderFront(nil)
        NSAnimationContext.runAnimationGroup {
            $0.duration = 0.12
            animator().alphaValue = 1
        }
        guard outside == nil else { return }
        // A click on the desktop or in another app. One of ours never comes by here.
        outside = NSEvent.addGlobalMonitorForEvents(matching: [.leftMouseDown, .rightMouseDown, .otherMouseDown]) {
            [weak self] _ in self?.dismiss()
        }
    }
    func dismiss() {
        guard isVisible, activity.visible else { return }
        if let outside { NSEvent.removeMonitor(outside) }
        outside = nil
        activity.visible = false
        transport.visible(false)
        NSAnimationContext.runAnimationGroup {
            $0.duration = 0.10
            animator().alphaValue = 0
        } completionHandler: { [weak self] in
            guard let self, !self.activity.visible else { return }
            self.orderOut(nil)
            self.didClose?()
        }
    }
    /// Choosing an app to add is part of Settings. Keep the panel while the picker is open.
    private var isBusy: Bool {
        NSApp.windows.contains {
            $0.isVisible && ($0 is NSSavePanel || ($0 is NSColorPanel && $0.isKeyWindow) || $0.parent === self)
        }
    }
    func windowDidResignKey(_ notification: Notification) {
        DispatchQueue.main.async { [weak self] in
            guard let self, !self.isKeyWindow, !self.isBusy else { return }
            self.dismiss()
        }
    }
    override func cancelOperation(_ sender: Any?) { dismiss() }
    /// Shadow isn't the app in front while this is open, so nobody else asks its menu.
    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if event.modifierFlags.intersection(.deviceIndependentFlagsMask) == .command,
            event.charactersIgnoringModifiers == "w"
        {
            dismiss()
            return true
        }
        return super.performKeyEquivalent(with: event) || NSApp.mainMenu?.performKeyEquivalent(with: event) == true
    }
}
