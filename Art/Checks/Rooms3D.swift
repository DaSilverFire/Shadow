import AppKit
import ImageIO
import ShadowCore
@testable import ShadowMac

/// Test the actual camera crops and portrait renderer with no screen access or cursor lease.
@main @MainActor enum Rooms3D {
    static let colors = CGColorSpace(name:CGColorSpace.sRGB)!
    static func canvas(_ w:Int,_ h:Int) -> CGContext {
        let c = CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:w*4,space:colors,
                          bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.translateBy(x:0,y:CGFloat(h))
        c.scaleBy(x:1,y:-1)
        return c
    }
    static func pixels(_ c:CGContext) -> [UInt8] {
        let buffer = c.data!.assumingMemoryBound(to:UInt8.self)
        return Array(UnsafeBufferPointer(start:buffer,count:c.bytesPerRow*c.height))
    }
    static func checkOpaque(_ c:CGContext) {
        let data=pixels(c)
        let holes = stride(from:3,to:data.count,by:4).filter { data[$0] != 255 }
        if let first = holes.first {
            print("Incomplete coverage", c.width, c.height, holes.count,
                  first/4%c.width, first/4/c.width, data[first], "minimum",holes.map { data[$0] }.min()!)
        }
        precondition(holes.isEmpty)
    }
    static func measure(_ frame: CGRect,_ scene:PlayScene,_ night:Bool) -> [UInt8] {
        let c=canvas(Int(frame.width),Int(frame.height))
        precondition(RoomPlates.landscape(scene,night:night,in:frame,on:c))
        checkOpaque(c)
        return pixels(c)
    }
    /// Send an event only to the test view. A dock anchor may move the pet on entry
    /// but must never substitute for a real mouse position once the user starts playing.
    static func entry(_ model: CatModel, size: CGSize, diameter: Double) {
        let rect = CGRect(origin:CGPoint(x:-18000,y:-12000),size:size)
        let w = NSPanel(contentRect:rect,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        w.isReleasedWhenClosed = false
        w.ignoresMouseEvents = true
        w.alphaValue = 0
        let view = PlayView(album:CatAlbum(model),sounds:Soundboard())
        w.contentView = view
        w.orderBack(nil)
        defer { view.stop(); w.contentView = nil; w.close() }
        view.useRoom(PlayControls(reset:0,call:0,volume:0,event:{ _ in }))
        var options = sc_defaults()
        options.size = diameter
        view.configure(options,command:nil,audible:false,running:true,reducedMotion:true)
        let stage = view.subviews.compactMap { $0 as? StageView }.first!
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.24))
        let y = (size.height-stage.root.y)/size.height
        print("Initial floor",model.name,Int(size.width),Int(size.height),diameter,y)
        precondition(y>0.62 && y<0.96)
        let dest = CGPoint(x:size.width*0.27,y:size.height*0.56)
        let move = NSEvent.mouseEvent(with:.mouseMoved,location:dest,modifierFlags:[],
            timestamp:ProcessInfo.processInfo.systemUptime,windowNumber:w.windowNumber,
            context:nil,eventNumber:1,clickCount:0,pressure:0)!
        view.mouseMoved(with:move)
        let deadline = ProcessInfo.processInfo.systemUptime + 3
        while hypot(stage.root.x-dest.x,stage.root.y-dest.y) > diameter*0.90 {
            precondition(ProcessInfo.processInfo.systemUptime < deadline,"First pointer move was ignored")
            RunLoop.main.run(until:Date(timeIntervalSinceNow:0.02))
        }
    }

    static func checkStart(_ files:URL) {
        for (w,h) in [(380,402),(704,448),(944,448),(1360,448),(1600,424),(2048,300)] {
            let frame=CGRect(x:0,y:0,width:w,height:h)
            let camera=max(Double(w)/3.2,Double(h))
            for size in [46.0,72,108,152,194] {
                let start=PlayView.startingPoint(in:frame,size:size)
                let floor=min(Double(h)*0.88,Double(h)/2+camera*0.26)
                precondition(abs(frame.height-start.y-floor)<0.001)
                precondition(abs(start.x+0.24*size-frame.midX)<0.001)
            }
        }
        entry(CatModel(url:files.appendingPathComponent("Biscuit.cat"))!,size:CGSize(width:380,height:402),diameter:46)
        entry(CatModel(url:files.appendingPathComponent("Shadow.cat"))!,size:CGSize(width:862,height:409),diameter:108)
        entry(CatModel(url:files.appendingPathComponent("Clover.cat"))!,size:CGSize(width:1440,height:380),diameter:72)
        print("30 initial anchor cases and three live first movements passed.")
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout,nil)
        let root=URL(fileURLWithPath:CommandLine.arguments[1])
        let files=URL(fileURLWithPath:CommandLine.arguments[2])
        try FileManager.default.createDirectory(at:root,withIntermediateDirectories:true)
        func save(_ image:CGImage,_ name:String) throws {
            try PhotoLens.png(image)!.write(to:root.appendingPathComponent(name+".png"))
        }
        checkStart(files)
        for name in RoomPlates.catalog {
            let image = CGImageSourceCreateWithURL(RoomPlates.folder.appendingPathComponent(name) as CFURL,nil)!
            let props = CGImageSourceCopyPropertiesAtIndex(image,0,nil) as! [CFString:Any]
            let small = name.hasPrefix("accents")
            precondition(props[kCGImagePropertyPixelHeight] as? Int == (small ? 520 : 1200))
            precondition(props[kCGImagePropertyPixelWidth] as? Int == (small ? 832 : name.hasPrefix("alcove") ? 1920 : 3840))
        }
        let renderer=CatRenderer.shared!
        let pets=["Shadow","Cocoa","Dottie","Dahlia","Mint","Chips","Briar","Luna","Puddle","Chili"]
        let size=CGRect(x:0,y:0,width:752,height:408)
        let gallery=canvas(1540,2112)
        gallery.setFillColor(CGColor(srgbRed:0.135,green:0.106,blue:0.16,alpha:1))
        gallery.fill(CGRect(x:0,y:0,width:1540,height:2112))
        let views=canvas(1276,1220)
        var reference=[Data]()
        var count=0
        for (row,scene) in PlayScene.allCases.enumerated() {
            for night in [false,true] {
                try autoreleasepool {
                    for (width,height) in [(380,402),(704,448),(944,448),(1360,448),(1600,424)] {
                        let rect=CGRect(x:0,y:0,width:width,height:height)
                        let data=measure(rect,scene,night)
                        if width == 380 {
                            let digest=Data(data)
                            precondition(!reference.contains(digest),scene.rawValue)
                            reference.append(digest)
                        }
                    }
                    let raw = RoomPlates.image(scene.rawValue,night:night,height:400)!
                    precondition(raw === RoomPlates.image(scene.rawValue,night:night,height:400))
                    let c = canvas(752,408)
                    RoomPainter(c:c,w:size.width,h:size.height,night:night).draw(scene)
                    let pet = CatModel(url:files.appendingPathComponent(pets[count]+".cat"))!
                    let target=renderer.canvas(wide:752,high:408)!
                    var pose=SCPortrait()
                    let trick=Int32((count+1)%8+1)
                    sc_model_trick(pet.motionHandle,trick,sc_trick_peak(trick),night ? -1:1,0.07,
                                   night ? -0.25:0.21,pet.longEars ? 144:165,&pose)
                    precondition(renderer.draw(pet,pose,on:target,root:CGPoint(x:349,y:318),pixels:1,outline:night))
                    RoomPlates.paint(CatRenderer.image(target)!,in:size,on:c)
                    let image=c.makeImage()!
                    let id=scene.rawValue+(night ? "-night":"-day")
                    try save(image,id)
                    let rect=size.offsetBy(dx:night ? 776:12,dy:CGFloat(12+row*420))
                    gallery.saveGState()
                    gallery.addPath(CGPath(roundedRect:rect,cornerWidth:24,cornerHeight:24,transform:nil))
                    gallery.clip()
                    RoomPlates.paint(image,in:rect,on:gallery)
                    gallery.restoreGState()

                    let room=canvas(640,400)
                    precondition(RoomPlates.alcove(scene,night:night,in:CGRect(x:0,y:0,width:640,height:400),on:room))
                    checkOpaque(room)
                    if (1...2).contains(row) || row==4 {
                        let n=[1,2,4].firstIndex(of:row)!
                        RoomPlates.paint(room.makeImage()!,in:CGRect(x:night ? 644:0,y:n*412,width:632,height:396),on:views)
                    }
                    count+=1
                    print("Checked",id,"with",pet.name)
                }
            }
        }
        precondition(count==10 && reference.count==10)
        try save(gallery.makeImage()!,"Rooms")
        try save(views.makeImage()!,"Windows")
        print("Verified",RoomPlates.catalog.count,"room resources, 50 landscape crops, 10 window composites and 10 posed pets.")
    }
}
