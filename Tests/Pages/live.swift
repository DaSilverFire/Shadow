import AppKit
import IOSurface
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// Believes it is in front, though it is on no screen, so that hover and the keyboard work.
final class Hidden: NSWindow {
    override var isKeyWindow: Bool { true }
    override var isMainWindow: Bool { true }
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }
}
func views<T: NSView>(_ type: T.Type, in v: NSView) -> [T] { (v as? T).map { [$0] } ?? [] + v.subviews.flatMap { views(type, in: $0) } }
func every(_ v: NSView) -> [NSView] { [v] + v.subviews.flatMap(every) }

/// The real pages with the real cat in them, for as long as something is to be found out.
@MainActor final class Live {
    let prefs: Preferences, album: CatAlbum, activity = WindowActivity(), transport = Transport(), window: Hidden, host: NSView, size: CGSize
    init(_ place: AppPages.Place, _ page: WindowPage, cat: String, dark: Bool = false, size: CGSize = CGSize(width: 862, height: 541)) {
        UserDefaults().removePersistentDomain(forName: suite)
        prefs = Preferences(store: UserDefaults(suiteName: suite)!)
        album = CatAlbum(CatModel(url: CatModel.files().first { CatModel.name($0) == cat }!)!)
        prefs.cat = cat; prefs.page = page
        let root = AppPages(place: place, album: album, sounds: Soundboard(), prefs: prefs, activity: activity, transport: transport, quit: {})
        if place == .panel {
            let h = NSHostingView(rootView: root.frame(width: 380).fixedSize(horizontal: false, vertical: true)); self.size = h.fittingSize; host = h
        } else { host = NSHostingView(rootView: root); self.size = size }
        window = Hidden(contentRect: CGRect(origin: .zero, size: self.size), styleMask: [.borderless], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.acceptsMouseMovedEvents = true
        window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        window.contentView = host
        host.frame = CGRect(origin: .zero, size: self.size)
        host.layoutSubtreeIfNeeded()
        listen(); _ = children(host); spin(0.1); _ = children(host); spin(0.05)
    }
    func choose(_ cat: String) { prefs.cat = cat; album.use(CatModel(url: CatModel.files().first { CatModel.name($0) == cat }!)!) }
    /// `at` is measured from the top left.
    func mouse(_ type: NSEvent.EventType, _ at: CGPoint, clicks: Int = 1) {
        let e = NSEvent.mouseEvent(with: type, location: CGPoint(x: at.x, y: size.height - at.y), modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: type == .mouseMoved ? 0 : clicks, pressure: type == .leftMouseDown ? 1 : 0)!
        window.sendEvent(e)
    }
    func drag(from a: CGPoint, to b: CGPoint) {
        mouse(.leftMouseDown, a); spin(0.02)
        for i in 1...6 { let t = Double(i) / 6; mouse(.leftMouseDragged, CGPoint(x: a.x + (b.x - a.x) * t, y: a.y + (b.y - a.y) * t)); spin(0.01) }
        mouse(.leftMouseUp, b); spin(0.05)
    }
    func click(_ p: CGPoint) { mouse(.leftMouseDown, p); spin(0.02); mouse(.leftMouseUp, p); spin(0.08) }
    func key(_ code: UInt16, _ text: String) {
        for t in [NSEvent.EventType.keyDown, .keyUp] {
            let e = NSEvent.keyEvent(with: t, location: .zero, modifierFlags: code >= 123 ? [.numericPad, .function] : [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, characters: text, charactersIgnoringModifiers: text, isARepeat: false, keyCode: code)!
            if t == .keyDown, window.performKeyEquivalent(with: e) { continue }
            window.sendEvent(e)
        }
        spin(0.05)
    }
    /// The next one gets the keyboard, by the Tab key.
    func tab() {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, characters: "\t", charactersIgnoringModifiers: "\t", isARepeat: false, keyCode: 48)!
        NSApp.postEvent(e, atStart: true)
        _ = NSApp.nextEvent(matching: .keyDown, until: Date(timeIntervalSinceNow: 0.2), inMode: .default, dequeue: true)
        window.selectNextKeyView(nil); spin(0.08)
    }
    /// Where something is that VoiceOver knows by this name, from the top left.
    func frame(_ label: String) -> CGRect? { find(label, in: host).flatMap(frame(of:)) }
    func frame(of e: NSObject) -> CGRect? {
        guard let m = class_getMethodImplementation(type(of: e), Selector(("accessibilityFrame"))) else { return nil }
        typealias F = @convention(c) (NSObject, Selector) -> CGRect
        let r = window.convertFromScreen(unsafeBitCast(m, to: F.self)(e, Selector(("accessibilityFrame"))))
        return CGRect(x: r.minX, y: size.height - r.maxY, width: r.width, height: r.height)
    }
    /// A picture of it all, with the live cat put where his layer is.
    func picture(_ name: String, _ folder: URL, cat: Bool = true) {
        let k = 2.0
        let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size.width * k), pixelsHigh: Int(size.height * k), bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
        rep.size = size
        host.cacheDisplay(in: host.bounds, to: rep)
        if cat, let g = NSGraphicsContext(bitmapImageRep: rep)?.cgContext {
            for v in every(host) where v is CatView {
                for l in v.layer?.sublayers ?? [] where !l.isHidden && l.contents != nil {
                    let raw = l.contents! as CFTypeRef
                    guard CFGetTypeID(raw) == IOSurfaceGetTypeID() else { continue }
                    let s = raw as! IOSurface
                    s.lock(options: .readOnly, seed: nil)
                    let data = Data(bytes: s.baseAddress, count: s.bytesPerRow * s.height)
                    s.unlock(options: .readOnly, seed: nil)
                    let image = CGImage(width: s.width, height: s.height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: s.bytesPerRow, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue), provider: CGDataProvider(data: data as CFData)!, decode: nil, shouldInterpolate: true, intent: .defaultIntent)!
                    var r = v.convert(CGRect(origin: l.position, size: l.bounds.size), to: host)
                    if host.isFlipped { r.origin.y = size.height - r.maxY }
                    g.draw(image, in: r)
                }
            }
        }
        try! rep.representation(using: .png, properties: [:])!.write(to: folder.appendingPathComponent(name + ".png"))
        print(name)
    }
    func end() { activity.visible = false; spin(0.05); window.contentView = nil; window.close() }
}

@MainActor func trial(_ what: String, into folder: URL) {
    func ok(_ good: Bool, _ words: String) { print(good ? "ok  " : "BAD ", words) }
    switch what {
    case "hits":
        // At the middle of everything that can be pressed, the page has to answer, not the live view under it.
        for (place, page) in [(AppPages.Place.window, WindowPage.cats), (.window, .play), (.window, .settings), (.panel, .cats), (.panel, .play)] {
            let l = Live(place, page, cat: "Mochi")
            var n = 0, bad: [String] = [], low: [String] = []
            func walk(_ e: NSObject) {
                let role = ask(e, "accessibilityRole") as? String ?? "", label = ask(e, "accessibilityLabel") as? String ?? ""
                if ["AXButton", "AXSlider", "AXCheckBox"].contains(role), !(e is PlayProps), let f = l.frame(of: e) {
                    n += 1
                    let hit = l.host.superview.flatMap { l.host.hitTest($0.convert(CGPoint(x: f.midX, y: l.size.height - f.midY), from: nil)) }
                    if hit == nil || hit is PlayView { bad.append(label) }
                    if f.height < 28 || f.width < 28 { low.append("\(label) \(f.size)") }
                }
                children(e).forEach(walk)
            }
            walk(l.host)
            ok(bad.isEmpty && low.isEmpty && n > 5, "\(place) \(page): \(n) controls, covered by the live view: \(bad), under 28 points: \(low)")
            l.end()
        }
    case "keys":
        let l = Live(.window, .sheet, cat: "Pebble")
        let t = l.transport
        t.seek(5); l.key(124, "\u{F703}"); ok(t.index == 6, "right arrow steps to picture \(t.index + 1)")
        l.key(123, "\u{F702}"); l.key(123, "\u{F702}"); ok(t.index == 4, "left arrow, twice, to \(t.index + 1)")
        let was = t.clip; l.key(125, "\u{F701}"); ok(t.clip != was, "down arrow goes from \(was.name) to \(t.clip.name)")
        l.key(126, "\u{F700}"); ok(t.clip == was, "up arrow goes back to \(t.clip.name)")
        let playing = t.playing; l.key(49, " "); ok(t.playing != playing, "space plays")
        l.key(49, " ")
        l.window.makeFirstResponder(l.host)
        var seen: [String] = []
        for i in 0..<9 { l.key(48, "\t"); if i == 1 || i == 3 { l.picture("focus-sheet-\(i)", folder, cat: false) }; seen.append(String(describing: type(of: l.window.firstResponder!))) }
        print("after tab:", Array(Set(seen)))
        l.end()
        let m = Live(.window, .settings, cat: "Mochi")
        m.window.makeFirstResponder(m.host)
        for i in 0..<6 {
            let before = (m.prefs.page, m.prefs.size, m.prefs.speed, m.prefs.pointerMode)
            m.key(48, "\t"); m.key(124, "\u{F703}")
            let after = (m.prefs.page, m.prefs.size, m.prefs.speed, m.prefs.pointerMode)
            print("tab", i + 1, "then right arrow:", before == after ? "nothing" : "page \(after.0) size \(after.1) speed \(after.2) pointer \(after.3)")
            m.picture("focus-settings-\(i)", folder, cat: false)
        }
        m.end()
    case "live":
        let l = Live(.window, .cats, cat: "Shadow")
        l.activity.visible = true; spin(1.0); l.picture("live-cats-shadow", folder)
        l.choose("Mochi"); spin(0.15); l.picture("live-change-1", folder); spin(0.4); l.picture("live-change-2", folder); spin(1.6); l.picture("live-change-3", folder)
        l.prefs.enabled = false; l.prefs.suspension = .disabled; spin(4.5); l.picture("live-paused", folder)
        l.end()
        let m = Live(.window, .settings, cat: "Mango", dark: true)
        m.activity.visible = true; spin(1.0); m.picture("live-settings-mango", folder)
        m.prefs.size = 60; spin(1.5); m.picture("live-settings-mango-60", folder)
        m.end()
    case "opening":
        // A window that opens may give the first thing in it the keyboard. Nothing may show of that.
        let q = Live(.window, .cats, cat: "Shadow")
        q.window.makeFirstResponder(q.host); q.window.selectNextKeyView(nil); spin(0.15); q.picture("opening-quiet", folder, cat: false)
        q.tab(); q.picture("opening-tab", folder, cat: false)
        q.end()
    case "letter":
        for (place, dark) in [(AppPages.Place.window, false), (.panel, true)] {
            let l = Live(place, .play, cat: "Latte", dark: dark)
            l.activity.visible = true; spin(0.7)
            PlayProps.current?.didPlay?(PlayProps.opened); spin(0.3); l.picture("letter-\(place)", folder)
            l.end()
        }
    case "quiet":
        for page in WindowPage.allCases {
            let l = Live(.window, page, cat: "Shadow")
            l.transport.playing = true; l.activity.visible = true; spin(0.8)
            let a = CatRenderer.shared!.drawings, i = l.transport.index; spin(0.5)
            let busy = CatRenderer.shared!.drawings - a, moved = l.transport.index != i
            l.activity.visible = false; spin(0.3)
            let b = CatRenderer.shared!.drawings, k = l.transport.index; spin(1.0)
            ok(CatRenderer.shared!.drawings == b && l.transport.index == k && (busy > 0 || moved), "\(page): \(busy) drawings in half a second, and \(CatRenderer.shared!.drawings - b) in a whole one while nobody looks")
            l.end()
        }
    case "buttons":
        print("full keyboard access", NSApp.isFullKeyboardAccessEnabled)
        for (place, page, stops) in [(AppPages.Place.window, WindowPage.settings, 9), (.panel, .play, 6)] {
            let m = Live(place, page, cat: "Mochi")
            m.window.makeFirstResponder(m.host)
            for i in 0..<stops { m.window.selectNextKeyView(nil); spin(0.05); if i % 2 == 1 || i == stops - 1 { m.picture("button-\(place)-\(i)", folder, cat: false) } }
            m.end()
        }
    case "focus":
        let m = Live(.window, .settings, cat: "Mochi")
        func who() -> String { let r = m.window.firstResponder; return r.map { "\(type(of: $0))" } ?? "none" }
        print("full keyboard access", NSApp.isFullKeyboardAccessEnabled, "first", who(), "host takes focus", m.host.acceptsFirstResponder, "can become key view", m.host.canBecomeKeyView)
        m.window.makeFirstResponder(m.host); print("made first", who())
        for i in 0..<9 {
            m.tab(); m.picture("focus-\(i)", folder, cat: false)
            let was = "\(m.prefs.page) \(m.prefs.pointerMode) \(m.prefs.size) \(m.prefs.speed) \(m.prefs.delay)"
            let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [.numericPad, .function], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: m.window.windowNumber, context: nil, characters: "\u{F703}", charactersIgnoringModifiers: "\u{F703}", isARepeat: false, keyCode: 124)!
            m.window.firstResponder?.keyDown(with: e); spin(0.06)
            print(i, who(), m.window.firstResponder.map { "\(ObjectIdentifier($0).hashValue % 9999)" } ?? "", was, "->", "\(m.prefs.page) \(m.prefs.pointerMode) \(m.prefs.size) \(m.prefs.speed) \(m.prefs.delay)")
        }
        m.picture("focus-now", folder, cat: false)
        m.end()
    default: print("what is", what)
    }
}
