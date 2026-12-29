import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// Use Art/Creator/Workshop or Art/Creator/Faces as the argument. Pipe 1440x810 BGRA at 48 fps to ffmpeg.
@main @MainActor enum WorkshopReel {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source=URL(fileURLWithPath:CommandLine.arguments[1])
        let faces=source.lastPathComponent=="Faces"
        let names=faces ? ["Solstice","Truffle","Sorbet"]:["Eclipse","Valentine","Stardust"]
        let labels=faces ? ["Hand-drawn expressions","Sculpted features","Ink and 3D eyes"]:["Moon & freckles","Heart & backpack","Star & glasses"]
        let pets=try names.map { name in
            try PetFile.read(source.appendingPathComponent(name+".shadowpet"),starting:.cat).draft().model
        }
        let engines=(0..<3).map { sc_create(UInt64(52+$0))! }
        for i in 0..<3 {sc_use_model(engines[i],pets[i].motionHandle)}
        defer { for engine in engines {sc_destroy(engine)} }
        let renderer=CatRenderer.shared!
        let layer=renderer.canvas(wide:450,high:450)!
        let context=CGContext(data:nil,width:1440,height:810,bitsPerComponent:8,bytesPerRow:1440*4,
            space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)!
        func ink(_ hex:Int)->CGColor {
            CGColor(srgbRed:CGFloat(hex>>16)/255,green:CGFloat(hex>>8 & 255)/255,blue:CGFloat(hex & 255)/255,alpha:1)
        }
        func label(_ text:String,x:Double,y:Double,size:Double,weight:NSFont.Weight,color:Int) {
            let font=NSFont.systemFont(ofSize:size,weight:weight)
            let face=font.fontDescriptor.withDesign(.rounded).flatMap{NSFont(descriptor:$0,size:size)} ?? font
            let line=CTLineCreateWithAttributedString(NSAttributedString(string:text,attributes:[
                .font:face,.foregroundColor:NSColor(cgColor:ink(color))!]))
            context.textPosition=CGPoint(x:x-CTLineGetTypographicBounds(line,nil,nil,nil)/2,y:y)
            CTLineDraw(line,context)
        }
        let scenes:[(Clip,Double,Double)]=faces ? [
            (.idle,1.8,0),(.meow,1.5,0.17),(.purr,2.2,-0.44),(.listen,1.8,0.54),
            (.walk,1.8,1.12),(.both,1.45,-0.24),(.sleep,2.1,0.22),(.wake,1.45,0)
        ]:[(.idle,1.6,0),(.walk,2,-1.24),(.run,1.9,-1.64),(.listen,1.7,-3.4),
            (.meow,1.8,-5.59),(.both,1.45,-6.45),(.sleep,2,-6.7),(.wake,1.6,-6.28)]
        let hues=[0xffdf96,0xffc5b5,0xcddcf7]
        // Open on the faces, then pull back for the walk. Move the actual
        // portrait camera and keep a little head bob inside the close shot.
        func ease(_ x:Double) -> Double {let t=max(0,min(x,1));return t*t*(3-2*t)}
        var previous=0.0,frame=0
        for (clip,length,direction) in scenes {
            for tick in 0..<Int((48*length).rounded()) {
                autoreleasepool {
                    let sec=Double(tick)/48
                    let q=min(1,sec/min(length,1.2))
                    let heading=previous+(direction-previous)*q*q*(3-2*q)
                    context.setFillColor(ink(0x292332));context.fill(CGRect(x:0,y:0,width:1440,height:810))
                    label("SHADOW    /    0.5.2",x:720,y:747,size:22,weight:.heavy,color:0xffcf69)
                    label(faces ? "Faces in motion":"Made in Workshop",x:720,y:675,size:56,weight:.heavy,color:0xfff5e7)
                    for i in 0..<3 {
                        let x=30+i*465
                        let card=CGRect(x:x,y:51,width:450,height:570)
                        context.setFillColor(ink(hues[i]))
                        context.addPath(CGPath(roundedRect:card,cornerWidth:36,cornerHeight:36,transform:nil))
                        context.fillPath()
                        let pet=pets[i]
                        let elapsed=sec / clip.seconds
                        let at=clip == .walk || clip == .run ? elapsed.truncatingRemainder(dividingBy:1) : min(0.999,sec/length)
                        var options=sc_defaults()
                        let span=pet.portrait(.idle,phase:0,yaw:0,size:100).span
                        let time=Double(frame)/48
                        let near=faces ? 1-ease((time-5.4)/1.5) : 0
                        options.size=450*((pet.longEars ? 20.7 : 22.2)+near*28.5)/span
                        _=sc_act(engines[i],options,clip.rawValue,at,SCPoint(),heading,1+Double(frame)/48)
                        var pose=SCPortrait()
                        sc_portrait(engines[i],&pose)
                        let focus=CGPoint(x:225-near*pose.head.x*0.87,
                                          y:351+near*(239-pose.head.y-351))
                        precondition(renderer.draw(pet,pose,on:layer,root:focus,pixels:1,outline:false))
                        context.saveGState()
                        context.addPath(CGPath(roundedRect:card,cornerWidth:36,cornerHeight:36,transform:nil))
                        context.clip()
                        context.draw(CatRenderer.image(layer)!,in:CGRect(x:x,y:163,width:450,height:450))
                        context.restoreGState()
                        label(names[i],x:Double(x+225),y:123,size:36,weight:.heavy,color:0x312534)
                        label(labels[i],x:Double(x+225),y:87,size:21,weight:.semibold,color:0x5b4451)
                    }
                    FileHandle.standardOutput.write(Data(bytesNoCopy:context.data!,count:1440*810*4,deallocator:.none))
                    frame+=1
                }
            }
            previous=direction
        }
    }
}
