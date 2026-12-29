import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// Pairs of performers, each driven by its own rig sample and a common camera.
/// Write BGRA video frames to stdout. Diagnostics always go to stderr.
@main @MainActor enum HearthReel {
    struct Pair {
        var lead:String
        var friend:String
        var scene:PlayScene
        var night:Bool
        var id:Int32
        init(_ lead:String,_ friend:String,_ scene:PlayScene,_ night:Bool,_ id:Int32){
            self.lead=lead;self.friend=friend;self.scene=scene;self.night=night;self.id=id
        }
    }
    static let tricks = [
        Pair("Shadow","Dahlia",.sunroom,true,1),
        Pair("Dottie","Scout",.orchard,false,2),
        Pair("Flint","Briar",.alpine,false,3),
        Pair("Chili","Puddle",.pond,true,4),
        Pair("Luna","Toast",.coast,false,5),
        Pair("Mint","Chips",.sunroom,false,6),
        Pair("Cocoa","Plum",.alpine,true,7),
        Pair("Bramble","Orson",.pond,false,8),
        Pair("Shadow","Toffee",.coast,true,5)
    ]
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root=URL(fileURLWithPath:CommandLine.arguments[1])
        let drawing = CommandLine.arguments.contains("--drawing")
        let custom = CommandLine.arguments.contains("--custom")
        let cast = custom ? [
            Pair("Shadow","Tea Cake",.sunroom,false,0),
            Pair("Biscuit","Sea Glass",.pond,false,0),
            Pair("Atlas","Night Sky",.orchard,true,0),
            Pair("Frankie","Honey Bun",.coast,true,0)
        ] : drawing ? [
            Pair("Shadow","Biscuit",.sunroom,false,Clip.idle.rawValue),
            Pair("Clover","Frankie",.pond,false,Clip.sit.rawValue),
            Pair("Dahlia","Scout",.orchard,true,Clip.listen.rawValue),
            Pair("Shadow","Dottie",.coast,true,Clip.idle.rawValue)
        ] : tricks
        let w=1280,h=720, fps=30.0
        let space=CGColorSpace(name:CGColorSpace.sRGB)!
        let format = CGBitmapInfo.byteOrder32Little.rawValue | CGImageAlphaInfo.premultipliedFirst.rawValue
        func frame()->CGContext {
            CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:4*w,space:space,bitmapInfo:format)!
        }
        let renderer=CatRenderer.shared!
        let tile=renderer.canvas(wide:800,high:650)!
        let box=CGRect(x:0,y:0,width:w,height:h)
        let c=frame()
        func color(_ hex:Int,_ opacity:Double=1)->CGColor {
            CGColor(srgbRed:Double(hex>>16&255)/255,green:Double(hex>>8&255)/255,
                    blue:Double(hex&255)/255,alpha:opacity)
        }
        func tag(_ title:String,_ px:Double,_ x:Double,_ y:Double,_ ink:Int,_ paper:Int) {
            let base=NSFont.systemFont(ofSize:px,weight:.heavy).fontDescriptor
            let str=NSAttributedString(string:title,attributes:[
                .font:NSFont(descriptor:base.withDesign(.rounded) ?? base,size:px)!,
                .foregroundColor:NSColor(cgColor:color(ink))!])
            let line=CTLineCreateWithAttributedString(str)
            let span=CTLineGetTypographicBounds(line,nil,nil,nil)
            let h=px*1.63
            let rect=CGRect(x:x-span/2-px*0.59,y:y-h/2,width:span+px*1.18,height:h)
            c.setFillColor(color(0x171322,0.14))
            c.addPath(CGPath(roundedRect:rect.offsetBy(dx:0,dy:-4),cornerWidth:18,cornerHeight:18,transform:nil))
            c.fillPath()
            c.setFillColor(color(paper))
            c.addPath(CGPath(roundedRect:rect,cornerWidth:18,cornerHeight:18,transform:nil))
            c.fillPath()
            c.textMatrix = .identity
            c.textPosition=CGPoint(x:x-span/2,y:y-px*0.34)
            CTLineDraw(line,c)
        }
        var previous:CGImage?
        var count=0
        for (n,show) in cast.enumerated() {
            let players = try [show.lead,show.friend].map { name -> CatModel in
                if custom && name == show.friend {
                    let recipe = URL(fileURLWithPath:"Art/Creator/CustomStudio/" + name + ".shadowpet")
                    let file = try JSONDecoder().decode(PetFile.self,from:Data(contentsOf:recipe))
                    precondition(file.template == show.lead && file.name == name)
                    return try file.draft().model
                }
                return CatModel(url:root.appendingPathComponent(name+".cat"))!
            }
            let back=frame()
            back.translateBy(x:0,y:720)
            let s=720.0/448
            back.scaleBy(x:s,y:-s)
            let painter=RoomPainter(c:back,w:1280/s,h:448,night:show.night)
            painter.draw(show.scene)
            let picture=back.makeImage()!
            let duration = custom ? 4.0 : drawing ? 3.6 : sc_trick_seconds(show.id)
            let frames = custom || drawing ? Int(duration*fps) : Int(ceil((duration+1.02)*fps))
            for idx in 0..<frames {
                autoreleasepool {
                    c.draw(picture,in:box)
                    let t=Double(idx)/fps
                    for (j,model) in players.enumerated() {
                        let lead = j==0 ? -1.0 : 1.0
                        let brush = (n+j)%2 == 0
                        var pose = SCPortrait()
                        if custom {
                            let delay = j == 0 ? 0.0 : 0.24
                            let lift = min(1,max(0,(t-1.18-delay)/0.56))
                            let settle = min(1,max(0,(t-2.74-delay)/0.36))
                            let yaw = -lead * (0.92 - 0.88 * min(1,max(0,0.5-0.5*cos(Double.pi*min(t/1.84,1)))))
                                - 0.39 * (1-cos(Double.pi*max(0,(t-2.61)/1.39)))
                            sc_model_beans(model.motionHandle,lift-settle,yaw,320,&pose)
                        } else if drawing {
                            let clip = Clip(rawValue:show.id)!
                            let turn = -lead * (0.09 + 0.47*sin(2*Double.pi*t/duration + Double(j)*0.46))
                            let extent = model.longEars ? 293.0 : 315.0
                            let time = clip == .idle ? (t/clip.seconds+Double(j)*0.22).truncatingRemainder(dividingBy:1)
                                : min(0.98,t/duration)
                            pose = model.portrait(clip,phase:time,yaw:turn,size:extent)
                        } else {
                            let delay = j==0 ? 0.28 : 0.59
                            let time = min(1,max(0,(t-delay)/duration))
                            let turn = -lead * (0.38+0.045*sin(2*t))
                            let extent = model.longEars ? 275.0 : 311
                            sc_model_trick(model.motionHandle,show.id,time,lead,(0.09+t/5.2).truncatingRemainder(dividingBy:1),turn,extent,&pose)
                        }
                        let left=j==0
                        let root=CGPoint(x:left ? 413:387,y:504)
                        let tool: Int32 = drawing ? (brush ? 1 : 2) : 0
                        precondition(renderer.draw(model,pose,on:tile,root:root,pixels:1,outline:show.night,artTool:tool))
                        c.draw(CatRenderer.image(tile)!,in:CGRect(x:480*j,y:36,width:800,height:650))
                        var label = left ? show.lead : show.friend
                        if drawing { label += brush ? "  ·  Brush" : "  ·  Pencil" }
                        tag(label,drawing ? 27 : 31,left ? 400:880,65,0x342537,0xfff7df)
                    }
                    let caption = custom ? "Custom Studio" : drawing ? "Drawing tools" : n == cast.count-1 ? "Shadow 0.5  ·  Studio" : String(cString:sc_trick_name(show.id))
                    tag(caption,drawing ? 36 : 39,640,645,0x342537,0xffd45e)
                    if !drawing && !custom && n != cast.count-1 {tag(String(format:"%02d / 08",n+1),20,80,646,0xfff5de,0x31253d)}
                    if idx<9, let prior=previous {
                        c.saveGState()
                        c.setAlpha(0.5+0.5*cos(Double(idx+1)*Double.pi/9))
                        c.draw(prior,in:box)
                        c.restoreGState()
                    } else if idx==frames-1 { previous=c.makeImage() }
                    FileHandle.standardOutput.write(Data(bytesNoCopy:c.data!,count:w*h*4,deallocator:.none))
                }
                count+=1
            }
            FileHandle.standardError.write(Data("\(show.lead) and \(show.friend) · \(count) frames\n".utf8))
        }
    }
}
