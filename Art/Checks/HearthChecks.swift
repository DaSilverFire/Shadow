import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// A private preferences suite, an invisible AppKit panel and offscreen Metal images.
/// Synthetic events are directed only to our own host, with no display recording.
@main @MainActor enum HearthChecks {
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
        let suite="local.shadow.hearth."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        let folder=Bundle.main.resourceURL!.appendingPathComponent("Cats")
        let supply=PetSupply(bundled:folder,root:root.appendingPathComponent("Guests"))
        let prefs=Preferences(store:store,library:PetLibrary(root),supply:supply)
        let cat=CatModel(url:supply.file("Shadow")!)!
        let album=CatAlbum(cat)
        try checks(prefs,cat,store)
        prefs.cat="Shadow"
        prefs.page = .studio
        prefs.onChange = { [weak prefs,weak album] in
            guard let prefs,let album else { return }
            if album.model.name == prefs.base {
                album.use(album.model.wearing(prefs.profile.finish))
            } else if let url = supply.file(prefs.base), let model=CatModel(url:url) {
                album.use(model.wearing(prefs.profile.finish))
            }
        }
        prefs.onChange?()
        for (name,width,height,dark) in [("Window",862,541,true),("Small",762,500,false),
                                          ("Panel",380,620,true),("Short",380,460,false)] {
            try exercise(prefs,album,dest,name,CGSize(width:width,height:height),dark)
        }
        print("Studio routing, card export view, selections and isolated settings passed")
    }

    static func checks(_ prefs:Preferences,_ cat:CatModel,_ store:UserDefaults) throws {
        let s=prefs.studio
        let time=Date()
        var celebrations:[Int32]=[]
        s.celebrate = {celebrations.append($0)}
        precondition(s.minutes==25 && s.rotation==0 && !s.occasional && s.favorite==2)
        s.minutes=5; s.favorite=8
        s.start(.focus,at:time)
        precondition(s.session?.label(time)=="5:00")
        s.toggle(at:time.addingTimeInterval(100))
        precondition(s.session?.paused==true && s.session?.seconds(time.addingTimeInterval(700))==200)
        s.toggle(at:time.addingTimeInterval(800))
        s.update(at:time.addingTimeInterval(999))
        precondition(celebrations.isEmpty)
        s.update(at:time.addingTimeInterval(1000))
        s.update(at:time.addingTimeInterval(1001))
        precondition(celebrations==[8] && s.session?.done==true)
        s.start(.rest,at:time)
        s.update(at:time.addingTimeInterval(299))
        precondition(s.session?.seconds(time.addingTimeInterval(299))==1)
        s.update(at:time.addingTimeInterval(301))
        precondition(celebrations==[8,8])
        s.stop();s.celebrate=nil;s.favorite=2;s.minutes=25
        let typing=TypingSpace()
        var input=SCInput()
        input.now=14
        let display=SCDisplay(left:0,top:0,width:1024,height:768)
        for number:UInt32 in [108,108,109] {
            _=typing.step(input,count:number,root:SCPoint(),size:70,screen:display,ceiling:768,textCursor:false)
            input.now+=0.125
        }
        precondition(typing.recentlyTyped(14.41) && !typing.recentlyTyped(17))
        for delay in [1.0,2,5,10,15,30,60] {
            var d=DeskTricks()
            let calm=min(4.2,delay*0.65)
            func ask(_ now:Double,_ idle:Double,_ permitted:Bool,_ busy:Bool)->Int32? {
                d.decide(now:now,idle:idle,pet:"Shadow",automatic:true,pose:1,stand:delay,
                         permitted:permitted,input:busy)
            }
            precondition(ask(10,calm,false,false)==nil)
            precondition(ask(11,calm,true,true)==nil)
            precondition(ask(12,calm,true,false)==1)
            d.started(1,now:12)
            precondition(ask(13,calm,true,false)==nil)
            d.picked=(5,"Shadow",20)
            precondition(ask(14,0,true,false)==nil)
            precondition(ask(15,0.3,true,false)==5 && ask(16,0.4,true,false)==5)
            d.started(5,now:16)
            precondition(d.picked==nil)
            d.picked=(2,"Biscuit",20)
            precondition(ask(17,0.3,true,false)==nil && d.picked==nil)
        }
        prefs.favoritePets=["Shadow","Biscuit","not-installed"]
        precondition(prefs.visitingPets.count==2 && prefs.visitNext() && prefs.cat=="Biscuit")
        prefs.customizing=true
        precondition(!prefs.visitNext())
        prefs.customizing=false
        let windowDraft = UUID(), panelDraft = UUID()
        s.beginPhoto(windowDraft)
        s.beginPhoto(panelDraft)
        s.endPhoto(panelDraft)
        precondition(s.composingPhoto && !prefs.visitNext() && prefs.cat=="Biscuit")
        s.endPhoto(windowDraft)
        precondition(prefs.visitNext() && prefs.cat=="Shadow")
        prefs.favoritePets=[]
        let start=prefs.profile
        let initial=SavedLook(pet:"Shadow",base:"Shadow",name:"Bare",finish:start.finish,accent:start.accent)
        for outfit in HearthOutfit.all {
            let look=outfit.look(for:prefs)
            precondition(prefs.wearLook(look,model:cat))
            precondition(prefs.profile.nickname==start.nickname && prefs.profile.motion==start.motion)
            precondition(prefs.profile.finish.validSet(for:.cat) && prefs.profile.finish.memeKey==nil)
        }
        precondition(prefs.wearLook(initial,model:cat))
        for i in 1...StudioLife.limit { precondition(s.save("Look \(i)",for:prefs)) }
        precondition(!s.save("Extra",for:prefs))
        let value=s.saved.first!
        s.remove(value);s.undo()
        precondition(StudioLife(store:store).saved==s.saved)
        let bytes=Data([0,1,2])
        let valid=try JSONEncoder().encode(value)
        store.set([valid,bytes],forKey:"studio.looks.v1")
        let future=StudioLife(store:store)
        precondition(future.saved==[value])
        future.remove(value)
        precondition(store.array(forKey:"studio.looks.v1") as? [Data]==[bytes])
        s.forget("Shadow")
        var style=DotStyle()
        style.diameter=16
        for ink in DeskInk.all {
            let candidate=ink.apply(style)
            precondition(candidate.diameter==16 && candidate.details.shape==ink.shape && ink.shape.image(candidate,pixels:64) != nil)
        }
        precondition(CatModel.hearth.count==19 && Set(CatModel.hearth.values.map(\.family)).count==14)
        print("Clock boundaries, input gates, 7 delays, visits, 12 outfits, undo, archive, six ink styles passed")
    }

    static func portrait(_ page: Playground, size: CGSize) -> AnyView {
        guard let style=page.portrait else {return AnyView(Color.clear)}
        let pet=page.album.model
        var pose=SCPortrait()
        if let cue=page.command, cue.trick>0 {
            sc_model_trick(pet.motionHandle,cue.trick,sc_trick_peak(cue.trick),cue.side,0.08,-0.16,style.size,&pose)
        } else { pose=pet.portrait(.idle,phase:0.18,yaw:-0.16,size:style.size) }
        let renderer=CatRenderer.shared!
        let canvas=renderer.canvas(wide:Int(2*size.width),high:Int(2*size.height))!
        let root=CGPoint(x:style.paws.x*2*size.width,y:style.paws.y*2*size.height)
        precondition(renderer.draw(pet,pose,on:canvas,root:root,pixels:2,outline:false))
        return AnyView(Image(decorative:CatRenderer.image(canvas)!,scale:2))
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
        prefs.page = .studio
        let art=AppPages(place:panel ? .panel:.window,album:album,sounds:Soundboard(),prefs:prefs,
                         activity:activity,transport:Transport())
            .frame(width:size.width,height:size.height)
            .environment(\.colorScheme,dark ? .dark:.light)
            .environment(\.stillCat,{ page in
                AnyView(GeometryReader { g in portrait(page,size:g.size) })
            })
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
        let width=panel ? 356:max(362,size.width*0.48)
        let left=panel ? 12:size.width-width-18
        let top=panel ? min(183,max(88,size.height-415))+57 : 62
        let y=top+(panel ? 31:37)
        let pad=panel ? 14.0:20.0
        func select(_ slot:Int) {click(left+pad+(width-2*pad)*(Double(slot)+0.5)/4,y)}
        try save("tricks")
        click(left+width*0.26,y+(panel ? 51:118))
        try save("trick")
        select(1)
        try save("looks")
        click(panel ? size.width-72:left/2,panel ? top-32:size.height-46)
        try save("photo")
        precondition(prefs.studio.composingPhoto)
        click(panel ? 33:119,27)
        try save("returned")
        precondition(!prefs.studio.composingPhoto)
        select(2)
        try save("focus")
        select(3)
        try save("desk")
    }
}
