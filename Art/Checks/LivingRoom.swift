// Link against the testable ShadowMac and ShadowCore product. A hidden
// application-owned panel receives the test events. No desktop capture,
// click injection, pointer replacement or changes to the owner's profile.
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main @MainActor enum LivingPageTest {
    final class Hidden:NSPanel {override var canBecomeKey:Bool {true}}
    static var checks=0
    static func check(_ value:Bool,_ label:String) {
        if !value {print("FAIL",label);exit(1)};checks+=1
    }
    static func main() throws {
        setbuf(stdout,nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root=URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
        try FileManager.default.createDirectory(at:root,withIntermediateDirectories:true)
        let suite="local.shadowcat.frametest."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer {store.removePersistentDomain(forName:suite)}
        let prefs=Preferences(store:store,library:PetLibrary(root.appendingPathComponent("Models")))
        prefs.page = .studio
        let book=prefs.living
        book.layout=LivingLayout.preview();book.roomOpen=true
        let live=WindowActivity();live.visible=true
        let album=CatAlbum(CatModel(url:prefs.downloads.supply.file("Shadow")!)!)
        let panel=Hidden(contentRect:NSRect(x:0,y:0,width:862,height:541),styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        panel.alphaValue=0;panel.ignoresMouseEvents=true;panel.hasShadow=false
        panel.isReleasedWhenClosed=false;panel.becomesKeyOnlyIfNeeded=true
        defer {panel.orderOut(nil);panel.contentView=nil;panel.close()}
        func wait(_ dt:Double=0.24){RunLoop.main.run(until:Date(timeIntervalSinceNow:dt))}
        func mount(_ w:CGFloat,_ h:CGFloat) {
            live.panelHeight=h
            let page=AppPages(place:w<500 ? .panel:.window,album:album,sounds:Soundboard(),prefs:prefs,activity:live,transport:Transport())
                .environment(\.colorScheme,w>800 ? .dark:.light)
            let view=NSHostingView(rootView:page)
            view.frame=NSRect(x:0,y:0,width:w,height:h)
            panel.contentView=view;panel.setContentSize(NSSize(width:w,height:h));panel.orderBack(nil);wait(0.62)
        }
        func shot(_ title:String) throws {
            wait()
            let view=panel.contentView!,area=view.bounds
            view.layoutSubtreeIfNeeded();view.displayIfNeeded()
            let rep=view.bitmapImageRepForCachingDisplay(in:area)!
            view.cacheDisplay(in:area,to:rep)
            try rep.representation(using:.png,properties:[:])!.write(to:root.appendingPathComponent(title+".png"))
            print("Painted",title,area)
        }
        func stage(_ parent:NSView)->DeskPractice? {
            if let room=parent as? DeskPractice {return room}
            for v in parent.subviews {if let room=stage(v) {return room}}
            return nil
        }
        func send(_ type:NSEvent.EventType,_ p:CGPoint) {
            let e=NSEvent.mouseEvent(with:type,location:p,modifierFlags:[],timestamp:ProcessInfo.processInfo.systemUptime,windowNumber:panel.windowNumber,
                                     context:nil,eventNumber:1,clickCount:1,pressure:type == .leftMouseUp ? 0:1)!
            panel.sendEvent(e)
        }
        func tap(_ x:CGFloat,_ y:CGFloat){
            let p=CGPoint(x:x,y:panel.contentView!.frame.height-y)
            send(.leftMouseDown,p);send(.leftMouseUp,p);wait()
        }
        for i in 1...6 {
            for part in ["front","back"] {check(LivingLayers.image(Int32(i),part)?.width==512,"512 \(i) \(part)")}
        }
        for (w,h) in [(862,541),(762,500),(380,620)] {
            book.tab = .company
            mount(CGFloat(w),CGFloat(h))
            try shot("Company\(w)")
            check(panel.contentView?.bounds.size==CGSize(width:w,height:h),"true \(w) size")
            guard let desk=stage(panel.contentView!) else {check(false,"missing stage");return}
            print("Room",desk.bounds,desk.group.actors.map {($0.visible,$0.anchor.x,$0.anchor.y)})
            check(desk.group.actors.filter{$0.visible != 0}.count==2,"two pets")
            check(desk.group.objects.filter{$0.visible != 0}.count==2,"two props")
            book.tab = .decor
            wait()
            if let bed=desk.group.objects.first {
                let p=desk.convert(desk.place(bed.anchor),to:nil)
                send(.leftMouseDown,CGPoint(x:p.x,y:p.y+6));wait(0.03)
                send(.leftMouseDragged,CGPoint(x:p.x+37,y:p.y+10));wait(0.05)
                send(.leftMouseUp,CGPoint(x:p.x+37,y:p.y+10));wait(0.1)
                check(book.layout.objects[0].x>0.21,"dragged furniture to new seat")
            }
            try shot("Decor\(w)")
            book.tab = .tricks
            try shot("Tricks\(w)")
            book.layout.cursor=CursorFinish(trail:.paws,click:.hearts)
            book.tab = .cursor
            wait(0.12)
            for step in 0...9 {
                let p=desk.convert(CGPoint(x:desk.bounds.width*(0.15+Double(step)*0.069),
                                           y:desk.bounds.height*(0.59+sin(Double(step)*0.56)*0.19)),to:nil)
                send(.mouseMoved,p)
                wait(0.012)
            }
            let q=desk.convert(CGPoint(x:desk.bounds.width*0.76,y:desk.bounds.height*0.47),to:nil)
            send(.leftMouseDown,q);send(.leftMouseUp,q)
            try shot("Cursor\(w)")
            check(desk.stage.animatingInk || NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,"trail")
            book.layout = .preview()
            if w==862 {
                book.tab = .company;wait()
                tap(35,81)
                check(!book.roomOpen,"back to Studio")
                try shot("Studio")
                book.roomOpen=true;wait()
                book.add("Mochi",prefs:prefs)
                try shot("Friends")
                if let current=stage(panel.contentView!) {
                    print("After returning",current.bounds, current.group.wanted, current.group.cast.map {$0?.key ?? 0},current.group.actors.map {$0.visible},live.visible,prefs.suspension)
                }
                check(stage(panel.contentView!)?.group.actors.filter{$0.visible != 0}.count==3,"three actors")
                book.layout = .preview()
            }
            live.visible=false;wait(0.05);panel.contentView=nil;live.visible=true
        }
        print("Passed",checks,"native Living Desktop checks")
    }
}
