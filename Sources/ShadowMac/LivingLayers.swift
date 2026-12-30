import AppKit
import ShadowCore

/// Keep furniture in two planes. The front lip of a bed or tunnel passes
/// in front of its occupant, but an empty prop lets a passing pet walk by.
final class LivingLayers {
    static func image(_ kind:Int32,_ face:String)->CGImage? {
        guard (1...6).contains(kind) else {return nil}
        return images[2*Int(kind-1)+(face=="front" ? 1:0)]
    }
    private static let images:[CGImage?]=(1...6).flatMap { n in
        ["back","front"].map { side -> CGImage? in
            guard let file=Bundle.main.url(forResource:"\(n)-\(side)",withExtension:"png",subdirectory:"Living"),
                  let src=CGImageSourceCreateWithURL(file as CFURL,nil) else {return nil}
            return CGImageSourceCreateImageAtIndex(src,0,nil)
        }
    }
    final class Item {
        let back=CALayer(), front=CALayer(), shade=CAShapeLayer()
        var last:Int32=0
        init() {
            shade.path=LivingInk.symbol(0);shade.fillColor=CGColor(gray:0.12,alpha:0.18)
            back.anchorPoint=CGPoint(x:0.5,y:0.25);front.anchorPoint=back.anchorPoint
            for layer in [front,back] {layer.minificationFilter = .trilinear}
        }
        func hide() {front.isHidden=true;back.isHidden=true;shade.isHidden=true}
    }
    private let below=NSView(), above=NSView()
    private let pets=[CatView(frame:.zero),CatView(frame:.zero)]
    private var furniture=[Item]()
    private var accents=[CAShapeLayer]()
    private var used=0
    private(set) var visible=false
    init(_ parent:NSView,primary:NSView) {
        for v in [below]+pets+[above] {
            v.wantsLayer=true
            v.frame=parent.bounds
            v.autoresizingMask=[.width,.height]
            parent.addSubview(v,positioned:v === above ? .above:.below,relativeTo:primary)
        }
        for p in pets {p.followsPointer=true}
    }
    func clear() {
        guard visible else {return}
        visible=false
        above.isHidden=true;below.isHidden=true
        for p in pets {p.clear()}
    }
    func remove() {
        for p in pets {p.rest();p.removeFromSuperview()}
        below.removeFromSuperview();above.removeFromSuperview()
    }
    private func icon(_ n:Int,_ p:CGPoint,_ size:Double,_ rgb:UInt32,_ alpha:Double) {
        if used==accents.count {
            let layer=CAShapeLayer()
            layer.zPosition=90
            above.layer?.addSublayer(layer);accents.append(layer)
        }
        let layer=accents[used]
        used+=1
        layer.path=LivingInk.symbol(n);layer.position=p
        layer.isHidden=false;layer.fillColor=LivingInk.color(rgb)
        layer.setAffineTransform(.init(scaleX:size,y:size))
        layer.opacity=Float(max(0,min(1,alpha)))
    }
    func show(_ scene:LivingScene,primary:CatView,place:(SCPoint)->CGPoint) {
        visible=true;below.isHidden=false;above.isHidden=false
        used=0
        var count=0
        var levels:(CGFloat?,CGFloat?,CGFloat?)=(nil,nil,nil)
        for prop in scene.objects where prop.visible != 0 {
            let p=place(prop.anchor), size=prop.size*1.2
            guard below.bounds.insetBy(dx:-size,dy:-size).contains(p) else {continue}
            if count==furniture.count {
                let item=Item();furniture.append(item)
                below.layer?.addSublayer(item.shade);below.layer?.addSublayer(item.back)
            }
            let i=furniture[count]
            // A pet curls down inside a box. Hide anything below the lip,
            // including its projected ground shadow, on the occupant only.
            if prop.actor>=0 && (prop.kind==RoomItem.box.rawValue || prop.kind==RoomItem.bed.rawValue) {
                let level=p.y+(prop.kind==RoomItem.box.rawValue ? 0.035:0.012)*prop.size
                if prop.actor==0 {levels.0=level}
                if prop.actor==1 {levels.1=level}
                if prop.actor==2 {levels.2=level}
            }
            let plane=prop.actor >= 0 ? above:below
            if i.front.superlayer !== plane.layer {plane.layer?.addSublayer(i.front)}
            if i.last != prop.kind {
                i.back.contents=Self.image(prop.kind,"back")
                i.front.contents=Self.image(prop.kind,"front");i.last=prop.kind
            }
            count+=1
            i.shade.position=CGPoint(x:p.x,y:p.y+0.024*size)
            i.shade.isHidden=prop.falling != 0
            i.shade.opacity=Float(prop.opacity)
            i.shade.setAffineTransform(.init(scaleX:size*0.34,y:size*0.052))
            let z=CGFloat(count*2)
            i.back.zPosition=z;i.front.zPosition=z+1
            for layer in [i.front,i.back] {
                layer.bounds=CGRect(x:0,y:0,width:size,height:size)
                layer.position=p;layer.isHidden=false;layer.opacity=Float(prop.opacity)
                layer.setAffineTransform(.init(rotationAngle:-prop.angle))
            }
        }
        for i in furniture.dropFirst(count) {i.hide()}
        for i in scene.actors.indices {
            let actor=scene.actors[i], p=place(actor.anchor), h=actor.size
            guard actor.visible != 0,let body=scene.cast[i],below.bounds.insetBy(dx:-h,dy:-h).contains(p) else {
                if i>0 {pets[i-1].clear()};continue
            }
            if i>0 {
                var spot=place(body.output.anchor)
                spot.y+=scene.cushion(i)
                pets[i-1].show(body.model,body.drawing,at:spot,opacity:body.output.opacity,
                               outline:!body.model.hasPaleLine)
            }
            if actor.event==SCLiveLedgePeek.rawValue && actor.ledge != 0 {
                // Keep the window edge stationary while the exposed head
                // and paws follow the actor's wave. Blend out below the feet.
                let reveal=max(0,min(1,-scene.cushion(i)/(h*0.055)))
                if reveal>0 {
                    let line=p.y-0.17*h*(1-reveal)
                    if i==0 {levels.0=line}
                    if i==1 {levels.1=line}
                    if i==2 {levels.2=line}
                }
            }
            let phase=actor.eventPhase,alpha=sin(.pi*phase)*actor.opacity
            guard alpha>0.01 else {continue}
            let ev=SCLivingEvent(rawValue:UInt32(actor.event))
            switch ev {
            case SCLivePet,SCLiveCuddle,SCLiveGroom:
                if actor.lead != 0 {
                    icon(3,CGPoint(x:p.x+0.16*h*sin(phase*5),y:p.y+h*(0.69+0.3*phase)),h*0.075,0xff8191,alpha)
                }
            case SCLiveDizzy:
                for k in 0..<3 {
                    let angle=(phase*4+Double(k)/1.5)*Double.pi
                    icon(1,CGPoint(x:p.x+cos(angle)*0.27*h,y:p.y+(0.75+sin(angle)*0.07)*h),h*0.055,0xffcf54,alpha)
                }
            case SCLiveMimic:
                let q=CGPoint(x:p.x+actor.side*h*0.26,y:p.y+h*(0.31+0.095*sin(phase*12)))
                icon(0,q,5,0x32253d,alpha);icon(0,q,3.5,0xffcf54,alpha)
            case SCLiveToy,SCLiveSteal:
                guard actor.lead != 0 else {continue}
                let other=Int(actor.partner)
                let to=CGPoint(x:p.x+actor.side*0.14*h,y:p.y+0.13*h)
                let from=scene.actors.indices.contains(other) ? place(scene.actors[other].anchor):p
                let t=min(1,max(0,(phase-0.34)*4.8))
                let ball=CGPoint(x:from.x+(to.x-from.x)*t,y:from.y+0.1*h+(to.y-from.y-0.1*h)*t+sin(t * .pi)*h*0.28)
                icon(0,ball,0.079*h,0xd94b63,alpha)
                icon(0,CGPoint(x:ball.x-0.019*h,y:ball.y+0.021*h),0.05*h,0xff9297,alpha)
                icon(1,ball,0.036*h,0xffecab,alpha)
            default:break
            }
        }
        primary.occludeBelow(levels.0)
        pets[0].occludeBelow(levels.1)
        pets[1].occludeBelow(levels.2)
        for layer in accents.dropFirst(used) {layer.isHidden=true}
    }
}
