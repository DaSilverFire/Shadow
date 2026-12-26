import AppKit
import ShadowCore
@testable import ShadowMac

/// Rebuild the illustrated creator index, compact picker artwork and demo
/// film directly from Shadow's live geometry and the native Metal pipeline.
@main @MainActor enum Gallery {
    static let studio = CatRenderer.shared!
    static let files = CatModel.files()
    static let output = URL(fileURLWithPath: CommandLine.arguments[1])
    static let ink: UInt32 = 0x281d24

    static func pet(_ key: String) -> CatModel {
        let look = PetLook.catalog.first { $0.id == key }
        let model = CatModel(url: files.first { CatModel.name($0) == (look?.base ?? key) }!)!
        var finish = PetFinish()
        finish.selectLook(look)
        return model.wearing(finish)
    }

    static func color(_ value: UInt32, _ alpha: CGFloat = 1) -> CGColor {
        let rgb = PetFinish.rgb(value)
        return CGColor(srgbRed: CGFloat(rgb.x), green: CGFloat(rgb.y), blue: CGFloat(rgb.z), alpha: alpha)
    }
    static func page(_ w: Int, _ h: Int) -> CGContext {
        let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                          space: CGColorSpace(name: CGColorSpace.sRGB)!,
                          bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.interpolationQuality = .high
        return c
    }
    static func save(_ c: CGContext, _ name: String) throws {
        let rep = NSBitmapImageRep(cgImage: c.makeImage()!)
        try rep.representation(using:.png, properties:[:])!.write(to:output.appendingPathComponent(name+".png"))
    }

    static func caption(_ c: CGContext, _ title: String, _ width: CGFloat, _ center: CGFloat, _ bottom: CGFloat,
                        _ size: CGFloat, heavy: Bool = false) {
        let face = NSFont.systemFont(ofSize:size, weight:heavy ? .heavy:.semibold)
        let font = face.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor:$0,size:size) } ?? face
        let text = NSAttributedString(string:title,attributes:[.font:font,.foregroundColor:NSColor(cgColor:color(ink))!])
        let line = CTLineCreateWithAttributedString(text)
        let length = CTLineGetTypographicBounds(line,nil,nil,nil)
        c.saveGState()
        let k = min(1,width/length)
        c.textMatrix = .identity
        c.translateBy(x:center-length*k/2,y:bottom)
        c.scaleBy(x:k,y:k)
        c.textPosition = .zero
        CTLineDraw(line,c)
        c.restoreGState()
    }

    static func stills() throws {
        let atlas = page(576,576)
        let sheet = page(1712,1236)
        sheet.setFillColor(color(0xfff9ee))
        sheet.fill(CGRect(x:0,y:0,width:1712,height:1236))
        caption(sheet,"New looks for cats",780,440,1147,48,heavy:true)
        caption(sheet,"New looks for dogs",780,1272,1147,48,heavy:true)
        let layouts: [Double] = [-0.72,0.40,-0.51,0.81,0.33,-0.65,0.70,-0.39]
        for (i,look) in PetLook.catalog.enumerated() {
            autoreleasepool {
                let pet = pet(look.id)
                atlas.draw(pet.faceImage()!,in:CGRect(x:i%4*144,y:(3-i/4)*144,width:144,height:144))
                let j = i%8
                let col = (j%2) + (look.dog ? 2:0)
                let x = 32 + col*414 + (look.dog ? 6:0), y = 34 + (3-j/2)*272
                let frame = CGRect(x:x,y:y,width:400,height:258)
                sheet.setFillColor(color(look.accent))
                sheet.addPath(CGPath(roundedRect:frame,cornerWidth:32,cornerHeight:32,transform:nil))
                sheet.fillPath()
                let px = frame.midX-77
                sheet.setFillColor(color(0xffffff,0.28))
                sheet.fillEllipse(in:CGRect(x:px-108,y:frame.midY-108,width:216,height:216))
                let picture = StudioPreview.image(pet,clip:.idle,yaw:layouts[j],pixels:520)!
                sheet.draw(picture,in:CGRect(x:px-118,y:frame.midY-118,width:236,height:236))
                let words = look.title.split(separator:" ").map(String.init)
                let lines = words.count == 1 && look.title.count>11 ? [look.title] : words
                for (n,label) in lines.enumerated() {
                    caption(sheet,label,148,frame.maxX-88,frame.midY-11+CGFloat(lines.count-1-2*n)*17,
                            label.count>9 ? 24:29,heavy:true)
                }
            }
        }
        try save(atlas,"Looks")
        try save(sheet,"CreatorLooks")
    }

    struct Pair {
        let cat, dog: String
        let gesture: Greeting
        let left, right: UInt32
        let yaw: Double
    }
    static let pairs: [Pair] = [
        Pair(cat:"Shadow",dog:"shiba",gesture:.wave,left:0xffd55b,right:0x99e0d0,yaw:0.13),
        Pair(cat:"tortie",dog:"beagle",gesture:.sneeze,left:0xffbc89,right:0xb3cef6,yaw:0.31),
        Pair(cat:"van",dog:"collie",gesture:.grab,left:0xb6d5ff,right:0xb2e0a2,yaw:0.36),
        Pair(cat:"Shadow",dog:"merle",gesture:.kiss,left:0xffd55b,right:0xffb8cf,yaw:0.16),
        Pair(cat:"Shadow",dog:"samoyed",gesture:.show,left:0xffd55b,right:0x9bd7ea,yaw:0.48)
    ]
    static func background(_ pair:Pair, titles: [String]? = nil) -> CGImage {
        let c = page(1280,720)
        for dog in [false,true] {
            let x: CGFloat = dog ? 640 : 0
            c.setFillColor(color(dog ? pair.right : pair.left))
            c.fill(CGRect(x:x,y:0,width:640,height:720))
            c.setFillColor(color(0xffffff,0.3))
            c.fillEllipse(in:CGRect(x:x+54,y:151,width:532,height:532))
            let key = dog ? pair.dog : pair.cat
            let name = PetLook.catalog.first { $0.id == key }?.title ?? key
            let title: String
            switch pair.gesture {
            case .wave: title = "High five"
            case .sneeze: title = dog ? "Double sneeze":"Wind-up sneeze"
            case .kiss: title = dog ? "Puppy kisses":"Blow a kiss"
            case .show: title = dog ? "Howl":"Spooky arch"
            default: title = pair.gesture.label(dog:dog)
            }
            caption(c,titles?[dog ? 1 : 0] ?? title,550,x+320,74,50,heavy:true)
            caption(c,name,530,x+320,32,26)
        }
        return c.makeImage()!
    }
    static func film() {
        let side = 640, k = 2
        let space = page(1280,720)
        let canvas = studio.canvas(wide:side*k,high:side*k)!
        for pair in pairs {
            let actors = [pet(pair.cat),pet(pair.dog)]
            let card = background(pair)
            let kind = pair.gesture.kind(0)
            let span = sc_flourish_seconds(kind)
            let count = Int((span*60).rounded())+38
            for frame in 0..<count {
                autoreleasepool {
                    let sec = Double(frame)/60
                    let phase = max(0,min(1,(sec-0.25)/span))
                    space.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for (i,model) in actors.enumerated() {
                        let sign = i == 0 ? 1.0 : -1.0
                        let yaw = sign*pair.yaw
                        let size = pair.gesture == .show ? 434.0 : 492.0
                        var p = SCPortrait()
                        sc_model_flourish(model.handle,kind,phase,sign,0.064+sec/4,yaw,size,&p)
                        let root = CGPoint(x:(320+sign*14)*2,y:1040)
                        precondition(studio.draw(model,p,on:canvas,root:root,pixels:Double(k),outline:!model.hasPaleLine))
                        space.draw(CatRenderer.image(canvas)!,in:CGRect(x:i*side,y:80,width:side,height:side))
                    }
                    let pixels = Data(bytesNoCopy:space.data!,count:space.bytesPerRow*space.height,deallocator:.none)
                    FileHandle.standardOutput.write(pixels)
                }
            }
        }
    }
    /// A continuous turn through each performance, sampled from the same
    /// skinned model as Play. Follow the skull so small movements stay visible.
    static func faces() {
        let takes: [(Pair, Clip?, [String])] = [
            (.init(cat:"Shadow",dog:"Biscuit",gesture:.wave,left:0xffd55b,right:0x99e0d0,yaw:1.39),
             nil, ["Wink","Happy pant"]),
            (.init(cat:"Mochi",dog:"Frankie",gesture:.wave,left:0xb5d8ff,right:0xffc19c,yaw:1.24),
             .meow, ["Meow","Bark"]),
            (.init(cat:"Shadow",dog:"Koda",gesture:.kiss,left:0xffd55b,right:0xf9bace,yaw:0.81),
             nil, ["Blow a kiss","Puppy kisses"]),
            (.init(cat:"Latte",dog:"Sunny",gesture:.show,left:0xd0c4f3,right:0x9bd7ea,yaw:1.12),
             .yawn, ["Yawn","Howl"])
        ]
        let page = page(1280,720)
        let canvas = studio.canvas(wide:1064,high:1064)!
        for (pair, clip, titles) in takes {
            let actors = [pet(pair.cat), pet(pair.dog)]
            let card = background(pair, titles:titles)
            let kind = pair.gesture.kind(0)
            let span = clip?.seconds ?? sc_flourish_seconds(kind)
            let frames = Int((span*60).rounded()) + 36
            for i in 0..<frames {
                autoreleasepool {
                    let progress = Double(i) / Double(frames-1)
                    let seconds = Double(i)/60
                    let yaw = -pair.yaw * cos(.pi*progress)
                    page.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for (index,model) in actors.enumerated() {
                        let sign = index == 0 ? 1.0 : -1.0
                        let size = model.isDog ? 685.0 : 760.0
                        let phase = max(0,min(1,(seconds-0.3)/span))
                        var p = SCPortrait()
                        if let clip, clip == .meow || !model.isDog {
                            p = model.portrait(clip,phase:phase,yaw:sign*yaw,size:size)
                        } else {
                            sc_model_flourish(model.handle,kind,phase,sign,0.06+seconds/4,sign*yaw,size,&p)
                        }
                        let root = CGPoint(x:2*(266-p.head.x), y:2*(287-p.head.y))
                        precondition(studio.draw(model,p,on:canvas,root:root,pixels:2,outline:!model.hasPaleLine))
                        let window = CGRect(x:index*640+54,y:151,width:532,height:532)
                        page.saveGState()
                        page.addEllipse(in:window)
                        page.clip()
                        page.draw(CatRenderer.image(canvas)!,in:window)
                        page.restoreGState()
                    }
                    let data = Data(bytesNoCopy:page.data!,count:page.bytesPerRow*page.height,deallocator:.none)
                    FileHandle.standardOutput.write(data)
                }
            }
        }
    }
    /// Step the actual engine for the balloon trick and the stationary rub.
    /// No desktop windows, pointer movement or simulated closing events needed.
    @MainActor final class Take {
        let model: CatModel
        let engine = sc_create(52)!
        var input = SCInput()
        var options = sc_defaults()

        init(_ key: String, pace: Double = 1) {
            model = Gallery.pet(key)
            sc_use_model(engine, model.handle)
            sc_cursor_mode(engine, 2)
            options.idleDelay = 15
            options.size = 108
            options.speed = pace
            input.screen = SCDisplay(left: -3000, top: -2000, width: 8000, height: 6000)
            input.scale = 1
            input.pointer = SCPoint(x: 0, y: 0)
            for _ in 0..<60 { _ = step() }
        }
        func step() -> SCOutput {
            input.now += 1.0/60
            return sc_step(engine, options, input)
        }
        func draw(_ canvas: CatRenderer.Canvas, root: CGPoint, zoom: Double, angle: Double? = nil) -> CGImage {
            var p = SCPortrait()
            sc_portrait(engine, &p)
            if let angle { p.yaw = angle }
            precondition(studio.draw(model, p, on: canvas, root: root, pixels: zoom, outline: !model.hasPaleLine))
            return CatRenderer.image(canvas)!
        }
        deinit { sc_destroy(engine) }
    }

    static func emit(_ page: CGContext) {
        let data = Data(bytesNoCopy: page.data!, count: page.bytesPerRow * page.height, deallocator: .none)
        FileHandle.standardOutput.write(data)
    }

    static func impact() {
        let sheet = page(1280,720)
        let canvas = studio.canvas(wide:1280,high:1280)!
        for (other, pace, angle) in [("Biscuit",1.0,0.31),("Sunny",0.5,0.05)] {
            let pair = Pair(cat:"Shadow",dog:other,gesture:.show,left:0xffd55b,right:0x99e0d0,yaw:angle)
            let titles = pace == 1 ? ["Pop!", "Pop!"] : ["Half speed", "Half speed"]
            let card = background(pair,titles:titles)
            let takes = [Take(pair.cat,pace:pace), Take(pair.dog,pace:pace)]
            for i in -22..<(Int(87/pace) + 28) {
                autoreleasepool {
                    sheet.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for (j,take) in takes.enumerated() {
                        if i == 0 { sc_pop(take.engine) }
                        _ = take.step()
                        let image = take.draw(canvas,root:CGPoint(x:640,y:982),zoom:7.37,angle:(j == 0 ? angle : -angle))
                        sheet.draw(image,in:CGRect(x:j*640,y:80,width:640,height:640))
                    }
                    emit(sheet)
                }
            }
        }
    }

    static func purring() {
        let sheet = page(1280,720)
        let canvas = studio.canvas(wide:1280, high:720)!
        let take = Take("Shadow")
        let zoom = 3.14
        let ease: (Double) -> Double = { u in
            let k = max(0, min(1, u))
            return k*k*(3-2*k)
        }
        for frame in -18..<259 {
            autoreleasepool {
                let t = Double(frame)/60
                if frame == 0 { sc_request(take.engine, Clip.purr.rawValue) }
                let a = ease((t-0.51)/0.70), b = ease((t-1.55)/0.48)
                let tip = CGPoint(x:258+535*a+228*b, y:453-143*a+156*b)
                take.input.pointer = SCPoint(x:(tip.x-258)/zoom,y:(tip.y-453)/zoom)
                let f = take.step()
                let root = CGPoint(x:258+zoom*f.anchor.x, y:453+zoom*f.anchor.y)
                let image = take.draw(canvas, root:root, zoom:zoom)
                sheet.setFillColor(color(0xffdc74))
                sheet.fill(CGRect(x:0,y:0,width:1280,height:720))
                sheet.setFillColor(color(0xfff6d6,0.58))
                sheet.fillEllipse(in:CGRect(x:63,y:140,width:492,height:492))
                sheet.fillEllipse(in:CGRect(x:728,y:140,width:492,height:492))
                sheet.draw(image, in:CGRect(x:0,y:0,width:1280,height:720))
                if f.marker > 0 {
                    let at = CGPoint(x:tip.x,y:720-tip.y)
                    for r in [13.0, 9.0, 6.0] {
                        sheet.setFillColor(color(r == 13 ? 0xfff7e6 : (r == 9 ? 0x1a141f : 0xffba40), f.marker))
                        sheet.fillEllipse(in:CGRect(x:at.x-r,y:at.y-r,width:r*2,height:r*2))
                    }
                }
                caption(sheet, f.clip == Clip.purr.rawValue || frame < 0 ? "Purr and knead" : "Catch up",
                        1140,640,77,48,heavy:true)
                caption(sheet, "Shadow",1140,640,36,26)
                emit(sheet)
            }
        }
    }

    /// Both columns step the same skin and costume code as the desktop.
    /// Sound uses the app's phase crossings. A missed frame cannot leave a
    /// note waiting on an unrelated wall-clock timer.
    static func memes() throws {
        let sheet = page(1280,720)
        let canvas = studio.canvas(wide:1280, high:1280)!
        let sets: [(String,PetMeme,UInt32,String,PetMeme,UInt32)] = [
            ("Shadow",.gnarp,0xd4c0ff,"Sunny",.geeble,0x9de5ee),
            ("Mango",.keyboard,0x96e4d9,"shiba",.wow,0xffd575),
            ("Mochi",.banana,0xffb8c3,"Biscuit",.fetch,0xaaccff),
            ("Shadow",.toast,0xffda8c,"Koda",.snoop,0xf7b5aa)
        ]
        var mix = [Int16]()
        for (cat, catStyle, gold, pup, dogStyle, sky) in sets {
            let card = background(Pair(cat:cat,dog:pup,gesture:.wave,left:gold,right:sky,yaw:0),
                                  titles:[catStyle.title,dogStyle.title])
            let styles = [catStyle, dogStyle]
            let actors = zip([cat,pup],styles).map { (key, item) -> CatModel in
                let base = pet(key)
                var outfit = base.finish
                outfit.wearMeme(item)
                return base.wearing(outfit)
            }
            var clocks = [EffectTiming(),EffectTiming()]
            let span = max(sc_flourish_seconds(catStyle.kind),sc_flourish_seconds(dogStyle.kind))
            let count = Int(ceil(60*span))+39
            let start = mix.count
            mix += [Int16](repeating:0, count:count*400)
            for i in 0..<count {
                autoreleasepool {
                    let sec = Double(i)/60
                    sheet.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for (j,actor) in actors.enumerated() {
                        let style = styles[j]
                        let t = max(0,min(1,(sec-0.3)/sc_flourish_seconds(style.kind)))
                        let aim = j == 0 ? (style == .banana ? -0.33 : -style.heading) : style.heading
                        let angle = aim+0.103*sin(2*Double.pi*t)
                        let scale = style == .gnarp || style == .geeble ? 427.0 : 446.0
                        var p = SCPortrait()
                        sc_model_flourish(actor.handle,style.kind,t,aim < 0 ? -1:1,
                                          0.095+sec/4,angle,scale,&p)
                        let root = CGPoint(x:style == .snoop ? 695:640, y:style == .keyboard ? 985:1044)
                        precondition(studio.draw(actor,p,on:canvas,root:root,pixels:2,
                                                 outline:!actor.hasPaleLine))
                        sheet.draw(CatRenderer.image(canvas)!,in:CGRect(x:j*640,y:80,width:640,height:640))
                        if let cue = clocks[j].accent(style.kind, at:t) {
                            let offset = start + i*400
                            for (k,value) in cue.pcm().prefix(mix.count-offset).enumerated() {
                                mix[offset+k] = Int16(clamping:Int(mix[offset+k])+Int(value)*3)
                            }
                        }
                    }
                    emit(sheet)
                }
            }
        }
        try PetAudio.wav(mix,rate:24_000).write(to:output.appendingPathComponent("MemeAudio.wav"))
    }

    static func ears() {
        let sheet = page(1280,720)
        let canvas = studio.canvas(wide:1064, high:1064)!
        for (a,b,yaw,clip) in [("Shadow","Sunny",0.31,Clip.idle),("Dumpling","Koda",0.37,.listen),
                               ("Atlas","Frankie",0.59,.run)] {
            let title = clip == .idle ? "At rest" : clip == .listen ? "Listening" : "Running"
            let pair = Pair(cat:a,dog:b,gesture:.wave,left:0xffda7f,right:0xb0e8d5,yaw:yaw)
            let card = background(pair,titles:[title,title])
            let actors = [pet(a),pet(b)]
            let frames = Int(ceil(60*(clip == .run ? 5:1)*clip.seconds))
            for frame in 0..<frames {
                autoreleasepool {
                    let phase = Double(frame)/60 / clip.seconds
                    sheet.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for (j,pet) in actors.enumerated() {
                        let p = pet.portrait(clip,phase:phase.truncatingRemainder(dividingBy:1),
                                             yaw:j == 0 ? yaw : -yaw,size:clip == .run ? 569:654)
                        let root = CGPoint(x:2*(266-p.head.x),y:2*((clip == .run ? 262.0:290.0)-p.head.y))
                        precondition(studio.draw(pet,p,on:canvas,root:root,pixels:2,outline:!pet.hasPaleLine))
                        let area = CGRect(x:j*640+54,y:151,width:532,height:532)
                        sheet.saveGState()
                        sheet.addEllipse(in:area)
                        sheet.clip()
                        sheet.draw(CatRenderer.image(canvas)!,in:area)
                        sheet.restoreGState()
                    }
                    emit(sheet)
                }
            }
        }
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        if CommandLine.arguments.contains("--memes") { try memes() }
        else if CommandLine.arguments.contains("--ears") { ears() }
        else if CommandLine.arguments.contains("--pop") { impact() }
        else if CommandLine.arguments.contains("--purr") { purring() }
        else if CommandLine.arguments.contains("--faces") { faces() }
        else if CommandLine.arguments.contains("--film") { film() }
        else { try stills() }
    }
}
