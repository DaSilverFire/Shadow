// Standalone hidden-view test. Every registration is captured by the
// injected test closure. This never claims a system shortcut.
import SwiftUI
import AppKit
import Carbon.HIToolbox
@testable import ShadowMac

@main @MainActor enum ShortcutChecks {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout, nil)
        let output = URL(fileURLWithPath:CommandLine.arguments[1])
        try FileManager.default.createDirectory(at:output,withIntermediateDirectories:true)
        let name = "local.shadowcat.shortcuts-test." + UUID().uuidString
        let defaults = UserDefaults(suiteName: name)!
        defer { defaults.removePersistentDomain(forName: name) }
        let prefs = Preferences(store: defaults,library: PetLibrary(output.appendingPathComponent("Pets")))
        var calls = 0
        var conflict: HotKeyChord?
        var pair: [HotKeyChord?] = []
        let keys = PetShortcuts(defaults: defaults) { first, second, active in
            calls += 1
            pair = active ? [first,second] : []
            if let conflict, active {
                if first == conflict { return [1] }
                if second == conflict { return [2] }
            }
            return []
        }
        keys.start(prefs)
        let initial = PetKeySettings()
        precondition(keys.active && pair == [.standard,.secondary] && calls == 1)
        var updates = 0
        prefs.onChange = { updates += 1; keys.refresh() }
        precondition(keys.setVisible(false) && !prefs.enabled && keys.setVisible(false) && updates == 1)
        for n in 0..<16 {
            let route = DesktopRoute.choose(prefs,sleeping:n & 1 != 0,identifier:"com.example",detectedGame:n & 2 != 0,
                                           customPointer:n & 4 != 0,fullscreen:n & 8 != 0,avoidVideo:true)
            precondition(route.reason == .disabled && route.pointerMode(prefs) == 0)
        }
        precondition(keys.setVisible(nil) && prefs.enabled)
        precondition(DesktopRoute.choose(prefs,sleeping:false,identifier:"com.example",detectedGame:false,
                                        customPointer:false,fullscreen:true,avoidVideo:true).reason == .video)
        precondition(keys.setVisible(true) && updates == 2 && calls == 1)
        var next = initial
        next.secondary = .standard
        precondition(keys.save(next) != nil && calls == 1)
        next.primary = .secondary
        precondition(keys.save(next) == nil && pair == [.secondary,.standard])
        next.primary = HotKeyChord(keyCode:UInt32(kVK_ANSI_X), modifiers:0)
        precondition(keys.save(next) != nil)
        next.primary = HotKeyChord(keyCode:UInt32(kVK_ANSI_X),modifiers:UInt32(controlKey|shiftKey))
        next.secondary = HotKeyChord(keyCode:UInt32(kVK_F19),modifiers:0)
        conflict = next.secondary
        precondition(keys.save(next) != nil && pair == [.secondary,.standard])
        conflict = nil
        precondition(keys.save(next) == nil && pair == [next.primary,next.secondary])
        precondition(PetShortcuts(defaults:defaults).settings == next)
        for on in [true,false] {
            next.primaryOn = on
            next.secondaryOn = !on
            precondition(keys.save(next) == nil && pair == [next.first,next.second])
        }
        next.secondaryOn = false
        precondition(keys.save(next) == nil && pair == [nil,nil])
        let possible = HotKeyChord.functionKeys + HotKeyChord.letters + HotKeyChord.numbers
        precondition(Set(possible).count == 56)
        for code in possible {
            precondition(HotKeyChord.keyName(code) != "?")
            let empty = HotKeyChord(keyCode:code,modifiers:0)
            precondition(empty.valid == HotKeyChord.functionKeys.contains(code))
            for option in HotKeyChord.options {
                let key = HotKeyChord(keyCode:code,modifiers:option.flag)
                precondition(key.valid == (empty.valid || option.flag != UInt32(shiftKey)))
            }
        }
        precondition(keys.save(initial) == nil)
        print("PASS two defaults, switch, duplicate, unavailable, revert, persistence, both off, 56 keys, 16 disabled routes, resume and protected video")
        let host = NSPanel(contentRect:.zero,styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        host.alphaValue = 0
        host.ignoresMouseEvents = true
        host.hasShadow = false
        host.isReleasedWhenClosed = false
        defer { host.orderOut(nil); host.contentView = nil; host.close() }
        func wait() { RunLoop.main.run(until: Date(timeIntervalSinceNow:0.27)) }
        func save(_ title:String) throws {
            wait()
            let view = host.contentView!
            view.layoutSubtreeIfNeeded()
            view.displayIfNeeded()
            let rep = view.bitmapImageRepForCachingDisplay(in:view.bounds)!
            view.cacheDisplay(in:view.bounds,to:rep)
            try rep.representation(using:.png,properties:[:])!.write(to:output.appendingPathComponent(title+".png"))
        }
        func click(_ x:Double,_ y:Double) {
            let at = CGPoint(x:x,y:host.contentView!.bounds.height-y)
            for type:NSEvent.EventType in [.leftMouseDown,.leftMouseUp] {
                host.sendEvent(NSEvent.mouseEvent(with:type,location:at,modifierFlags:[],
                    timestamp:ProcessInfo.processInfo.systemUptime,windowNumber:host.windowNumber,context:nil,
                    eventNumber:1,clickCount:1,pressure:type == .leftMouseDown ? 1 : 0)!)
            }
            wait()
        }
        let model = CatModel(url:Bundle.main.resourceURL!.appendingPathComponent("Cats/Shadow.cat"))!
        let board = Soundboard(library:SoundLibrary(root:output.appendingPathComponent("Sounds")))
        let album = CatAlbum(model)
        for (w,h) in [(380,616),(762,500),(862,541)] {
            let panel = w == 380
            let style = Look(eye: SIMD3(1,0.804,0.292),dark: !panel)
            let build = CompanionSettings(place:panel ? .panel : .window,prefs:prefs,album:album,sounds:board,running:false)
                .frame(width:CGFloat(w),height:CGFloat(h)).environment(\.look,style)
                .environment(\.colorScheme,panel ? .light : .dark)
            let view = NSHostingView(rootView:build)
            view.frame=NSRect(x:0,y:0,width:w,height:h)
            host.contentView=view
            host.setContentSize(view.frame.size)
            host.orderBack(nil)
            wait()
            click(panel ? 305 : w == 762 ? 653 : 745,85)
            try save("Apps-\(w)")
            let editor=ShortcutPage(keys:keys,panel:panel,close:{})
                .frame(width: CGFloat(w), height: CGFloat(h)).background(style.page)
                .environment(\.look,style).environment(\.colorScheme,panel ? .light : .dark)
            let controls=NSHostingView(rootView:editor)
            controls.frame=view.frame
            host.contentView=controls
            host.setContentSize(NSSize(width:w,height:h))
            wait()
            try save("Keys-\(w)")
        }
        keys.stop()
        precondition(pair.isEmpty && !keys.setVisible(false) && !NSApp.isActive)
        print("PASS isolated settings and shortcut views, keyboard registration teardown")
    }
}
