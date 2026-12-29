import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// A native, offscreen pose comparison. Render with the same lenses as the live editor.
@main @MainActor enum WildcatGallery {
    struct Pet {
        let name, species: String
        let paper, accent: Int
        let swatches: [Int]
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root = URL(fileURLWithPath:CommandLine.arguments[1])
        let file = URL(fileURLWithPath:CommandLine.arguments[2])
        let small = CommandLine.arguments.contains("--small-pets")
        let lineup = small ? [
            Pet(name:"Noodle",species:"Ferret",paper:0xffeed1,accent:0x925428,swatches:[0xac835d,0x402a2a,0xfff2ce]),
            Pet(name:"Hazel",species:"Squirrel",paper:0xe3f1dc,accent:0x586e40,swatches:[0xc45423,0x713021,0xffe2b5]),
            Pet(name:"Nibbles",species:"Hamster",paper:0xffdfc9,accent:0x973b2a,swatches:[0xda8c41,0x83402c,0xfff1da]),
            Pet(name:"Crumble",species:"Guinea pig",paper:0xe4eff9,accent:0x3f638c,swatches:[0xbc662f,0x332832,0xffeedd])
        ] : [
            Pet(name:"Sola",species:"Tiger",paper:0xffeed1,accent:0xa94c18,swatches:[0xf29338,0x342230,0xfff5dd]),
            Pet(name:"Lumi",species:"Snow leopard",paper:0xe4eff9,accent:0x3f638c,swatches:[0xbbc4d1,0x434558,0xfffbee]),
            Pet(name:"Leo",species:"Lion",paper:0xffdfc9,accent:0xa13e2a,swatches:[0xf6b551,0x83322c,0xffe4ad])
        ]
        let views: [(String,Clip,Double,Double)] = small ? [
            ("Front",.idle,0.009,0.083),("Profile",.idle,1.579,0.083),("Turn",.sit,-0.506,0.091),
            ("Run",.run,0.883,0.391),("Sleep",.sleep,-0.198,0.03)
        ] : CommandLine.arguments.contains("--expressions") ? [
            ("Meow",.meow,0.0,0.413),("Turn",.meow,-0.886,0.449),("Wave",.left,0.24,0.204),
            ("Stretch",.stretch,0.69,0.515),("Purr",.purr,-0.39,0.213)
        ] : [
            ("Front",.idle,-0.037,0.4),("Profile",.idle,1.566,0.073),("Back",.idle,2.58,0.10),
            ("Run",.run,0.87,0.40),("Sleep",.sleep,-0.29,0.116)
        ]
        let w = 1416, h = 118+232*lineup.count, scale = 2
        let c = CGContext(data:nil,width:w*scale,height:h*scale,bitsPerComponent:8,bytesPerRow:0,
                          space:CGColorSpace(name:CGColorSpace.sRGB)!,
                          bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        c.scaleBy(x:CGFloat(scale),y:CGFloat(scale))
        c.interpolationQuality = .high
        func ink(_ n:Int,_ alpha:CGFloat=1) -> CGColor {
            CGColor(srgbRed:CGFloat((n>>16)&255)/255,green:CGFloat((n>>8)&255)/255,
                    blue:CGFloat(n&255)/255,alpha:alpha)
        }
        func text(_ s:String,_ x:CGFloat,_ baseline:CGFloat,_ size:CGFloat,_ weight:NSFont.Weight,
                  _ color:Int,center:Bool=false) {
            let descriptor = NSFont.systemFont(ofSize:size,weight:weight).fontDescriptor
            let font = NSFont(descriptor:descriptor.withDesign(.rounded) ?? descriptor,size:size)!
            let title = NSAttributedString(string:s,attributes:[.font:font,.foregroundColor:NSColor(cgColor:ink(color))!])
            let line = CTLineCreateWithAttributedString(title)
            let width = CGFloat(CTLineGetTypographicBounds(line,nil,nil,nil))
            c.textPosition = CGPoint(x:x-(center ? 0.5*width : 0), y:CGFloat(h)-baseline)
            CTLineDraw(line,c)
        }
        let bg = 0xfffbf3, dark = 0x322633
        c.setFillColor(ink(bg))
        c.fill(CGRect(x:0,y:0,width:w,height:h))
        text(small ? "Small pets" : "Big cats",46,66,small ? 38 : 45,.black,dark)
        for i in views.indices {text(views[i].0,CGFloat(363+225*i),60,24,.bold,0x654e47,center:true)}
        let renderer = CatRenderer.shared!
        let tile = renderer.canvas(wide:560,high:560)!
        for (row,pet) in lineup.enumerated() {
            let top = CGFloat(96+232*row)
            let band = CGRect(x:24,y:CGFloat(h)-top-219,width:1368,height:219)
            c.saveGState()
            c.addPath(CGPath(roundedRect:band,cornerWidth:28,cornerHeight:28,transform:nil))
            c.clip()
            let wash = CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,
                                  colors:[ink(pet.paper,0.69),ink(pet.paper)] as CFArray,locations:nil)!
            c.drawLinearGradient(wash,start:CGPoint(x:0,y:band.maxY),end:CGPoint(x:0,y:band.minY),options:[])
            text(pet.name,51,top+89,44,.black,dark)
            text(pet.species,53,top+121,23,.semibold,pet.accent)
            for (j,tone) in pet.swatches.enumerated() {
                let r = CGRect(x:54+j*31,y:Int(band.minY)+46,width:23,height:23)
                c.setFillColor(ink(tone))
                c.fillEllipse(in:r)
                c.setStrokeColor(ink(dark,0.12))
                c.setLineWidth(1)
                c.strokeEllipse(in:r)
            }
            let model = CatModel(url:root.appendingPathComponent(pet.name+".cat"))!
            for (j,view) in views.enumerated() {
                let camera = StudioPreview.Framing(model,view.1,view.2)
                let (pose,root) = camera.pose(model,view.1,view.2,560,view.3)
                precondition(renderer.draw(model,pose,on:tile,root:root,pixels:1,outline:false))
                let picture = CatRenderer.image(tile)!
                let side: CGFloat = [223,230,222,235,225][j]
                let x = CGFloat(363+j*225)
                let foot = band.midY - [81,65,78,53,48][j]
                c.saveGState()
                c.translateBy(x:x,y:foot)
                c.scaleBy(x:1,y:0.164)
                let shadow=CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,
                                      colors:[ink(pet.accent,0.18),ink(pet.accent,0)] as CFArray,locations:nil)!
                c.drawRadialGradient(shadow,startCenter:.zero,startRadius:1,endCenter:.zero,
                                     endRadius:[77,100,83,93,99][j],options:[])
                c.restoreGState()
                c.draw(picture,in:CGRect(x:x-side/2,y:band.midY-side/2,width:side,height:side))
            }
            c.restoreGState()
        }
        try PhotoLens.png(c.makeImage()!)!.write(to:file)
    }
}
