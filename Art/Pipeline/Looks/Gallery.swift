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

    /// A cast sheet made from the same model files as the app.
    static func families() throws {
        let width=1680, height=1340
        let sheet=page(width,height)
        sheet.setFillColor(color(0xfffbf2))
        sheet.fill(CGRect(x:0,y:0,width:width,height:height))
        caption(sheet,"Meet the new pets",1240,840,1232,76,heavy:true)
        let rows:[[String]] = [
            ["Yuzu","Fifi","Bean","Ranger","Dash"],
            ["Ember","Cinder","Frost","Dune"],
            ["Clover","Button","Cloud","Maple"]
        ]
        let angles:[[Double]] = [[0.63,0.41,0.12,-0.52,-0.68], [0.64,-0.49,0.32,-0.65], [0.51,0.16,-0.26,-0.51]]
        let colors:[[UInt32]] = [[0xffd278,0xffbcaa,0xc1dcfa,0xcbd7a2,0xc3baf9],
                                  [0xffbd7c,0xbccafd,0xadddf9,0xffdc8a],
                                  [0xc4e19d,0xabe3ce,0xdfc2fb,0xf3b68e]]
        for (i,row) in rows.enumerated() {
            let w = (1608-16*Double(row.count-1))/Double(row.count)
            for (j,key) in row.enumerated() {
                try autoreleasepool {
                    let m=pet(key)
                    let card=CGRect(x:36+Double(j)*(w+16),y:Double(35+(2-i)*394),width:w,height:377)
                    sheet.setFillColor(color(colors[i][j]))
                    sheet.addPath(CGPath(roundedRect:card,cornerWidth:46,cornerHeight:46,transform:nil))
                    sheet.fillPath()
                    let x=card.midX,y=card.minY
                    sheet.setFillColor(color(0xffffff,0.315))
                    sheet.fillEllipse(in:CGRect(x:x-127,y:y+99,width:254,height:254))
                    guard let figure=StudioPreview.image(m,clip:.idle,yaw:angles[i][j],pixels:556)
                    else { throw CocoaError(.fileReadCorruptFile) }
                    sheet.draw(figure,in:CGRect(x:x-134,y:y+92,width:268,height:268))
                    caption(sheet,key,card.width-44,x,y+51,36,heavy:true)
                    caption(sheet,CatModel.breeds[key]!,card.width-36,x,y+20,22)
                }
            }
        }
        try save(sheet,"NewPets")
    }

    /// One line per family. Alternate quiet moments with the small tilts,
    /// ear movements and reaching paws that distinguish the new arrivals.
    static func arrivals() throws {
        let sheet = page(1760, 1674)
        let rows = [
            ["Sage", "Rowan", "Radar", "Birch"],
            ["Pip", "Truffle", "Freckles", "Thistle"],
            ["Jun", "Saffron", "Cedar"],
            ["Bandit", "Nutmeg", "Ash"]
        ]
        let colors: [[UInt32]] = [
            [0xe6dfff,0xffba8a,0xffdf87,0xaccfff],
            [0xf8c6b9,0xc9e9c2,0xd5dffc,0xfad396],
            [0xffc18c,0xffae93,0xffd67a],
            [0xb3dedf,0xefc5ae,0xb5c7f6]
        ]
        let headings = [[0.54,0.17,-0.22,-0.55], [0.43,0.18,-0.07,-0.52],
                        [-0.50,0.23,-0.48], [0.46,-0.12,-0.52]]
        sheet.setFillColor(color(0xfffbf2))
        sheet.fill(CGRect(x:0,y:0,width:1760,height:1674))
        caption(sheet,"Meet the woodland pets",1560,880,1563,78,heavy:true)
        for (r,row) in rows.enumerated() {
            let w = (1664-16*Double(row.count-1))/Double(row.count)
            for (i,id) in row.enumerated() {
                try autoreleasepool {
                    let pet = pet(id)
                    let card=CGRect(x:48+Double(i)*(w+16),y:Double(42+(3-r)*376),width:w,height:360)
                    sheet.setFillColor(color(colors[r][i]))
                    sheet.addPath(CGPath(roundedRect:card,cornerWidth:45,cornerHeight:45,transform:nil))
                    sheet.fillPath()
                    let clip: Clip = r>=2 && i == 1 ? .purr : (i+r)%3 == 0 ? .sit : .idle
                    guard let figure=StudioPreview.image(pet,clip:clip,yaw:headings[r][i],
                        pixels:578,phase:clip == .purr ? 0.38 : 0.26)
                    else { throw CocoaError(.fileReadCorruptFile) }
                    sheet.draw(figure,in:CGRect(x:card.midX-145,y:card.minY+77,width:290,height:290))
                    caption(sheet,id,w-42,card.midX,card.minY+48,38,heavy:true)
                    caption(sheet,CatModel.breeds[id]!,w-52,card.midX,card.minY+18,23)
                }
            }
        }
        try save(sheet,"Woodland")
    }

    /// Each new performer gets an individual pass front and side, with a
    /// fixed root. The complete take uses the production idle and gait clocks.
    static func woodland() {
        let sheet=page(1280,720)
        let canvas=studio.canvas(wide:1024,high:1024)!
        let pairs:[(String,String,UInt32,UInt32,Clip,Clip,String,String)] = [
            ("Yuzu","Fifi",0xffd278,0xffbcaa,.walk,.run,"Shiba Inu","Poodle"),
            ("Ranger","Dash",0xcbd7a2,0xc3baf9,.run,.walk,"German shepherd","Dalmatian"),
            ("Bean","Dune",0xc1dcfa,0xffdc8a,.purr,.purr,"Play bow","Cheek nuzzle"),
            ("Ember","Clover",0xffbd7c,0xc4e19d,.run,.run,"Fox dash","Rabbit bound"),
            ("Cinder","Button",0xbccafd,0xabe3ce,.walk,.walk,"Light trot","Short hops"),
            ("Frost","Cloud",0xadddf9,0xdfc2fb,.meow,.meow,"Yip","Nose twitch"),
            ("Clover","Maple",0xc4e19d,0xf3b68e,.purr,.purr,"Forehead nudge","Lop ears"),
            ("Ember","Button",0xffbd7c,0xabe3ce,.sleep,.sleep,"Curl in brush","Doze")
        ]
        for (a,b,one,two,left,right,title,subtitle) in pairs {
            let card=background(Pair(cat:a,dog:b,gesture:.wave,left:one,right:two,yaw:0),titles:[title,subtitle])
            let actors=[pet(a),pet(b)], clips=[left,right]
            let span = [Clip.run,Clip.walk].contains(left) ? 2.88 : left == .meow ? 2.20 : left.seconds
            let frames=Int((span*60).rounded())
            for i in 0...frames {
                autoreleasepool {
                    sheet.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for j in 0...1 {
                        let m=actors[j], clip=clips[j]
                        let t=Double(i)/Double(frames)
                        let active=clip == .run || clip == .walk
                        let yaw=(j==0 ? 1.0 : -1.0)*(active ? 0.84-0.52*cos(t*2*Double.pi) : 0.39+0.31*sin(2*Double.pi*t))
                        let phase=clip == .meow ? (t*2).truncatingRemainder(dividingBy:1.0) :
                            active ? Double(i)/60/clip.seconds : t
                        let tailRoom = active && (m.family == .dog || m.family == .fox)
                        let scale = tailRoom ? 610.0 : m.longEars ? 672.0 : 706.0
                        let pose=m.portrait(clip,phase:phase,yaw:yaw,size:scale)
                        let delta=(tailRoom ? 33.0 : -32.0)*sin(yaw)
                        let root=CGPoint(x:512+delta,y:clip == .sleep ? 692:785)
                        precondition(studio.draw(m,pose,on:canvas,root:root,pixels:1,outline:!m.hasPaleLine))
                        let image=CatRenderer.image(canvas)!
                        // Keep the entire turn inside the camera. Check the
                        // transparent tile before compositing on the page.
                        let stride=image.bytesPerRow/4
                        let edge=(image.dataProvider!.data! as Data).withUnsafeBytes { raw -> UInt32 in
                            let words=raw.bindMemory(to:UInt32.self)
                            var peak:UInt32=0
                            for k in 0..<1024 {
                                let top=words[k], bottom=words[1023*stride+k]
                                let left=words[k*stride], right=words[k*stride+1023]
                                peak=max(peak,top,bottom,left,right)
                            }
                            return peak >> 24
                        }
                        if edge>24 {
                            FileHandle.standardError.write(Data("BORDER \(m.name) \(i) \(edge)\n".utf8))
                        }
                        sheet.draw(image,in:CGRect(x:j*640,y:80,width:640,height:640))
                    }
                    emit(sheet)
                }
            }
        }
    }

    static func stills() throws {
        let rows = (PetLook.catalog.count + 3) / 4
        let atlas = page(576, rows * 144)
        for (i,look) in PetLook.catalog.enumerated() {
            autoreleasepool {
                let icon = pet(look.id).faceImage()!
                atlas.draw(icon, in: CGRect(x: i%4*144, y: (rows-1-i/4)*144, width: 144, height: 144))
            }
        }
        try save(atlas,"Looks")
        try collection(PetLook.catalog.prefix(16), name: "CreatorLooks")
        try collection(PetLook.catalog.dropFirst(16), name: "Coats40")
    }

    static func collection(_ entries: ArraySlice<PetLook>, name: String) throws {
        precondition(entries.count == 16)
        let sheet = page(1712,1236)
        sheet.setFillColor(color(0xfff9ee))
        sheet.fill(CGRect(x:0,y:0,width:1712,height:1236))
        caption(sheet,"New looks for cats",780,440,1147,48,heavy:true)
        caption(sheet,"New looks for dogs",780,1272,1147,48,heavy:true)
        let layouts: [Double] = [-0.72,0.40,-0.51,0.81,0.33,-0.65,0.70,-0.39]
        for (i,look) in entries.enumerated() {
            autoreleasepool {
                let pet = pet(look.id)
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
        try save(sheet,name)
    }

    static func turns() throws {
        let views = [0.0, -0.70, 1.44, 2.64, -1.83, 0.51]
        for (i,group) in [PetLook.catalog[16..<24],PetLook.catalog[24..<32]].enumerated() {
            let sheet = page(1504, 1664)
            for (j,design) in group.enumerated() {
                let model = pet(design.id)
                let y = 208*(7-j)
                sheet.setFillColor(color(j % 2 == 0 ? 0xfff9ef : 0xe9ecf3))
                sheet.fill(CGRect(x:0,y:y,width:1504,height:208))
                caption(sheet,design.title,196,100,CGFloat(y+98),23,heavy:true)
                for (k,heading) in views.enumerated() {
                    autoreleasepool {
                        let clip: Clip = k < 4 ? .idle : k == 4 ? .run : .purr
                        let pose = StudioPreview.image(model,clip:clip,yaw:heading,pixels:360,phase:0.38)!
                        sheet.draw(pose,in:CGRect(x:202+k*203,y:y+4,width:200,height:200))
                        if k == 1 { sheet.draw(pose,in:CGRect(x:1423,y:y+72,width:64,height:64)) }
                    }
                }
            }
            try save(sheet, i == 0 ? "CatTurns" : "DogTurns")
        }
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
            default: title = pair.gesture.label(for: dog ? .dog : .cat)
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
    static func faces(catsOnly: Bool = false) {
        // A nil slot uses the paired gesture. The shorter of the two takes
        // starts later so the camera faces both animals at the main beat.
        let takes: [(Pair, Clip?, Clip?, [String])] = catsOnly ? [
            (.init(cat:"Shadow",dog:"Mochi",gesture:.wave,left:0xffd55b,right:0xc1dcff,yaw:1.12),
             nil, .meow, ["Wink","Meow"]),
            (.init(cat:"harlequin",dog:"tortie",gesture:.kiss,left:0xffc9ac,right:0xbce9d9,yaw:0.86),
             nil, .yawn, ["Blow a kiss","Yawn"]),
            (.init(cat:"Latte",dog:"Shadow",gesture:.show,left:0xd7c5f8,right:0xffd55b,yaw:0.70),
             .stretch, .purr, ["Stretch","Purr and knead"])
        ] : [
            (.init(cat:"Shadow",dog:"Biscuit",gesture:.wave,left:0xffd55b,right:0x99e0d0,yaw:1.39),
             nil, nil, ["Wink","Happy pant"]),
            (.init(cat:"Mochi",dog:"Frankie",gesture:.wave,left:0xb5d8ff,right:0xffc19c,yaw:1.24),
             .meow, .meow, ["Meow","Bark"]),
            (.init(cat:"Shadow",dog:"Koda",gesture:.kiss,left:0xffd55b,right:0xf9bace,yaw:0.81),
             nil, nil, ["Blow a kiss","Puppy kisses"]),
            (.init(cat:"Latte",dog:"Sunny",gesture:.show,left:0xd0c4f3,right:0x9bd7ea,yaw:1.12),
             .yawn, nil, ["Yawn","Howl"])
        ]
        let page = page(1280,720)
        let canvas = studio.canvas(wide:1064,high:1064)!
        for (pair, left, right, titles) in takes {
            let actors = [pet(pair.cat), pet(pair.dog)]
            let card = background(pair, titles:titles)
            let kind = pair.gesture.kind(0)
            let clips = [left, right]
            let durations = clips.map { $0?.seconds ?? sc_flourish_seconds(kind) }
            let span = max(durations[0],durations[1])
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
                        let offset = (span - durations[index]) * 0.5
                        let phase = max(0,min(1,(seconds-0.3-offset)/durations[index]))
                        var p = SCPortrait()
                        if let clip = clips[index] {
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
    static func memes(extended: Bool = false) throws {
        let sheet = page(1280,720)
        let canvas = studio.canvas(wide:1280, high:1280)!
        let sets: [(String,PetMeme,UInt32,String,PetMeme,UInt32)] = extended ? [
            ("Shadow",.bongo,0xffdb81,"Yuzu",.fine,0xffb66d),
            ("Mochi",.huh,0xd8befa,"Bean",.bonk,0xb8d4fa),
            ("Ember",.sing,0xf4b18a,"Cloud",.pancake,0xa8d3fc),
            ("Cinder",.dive,0xabc2fa,"Button",.tax,0xbbe3aa),
            ("Frost",.phone,0xace3df,"Clover",.magic,0xf1c2fa),
            ("Dune",.leaves,0xffd275,"Maple",.moon,0xc0c9ff)
        ] : [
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
                if extended && key == "Shadow" { outfit.keepMemeCoat = true }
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
                        let scale = extended ? (actor.longEars || style == .bonk ? 418.0 : 443.0) : style == .gnarp || style == .geeble ? 427.0 : 446.0
                        var p = SCPortrait()
                        sc_model_flourish(actor.handle,style.kind,t,aim < 0 ? -1:1,
                                          0.095+sec/4,angle,scale,&p)
                        let root = CGPoint(x:style == .snoop ? 695:640, y:extended ? 986 : style == .keyboard ? 985:1044)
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
        try PetAudio.wav(mix,rate:24_000).write(to:output.appendingPathComponent(extended ? "EncoreAudio.wav" : "MemeAudio.wav"))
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

    /// Same motion sampler, solved wrists and signs as a spare display.
    /// The contact sheet uses the accent frame of each performance.
    static func roaming(movie: Bool) throws {
        let pairs: [(Int32,String,Double,Int32,String,Double)] = [
            (1,"Shadow",0.369,5,"berner",0.46), (2,"shell",0.38,6,"Biscuit",0.78),
            (3,"flame",0.37,7,"cavalier",0.43), (4,"smoke",0.39,8,"dapple",0.789),
            (9,"Ember",0.63,11,"Clover",0.54), (10,"Dune",0.66,12,"Pip",0.399),
            (13,"Jun",0.312,15,"Bandit",0.49), (14,"Saffron",0.54,16,"Ash",0.75)
        ]
        let palette: [UInt32] = [0xffd575,0xffba98,0xffb493,0xb6d8ff,0xd3c5ff,0xa3e2ca,0xffca9f,0xecbef0,
                                 0xb2ded7,0xe2cdfa,0xa8cdfd,0xffce81,0xffc195,0xe7c2f9,0xf2b5af,0xb9dbee]
        let canvas = studio.canvas(wide:1024,high:1024)!
        let frame = page(1280,720), board = page(1440,1320)
        board.setFillColor(color(0xfff8ed))
        board.fill(CGRect(x:0,y:0,width:1440,height:1320))
        for (i,pair) in pairs.enumerated() {
            let cast = [pet(pair.1),pet(pair.4)]
            let keys = [pair.0,pair.3], hits = [pair.2,pair.5]
            let longest = keys.map { sc_roam_meme_seconds($0) }.max()!
            let count = movie ? Int(ceil(60*(0.56+longest))) : 1
            let backdrop = page(1280,720)
            backdrop.setFillColor(color(0xfff9ee))
            backdrop.fill(CGRect(x:0,y:0,width:1280,height:720))
            caption(backdrop, "Shadow   /   Free Roam",860,640,653,39,heavy:true)
            for j in 0...1 {
                let x=CGFloat(24+624*j)
                let panel=CGRect(x:x,y:54,width:608,height:563)
                backdrop.setFillColor(color(palette[2*i+j]))
                backdrop.addPath(CGPath(roundedRect:panel,cornerWidth:42,cornerHeight:42,transform:nil))
                backdrop.fillPath()
                backdrop.setFillColor(color(0xffffff,0.28))
                backdrop.fillEllipse(in:CGRect(x:panel.midX-201,y:panel.midY-153,width:402,height:402))
                caption(backdrop,String(cString:sc_roam_meme_name(keys[j])),553,panel.midX,99,38,heavy:true)
                let key=j == 0 ? pair.1 : pair.4
                caption(backdrop,PetLook.catalog.first(where:{$0.id == key})?.title ?? key,
                        365,panel.midX,71,20)
            }
            let card=backdrop.makeImage()!
            for f in 0..<count {
                autoreleasepool {
                    frame.draw(card,in:CGRect(x:0,y:0,width:1280,height:720))
                    for j in 0...1 {
                        let actor=cast[j], k=keys[j], side = j == 0 ? 1.0 : -1.0
                        let duration=sc_roam_meme_seconds(k)
                        let seconds=movie ? Double(f)/60-0.28 : hits[j]*duration
                        let progress=max(0,min(1,seconds/duration))
                        let yaw=side*(k == 7 ? -0.95 : k == 4 || k == 11 ? 0.862 : 0.334)
                        let size=actor.longEars ? 282.0 : 318.0
                        var pose=SCPortrait()
                        sc_model_roam_meme(actor.motionHandle,k,progress,side,0.085+0.9*seconds/Clip.idle.seconds,yaw,size,&pose)
                        precondition(pose.boneCount==48)
                        let origin=CGPoint(x:512,y:748)
                        precondition(studio.draw(actor,pose,on:canvas,root:origin,pixels:2,outline:!actor.hasPaleLine))
                        let image=CatRenderer.image(canvas)!
                        let rect=CGRect(x:64+j*624,y:119,width:528,height:528)
                        frame.draw(image,in:rect)
                        if !movie {
                            let ix = 2*i+j
                            let cell=CGRect(x:12+(ix%4)*357,y:12+(3-ix/4)*327,width:345,height:315)
                            board.setFillColor(color(palette[ix]))
                            board.addPath(CGPath(roundedRect:cell,cornerWidth:28,cornerHeight:28,transform:nil))
                            board.fillPath()
                            board.draw(image,in:CGRect(x:cell.midX-147,y:cell.minY+34,width:294,height:294))
                            caption(board,String(cString:sc_roam_meme_name(k)),315,cell.midX,cell.minY+23,25,heavy:true)
                        }
                    }
                    for n in 0..<8 {
                        frame.setFillColor(color(ink,n==i ? 1:0.20))
                        frame.fillEllipse(in:CGRect(x:551+n*24,y:19,width:10,height:10))
                    }
                    if movie { emit(frame) }
                }
            }
        }
        if !movie { try save(board,"RoamMemes") }
    }

    /// Repeat the fittings on both head shapes, tall ears and the shorter
    /// foreheads. The small column is intentionally at cursor size.
    static func collections() throws {
        let roster = ["Shadow","cavalier","Dune","Clover","Jun","Bandit","dapple","magpie"]
        let names = ["Tea time","Air mail","Record shop","In bloom","Stargazer","Trail guide"]
        let colors: [UInt32] = [0xa8e1d9,0xffc788,0xd5bcff,0xffb9b4,0xa9d8ff,0xbedc93]
        let sheet = page(1440,1272)
        sheet.setFillColor(color(0xfff8ed))
        sheet.fill(CGRect(x:0,y:0,width:1440,height:1272))
        for (i,set) in OutfitSet.fresh.enumerated() {
            let group = page(1440,1320)
            let left = CGFloat(18 + (i%2)*712), top = CGFloat(18 + (2-i/2)*418)
            let rect = CGRect(x:left,y:top,width:693,height:400)
            sheet.setFillColor(color(colors[i]))
            sheet.addPath(CGPath(roundedRect: rect,cornerWidth:38,cornerHeight:38,transform:nil))
            sheet.fillPath()
            precondition(names[i] == set.id)
            caption(sheet,set.id,605,rect.midX,rect.minY+326,41,heavy:true)
            let clothes = set.clothes.wardrobe
            let pieces = [clothes.hat.rawValue,clothes.clothes.rawValue,clothes.glasses.rawValue,clothes.back.rawValue]
            caption(sheet,pieces.joined(separator:"   ·   "),615,rect.midX,rect.minY+25,23)
            for (r,key) in roster.enumerated() {
                autoreleasepool {
                    let original = pet(key)
                    let dressed = original.wearing(original.finish.withOutfit(set.clothes))
                    let y = 165*(7-r)
                    group.setFillColor(color(r%2 == 0 ? 0xfff7e8 : 0xece9f4))
                    group.fill(CGRect(x:0,y:y,width:1440,height:165))
                    caption(group,key,149,80,CGFloat(y+76),22,heavy:true)
                    let headings: [Double] = [0,-0.71,1.46,2.27,-2.96,-1.29,0.46]
                    for (k,heading) in headings.enumerated() {
                        let clip: Clip = k == 5 ? .run : k == 6 ? .purr : .idle
                        let pose=StudioPreview.image(dressed,clip:clip,yaw:heading,pixels:316,phase:0.47)!
                        group.draw(pose,in:CGRect(x:153+k*170,y:y+2,width:162,height:162))
                        if k==1 {group.draw(pose,in:CGRect(x:1350,y:y+49,width:68,height:68))}
                    }
                    if r == i {
                        for (j,yaw) in [-0.59,1.14,2.58].enumerated() {
                            let image=StudioPreview.image(dressed,clip:.idle,yaw:yaw,pixels:580,phase:0.51)!
                            let big = j==0
                            let side = CGFloat(big ? 298 : 227)
                            let dx: CGFloat = [143,374,577][j]
                            sheet.draw(image,in:CGRect(x:left+dx-side/2,y:top+179-side/2,width:side,height:side))
                        }
                    }
                }
            }
            try save(group,"Fitting\(i+1)")
        }
        try save(sheet,"Outfits40")
    }

    /// Top-left row order for the native adapters, twelve poses around
    /// one winding cycle. The original 36 × 23 point pivot stays centered.
    static func windup() throws {
        let atlas = page(4*216,3*138)
        for i in 0..<12 {
            let frame = ToyArt.mouse(at:(Double(i)+0.25)/12).image
            precondition(frame.width==216 && frame.height==138)
            atlas.draw(frame,in:CGRect(x:216*(i%4),y:138*(2-i/4),width:216,height:138))
        }
        try save(atlas,"Play-Clockwork")
    }

    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        if CommandLine.arguments.contains("--sets") { try collections() }
        else if CommandLine.arguments.contains("--clockwork") { try windup() }
        else if CommandLine.arguments.contains("--roam") { try roaming(movie:true) }
        else if CommandLine.arguments.contains("--roam-board") { try roaming(movie:false) }
        else if CommandLine.arguments.contains("--look-turns") { try turns() }
        else if CommandLine.arguments.contains("--families") { try families() }
        else if CommandLine.arguments.contains("--arrivals") { try arrivals() }
        else if CommandLine.arguments.contains("--woodland") { woodland() }
        else if CommandLine.arguments.contains("--encore") { try memes(extended:true) }
        else if CommandLine.arguments.contains("--memes") { try memes() }
        else if CommandLine.arguments.contains("--ears") { ears() }
        else if CommandLine.arguments.contains("--pop") { impact() }
        else if CommandLine.arguments.contains("--purr") { purring() }
        else if CommandLine.arguments.contains("--cats") { faces(catsOnly: true) }
        else if CommandLine.arguments.contains("--faces") { faces() }
        else if CommandLine.arguments.contains("--film") { film() }
        else { try stills() }
    }
}
