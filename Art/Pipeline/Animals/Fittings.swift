import AppKit
import ShadowCore
@testable import ShadowMac

/// Inspect each independent prop rig, then try it on every original and
/// saved creator shape. Use a background .app linked to the native test build.
@main @MainActor enum Fittings {
    static let actors: [PetMeme:String] = [
        .bongo:"Shadow", .huh:"Mochi", .fine:"Ranger", .bonk:"Bean",
        .sing:"Ember", .dive:"Cinder", .phone:"Frost", .leaves:"Dune",
        .pancake:"Cloud", .tax:"Button", .magic:"Clover", .moon:"Maple",
        .gnarp:"Shadow", .keyboard:"Mango", .banana:"Poppy", .toast:"Miso",
        .geeble:"Fifi", .wow:"Yuzu", .fetch:"Dash", .snoop:"Frankie",
        .buffet:"Jun", .fierce:"Saffron", .sushi:"Cedar", .lantern:"Jun",
        .bin:"Bandit", .heist:"Nutmeg", .suds:"Ash", .sleuth:"Bandit",
        .cheer:"Shadow", .solo:"Onyx", .diver:"Brook", .spa:"Skipper", .disco:"Noodle", .twist:"Churro",
        .scholar:"Moss", .ranger:"Copper", .ember:"Comet", .daisy:"Velvet",
        .wire:"Russet", .trick:"Marsh", .float:"Ripple", .tropics:"Smudge",
        .forage:"Hazel", .relay:"Pecan", .marshal:"Stripe", .rose:"Petal",
        .picnic:"Nibbles", .dash:"Boba", .cinema:"Crumble", .parade:"Wisp",
        .midnight:"Timber", .wayfinder:"Tundra", .beekeeper:"Honey", .snug:"Berry"
    ]
    static let witness: [PetMeme:Double] = [
        .bongo:0.418, .huh:0.517, .fine:0.475, .bonk:0.322, .sing:0.53, .dive:0.474,
        .phone:0.599, .leaves:0.516, .pancake:0.472, .tax:0.382, .magic:0.484, .moon:0.808,
        .gnarp:0.37, .keyboard:0.352, .banana:0.412, .toast:0.512, .geeble:0.49, .wow:0.455,
        .fetch:0.465, .snoop:0.54,
        .buffet:0.462, .fierce:0.482, .sushi:0.416, .lantern:0.537,
        .bin:0.573, .heist:0.532, .suds:0.485, .sleuth:0.585,
        .cheer:0.34, .solo:0.42, .diver:0.37, .spa:0.64, .disco:0.44, .twist:0.51,
        .scholar:0.44, .ranger:0.41, .ember:0.48, .daisy:0.5,
        .wire:0.49, .trick:0.51, .float:0.5, .tropics:0.53,
        .forage:0.3, .relay:0.58, .marshal:0.42, .rose:0.51,
        .picnic:0.41, .dash:0.45, .cinema:0.65, .parade:0.38,
        .midnight:0.58, .wayfinder:0.67, .beekeeper:0.55, .snug:0.54
    ]

    static func sheet(_ side:Int,_ cells:Int) -> CGContext {
        let c = CGContext(data:nil,width:side*cells,height:side,bitsPerComponent:8,
                          bytesPerRow:side*cells*4,space:CGColorSpace(name:CGColorSpace.sRGB)!,
                          bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.interpolationQuality = .high
        return c
    }
    static func paint(_ c:CGContext, pet:CatModel, item:PetMeme, time:Double, yaw:Double, column:Int) {
        let side = c.height, size = side*2
        let rect = CGRect(x:side*column,y:0,width:side,height:side)
        let bg = PetFinish.rgb(column % 2 == 0 ? 0xffefd3 : 0xdae8ff)
        c.setFillColor(CGColor(srgbRed:CGFloat(bg.x),green:CGFloat(bg.y),blue:CGFloat(bg.z),alpha:1))
        c.fill(rect)
        var p = SCPortrait()
        sc_model_flourish(pet.handle,item.kind,time,-1,0.061+time*0.55,yaw,Double(size)*0.687,&p)
        let renderer = CatRenderer.shared!
        let buffer = renderer.canvas(wide:size,high:size)!
        let root = CGPoint(x:Double(size)*0.5,y:Double(size)*0.739)
        precondition(renderer.draw(pet,p,on:buffer,root:root,pixels:1,outline:!pet.hasPaleLine))
        c.draw(CatRenderer.image(buffer)!,in:rect)
    }
    static func save(_ c:CGContext,_ folder:URL,_ name:String) throws {
        let data=NSBitmapImageRep(cgImage:c.makeImage()!)
        try data.representation(using:.png,properties:[:])!.write(to:folder.appendingPathComponent(name+".png"))
    }
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        // The first argument is the output directory. Specify IDs to inspect a subset.
        let args=CommandLine.arguments, folder=URL(fileURLWithPath:args[1])
        let full=args.contains("all")
        let catalog=CatModel.files()
        precondition(Set(actors.keys)==Set(PetMeme.allCases) && Set(witness.keys)==Set(actors.keys))
        let styles=PetMeme.allCases.filter{args.count < 3 || full || args.dropFirst(2).contains($0.rawValue)}
        for item in styles {
            let frame=witness[item]!
            let angles:[(Double,Double)]=[(0,-0.42),(0,2.61),(0.21,-0.24),(frame,0),(frame,item.heading),
                                        (frame,1.26),(0.704,-0.98),(0.867,0.43)]
            let page=sheet(215,angles.count)
            try autoreleasepool {
                let base=CatModel(url:catalog.first{CatModel.name($0)==actors[item]!}!)!
                precondition(item.family == base.family)
                var finish=base.finish
                finish.wearMeme(item)
                let pet=base.wearing(finish)
                for (n,shot) in angles.enumerated() {
                    paint(page,pet:pet,item:item,time:shot.0,yaw:shot.1,column:n)
                }
                try save(page,folder,"fit-"+item.rawValue)
            }
            print(item.title,item.action)
            fflush(stdout)
        }
        if full {
            var count=0
            for url in catalog {
                try autoreleasepool {
                    let base=CatModel(url:url)!
                    let matches=styles.filter{$0.family==base.family}
                    var outfits:[PetLook?] = [nil]
                    outfits += PetLook.catalog.filter{$0.base == base.name}
                    for design in outfits {
                        let page=sheet(174,matches.count)
                        for (i,item) in matches.enumerated() {
                            var finish=base.finish
                            finish.selectLook(design)
                            finish.wearMeme(item)
                            finish.keepMemeCoat=true
                            paint(page,pet:base.wearing(finish),item:item,time:witness[item]!,
                                  yaw:item.heading,column:i)
                            count+=1
                        }
                        try save(page,folder,"match-"+base.family.rawValue+"-"+(design?.id ?? base.name))
                    }
                }
            }
            print("Inspected",count,"fittings")
        }
    }
}
