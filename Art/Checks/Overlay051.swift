import AppKit
import IOSurface
import Metal
import ShadowCore
@testable import ShadowMac

/// Draw to a real, private layer tree. Only inspect this test's own finished
/// BGRA surfaces. No accessibility, event tap, screen capture or cursor lease.
@main @MainActor enum Overlay051 {
    static func main() {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let folder = URL(fileURLWithPath:CommandLine.arguments[1])
        let pets = ["Shadow","Biscuit","Frankie","Clover"].map {
            CatModel(url:folder.appendingPathComponent($0+".cat"))!
        }
        let view = CatView(frame:CGRect(x:0,y:0,width:1024,height:840))
        view.followsPointer = true
        var last: IOSurface?
        var worst = 0.0, calls = [Double](), shown = 0, black = 0, blank = 0
        var lastChange = 0, longest = 0, checks = 0
        let born = CACurrentMediaTime()
        var pool = Set<UInt32>()
        func inspect(_ tick:Int) {
            guard let page = view.layer?.sublayers?.first, let buffer = page.contents as? IOSurface else { return }
            if buffer === last { return }
            last = buffer
            pool.insert(IOSurfaceGetID(buffer))
            if tick > 30 { longest = max(longest,tick-lastChange) }
            lastChange = tick
            shown += 1
            guard IOSurfaceLock(buffer,.readOnly,nil)==0 else { fatalError("Unable to lock") }
            defer { IOSurfaceUnlock(buffer,.readOnly,nil) }
            let w = IOSurfaceGetWidth(buffer), h = IOSurfaceGetHeight(buffer)
            let row = IOSurfaceGetBytesPerRow(buffer)
            let bytes = IOSurfaceGetBaseAddress(buffer).assumingMemoryBound(to: UInt8.self)
            var full = 0, invisible = 0, samples = 0
            for y in stride(from: 0,to:h,by:4) {
                for x in stride(from: 0,to:w,by:4) {
                    let offset = row * y + 4 * x
                    let alpha = bytes[offset+3]
                    if alpha>250 && bytes[offset]<12 && bytes[offset+1]<12 && bytes[offset+2]<12 { full += 1 }
                    if alpha<2 { invisible += 1 }
                    samples += 1
                }
            }
            if full * 10 > 8 * samples || invisible < samples/10 { black += 1 }
            if invisible == samples { blank += 1 }
            checks += 1
        }
        for i in 0..<720 {
            autoreleasepool {
                let model = pets[(i/90)%pets.count]
                let root = CGPoint(x: 480+230*sin(Double(i)/27), y: 410+90*cos(Double(i)/18))
                let clip:Clip = [.run,.walk,.idle,.sleep][(i/48)%4]
                let tile = [80.0,120,200,96,106,240][(i/40)%6]
                let pose = model.portrait(clip,phase:Double(i%45)/45,yaw:sin(Double(i)/30)*3.1,size:tile)
                if i%109 == 0 { view.rest(); last = nil }
                if i%13 == 0 { view.artTool = Int32((i/13)%3) }
                let begin = CACurrentMediaTime()
                _ = view.show(model,pose,at:root)
                let elapsed = 1000*(CACurrentMediaTime()-begin)
                if i>15 { calls.append(elapsed);worst=max(worst,elapsed) }
                CATransaction.flush()
                RunLoop.main.run(until:Date(timeIntervalSinceNow:0.006))
                inspect(i)
            }
        }
        // Hold this process's command queue behind a gate. No display
        // capture, artificial system input or window-server suspension.
        RunLoop.main.run(until:Date(timeIntervalSinceNow:0.15))
        let studio = CatRenderer.shared!
        let gate = studio.device.makeSharedEvent()!
        let cmd = studio.queue.makeCommandBuffer()!
        let page = view.layer!.sublayers!.first!
        let surface = page.contents as! IOSurface
        let fixed = page.position
        let pose = pets[3].portrait(.walk,phase:0.32,yaw:0.5,size:240)
        cmd.encodeWaitForEvent(gate,value:1)
        cmd.commit()
        DispatchQueue.global().asyncAfter(deadline:.now()+1.5) { gate.signaledValue = 1 }
        let held = CACurrentMediaTime()
        let start = CGPoint(x:450,y:340)
        var first = CGPoint.zero
        for step in 0..<24 {
            let root = CGPoint(x:start.x+Double(step)*3.25,y:start.y+Double(step)*1.75)
            if step == 7 {view.artTool = view.artTool == 1 ? 2:1}
            _ = view.show(pets[3],pose,at:root)
            if step == 0 {first = page.position}
            precondition((page.contents as AnyObject?) === surface && page.position != fixed)
            precondition(abs((page.position.x-first.x)-3.25*Double(step))<0.001)
            precondition(abs((page.position.y-first.y)-1.75*Double(step))<0.001)
            RunLoop.main.run(until:Date(timeIntervalSinceNow:0.009))
        }
        precondition(gate.signaledValue == 0)
        let gateTime = CACurrentMediaTime()-held
        gate.signaledValue = 1
        RunLoop.main.run(until:Date(timeIntervalSinceNow:0.20))
        precondition((page.contents as AnyObject?) !== surface)
        print(String(format:"24/24 subpixel position changes retained the prior frame through a %.0f ms GPU pause and tool change. A new pose appeared on recovery.",1000*gateTime))
        view.clear()
        RunLoop.main.run(until:Date(timeIntervalSinceNow:0.12))
        precondition(view.layer?.sublayers?.first?.contents == nil && view.isEmpty)
        calls.sort()
        print("Live ticks 720, presented \(shown), checked \(checks), black \(black), empty \(blank), longest unchanged interval \(longest) ticks, surfaces \(pool.count)")
        print(String(format:"P50 %.3f ms, P95 %.3f ms, P99 %.3f ms, max %.3f ms, wall %.2f s",calls[calls.count/2],calls[calls.count*95/100],calls[calls.count*99/100],worst,CACurrentMediaTime()-born))
        precondition(shown > 140 && black == 0 && blank == 0)
    }
}
