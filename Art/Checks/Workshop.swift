import SwiftUI
import ShadowCore
@testable import ShadowMac

/// Exercise a hidden editor through its own AppKit view. No event posting,
/// global input, permanent settings or desktop cursor controller.
@main @MainActor enum WorkshopChecks {
    private final class TestPanel:NSPanel { override var canBecomeKey:Bool { true } }
    static func main() throws {
        setbuf(stdout,nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let examples = URL(fileURLWithPath:CommandLine.arguments[1])
        let out = URL(fileURLWithPath:CommandLine.arguments[2])
        let suite="local.shadowcat.workshop.check."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer {store.removePersistentDomain(forName:suite)}
        let file=try PetFile.read(examples.appendingPathComponent("Eclipse.shadowpet"),starting:.cat)
        let pet=try file.draft().model
        let doc=CreatorSession(pet,tool:.paint,defaults:store,key:"Eclipse")
        do {
            let fast=CreatorSession(pet,tool:.face,defaults:store,key:"CloseImmediately")
            fast.begin()
            fast.chooseCut(-1)
            fast.suspend()
            let reopened=CreatorSession(pet,tool:.face,defaults:store,key:"CloseImmediately")
            precondition(reopened.pending == fast.finish && fast.finish != pet.finish)
            reopened.restore(true)
            reopened.close()
            reopened.suspend()
            precondition(store.data(forKey:fast.recoveryKey)==nil)
            print("PASS immediately interrupted face draft and explicit discard")
        }
        let window=TestPanel(contentRect:NSRect(x:0,y:0,width:904,height:580),
                           styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        window.isReleasedWhenClosed=false
        window.alphaValue=0;window.hasShadow=false;window.ignoresMouseEvents=true
        func show(_ width:Int,_ height:Int,_ dark:Bool) {
            let view=CreatorWorkshop(doc:doc,name:"Eclipse",scene:.sunroom,running:true,pointerSize:92) { _,_ in }
                .environment(\.look,Look(eye:SIMD3(1,0.788,0.31),dark:dark))
            let host=NSHostingView(rootView:view)
            host.frame=NSRect(x:0,y:0,width:width,height:height)
            window.contentView=host
            window.setContentSize(NSSize(width:width,height:height))
            window.orderBack(nil)
        }
        func settle(_ t:Double=0.32) {RunLoop.main.run(until: Date(timeIntervalSinceNow:t))}
        func page(_ title:String) throws {
            settle()
            let host=window.contentView!, rect=host.bounds
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let bmp=host.bitmapImageRepForCachingDisplay(in:rect)!
            host.cacheDisplay(in:rect,to:bmp)
            try bmp.representation(using:.png,properties:[:])!.write(to:out.appendingPathComponent(title+".png"))
            print(title,rect.size,doc.style.dabs.count,doc.style.parts.count)
        }
        func canvas(_ v:NSView)->CreatorBoard? {
            if let view=v as? CreatorBoard {return view}
            return v.subviews.lazy.compactMap {canvas($0)}.first
        }
        show(904,580,true)
        settle(0.56)
        precondition(doc.image != nil && !doc.renderFailed)
        doc.chooseBrush(3);doc.selectStamp(0)
        try page("Paint")
        guard let board=canvas(window.contentView!) else {fatalError("Missing CreatorBoard")}
        func drag(_ a:CGPoint,_ b:CGPoint) {
            window.makeFirstResponder(board)
            precondition(board.session===doc && board.acceptsFirstMouse(for:nil))
            for i in 0...5 {
                let t=Double(i)/5
                let pos=CGPoint(x:(a.x*(1-t)+b.x*t)*board.bounds.width/CreatorSession.edge,
                                y:(a.y*(1-t)+b.y*t)*board.bounds.height/CreatorSession.edge)
                let e=NSEvent.mouseEvent(with:i==0 ? .leftMouseDown:i==5 ? .leftMouseUp:.leftMouseDragged,
                         location:board.convert(pos,to:nil),modifierFlags:[],timestamp:ProcessInfo.processInfo.systemUptime,
                         windowNumber:window.windowNumber,context:nil,eventNumber:i,clickCount:1,pressure:i==5 ? 0:1)!
                if i==0 {
                    precondition(window.contentView!.hitTest(e.locationInWindow) === board,"Drag outside the pet board")
                }
                window.sendEvent(e)
            }
            settle()
        }
        doc.chooseBrush(0)
        doc.brush.mirror=true
        let initial=doc.finish
        let point=CGPoint(x:doc.root.x,y:doc.root.y-240)
        drag(point,point.applying(.init(translationX:66,y:12)))
        print("ink",doc.style.dabs.count,doc.undoCount,doc.message)
        precondition(doc.style.dabs.count>initial.workshop.dabs.count && doc.undoCount==1,"Paint gesture")
        let stroke=doc.finish
        doc.undo();precondition(doc.finish==initial)
        doc.undo(true);precondition(doc.finish==stroke)
        doc.moveLayer(1);precondition(doc.layer==1 && doc.style.dabs.last?.layer==1)
        doc.undo();doc.undo()
        doc.select(.face);try page("Face")
        let eye=doc.onScreen(doc.points.eyes.0)
        drag(eye,CGPoint(x:eye.x+30,y:eye.y-18))
        precondition(doc.style.face.eyeSpacing>initial.workshop.face.eyeSpacing && doc.style.face.eyeHeight>0,"Eye drag")
        doc.undo()
        func pad(_ v:NSView) -> DrawingBoard? {
            if let d=v as? DrawingBoard {return d}
            return v.subviews.lazy.compactMap {pad($0)}.first
        }
        doc.designingFace=true
        doc.chooseCut(2)
        try page("Sculpt")
        doc.chooseCut(-1)
        let edges=doc.frames[0].strokes
        precondition(edges[0].color==0xffd788 && edges[4].color==0xffd788)
        precondition(FaceChannel.eyes.sketch(forShadow:false).strokes[0].color==0x181321)
        doc.editFrame {$0.strokes[0].color=0x94e2ff}
        let custom=doc.finish
        doc.chooseCut(0);doc.chooseCut(-1)
        precondition(doc.finish==custom,"Switching styles must not recolor a saved drawing")
        doc.undo();doc.undo();doc.undo()
        precondition(doc.frames[0].strokes==edges)
        print("PASS contrasting upper eyelid on Shadow, alternate coat outline and retained user ink")
        try page("Drawing")
        guard let field=pad(window.contentView!) else {fatalError("Missing drawing board")}
        let beforeLine=doc.finish
        let offset=doc.undoCount
        for i in 0...8 {
            let f=Double(i)/8
            let pos=CGPoint(x:(0.15+0.18*f)*field.bounds.width,y:(0.16-0.06*sin(f*Double.pi))*field.bounds.height)
            let e=NSEvent.mouseEvent(with:i==0 ? .leftMouseDown:i==8 ? .leftMouseUp:.leftMouseDragged,
                location:field.convert(pos,to:nil),modifierFlags:[],timestamp:ProcessInfo.processInfo.systemUptime,
                windowNumber:window.windowNumber,context:nil,eventNumber:i,clickCount:1,pressure:i==8 ? 0:1)!
            if i==0 {precondition(window.contentView!.hitTest(e.locationInWindow) === field,"Pad outside window")}
            window.sendEvent(e)
        }
        settle()
        let afterLine=doc.finish
        let count=beforeLine.drawings.eyeFrames![0].strokes.count
        precondition(doc.frames[0].strokes.count==count+2 && doc.frames[0].strokes[count].points.count==9)
        precondition(doc.frames[0].strokes[count].reflected==doc.frames[0].strokes[count+1] && doc.undoCount==offset+1)
        doc.undo();precondition(doc.finish==beforeLine)
        doc.undo(true);precondition(doc.finish==afterLine)
        // Undo before mouse-up must also invalidate any queued drag samples.
        for i in 0...2 {
            let pos=CGPoint(x:field.bounds.width*(0.22+Double(i)*0.05),y:field.bounds.height*0.75)
            let event=NSEvent.mouseEvent(with:i==0 ? .leftMouseDown:i==2 ? .leftMouseUp:.leftMouseDragged,
                location:field.convert(pos,to:nil),modifierFlags:[],timestamp:ProcessInfo.processInfo.systemUptime,
                windowNumber:window.windowNumber,context:nil,eventNumber:i,clickCount:1,pressure:i==2 ? 0:1)!
            window.sendEvent(event)
            if i==0 {precondition(doc.finish != afterLine);doc.undo()}
        }
        precondition(doc.finish==afterLine && doc.canRedo,"A stale drag sample overwrote Undo")
        doc.chooseTrack(-2);precondition(doc.inkIndex==nil)
        doc.addFrame(copy:true);doc.editFrame{$0.ticks=6}
        doc.addFrame(copy:false);doc.editFrame{$0.ticks=14}
        doc.shiftFrame(-1);precondition(doc.number==0 && doc.frames[1].ticks==14)
        doc.shiftFrame(1);doc.chooseTrack(-2,0)
        try page("Timeline")
        doc.removeFrame(all:true);precondition(doc.finish==afterLine)
        doc.undo();precondition(doc.frames.count==3)
        doc.chooseCut(3);precondition(doc.frames.count==3 && doc.viewingFrame==nil)
        doc.chooseCut(-1);precondition(doc.frames.count==3 && doc.viewingFrame != nil)
        doc.channel = .nose;doc.chooseCut(3)
        doc.channel = .mouth;doc.chooseCut(-1)
        doc.chooseTrack(-4);doc.addFrame(copy:true)
        doc.saveProgress()
        let session=CreatorSession(pet,tool:.face,defaults:store,key:"Eclipse")
        precondition(session.pending==doc.finish && session.pending?.drawings.active==7)
        session.restore(true);precondition(session.finish==doc.finish);session.close()
        doc.reset();precondition(doc.style.expressions==nil)
        print("PASS reflected 9-point stroke, one-step undo and redo, frame copy, timing, reorder, restore automatic, mix, save and recover.")
        doc.select(.wear);doc.chooseMount(3);try page("Accessory")
        drag(CGPoint(x:343,y:325),CGPoint(x:381,y:316))
        precondition(doc.currentPart?.x != 0)
        doc.saveParts("Midnight");doc.deletePart()
        doc.attach(doc.drawer[0].parts,replace:true)
        precondition(doc.currentPart?.x != 0)
        doc.saveProgress()
        let recovered=CreatorSession(pet,tool:.paint,defaults:store,key:"Eclipse")
        precondition(recovered.pending==doc.finish && recovered.drawer.first?.title=="Midnight")
        recovered.restore(true);precondition(recovered.finish==doc.finish)
        doc.close();recovered.close()
        doc.checkMotion=true;try page("Motion")
        show(762,500,false)
        doc.select(.paint);try page("SmallPaint")
        doc.select(.face);try page("SmallFace")
        doc.designingFace=true;doc.chooseCut(-1)
        try page("SmallDraw")
        doc.select(.wear);try page("SmallWear")
        window.orderOut(nil)
        print("PASS local mouse stroke, one-step undo/redo, layer swap, eyes, fitting, accessory drawer, draft recovery, two layouts.")
    }
}
