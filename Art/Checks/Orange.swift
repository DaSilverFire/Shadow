import AppKit
import ShadowCore
@testable import ShadowMac

/// Link against the testable app, then pass a fresh output folder and the
/// directory of .cat files. This fixture uses only local offscreen surfaces.
@main @MainActor enum OrangeCheck {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args=CommandLine.arguments
        let source=URL(fileURLWithPath:args[2])
        let dest=URL(fileURLWithPath:args[1])
        try FileManager.default.createDirectory(at:dest,withIntermediateDirectories:false)
        let files=try FileManager.default.contentsOfDirectory(at:source,includingPropertiesForKeys:nil)
            .filter{$0.pathExtension=="cat"}.sorted{$0.lastPathComponent<$1.lastPathComponent}
        precondition(!files.isEmpty && PetFinish.Hat.allCases[36] == .orange)
        var pictures=0, seen=0
        for url in files {
            try autoreleasepool {
                let pet=CatModel(url:url)!
                var finish=pet.finish
                let clean=finish
                finish.wardrobe.hat = .orange
                let dressed=pet.wearing(finish)
                guard let gear=dressed.trim, gear.indices.count>0 else {
                    preconditionFailure("Missing orange on \(pet.name)")
                }
                for v in gear.vertices {
                    precondition(v.position.0.isFinite && v.position.1.isFinite && v.position.2.isFinite)
                    precondition(v.bones.0==5 && v.weights.0==255)
                }
                precondition(gear.indices.allSatisfy { $0 < UInt32(gear.vertices.count) })
                let json=try JSONEncoder().encode(finish)
                let other=try JSONDecoder().decode(PetFinish.self,from:json)
                precondition(other==finish && other.wardrobe.hat == .orange)
                var dyed=other
                dyed.wardrobe.hatTint=0xffbc40
                let dyeBytes=try JSONEncoder().encode(dyed)
                let again=try JSONDecoder().decode(PetFinish.self,from:dyeBytes)
                precondition(dyed==again)
                finish.wardrobe.hat = .none
                precondition(finish==clean && dressed.wearing(finish).finish==clean)
                seen+=1
                if args.contains("--all") || CatModel.habitats[pet.name] != nil || ["Shadow","Biscuit","Clover","Pepper"].contains(pet.name) {
                    let side=340
                    let c=CGContext(data:nil,width:4*side,height:2*side,bitsPerComponent:8,bytesPerRow:4*side*4,
                        space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
                    let views:[(Clip,Double,Double)]=[(.idle,0,0.04),(.idle,-0.69,0.27),(.idle,1.48,0.21),(.idle,3.13,0.21),
                                                        (.sit,-0.42,0.02),(.run,-1.04,0.136),(.sleep,0.65,0.29),(.belly,-0.21,0.52)]
                    for (j,v) in views.enumerated() {
                        let pic=StudioPreview.image(dressed,clip:v.0,yaw:v.1,pixels:side*2,phase:v.2)!
                        let rect=CGRect(x:(j%4)*side,y:(1-j/4)*side,width:side,height:side)
                        c.setFillColor(j%2==0 ? CGColor(srgbRed:0.97,green:0.92,blue:0.84,alpha:1) : CGColor(srgbRed:0.79,green:0.88,blue:0.96,alpha:1))
                        c.fill(rect);c.interpolationQuality = .high;c.draw(pic,in:rect);pictures+=1
                    }
                    try PhotoLens.png(c.makeImage()!)!.write(to:dest.appendingPathComponent(pet.name+".png"))
                    try dressed.faceData()!.write(to:dest.appendingPathComponent(pet.name+"-icon.png"))
                }
            }
        }
        print("Orange hat with color, reset and round trip on",seen,"models and",pictures,"views.")
    }
}
