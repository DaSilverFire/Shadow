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
        let args = Array(CommandLine.arguments.dropFirst())
        if let flag=args.first, ["--pet-guide","--check-pet","--check-clips"].contains(flag) {
            app.setActivationPolicy(.prohibited)
            exit(PetCheck.run(args))
        }
        let delegate = PreviewRoom()
        _ = app.setActivationPolicy(delegate.smoke ? .prohibited : .regular)
        app.delegate = delegate
        withExtendedLifetime(delegate) { app.run() }
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        guard Bundle.main.bundleIdentifier == "local.shadowcat.faces89.preview052" else {
            fatalError("Use a dedicated preview bundle.")
        }
        let supply = PetSupply.shared
        let folder = supply.root.deletingLastPathComponent().appendingPathComponent("Models")
        let trial = "local.shadowcat.preview.check." + UUID().uuidString
        let store = smoke ? UserDefaults(suiteName: trial)! : .standard
        prefs = Preferences(store: store, library: PetLibrary(folder), supply: supply)
        prefs.studio.roomPreview = true
        if smoke { prefs.sound = false }
        if supply.file(prefs.base) == nil { prefs.cat = "Shadow" }
        guard let url = supply.file(prefs.base), let first = CatModel(url: url) else {
            fatalError("The preview's starter pets could not be loaded.")
        }
        currentID = prefs.cat
        let chosen = (try? prefs.resolve(first)) ?? first
        album = CatAlbum(chosen)
        mainWindow = AppWindow(prefs: prefs, album: album, sounds: sounds, transport: transport)
        mainWindow.window.title = "Shadow 0.5.2 · Faces"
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
        let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        self.item = item
        item.button?.image = NSImage(
            systemSymbolName: "house.fill", accessibilityDescription: "Shadow Faces preview")
        item.button?.toolTip = "Shadow Faces preview"
        item.button?.target = self
        item.button?.action = #selector(openPanel)
        prefs.studio.updateMenu = { [weak self] in
            guard let self, let life = self.prefs?.studio else { return }
            self.item?.button?.title = life.badge
            self.item?.button?.imagePosition = life.session == nil ? .imageOnly : .imageLeading
            self.item?.button?.toolTip = life.session == nil ? "Shadow Faces preview" : life.timerStatus
        }
        prefs.studio.celebrate = { [weak self] id in
            guard !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else { return }
            self?.prefs.studio.previewCue = PreviewCommand(clip:.idle,trick:id)
        }
        prefs.studio.canVisit = { [weak self] in
            guard let self else { return false }
            return !self.mainWindow.window.isKeyWindow && !self.menuPanel.isVisible &&
                !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion && self.prefs.enabled
        }
        prefs.studio.onVisit = { [weak self] in
            guard let self, self.prefs.visitingPets.count >= 2 else { return false }
            return self.prefs.visitNext()
        }
        prefs.studio.scheduleVisit()
        mainWindow.open(.cats)
    }

    private var bodyRevision:UInt64 = 0
    private func refresh() {
        let revision = prefs.downloads.revision(for:prefs.base)
        let model = album.model
        if revision != bodyRevision || currentID != prefs.cat || model.name != prefs.base || model.finish != prefs.profile.finish
            || model.movement != prefs.movement || model.imported?.fit != prefs.profile.fit
            || model.actor?.keyedActions != prefs.profile.assignedActions
        {
            guard let url = prefs.downloads.supply.file(prefs.base),
                let base = model.url == url && revision == bodyRevision ? model : CatModel(url: url)
            else { return }
            do {
                let next = try prefs.resolve(base, reusing: currentID)
                currentID = prefs.cat
                bodyRevision = revision
                album.use(next)
            } catch { prefs.fileIssue = error.localizedDescription }
        }
        prefs.suspension = prefs.enabled ? .active : .disabled
        sounds.level = prefs.effectVolume
        if !prefs.sound { sounds.quiet() }
        sounds.match(album.model, speed: prefs.activeSpeed)
    }

    private func installCommands() {
        let menu = NSMenu()
        func section(_ title: String) -> NSMenu {
            let part = NSMenu(title: title)
            menu.addItem(withTitle: title, action: nil, keyEquivalent: "").submenu = part
            return part
        }
        let app = section("Shadow Faces Preview")
        app.addItem(
            withTitle: "Quit Shadow Faces Preview", action: #selector(NSApplication.terminate(_:)),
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
        require(!prefs.sound, "Verification must run muted")
        for effect in PetEffect.allCases {
            for take in 0..<Int32(SCSoundTakes) {
                let pcm = CompanionAudio.shared?.effect(effect.rawValue,take:take)
                require(pcm?.isEmpty == false, "Missing sound variation")
            }
        }
        print("Verified all 117 sound takes without audio output")
        let meow = Int32(SCVoiceMeow.rawValue)
        let original = Bundle.main.url(forResource:"meow",withExtension:"wav",subdirectory:"Sounds")!
        let recording = PetAudio.playback(try! Data(contentsOf:original))!
        let board = Soundboard()
        for name in ["Shadow", "Atlas"] {
            let pet = CatModel(url:PetSupply.shared.file(name)!)!
            for speed in [0.5, 1.0, 2.0] {
                board.match(pet,speed:speed)
                require(board.voiceRecording(for:meow) == recording, "Original meow for " + name)
            }
        }
        require(NSSound(data:recording) != nil, "Decode classic meow")
        print("Verified the original cat meow on Shadow and Atlas at three animation speeds")
        for name in RoomPlates.catalog {
            let pieces = name.split(separator: "-")
            let image = RoomPlates.image(String(pieces[0]), night: pieces[1].hasPrefix("night"), height: 180)
            require(image != nil, "Missing 3D room " + name)
        }
        print("Loaded", RoomPlates.catalog.count, "3D images from the app")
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
        func snapshot(_ name:String) {
            guard let dir=ProcessInfo.processInfo.environment["SHADOW_WINDOW_PROOF"] else {return}
            let area=host.bounds
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let bitmap=host.bitmapImageRepForCachingDisplay(in:area)!
            host.cacheDisplay(in:area,to:bitmap)
            let target=URL(fileURLWithPath:dir).appendingPathComponent(name+".png")
            try! bitmap.representation(using:.png,properties:[:])!.write(to:target,options:.withoutOverwriting)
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
        click(383, 134)
        // Preset thumbnails arrive on separate turns of the main loop.
        settle(1.8)
        snapshot("Shape")
        func findBoard(_ v:NSView) -> CreatorBoard? {
            if let view=v as? CreatorBoard {return view}
            for child in v.subviews { if let match=findBoard(child) {return match} }
            return nil
        }
        click(564,98)
        settle(0.42)
        snapshot("Workshop")
        guard let view=findBoard(host) else {require(false,"Enter face workshop");return}
        let editor=view.session
        require(editor.mode == .face && editor.image != nil, "Face surface")
        editor.designingFace=true
        editor.chooseCut(2)
        settle()
        snapshot("Eyes")
        require(editor.cut==2 && editor.image != nil && !editor.renderFailed, "3D eyes")
        editor.chooseCut(-1)
        editor.chooseTrack(-2)
        editor.addFrame(copy:true)
        editor.addFrame(copy:false)
        editor.editFrame { frame in
            let lid=InkLine(color:0x371824,width:0.085,points:[
                InkPoint(x:0.16,y:0.46),InkPoint(x:0.21,y:0.54),InkPoint(x:0.25,y:0.56),
                InkPoint(x:0.29,y:0.54),InkPoint(x:0.34,y:0.46)])
            frame.strokes=[lid,lid.reflected]
        }
        settle()
        snapshot("Drawn")
        require(editor.sequenceIndices.count==2 && editor.viewingFrame?.index==2, "Two blink frames")
        editor.removeFrame(all:true)
        require(editor.frames.count==1 && editor.viewingFrame==nil, "Automatic blink")
        editor.reset()
        require(editor.style.expressions==nil, "Reset face art")
        editor.select(.paint)
        settle()
        snapshot("WorkshopPaint")
        editor.select(.wear)
        editor.add(0)
        editor.add(1)
        settle()
        require(editor.style.parts.count == 2,"Pair of custom parts")
        snapshot("WorkshopAccessory")
        click(814,28)
        require(findBoard(host) == nil,"Return to Shape")
        print("Workshop and layered collar returned to pet editor")
        click(768, 200)
        check("Chunky preset")
        click(514, 200)
        check("Slim preset")
        click(383, 175)
        click(716, 209)
        check("Colors")
        click(712, 29)
        require(!prefs.customizing, "Cancel")
        click(788, 29)
        require(prefs.page == .settings, "Settings navigation")
        check("Settings")
        snapshot("Cursor")
        click(768,182)
        require(prefs.pointerTheme == .ink && prefs.cursorChoice == 3, "Cursor Only")
        snapshot("Only")
        let originalStyle = prefs.dotStyle
        for theme in PointerTheme.allCases {
            prefs.pointerTheme = theme
            settle(0.06)
        }
        click(500,182)
        require(prefs.pointerTheme == nil && prefs.dotStyle == originalStyle, "Return to pet")
        print("Six pointer themes with saved dot restored")
        let size = prefs.size
        click(218, 210)
        print("Size", size, "to", prefs.size)
        require(prefs.size < size, "Motion slider")
        func carries(_ tool: Int32, _ view: NSView) -> Bool {
            if let pet = view as? CatView, pet.artTool == tool { return true }
            return view.subviews.contains { carries(tool, $0) }
        }
        click(634, 80)
        click(629, 479)
        require(carries(1,host), "Default art brush")
        click(158, 487)
        require(carries(2,host), "Sketching pencil")
        click(629, 218)
        require(prefs.drawingMode == .brush && carries(1,host), "Fixed paintbrush")
        click(553, 218)
        require(prefs.drawingMode == .auto, "Automatic tools")
        click(806, 79)
        require(!carries(2,host), "Leave drawing tools")
        print("Drawing tools opened, brush and pencil switched, returned to Auto and exited")
        click(671, 29)
        require(prefs.page == .studio, "Studio navigation")
        check("Studio")
        click(560, 29)
        require(prefs.page == .play, "Play navigation")
        check("Play")
        guard let room = PlayView.current,
            let props = room.subviews.compactMap({ $0 as? PlayProps }).first
        else { exit(1) }
        // In Cursor only the desktop owns the pointer, including over Play.
        // Never give Play a second dot or a transparent cursor rectangle.
        for petMode: Int32 in [2, 1, 0] {
            prefs.cursorChoice = petMode
            prefs.pointerTheme = .lagoon
            settle(0.24)
            require(PlayView.current === room && room.pointerMode == 0, "No second cursor inside Play")
            prefs.pointerTheme = nil
            settle(0.24)
            require(room.pointerMode == petMode, "Restore Play pointer")
        }
        prefs.cursorChoice = 2
        print("Play yielded to the theme and restored each of the three pet modes")
        let firstScene = prefs.playScene
        let originalLight = prefs.playInverted
        for _ in PlayScene.allCases {
            let scene = prefs.playScene
            for _ in 0..<2 {
                let light = prefs.playInverted
                click(368, 439)
                require(prefs.playInverted != light, "Light switch in " + scene.name)
                require(PlayView.current === room && !props.isHidden, "Stable Play stage")
            }
            click(246, 439)
            require(prefs.playScene == scene.next, "Room control")
            require(PlayView.current === room && !props.isHidden, "Stable room switch")
        }
        require(prefs.playScene == firstScene && prefs.playInverted == originalLight, "Return to first room")
        print("Toured all 5 rooms, switching each light twice on one live Metal surface")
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
