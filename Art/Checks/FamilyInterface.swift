import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// Sends local events to one transparent test window. No event goes to
/// the desktop. Images come from the test view's own backing store.
@main @MainActor enum FamilyInterface {
    final class Panel: NSPanel { override var canBecomeKey: Bool { true } }

    private static func flush(_ seconds: Double = 0.28) {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds))
    }

    private static func portrait(_ page: Playground, size: CGSize) -> AnyView {
        guard let style = page.portrait, let engine = sc_create(7) else { return AnyView(Color.clear) }
        defer { sc_destroy(engine) }
        let pet = page.album.model
        sc_use_model(engine, pet.motionHandle)
        sc_cursor_mode(engine, 2)
        var input = SCInput(), options = page.options
        options.idleDelay = 60
        options.size = 108
        input.scale = style.size / 108
        input.screen = SCDisplay(left: -9000, top: -9000, width: 20000, height: 20000)
        input.pointer = SCPoint(x: size.width * style.paws.x, y: size.height * style.paws.y)
        var frame = SCOutput()
        for i in 0...65 {
            input.now = 10 + Double(i) / 60
            sc_show(engine, 1, SCPoint(x: input.pointer.x - style.size * 0.5, y: input.pointer.y + 240))
            frame = sc_step(engine, options, input)
        }
        var pose = SCPortrait()
        sc_portrait(engine, &pose)
        let renderer = CatRenderer.shared!
        let canvas = renderer.canvas(wide: 2 * Int(size.width), high: 2 * Int(size.height))!
        let root = CGPoint(x: frame.anchor.x * 2, y: frame.anchor.y * 2)
        precondition(renderer.draw(pet, pose, on: canvas, root: root, pixels: 2, outline: false))
        return AnyView(Image(decorative: CatRenderer.image(canvas)!, scale: 2))
    }

    static func main() throws {
        setbuf(stdout, nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let pack = URL(fileURLWithPath: CommandLine.arguments[1])
        let root = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        let modes = ["Window", "Panel", "Cat", "Dog", "Mixed", "CreatorKeys", "Desk", "PanelDesk"]
        let selected = CommandLine.arguments.dropFirst(3)
        precondition(selected.allSatisfy(modes.contains))
        for mode in modes where selected.isEmpty || selected.contains(mode) {
            try autoreleasepool { try exercise(mode, pack: pack, root: root) }
        }
        print("Picker, menu panel, library, offline batch, breed download, wardrobe, naming, save and Settings navigation passed.")
    }

    private static func exercise(_ mode: String, pack: URL, root: URL) throws {
        let menu = mode.hasPrefix("Panel")
        let dog = mode == "Dog"
        let dark = !menu && !dog
        let size = menu ? CGSize(width: 380, height: AppPages.height(mode == "PanelDesk" ? .settings : .cats))
                        : dog ? AppWindow.least : AppWindow.size
        let bounds = CGRect(origin: .zero, size: size)
        let window = Panel(contentRect: bounds, styleMask: [.borderless, .nonactivatingPanel],
                           backing: .buffered, defer: false)
        window.alphaValue = 0
        window.hasShadow = false
        window.isOpaque = false
        window.isReleasedWhenClosed = false
        window.backgroundColor = .clear
        window.ignoresMouseEvents = true
        window.becomesKeyOnlyIfNeeded = true
        window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)

        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let suite = "local.shadowcat.check." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer {
            window.contentView = nil
            window.close()
            store.removePersistentDomain(forName: suite)
            try? FileManager.default.removeItem(at: temporary)
        }
        let supply = PetSupply(bundled: Bundle.main.resourceURL!.appendingPathComponent("Cats"),
                               root: temporary.appendingPathComponent("Pets"))
        let prefs = Preferences(store: store, library: PetLibrary(temporary.appendingPathComponent("Custom")),
                                supply: supply)
        prefs.sound = false
        let shelf = prefs.downloads
        try shelf.choosePack(pack)
        precondition(shelf.installed.count == 12)
        if dog { prefs.choose(.dog) }
        let album = CatAlbum(CatModel(url: supply.file(prefs.base)!)!)
        let activity = WindowActivity()
        // The desktop normally updates the album when the chosen body changes.
        // Mirror that binding here without starting a second desktop overlay.
        prefs.onChange = { [weak prefs, weak album] in
            guard let prefs, let album, prefs.base != album.model.name,
                  let file = supply.file(prefs.base), let model = CatModel(url: file) else { return }
            album.use(model)
        }
        var cached: (model: CatModel, style: CatPortrait?, image: AnyView)?
        let pages = AppPages(place: menu ? .panel : .window, album: album, sounds: Soundboard(), prefs: prefs,
                             activity: activity, transport: Transport())
            .frame(width: size.width, height: size.height)
            .environment(\.colorScheme, dark ? .dark : .light)
            .environment(\.stillCat, { page in
                if let cached, cached.model === page.album.model, cached.style == page.portrait { return cached.image }
                let image = portrait(page, size: size)
                cached = (page.album.model, page.portrait, image)
                return image
            })
        let host = NSHostingView(rootView: pages)
        host.sizingOptions = []
        host.safeAreaRegions = []
        window.contentView = host
        window.setContentSize(size)
        activity.visible = true
        window.orderBack(nil)
        window.makeFirstResponder(host)
        flush(0.50)

        func save(_ name: String) throws {
            flush()
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let bitmap = host.bitmapImageRepForCachingDisplay(in: bounds)!
            host.cacheDisplay(in: bounds, to: bitmap)
            precondition(bitmap.pixelsWide >= Int(size.width))
            try bitmap.representation(using: .png, properties: [:])!.write(
                to: root.appendingPathComponent(name + ".png"))
            print("Checked", name, bitmap.pixelsWide, bitmap.pixelsHigh)
        }
        func click(_ x: Double, _ y: Double) {
            let stamp = ProcessInfo.processInfo.systemUptime
            func event(_ down: Bool) -> NSEvent {
                NSEvent.mouseEvent(with: down ? .leftMouseDown : .leftMouseUp,
                    location: CGPoint(x: x, y: size.height - y), modifierFlags: [],
                    timestamp: stamp + (down ? 0 : 0.012), windowNumber: window.windowNumber,
                    context: nil, eventNumber: down ? 1 : 2, clickCount: 1, pressure: down ? 1 : 0)!
            }
            // Native text fields enter a nested tracking loop on mouse down.
            NSApp.postEvent(event(false), atStart: true)
            window.sendEvent(event(true))
            if let up = NSApp.nextEvent(matching: .leftMouseUp, until: Date(timeIntervalSinceNow: 0.004),
                                        inMode: .default, dequeue: true) { window.sendEvent(up) }
            flush(0.31)
        }
        func key(_ code: UInt16, _ chars: String) {
            let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [],
                timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                context: nil, characters: chars, charactersIgnoringModifiers: chars, isARepeat: false,
                keyCode: code)!
            if !window.performKeyEquivalent(with: e) { window.sendEvent(e) }
            flush()
        }
        func search(_ text: String) {
            guard let edit = window.firstResponder as? NSTextView else { preconditionFailure("Missing search field") }
            edit.selectAll(nil)
            edit.insertText(text, replacementRange: edit.selectedRange())
            flush()
        }
        func showSets(_ x: Double, _ y: Double) {
            // The gallery yields to the run loop between thumbnails. With
            // a busy render queue a fixed sleep can miss the last row.
            let renderer = CatRenderer.shared!
            let goal = renderer.drawings + PetMeme.allCases.filter { $0.family == prefs.family }.count
            click(x, y)
            let timeout = Date(timeIntervalSinceNow: 30)
            while renderer.drawings < goal && Date() < timeout { flush(0.05) }
            precondition(renderer.drawings >= goal, "Incomplete set previews")
            flush(0.45)
        }
        func settle() {
            let end = Date(timeIntervalSinceNow: 25)
            while shelf.current != nil && Date() < end { flush(0.03) }
            flush()
            precondition(shelf.current == nil && shelf.issue == nil)
        }

        switch mode {
        case "Window", "Panel":
            let x = menu ? 95.0 : 108.0
            let y = menu ? 396.0 : 405.0
            try save(mode + "Home")
            click(x, y)
            try save(mode + "Families")
            key(53, "\u{1b}")
            try save(mode + "Escape")
            precondition(!prefs.collectionOpen && prefs.page == .cats)
            click(x, y)
            try save(mode + "Again")
            if menu {
                key(125, "\u{f701}")
                key(49, " ")
                precondition(prefs.collectionOpen && prefs.collectionFamily == .rabbit && prefs.cat == "Shadow")
                prefs.collectionFamily = nil
            } else {
                key(124, "\u{f703}")
                try save("UseRight")
                key(36, "\r")
                try save("UseReturn")
                precondition(prefs.page == .cats && prefs.family == .dog)
                precondition(album.model.isDog && cached?.model.name == prefs.base)
                prefs.choose(.cat)
                flush(0.36)
                precondition(!album.model.isDog && cached?.model.name == prefs.base)
                click(x, y)
                click(650, 220)
                precondition(prefs.page == .cats && !prefs.collectionOpen)
                click(301, 408)
            }
            flush()
            precondition(prefs.collectionOpen && shelf.current == nil)
            try save(mode + "Library")
            click(menu ? 288 : 754, menu ? 36 : 58)
            try save(mode + "Selecting")
            precondition(shelf.selection?.isEmpty == true)
            click(menu ? 231 : 270, menu ? 85 : 114)
            try save(mode + "New")
            click(menu ? 278 : 752, menu ? 36 : 58)
            precondition(shelf.selection == Set(CatModel.hearth.keys))
            click(menu ? 278 : 752, menu ? 36 : 58)
            precondition(shelf.selection?.isEmpty == true)
            click(menu ? 56 : 72, menu ? 85 : 114)
            click(menu ? 84 : 104, menu ? 243 : 285)
            click(menu ? 285 : 297, menu ? 243 : 285)
            precondition(shelf.selection == ["Ash", "Auburn"])
            try save(mode + "Selection")
            click(menu ? 277 : 750, menu ? 128 : 113)
            try save(mode + "Filter")
            key(53, "\u{1b}")
            precondition(prefs.collectionOpen && shelf.selection == ["Ash", "Auburn"])
            click(menu ? 319 : 374, menu ? 84 : 115)
            try save(mode + "Review")
            click(menu ? 275 : 727, menu ? 558 : 500)
            settle()
            precondition(shelf.installed.count == 14 && shelf.installed.isSuperset(of: ["Ash","Auburn"]))
            precondition(prefs.cat == "Shadow" && shelf.selection == nil)
            try save(mode + "Installed")
        case "Cat":
            prefs.createPet()
            try save("Looks")
            click(503, 156)
            precondition(shelf.installed.count == 12 && shelf.current == nil)
            try save("Offer")
            click(757, 491)
            settle()
            precondition(shelf.installed.count == 13 && shelf.installed.contains("Chai") && prefs.cat == "Shadow")
            try save("Abyssinian")
            click(791, 33)
            precondition(!prefs.customizing && prefs.profile.finish.lookKey == "aby" && prefs.base == "Chai")
        case "Dog":
            prefs.createPet()
            try save("DogLooks")
            click(484, 90)
            search("shiba")
            try save("Shiba")
            showSets(319, 294)
            try save("DogSets")
            click(319, 255)
            click(474, 90)
            try save("DogPieces")
            click(452, 209)
            click(696, 30)
            precondition(!prefs.customizing && prefs.profile.finish.piece(.head) == .geeble)
            precondition(prefs.profile.finish.meme(for: .dog) == nil)
        case "Mixed":
            prefs.createPet()
            flush()
            showSets(380, 318)
            try save("Sets")
            click(503, 146)
            try save("FullSet")
            click(380, 275)
            try save("OutfitPieces")
            click(519, 204)
            click(542, 131)
            search("clap")
            click(515, 210)
            try save("Mixed")
            click(794, 31)
            let edit = prefs.profile.finish
            precondition(!prefs.customizing && edit.piece(.head) == .cheer && edit.piece(.detail) == .gnarp)
            precondition(edit.piece(.clothes) == .gnarp && edit.meme(for: .cat) == nil)
        case "CreatorKeys":
            // The heading edits the name in place. Neither Return nor Escape
            // in the field should invoke a command on the surrounding draft.
            prefs.createPet()
            flush()
            click(147, 105)
            search("Willow")
            key(36, "\r")
            precondition(prefs.customizing && prefs.customIDs.isEmpty)
            click(147, 105)
            search("This edit is gone")
            key(53, "\u{1b}")
            precondition(prefs.customizing && prefs.customIDs.isEmpty)
            click(391, 135)
            flush(0.55)
            // Scroll inside this editor only. Round lives on the new
            // head shelf and Spots stays in Features, below coat patterns.
            func features(_ view: NSView) -> NSScrollView? {
                if let scroll = view as? NSScrollView,
                   (scroll.documentView?.bounds.height ?? 0) > scroll.contentView.bounds.height + 50 {
                    return scroll
                }
                for child in view.subviews {
                    if let result = features(child) { return result }
                }
                return nil
            }
            let scroller = features(host)!
            let clip = scroller.contentView
            func scroll(_ y: CGFloat? = nil) {
                let end = scroller.documentView!.bounds.maxY - clip.bounds.height
                clip.scroll(to: CGPoint(x: 0, y: y ?? end))
                scroller.reflectScrolledClipView(clip)
                flush(0.40)
            }
            scroll(458)
            click(596, 286) // Round
            scroll()
            click(683, 110) // Rosettes
            scroll() // The pattern tint row expands the shelf.
            click(784, 419) // Spots
            try save("Shape")
            click(147, 487)
            try save("Movement")
            click(595, 195)
            try save("Personality")
            click(796, 26)
            precondition(!prefs.customizing && prefs.displayName == "Willow")
            precondition(prefs.family == .cat && prefs.movement == .dog)
            let edited = prefs.profile.finish.wardrobe
            precondition(edited.face == .round && edited.mark == .spots)
            precondition(prefs.profile.finish.styling.pattern == 2)
            let options = LookOption.all(in: .dog, entries: supply.entries).map(\.title)
            precondition(options.contains("Beagle") && options.contains("Beagle coat"))
        case "Desk", "PanelDesk":
            prefs.page = .settings
            flush()
            let layout = CompanionSettings.Plan(size)
            let left = layout.left + layout.column + layout.gap
            let y = menu ? 88 : max(64, layout.top - 138) + 20
            let x = menu ? 129 : left + layout.column * 0.40
            if menu {
                try save("PanelMotion")
                click(146, y)
            }
            try save(mode + "Cursor")
            // Reach each subpage, then confirm we have really returned to
            // the mode selector. Use a different value after every dismissal.
            let modeX = menu ? [75.0, 152, 228, 305] : [504.0, 590, 676, 763]
            let modeY = 182.0
            let row = menu ? [286.0, 365, 444] : [279.0, 367, 451]
            let visits: [(String, Int, Int32)] = [("Dot", 1, 1), ("Edges", 2, 0), ("Sight", 0, 2)]
            for (index, visit) in visits.enumerated() {
                let (name, segment, expected) = visit
                click(x, row[index])
                try save(mode + name)
                if index == 1 { key(36, "\r") } else { key(53, "\u{1b}") }
                click(modeX[segment], modeY)
                precondition(prefs.pointerMode == expected && prefs.pointerTheme == nil,
                             "Did not return from " + name)
            }
            click(modeX[3], modeY)
            precondition(prefs.cursorChoice == 3 && prefs.pointerTheme == .ink)
            click(menu ? 190 : 635, menu ? 280 : 282) // Honey
            precondition(prefs.pointerTheme == .honey && prefs.pointerMode == 2)
            try save(mode + "CursorOnly")
            click(modeX[0], modeY)
            precondition(prefs.cursorChoice == 2 && prefs.pointerTheme == nil)
            click(menu ? 232 : left + layout.column / 2, y)
            try save(mode + "Reactions")
            click(menu ? 319 : left + layout.column * 0.86, y)
            try save(mode + "Apps")
            let head = menu ? 120 : max(64, layout.top - 138) + 54
            let bottom = menu ? 493 : layout.top + 4 * layout.row + 3 * layout.space + 60
            for (index, name) in ["Behavior", "Roam", "Follow", "Games", "Exceptions"].enumerated() {
                click(x, head + 8 + (Double(index) + 0.5) * (bottom - head - 16) / 5)
                try save(mode + name)
                key(53, "\u{1b}")
            }
            click(menu ? 146 : left + layout.column / 6, y)
            click(menu ? 184 : 633, menu ? 179 : 174)
            precondition(prefs.pointerMode == 1 && prefs.page == .settings)
        default: preconditionFailure()
        }
    }
}
