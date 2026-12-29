import AppKit
import ShadowCore
@testable import ShadowMac

/// Contact sheet of the full collection, made by Photo Studio itself.
@main @MainActor enum HearthGallery {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root=URL(fileURLWithPath:CommandLine.arguments[1])
        let out=URL(fileURLWithPath:CommandLine.arguments[2])
        let cast = [
            "Dahlia", "Scout", "Flint", "Cocoa",
            "Chili", "Bramble", "Puddle", "Mint",
            "Briar", "Plum", "Chips", "Toffee",
            "Luna", "Orson", "Toast", "Dottie"
        ]
        precondition(Set(cast)==Set(CatModel.hearth.keys))
        let poses:[PhotoPose] = [.trick(1),.clip(.sit),.clip(.stretch),.trick(7),
            .clip(.idle),.trick(2),.trick(4),.clip(.run),
            .trick(3),.clip(.idle),.trick(6),.clip(.sit),
            .trick(5),.trick(8),.clip(.both),.clip(.idle)]
        let scenes:[PhotoScene] = [.moon,.meadow,.coast,.cabin]
        let cell=496, height=372, pad=15
        let width=4*cell+5*pad, tall=4*height+5*pad
        let c=CGContext(data:nil,width:width,height:tall,bitsPerComponent:8,bytesPerRow:0,
                        space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        c.setFillColor(CGColor(srgbRed:0.16,green:0.12,blue:0.18,alpha:1))
        c.fill(CGRect(x:0,y:0,width:width,height:tall))
        c.interpolationQuality = .high
        for (i,name) in cast.enumerated() {
            autoreleasepool {
                let model=CatModel(url:root.appendingPathComponent(name+".cat"))!
                var shot=PhotoShot()
                shot.choose(poses[i])
                shot.scene=scenes[(i+i/4)%4]
                shot.size=0.96
                shot.degrees=[-17.0,12,-27,16][i%4]
                shot.caption=name+" · "+CatModel.hearth[name]!.breed
                let photo=PhotoLens().image(model,shot:shot)!
                let tile=CGRect(x:pad+(i%4)*(cell+pad),y:pad+(3-i/4)*(height+pad),width:cell,height:height)
                c.saveGState()
                c.addPath(CGPath(roundedRect:tile,cornerWidth:17,cornerHeight:17,transform:nil))
                c.clip()
                c.draw(photo,in:tile)
                c.restoreGState()
            }
        }
        try PhotoLens.png(c.makeImage()!)!.write(to:out)
        print("16 native portraits, 14 families, four backdrops and eight voluntary tricks")
    }
}
