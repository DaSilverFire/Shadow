// Offscreen AppKit and Metal integration check. Run from an isolated check
// bundle with its own identifier, LSBackgroundOnly=true, the starter
// collection and the 12 Living images. Supply
// one output directory. No Desktop instance, live input, active panel or
// screenshot API is used. Only this fixture's own layer contents are read.
import AppKit
import IOSurface
import ShadowCore
@testable import ShadowMac

@main @MainActor enum LivingOverlayChecks {
    static var checks=0
    static var samples=0
    static var frames=0
    static let displays=[
        Display(frame:CGRect(x:0,y:0,width:640,height:360)),
        Display(frame:CGRect(x:-640,y:-64,width:640,height:360))]
    static func verify(_ value:Bool,_ message:String,line:UInt=#line) {
        checks+=1
        if !value {print("FAIL",line,message);exit(1)}
    }
    static func target(_ panel:CompanionPanel,_ display:Display) {
        verify(panel.frame==display.frame && panel.surface.bounds.size==display.frame.size,"display geometry")
        verify(!panel.isVisible && !panel.isKeyWindow && !panel.isMainWindow,"never shown")
        verify(!panel.canBecomeKey && !panel.canBecomeMain && panel.ignoresMouseEvents,"cannot intercept")
        verify(panel.styleMask.contains(.nonactivatingPanel) && !panel.isOpaque && !panel.hasShadow,"panel flags")
        verify(panel.surface.hitTest(CGPoint(x:120,y:80))==nil,"pass through contents")
        verify(!NSApp.isActive,"fixture inactive");verify(NSApp.activationPolicy() == .prohibited,"activation prohibited \(NSApp.activationPolicy().rawValue)")
    }
    static func context(_ size:CGSize,scale:Int=1)->CGContext {
        let c=CGContext(data:nil,width:Int(size.width)*scale,height:Int(size.height)*scale,
                        bitsPerComponent:8,bytesPerRow:0,space:CGColorSpace(name:CGColorSpace.sRGB)!,
                        bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.scaleBy(x:CGFloat(scale),y:CGFloat(scale))
        return c
    }
    static func pixelCount(_ image:CGImage,center:CGPoint,radius:Int,limit:UInt8=8)->Int {
        let raw=image.dataProvider!.data!
        let bytes=CFDataGetBytePtr(raw)!
        let x=Int(center.x), y=image.height-Int(center.y)
        var result=0
        for j in y-radius...y+radius where (0..<image.height).contains(j) {
            for i in x-radius...x+radius where (0..<image.width).contains(i) {
                if bytes[j*image.bytesPerRow+4*i+3]>limit {result+=1}
            }
        }
        return result
    }
    // Render the actual asynchronous IOSurface content, preserving each
    // CALayer's placement, layer order and opacity. CALayer.render alone
    // omits IOSurface pages on some Macs.
    static func surfaceImage(_ surface:IOSurface)->CGImage {
        surface.lock(options:.readOnly,seed:nil)
        defer {surface.unlock(options:.readOnly,seed:nil)}
        let bytes=Data(bytes:surface.baseAddress,count:surface.bytesPerRow*surface.height)
        let source=CGDataProvider(data:bytes as CFData)!
        let fmt=CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue
        return CGImage(width:surface.width,height:surface.height,bitsPerComponent:8,bitsPerPixel:32,
            bytesPerRow:surface.bytesPerRow,space:CGColorSpace(name:CGColorSpace.sRGB)!,
            bitmapInfo:CGBitmapInfo(rawValue:fmt),provider:source,decode:nil,shouldInterpolate:true,intent:.defaultIntent)!
    }
    static func capture(_ stage: StageView, only:((NSView)->Bool)={_ in true})->CGImage {
        let c=context(stage.bounds.size)
        for view in stage.subviews where !view.isHidden && only(view) {
            c.saveGState()
            c.translateBy(x:view.frame.minX,y:view.frame.minY)
            if let pet=view as? CatView {
                for page in pet.layer?.sublayers ?? [] where !page.isHidden {
                    guard let surface=page.contents as? IOSurface else {continue}
                    if let mask=page.mask {
                        c.clip(to:mask.frame.offsetBy(dx:page.frame.minX,dy:page.frame.minY))
                    }
                    c.setAlpha(CGFloat(page.opacity))
                    c.draw(surfaceImage(surface),in:page.frame)
                }
            } else {view.layer?.render(in:c)}
            c.restoreGState()
        }
        return c.makeImage()!
    }
    static func ink(_ stage:StageView)->[CAShapeLayer] {
        let overlay=stage.subviews.compactMap{$0 as? LivingInk}.first
        return (overlay?.layer?.sublayers ?? []).compactMap {$0 as? CAShapeLayer}.filter{!$0.isHidden}
    }
    static func wait() {
        RunLoop.main.run(until:Date(timeIntervalSinceNow:0.072))
    }
    static func sheet(_ photos:[CGImage],name:String,columns:Int,cell:CGSize,out:URL)throws {
        let rows=(photos.count+columns-1)/columns
        let w=Int(cell.width),h=Int(cell.height)
        let c=context(CGSize(width:columns*w,height:rows*h))
        c.interpolationQuality = .high
        for (i,photo) in photos.enumerated() {
            let box=CGRect(x:(i%columns)*w,y:(rows-1-i/columns)*h,width:w,height:h)
            c.setFillColor((i/columns+i%columns)%2==0 ? CGColor(srgbRed:0.133,green:0.11,blue:0.18,alpha:1) :
                CGColor(srgbRed:0.185,green:0.175,blue:0.26,alpha:1))
            c.fill(box)
            c.draw(photo,in:box)
        }
        try PhotoLens.png(c.makeImage()!)!.write(to:out.appendingPathComponent(name+".png"))
    }
    static func effects(_ panels:[CompanionPanel],_ out:URL)throws {
        var photos=[CGImage](),late=[CGImage]()
        var now=0.0
        for (row,trail) in TrailKind.allCases.enumerated() {
            for (column,click) in ClickKind.allCases.enumerated() {
                for index in [0,1] {
                    let stage=panels[index].surface,display=displays[index]
                    stage.clear()
                    now+=2.0
                    let origin=SCPoint(x:display.frame.minX+370,y:-display.frame.minY-161)
                    let style=CursorFinish(trail:trail,click:click,tint:0xffb750,intensity:1)
                    func frame(_ dt:Double,_ point:SCPoint,_ press:Bool=false,reduced:Bool=false) {
                        samples+=1
                        let at=display.local(point)
                        stage.showDot(at:at,held:press ? 1:0,now:now+dt)
                        stage.decorate(nil,style:style,point:at,click:press,now:now+dt,reduced:reduced,place:display.local)
                    }
                    let center=display.local(origin)
                    verify(center==CGPoint(x:370,y:161),"world → local")
                    for i in 0...14 {
                        let dx=Double(i-14)*8
                        let q=SCPoint(x:origin.x+dx,y:origin.y+13*sin(dx*0.065))
                        frame(Double(i)/160,q,i==14)
                    }
                    frame(0.113,origin)
                    let layers=ink(stage)
                    let glyphs=click == .off ? 0:click == .ripple ? 1:click == .paw ? 2:6
                    verify(stage.animatingInk==style.active,"active flag for \(trail)/\(click)")
                    verify(layers.count>=glyphs && layers.count<=56,"pool bounds")
                    verify((layers.count>glyphs)==(trail != .off),"trail present")
                    let edge=stage.subviews.compactMap{$0 as? PointerDot}.first!
                    verify(edge.isShowing && edge.layer?.sublayers?.first?.position==center,"pointer hotspot")
                    let points=layers.suffix(glyphs).map(\.position)
                    if click == .paw {
                        verify(points[0]==center,"paw ripple centered")
                        verify(points[1].y>=center.y+14 && points[1].x>center.x,"raised paw unobscured")
                    } else if glyphs>0 {
                        let cx=points.reduce(0.0){$0+$1.x}/Double(glyphs)
                        let cy=points.reduce(0.0){$0+$1.y}/Double(glyphs)
                        verify(abs(cx-center.x)<0.01 && abs(cy-center.y)<1,"burst origin")
                    }
                    let picture=capture(stage,only:{$0 is LivingInk})
                    let burst=pixelCount(picture,center:center,radius:29)
                    let tail=pixelCount(picture,center:CGPoint(x:center.x-76,y:center.y),radius:32)
                    verify((tail>0)==(trail != .off),"trail pixel placement \(trail)/\(click) on \(index)")
                    if click != .off {verify(burst>9,"click pixels")}
                    if !style.active {verify(burst==0,"disabled means empty")}
                    if index==1 {
                        let region=CGRect(x:center.x-144,y:stage.bounds.height-center.y-44,width:194,height:88)
                        photos.append(capture(stage,only:{$0 is LivingInk || $0 is PointerDot}).cropping(to:region)!)
                    }
                    frame(0.31,origin)
                    let later=ink(stage)
                    if click != .off {
                        verify(later.count>=glyphs,"click still visible")
                        let before=layers.suffix(glyphs)
                        verify(later.suffix(glyphs).allSatisfy{$0.opacity<0.88},"click fades")
                        if click == .paw {
                            let stamp=later.last!.position
                            let until=capture(stage,only:{$0 is LivingInk})
                            verify(stamp.y>center.y+23 && pixelCount(until,center:stamp,radius:10)>72,"visible paw over stationary dot")
                        }
                        if glyphs==6 && before.count==6 {
                            let grew=zip(points,later.suffix(glyphs)).contains {
                                hypot($1.position.x-center.x,$1.position.y-center.y)>hypot($0.x-center.x,$0.y-center.y)+4
                            }
                            verify(grew,"burst spreads")
                        }
                    }
                    if index==1 {
                        let region=CGRect(x:center.x-144,y:stage.bounds.height-center.y-44,width:194,height:88)
                        late.append(capture(stage,only:{$0 is LivingInk || $0 is PointerDot}).cropping(to:region)!)
                    }
                    frame(0.66,origin)
                    verify(!stage.animatingInk && ink(stage).isEmpty,"fully expired")
                    frame(0.71,SCPoint(x:origin.x-55,y:origin.y-5),true)
                    frame(0.72,origin,true,reduced:true)
                    verify(!stage.animatingInk && ink(stage).isEmpty,"reduce motion suppresses pointer art")
                    stage.clear()
                    verify(stage.isEmpty && !edge.isShowing,"clear")
                    target(panels[index],display)
                    if index==1 {print("Effects",row,column,trail.rawValue,click.rawValue,burst,tail)}
                }
            }
        }
        try sheet(late,name:"ClickDecay",columns:5,cell:CGSize(width:260,height:118),out:out)
        try sheet(photos,name:"CursorMatrix",columns:5,cell:CGSize(width:260,height:118),out:out)
    }
    static func main()throws {
        setbuf(stdout,nil)
        precondition(CommandLine.arguments.count>=2,"LivingOverlay OUTPUT")
        let out=URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
        try FileManager.default.createDirectory(at:out,withIntermediateDirectories:true)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let panels=displays.map{CompanionPanel(on:$0)}
        defer {for p in panels {p.surface.rest();p.close()}}
        for i in displays.indices {target(panels[i],displays[i])}
        if !CommandLine.arguments.contains("--scenes") {try effects(panels,out)}
        try scenes(panels,out)
        print("PASS",checks,"checks",samples,"pointer samples",frames,"scene frames")
    }
}

@MainActor extension LivingOverlayChecks {
    static func artwork(_ stage:StageView)->[CALayer] {
        stage.subviews.filter{!$0.isHidden}.flatMap{$0.layer?.sublayers ?? []}.filter {
            !$0.isHidden && $0.contents != nil && $0.anchorPoint==CGPoint(x:0.5,y:0.25)
        }
    }
    static func sceneViews(_ panel: CompanionPanel)->[CatView] {
        panel.surface.subviews.compactMap{$0 as? CatView}.filter{!$0.isEmpty}
    }
    static func scenes(_ panels:[CompanionPanel],_ out:URL)throws {
        let suite="local.shadowcat.living.overlaycheck."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer {store.removePersistentDomain(forName:suite)}
        let supply=PetSupply(bundled:Bundle.main.resourceURL!.appendingPathComponent("Cats"),
                             root:out.appendingPathComponent("Local"))
        let prefs=Preferences(store:store,library:PetLibrary(out.appendingPathComponent("Custom")),supply:supply)
        prefs.sound=false
        let model=CatModel(url:supply.file("Shadow")!)!
        let group=LivingScene(seed:716)
        prefs.living.add("Biscuit",prefs:prefs)
        prefs.living.add("Latte",prefs:prefs)
        group.prepare(prefs,main:model)
        verify(group.cast.allSatisfy{$0 != nil},"three actors")
        var layout=prefs.living.layout
        layout.windows=true; layout.surprises=false; layout.pointerGames=false
        var player=SCOutput()
        // A zero age would synthesize three paw rings at the display seam.
        player.rings.0.age = -1; player.rings.1.age = -1; player.rings.2.age = -1
        var options=sc_defaults()
        options.size=102
        player.anchor=SCPoint(x:318,y:-130)
        player.hotspot=SCPoint(x:311,y:-190)
        player.opacity=1;player.tile=102;player.marker=1
        player.nextTick=0.03;player.clip=0
        var plan=ScreenPlan()
        var now=0.0
        var windows=[SCRoamSurface]()
        var picture=SCPortrait()
        var gallery=[CGImage]()
        var masks=[CGImage]()
        func animate(_ n:Int=1) {
            let ids=Desktop.safeDesks(plan,count:displays.count)
            for _ in 0..<n {
                frames+=1;now+=1.0/60
                group.advance(now:now,options:options,layout:layout,pointer:player.hotspot,
                              held:0,press:0,screens:ids.map{displays[$0].open},displayIDs:ids,
                              windows:windows,primary:player,yaw:0.31)
            }
        }
        func show(_ primary:Int=0) {
            var output=player
            sc_model_portrait(model.handle,0,0.15,0.31,options.size,&picture)
            group.replaceIfNeeded(&output,&picture)
            verify(output.hotspot.x==player.hotspot.x && output.hotspot.y==player.hotspot.y,"hotspot stable")
            let ids=Desktop.safeDesks(plan,count:displays.count)
            for i in displays.indices {
                let stage=panels[i].surface,d=displays[i]
                guard ids.contains(i) else {
                    panels[i].hideCat()
                    verify(stage.isEmpty && artwork(stage).isEmpty && sceneViews(panels[i]).isEmpty,"masked panel empty")
                    continue
                }
                if primary==i {
                    stage.show(model,picture,output,dotted:true,speaks:false,now:now,cushion:group.cushion(0),place:d.local)
                    verify(stage.root == d.local(output.anchor),"primary at output root")
                } else {stage.clearPrimary()}
                stage.decorate(group,style:CursorFinish(),point:d.local(output.hotspot),click:false,
                               now:now,reduced:false,place:d.local)
            }
            wait()
            for i in displays.indices {target(panels[i],displays[i])}
        }
        func inspect(_ i:Int,_ actors:[Int]) {
            let stage=panels[i].surface
            let refs=sceneViews(panels[i])
            let end=Date(timeIntervalSinceNow:3)
            while sceneViews(panels[i]).count<actors.count && Date()<end {wait()}
            let shown = sceneViews(panels[i])
            verify(shown.count==actors.count,"actor count \(i) \(refs.count)→\(shown.count) expected \(actors.count)")
            var roots=[CGPoint]()
            for pet in shown {
                let layer=pet.layer!.sublayers!.first!
                verify(layer.contents is IOSurface,"real Metal IOSurface")
                let at=layer.position
                let surface=surfaceImage(layer.contents as! IOSurface)
                let count=pixelCount(surface,center:CGPoint(x:surface.width/2,y:surface.height/2),radius:surface.width)
                verify(count>190 && count<surface.width*surface.height*3/4,"pet cutout")
                roots.append(at)
            }
            let image=capture(stage,only:{$0 is CatView})
            for index in actors {
                let point=index==0 && !group.driven ? player.anchor:group.actors[index].anchor
                let size=index==0 ? options.size:group.actors[index].size
                let local=displays[i].local(point)
                let body=CGPoint(x:local.x,y:local.y+0.33*size)
                verify(pixelCount(image,center:body,radius:27)>120,"actor \(index) rendered at \(body), roots \(roots)")
            }
        }
        func checkProps(_ screen:Int,_ count:Int) {
            let stage=panels[screen].surface,d=displays[screen]
            let art=artwork(stage)
            verify(art.count==2*count,"\(count) complete front/back sets, found \(art.count)")
            let image=capture(stage,only:{!($0 is CatView)})
            for p in group.objects where p.visible != 0 && d.frame.contains(CGPoint(x:p.anchor.x,y:-p.anchor.y)) {
                let at=d.local(p.anchor)
                let layers=art.filter {hypot($0.position.x-at.x,$0.position.y-at.y)<0.01}
                verify(layers.count==2,"both planes at object reference")
                for layer in layers {
                    verify(abs(layer.bounds.height-p.size*1.2)<0.1 && layer.opacity>0.9,"prop scale and alpha")
                }
                let hp=CGPoint(x:at.x,y:at.y+0.15*p.size)
                verify(pixelCount(image,center:hp,radius:40)>90,"rendered furniture visible")
            }
        }
        let actorKeys=group.cast.map{$0?.key}
        layout.objects=RoomItem.allCases.enumerated().map {index,kind in
            PlacedItem(kind:kind,screen:1,x:[0.19,0.50,0.81][index%3],y:index<3 ? 0.39:0.84)
        }
        animate(24);show()
        inspect(0,[0,1,2]);inspect(1,[])
        checkProps(1,6)
        gallery += [capture(panels[1].surface),capture(panels[0].surface)]
        print("Three Metal actors and six two-plane items visible, with no duplicate primary on other panel")
        for kind in RoomItem.allCases {
            for plane in ["back","front"] {
                let art=LivingLayers.image(kind.rawValue,plane)!
                let c=context(CGSize(width:120,height:120))
                c.draw(art,in:CGRect(x:0,y:0,width:120,height:120))
                let image=c.makeImage()!
                let n=pixelCount(image,center:CGPoint(x:60,y:60),radius:61)
                verify(n>10 && n<10200,"cutout \(kind) \(plane), visible pixels \(n)")
                verify(pixelCount(image,center:CGPoint(x:4,y:4),radius:4)==0,"transparent corner")
                masks.append(image)
            }
        }
        try sheet(masks,name:"Masks",columns:4,cell:CGSize(width:173,height:173),out:out)
        plan.movies.blocked=[1]
        animate(3);show()
        verify(group.objects.allSatisfy{$0.visible==0},"movie suppresses furniture")
        verify(!group.visible(on:displays[1].frame),"no pet crosses video mask")
        verify(group.cast.map{$0?.key}==actorKeys,"no lost members during masking")
        plan.movies.blocked=[];plan.occupied=[0]
        player.anchor=SCPoint(x:-319,y:-62);player.hotspot=SCPoint(x:-310,y:-121)
        animate(32);show(1)
        inspect(1,[0,1,2]);checkProps(1,6)
        gallery += [capture(panels[1].surface),capture(panels[0].surface)]
        plan.occupied=[];plan.movies.blocked=[0,1]
        animate();show()
        verify(!group.wanted && panels.allSatisfy{$0.surface.isEmpty},"no safe monitors")
        group.prepare(prefs,main:model)
        plan.movies.blocked=[]
        let other=ProcessInfo.processInfo.processIdentifier+2
        func ledge(_ x:Double,_ y:Double,_ id:UInt)->[SCRoamSurface] {
            let rect=CGRect(x:x,y:y,width:318,height:168)
            return Desktop.perches([.init(id:id,owner:other,layer:0,frame:rect)],ceiling:360)
        }
        windows=ledge(-518,246,133)
        layout.objects=[PlacedItem(kind:.bed,screen:1,x:0.52,y:0.53,ledge:true)]
        animate(22);show(1);checkProps(1,1)
        let before=group.objects[0]
        verify(before.ledge==133 && before.anchor.y == -114,"window perch at negative origin")
        windows=ledge(-484,260,133)
        animate();show(1);checkProps(1,1)
        verify(abs(group.objects[0].anchor.x-before.anchor.x-34)<0.01 &&
               abs(group.objects[0].anchor.y-before.anchor.y-14)<0.01,"window motion")
        windows=[]
        animate()
        verify(group.objects[0].falling != 0,"drop on window close")
        animate(125)
        windows=ledge(-518,246,149)
        animate(18);show(1)
        verify(group.objects[0].ledge==149,"new ledge attaches after fall")
        print("Display exclusions and moving/replaced windows passed")
        group.reset()
        layout.objects=[PlacedItem(kind:.box,screen:1,x:0.30,y:0.84)]
        windows=[]
        animate(24)
        group.ask(SCLiveBoxNap,slot:1,prop:layout.objects[0].key)
        var awake=false
        for _ in 0..<240 {
            animate()
            if group.actors[1].event==SCLiveBoxNap.rawValue && group.actors[1].eventPhase>0.31 {
                awake=true;break
            }
        }
        verify(awake && group.objects[0].actor==1,"roommate enters cardboard box")
        show(1)
        let stage=panels[1].surface
        let art=artwork(stage)
        checkProps(1,1)
        verify(art[0].superlayer !== art[1].superlayer,"front lip above occupant")
        gallery.append(capture(stage))
        group.reset();layout.objects=[]
        animate(24)
        group.ask(SCLiveZoomies,slot:1)
        var reached=false
        for _ in 0..<420 {
            animate()
            if group.actors[1].anchor.x>98 {reached=true;break}
        }
        verify(reached,"roommate crossed from negative origin")
        show(1);inspect(0,[1])
        gallery += [capture(panels[0].surface)]
        print("Real roommate cutout crossed the screen edge")
        try sheet(gallery,name:"Rooms",columns:2,cell:CGSize(width:640,height:360),out:out)
        var contact=[CGImage]()
        player.anchor=SCPoint(x:-192,y:-137)
        player.hotspot=SCPoint(x:-194,y:-189)
        for item in [RoomItem.box,.bed,.tunnel,.post,.bowl,.toys] {
            group.reset()
            layout.objects=[PlacedItem(kind:item,screen:1,x:0.31,y:0.69)]
            animate(21)
            group.ask(item.move,slot:1,prop:layout.objects[0].key)
            for phase in [0.04,0.18,0.36,0.53,0.77,0.94] {
                var matched=false
                for _ in 0..<250 {
                    animate()
                    let actor=group.actors[1]
                    if actor.event==item.move.rawValue && actor.eventPhase>=phase {
                        matched=true
                        break
                    }
                }
                verify(matched,"\(item) action reaches phase \(phase)")
                show(1)
                let step=group.objects[0]
                verify(step.actor==1 && step.visible != 0,"item retains actor during interaction")
                let center=displays[1].local(step.anchor)
                let area=CGRect(x:center.x-124,y:stage.bounds.height-center.y-116,width:248,height:156)
                let composite=capture(stage).cropping(to:area)!
                let front=capture(stage,only:{!($0 is CatView)}).cropping(to:area)!
                let below=pixelCount(composite,center:CGPoint(x:124,y:19),radius:10)
                let background=pixelCount(front,center:CGPoint(x:124,y:19),radius:10)
                let pages=sceneViews(panels[1]).compactMap{$0.layer?.sublayers?.first}
                let masks=pages.filter{$0.mask != nil}
                if item == .box || item == .bed {
                    verify(masks.count==1,"only occupant masked")
                    let sill=masks[0].frame.minY+masks[0].mask!.frame.minY
                    verify(abs(sill-center.y)<0.06*step.size,"correct furniture baseline")
                    verify(abs(below-background)<5,"paws hidden under front edge")
                } else {verify(masks.isEmpty,"prior mask removed")}
                print("Contact",item,"phase",phase,"delta below baseline",below-background)
                contact.append(composite)
            }
        }
        try sheet(contact,name:"Contact",columns:6,cell:CGSize(width:248,height:156),out:out)
        group.reset()
        player.anchor=SCPoint(x:-313,y:-102)
        layout.objects=[PlacedItem(kind:.box,screen:1,x:0.53,y:0.69)]
        animate(24)
        group.ask(SCLiveBoxNap,slot:0,prop:layout.objects[0].key)
        for _ in 0..<320 {
            animate()
            if group.actors[0].eventPhase>0.35 { break }
        }
        show(1)
        verify(group.driven && group.cushion(0)>12,"primary uses cushion")
        verify(sceneViews(panels[1]).filter{$0.layer?.sublayers?.first?.mask != nil}.count==1,"one primary mask")
        try PhotoLens.png(capture(stage))!.write(to:out.appendingPathComponent("Primary.png"))
        for index in panels.indices {
            let panel=panels[index],stage=panel.surface
            stage.clear()
            verify(stage.isEmpty && ink(stage).isEmpty && sceneViews(panel).isEmpty,"all surfaces clear")
            stage.rest()
            wait()
            verify(stage.subviews.filter{$0 is CatView}.count==1 && !stage.subviews.contains{$0 is LivingInk},"released extra views")
            verify(stage.isEmpty && artwork(stage).isEmpty,"no late draw after rest")
            target(panel,displays[index])
        }
        group.release()
    }
}
