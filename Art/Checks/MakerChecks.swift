import AppKit
import SwiftUI
@testable import ShadowMac

/// The creator runs in an invisible, nonactivating host, with private local
/// preferences, an isolated library and no desktop overlay or input hooks.
@main @MainActor enum MakerChecks {
    final class Panel: NSPanel {
        override var canBecomeKey: Bool { true }
    }

    static func wait(_ delay: Double = 0.26) {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: delay))
    }

    static func main() throws {
        setbuf(stdout, nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let out = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
        try exercise("Cat", size: AppWindow.size, dark: true, dest: out)
        try exercise("Dog", size: AppWindow.least, dark: false, dest: out)
    }

    static func exercise(_ mode: String, size: CGSize, dark: Bool, dest: URL) throws {
        let suite = "local.shadow.creator." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer {
            store.removePersistentDomain(forName: suite)
            try? FileManager.default.removeItem(at: folder)
        }
        let supply = PetSupply(bundled: Bundle.main.resourceURL!.appendingPathComponent("Cats"),
                               root: folder.appendingPathComponent("Guests"))
        let library = PetLibrary(folder.appendingPathComponent("Pets"))
        let prefs = Preferences(store: store, library: library, supply: supply)
        prefs.sound = false
        if mode == "Dog" { prefs.choose(.dog) }
        let base = prefs.base
        let album = CatAlbum(CatModel(url: supply.file(base)!)!)
        let bounds = CGRect(origin: .zero, size: size)
        let window = Panel(contentRect: bounds, styleMask: [.borderless, .nonactivatingPanel],
                           backing: .buffered, defer: false)
        window.alphaValue = 0
        window.isReleasedWhenClosed = false
        window.ignoresMouseEvents = true
        window.becomesKeyOnlyIfNeeded = true
        window.hasShadow = false
        window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        let activity = WindowActivity()
        activity.visible = true
        prefs.page = .cats
        let pages = AppPages(place: .window, album: album, sounds: Soundboard(), prefs: prefs,
                             activity: activity, transport: Transport())
            .frame(width: size.width, height: size.height)
            .environment(\.colorScheme, dark ? .dark : .light)
        let host = NSHostingView(rootView: pages)
        host.sizingOptions = []
        host.safeAreaRegions = []
        window.contentView = host
        window.setContentSize(size)
        window.orderBack(nil)
        window.makeFirstResponder(host)
        defer {
            activity.visible = false
            window.orderOut(nil)
            window.contentView = nil
            window.close()
        }

        func capture(_ label: String) throws {
            wait()
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let bitmap = host.bitmapImageRepForCachingDisplay(in: bounds)!
            host.cacheDisplay(in: bounds, to: bitmap)
            let bytes = bitmap.representation(using: .png, properties: [:])!
            try bytes.write(to: dest.appendingPathComponent(mode + "-" + label + ".png"))
            print(mode, label)
        }

        func click(_ x: Double, _ y: Double) {
            let time = ProcessInfo.processInfo.systemUptime
            for down in [true, false] {
                let event = NSEvent.mouseEvent(with: down ? .leftMouseDown : .leftMouseUp,
                    location: CGPoint(x: x, y: size.height - y), modifierFlags: [],
                    timestamp: time + (down ? 0 : 0.016), windowNumber: window.windowNumber,
                    context: nil, eventNumber: down ? 1 : 2, clickCount: 1, pressure: down ? 1 : 0)!
                window.sendEvent(event)
            }
            wait()
        }

        func scroll(_ position: CGFloat? = nil) {
            func find(_ view: NSView) -> NSScrollView? {
                if let scroll = view as? NSScrollView,
                   (scroll.documentView?.bounds.height ?? 0) > scroll.contentView.bounds.height + 50 {
                    return scroll
                }
                for child in view.subviews {
                    if let result = find(child) { return result }
                }
                return nil
            }
            host.layoutSubtreeIfNeeded()
            let scroll = find(host)!
            let clip = scroll.contentView
            let end = scroll.documentView!.bounds.maxY - clip.bounds.height
            clip.scroll(to: CGPoint(x: 0, y: position ?? end))
            scroll.reflectScrolledClipView(clip)
            wait(0.5)
            print(mode, "scroll offset", clip.bounds.origin.y, "of", end)
        }

        let compact = size.width < 815
        let rail = compact ? 320.0 : 383
        let shape = compact ? 127.0 : 134
        let colors = compact ? 164.0 : 175
        let body = compact ? 398.0 : 463
        let right = size.width - (compact ? 38 : 43)
        let bottomEdge = size.height - 37
        let saveX = size.width - 66
        wait()
        prefs.createPet()
        wait(0.5)
        precondition(prefs.customizing && prefs.creating && prefs.base == base)
        click(rail, shape)
        // Asynchronous thumbnail tasks yield between presets.
        wait(1.2)
        try capture("Shape")
        let cell = (right - body) / 4
        click(body + 51, 156)
        try capture("Slim")
        click(right - 51, 156)
        try capture("Chunky")
        click(body + 111, 284)
        try capture("Chest")
        click(right - 30, 91)
        try capture("Reset")
        click(right - 51, 156)
        click(right - 151, 323)
        scroll(458)
        click(right - 88, 188) // Fluff
        click(body + 1.5 * cell, 286) // Round
        try capture("HeadShapes")
        scroll(736)
        click(body + 0.5 * cell, 306) // Fan
        try capture("Tails")
        scroll()
        try capture("Features")
        click(right - 36, bottomEdge - 84)
        try capture("Cards")
        click(rail, colors)
        try capture("Colors")
        click(right - 103, 165)
        click(right - 68, 207)
        try capture("Paint")
        click(right - 30, 91)
        click(right - 103, 165)
        click(right - 134, 378)
        try capture("Head")
        scroll(425)
        try capture("Eyes")
        scroll(710)
        try capture("Legs")
        scroll()
        try capture("Paws")
        click(right - 70, bottomEdge - 153)
        click(right - 105, bottomEdge - 279)
        // Capture the held paw after the animated rise has finished.
        wait(1.1)
        try capture("Beans")
        click(body + 135, bottomEdge - 240)
        wait(0.45)
        try capture("Return")
        precondition(prefs.customIDs.isEmpty, "A draft must not write to the library")
        click(saveX, 29)
        precondition(!prefs.customizing && prefs.customIDs.count == 1 && prefs.base == base)
        let saved = prefs.profile
        let finish = saved.finish
        print(mode, "saved shape", finish.bodyShape, "coat", finish.coat as Any,
              "fur", finish.furColors, "beans", finish.beans as Any)
        precondition(finish.bodyShape.build == 100 && finish.bodyShape.chest == 0 && finish.bodyShape.belly > 0)
        precondition(finish.furColors.head != nil && finish.furColors.tail != nil)
        precondition(finish.styling.fluff > 0 && finish.styling.tail == 1)
        precondition(finish.wardrobe.face == .round && finish.wardrobe.mark == .spots)
        precondition(finish.coat != nil && finish.furColors.light == nil && finish.beans != nil)
        let reopened = Preferences(store: store, library: library, supply: supply)
        precondition(reopened.profile == saved && reopened.profile(for: base) == PetProfile())
        print(mode, "reloaded custom pet and kept original unchanged")
    }
}
