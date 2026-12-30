// Run inside an isolated, accessory-only test bundle with the starter pets.
// All events go directly to an offscreen view. No global input or audio.
import AppKit
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main @MainActor enum MovePracticeChecks {
    static func main() {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout,nil)
        let base=Bundle.main.resourceURL!.appendingPathComponent("Cats")
        let box=NSRect(x:-30000,y:-22000,width:680,height:250)
        let host=NSPanel(contentRect:box,styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        host.isReleasedWhenClosed=false
        host.ignoresMouseEvents=true
        defer {host.close()}
        let view=MovePad(frame:NSRect(origin:.zero,size:box.size))
        host.contentView=view
        var time=500.0
        func tick() {
            time+=1.0/60
            view.drawFrame(time)
        }
        func button(_ kind:NSEvent.EventType,_ x:Double) {
            let event=NSEvent.mouseEvent(with:kind,location:NSPoint(x:x,y:92),modifierFlags:[],timestamp:time,
                windowNumber:host.windowNumber,context:nil,eventNumber:1,clickCount:1,pressure:kind == .leftMouseUp ? 0 : 1)!
            switch kind {
            case .leftMouseDown: view.mouseDown(with:event)
            case .leftMouseDragged: view.mouseDragged(with:event)
            default: view.mouseUp(with:event)
            }
        }
        func scroll(_ amount:Int32) {
            let raw=CGEvent(scrollWheelEvent2Source:nil,units:.pixel,wheelCount:1,wheel1:amount,wheel2:0,wheel3:0)!
            view.scrollWheel(with:NSEvent(cgEvent:raw)!)
        }
        precondition(MoveDemo.names == ["Hang on","Belly slide","Low tug","Two paws"])
        precondition(MoveDemo.roll == Int(SCDragCount.rawValue))
        var runs=0
        for name in ["Shadow","Biscuit"] {
            let model=CatModel(url:base.appendingPathComponent(name+".cat"))!
            for (w,h) in [(344,236),(706,258),(806,298)] {
                host.setContentSize(NSSize(width:w,height:h))
                view.frame=NSRect(x:0,y:0,width:w,height:h)
                let canvas=MoveCanvas(model:model,style:DotStyle(),running:true,cue:nil,changed:{_ in})
                view.configure(canvas)
                for n in [0,1,2,3,MoveDemo.roll,MoveDemo.roll] {
                    let command=MoveCanvas(model:model,style:DotStyle(),running:true,cue:MoveDemo(index:n),changed:{_ in})
                    view.configure(command)
                    var counts=[Int:Int]()
                    for step in 0..<(n==MoveDemo.roll ? 440 : 222) {
                        if step==61 { view.configure(command) }
                        tick()
                        counts[view.playing,default:0]+=1
                    }
                    print(name,w,n,counts)
                    precondition((counts[n] ?? 0)>84)
                    if n==MoveDemo.roll { precondition((counts[MoveDemo.dizzy] ?? 0)>70) }
                    precondition(view.playing == -1)
                    runs+=1
                }
                var styles=Set<Int>()
                for _ in MoveDemo.names.indices {
                    button(.leftMouseDown,60)
                    tick()
                    for i in 1...74 {
                        button(.leftMouseDragged,60+Double(i)*2.2)
                        tick()
                    }
                    precondition(view.playing>=0 && view.playing<MoveDemo.roll && view.grip>0.9)
                    styles.insert(view.playing)
                    button(.leftMouseUp,222)
                    for _ in 0..<48 {tick()}
                    precondition(view.playing == -1 && view.grip == 0)
                }
                precondition(styles.count==MoveDemo.names.count)
                for _ in 0..<195 { scroll(-18); tick() }
                precondition(view.playing == MoveDemo.roll)
                var dizzy=0
                for _ in 0..<210 { tick();if view.playing == MoveDemo.dizzy {dizzy+=1} }
                precondition(dizzy>70 && view.playing == -1)
                view.configure(MoveCanvas(model:model,style:DotStyle(),running:true,cue:MoveDemo(index:MoveDemo.roll),changed:{_ in}))
                for _ in 0..<47 {tick()}
                precondition(view.playing == MoveDemo.roll)
                button(.leftMouseDown,64)
                for i in 0..<37 { button(.leftMouseDragged,64+Double(i)*1.7); tick() }
                precondition(view.grip>0.75 && view.playing>=0 && view.playing<MoveDemo.roll)
                button(.leftMouseUp,128)
                for _ in 0..<50 {tick()}
                view.stop()
                let prior=view.frames
                tick()
                precondition(prior==view.frames && !host.isVisible && !NSApp.isActive)
            }
        }
        print("PASS",runs,"demos, 24 mouse drags, six rolls, six interruptions,",view.frames,"ticks")
    }
}
