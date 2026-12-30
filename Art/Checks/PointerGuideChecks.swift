// @testable offline and on-demand UI-only checks. No full-screen images,
// real authorization prompts or keyboard events are generated here.
import AppKit
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main enum PointerGuideChecks {
    @MainActor static func main() throws {
        setbuf(stdout,nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let model = CatModel(url: Bundle.main.resourceURL!.appendingPathComponent("Cats/Shadow.cat"))!
        let screens = NSScreen.screens
        guard let screen=screens.first else { exit(2) }
        let ceiling = screen.frame.maxY
        let displays = screens.map(Display.init)
        let guide = PointerGuide()
        defer { guide.clear() }
        func wait(_ time:Double) { RunLoop.main.run(until:Date(timeIntervalSinceNow:time)) }
        let clock = { ProcessInfo.processInfo.systemUptime }
        let surroundings=Surroundings()
        surroundings.displays=displays.map{$0.area(below:ceiling)}
        if CommandLine.arguments.contains("--observe") {
            let began=clock()
            let cursor=CursorLease()
            var ever=false, guided=0, real=0, seen=0, later=0, custom=0, both=0
            var style = DotStyle()
            style.inner = 0x22ecc1
            style.diameter = 13
            print("ready")
            while clock()-began < 12 {
                let mouse=NSEvent.mouseLocation
                guard let display=displays.first(where:{$0.frame.contains(mouse)}) else { wait(0.02);continue }
                surroundings.look(at:mouse,now:clock(),closely:true,him:guide.panel?.windowNumber ?? 0)
                if surroundings.screenshot {
                    if !ever {
                        let metadata = CGWindowListCopyWindowInfo(.optionIncludingWindow, CGWindowID(surroundings.number)) as? [[String:Any]]
                        let pid = metadata?.first?[kCGWindowOwnerPID as String] as? pid_t ?? 0
                        print("Selecting",surroundings.level,surroundings.guide == .selection,
                            "CLI", Surroundings.screenshotProcess(pid), "capture bundle",
                            Surroundings.captureTool(NSRunningApplication(processIdentifier:pid)?.bundleIdentifier))
                    }
                    ever=true
                    if let focus=surroundings.guide, focus == .selection {
                        guide.show(focus, at:mouse, display:display,ceiling:ceiling,model:model,
                                   size:72,pet:true,held:false,now:clock(),target:surroundings.number,reduced:false,style:style)
                        guided += 1
                        if cursor.pointerIsVisible == true { real += 1 }
                        if let p=guide.panel, p.isVisible && !p.surface.isEmpty
                            && Surroundings.above(surroundings.number,pet:p.windowNumber) {
                            seen += 1
                            let expected=CGPoint(x:mouse.x-display.frame.minX,y:mouse.y-display.frame.minY)
                            if p.surface.guidePointer == expected {
                                custom += 1
                                if p.surface.guidePetVisible { both += 1 }
                            }
                        }
                    }
                } else if ever {
                    guide.clear()
                    later += 1
                    if later > 10 { break }
                }
                wait(0.016)
            }
            print("Selection",guided,"native pointer",real,"visible above",seen,"custom",custom,"both",both,"exit",later)
            guard both >= 3 && later > 0 && guide.panel == nil else { exit(7) }
            return
        }
        let area=CGRect(x:-1456,y:-200,width:1456,height:980)
        let prompt=CGRect(x:area.midX-232,y:area.midY-129,width:464,height:258)
        precondition(PointerGuide.classify(owner:"com.apple.screencaptureui",level:1498,bounds:area,
                                              full:true,selector:true,elevated:false) == .selection)
        precondition(PointerGuide.classify(owner:nil,level:1498,bounds:area,
                                              full:true,selector:true,elevated:false) == .systemOnly)
        precondition(PointerGuide.classify(owner:"com.apple.SecurityAgent",level:24,bounds:prompt,
                                              full:false,selector:false,elevated:true) == .systemOnly)
        precondition(PointerGuide.classify(owner:"com.apple.UserNotificationCenter",level:0,bounds:prompt,
                                              full:false,selector:false,elevated:false) == .dialog(prompt))
        precondition(PointerGuide.classify(owner:"demo",level:0,bounds:prompt,
                                              full:false,selector:false,elevated:false) == nil)
        for owner in ["com.apple.UserNotificationCenter","com.apple.usernotificationcenter",
                      "com.apple.CoreServicesUIAgent","com.apple.tccd"] {
            for level in [0,8,24,103,104] {
                let route=PointerGuide.classify(owner:owner,level:level,bounds:prompt,full:false,selector:false,elevated:false)
                precondition(route == .dialog(prompt) && route?.canReplacePointer == true)
            }
        }
        precondition(PointerGuide.Context.selection.canReplacePointer)
        precondition(!PointerGuide.Context.systemOnly.canReplacePointer && !PointerGuide.Context.field.canReplacePointer)
        let domain = "local.shadowcat.selector-check." + UUID().uuidString
        let defaults = UserDefaults(suiteName: domain)!
        defer { defaults.removePersistentDomain(forName: domain) }
        let prefs = Preferences(store:defaults)
        prefs.enabled = true
        let ui = "com.apple.screencaptureui"
        func route(sleep:Bool=false,video:Bool=false) -> DesktopRoute {
            DesktopRoute.choose(prefs,sleeping:sleep,identifier:ui,detectedGame:false,
                                customPointer:true,fullscreen:true,avoidVideo:video)
        }
        for identity in ["com.apple.dock","com.apple.DOCK","com.apple.notificationcenterui","com.apple.NotificationCenter","com.apple.controlcenter"] {
            for shape in [CGRect(x:0,y:0,width:1200,height:84), CGRect(x:0,y:0,width:84,height:900), area,prompt] {
                for z in [20,24,107,1200] {
                    precondition(PointerGuide.classify(owner:identity,level:z,bounds:shape,full:shape==area,
                                                      selector:false,elevated:true) == nil)
                }
            }
        }
        for target in [ui,"com.apple.dock","com.apple.notificationcenterui","com.apple.UserNotificationCenter","com.apple.CoreServicesUIAgent","com.apple.tccd"] {
            for mode:Int32 in [0,1,2] {
                prefs.pointerMode = mode
                let path = DesktopRoute.choose(prefs,sleeping:false,identifier:target,detectedGame:false,
                                               customPointer:true,fullscreen:true)
                precondition(path.reason == .active && path.pointerMode(prefs) == mode)
            }
        }
        prefs.pointerMode = 0
        precondition(route().reason == .active && route().pointerMode(prefs) == 0)
        prefs.pointerTheme = .lagoon
        precondition(route().reason == .active && route().pointerMode(prefs) == 2)
        precondition(MacReleases.older("0.6.0",than:"0.6.1a") && MacReleases.older("0.6.1a",than:"0.6.1"))
        precondition(!MacReleases.older("0.6.1a",than:"0.6.0"))
        precondition(route(sleep:true).reason == .screen && route(video:true).reason == .video)
        prefs.exclusions[ui] = "Screenshot"
        precondition(route().reason == .excluded)
        prefs.enabled = false
        precondition(route().reason == .disabled)
        print("PASS selector routing, theme, native pointer, protected routes and exclusions")
        for (bundle, expected) in [("com.apple.SecurityAgent",true), ("com.apple.loginwindow",true),
                                   ("com.apple.LocalAuthentication.UIAgent",true), ("com.apple.AuthorizationHost",true),
                                   ("com.apple.screensaver.engine",true), ("com.example.Editor",false)] {
            precondition(Loft.protected(bundle) == expected)
        }
        for secure in [true,false] {
            for mode: PointerGuide.Context? in [nil,.field,.selection,.dialog(prompt),.systemOnly] {
                precondition(PointerGuide.resolve(mode,shield:true,secureInput:secure,systemSession:true) == .systemOnly)
                precondition(PointerGuide.resolve(mode,shield:false,secureInput:secure,systemSession:true) == .systemOnly)
                precondition(PointerGuide.resolve(mode,shield:false,secureInput:secure,systemSession:false)
                             == (mode ?? (secure ? .field:nil)))
            }
            precondition(PointerGuide.resolve(nil,shield:true,secureInput:secure,systemSession:false) == .systemOnly)
        }
        precondition(MacPointerColors.hex(0x000a05) == "000A05")
        precondition(MacPointerColors.hex(0xff7900) == "FF7900")
        precondition(NSWorkspace.shared.urlForApplication(toOpen:MacPointerColors.settings) != nil)
        print("PASS ordinary secure fields, system boundaries, foreground routing and color handoff")
        let small = CGRect(x:-420,y:0,width:420,height:244)
        let panel = CGRect(x:-315,y:65,width:210,height:114)
        let tiny = PointerGuide.portraitSize(87,in:small,dialog:panel)
        precondition(tiny >= 24 && tiny < 62)
        let fit = PointerGuide.position(at:CGPoint(x:-160,y:96),in:small,size:tiny,avoiding:panel)
        precondition(fit != nil && !panel.insetBy(dx:-tiny*0.78,dy:-tiny*0.78).contains(fit!))
        print("PASS narrow dialog placement")
        var cases=0
        for w in [32.0,48,66] {
            for col in 0...32 {
                for row in 0...20 {
                    let mouse=CGPoint(x:area.minX + CGFloat(col)/32*area.width,y:area.minY + CGFloat(row)/20*area.height)
                    if prompt.contains(mouse) {
                        let pet=PointerGuide.position(at:mouse,in:area,size:w,avoiding:prompt)!
                        precondition(!prompt.insetBy(dx:-w*0.78,dy:-w*0.78).contains(pet))
                    }
                    let center = CGPoint(x:area.midX,y:area.midY)
                    for radius in [3.5,4.5,9.0,11.0] {
                        for origin: CGPoint? in [nil,center,CGPoint(x:area.maxX+500,y:area.midY)] {
                            let p=PointerGuide.selectionPosition(at:mouse,in:area,size:w,dragStart:origin,cursorRadius:radius)!
                            precondition(area.insetBy(dx:0.78*w,dy:0.78*w).contains(p))
                            let distance=hypot(p.x-mouse.x,p.y-mouse.y)
                            // A full selection can leave no nearby outside edge. Even then,
                            // do not put him at the opposite end of the selection.
                            precondition(distance >= w*0.72+radius+1.9 && distance < w*1.17+12)
                            if let start=origin, start != mouse {
                                let box=CGRect(x:min(mouse.x,start.x),y:min(mouse.y,start.y),
                                               width:abs(mouse.x-start.x),height:abs(mouse.y-start.y))
                                let pad=0.8*w+2,reach=0.8*w+max(6,radius+2)
                                let safe=area.insetBy(dx:pad,dy:pad)
                                let fits = (mouse.x<=start.x && mouse.x-reach>=safe.minX) ||
                                    (mouse.x>=start.x && mouse.x+reach<safe.maxX) ||
                                    (mouse.y<=start.y && mouse.y-reach>=safe.minY) ||
                                    (mouse.y>=start.y && mouse.y+reach<safe.maxY)
                                if fits {precondition(!box.insetBy(dx:-w*0.78,dy:-w*0.78).contains(p))}
                            }
                        }
                    }
                    cases += 1
                }
            }
        }
        print("PASS", cases, "positions, dialog separation, selection, protected shield")
        let firstCorner = PointerGuide.selectionPosition(at: CGPoint(x:area.minX+1,y:area.maxY-1), in: area,
                                                size: 66, dragStart: nil, cursorRadius:4.5)!
        let nextCorner = PointerGuide.selectionPosition(at: CGPoint(x:area.minX+8,y:area.maxY-8), in: area,
                                               size: 66, dragStart: nil, cursorRadius:4.5)!
        precondition(abs(nextCorner.x-firstCorner.x-7)<0.01 && abs(nextCorner.y-firstCorner.y+7)<0.01)
        print("PASS moving corners and alpha version ordering")
        for w in [32.0,48,66] {
            let mid=CGPoint(x:area.midX,y:area.midY)
            let p=PointerGuide.selectionPosition(at:mid,in:area,size:w,dragStart:nil,cursorRadius:4.5)!
            let old=hypot(w*0.78+28,w*0.78+17)
            let distance=hypot(p.x-mid.x,p.y-mid.y)
            precondition(distance <= old*0.53)
            print("Size",w,"center-to-pointer",old,"->",distance)
        }
        let synthetic=Surroundings { id,_,_ in
            switch id {
            case 71:return Surroundings.Reading(guide:.dialog(prompt))
            case 72:return Surroundings.Reading(guide:.systemOnly)
            default:return Surroundings.Reading()
            }
        }
        synthetic.check(window:71,pet:0,now:clock())
        wait(0.05)
        precondition(synthetic.guide == .dialog(prompt) && !synthetic.awaitingGuide)
        synthetic.lookAgain()
        precondition(synthetic.awaitingGuide)
        synthetic.check(window:71,pet:0,now:clock())
        synthetic.check(window:72,pet:0,now:clock())
        precondition(synthetic.awaitingGuide && synthetic.guide == nil)
        wait(0.08)
        precondition(synthetic.guide == .systemOnly && !synthetic.awaitingGuide)
        synthetic.check(window:73,pet:0,now:clock())
        wait(0.05)
        precondition(!synthetic.awaitingGuide && synthetic.guide == nil)
        print("PASS 24948 compact placements and transitions between owners")
        if CommandLine.arguments.contains("--geometry-only") { return }
        // A short, nonactivating test surface. No text, imitation of a system
        // alert, or access to another application's window contents.
        let midpoint=CGPoint(x:screen.frame.midX,y:screen.frame.midY)
        let box=CGRect(x:midpoint.x-154,y:midpoint.y-84,width:308,height:168)
        let dialog=NSPanel(contentRect:box,styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        // Unfocused, empty and never given input.
        let password = NSSecureTextField(frame:CGRect(x:54,y:61,width:200,height:33))
        password.isHidden = true
        dialog.contentView?.addSubview(password)
        dialog.level = .modalPanel
        dialog.ignoresMouseEvents=true
        dialog.backgroundColor = .clear
        dialog.isOpaque=false
        dialog.hasShadow=false
        dialog.alphaValue=0.02
        dialog.isReleasedWhenClosed=false
        defer{dialog.orderOut(nil);dialog.close()}
        dialog.hidesOnDeactivate=false
        dialog.orderFrontRegardless()
        wait(0.12)
        print("Test modal",dialog.windowNumber,dialog.level.rawValue,dialog.isVisible)
        surroundings.check(window:dialog.windowNumber,pet:0,now:clock())
        let end=clock()+2
        while !surroundings.overDialog && clock()<end {wait(0.02)}
        guard let scene=surroundings.guide,case .dialog=scene else {
            print("Missing modal",surroundings.level,surroundings.overDialog)
            exit(3)
        }
        guide.show(scene,at:midpoint,display:displays[0],ceiling:ceiling,model:model,size:72,pet:true,held:false,
                   now:clock(),target:dialog.windowNumber,reduced:false)
        guard let window=guide.panel else { exit(4) }
        wait(0.22)
        let higher=Surroundings.above(dialog.windowNumber,pet:window.windowNumber)
        print("Panel",window.level.rawValue,"modal",surroundings.level,"above",higher,"drawn",!window.surface.isEmpty)
        precondition(higher && !window.surface.isEmpty && !window.isKeyWindow && !window.canBecomeKey && window.ignoresMouseEvents)
        let local=CGPoint(x:midpoint.x-screen.frame.minX,y:midpoint.y-screen.frame.minY)
        precondition(window.surface.guidePetVisible && window.surface.guidePointer == local)
        precondition(guide.visiblePointer(above:dialog.windowNumber,now:clock()))
        precondition(!guide.visiblePointer(above:dialog.windowNumber+1,now:clock()))
        guide.suppressPointer(now:clock())
        precondition(window.surface.guidePointer == nil && window.surface.guidePetVisible)
        precondition(!guide.visiblePointer(above:dialog.windowNumber,now:clock()))
        var chosen=DotStyle().shaped(.heart)
        chosen.inner = 0xff4488
        chosen.diameter = 15
        chosen.details.trail = .comet
        chosen.details.click = .heart
        let point = PointerGuide.resolve(nil,shield:false,secureInput:true,systemSession:false)!
        guide.show(point,at:midpoint,display:displays[0],ceiling:ceiling,model:model,size:72,pet:true,held:false,
                   now:clock(),target:dialog.windowNumber,reduced:true,style:chosen)
        wait(0.09)
        precondition(window.surface.guidePetVisible && window.surface.guidePointer == local)
        let dots=window.surface.subviews.compactMap { $0 as? PointerDot }
        precondition(dots.count == 1 && dots[0].isShowing && dots[0].accents == nil)
        precondition(window.ignoresMouseEvents && window.surface.hitTest(local) == nil && !window.isKeyWindow)
        guide.show(scene,at:midpoint,display:displays[0],ceiling:ceiling,model:model,size:72,pet:false,held:false,
                   now:clock(),target:dialog.windowNumber,reduced:true,style:PointerTheme.ember.style(size:12),theme:.ember)
        wait(0.06)
        precondition(!window.surface.guidePetVisible && window.surface.guidePointer == local)
        print("PASS chosen pet, heart, cursor-only theme, prompt hit testing, no typing or click effects")
        guide.show(.selection, at:midpoint, display:displays[0],ceiling:ceiling,model:model,
                   size:72,pet:true,held:false,now:clock(),target:0,reduced:false,customPointer:false)
        // The live canvas schedules the first Metal frame asynchronously after
        // leaving cursor-only mode. The native-pointer handoff is immediate.
        precondition(window.surface.guidePointer == nil)
        let drawnBy=clock()+0.8
        while !window.surface.guidePetVisible && clock()<drawnBy { wait(0.01) }
        precondition(window.surface.guidePetVisible && window.surface.guidePointer == nil)
        guide.show(.selection, at:midpoint, display:displays[0],ceiling:ceiling,model:model,
                   size:72,pet:false,held:false,now:clock(),target:0,reduced:false,theme:.lagoon)
        precondition(!window.surface.guidePetVisible && window.surface.guidePointer == local)
        guide.show(.systemOnly,at:midpoint,display:displays[0],ceiling:ceiling,model:model,size:72,pet:true,held:false,
                   now:clock(),target:0,reduced:true)
        precondition(guide.panel == nil && !window.isVisible && !NSApp.isActive)
        print("PASS ordinary modal and clear")
        let first = CGPoint(x:screen.frame.minX + 1,y:screen.frame.minY + 1)
        let far = CGPoint(x:screen.frame.maxX - 1,y:screen.frame.maxY - 1)
        precondition(PointerGuide.selectionPosition(at:far,in:screen.frame,size:66,dragStart:first,cursorRadius:4.5) != nil)
        let surface = StageView(frame:screen.frame)
        var checked = 0
        let variants: [(CursorShape, PointerTheme?)] = CursorShape.allCases.map { ($0,nil) }
            + PointerTheme.allCases.map { (.circle,$0) }
        for (shape,theme) in variants {
            for size in [7.0, 10.5, 18] {
                var style = theme?.style(size:size) ?? DotStyle()
                style.details.shape = shape
                style.diameter = size
                style.inner = 0xff7111
                let position = CGPoint(x:203.125,y:111.875)
                surface.showGuidePointer(at:position,style:style,theme:theme,now:clock())
                precondition(surface.guidePointer == position && !surface.isEmpty)
                surface.clear()
                precondition(surface.guidePointer == nil && surface.isEmpty)
                checked += 1
            }
        }
        print("PASS",checked,"dot and theme samples, exact hotspot and clear")
    }
}
