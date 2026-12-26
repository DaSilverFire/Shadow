import AppKit
import SwiftUI

/// The app as a window, which is how it opens. The pages reach up to the top edge, and the
/// free part of their top row moves the window.
final class AppWindow: NSObject, NSWindowDelegate {
    static let size = NSSize(width: 862, height: 541)
    static let least = NSSize(width: 762, height: 500)
    let window: NSWindow
    let prefs: Preferences
    let transport: Transport
    let activity = WindowActivity()
    var didClose: (() -> Void)?

    init(prefs: Preferences, album: CatAlbum, sounds: Soundboard, transport: Transport) {
        self.prefs = prefs
        self.transport = transport
        window = NSWindow(
            contentRect: NSRect(origin: .zero, size: Self.size),
            styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView],
            backing: .buffered, defer: false)
        super.init()
        window.title = "Shadow"
        window.titleVisibility = .hidden
        window.titlebarAppearsTransparent = true
        // An empty one. It gives the three buttons more room, and the window rounder corners.
        window.toolbar = NSToolbar(identifier: "Shadow top")
        window.toolbarStyle = .unified
        window.delegate = self
        window.isReleasedWhenClosed = false
        window.contentMinSize = Self.least
        let host = NSHostingView(
            rootView: AppPages(
                place: .window, album: album, sounds: sounds, prefs: prefs, activity: activity, transport: transport
            ).frame(minWidth: Self.least.width, maxWidth: .infinity, minHeight: Self.least.height, maxHeight: .infinity))
        host.sizingOptions = [.minSize]
        host.safeAreaRegions = []
        window.contentView = host
        window.setContentSize(Self.size)
        if !window.setFrameUsingName("Shadow window") { window.center() }
        window.setFrameAutosaveName("Shadow window")
    }
    func open(_ page: WindowPage? = nil) {
        if let page { prefs.page = page }
        if window.isMiniaturized { window.deminiaturize(nil) }
        // An app like any other for as long as it has a window, with a place in the Dock.
        NSApp.setActivationPolicy(.regular)
        NSApp.activate(ignoringOtherApps: true)
        window.makeKeyAndOrderFront(nil)
        activity.visible = true
    }
    func windowDidChangeOcclusionState(_ note: Notification) {
        activity.visible = window.isVisible && window.occlusionState.contains(.visible)
    }
    func windowDidMiniaturize(_ notification: Notification) { activity.visible = false }
    func windowDidDeminiaturize(_ notification: Notification) { activity.visible = true }
    func windowWillClose(_ notification: Notification) {
        prefs.customizing = false
        activity.visible = false
        transport.visible(false)
        didClose?()
    }
}
