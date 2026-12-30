import AppKit
import ShadowCore
import SwiftUI

/// All input is local to this editor. The real desktop cursor is never moved.
struct CreatorCanvas: NSViewRepresentable {
    @ObservedObject var session: CreatorSession
    func makeNSView(context:Context) -> CreatorBoard { CreatorBoard(session) }
    func updateNSView(_ board:CreatorBoard, context:Context) {
        board.session=session
        board.needsDisplay=true
    }
}

@MainActor final class CreatorBoard: NSView {
    var session:CreatorSession
    private var start:CGPoint?
    private var last:CGPoint?
    private var hovered:CGPoint?
    private var oldAngle=0.0
    private var oldPan=CGSize.zero
    private var oldPart:WearPart?
    private var oldFace=FaceSculpt()
    private var turning=false
    private var shifting=false
    private var space=false
    private var area:NSTrackingArea?
    private var side=1
    private var transaction:UInt64=0
    private var trackingFace=false
    override var isFlipped:Bool {true}
    override var acceptsFirstResponder:Bool {true}
    override func acceptsFirstMouse(for event:NSEvent?) -> Bool {true}
    override var mouseDownCanMoveWindow:Bool {false}
    init(_ doc:CreatorSession) {
        session=doc
        super.init(frame:.zero)
        setAccessibilityElement(true)
        setAccessibilityLabel("3D pet editing surface. Use Turn to rotate or drag the selected tool.")
    }
    required init?(coder:NSCoder) {nil}
    private var ratio:Double { max(1,bounds.width)/CreatorSession.edge }
    private func location(_ e:NSEvent) -> CGPoint {
        let p=convert(e.locationInWindow,from:nil)
        return CGPoint(x:p.x/ratio,y:p.y/ratio)
    }
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let area { removeTrackingArea(area) }
        let next=NSTrackingArea(rect:.zero,options:[.activeInKeyWindow,.mouseMoved,.mouseEnteredAndExited,.inVisibleRect],owner:self,userInfo:nil)
        addTrackingArea(next);area=next
    }
    override func mouseExited(with event:NSEvent) {hovered=nil;needsDisplay=true}
    override func mouseMoved(with event:NSEvent) {
        guard session.mode == .paint && !session.locked else {return}
        hovered=location(event);needsDisplay=true
    }
    override func keyDown(with e:NSEvent) {
        if e.keyCode==49 {space=true;return}
        super.keyDown(with:e)
    }
    override func keyUp(with e:NSEvent) {
        if e.keyCode==49 {space=false;return}
        super.keyUp(with:e)
    }
    override func resignFirstResponder() -> Bool {space=false;return super.resignFirstResponder()}
    override func mouseDown(with event:NSEvent) {
        window?.makeFirstResponder(self)
        let at=location(event)
        begin(at, turn:space || event.modifierFlags.contains(.option),pan:event.modifierFlags.contains(.shift))
    }
    override func rightMouseDown(with event:NSEvent) {begin(location(event),turn:true)}
    override func rightMouseDragged(with event:NSEvent) {drag(location(event))}
    override func rightMouseUp(with event:NSEvent) {end()}
    override func mouseDragged(with event:NSEvent) {drag(location(event))}
    override func mouseUp(with event:NSEvent) {end()}
    override func magnify(with event:NSEvent) {session.changeZoom(1+event.magnification)}
    override func scrollWheel(with event:NSEvent) {
        if abs(event.scrollingDeltaX)>abs(event.scrollingDeltaY) {
            session.angle+=event.scrollingDeltaX*0.012;session.invalidate()
        } else {
            let units=event.hasPreciseScrollingDeltas ? 0.004:0.082
            session.changeZoom(exp(event.scrollingDeltaY*units))
        }
    }
    private var nodes:[(CGPoint,String,Int)] {
        let m=session.points
        var result:[(CGPoint,String,Int)]=[]
        for i in [1,-1] {
            let eye=i==1 ? m.eyes.0:m.eyes.1
            let ear=i==1 ? m.ears.0:m.ears.1
            let cheek=i==1 ? m.cheeks.0:m.cheeks.1
            let lip=i==1 ? m.muzzle.0:m.muzzle.1
            for (p,label) in [(eye,"Eyes"),(ear,session.crownHandles ? "Crown":"Ears"),(cheek,"Cheeks"),(lip,"Muzzle")] {
                result.append((session.onScreen(p),label,i))
            }
        }
        result.append((session.onScreen(m.nose),"Nose",1))
        return result
    }
    func begin(_ at:CGPoint, turn:Bool=false, pan:Bool=false) {
        let doc=session
        start=at;last=at;oldAngle=doc.angle;oldPan=doc.pan
        oldPart=doc.currentPart;oldFace=doc.style.face
        shifting=pan || doc.reposition
        turning=turn || doc.orbit || doc.locked || doc.designingFace || doc.grooming
        trackingFace=false
        guard !turning && !shifting else {return}
        doc.begin();transaction=doc.transaction
        if doc.mode == .face {
            let closest=nodes.min {hypot($0.0.x-at.x,$0.0.y-at.y) < hypot($1.0.x-at.x,$1.0.y-at.y)}
            if let (pos,title,dir)=closest,hypot(pos.x-at.x,pos.y-at.y) < 20/ratio {
                doc.activeFeature=title
                side=dir;trackingFace=true
            } else {turning=true}
        } else if doc.mode == .paint {
            if doc.editingStamp == nil,doc.brush.shape>0,let index=doc.nearestStamp(at) {
                doc.selectStamp(index)
            } else {doc.putInk(at)}
        } else if doc.coloringPiece {doc.placeDecal(at)}
        else if doc.currentPart == nil {turning=true}
    }
    func drag(_ at:CGPoint) {
        guard let start,turning || shifting || transaction==session.transaction else {return}
        let doc=session
        let dx=at.x-start.x,dy=at.y-start.y
        func clamp(_ n:Int) -> Int { min(100,max(-100,n)) }
        if shifting {
            let cap=CreatorSession.edge*max(0.42,doc.zoom*0.42)
            doc.pan=CGSize(width:min(cap,max(-cap,oldPan.width+dx)),height:min(cap,max(-cap,oldPan.height+dy)))
            doc.invalidate()
        } else if turning {
            doc.angle=(oldAngle+dx*2*Double.pi/CreatorSession.edge).truncatingRemainder(dividingBy:2*Double.pi)
            doc.invalidate()
        } else if trackingFace {
            let ax=Int((dx*Double(side)*1.6/doc.zoom).rounded())
            let ay=Int((-dy*1.6/doc.zoom).rounded())
            doc.alter { a in
                switch doc.activeFeature {
                case "Eyes":
                    a.face.eyeSpacing=clamp(oldFace.eyeSpacing+ax)
                    a.face.eyeHeight=clamp(oldFace.eyeHeight+ay)
                case "Ears","Crown":
                    a.face.earSpread=clamp(oldFace.earSpread+ax)
                    a.face.earTilt=clamp(oldFace.earTilt-ay)
                case "Cheeks":a.face.cheeks=clamp(oldFace.cheeks+ax)
                case "Muzzle":
                    a.face.muzzleWidth=clamp(oldFace.muzzleWidth+ax)
                    a.face.muzzleLength=clamp(oldFace.muzzleLength-ay)
                default:a.face.nose=clamp(oldFace.nose+ay)
                }
            }
        } else if doc.mode == .wear && doc.coloringPiece {
            doc.placeDecal(at,drag:true)
        } else if doc.mode == .wear,let part=oldPart {
            doc.part { p in
                p.x=clamp(part.x+Int(dx*1.25/doc.zoom))
                p.y=clamp(part.y-Int(dy*1.25/doc.zoom))
            }
        } else if doc.mode == .paint,let prev=last {
            hovered=at
            let distance=hypot(at.x-prev.x,at.y-prev.y)
            if doc.brush.shape==0 {
                let step=max(1,doc.radius*0.36)
                guard distance>=step else {return}
                let count=min(48,max(1,Int(ceil(distance/step))))
                for i in 1...count {
                    let f=Double(i)/Double(count)
                    doc.putInk(CGPoint(x:prev.x+(at.x-prev.x)*f,y:prev.y+(at.y-prev.y)*f))
                }
            } else {doc.putInk(at,move:true)}
        }
        last=at;needsDisplay=true
    }
    func end() {
        if transaction==session.transaction {session.finishDrag()}
        session.endPlacement()
        start=nil;last=nil;trackingFace=false
    }
    override func draw(_ dirtyRect:NSRect) {
        let doc=session
        guard !doc.locked else {return}
        let active=NSColor(srgbRed:1,green:0.77,blue:0.21,alpha:1)
        func circle(_ p:CGPoint, _ radius:Double, _ selected:Bool, dashed:Bool=false) {
            let r=max(3,radius)
            let path=NSBezierPath(ovalIn:CGRect(x:p.x*ratio-r,y:p.y*ratio-r,width:r*2,height:r*2))
            if dashed {path.setLineDash([4,3],count:2,phase:0)}
            NSColor.black.withAlphaComponent(0.42).setStroke()
            path.lineWidth=3;path.stroke()
            (selected ? active:NSColor.white).setStroke()
            path.lineWidth=1.7;path.stroke()
        }
        guard !doc.grooming && !doc.designingFace && !doc.orbit && !doc.reposition else {return}
        if doc.mode == .face {
            for (pos,name,_) in nodes {circle(pos,doc.activeFeature==name ? 7:5.5,doc.activeFeature==name)}
        }
        if doc.mode == .paint {
            if let p=doc.stampCenter {circle(p,doc.radius*ratio,true,dashed:true)}
            if let p=hovered {
                circle(p,doc.radius*ratio,false)
                if doc.brush.mirror,let ghost=doc.mirrored(p) {
                    circle(ghost,doc.radius*ratio,true,dashed:true)
                }
            }
        }
    }
}

extension CreatorSession {
    func changeZoom(_ multiplier:Double) {
        zoom=min(3.5,max(0.65,zoom*multiplier))
        invalidate()
    }
}
