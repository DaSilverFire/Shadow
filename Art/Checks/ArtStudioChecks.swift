import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// A private preferences suite, an invisible AppKit panel and offscreen Metal images.
/// Synthetic events are directed only to our own host, with no display recording.
@main @MainActor enum ArtStudioChecks {
    final class Panel: NSPanel { override var canBecomeKey: Bool { true } }
    static func wait(_ t: Double = 0.25) {
        RunLoop.main.run(until:Date(timeIntervalSinceNow:t))
    }

    static func main() throws {
        setbuf(stdout,nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let dest=URL(fileURLWithPath:CommandLine.arguments[1])
        let root=FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at:dest,withIntermediateDirectories:true)
        defer { try? FileManager.default.removeItem(at:root) }
        let suite="local.shadow.drawings."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        let folder=Bundle.main.resourceURL!.appendingPathComponent("Cats")
        let supply=PetSupply(bundled:folder,root:root.appendingPathComponent("Guests"))
        let prefs=Preferences(store:store,library:PetLibrary(root),supply:supply)
        let cat=CatModel(url:supply.file("Shadow")!)!
        let album=CatAlbum(cat)

        let app = "com.apple.pixelmator"
        func route(_ id: String = "com.apple.pixelmator", game: Bool = false, video: Bool = false) -> DesktopRoute {
            DesktopRoute.choose(prefs, sleeping:false, identifier:id, detectedGame:game,
                                customPointer:true, fullscreen:true, avoidVideo:video)
        }
        precondition(prefs.drawingMode == .auto && route().drawing && route().pointerMode(prefs) == 0)
        precondition(route().reason == .active && !route().allowsEdgePlay)
        precondition(!route("com.apple.Preview").drawing && !route("com.apple.Safari").drawing)
        precondition(!route(game:true).drawing && route(game:true).reason == .game)
        precondition(!route(video:true).drawing && route(video:true).reason == .video)
        prefs.exclusions[app] = "Exclude"
        precondition(route().reason == .excluded)
        prefs.exclusions = [:]
        prefs.extraDrawingApps = ["com.example.doodle": "Doodle"]
        precondition(route("com.example.doodle").drawing)
        prefs.drawingMode = .pencil
        let restored = Preferences(store:store,library:PetLibrary(root),supply:supply)
        precondition(restored.extraDrawingApps == prefs.extraDrawingApps && restored.drawingMode == .pencil)
        prefs.extraDrawingApps = [:]
        prefs.drawingMode = .off
        precondition(!route().drawing && route().reason != .active)
        prefs.drawingMode = .auto
        for mode in DrawingMode.allCases {
            for clip: Clip in [.sleep, .lie, .groom, .roll, .eat, .purr, .boop, .meow, .yarn, .spin, .loading] {
                precondition(mode.tool(automatic: 1, clip: clip.rawValue) == 0)
            }
        }
        var page = PracticePaper()
        for n in 0..<52 {
            for i in 0..<1600 {
                page.drag(CGPoint(x:i%2,y:n),in:CGSize(width:160,height:90),brush:n%2==0)
            }
            page.end()
        }
        precondition(page.lines.count == 48 && page.lines.last?.points.count == 1400)
        page.undo()
        precondition(page.lines.count == 47)
        print("Passed art routing, app override, exclusions, native cursor policy, movement gates and pad limits")
        if CommandLine.arguments.count > 2 {
            let bodies = URL(fileURLWithPath:CommandLine.arguments[2])
            let flynn = CatModel(url:bodies.appendingPathComponent("Flynn.cat"))!
            var wide = PetFinish()
            wide.wardrobe.face = .round
            let artist = CatAlbum(flynn.wearing(wide))
            try exercise(prefs,artist,dest,"Flynn",CGSize(width:862,height:541),true)
        }
        for (name,width,height,dark) in [("Window",862,541,true),("Small",762,500,false),("Panel",380,616,true)] {
            prefs.drawingMode = .auto
            try exercise(prefs,album,dest,name,CGSize(width:width,height:height),dark)
        }
    }
    static func exercise(_ prefs:Preferences,_ album:CatAlbum,_ root:URL,_ name:String,_ size:CGSize,_ dark:Bool) throws {
        let panel=size.width==380
        prefs.studio.roomPreview = panel || name == "Small"
        let bounds=CGRect(origin:.zero,size:size)
        let window=Panel(contentRect:bounds,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        window.alphaValue=0
        window.isReleasedWhenClosed=false
        window.ignoresMouseEvents=true
        window.becomesKeyOnlyIfNeeded=true
        window.appearance=NSAppearance(named:dark ? .darkAqua:.aqua)
        let activity=WindowActivity()
        activity.panelHeight=size.height
        activity.visible=true
        prefs.page = .settings
        let art=AppPages(place:panel ? .panel:.window,album:album,sounds:Soundboard(),prefs:prefs,
                         activity:activity,transport:Transport())
            .frame(width:size.width,height:size.height)
            .environment(\.colorScheme,dark ? .dark:.light)
        let host=NSHostingView(rootView:art)
        host.sizingOptions=[]
        host.safeAreaRegions=[]
        window.contentView=host
        window.setContentSize(size)
        window.orderBack(nil)
        defer {activity.visible=false;window.orderOut(nil);window.contentView=nil;window.close()}
        wait(0.5)
        func save(_ key:String) throws {
            wait()
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let image=host.bitmapImageRepForCachingDisplay(in:bounds)!
            host.cacheDisplay(in:bounds,to:image)
            try image.representation(using:.png,properties:[:])!.write(to:root.appendingPathComponent(name+"-"+key+".png"))
            print(name,key)
        }
        func click(_ x:Double,_ y:Double) {
            let time=ProcessInfo.processInfo.systemUptime
            for down in [true,false] {
                window.sendEvent(NSEvent.mouseEvent(with:down ? .leftMouseDown:.leftMouseUp,
                    location:CGPoint(x:x,y:size.height-y),modifierFlags:[],timestamp:time+(down ? 0:0.016),
                    windowNumber:window.windowNumber,context:nil,eventNumber:down ? 1:2,clickCount:1,pressure:down ? 1:0)!)
            }
            wait(0.36)
        }

        click(panel ? 231 : size.width*0.736, panel ? 84 : 80)
        try save("reactions")
        click(panel ? 164 : size.width*0.73, panel ? 445 : size.height-62)
        try save("pad")
        func tools(_ view:NSView) -> [Int32] {
            var values = view.subviews.flatMap { tools($0) }
            if let pet = view as? CatView { values.append(pet.artTool) }
            return values
        }
        precondition(tools(host).contains(1), "Opening the pad should show a brush")
        let rowY = panel ? 434 : size.height-54
        if name == "Flynn" {
            for step in 1..<PracticePaper.angles.count {
                click(size.width-497,rowY)
                precondition(tools(host).contains(1))
                try save("turn-\(step)")
            }
            click(size.width-56,79)
            print("Exercised all seven practice angles on round-faced Flynn")
            return
        }
        click(panel ? 143 : 158, rowY)
        precondition(tools(host).contains(2), "Pencil in Auto")
        func stroke() {
            let t = ProcessInfo.processInfo.systemUptime
            for i in 0...14 {
                let y = (panel ? 267.0 : 252.0) + sin(Double(i) * 0.48) * 31
                let kind: NSEvent.EventType = i == 0 ? .leftMouseDown : (i == 14 ? .leftMouseUp : .leftMouseDragged)
                let event = NSEvent.mouseEvent(with:kind,
                    location:CGPoint(x:52+Double(i)*6.0,y:size.height-y),
                    modifierFlags:[], timestamp:t+Double(i)/120, windowNumber:window.windowNumber,
                    context:nil,eventNumber:i+1,clickCount:1,pressure:i == 14 ? 0:1)!
                window.sendEvent(event)
            }
            wait()
        }
        // Read just our own pad's ink area, away from the hint and live pet.
        func ink() -> Data {
            let local = CGRect(x:46,y:panel ? 231:216,width:36,height:73)
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let bitmap = host.bitmapImageRepForCachingDisplay(in:bounds)!
            host.cacheDisplay(in:bounds,to:bitmap)
            let scale = CGFloat(bitmap.pixelsWide)/bounds.width
            let rect = local.applying(CGAffineTransform(scaleX:scale,y:scale))
            return PhotoLens.png(bitmap.cgImage!.cropping(to:rect)!)!
        }
        let clear = ink()
        stroke()
        precondition(ink() != clear, "A pencil stroke is visible")
        try save("pencil")
        let undoX = panel ? 296.0 : size.width - 457
        click(undoX, rowY)
        precondition(ink() == clear, "Undo restores blank paper")
        stroke()
        precondition(ink() != clear, "Second stroke")
        click(undoX+40,rowY)
        precondition(ink() == clear, "Clear restores blank paper")
        stroke()
        print(name,"stroke, undo, draw again, clear and redraw passed")
        let left = panel ? 18.0 : size.width-345
        let groupWidth = panel ? 344.0 : 297.0
        let row = panel ? 127.0 : size.height/2-54
        click(left+groupWidth*0.375,row)
        print(name, "Brush selection", prefs.drawingMode.rawValue, tools(host))
        precondition(prefs.drawingMode == .brush && tools(host).contains(1))
        click(left+groupWidth*0.875,row)
        precondition(prefs.drawingMode == .off && !tools(host).contains(1) && !tools(host).contains(2))
        click(left+groupWidth*0.625,row)
        precondition(prefs.drawingMode == .pencil && tools(host).contains(2))
        click(left+groupWidth*0.125,row)
        precondition(prefs.drawingMode == .auto)
        click(panel ? 256 : size.width-497,rowY)
        try save("turned")
        click(size.width-56,79)
        precondition(!tools(host).contains(2))
        print(name,"opened drawing pad, switched tools, drew, turned and returned")
    }
}
