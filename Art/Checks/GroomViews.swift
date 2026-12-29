import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// Images through the app's actual framing, skinned mesh buffers and lighting.
/// GroomViews Assets/Cats NEW_FOLDER --recipes [Art/Creator/WildStudio]
/// The recipe gallery uses the supplied models and never saves a user profile.
@main @MainActor enum GroomViews {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let source = URL(fileURLWithPath:CommandLine.arguments[1])
        let dest = URL(fileURLWithPath:CommandLine.arguments[2])
        try FileManager.default.createDirectory(at:dest,withIntermediateDirectories:false)
        let renderer = CatRenderer.shared!
        let side = 320
        let cell = 220
        let tile = renderer.canvas(wide:side,high:side)!
        func image(_ model: CatModel, yaw: Double, paw: Double = -1,
                   clip: Clip = .idle, phase: Double = 0.062) -> CGImage {
            let camera = StudioPreview.Framing(model,clip,yaw)
            let (body,root) = camera.pose(model,clip,yaw,Double(side),phase)
            var pose = body
            if paw >= 0 { sc_model_beans(model.motionHandle,paw,yaw,camera.scale*Double(side),&pose) }
            precondition(renderer.draw(model,pose,on:tile,root:root,pixels:1,outline:false))
            return CatRenderer.image(tile)!
        }
        func page(_ name:String,_ rows:[String],_ titles:[String], drafts:[PetDraft]? = nil,
                  shot:(CatModel,Int) -> CGImage) throws {
            let width = cell * titles.count
            let caption = drafts == nil ? 0 : 30
            let height = 40 + (cell+2+caption)*rows.count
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
                    let pet = drafts?[r].model ?? CatModel(url:source.appendingPathComponent(id+".cat"))!
                    let y = (rows.count-r-1)*(cell+2+caption)
                    if drafts != nil {
                        label(id,at:CGPoint(x:14,y:y+cell+8),ink:NSColor(srgbRed:1,green:0.85,blue:0.55,alpha:1))
                    }
                    for i in titles.indices {
                        let rect = CGRect(x:i*cell+1,y:y,width:cell-2,height:cell)
                        c.setFillColor(r%2 == 0 ? CGColor(srgbRed:1,green:0.86,blue:0.61,alpha:1)
                                       : CGColor(srgbRed:0.76,green:0.89,blue:0.91,alpha:1))
                        c.fill(rect)
                        c.draw(shot(pet,i),in:rect)
                    }
                    if drafts == nil {
                        label(id,at:CGPoint(x:12,y:y+11),ink:NSColor(srgbRed:0.20,green:0.16,blue:0.25,alpha:1))
                    }
                }
            }
            try PhotoLens.png(c.makeImage()!)!.write(to:dest.appendingPathComponent(name+".png"))
            print("Checked",name)
        }
        if let flag = CommandLine.arguments.firstIndex(of: "--recipes") {
            let recipes = flag+1 < CommandLine.arguments.count
                ? URL(fileURLWithPath:CommandLine.arguments[flag+1], isDirectory:true)
                : source.deletingLastPathComponent().deletingLastPathComponent()
                    .appendingPathComponent("Art/Creator/WildStudio",isDirectory:true)
            let files = try FileManager.default.contentsOfDirectory(at:source,includingPropertiesForKeys:nil)
                .filter { $0.pathExtension == "cat" }
            let drafts = try ["Sprout","Campfire","Orbit"].map { name -> PetDraft in
                let file = recipes.appendingPathComponent(name+".shadowpet")
                let pet = try PetFile.read(file,starting:.cat)
                let draft = try pet.draft(files:files)
                precondition(draft.profile.nickname == name && draft.model.name == pet.template)
                precondition(draft.profile.finish.groom != nil && draft.profile.finish.styling.fluff > 0)
                return draft
            }
            try page("Recipes",drafts.map { $0.profile.nickname },
                     ["Front","Three-quarter","Profile","Back","Walk","Sit"],drafts:drafts) { pet,i in
                if i < 4 { return image(pet,yaw:[0,-0.76,1.52,2.96][i]) }
                return i == 4 ? image(pet,yaw:-1.13,clip:.walk,phase:0.31)
                              : image(pet,yaw:0.43,clip:.sit,phase:0.48)
            }
            return
        }
        if CommandLine.arguments.contains("--brush") {
            try page("Brush", ["Shadow", "Mango", "Biscuit", "Ember", "Lumi", "Hazel"],
                     ["Original","Brush","Brush + fluff","Other side","Rear","Walking"]) { pet,i in
                var finish = PetFinish()
                if i != 0 { finish.wardrobe.tail = .brush }
                if i > 1 { finish.styling.fluff = 100 }
                let actor = pet.wearing(finish)
                if i == 5 { return image(actor,yaw:-1.30,clip:.walk,phase:0.48) }
                return image(actor,yaw:[-1.39,-1.39,-1.39,1.46,2.44][i])
            }
            return
        }
        if CommandLine.arguments.contains("--tails") {
            let cast = ["Shadow","Mango","Lumi","Biscuit","Ember","Hazel"]
            try page("Fluff",cast,["Original","40%","Full fluff","Far side","Rear","Running"]) { pet,i in
                var f = PetFinish()
                f.styling.fluff = i == 0 ? 0 : i == 1 ? 40 : 100
                let m = pet.wearing(f)
                if i == 5 { return image(m,yaw:-1.48,clip:.run,phase:0.36) }
                return image(m,yaw:[-1.32,-1.32,-1.32,1.45,2.41][i])
            }
            return
        }
        let companions = ["Shadow","Sola","Lumi","Leo","Biscuit","Ember"]
        try page("Moves",companions,["Walk","Run","Paws","Sit","Nap","Head turn"]) { pet,i in
            if i == 2 { return image(pet,yaw:0,paw:1) }
            return StudioPreview.image(pet, clip:[Clip.walk,.run,.idle,.sit,.sleep,.idle][i],yaw:i==5 ? 0.88:-0.48,pixels:300,phase:0.24)!
        }
        let cast = ["Shadow", "Mango", "Biscuit", "Ember", "Clover", "Jun"]
        for (name,cam) in [("Face", 0.0),("Turn",-0.74)] {
            try page(name,cast,["Original","Apple","Wedge","Square","Heart","Fluff"]) { pet,i in
                var f = PetFinish()
                f.styling.head = i%5
                f.styling.fluff = i==5 ? 100 : 0
                return image(pet.wearing(f),yaw:cam)
            }
        }
        for (name,cam) in [("Tail",-1.33),("TailBack",2.02)] {
            try page(name,cast,["Original","Fan","Taper","Paddle","Pom","Fluff"]) { pet,i in
                var f = PetFinish()
                f.styling.tail = i%5
                f.styling.fluff = i==5 ? 100 : 0
                return image(pet.wearing(f),yaw:cam)
            }
        }
        for (name,cam) in [("Coat",-1.17),("CoatBack",2.40)] {
            try page(name,cast,["Original","Tiger","Rosettes","Saddle","Dapple","Tuxedo","Marble"]) { pet,i in
                var f = PetFinish()
                f.styling.pattern = i
                return image(pet.wearing(f),yaw:cam)
            }
        }
    }
}
