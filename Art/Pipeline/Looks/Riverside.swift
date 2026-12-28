import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

/// A 60 Hz, offline capture of the live rig. The first two shots use the
/// actual Free Roam and wait entry points. Each dog has its own clock and
/// goes through a complete transition from following to waiting and back.
@main @MainActor enum Riverside {
    static let output = URL(fileURLWithPath: CommandLine.arguments[1])
    static let files = CatModel.files()
    static let studio = CatRenderer.shared!
    static let tile = studio.canvas(wide: 1280, high: 1280)!
    nonisolated static let ink: UInt32 = 0x231b29
    static let paper: UInt32 = 0xfff9ed
    static let bounds = CGRect(x: 0, y: 0, width: 1280, height: 720)
    static var mix = [Int32]()

    static func color(_ hex: UInt32, _ a: CGFloat = 1) -> CGColor {
        let v = PetFinish.rgb(hex)
        return CGColor(srgbRed: CGFloat(v.x), green: CGFloat(v.y), blue: CGFloat(v.z), alpha: a)
    }
    static func page(_ w: Int = 1280, _ h: Int = 720) -> CGContext {
        let ctx = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w*4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.interpolationQuality = .high
        return ctx
    }
    static func save(_ ctx: CGContext, _ key: String) throws {
        let bitmap = NSBitmapImageRep(cgImage: ctx.makeImage()!)
        try bitmap.representation(using: .png, properties: [:])!.write(to: output.appendingPathComponent(key + ".png"))
    }
    static func label(_ c: CGContext, _ words: String, _ x: Double, _ y: Double, _ size: Double,
                      _ width: Double, left: Bool = false, weight: NSFont.Weight = .heavy, tint: UInt32 = ink) {
        let base = NSFont.systemFont(ofSize: size, weight: weight)
        let font = base.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: size) } ?? base
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: words, attributes: [
            .font: font, .foregroundColor: NSColor(cgColor: color(tint))!, .kern: -size * (size > 42 ? 0.028 : 0.006)]))
        let length = CTLineGetTypographicBounds(line, nil, nil, nil)
        let ratio = min(1, width/max(1,length))
        c.saveGState()
        c.translateBy(x: x - (left ? 0 : length * ratio / 2), y: y)
        c.scaleBy(x: ratio, y: ratio)
        c.textMatrix = .identity
        c.textPosition = .zero
        CTLineDraw(line,c)
        c.restoreGState()
    }
    static func pill(_ c: CGContext, _ rect: CGRect, _ radius: CGFloat, _ hex: UInt32, _ alpha: CGFloat = 1) {
        c.setFillColor(color(hex,alpha))
        c.addPath(CGPath(roundedRect: rect, cornerWidth: radius, cornerHeight: radius, transform: nil))
        c.fillPath()
    }
    static func pet(_ name: String) -> CatModel {
        CatModel(url: files.first { CatModel.name($0) == name }!)!
    }
    static func cast() throws {
        let sheet = page(1600,1370)
        let names = ["Pretzel","Schnitzel","Flynn","Onyx","Skye","Kodiak",
                     "Brook","Kelp","Skipper","Noodle","Pearl","Churro"]
        let tones: [UInt32] = [0xffd37a,0xaccdfc,0xffc4b1,0xcfbbfa,0xade0d8,0xfad290,
                               0x99dcd7,0xafd4ff,0x9cd6f2,0xffc993,0xcab9f6,0xffbdaa]
        sheet.setFillColor(color(paper))
        sheet.fill(CGRect(x:0,y:0,width:1600,height:1370))
        label(sheet, "Meet the new pets", 46, 1267, 76, 1160, left:true)
        label(sheet, "Shadow   /   0.4.1", 1382, 1280, 32, 316, weight:.bold)
        for (j,name) in names.enumerated() {
            autoreleasepool {
                let box = CGRect(x:34+(j%4)*387, y:27+(2-j/4)*402, width:371, height:386)
                pill(sheet,box,39,tones[j])
                let x = box.midX, y = box.minY
                sheet.setFillColor(color(0xffffff,0.29))
                sheet.fillEllipse(in:CGRect(x:x-132,y:y+102,width:264,height:264))
                let actor = pet(name)
                let pose = StudioPreview.image(actor,clip:.idle,yaw:[0.68,0.38,-0.36,-0.67][j%4],pixels:640,phase:0.13)!
                sheet.draw(pose,in:CGRect(x:x-155,y:y+80,width:310,height:310))
                label(sheet,name,x,y+52,39,340)
                label(sheet,CatModel.breeds[name]!,x,y+20,23,338,weight:.medium)
            }
        }
        try save(sheet,"NewPets041")
    }
    static func accent(_ cue: PetEffect, _ index: Int, _ gain: Double) {
        for (i, sample) in cue.pcm().prefix(mix.count-index).enumerated() {
            mix[index+i] += Int32(Double(sample) * gain)
        }
    }

    struct Role {
        let name: String
        let id: Int32
        let hue: UInt32
        let turn: Double
        let style: PetMeme?
        let size: Double
        init(_ name: String, _ id: Int32, _ hue: UInt32, _ turn: Double, _ size: Double, _ style: PetMeme? = nil) {
            self.name=name
            self.id=id
            self.hue=hue
            self.turn=turn
            self.style=style
            self.size=size
        }
        var loading: Bool { id == 0 }
        var seconds: Double { loading ? 3.32 : sc_roam_meme_seconds(id) }
        var title: String { loading ? "Stretch & spin" : String(cString: sc_roam_meme_name(id)) }
    }
    @MainActor final class Player {
        let role: Role
        let model: CatModel
        let engine = sc_create(209)!
        var options = sc_defaults()
        var input = SCInput()
        var beat = EffectTiming()
        init(_ r: Role) {
            role=r
            let base=pet(r.name)
            if let look=r.style {
                var suit=PetFinish()
                suit.wearMeme(look)
                model=base.wearing(suit)
            } else {
                model=base
            }
            // Sample at a real desktop scale. Magnify at render time so
            // neither the pointer solver nor its size constraint changes.
            options.size=r.loading ? 108 : r.size
            sc_use_model(engine,model.motionHandle)
            sc_cursor_mode(engine,2)
            input.screen=SCDisplay(left:0,top:0,width:1800,height:1200)
            input.pointer=SCPoint(x:840,y:570)
            input.scale=1
            if r.loading {
                for _ in 0..<80 { input.now+=1.0/60; _=sc_step(engine,options,input) }
            }
        }
        func pose(_ f: Int, _ sample: Int, _ quiet: Bool) -> SCPortrait {
            var p=SCPortrait()
            let time=Double(f)/60
            let u=max(0,min(1,(time-0.24)/role.seconds))
            let side=role.turn < 0 ? -1.0 : 1.0
            let yaw=role.turn + 0.072 * sin(2 * .pi * u)
            if role.loading {
                if f == 16 {
                    let style = sc_wait_style(model.handle,Int32(SCWaitChase.rawValue),0)
                    precondition(style == SCWaitLongDog.rawValue)
                    sc_loading(engine,style)
                    if !quiet { accent(.stretch,sample,2.3) }
                }
                if f == 49 && !quiet { accent(.spin,sample,1.65) }
                if f == 170 { sc_loading(engine,Int32(SCWaitOff.rawValue)) }
                if f == 197 && !quiet { accent(.land,sample,2.25) }
                input.now += 1.0/60
                let frame = sc_step(engine,options,input)
                precondition(frame.hotspot.x==input.pointer.x && frame.hotspot.y==input.pointer.y)
                sc_portrait(engine,&p)
            } else if let look=role.style {
                sc_model_flourish(model.handle,look.kind,u,side,0.08+time/4,yaw,role.size,&p)
                if let sound=beat.accent(look.kind,at:u) { accent(sound,sample,2.65) }
            } else {
                var frame=SCRoamFrame()
                frame.meme=role.id
                frame.memePhase=u
                frame.memeSide=side
                frame.size=role.size
                frame.move=Int32(SCRoamWatch.rawValue)
                frame.clip=Int32(SCIdle.rawValue)
                frame.yaw=yaw
                frame.phase=0.08+time/4
                frame.anchor=input.pointer
                _=sc_roam_pose(engine,frame,options,time,&p)
                var phase=0.0
                let gesture=sc_motion_progress(engine,&phase)
                if let sound=beat.accent(gesture,at:phase) { accent(sound,sample,2.9) }
            }
            precondition(p.boneCount==48)
            return p
        }
        deinit { sc_destroy(engine) }
    }

    static let scenes: [[Role]] = [
        [Role("Shadow",17,0xffcc52,0.095,387)],
        [Role("Frankie",0,0x96ddd6,0,371)],
        [Role("Mochi",17,0xffb7b1,0.17,329,.cheer), Role("Chai",18,0xffdc8f,-0.27,317)],
        [Role("Onyx",19,0xb99bff,0.41,318,.solo), Role("Skye",20,0xa9d6ff,-0.42,334)],
        [Role("Brook",25,0x83d2e3,0.15,307,.diver), Role("Skipper",26,0xa8e5cd,-0.28,325,.spa)],
        [Role("Noodle",27,0xffc783,0.36,287,.disco), Role("Churro",28,0xf49381,-1.16,313,.twist)],
        [Role("Ember",21,0xffc1a0,0.17,301), Role("Clover",22,0xbeaff2,-0.20,285)],
        [Role("Jun",23,0xffd670,0.29,284), Role("Bandit",24,0xa9cafa,-0.21,316)],
        [Role("Pretzel",0,0xffc872,0,316), Role("Schnitzel",0,0xb5dfd1,0,316)]
    ]
    static func backdrop(_ pair: [Role]) -> CGImage {
        let c=page()
        let hero = pair.count==1
        c.setFillColor(color(hero ? pair[0].hue : paper))
        c.fill(bounds)
        if hero {
            let r=pair[0]
            c.setFillColor(color(0xffffff,0.30))
            c.fillEllipse(in:CGRect(x:572,y:43,width:630,height:630))
            label(c,"Shadow",68,628,42,268,left:true)
            label(c,"0.4.1",285,633,24,102,weight:.semibold)
            let tag = CGRect(x:72,y:485,width:r.loading ? 156:198,height:44)
            pill(c,tag,22,ink)
            label(c,r.loading ? "LOADING" : "FREE ROAM",tag.midX,tag.minY+12,21,172,weight:.heavy,tint:paper)
            label(c,r.loading ? "Stretch" : "Happy",60,338,127,455,left:true)
            label(c,r.loading ? "& spin" : "Claps",60,219,127,463,left:true)
            label(c,r.name+"  ·  "+(r.loading ? "Dachshund":"Black cat"),72,137,32,486,left:true,weight:.bold)
        } else {
            for (j,r) in pair.enumerated() {
                let panel=CGRect(x:15+633*j,y:15,width:617,height:690)
                pill(c,panel,45,r.hue)
                c.setFillColor(color(0xffffff,0.27))
                c.fillEllipse(in:CGRect(x:panel.midX-231,y:185,width:462,height:462))
                label(c,r.title,panel.midX,98,54,544)
                let desc = r.style?.title ?? CatModel.breeds[r.name] ?? CatModel.family(named:r.name).rawValue.capitalized
                label(c,r.name+"  ·  "+desc,panel.midX,55,26,550,weight:.semibold)
            }
        }
        return c.makeImage()!
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        if CommandLine.arguments.contains("--cast") { try cast();return }
        if CommandLine.arguments.contains("--sets") {
            for look in PetMeme.allCases { print(look.rawValue) }
            return
        }
        if CommandLine.arguments.contains("--set") {
            guard let key = CommandLine.arguments.last, let look = PetMeme(rawValue: key)
            else { throw CocoaError(.fileReadCorruptFile) }
            try replay(look)
            return
        }
        let inspect=CommandLine.arguments.contains("--inspect")
        let c=page()
        for (idx,pair) in scenes.enumerated() {
            let people=pair.map(Player.init)
            let card=backdrop(pair)
            let hero=pair.count==1
            let count=Int(ceil(60*pair.map(\.seconds).max()!))+34
            let start=mix.count
            mix += [Int32](repeating:0,count:count*400)
            for f in 0..<count {
                try autoreleasepool {
                    let show = !inspect || [8,33,49,61,71,83,100,112,124,141,156,175,194,205].contains(f)
                    if show { c.draw(card,in:bounds) }
                    for (j,player) in people.enumerated() {
                        let p=player.pose(f,start+400*f,j>0)
                        if !show { continue }
                        let w:Double = hero ? 714 : 616
                        let midX:Double = hero ? 898 : j==0 ? 323.5 : 956.5
                        let midY:Double = hero ? 366 : 405
                        let origin=CGPoint(x:640,y:player.role.loading ? 802 : 900)
                        let who=player.model
                        let magnification = player.role.size/player.options.size
                        precondition(studio.draw(who,p,on:tile,root:origin,pixels:1280 * magnification/w,
                                                  outline:!who.hasPaleLine))
                        c.draw(CatRenderer.image(tile)!,in:CGRect(x:midX-w/2,y:midY-w/2,width:w,height:w))
                    }
                    if inspect && show {
                        try save(c,String(format:"take-%02d-%03d",idx+1,f))
                    } else if show {
                        FileHandle.standardOutput.write(Data(bytesNoCopy: c.data!, count: c.bytesPerRow*c.height, deallocator:.none))
                    }
                }
            }
        }
        let peak = max(1,Int(mix.map { abs($0) }.max()!))
        let gain = min(1.7,24576/Double(peak))
        let pcm = mix.map { Int16(clamping:Int(Double($0)*gain)) }
        try PetAudio.wav(pcm,rate:24_000).write(to:output.appendingPathComponent("Riverside.wav"))
    }

    /// One small film for the offline wardrobe. Assemble the individual
    /// pieces just as the editor does, then use the unlocked reaction.
    static func replay(_ look: PetMeme) throws {
        var finish = PetFinish()
        for part in look.pieces { finish.equip(part, from: look) }
        // Each new outfit uses the same pet as its portable recipe.
        let cast: [PetMeme: String] = [
            .scholar: "Moss",
            .ranger: "Copper",
            .ember: "Comet",
            .daisy: "Velvet",
            .wire: "Russet",
            .trick: "Marsh",
            .float: "Ripple",
            .tropics: "Smudge",
            .forage: "Hazel",
            .relay: "Pecan",
            .marshal: "Stripe",
            .rose: "Petal",
            .picnic: "Nibbles",
            .dash: "Boba",
            .cinema: "Crumble",
            .parade: "Wisp",
            .midnight: "Timber",
            .wayfinder: "Tundra",
            .beekeeper: "Honey",
            .snug: "Berry"
        ]
        let model = pet(cast[look] ?? look.family.favorite).wearing(finish)
        precondition(model.meme == look)
        let hue: UInt32
        switch look.family {
        case .cat: hue = 0xffd45d
        case .dog: hue = 0xbacbf7
        case .fox: hue = 0xffbf88
        case .rabbit: hue = 0xfac3da
        case .redPanda: hue = 0xffac8a
        case .raccoon: hue = 0xcac3fa
        case .otter: hue = 0x94e0d7
        case .ferret: hue = 0xf6c88f
        case .squirrel: hue = 0xffcf82
        case .skunk: hue = 0xc0d8f9
        case .hamster: hue = 0xfaacc0
        case .guineaPig: hue = 0xa9dfca
        case .wolf: hue = 0xb6b6ff
        case .bear: hue = 0xffb782
        }
        let area = CGRect(x: 0, y: 0, width: 1280, height: 640)
        let sheet = page(1280, 640)
        sheet.setFillColor(color(hue))
        sheet.fill(area)
        sheet.setFillColor(color(0xffffff, 0.32))
        sheet.fillEllipse(in: CGRect(x: 661, y: 34, width: 572, height: 572))
        label(sheet, "Shadow", 64, 550, 36, 235, left: true)
        label(sheet, look.family.title, 232, 553, 24, 180, left: true, weight: .bold)
        label(sheet, look.title, 62, 403, 74, 540, left: true)
        label(sheet, look.action, 65, 347, 43, 532, left: true, weight: .bold)
        for (i, slot) in look.pieces.enumerated() {
            let y = 194.0 + 29 * Double(look.pieces.count - 1) - 58 * Double(i)
            let circle = CGRect(x: 66, y: y - 18, width: 36, height: 36)
            sheet.setFillColor(color(ink))
            sheet.fillEllipse(in: circle)
            sheet.setStrokeColor(color(paper))
            sheet.setLineWidth(3.8)
            sheet.setLineCap(.round)
            sheet.setLineJoin(.round)
            sheet.move(to: CGPoint(x: 76, y: y))
            sheet.addLine(to: CGPoint(x: 82, y: y - 6))
            sheet.addLine(to: CGPoint(x: 92, y: y + 6))
            sheet.strokePath()
            label(sheet, slot.name(in: look)!, 120, y - 12, 33, 470, left: true, weight: .semibold)
        }
        let backdrop = sheet.makeImage()!
        let framing = StudioPreview.Framing(model, .idle, look.heading, replay: look.kind)
        let duration = sc_flourish_seconds(look.kind)
        precondition(duration > 0)
        let count = Int(ceil(60 * duration)) + 40
        mix = [Int32](repeating: 0, count: count * 400)
        var timer = EffectTiming()
        for i in 0..<count {
            autoreleasepool {
                let t = Double(i) / 60
                let phase = (0.085 + t / Clip.idle.seconds).truncatingRemainder(dividingBy: 1)
                let progress = min(1, max(0, (t - 0.25) / duration))
                if let sound = timer.accent(look.kind, at: progress) { accent(sound, i * 400, 2.0) }
                let (pose, root) = framing.pose(model, .idle, look.heading, 1280, phase, progress: progress)
                precondition(studio.draw(model, pose, on: tile, root: root, pixels: 1, outline: !model.hasPaleLine))
                sheet.draw(backdrop, in: area)
                sheet.draw(CatRenderer.image(tile)!, in: CGRect(x: 627, y: 0, width: 640, height: 640))
                FileHandle.standardOutput.write(Data(bytesNoCopy: sheet.data!, count: sheet.bytesPerRow * sheet.height,
                                                      deallocator: .none))
            }
        }
        let peak = max(1, Int(mix.map { abs($0) }.max()!))
        let gain = min(1.7, 22_000 / Double(peak))
        let pcm = mix.map { Int16(clamping: Int(Double($0) * gain)) }
        try PetAudio.wav(pcm, rate: 24_000).write(to: output.appendingPathComponent(look.rawValue + ".wav"))
    }
}
