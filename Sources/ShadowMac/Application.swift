import AppKit
import SwiftUI

final class ShadowDelegate: NSObject, NSApplicationDelegate {
    let sounds = Soundboard()
    let prefs = Preferences(library:LivingBuild.storage)
    var menuBar: MenuBar?
    var desktop: Desktop?
    /// The app, as a window or hanging from the menu bar. Never both.
    var window: AppWindow?
    var panel: MenuPanel?
    private let transport = Transport()
    private var termination: DispatchSourceSignal?
    private var opening: URL?

    func application(_ application: NSApplication, open urls: [URL]) {
        guard let url = urls.first, url.isFileURL,
              PetExchange.extensions.contains(url.pathExtension.lowercased()) else { return }
        if desktop == nil { opening = url; return }
        show(.cats)
        PetExchange.load(url,into:prefs)
    }

    @MainActor @objc private func openPetCollection() {
        show(.cats)
        prefs.browse()
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        let login = LoginItem.loginLaunch(NSAppleEventManager.shared().currentAppleEvent)
        let own = ProcessInfo.processInfo.processIdentifier
        if let id = Bundle.main.bundleIdentifier,
            let other = NSRunningApplication.runningApplications(withBundleIdentifier: id)
                .first(where: { $0.processIdentifier != own && $0.isFinishedLaunching && !$0.isTerminated })
        {
            if !login { other.activate(options: [.activateAllWindows]) }
            NSApp.terminate(nil)
            return
        }
        if LivingBuild.preview {
            prefs.studio.roomPreview=true
            prefs.page = .studio
        }
        let cats = CatModel.files()
        if prefs.downloads.supply.catalog != nil && !prefs.downloads.installed.contains(prefs.base),
           prefs.downloads.supply.entries.contains(where: { $0.name == prefs.base }) {
            // An upgrade from an all-pets bundle must not lose the user's
            // original selection or try to apply it to the fallback body.
            prefs.restoreID = prefs.cat
            prefs.cat = "Shadow"
            prefs.collectionOpen = true
        }
        guard let file = cats.first(where: { CatModel.name($0) == prefs.base }) ?? cats.first,
            let model = CatModel(url: file),
            let engine = Desktop(model: model, preferences: prefs, sounds: sounds)
        else {
            let alert = NSAlert()
            alert.messageText = "Shadow can’t be drawn on this Mac."
            alert.informativeText =
                CatRenderer.shared == nil
                ? "He needs a graphics chip that supports Metal."
                : "The file that holds him is missing or damaged. Use the original app or rebuild it from the project."
            alert.addButton(withTitle: "Quit")
            alert.runModal()
            NSApp.terminate(nil)
            return
        }
        desktop = engine
        prefs.openEditor = { [weak self] in self?.show(.cats) }
        if prefs.base != CatModel.name(file) { prefs.cat = CatModel.name(file) }
        // A rebuild or shell termination gets exactly the same cleanup as Quit.
        Darwin.signal(SIGTERM, SIG_IGN)
        let source = DispatchSource.makeSignalSource(signal: SIGTERM, queue: .main)
        source.setEventHandler { NSApp.terminate(nil) }
        source.resume()
        termination = source
        #if SHADOW_AUDIT
            engine.audit = DesktopAudit.fromArguments()
            let args = ProcessInfo.processInfo.arguments
            if let i = args.firstIndex(of: "--review-dir"), i + 1 < args.count {
                installCommands()
                let shown = AppWindow(prefs: prefs, album: engine.album, sounds: sounds, transport: transport)
                window = shown
                let hanging = MenuPanel(prefs: prefs, album: engine.album, sounds: sounds, transport: transport)
                WindowReview(window: shown, panel: hanging, directory: args[i + 1]).next()
                return
            }
        #endif
        transport.playing = !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        menuBar = MenuBar(
            prefs, desktop: engine, clicked: { [weak self] in self?.fromMenuBar() },
            openWindow: { [weak self] in self?.show() })
        installCommands()
        engine.stateChanged = { [weak self] in
            self?.menuBar?.update()
            #if SHADOW_AUDIT
                self?.desktop?.audit?.suspended(self?.prefs.suspension.rawValue ?? "Unknown")
            #endif
        }
        prefs.onChange = { [weak self] in
            self?.desktop?.refresh()
            PetShortcuts.shared.refresh()
            self?.menuBar?.update()
        }
        prefs.studio.celebrate = { [weak engine] id in engine?.perform(id) }
        prefs.studio.updateMenu = { [weak self] in self?.menuBar?.update() }
        prefs.studio.canVisit = { [weak engine] in engine?.canVisit ?? false }
        prefs.studio.onVisit = { [weak self] in
            guard let prefs = self?.prefs, prefs.visitingPets.count >= 2 else { return false }
            return prefs.visitNext()
        }
        prefs.studio.scheduleVisit()
        NotificationCenter.default.addObserver(self, selector:#selector(clockChanged),
            name:NSNotification.Name.NSSystemClockDidChange, object:nil)
        engine.start()
        PetShortcuts.shared.start(prefs)
        if !LivingBuild.preview { ShadowUpdates.shared.start { [weak self] in
            guard let prefs = self?.prefs else { return false }
            return !prefs.customizing && prefs.gameFollower == nil
                && (prefs.suspension == .active || prefs.suspension == .disabled)
        }}
        #if SHADOW_AUDIT
            // Test builds can be told what to do, as nothing here may press a button.
            DistributedNotificationCenter.default().addObserver(
                forName: Notification.Name("local.shadowcat.audit"), object: nil, queue: .main
            ) { [weak self] note in
                guard let self, let words = (note.object as? String)?.split(separator: " ").map(String.init) else { return }
                switch words.first {
                case "menubar": self.fromMenuBar()
                case "window": self.show()
                case "close": self.window?.window.performClose(nil)
                case "page": self.prefs.page = WindowPage(rawValue: Int(words[1])!)!
                case "cat": self.prefs.cat = words[1]
                case "enabled": self.prefs.enabled = words[1] == "1"
                case "hand": TouchRehearsal.play(words[1])
                case "pop": self.desktop?.pop()
                case "appearance": NSApp.appearance = NSAppearance(named: words[1] == "dark" ? .darkAqua : .aqua)
                default: break
                }
            }
        #endif
        if let url = opening {
            opening = nil
            show(.cats)
            PetExchange.load(url,into:prefs)
        } else if !login && !ProcessInfo.processInfo.arguments.contains("--quiet") { show() }
    }
    /// The app as a window. This is what opening it means, from the Finder or the Dock.
    func show(_ page: WindowPage? = nil) {
        guard let desktop else { return }
        panel?.dismiss()
        if window == nil {
            let fresh = AppWindow(prefs: prefs, album: desktop.album, sounds: sounds, transport: transport)
            fresh.didClose = { [weak self] in
                self?.desktop?.brace()
                // Tidying up can wait until the next app has taken over. He has his hands full
                // with its arrow until then.
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.35) {
                    guard let self, let window = self.window?.window, !window.isVisible, !window.isMiniaturized
                    else { return }
                    NSApp.setActivationPolicy(.accessory)
                    self.window = nil
                    self.desktop?.album.clear()
                }
            }
            desktop.homes.add(fresh.window)
            window = fresh
        }
        desktop.brace()
        window?.open(page)
    }
    /// Once the window is closed, the app lives in the menu bar and opens right there.
    private func fromMenuBar() {
        guard let desktop, let button = menuBar?.button else { return }
        if window?.window.isVisible == true || window?.window.isMiniaturized == true {
            show()
            return
        }
        if let panel, panel.isVisible {
            panel.dismiss()
            return
        }
        // It closes when the click lands outside of it, which the cat in the menu bar is.
        guard ProcessInfo.processInfo.systemUptime - panelClosedAt > 0.25 else { return }
        if panel == nil {
            let fresh = MenuPanel(prefs: prefs, album: desktop.album, sounds: sounds, transport: transport)
            fresh.didClose = { [weak self] in
                self?.panelClosedAt = ProcessInfo.processInfo.systemUptime
                self?.menuBar?.light(false)
                self?.desktop?.album.clear()
                self?.panel = nil
            }
            desktop.homes.add(fresh)
            panel = fresh
        }
        desktop.brace()
        panel?.drop(from: button)
        menuBar?.light(true)
    }
    private var panelClosedAt = -Double.infinity
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows: Bool) -> Bool {
        show()
        return true
    }
    private func installCommands() {
        let main = NSMenu()
        let app = NSMenu(title: "Shadow")
        let owner = main.addItem(withTitle: "Shadow", action: nil, keyEquivalent: "")
        owner.submenu = app
        let settings = app.addItem(withTitle: "Settings…", action: #selector(turn(_:)), keyEquivalent: ",")
        settings.target = self
        settings.tag = WindowPage.settings.rawValue
        app.addItem(withTitle: "Check for Updates…", action: #selector(checkForUpdates), keyEquivalent: "").target = self
        app.addItem(.separator())
        app.addItem(
            withTitle: "Quit Shadow", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        let file = NSMenu(title:"File")
        main.addItem(withTitle:"File",action:nil,keyEquivalent:"").submenu = file
        file.addItem(withTitle:"Pet Library…",action:#selector(openPetCollection),keyEquivalent:"l").target = self
        file.addItem(withTitle:"Import Pet…",action:#selector(openPet),keyEquivalent:"o").target = self
        let edit = NSMenu(title: "Edit")
        main.addItem(withTitle: "Edit", action: nil, keyEquivalent: "").submenu = edit
        edit.addItem(withTitle: "Undo", action: Selector(("undo:")), keyEquivalent: "z")
        edit.addItem(withTitle: "Redo", action: Selector(("redo:")), keyEquivalent: "Z")
        edit.addItem(.separator())
        edit.addItem(withTitle: "Cut", action: #selector(NSText.cut(_:)), keyEquivalent: "x")
        edit.addItem(withTitle: "Copy", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        edit.addItem(withTitle: "Paste", action: #selector(NSText.paste(_:)), keyEquivalent: "v")
        edit.addItem(withTitle: "Select All", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        let view = NSMenu(title: "View")
        main.addItem(withTitle: "View", action: nil, keyEquivalent: "").submenu = view
        for page in WindowPage.allCases {
            let row = view.addItem(
                withTitle: page.title, action: #selector(turn(_:)), keyEquivalent: String(page.rawValue + 1))
            row.target = self
            row.tag = page.rawValue
        }
        let windows = NSMenu(title: "Window")
        main.addItem(withTitle: "Window", action: nil, keyEquivalent: "").submenu = windows
        windows.addItem(
            withTitle: "Close", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
        windows.addItem(
            withTitle: "Minimize", action: #selector(NSWindow.performMiniaturize(_:)), keyEquivalent: "m")
        NSApp.mainMenu = main
    }
    @objc private func clockChanged() { prefs.studio.update() }
    @MainActor @objc private func checkForUpdates() {
        ShadowUpdates.shared.check(alert: true)
    }
    @MainActor @objc private func openPet() { PetExchange.choose(prefs) }

    /// To another page, wherever the app is open.
    @objc private func turn(_ row: NSMenuItem) {
        guard let page = WindowPage(rawValue: row.tag) else { return }
        prefs.customizing = false
        if panel?.isVisible == true { prefs.page = page } else { show(page) }
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { false }
    func applicationWillTerminate(_ notification: Notification) {
        PetShortcuts.shared.stop()
        ShadowUpdates.shared.stop()
        window?.activity.visible = false
        transport.visible(false)
        desktop?.stop()
        #if SHADOW_AUDIT
            desktop?.audit?.finish()
        #endif
        termination?.cancel()
        menuBar?.remove()
        sounds.quiet()
        try? SoundLibrary.shared.flush()
    }
}

@main struct ShadowApp {
    @MainActor static func main() {
        let args = Array(CommandLine.arguments.dropFirst())
        if let status = PetMacro.sendIfRequested(args) { exit(status) }
        let app = NSApplication.shared
        if args.first == "--check-pet" || args.first == "--check-clips" || args.first == "--pet-guide" {
            app.setActivationPolicy(.prohibited)
            exit(PetCheck.run(args))
        }
        let delegate = ShadowDelegate()
        app.delegate = delegate
        app.setActivationPolicy(.accessory)
        withExtendedLifetime(delegate) { app.run() }
    }
}
