import AppKit
import ShadowCore

// The picture of a cat's face for menus and settings, by the app's own renderer:
//   face <cat file> <picture.png>
let arguments = CommandLine.arguments
guard arguments.count == 3, let model = CatModel(url: URL(fileURLWithPath: arguments[1])),
    let studio = CatRenderer.shared
else {
    FileHandle.standardError.write(Data("face <cat file> <picture.png>\n".utf8))
    exit(2)
}
let side = 144
// He sits and looks this way. The size is what makes his head fill the picture.
let size = Double(side) * 1.62
var p = SCPortrait()
sc_model_portrait(model.handle, Int32(SCSit.rawValue), 0.02, -0.42, size, &p)
let middle = CGPoint(x: Double(side) * 0.5, y: Double(side) * model.faceCenter)
guard let canvas = studio.canvas(wide: side, high: side),
    studio.draw(
        model, p, on: canvas, root: CGPoint(x: middle.x - p.head.x, y: middle.y - p.head.y), pixels: 1),
    let image = CatRenderer.image(canvas),
    let file = NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
else { exit(1) }
try file.write(to: URL(fileURLWithPath: arguments[2]))
