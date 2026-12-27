import AppKit
import ShadowCore
@testable import ShadowMac

/// Use the same native renderer and eye framing as the picker. No windows.
@main @MainActor enum Review {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        let source = URL(fileURLWithPath: args[1])
        let dest = URL(fileURLWithPath: args[2])
        let names = args.dropFirst(3)
        let angles: [(Clip,Double)] = [(.idle,-0.05),(.idle,-0.74),(.idle,1.59),(.idle,2.68),
                                       (.sit,0.42),(.run,1.12),(.sleep,-0.17),(.purr,-0.55)]
        let cell = 260
        let scale = 2
        for name in names {
            try autoreleasepool {
                guard let pet = CatModel(url: source.appendingPathComponent(name+".cat")) else {
                    throw CocoaError(.fileReadCorruptFile)
                }
                let c = CGContext(data:nil,width:cell*angles.count,height:cell,bitsPerComponent:8,
                                  bytesPerRow:cell*4*angles.count,space:CGColorSpace(name:CGColorSpace.sRGB)!,
                                  bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
                c.interpolationQuality = .high
                for (i,take) in angles.enumerated() {
                    let rect = CGRect(x:i*cell,y:0,width:cell,height:cell)
                    let hue = PetFinish.rgb(i%2==0 ? 0xffedc8 : 0xdee6ff)
                    c.setFillColor(CGColor(srgbRed:CGFloat(hue.x),green:CGFloat(hue.y),blue:CGFloat(hue.z),alpha:1))
                    c.fill(rect)
                    let picture = StudioPreview.image(pet,clip:take.0,yaw:take.1,pixels:cell*scale)!
                    c.draw(picture,in:rect)
                }
                let picture = NSBitmapImageRep(cgImage:c.makeImage()!)
                try picture.representation(using:.png,properties:[:])!.write(to:dest.appendingPathComponent(name+"-view.png"))
                try pet.faceData()!.write(to:dest.appendingPathComponent(name+".png"))
                print(name,sc_model_mesh(pet.handle).vertexCount)
                fflush(stdout)
            }
        }
    }
}
