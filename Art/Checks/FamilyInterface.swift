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
        for mode in ["Window", "Panel", "Cat", "Dog", "Mixed"] {
            try autoreleasepool { try exercise(mode, pack: pack, root: root) }
        }
        print("Picker, menu panel, library, offline batch, breed download, wardrobe and save all passed.")
    }

    private static func exercise(_ mode: String, pack: URL, root: URL) throws {
        let menu = mode == "Panel"
        let dog = mode == "Dog"
        let dark = !menu && !dog
        let size = menu ? CGSize(width: 380, height: 598) : dog ? AppWindow.least : AppWindow.size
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
        var cached: (model: CatModel, image: AnyView)?
        let pages = AppPages(place: menu ? .panel : .window, album: album, sounds: Soundboard(), prefs: prefs,
                             activity: activity, transport: Transport())
            .frame(width: size.width, height: size.height)
            .environment(\.colorScheme, dark ? .dark : .light)
            .environment(\.stillCat, { page in
                if let cached, cached.model === page.album.model { return cached.image }
                let image = portrait(page, size: size)
                cached = (page.album.model, image)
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
            click(menu ? 288 : 754, menu ? 36 : 58)
            precondition(shelf.selection?.isEmpty == true)
            click(menu ? 84 : 104, menu ? 243 : 285)
            click(menu ? 285 : 297, menu ? 243 : 285)
            precondition(shelf.selection == ["Ash", "Auburn"])
            try save(mode + "Selection")
            click(menu ? 277 : 750, menu ? 128 : 165)
            try save(mode + "Filter")
            key(53, "\u{1b}")
            precondition(prefs.collectionOpen && shelf.selection == ["Ash", "Auburn"])
            click(menu ? 294 : 473, menu ? 83 : 112)
            try save(mode + "Review")
            click(menu ? 275 : 727, menu ? 558 : 500)
            settle()
            precondition(shelf.installed.count == 14 && shelf.installed.isSuperset(of: ["Ash","Auburn"]))
            precondition(prefs.cat == "Shadow" && shelf.selection == nil)
            try save(mode + "Installed")
        case "Cat":
            prefs.createPet()
            try save("Looks")
            click(476, 286)
            precondition(shelf.installed.count == 12 && shelf.current == nil)
            try save("Offer")
            click(755, 472)
            settle()
            precondition(shelf.installed.count == 13 && shelf.installed.contains("Chai") && prefs.cat == "Shadow")
            try save("Abyssinian")
            click(791, 33)
            precondition(!prefs.customizing && prefs.profile.finish.lookKey == "aby" && prefs.base == "Chai")
        case "Dog":
            prefs.createPet()
            try save("DogLooks")
            click(494, 206)
            search("shiba")
            try save("Shiba")
            showSets(641, 155)
            try save("DogSets")
            click(580, 155)
            click(448, 207)
            try save("DogPieces")
            click(390, 310)
            click(696, 30)
            precondition(!prefs.customizing && prefs.profile.finish.piece(.head) == .geeble)
            precondition(prefs.profile.finish.meme(for: .dog) == nil)
        case "Mixed":
            prefs.createPet()
            flush()
            showSets(738, 155)
            try save("Sets")
            click(480, 248)
            try save("FullSet")
            click(676, 160)
            try save("OutfitPieces")
            click(500, 333)
            click(540, 265)
            search("clap")
            click(498, 341)
            try save("Mixed")
            click(794, 31)
            let edit = prefs.profile.finish
            precondition(!prefs.customizing && edit.piece(.head) == .cheer && edit.piece(.detail) == .gnarp)
            precondition(edit.piece(.clothes) == .gnarp && edit.meme(for: .cat) == nil)
        default: preconditionFailure()
        }
    }
}
