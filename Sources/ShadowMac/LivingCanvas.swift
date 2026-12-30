import AppKit
import SwiftUI
import ShadowCore

struct LivingCue {
    let move:SCLivingEvent
    let actor:Int
    let item:UInt
    let id=UUID()
}

struct LivingCanvas:NSViewRepresentable {
    @ObservedObject var prefs:Preferences
    @ObservedObject var album:CatAlbum
    @ObservedObject var book:LivingBook
    var running:Bool
    var editing:Bool
    var effects:Bool
    var cue:LivingCue?
    @Binding var selection:UUID?
    @Binding var shelf:Bool
    func makeNSView(context:Context)->DeskPractice {DeskPractice(frame:.zero)}
    func updateNSView(_ view:DeskPractice,context:Context) {
        view.setup(self)
    }
    static func dismantleNSView(_ view:DeskPractice,coordinator:()) {view.end()}
}

/// A real window top in miniature. Its space is y-down like the engine.
/// Mouse events belong to this view alone. No tracking outside the room.
final class DeskPractice:NSView {
    let stage=StageView(frame:.zero)
    let group=LivingScene()
    private let engine=sc_create(74613)!
    private lazy var pulse=Pulse { [weak self] in self?.tick() }
    private var info:LivingCanvas?
    private var cueID:UUID?
    private var pending:LivingCue?
    private var portrait=SCPortrait()
    private var current:CatModel?
    private var pointer:SCPoint?
    private var held=false, pressed=false, inside=false
    private var drag:UUID?
    private var temporary:PlacedItem?
    private var offset=NSPoint.zero
    private var railDrag=false
    private var track:NSTrackingArea?
    private var cursorTime:Double?
    private var moving=false
    private let focus=CAShapeLayer()
    private let pane=CALayer()
    private let paper=CALayer()
    private let lines=[CALayer(),CALayer(),CALayer()]
    private let rail=CALayer()
    private let aim=CAShapeLayer()
    private var targeting=false
    private var ledge=CGPoint(x:0.67,y:0.424)
    private var railID:UInt=1024
    private var history=CGSize.zero
    private var scale:Double {min(133,min(bounds.height*0.337,bounds.width*0.284))}
    private var shelfFrame:CGRect {
        let w=min(184,bounds.width*0.48)
        return CGRect(x: max(6,min(bounds.width-w-6,bounds.width*ledge.x-w/2)),
            y: max(10,min(bounds.height-1.24*scale-28,bounds.height*(1-ledge.y)-28)),width:w,height:28)
    }
    private var shelfActive:Bool {
        guard let info else {return false}
        return info.shelf && info.book.layout.windows
    }
    override init(frame:NSRect) {
        super.init(frame:frame)
        wantsLayer=true;clipsToBounds=true
        layer?.addSublayer(pane)
        pane.cornerRadius=12
        pane.backgroundColor=LivingInk.color(0xfff4df)
        pane.borderColor=CGColor(srgbRed:0.25,green:0.15,blue:0.26,alpha:0.23)
        pane.borderWidth=1
        pane.shadowColor=CGColor(gray:0.12,alpha:1);pane.shadowOffset=CGSize(width:1,height:-4)
        pane.shadowOpacity=0.21;pane.shadowRadius=6
        pane.addSublayer(paper);paper.cornerRadius=6;paper.backgroundColor=LivingInk.color(0x9bcfc2)
        let icon=CAShapeLayer()
        icon.path=LivingInk.symbol(1);icon.fillColor=LivingInk.color(0xfff1be)
        icon.setAffineTransform(.init(scaleX:8,y:8))
        paper.addSublayer(icon)
        for (i,line) in lines.enumerated() {
            pane.addSublayer(line);line.cornerRadius=2.5
            line.backgroundColor=LivingInk.color([0x81748c,0xe9b790,0xd6c4bc][i])
        }
        layer?.addSublayer(rail)
        rail.backgroundColor=LivingInk.color(0x443452)
        rail.cornerRadius=12;rail.borderWidth=1;rail.borderColor=CGColor(gray:1,alpha:0.32)
        rail.shadowColor=CGColor(gray:0.13,alpha:1);rail.shadowOffset=CGSize(width:0,height:-4)
        rail.shadowOpacity=0.25;rail.shadowRadius=4
        for i in 0...2 {
            let button=CAShapeLayer();button.path=LivingInk.symbol(0)
            button.position=CGPoint(x:15+13*i,y:14);button.setAffineTransform(.init(scaleX:4.4,y:4.4))
            button.fillColor=LivingInk.color([0xff8275,0xffc856,0x97dabe][i]);rail.addSublayer(button)
        }
        let cross=CATextLayer()
        cross.string="×";cross.font=NSFont.systemFont(ofSize:11,weight:.bold)
        cross.fontSize=11;cross.contentsScale=2;cross.foregroundColor=LivingInk.color(0x442435)
        cross.frame=CGRect(x:11,y:7.7,width:10,height:14)
        rail.addSublayer(cross)
        let word=CATextLayer()
        word.string="Drag window";word.font=NSFont.systemFont(ofSize:12,weight:.semibold)
        word.fontSize=12;word.contentsScale=2;word.alignmentMode = .center
        word.foregroundColor=LivingInk.color(0xfff4df)
        word.frame=CGRect(x:52,y:6,width:104,height:16)
        rail.addSublayer(word)
        stage.frame=bounds;stage.autoresizingMask=[.width,.height]
        addSubview(stage)
        focus.fillColor=CGColor(gray:1,alpha:0.11);focus.strokeColor=LivingInk.color(0xffdf83)
        focus.lineWidth=2.5;focus.lineDashPattern=[6,4];focus.zPosition=100
        focus.isHidden=true;layer?.addSublayer(focus)
        // This mark is part of the practice room. The live pointer is never repositioned.
        aim.path=CGPath(ellipseIn:CGRect(x:-5,y:-5,width:10,height:10),transform:nil)
        aim.lineWidth=2;aim.strokeColor=LivingInk.color(0x46303b);aim.fillColor=LivingInk.color(0xffd362)
        aim.shadowOpacity=0.3;aim.shadowRadius=2;aim.shadowOffset=CGSize(width:0,height:-1)
        aim.zPosition=101;aim.isHidden=true;layer?.addSublayer(aim)
        setAccessibilityElement(true);setAccessibilityRole(.group)
        setAccessibilityLabel("Living Desktop practice room")
    }
    required init?(coder:NSCoder){return nil}
    deinit {sc_destroy(engine)}
    override var isOpaque:Bool {false}
    override var mouseDownCanMoveWindow:Bool {false}
    override func acceptsFirstMouse(for event:NSEvent?)->Bool {true}
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let track {removeTrackingArea(track)}
        let area=NSTrackingArea(rect:.zero,options:[.activeInActiveApp,.inVisibleRect,.mouseMoved,.mouseEnteredAndExited],owner:self)
        addTrackingArea(area);track=area
    }
    override func viewDidMoveToWindow() {super.viewDidMoveToWindow();work()}
    override func layout() {
        super.layout()
        if bounds.size != history {
            history=bounds.size;pointer=nil;group.reset();sc_reset(engine);pulse.quicken()
            if pulse.running { tick() }
        }
    }
    func setup(_ input:LivingCanvas) {
        let previous=info
        info=input
        let model=input.album.model
        if model !== current {
            sc_use_model(engine,model.motionHandle);sc_reset(engine)
            current=model
        }
        let prior=group.cast
        group.prepare(input.prefs,main:model)
        if input.cue?.id != cueID {pending=input.cue;cueID=input.cue?.id}
        if previous?.shelf==false && input.shelf {railID &+= 1}
        if previous?.effects != input.effects {cursorTime=nil}
        if !input.editing {drag=nil;temporary=nil}
        work()
        // On re-entry the first display link callback can arrive after
        // AppKit has presented the new layout. Paint new seats immediately.
        if pulse.running && group.cast.indices.contains(where:{prior[$0] !== group.cast[$0]}) {tick()}
    }
    func end() {
        pulse.stop();stage.rest();group.release()
        info=nil;held=false;pressed=false;drag=nil;temporary=nil;railDrag=false
    }
    private func work() {
        guard let window,info?.running==true else {
            pulse.stop();held=false;pressed=false;railDrag=false;drag=nil;temporary=nil
            return
        }
        if !pulse.running {pulse.start(on:window.screen ?? NSScreen.main);tick()}
        else {pulse.quicken()}
    }
    private func cursor(_ e:NSEvent)->CGPoint {
        let p=convert(e.locationInWindow,from:nil)
        pointer=SCPoint(x:min(bounds.width.nextDown,max(0,p.x)),y:min(bounds.height.nextDown,max(0,bounds.height-p.y)))
        pulse.quicken();return p
    }
    override func mouseEntered(with event:NSEvent) {inside=true;_=cursor(event)}
    override func mouseExited(with event:NSEvent) {inside=false;cursorTime=nil;pulse.quicken()}
    override func mouseMoved(with event:NSEvent) {inside=true;_=cursor(event)}
    override func mouseDown(with event:NSEvent) {
        guard let info else {return}
        inside=true
        let p=cursor(event)
        if info.editing {
            for prop in group.objects.reversed() where prop.visible != 0 {
                let c=place(prop.anchor), w=prop.size
                let hit=CGRect(x:c.x-0.55*w,y:c.y-0.10*w,width:w*1.1,height:w*0.89)
                guard hit.contains(p),let item=info.book.layout.objects.first(where:{$0.key==prop.key}) else {continue}
                info.selection=item.id;drag=item.id;temporary=item
                offset=CGPoint(x:p.x-c.x,y:p.y-c.y)
                return
            }
        }
        if shelfActive && shelfFrame.contains(p) {
            if p.x<shelfFrame.minX+23 {info.shelf=false;return}
            railDrag=true
            offset=CGPoint(x:p.x-shelfFrame.midX,y:p.y-shelfFrame.maxY)
            return
        }
        held=true;pressed=true
    }
    override func mouseDragged(with event:NSEvent) {
        let p=cursor(event)
        if railDrag {
            ledge=CGPoint(x:(p.x-offset.x)/max(1,bounds.width),y:1-(p.y-offset.y)/max(1,bounds.height))
        } else if var item=temporary {
            item.x=min(1,max(0,(p.x-offset.x)/max(1,bounds.width)))
            item.y=min(1,max(0,1-(p.y-offset.y)/max(1,bounds.height)))
            item.ledge=shelfActive && abs(p.y-offset.y-shelfFrame.maxY)<18 && (shelfFrame.minX...shelfFrame.maxX).contains(p.x-offset.x)
            temporary=item
        }
    }
    override func mouseUp(with event:NSEvent) {
        _=cursor(event);held=false;railDrag=false
        if let info,let item=temporary,let i=info.book.layout.objects.firstIndex(where:{$0.id==drag}) {
            info.book.layout.objects[i]=item
        }
        drag=nil;temporary=nil
    }
    func place(_ point:SCPoint)->CGPoint {CGPoint(x:point.x,y:bounds.height-point.y)}
    private func tick() {
        let now=ProcessInfo.processInfo.systemUptime
        render(now:now)
    }
    func render(now:Double) {
        guard let info,let main=current,scale>12 else {return}
        let w=bounds.width,h=bounds.height
        let reduced=NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        var layout=info.book.layout
        if let temporary,let i=layout.objects.firstIndex(where:{$0.id==temporary.id}) {layout.objects[i]=temporary}
        var options=info.prefs.options
        options.size=scale
        let display=SCDisplay(left:0,top:0,width:w,height:h)
        if let request=pending {targeting=request.move==SCLivePounce || request.move==SCLiveOrbit}
        if info.editing || drag != nil || railDrag || !inside {layout.pointerGames=false}
        let target=targeting && !inside ? SCPoint(x:w*0.5,y:h*0.58) : pointer ?? SCPoint(x:w*0.50-scale*0.46,y:h*0.84+scale*0.17)
        var dot=target
        var burst=pressed
        if info.effects && layout.cursor.active && !inside && !reduced {
            let t=now-(cursorTime ?? now)
            if cursorTime==nil {cursorTime=now;moving=false}
            let s=t.truncatingRemainder(dividingBy:2.8)
            dot=SCPoint(x:w*(0.49+0.34*sin(t*2.25)),y:h*(0.33+0.18*sin(4.5*t)))
            if s>0.55 && !moving {burst=true;moving=true}
            if s<0.55 {moving=false}
        }
        var sample=SCInput()
        sample.now=now;sample.scale=1;sample.screen=display
        sample.pointer=SCPoint(x:max(scale*0.58,min(w-scale*0.58,target.x)),y:max(scale*0.95,min(h-scale*0.18,target.y)))
        sc_retarget(engine,0,scale)
        var frame=sc_step(engine,options,sample)
        sc_portrait(engine,&portrait)
        CATransaction.begin();CATransaction.setDisableActions(true)
        defer {CATransaction.commit()}
        var windows=[SCRoamSurface]()
        if let move=pending?.move, move==SCLiveClimb || move==SCLiveSlide {
            let r=shelfFrame
            if max(r.minX,w-r.maxX)<1.12*scale || r.maxY<scale || h-r.maxY<1.17*scale {
                ledge=CGPoint(x:0.67,y:0.424)
            }
        }
        rail.isHidden = !shelfActive
        pane.isHidden = !shelfActive
        if shelfActive {
            let r=shelfFrame
            rail.frame=r
            let height=max(r.height,min(r.maxY-4,scale*1.28))
            pane.frame=CGRect(x:r.minX,y:r.maxY-height,width:r.width,height:height)
            let free=height-r.height
            paper.isHidden=free<29
            let edge=min(40,max(18,free*0.64))
            paper.frame=CGRect(x:12,y:(free-edge)/2,width:edge,height:edge)
            paper.sublayers?.first?.position=CGPoint(x:edge/2,y:edge/2)
            for (j,line) in lines.enumerated() {
                line.isHidden=paper.isHidden || (j==2 && free<37)
                line.frame=CGRect(x:edge+24,y:free/2+(free<37 ? 3:7)-CGFloat(j)*8-2,
                                  width:(r.width-edge-40)*[0.72,0.93,0.52][j],height:4)
            }
            windows.append(SCRoamSurface(key:railID,box:SCDisplay(left:r.minX,top:h-r.maxY,width:r.width,height:height),perch:1))
        }
        if let command=pending {
            // A replay sets the fallen toy back on its shelf. Remove just
            // that toy from one simulation sample without presenting it.
            if command.move==SCLiveKnock && command.item != 0,
               group.objects.contains(where:{$0.key==command.item && $0.ledge==0}) {
                var without=layout
                without.objects.removeAll {$0.key==command.item}
                group.advance(now:now,options:options,layout:without,pointer:target,held:0,press:0,
                    screens:[display],displayIDs:[0],windows:windows,primary:frame,yaw:portrait.yaw,
                    studio:true,reduced:reduced)
            }
            group.ask(command.move,slot:command.actor,prop:command.item)
            pending=nil
        }
        group.advance(now:now,options:options,layout:layout,pointer:target,held:held ? 1:0,press:pressed ? 1:0,
                      screens:[display],displayIDs:[0],windows:windows,primary:frame,yaw:portrait.yaw,studio:true,reduced:reduced)
        pressed=false
        targeting=group.actors.contains { $0.visible != 0 && ($0.event==SCLivePounce.rawValue || $0.event==SCLiveOrbit.rawValue) }
        aim.position=place(target)
        aim.isHidden = !targeting || inside
        group.replaceIfNeeded(&frame,&portrait)
        stage.show(main,portrait,frame,dotted:false,speaks:false,now:now,outline:!main.hasPaleLine,cushion:group.cushion(0),place:place)
        stage.decorate(group,style:layout.cursor,point:place(dot),click:burst,now:now,reduced:reduced,place:place)
        focus.isHidden=true
        if info.editing,let chosen=layout.objects.first(where:{$0.id==info.selection}),
           let prop=group.objects.first(where:{$0.visible != 0 && $0.key==chosen.key}) {
            let p=place(prop.anchor)
            let r=CGRect(x:p.x-prop.size*0.56,y:p.y-prop.size*0.087,width:prop.size*1.12,height:prop.size*0.91)
            focus.path=CGPath(roundedRect:r,cornerWidth:15,cornerHeight:15,transform:nil)
            focus.isHidden=false
        }
        let active=held || railDrag || drag != nil || stage.animatingInk || (info.effects && layout.cursor.active && !inside && !reduced)
        if pulse.running {pulse.next(after:active ? 0:min(frame.nextTick,group.next),moving:active || frame.velocity>8)}
    }
}
