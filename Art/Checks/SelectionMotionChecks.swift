// Isolated rig and Metal checks. Pass the folder containing all 118 catalog bodies.
import AppKit
import ShadowCore
@testable import ShadowMac

@main @MainActor enum SelectionMotionChecks {
    static var poses = 0, rendered = 0, checks = 0
    static let motion = SelectionMotion()
    static func verify(_ pass: Bool,_ reason: String, line: Int = #line) {
        checks += 1
        if !pass { print("FAIL \(line) \(reason)"); exit(1) }
    }
    static func actor(_ base: URL,_ name: String) -> CatModel {
        CatModel(url:base.appendingPathComponent(name + ".cat"))!
    }
    static func skin(_ p: SCPortrait)->Data {
        withUnsafeBytes(of:p.skin) { Data($0.prefix(Int(p.boneCount)*48)) }
    }
    static func sample(_ pet:CatModel,_ at:CGPoint,_ t:Double,_ held:Bool=false,
                       reduced:Bool=false, left:Bool=true,size:Double=66)->SCPortrait {
        let distance=(size*0.72+6.5)/sqrt(2)
        let center=CGPoint(x:at.x+(left ? -1:1)*distance,y:at.y+distance)
        let p=motion.pose(model:pet,at:at,center:center,size:size,held:held,now:t,reduced:reduced)
        poses+=1
        verify(p.boneCount>0 && p.span>0 && p.yaw.isFinite && p.head.x.isFinite && p.head.y.isFinite,pet.name)
        verify(p.anchor.x==0 && p.anchor.y==0 && p.markCount==0,"unexpected motion offset or marks")
        return p
    }
    static func checkMoves(_ pet:CatModel,_ hz:Int) {
        motion.reset()
        let dt=1/Double(hz)
        var p=CGPoint(x:-540,y:320)
        var t=12.0
        var pose=sample(pet,p,t)
        var peak=0.0
        for (dx,dy,held,clip,yaw) in [(80.0,0.0,false,Clip.walk,Double.pi/2),
                                     (0,520,true,.run,Double.pi),(-420,0,true,.run,-Double.pi/2),
                                     (0,-69,true,.walk,0),(0,0,true,.grip,0.57),(0,0,false,.idle,0.57)] {
            var skins=Set<Data>()
            for i in 1...hz {
                p.x+=dx*dt;p.y+=dy*dt;t+=dt
                let prior=pose
                pose=sample(pet,p,t,held)
                let d=pose.yaw-prior.yaw
                let a=abs(atan2(sin(d),cos(d)))
                peak=max(peak,a)
                verify(a<11.001*dt,"turn step exceeded")
                if i>hz/2 {
                    verify(pose.expressionClip==clip.rawValue,"\(pet.name) expected \(clip) actual \(pose.expressionClip)")
                    skins.insert(skin(pose))
                }
            }
            verify(skins.count >= 3,"\(pet.name) frozen \(clip) frames \(skins.count)")
            verify(abs(atan2(sin(yaw-pose.yaw),cos(yaw-pose.yaw)))<0.04,"angle \(pose.yaw) expected \(yaw)")
        }
        for n in 1...hz {
            t+=dt
            let side=sample(pet,p,t,false,left:n%2==0)
            verify(side.expressionClip==Clip.idle.rawValue,"side switch generated speed")
        }
        let r=sample(pet,p,t+dt,true,reduced:true)
        let b=sample(pet,CGPoint(x:200,y:-490),t+2*dt,true,reduced:true)
        verify(skin(r)==skin(b) && r.yaw==b.yaw,"reduced motion")
        let fresh=sample(pet,p,t+3*dt)
        let stale=sample(pet,CGPoint(x:440,y:-103),t+3*dt+0.5)
        let reverse=sample(pet,p,0.4)
        verify(skin(fresh)==skin(stale) && skin(stale)==skin(reverse),"expired context")
        if pet.name=="Shadow" { print("Hz",hz,"max turn",peak) }
    }
    static func checkOwnership(_ url:URL) {
        let dog=actor(url,"Biscuit")
        weak var seen:CatModel?
        do {
            let cat=actor(url,"Shadow")
            let mixed=CatModel(cat,finish:PetFinish(),trim:nil,actor:dog,imported:nil)
            seen=mixed
            let p=sample(mixed,.zero,50)
            verify(skin(p)==skin(dog.portrait(.idle,phase:0,yaw:0.57,size:66)),"custom actor")
        }
        verify(seen != nil,"borrowed handle lost its owner")
        let f=sample(dog,.zero,50.01)
        verify(seen==nil && f.expressionClip==Clip.idle.rawValue,"stale owner")
        motion.reset()
    }
    static func pictures(_ url:URL) throws {
        let renderer=CatRenderer.shared!
        let target=renderer.canvas(wide:320,high:320)!
        var minClear=Double.infinity, maxRad=0.0
        let area=CGRect(x:0,y:0,width:1200,height:780)
        let idle=CGPoint(x:600,y:390)
        let high=CGPoint(x:600,y:710)
        let top=PointerGuide.selectionPosition(at:idle,in:area,size:66,dragStart:nil,cursorRadius:4.5)!
        let bottom=PointerGuide.selectionPosition(at:high,in:area,size:66,dragStart:nil,cursorRadius:4.5)!
        verify(top.y>idle.y && bottom.y<high.y,"wrong side chosen")
        let up=abs(top.x-idle.x),down=abs(bottom.x-high.x)
        let pressed=PointerGuide.selectionPosition(at:idle,in:area,size:66,dragStart:.zero,cursorRadius:4.5)!
        let reach=pressed.y-idle.y
        verify(reach>50 && reach<64,"unbounded drag")
        let files=try FileManager.default.contentsOfDirectory(at:url,includingPropertiesForKeys:nil).filter{$0.pathExtension=="cat"}.sorted{$0.path<$1.path}
        for file in files {
            let name=file.deletingPathExtension().lastPathComponent
            let pet=actor(url,name)
            motion.reset()
            var point=CGPoint(x:0,y:0)
            for tick in 0...287 {
                let step=tick/48
                let move=[(0.0,0.0),(1.3,0),(-7,1.1),(0.9,-0.8),(0,0),(0,0)][step]
                point.x+=move.0;point.y+=move.1
                let p=sample(pet,point,1+Double(tick)/60,step>=2 && step<=4)
                if tick%12 != 11 { continue }
                precondition(renderer.draw(pet,p,on:target,root:CGPoint(x:160,y:160+0.31*132),pixels:2,outline:true))
                let image=CatRenderer.image(target)!
                let data=image.dataProvider!.data!,bytes=CFDataGetBytePtr(data)!
                for j in stride(from:0,to:320,by:2) {
                    for i in stride(from:0,to:320,by:2) where bytes[j*image.bytesPerRow+4*i+3]>90 {
                        let x=abs(Double(i-160)/2),y=abs(Double(j-160)/2)
                        // The bitmap starts at the top. The lower half faces the
                        // pointer when the pet stands above it. Check both mirrors.
                        let d=j>=160 ? up : down
                        let clearance=hypot(x-d,y-d)
                        let dragged=min(reach-x,reach-y)
                        minClear=min(minClear,clearance,dragged)
                        maxRad=max(maxRad,max(x,y))
                    }
                }
                rendered+=1
            }
        }
        print("Metal frames",rendered,"nominal hotspot min clearance",minClear,"max axis extent",maxRad)
        verify(minClear>5.5,"overlapped cursor rim")
        print(files.count, "bodies swept")
    }
    static func main()throws {
        let dir=URL(fileURLWithPath:CommandLine.arguments.dropFirst().first ?? "Assets/Cats")
        checkOwnership(dir)
        let files=try FileManager.default.contentsOfDirectory(at:dir,includingPropertiesForKeys:nil).filter{$0.pathExtension=="cat"}.sorted{$0.path<$1.path}
        verify(files.count==118,"catalog count")
        for file in files {
            let name=file.deletingPathExtension().lastPathComponent
            let a=actor(dir,name)
            for hz in [30,60,120] {checkMoves(a,hz)}
        }
        try pictures(dir)
        print("PASS",checks,"checks",poses,"poses")
    }
}
