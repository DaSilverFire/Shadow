import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// Images through the app's actual framing, skinned mesh buffers and lighting.
@main @MainActor enum CustomViews {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source = URL(fileURLWithPath:CommandLine.arguments[1])
        let dest = URL(fileURLWithPath:CommandLine.arguments[2])
        try FileManager.default.createDirectory(at:dest,withIntermediateDirectories:false)
        let renderer = CatRenderer.shared!
        let side = 400
        let cell = 280
        let tile = renderer.canvas(wide:side,high:side)!
        func image(_ model: CatModel, yaw: Double, paw: Double = -1) -> CGImage {
            let clip: Clip = .idle
            let camera = StudioPreview.Framing(model,clip,yaw)
            let t = 0.062
            let (body,root) = camera.pose(model,clip,yaw,Double(side),t)
            var pose = body
            if paw >= 0 { sc_model_beans(model.motionHandle,paw,yaw,camera.scale*Double(side),&pose) }
            precondition(renderer.draw(model,pose,on:tile,root:root,pixels:1,outline:false))
            return CatRenderer.image(tile)!
        }
        func page(_ name:String,_ rows:[String],_ titles:[String],
                  shot:(CatModel,Int) -> CGImage) throws {
            let width = cell * titles.count
            let height = 40 + (cell+2)*rows.count
            let c = CGContext(data:nil,width:width,height:height,bitsPerComponent:8,bytesPerRow:0,
                              space:CGColorSpace(name:CGColorSpace.sRGB)!,
                              bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
            c.setFillColor(CGColor(srgbRed:0.135,green:0.121,blue:0.18,alpha:1))
            c.fill(CGRect(x:0,y:0,width:width,height:height))
            c.interpolationQuality = .high
            func label(_ text:String, at point:CGPoint, ink: NSColor) {
                let title = NSAttributedString(string:text, attributes:[
                    .font: NSFont.systemFont(ofSize:18,weight:.bold), .foregroundColor:ink])
                let line=CTLineCreateWithAttributedString(title)
                c.textPosition = point
                CTLineDraw(line,c)
            }
            for (i,title) in titles.enumerated() {
                label(title,at:CGPoint(x:cell*i+14,y:height-26),ink:.white)
            }
            for (r,id) in rows.enumerated() {
                autoreleasepool {
                    let pet: CatModel
                    if name == "Examples" {
                        let file = URL(fileURLWithPath:CommandLine.arguments[3]).appendingPathComponent(id+".shadowpet")
                        let recipe = try! JSONDecoder().decode(PetFile.self, from: Data(contentsOf:file))
                        let draft = try! recipe.draft()
                        precondition(draft.profile.nickname == id)
                        pet = draft.model
                    } else {
                        pet = CatModel(url:source.appendingPathComponent(id+".cat"))!
                    }
                    let y = (rows.count-r-1)*(cell+2)
                    for i in titles.indices {
                        let rect = CGRect(x:i*cell+1,y:y,width:cell-2,height:cell)
                        c.setFillColor(r%2 == 0 ? CGColor(srgbRed:1,green:0.86,blue:0.61,alpha:1)
                                       : CGColor(srgbRed:0.76,green:0.89,blue:0.91,alpha:1))
                        c.fill(rect)
                        c.draw(shot(pet,i),in:rect)
                    }
                    label(id,at:CGPoint(x:12,y:y+11),ink:NSColor(srgbRed:0.20,green:0.16,blue:0.25,alpha:1))
                }
            }
            try PhotoLens.png(c.makeImage()!)!.write(to:dest.appendingPathComponent(name+".png"))
            print("Checked",name)
        }
        if CommandLine.arguments.count > 3 {
            try page("Examples",["Tea Cake","Sea Glass","Night Sky","Honey Bun"],
                     ["Front","Turn","Profile","Paw pads"]) { pet, i in
                image(pet,yaw:[0,-0.74,1.45,0][i],paw:i==3 ? 1 : -1)
            }
        }
        let cast = ["Shadow","Mango","Biscuit","Clover","Frankie","Jun"]
        try page("Paws",cast,["Ready","Weight shift","Lift","Hold","Left","Right"]) { pet,i in
            var f = PetFinish()
            f.beans = 0xff7589
            let stage = [-1.0,0.23,0.57,1,1,1]
            return image(pet.wearing(f),yaw: i == 4 ? -0.7 : i == 5 ? 0.75 : 0,paw:stage[i])
        }
        let angles = [-0.88,0,1.35]
        try page("Body",cast,["Slim","Original","Chunky","Slim · front","Chunky · front","Slim · side","Chunky · side"]) { pet,i in
            var f = PetFinish()
            f.bodyShape.build = [-100,0,100,-100,100,-100,100][i]
            return image(pet.wearing(f),yaw:angles[i < 3 ? 0 : i < 5 ? 1 : 2])
        }
        try page("Color",cast,["Original","Coat","Markings","Front","Profile","Back"]) { pet,i in
            var f = PetFinish()
            if i > 0 { f.coat = 0x885331 }
            if i > 1 { f.furColors.light = 0xffe8ba; f.furColors.dark = 0x402535 }
            if i > 2 {
                f.furColors.head = 0xc87342
                f.furColors.muzzle = 0xffd99b
                f.furColors.nose = 0x99283c
                f.furColors.ears = 0x59394f
                f.furColors.innerEars = 0xf58b9e
                f.furColors.frontPaws = 0xffe1b1
                f.furColors.backPaws = 0xffe1b1
                f.furColors.chest = 0xffd99b
                f.furColors.tail = 0x65354d
                f.tip = .tip
                f.tipColor = 0xe88450
            }
            return image(pet.wearing(f),yaw:[-0.55,-0.55,-0.55,0,-1.05,2.23][i])
        }
        try page("Features",cast,["Small head","Large head","Short ears","Big ears","Full tail","Paws"]) { pet,i in
            var f = PetFinish()
            switch i {
            case 0: f.bodyShape.head = -100
            case 1: f.bodyShape.head = 100
            case 2: f.bodyShape.ears = -100
            case 3: f.bodyShape.ears = 100
            case 4: f.bodyShape.tail = 100
            default: f.bodyShape.paws = 100
            }
            return image(pet.wearing(f),yaw:i==4 ? 1.9 : -0.46,paw:i==5 ? 1 : -1)
        }
    }
}
