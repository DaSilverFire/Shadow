import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

// Draws the app's real pages off screen: look <folder> <place:page:cat:light|dark[:WxH][:flags]> ...
// Flags: paused, away, sound, grid, toys, excused, help, apps, ink, paper, tiles, switched, small, big
let args = Array(CommandLine.arguments.dropFirst())
// As if "Keyboard navigation" were switched on in the system settings, for this process only.
if args.contains("buttons") { UserDefaults.standard.setVolatileDomain(["AppleKeyboardUIMode": 3], forName: UserDefaults.argumentDomain) }
NSApplication.shared.setActivationPolicy(.prohibited)
let suite = "local.shadowcat.look.tmp\(getpid())"
UserDefaults().removePersistentDomain(forName: suite)

struct Still: View {
    let ground: Playground
    let size: CGSize
    let dark: Bool
    var body: some View { Image(nsImage: picture()).resizable().frame(width: size.width, height: size.height) }
    private func picture() -> NSImage {
        let k = 2.0, w = max(1, Int(size.width * k)), h = max(1, Int(size.height * k)), model = ground.album.model
        let c = sc_create(7)!
        defer { sc_destroy(c) }
        sc_use_model(c, model.handle)
        sc_cursor_mode(c, 2)
        var f = SCOutput(), p = SCPortrait(), o = ground.options, input = SCInput()
        input.scale = 1
        input.screen = SCDisplay(left: -9000, top: -9000, width: 20000, height: 20000)
        if let style = ground.portrait {
            o.size = 108; o.idleDelay = style.asleep ? 1 : 60
            input.scale = style.size / 108
            input.pointer = SCPoint(x: size.width * style.paws.x, y: size.height * style.paws.y)
            if style.asleep { sc_request(c, Clip.sleep.rawValue) }
            for i in 0..<(style.asleep ? 1400 : 300) {
                input.now = 1 + Double(i) / 120
                sc_show(c, style.asleep ? 0 : 1, SCPoint(x: size.width * 0.3, y: size.height * 0.4))
                f = sc_step(c, o, input)
            }
        } else {
            for i in 0..<200 {
                input.now = 1 + Double(i) / 120
                input.pointer = SCPoint(x: size.width * 0.5 - 90 + min(90, Double(i) * 0.6), y: size.height * 0.60)
                f = sc_step(c, o, input)
            }
        }
        sc_portrait(c, &p)
        let studio = CatRenderer.shared!, canvas = studio.canvas(wide: w, high: h)!
        _ = studio.draw(model, p, on: canvas, root: CGPoint(x: f.anchor.x * k, y: f.anchor.y * k), pixels: k, outline: ground.outline || !model.hasPaleLine)
        let cat = CatRenderer.image(canvas)!
        let image = NSImage(size: size)
        image.addRepresentation(NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!)
        let rep = image.representations[0] as! NSBitmapImageRep
        rep.size = size
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
        let g = NSGraphicsContext.current!.cgContext
        if ground.room != nil {
            let props = PlayProps(frame: NSRect(origin: .zero, size: size))
            props.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
            props.setArea(size)
            let part = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
            part.size = size
            props.cacheDisplay(in: props.bounds, to: part)
            g.draw(part.cgImage!, in: CGRect(origin: .zero, size: size))
        }
        g.draw(cat, in: CGRect(origin: .zero, size: size))
        if ground.room != nil {
            let at = CGPoint(x: f.hotspot.x, y: size.height - f.hotspot.y)
            for (r, c) in [(4.5, NSColor(srgbRed: 1, green: 0.97, blue: 0.9, alpha: 0.95)), (3.6, NSColor(srgbRed: 0.1, green: 0.08, blue: 0.12, alpha: 1)), (2.4, NSColor(srgbRed: 1, green: 0.73, blue: 0.25, alpha: 1))] {
                c.setFill(); NSBezierPath(ovalIn: NSRect(x: at.x - r, y: at.y - r, width: 2 * r, height: 2 * r)).fill()
            }
        }
        NSGraphicsContext.restoreGraphicsState()
        return image
    }
}
struct StillHost: View {
    let ground: Playground
    @Environment(\.colorScheme) private var scheme
    var body: some View { GeometryReader { g in if g.size.width > 1, g.size.height > 1 { Still(ground: ground, size: g.size, dark: scheme == .dark) } } }
}

func spin(_ s: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: s)) }

@MainActor func shoot(_ spec: String, into folder: URL) {
    let parts = spec.split(separator: ":").map(String.init), flags = Set(parts.dropFirst(4))
    let place: AppPages.Place = parts[0] == "panel" ? .panel : .window
    let page = ["cats": WindowPage.cats, "play": .play, "settings": .settings, "sheet": .sheet][parts[1]]!
    let model = CatModel(url: CatModel.files().first { CatModel.name($0) == parts[2] }!)!
    let prefs = Preferences(store: UserDefaults(suiteName: suite)!), album = CatAlbum(model), activity = WindowActivity(), transport = Transport()
    PlayProps.author = parts[2]; prefs.cat = parts[2]; prefs.page = page; prefs.size = flags.contains("small") ? 38 : flags.contains("big") ? 132 : 108
    prefs.delay = 1; prefs.speed = 1; prefs.sensitivity = 1; prefs.sound = flags.contains("sound"); prefs.enabled = !flags.contains("paused")
    prefs.suspension = flags.contains("paused") ? .disabled : flags.contains("away") ? .game : .active
    prefs.cursorAvailable = !flags.contains("excused")
    prefs.exclusions = flags.contains("apps") ? ["a": "Blender", "b": "Final Cut Pro", "c": "Roblox Studio"] : [:]
    transport.playing = false; transport.index = 6; transport.heading = 4
    if flags.contains("grid") { transport.overview = true }
    // Customize, with a look to begin with: customize, outfit, personality, dressed
    if flags.contains("dressed") {
        var p = PetProfile(); p.nickname = "Momo"; p.finish.coat = 0x8c533e; p.finish.eyes = 0x62c9ff; p.finish.otherEye = 0xffb741
        p.finish.beans = 0xc6a6fb; p.finish.wear = .collar; p.finish.pattern = .dots; p.finish.charm = .heart; p.accent = 0xffbbd1; p.motion = .playful
        prefs.save(p, on: model); album.use(model.wearing(p.finish))
    }
    // The page for the dot: dot, and with other colours dotted
    prefs.dotStyle = flags.contains("dotted") ? DotStyle(outer: 0x459fff, outline: nil, inner: 0xff557f, diameter: 16, innerPercent: 65) : DotStyle()
    prefs.customizing = flags.contains("customize") || flags.contains("outfit") || flags.contains("personality")
    var size = CGSize(width: 862, height: 541)
    for f in flags where f.first!.isNumber { let n = f.split(separator: "x").map { Double($0)! }; size = CGSize(width: n[0], height: n[1]) }
    let root = AppPages(place: place, album: album, sounds: Soundboard(), prefs: prefs, activity: activity, transport: transport, quit: {})
        .environment(\.stillCat, { AnyView(StillHost(ground: $0)) })
    let host: NSView
    if place == .panel {
        let h = NSHostingView(rootView: root.frame(width: 380).fixedSize(horizontal: false, vertical: true))
        size = h.fittingSize
        host = h
    } else { host = NSHostingView(rootView: root) }
    let window = NSWindow(contentRect: CGRect(origin: .zero, size: size), styleMask: [.borderless], backing: .buffered, defer: true)
    window.isReleasedWhenClosed = false
    window.appearance = NSAppearance(named: parts[3] == "dark" ? .darkAqua : .aqua)
    window.contentView = host
    host.frame = CGRect(origin: .zero, size: size)
    host.layoutSubtreeIfNeeded()
    // An assistive app asks like this, and only then SwiftUI builds what it would read.
    listen()
    _ = children(host); spin(0.1); _ = children(host)
    spin(0.05)
    if flags.contains("ink") { transport.backdrop = .ink }; if flags.contains("paper") { transport.backdrop = .paper }; if flags.contains("tiles") { transport.backdrop = .tiles }
    // Cards are opened the way a person does it, by the button's own action.
    for (flag, label) in [("outfit", "Outfit"), ("personality", "Personality"), ("help", "What to try"), ("apps", "Make way in apps…"), ("dot", "Cursor dot"), ("switched", "Switch backdrop"), ("speeds", "Preview speed"), ("list", "Walk, choose a performance")] where flags.contains(flag) {
        if !press(label, in: host) { print("no button", label, "in", spec) }
        spin(0.05)
    }
    spin(0.12)
    host.layoutSubtreeIfNeeded()
    if flags.contains("voice") { var out: [String] = []; dump(host, 0, &out); print(out.joined(separator: "\n")) }
    let k = 2.0
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size.width * k), pixelsHigh: Int(size.height * k), bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    rep.size = size
    host.cacheDisplay(in: host.bounds, to: rep)
    if place == .window, !flags.contains("bare") {
        // The window's own buttons, where it puts them: 26 points down, from 19 to 79 points in.
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
        for (i, c) in [(1.0, 0.37, 0.34), (1.0, 0.74, 0.18), (0.16, 0.78, 0.25)].enumerated() {
            let dot = NSBezierPath(ovalIn: NSRect(x: 19 + Double(i) * 23, y: size.height - 33, width: 14, height: 14))
            NSColor(srgbRed: c.0, green: c.1, blue: c.2, alpha: 1).setFill(); dot.fill()
            NSColor(white: 0, alpha: 0.14).setStroke(); dot.lineWidth = 0.5; dot.stroke()
        }
        NSGraphicsContext.restoreGraphicsState()
    }
    let name = spec.replacingOccurrences(of: ":", with: "-").lowercased() + ".png"
    try! rep.representation(using: .png, properties: [:])!.write(to: folder.appendingPathComponent(name))
    print(name, Int(size.width), Int(size.height))
    window.contentView = nil
    window.close()
}
func listen() {
    for name in ["AXEnhancedUserInterface", "AXManualAccessibility"] {
        let sel = Selector(("accessibilitySetValue:forAttribute:"))
        if NSApp.responds(to: sel) { NSApp.perform(sel, with: NSNumber(value: true), with: name) }
    }
}
/// Finds something by its name for VoiceOver, and presses it.
func press(_ label: String, in host: NSView) -> Bool {
    guard let e = find(label, in: host) else { return false }
    return yes(e, "accessibilityPerformPress")
}

let folder = URL(fileURLWithPath: args[0])
try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
MainActor.assumeIsolated { for spec in args.dropFirst() { autoreleasepool { spec.contains(":") ? shoot(spec, into: folder) : trial(spec, into: folder) } } }
UserDefaults().removePersistentDomain(forName: suite)
