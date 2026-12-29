import AppKit
import SwiftUI

/// Export the actual Play painting at the Windows pane sizes without opening a window.
/// Compile together with PlayScenery.swift and HearthScenery.swift.
@main enum RoomArt050 {
    static func main() throws {
        let output = URL(fileURLWithPath:CommandLine.arguments[1])
        try FileManager.default.createDirectory(at:output,withIntermediateDirectories:true)
        for scene in [PlayScene.alpine, .pond] {
            for (name,width,height,pixels) in [("Compact",380,402,3),("Regular",704,448,2),
                                             ("Wide",944,448,2),("Long",1360,448,2),("Bay",550,396,2)] {
                for night in [false,true] {
                    let size = CGSize(width:width,height:height)
                    let scale = name == "Bay" ? 1.0 : min(size.height / 448, max(0.68,size.width / 495))
                    let c = CGContext(data:nil,width:width*pixels,height:height*pixels,bitsPerComponent:8,
                        bytesPerRow:0,space:CGColorSpace(name:CGColorSpace.sRGB)!,
                        bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
                    c.translateBy(x:0,y:CGFloat(c.height))
                    c.scaleBy(x:scale*Double(pixels),y:-scale*Double(pixels))
                    let painter = RoomPainter(c:c,w:size.width/scale,h:size.height/scale,night:night)
                    if name == "Bay" {
                        c.setLineJoin(.round)
                        c.setLineCap(.round)
                        painter.hearthLandscape(scene,throughWindow:true)
                    } else { painter.draw(scene) }
                    let file = "Play-\(scene.rawValue)-\(name)-\(night ? "Night":"Day").png"
                    let rep = NSBitmapImageRep(cgImage:c.makeImage()!)
                    try rep.representation(using:.png,properties:[:])!.write(to:output.appendingPathComponent(file))
                    print(file, c.width, c.height)
                }
            }
        }
    }
}
