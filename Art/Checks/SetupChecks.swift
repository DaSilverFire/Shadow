// In-process fixture. The service is a fake and all windows stay hidden.
// No login items, Apple events to other processes or real accounts.
import AppKit
import ServiceManagement
import SwiftUI
@testable import ShadowMac

@main @MainActor enum SetupChecks {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout, nil)
        let out = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
        let home = out.appendingPathComponent("Private Home")
        let here = home.appendingPathComponent("Applications/Shadow.app")
        let global = URL(fileURLWithPath: "/Applications/Shadow.app")
        precondition(LoginItem.inApplications(here, home: home))
        precondition(LoginItem.inApplications(global, home: home))
        precondition(!LoginItem.inApplications(home.appendingPathComponent("Downloads/Shadow.app"), home: home))
        precondition(!LoginItem.inApplications(home.appendingPathComponent("Applications/../Downloads/Shadow.app"), home: home))
        precondition(!LoginItem.inApplications(URL(fileURLWithPath: "/Volumes/Shadow/Shadow.app"), home: home))
        precondition(!LoginItem.inApplications(home.appendingPathComponent("Applications/Shadow.pkg"), home: home))
        let normal = NSAppleEventDescriptor(eventClass: kCoreEventClass, eventID: kAEOpenApplication,
                                             targetDescriptor: nil, returnID: -1, transactionID: 0)
        precondition(!LoginItem.loginLaunch(normal) && !LoginItem.loginLaunch(nil))
        normal.setParam(NSAppleEventDescriptor(enumCode: keyAELaunchedAsLogInItem), forKeyword: keyAEPropData)
        precondition(LoginItem.loginLaunch(normal))
        let direct = NSAppleEventDescriptor(eventClass: kCoreEventClass, eventID: kAEOpenApplication,
                                             targetDescriptor: nil, returnID: -1, transactionID: 0)
        direct.setParam(NSAppleEventDescriptor(boolean: true), forKeyword: keyAELaunchedAsLogInItem)
        precondition(LoginItem.loginLaunch(direct))

        var calls = [String]()
        var status = SMAppService.Status.notRegistered
        let fixture = LoginItem(installed: true, read: { status }, enable: {
            calls.append("enable")
            status = .enabled
        }, disable: { calls.append("disable"); status = .notRegistered }, review: { calls.append("review") })
        precondition(fixture.state == .off && calls.isEmpty)
        fixture.request(true)
        fixture.request(true)
        precondition(fixture.state == .on && calls == ["enable"])
        fixture.request(false)
        fixture.request(false)
        precondition(fixture.state == .off && calls == ["enable","disable"])
        status = .requiresApproval
        fixture.refresh()
        precondition(fixture.state == .approval)
        fixture.request(true)
        precondition(calls == ["enable","disable","review"])
        status = .enabled
        fixture.refresh()
        precondition(fixture.state == .on)
        status = .notFound
        fixture.refresh()
        fixture.request(true)
        precondition(fixture.state == .unavailable && calls.count == 3)
        let portable = LoginItem(installed: false, read: { fatalError() },
                                 enable: { fatalError() }, disable: { fatalError() }, review: { fatalError() })
        portable.request(true)
        portable.request(false)
        precondition(portable.state == .portable)
        print("Valid locations, portable guard, quiet launch hints, opt-in, idempotence and external approval passed")
        let panel = NSPanel(contentRect: NSRect(x: 0,y: 0,width: 380,height: 616),
            styleMask: [.nonactivatingPanel,.borderless], backing: .buffered, defer: false)
        panel.alphaValue = 0
        panel.ignoresMouseEvents = true
        panel.isReleasedWhenClosed = false
        panel.hasShadow = false
        defer { panel.orderOut(nil); panel.contentView = nil; panel.close() }
        let suite = "local.shadowcat.test.login." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let prefs = Preferences(store: store, library: PetLibrary(home))
        let sounds = Soundboard(library: SoundLibrary(root: home.appendingPathComponent("Sounds")))
        let album = CatAlbum(CatModel(url: Bundle.main.resourceURL!.appendingPathComponent("Cats/Shadow.cat"))!)
        func wait() { RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.35)) }
        func capture(_ name: String) throws {
            wait()
            let view = panel.contentView!
            view.layoutSubtreeIfNeeded()
            view.displayIfNeeded()
            let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
            view.cacheDisplay(in: view.bounds, to: rep)
            try rep.representation(using: .png, properties: [:])!.write(to: out.appendingPathComponent(name+".png"))
        }
        for (w, h) in [(380,616), (762,500), (862,541)] {
            let style = Look(eye: SIMD3(1,0.804,0.292), dark: w > 380)
            let page = CompanionSettings(place: w == 380 ? .panel : .window, prefs: prefs,
                                         album: album, sounds: sounds, running: false)
                .frame(width: CGFloat(w), height: CGFloat(h))
                .environment(\.look, style).environment(\.colorScheme, w == 380 ? .light : .dark)
            let view = NSHostingView(rootView: page)
            view.frame = NSRect(x:0,y:0,width:w,height:h)
            panel.contentView = view
            panel.setContentSize(view.frame.size)
            panel.orderBack(nil)
            wait()
            let pt = CGPoint(x: w == 380 ? 305 : w == 762 ? 653 : 745, y: CGFloat(h)-85)
            for type: NSEvent.EventType in [.leftMouseDown,.leftMouseUp] {
                panel.sendEvent(NSEvent.mouseEvent(with: type, location: pt, modifierFlags: [],
                    timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: panel.windowNumber,
                    context: nil,eventNumber: 1,clickCount: 1,pressure: type == .leftMouseDown ? 1:0)!)
            }
            try capture("Apps-\(w)")
        }
        let style = Look(eye: SIMD3(1,0.804,0.292), dark: true)
        for state: SMAppService.Status in [.notRegistered, .requiresApproval, .enabled, .notFound] {
            status = state
            fixture.refresh()
            let page = LoginItemRow(item: fixture)
                .padding(.horizontal, 12).frame(width: 316, height: 62)
                .background(style.card).foregroundStyle(style.ink)
                .environment(\.look,style.onCard).environment(\.colorScheme,.dark)
            let view = NSHostingView(rootView: page)
            view.frame = NSRect(x:0,y:0,width:316,height:62)
            panel.contentView = view
            panel.setContentSize(view.frame.size)
            try capture("Login-\(fixture.state)")
        }
        precondition(calls.count == 3 && !NSApp.isActive)
        print("PASS 3 Settings layouts and four simulated login states. No system changes.")
    }
}
