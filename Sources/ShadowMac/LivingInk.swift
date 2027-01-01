import AppKit
import ShadowCore

/// Core Animation shapes shared by the room and the real pointer. Nothing
/// intercepts an event. Each trail lives only for a fraction of a second.
final class LivingInk:NSView {
    private struct Point {var point:CGPoint; var time:Double;var angle:Double}
    private var meteor:ShootingStarTrail?
    private var crumbs=[Point]()
    private var bursts=[Point]()
    private var pool=[CAShapeLayer]()
    private var used=0
    private var previous:CGPoint?
    private var previousTime=0.0
    private var step=1.0
    private var style=CursorFinish()
    var animating:Bool {!crumbs.isEmpty || !bursts.isEmpty || meteor?.active == true}
    override init(frame:NSRect) {
        super.init(frame:frame);wantsLayer=true;setAccessibilityElement(false)
    }
    required init?(coder:NSCoder){return nil}
    override var isOpaque:Bool {false}
    override func hitTest(_ point:NSPoint)->NSView? {nil}
    static func color(_ ink:UInt32)->CGColor {
        CGColor(srgbRed:Double(ink>>16 & 255)/255,green:Double(ink>>8 & 255)/255,blue:Double(ink & 255)/255,alpha:1)
    }
    private static let disc=CGPath(ellipseIn:CGRect(x:-1,y:-1,width:2,height:2),transform:nil)
    private static let spark:CGPath={
        let p=CGMutablePath()
        for i in 0..<8 {
            let a=Double(i)*Double.pi/4, r=i%2==0 ? 1.0:0.31
            let pt=CGPoint(x:r*cos(a),y:r*sin(a))
            if i==0 {p.move(to:pt)} else {p.addLine(to:pt)}
        }
        p.closeSubpath();return p
    }()
    private static let heart:CGPath = {
        let p=CGMutablePath()
        p.move(to:CGPoint(x:0,y:-0.94))
        for k in [1.0,-1.0] {
            if k<0 {p.move(to:CGPoint(x:0,y:-0.94))}
            p.addCurve(to:CGPoint(x:0,y:0.46),control1:CGPoint(x:2.06*k,y:0.56),control2:CGPoint(x:0.47*k,y:1.43))
            p.closeSubpath()
        }
        return p
    }()
    private static let paw:CGPath = {
        let p=CGMutablePath()
        p.addEllipse(in:CGRect(x:-0.59,y:-0.72,width:1.18,height:0.90))
        for k in [-1.5,-0.5,0.5,1.5] {
            p.addEllipse(in:CGRect(x:k*0.461-0.194,y:0.51-abs(k)*0.24,width:0.388,height:0.49))
        }
        return p
    }()
    static func symbol(_ n:Int)->CGPath { switch n {case 1:return spark;case 2:return paw;case 3:return heart;default:return disc} }
    func clear() {
        meteor?.clear()
        previous=nil;crumbs.removeAll(keepingCapacity:true);bursts.removeAll(keepingCapacity:true)
        for p in pool where !p.isHidden {p.isHidden=true}
    }
    private func pose(_ point:CGPoint, radius:Double,angle:Double=0,alpha:Double,glyph:Int,ink:CGColor,ring:Bool=false) {
        guard used<56,alpha>0.015,radius>0.1 else {return}
        if used==pool.count {
            let bit=CAShapeLayer()
            bit.bounds=CGRect(x:-1.25,y:-1.25,width:2.5,height:2.5)
            bit.shadowColor=CGColor(gray:0,alpha:1);bit.shadowOffset=CGSize(width:0,height:-0.06)
            bit.shadowRadius=0.12;bit.shadowOpacity=0.24
            layer?.addSublayer(bit);pool.append(bit)
        }
        let v=pool[used];used+=1
        v.isHidden=false;v.position=point
        v.path=Self.symbol(glyph);v.shadowPath=v.path
        v.setAffineTransform(CGAffineTransform(rotationAngle:angle).scaledBy(x:radius,y:radius))
        v.opacity=Float(min(1,alpha*style.intensity))
        v.fillColor=ring ? nil:ink
        v.strokeColor=ring ? ink:nil
        v.lineWidth=ring ? min(0.28,1.9/radius):0
    }
    func update(at point:CGPoint,click:Bool,now:Double,style next:CursorFinish,reduced:Bool,
                dotRadius:Double=4.5) {
        CATransaction.begin();CATransaction.setDisableActions(true);defer{CATransaction.commit()}
        if next != style || now<previousTime || now-previousTime>0.6 {
            clear();style=next
        }
        guard style.active && !reduced else {clear();return}
        let ink=Self.color(style.tint), highlight=CGColor(gray:1,alpha:0.94)
        let paw=style.trail == .paws
        let distance=paw ? 22.0:style.trail == .dust ? 10:4
        if style.trail == .shootingStar {
            if meteor == nil {
                let next=ShootingStarTrail()
                layer?.insertSublayer(next.layer,at:0)
                meteor=next
            }
            meteor?.update(at:point,now:now,tint:ink,strength:style.intensity,
                           gap:ShootingStarTrail.clearance(dotRadius),autonomous:false)
        } else if style.trail != .off,let old=previous {
            let dx=point.x-old.x,dy=point.y-old.y,len=hypot(dx,dy)
            if len<320 {
                if len>=distance {
                    let n=min(24,Int(len/distance))
                    let a=atan2(dy,dx)-Double.pi/2
                    for j in 0..<n {
                        let t=Double(j)/Double(n)
                        let offset=paw ? (step*4.3):0
                        let pos=CGPoint(x:old.x+dx*t+cos(a)*offset,y:old.y+dy*t+sin(a)*offset)
                        crumbs.append(Point(point:pos,time:now-0.016*(1-t),angle:a))
                        step = -step
                    }
                    previous=point
                }
            } else {previous=point;crumbs.removeAll(keepingCapacity:true)}
        } else {previous=point}
        previousTime=now
        let duration=paw ? 0.52:style.trail == .dust ? 0.37:0.21
        crumbs.removeAll {now-$0.time>=duration}
        if crumbs.count>24 {crumbs.removeFirst(crumbs.count-24)}
        if click && style.click != .off {
            if bursts.count>=3 {bursts.removeFirst()}
            bursts.append(Point(point:point,time:now,angle:now.truncatingRemainder(dividingBy:2)))
        }
        bursts.removeAll {now-$0.time>0.43}
        used=0
        for (i,c) in crumbs.enumerated() {
            let age=(now-c.time)/duration,f=(1-age)*min(1,Double(i+2)/6)
            switch style.trail {
            case .off,.shootingStar:break
            case .glow:
                pose(c.point,radius:6*f+1.9,alpha:0.26*f,glyph:0,ink:ink)
                pose(c.point,radius:2.4*f+0.4,alpha:0.72*f,glyph:0,ink:ink)
            case .paws:pose(c.point,radius:6.8*(1-age*0.4),angle:c.angle,alpha:f,glyph:2,ink:ink)
            case .dust:
                let sway=sin(c.point.x*0.12+c.point.y*0.16)
                pose(CGPoint(x:c.point.x+age*sway*13,y:c.point.y+age*(9+sway*14)),radius:(2+sway+3*f),angle:age*3.4,alpha:f,glyph:1,ink:sway>0.8 ? highlight:ink)
            case .ribbon:pose(c.point,radius:1+3.5*f,alpha:0.78*f,glyph:0,ink:ink)
            }
        }
        for burst in bursts.reversed() {
            let t=(now-burst.time)/0.43
            if style.click == .ripple || style.click == .paw {
                pose(burst.point,radius:6+23*(1-pow(1-t,2)),alpha:1-t,glyph:0,ink:ink,ring:true)
                if style.click == .paw {
                    let reach=16+15*(1-pow(1-t,2))
                    let dx=burst.point.x+23<bounds.maxX ? 1.0 : -1.0
                    let dy=burst.point.y+42<bounds.maxY ? 1.0 : -1.0
                    let paw=CGPoint(x:burst.point.x+0.57*dx*reach,y:burst.point.y+dy*reach)
                    pose(paw,radius:7+3*t,angle:-0.23*dx,alpha:1-t*t,glyph:2,ink:ink)
                }
            } else {
                for n in 0..<6 {
                    let a=Double(n)*Double.pi/3+burst.angle
                    let d=9+(Double(n%2)*6+18)*(1-pow(1-t,3))
                    let p=CGPoint(x:burst.point.x+d*cos(a),y:burst.point.y+d*sin(a)+7*t)
                    pose(p,radius:5-t*2,angle:style.click == .hearts ? cos(a)*0.36 : t*3.4,alpha:1-t*t,glyph:style.click == .hearts ? 3:1,ink:ink)
                }
            }
        }
        for p in pool.dropFirst(used) where !p.isHidden {p.isHidden=true}
    }
}
