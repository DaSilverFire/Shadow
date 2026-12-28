import AppKit
import ShadowCore

@testable import ShadowMac

/// A local design build. Reuse Shadow's real windows and Metal views without
/// constructing Desktop, claiming the pointer, registering file types or starting
/// a second installation's updater. The bundle ID keeps its library separate.
@main @MainActor final class PreviewRoom: NSObject, NSApplicationDelegate {
    private let sounds = Soundboard()
    private let transport = Transport()
    private var prefs: Preferences!
    private var album: CatAlbum!
    private var mainWindow: AppWindow!
    private var menuPanel: MenuPanel!
    private var item: NSStatusItem?
    private var currentID = ""
    private let smoke = CommandLine.arguments.contains("--verify-window")

    static func main() {
        let app = NSApplication.shared
        let delegate = PreviewRoom()
        _ = app.setActivationPolicy(delegate.smoke ? .prohibited : .regular)
        app.delegate = delegate
        withExtendedLifetime(delegate) { app.run() }
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        guard Bundle.main.bundleIdentifier == "local.shadowcat.room.preview" else {
            fatalError("Use a dedicated preview bundle.")
        }
        let supply = PetSupply.shared
        let folder = supply.root.deletingLastPathComponent().appendingPathComponent("Models")
        let trial = "local.shadowcat.preview.check." + UUID().uuidString
        let store = smoke ? UserDefaults(suiteName: trial)! : .standard
        prefs = Preferences(store: store, library: PetLibrary(folder), supply: supply)
        if smoke { prefs.sound = false }
        if supply.file(prefs.base) == nil { prefs.cat = "Shadow" }
        guard let url = supply.file(prefs.base), let first = CatModel(url: url) else {
            fatalError("The preview's starter pets could not be loaded.")
        }
        currentID = prefs.cat
        let chosen = (try? prefs.resolve(first)) ?? first
        album = CatAlbum(chosen)
        mainWindow = AppWindow(prefs: prefs, album: album, sounds: sounds, transport: transport)
        mainWindow.window.title = "Shadow 0.4.4 · Room preview"
        mainWindow.didClose = { NSApp.terminate(nil) }
        installCommands()
        prefs.openEditor = { [weak self] in
            guard let self, !self.smoke else { return }
            self.menuPanel?.dismiss()
            self.mainWindow.open(.cats)
        }
        prefs.onChange = { [weak self] in self?.refresh() }
        refresh()
        if smoke {
            verifyWindow()
            store.removePersistentDomain(forName: trial)
            NSApp.terminate(nil)
            return
        }
        menuPanel = MenuPanel(prefs: prefs, album: album, sounds: sounds, transport: transport)
        let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        self.item = item
        item.button?.image = NSImage(
            systemSymbolName: "house.fill", accessibilityDescription: "Shadow room preview")
        item.button?.toolTip = "Shadow room preview"
        item.button?.target = self
        item.button?.action = #selector(openPanel)
        mainWindow.open(.cats)
    }

    private func refresh() {
        let model = album.model
        if currentID != prefs.cat || model.name != prefs.base || model.finish != prefs.profile.finish
            || model.movement != prefs.movement || model.imported?.fit != prefs.profile.fit
            || model.actor?.keyedActions != prefs.profile.assignedActions
        {
            guard let url = prefs.downloads.supply.file(prefs.base),
                let base = model.url == url ? model : CatModel(url: url)
            else { return }
            do {
                let next = try prefs.resolve(base, reusing: currentID)
                currentID = prefs.cat
                album.use(next)
            } catch { prefs.fileIssue = error.localizedDescription }
        }
        prefs.suspension = prefs.enabled ? .active : .disabled
        sounds.level = prefs.effectVolume
        sounds.match(album.model, speed: prefs.activeSpeed)
    }

    private func installCommands() {
        let menu = NSMenu()
        func section(_ title: String) -> NSMenu {
            let part = NSMenu(title: title)
            menu.addItem(withTitle: title, action: nil, keyEquivalent: "").submenu = part
            return part
        }
        let app = section("Shadow Room Preview")
        app.addItem(
            withTitle: "Quit Shadow Room Preview", action: #selector(NSApplication.terminate(_:)),
            keyEquivalent: "q")
        let file = section("File")
        file.addItem(withTitle: "Pet Library…", action: #selector(library), keyEquivalent: "l").target =
            self
        file.addItem(withTitle: "Import Pet…", action: #selector(importPet), keyEquivalent: "o").target =
            self
        let edit = section("Edit")
        for (title, action, key) in [
            ("Undo", "undo:", "z"), ("Redo", "redo:", "Z"), ("Cut", "cut:", "x"),
            ("Copy", "copy:", "c"), ("Paste", "paste:", "v"), ("Select All", "selectAll:", "a"),
        ] {
            edit.addItem(withTitle: title, action: Selector(action), keyEquivalent: key)
        }
        let view = section("View")
        for page in WindowPage.allCases {
            let row = view.addItem(
                withTitle: page.title, action: #selector(turn(_:)), keyEquivalent: String(page.rawValue + 1)
            )
            row.target = self
            row.tag = page.rawValue
        }
        let window = section("Window")
        window.addItem(
            withTitle: "Minimize", action: #selector(NSWindow.performMiniaturize(_:)), keyEquivalent: "m")
        window.addItem(withTitle: "Close", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
        NSApp.mainMenu = menu
    }

    @objc private func library() {
        mainWindow.open(.cats)
        prefs.browse()
    }
    @objc private func importPet() {
        mainWindow.open(.cats)
        PetExchange.choose(prefs)
    }
    @objc private func turn(_ sender: NSMenuItem) { mainWindow.open(WindowPage(rawValue: sender.tag)) }
    @objc private func openPanel() {
        if menuPanel.isVisible {
            menuPanel.dismiss()
        } else if let button = item?.button {
            menuPanel.drop(from: button)
        }
    }

    private final class TestPanel: NSPanel {
        override var canBecomeKey: Bool { true }
    }

    // Keep the real hosting view and live Metal renderers. An invisible
    // titled window can route a synthetic toolbar click to its drag region.
    // Use the same nonactivating content window as FamilyInterface.
    private func verifyWindow() {
        setbuf(stdout, nil)
        let window = TestPanel(
            contentRect: CGRect(origin: .zero, size: AppWindow.size),
            styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        window.alphaValue = 0
        window.hasShadow = false
        window.isReleasedWhenClosed = false
        window.ignoresMouseEvents = true
        window.becomesKeyOnlyIfNeeded = true
        let host = mainWindow.window.contentView!
        mainWindow.window.contentView = nil
        window.contentView = host
        window.setContentSize(AppWindow.size)
        window.orderBack(nil)
        window.makeFirstResponder(host)
        func settle(_ time: Double = 0.4) {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: time))
        }
        func require(_ test: Bool, _ state: String) {
            if !test {
                print("Unexpected window state in", state)
                exit(1)
            }
        }
        func check(_ state: String) {
            mainWindow.activity.visible = true
            let before = CatRenderer.shared!.drawings
            settle(0.7)
            let count = CatRenderer.shared!.drawings - before
            print(state, count, "Metal draws")
            require(count > 0, state)
        }
        func click(_ x: Double, _ y: Double) {
            // Complete a pending SwiftUI layout before testing a toolbar button.
            window.contentView?.layoutSubtreeIfNeeded()
            window.displayIfNeeded()
            let time = ProcessInfo.processInfo.systemUptime
            func mouse(_ down: Bool) -> NSEvent {
                NSEvent.mouseEvent(
                    with: down ? .leftMouseDown : .leftMouseUp,
                    location: CGPoint(x: x, y: window.contentView!.bounds.height - y), modifierFlags: [],
                    timestamp: time + (down ? 0 : 0.012), windowNumber: window.windowNumber,
                    context: nil, eventNumber: down ? 1 : 2, clickCount: 1, pressure: down ? 1 : 0)!
            }
            // Buttons and the slider use normal, nonmodal tracking. Dispatch
            // both halves in order to this window, outside the app event queue.
            window.sendEvent(mouse(true))
            window.sendEvent(mouse(false))
            settle(0.40)
        }
        settle(0.3)
        check("Pets")
        click(242, 289)
        require(!prefs.enabled, "Pause")
        click(221, 289)
        require(prefs.enabled, "Resume")
        prefs.choose(.dog)
        require(album.model.isDog, "Dog selection")
        check("Dog")
        click(389, 476)
        require(prefs.creating, "New design")
        check("Creator")
        click(712, 29)
        require(!prefs.customizing, "Cancel")
        click(788, 29)
        require(prefs.page == .settings, "Settings navigation")
        check("Settings")
        let size = prefs.size
        click(218, 210)
        print("Size", size, "to", prefs.size)
        require(prefs.size < size, "Motion slider")
        click(671, 29)
        require(prefs.page == .play, "Play navigation")
        check("Play")
        guard let room = PlayView.current,
            let props = room.subviews.compactMap({ $0 as? PlayProps }).first
        else { exit(1) }
        let scene = prefs.playScene
        click(246, 439)
        require(prefs.playScene == scene.next, "Room control")
        let originalLight = prefs.playInverted
        click(368, 439)
        require(prefs.playInverted != originalLight, "Light switch")
        require(PlayView.current === room && !props.isHidden, "Stable Play stage")
        click(119, 439)
        click(99, 499)
        require(props.isHidden, "Bubble Pop")
        click(36, 444)
        require(!props.isHidden, "Leave Bubble Pop")
        require(PlayView.current === room, "Stable game transitions")
        print("Pause, resume, create, cancel, size, lighting, room switch, game entry and return passed")
        mainWindow.activity.visible = false
        settle()
        let before = CatRenderer.shared!.drawings
        settle(0.5)
        require(CatRenderer.shared!.drawings == before, "Hidden preview")
        print("Paused without additional Metal draws")
        window.orderOut(nil)
    }

    func applicationWillTerminate(_ notification: Notification) {
        menuPanel?.dismiss()
        if let item { NSStatusBar.system.removeStatusItem(item) }
    }
}
