import AppKit
import ShadowCore
import SwiftUI

@testable import ShadowMac

/// Stage the real SwiftUI pages in a private fixture. No keystrokes or clicks
/// leave this process and no live session or screen contents enter the film.
@MainActor final class MovieWindow: NSWindow {
    override var screen: NSScreen? { NSScreen.screens.first }
    override var isKeyWindow: Bool { true }
    override var isMainWindow: Bool { true }
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }
    var pointer = CGPoint(x: 85, y: 510)
    override var mouseLocationOutsideOfEventStream: NSPoint { pointer }
}

@MainActor final class FilmPage {
    let window: MovieWindow
    let host: NSView
    let prefs: Preferences
    let album: CatAlbum
    let activity = WindowActivity()
    let folder: URL
    let size: CGSize
    let suite = "local.shadowcat.film." + UUID().uuidString
    let dark: Bool
    var selected: String

    static func spin(_ t: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: t)) }
    init(_ dest: URL, pet: String, page: WindowPage = .cats, dark: Bool = false, panel: Bool = false) {
        folder = dest
        self.dark = dark
        let defaults = UserDefaults(suiteName: suite)!
        prefs = Preferences(store: defaults, library: PetLibrary(dest.appendingPathComponent("test-files")))
        selected = pet
        let file = CatModel.files().first { CatModel.name($0) == pet }!
        album = CatAlbum(CatModel(url: file)!)
        prefs.cat = pet
        prefs.page = page
        prefs.sound = false
        let content = AppPages(
            place: panel ? .panel : .window, album: album, sounds: Soundboard(), prefs: prefs,
            activity: activity, transport: Transport(), quit: {})
        let box =
            panel ? CGSize(width: 380, height: AppPages.height(page)) : CGSize(width: 862, height: 541)
        size = box
        let view = NSHostingView(rootView: content.frame(width: box.width, height: box.height))
        host = view
        window = MovieWindow(
            contentRect: CGRect(origin: .zero, size: box), styleMask: .borderless, backing: .buffered,
            defer: false)
        window.isReleasedWhenClosed = false
        window.acceptsMouseMovedEvents = true
        window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        window.contentView = host
        host.frame = CGRect(origin: .zero, size: box)
        window.setFrameOrigin(CGPoint(x: -24000, y: -19000))
        window.orderFrontRegardless()
        host.layoutSubtreeIfNeeded()
        prefs.onChange = { [weak self] in
            guard let self else { return }
            let fresh: CatModel
            if album.model.name == prefs.base {
                fresh = album.model
            } else {
                fresh = CatModel(url: CatModel.files().first { CatModel.name($0) == self.prefs.base }!)!
            }
            album.use(try! prefs.resolve(fresh, reusing: selected))
            selected = prefs.cat
        }
        activity.visible = true
        for name in ["AXEnhancedUserInterface", "AXManualAccessibility"] {
            let op = NSSelectorFromString("accessibilitySetValue:forAttribute:")
            if NSApp.responds(to: op) { NSApp.perform(op, with: NSNumber(value: true), with: name) }
        }
        Self.spin(0.48)
    }
    func done() {
        activity.visible = false
        prefs.onChange = nil
        window.contentView = nil
        window.close()
        UserDefaults().removePersistentDomain(forName: suite)
    }
    static func ask(_ item: NSObject, _ key: String) -> Any? {
        let action = Selector(key)
        return item.responds(to: action) ? item.perform(action)?.takeUnretainedValue() : nil
    }
    func elements(_ item: NSObject, _ level: Int = 0) -> [NSObject] {
        guard level < 28 else { return [] }
        let sub = Self.ask(item, "accessibilityChildren") as? [NSObject] ?? []
        return [item] + sub.flatMap { elements($0, level + 1) }
    }
    func labels() -> [String: CGRect] {
        var fields = [String: CGRect]()
        for item in elements(host) {
            guard let label = Self.ask(item, "accessibilityLabel") as? String, !label.isEmpty else {
                continue
            }
            let op = NSSelectorFromString("accessibilityFrame")
            guard item.responds(to: op), let method = class_getMethodImplementation(type(of: item), op)
            else { continue }
            typealias GetRect = @convention(c) (NSObject, Selector) -> CGRect
            let r = window.convertFromScreen(unsafeBitCast(method, to: GetRect.self)(item, op))
            fields[label] = CGRect(x: r.minX, y: size.height - r.maxY, width: r.width, height: r.height)
        }
        return fields
    }
    func send(_ type: NSEvent.EventType, _ p: CGPoint) {
        window.pointer = CGPoint(x: p.x, y: size.height - p.y)
        let event = NSEvent.mouseEvent(
            with: type, location: window.pointer, modifierFlags: [],
            timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
            context: nil, eventNumber: 0, clickCount: type == .mouseMoved ? 0 : 1, pressure: 1)!
        window.sendEvent(event)
    }
    func hit(_ label: String) {
        let all = labels()
        guard let frame = all[label] else {
            print("Missing", label, all.keys.sorted())
            fflush(stdout)
            fatalError("Missing film control")
        }
        let p = CGPoint(x: frame.midX, y: frame.midY)
        send(.leftMouseDown, p)
        Self.spin(0.031)
        send(.leftMouseUp, p)
        Self.spin(0.38)
    }
    func all(_ base: NSView) -> [NSView] { [base] + base.subviews.flatMap(all) }
    func photo(scale: Double = 2, hero: Bool = false) -> CGImage {
        let w = Int(size.width * scale)
        let h = Int(size.height * scale)
        let rep = NSBitmapImageRep(
            bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8,
            samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0,
            bitsPerPixel: 0)!
        rep.size = size
        let actors = all(host).compactMap { $0 as? CatView }.flatMap { $0.layer?.sublayers ?? [] }
        let was = actors.map(\.isHidden)
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        for l in actors { l.isHidden = true }
        host.cacheDisplay(in: host.bounds, to: rep)
        for (l, hidden) in zip(actors, was) { l.isHidden = hidden }
        CATransaction.commit()
        let c = CGContext(
            data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        let theme = Look(eye: prefs.profile.theme(Look.eye(of: album.model.url)), dark: dark)
        let ink = prefs.page == .play ? theme.floor : theme.ground
        c.setFillColor(CGColor(srgbRed: ink.x, green: ink.y, blue: ink.z, alpha: 1))
        c.fill(CGRect(x: 0, y: 0, width: w, height: h))
        c.draw(rep.cgImage!, in: CGRect(x: 0, y: 0, width: w, height: h))
        if hero {
            c.scaleBy(x: scale, y: scale)
            for case let view as CatView in all(host) where !view.isHiddenOrHasHiddenAncestor {
                var cursor = view.layer
                var hidden = false
                while let current = cursor {
                    if current.opacity < 0.1 || current.isHidden { hidden = true }
                    cursor = current.superlayer
                }
                if hidden { continue }
                var rect = view.convert(view.bounds, to: host)
                if host.isFlipped { rect.origin.y = size.height - rect.maxY }
                c.saveGState()
                c.clip(to: rect)
                c.translateBy(x: rect.minX, y: rect.minY)
                Layers.paint(view, in: c)
                c.restoreGState()
            }
        }
        return c.makeImage()!
    }
    func save(_ id: String, hero: Bool = false) throws {
        Self.spin(0.22)
        let fields = labels()
        try JSONEncoder().encode(fields).write(to: folder.appendingPathComponent(id + ".json"))
        try Self.write(photo(hero: hero), folder.appendingPathComponent(id + ".png"))
        print(id, selected, fields.count)
        fflush(stdout)
    }
    static func write(_ image: CGImage, _ url: URL) throws {
        try NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])!.write(to: url)
    }
    static func capture(_ out: URL, _ source: URL, block: String) throws {
        switch block {
        case "pets":
            let scene = FilmPage(out, pet: "Shadow")
            defer { scene.done() }
            for name in ["Shadow", "Biscuit", "Radar", "Thistle", "Jun", "Bandit"] {
                let family = CatModel.family(named: name)
                // The app restores the last pet we chose for each family.
                UserDefaults(suiteName: scene.suite)!.set(name, forKey: family.lastKey)
                if scene.prefs.family != family { scene.hit(family.title) }
                if scene.prefs.cat != name { scene.hit(scene.prefs.label(for: name)) }
                precondition(scene.prefs.cat == name)
                try scene.save("home-" + name)
            }
        case "editor":
            let scene = FilmPage(out, pet: "Shadow")
            defer { scene.done() }
            scene.hit("Create a cat")
            try scene.save("build")
            scene.hit("Black smoke")
            try scene.save("smoke")
            scene.hit("Outfit")
            // The six multi-piece thumbnails are drawn one at a time.
            Self.spin(3)
            try scene.save("outfit")
            scene.hit("In bloom")
            try scene.save("meadow")
            scene.hit("Stargazer")
            try scene.save("stars")
            scene.hit("Turn right")
            try scene.save("turned")
            scene.hit("Create")
            let finish = scene.prefs.profile.finish
            precondition(finish.lookKey == "smoke" && finish.wardrobe.hat == .planet)
            try scene.save("my-cat")
        case "import":
            let scene = FilmPage(out, pet: "Shadow", dark: true)
            defer { scene.done() }
            try scene.save("file")
            let original = try PetFile.read(source, starting: .cat)
            scene.prefs.preview(try original.draft())
            try scene.save("model")
            scene.hit("Moves like")
            try scene.save("moves")
            scene.hit("Move like a red panda")
            try scene.save("hug")
            scene.hit("Try Branch hug")
            try scene.save("holding")
            scene.hit("Create")
            precondition(scene.album.model.imported != nil && scene.album.model.movement == .redPanda)
            try scene.save("saved")
            scene.prefs.removePet(scene.prefs.cat)
        case "settings":
            let scene = FilmPage(out, pet: "Jun", page: .settings)
            defer { scene.done() }
            try scene.save("prefs", hero: true)
            scene.hit("Cursor dot")
            try scene.save("dot")
            for value in 9...16 {
                scene.prefs.dotStyle.diameter = Double(value)
                try scene.save("dot-\(value)")
            }
            scene.hit("Inner · Mint")
            try scene.save("dot-wide")
            scene.hit("Done")
            try scene.save("pref-dot", hero: true)
            scene.hit("Games & Apps")
            try scene.save("in-games", hero: true)
            scene.prefs.follow(FollowedApp(id: "local.shadowcat.fiction.star", name: "Star Garden")!)
            scene.hit("Follow in selected apps")
            try scene.save("follow", hero: true)
            scene.hit("Behavior")
            scene.hit("Crosshair")
            try scene.save("crosshair", hero: true)
        case "panel":
            let scene = FilmPage(out, pet: "Bandit", dark: true, panel: true)
            defer { scene.done() }
            try scene.save("panel")
        case "room":
            let scene = FilmPage(out, pet: "Biscuit", page: .play, dark: true)
            defer { scene.done() }
            // Capture the illustrated backdrop and real controls. The
            // scripted fetch supplies the only moving ball in the shot.
            guard let props = scene.all(scene.host).compactMap({ $0 as? PlayProps }).first else {
                throw CocoaError(.fileReadCorruptFile)
            }
            precondition(props.bounds.size == FetchTake.field)
            try scene.save("test-room", hero: true)
            // Capture both real shelf selections. The timed take will draw
            // the parcel and clockwork mouse in the correct depth order.
            scene.hit("Cardboard box")
            props.isHidden = true
            for case let layer as ToyLayer in scene.all(scene.host) { layer.isHidden = true }
            Self.spin(1.8)
            try scene.save("room")
            scene.hit("Mouse")
            Self.spin(1.8)
            try scene.save("room-mouse")
        case "fetch":
            let scene = FilmPage(out, pet: "Biscuit", page: .play, dark: true)
            defer { scene.done() }
            try scene.fetch()
        default: throw CocoaError(.fileReadUnknown)
        }
    }

    /// Record a real drag in Play. Events are addressed to this hidden
    /// NSWindow only. The renderer timestamps frames to preserve timing.
    func fetch() throws {
        Self.spin(0.45)
        guard let props = all(host).compactMap({ $0 as? PlayProps }).first else {
            throw CocoaError(.fileReadCorruptFile)
        }
        var start = props.convert(props.center, to: host)
        if !host.isFlipped { start.y = size.height - start.y }
        let path = folder.appendingPathComponent("throw", isDirectory: true)
        try FileManager.default.createDirectory(at: path, withIntermediateDirectories: true)
        let t0 = ProcessInfo.processInfo.systemUptime
        var held = false
        var released = false
        var caught = false
        var called = false
        var takes = [[Double]]()
        while ProcessInfo.processInfo.systemUptime - t0 < 6.23 {
            let t = ProcessInfo.processInfo.systemUptime - t0
            if t < 0.66 {
                let f = sin(t / 0.66 * .pi * 0.5)
                send(.mouseMoved, CGPoint(x: start.x + 174 * (1 - f), y: start.y - 108 * (1 - f)))
            } else if !held {
                send(.mouseMoved, start)
                send(.leftMouseDown, start)
                held = true
            } else if !released {
                let f = min(1, max(0, (t - 0.73) / 0.34))
                let point = CGPoint(x: start.x - 177 * pow(f, 1.6), y: start.y - 51 * f)
                send(.leftMouseDragged, point)
                if f >= 1 {
                    send(.leftMouseUp, point)
                    released = true
                }
            }
            Self.spin(0.006)
            if props.carrying { caught = true }
            if t > 4.4 && !called && !props.fetching && !props.carrying, let r = labels()["Butterfly"] {
                send(.leftMouseDown, CGPoint(x: r.midX, y: r.midY))
                send(.leftMouseUp, CGPoint(x: r.midX, y: r.midY))
                called = true
            }
            let index = takes.count
            let when = ProcessInfo.processInfo.systemUptime - t0
            takes.append([when, window.pointer.x, size.height - window.pointer.y, props.carrying ? 1 : 0])
            try autoreleasepool {
                let image = photo(scale: 1.5, hero: true)
                let data = NSBitmapImageRep(cgImage: image).representation(
                    using: .jpeg, properties: [.compressionFactor: 0.975])!
                try data.write(to: path.appendingPathComponent("\(index).jpg"))
            }
            Self.spin(max(0.0002, 1.0 / 45 - (ProcessInfo.processInfo.systemUptime - t0 - t)))
        }
        try JSONEncoder().encode(takes).write(to: path.appendingPathComponent("times.json"))
        print("Frames", takes.count, "start", start, "catch", caught, "butterfly", called)
        precondition(caught)
    }
}
