// The picture behind the icons in the disk image: InstallCard.swift <Portrait.png> <folder>
// The two empty spots in the lower half are reserved for Finder's real icons.
import AppKit
import ImageIO

let art = URL(fileURLWithPath: CommandLine.arguments[1])
let output = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
let w = 680.0, h = 392.0
// Below all that. Finder's path bar would lie over the names of the icons otherwise.
let spare = 40.0
let profile = CGColorSpace(name: CGColorSpace.sRGB)!
let head = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(art as CFURL, nil)!, 0, nil)!
let gold = CGColor(red: 1, green: 0.8235, blue: 0.3412, alpha: 1)
let ink = NSColor(srgbRed: 0.1137, green: 0.0902, blue: 0.0627, alpha: 1)
func rounded(_ size: Double, _ weight: NSFont.Weight) -> NSFont {
    let plain = NSFont.systemFont(ofSize: size, weight: weight)
    return NSFont(descriptor: plain.fontDescriptor.withDesign(.rounded) ?? plain.fontDescriptor, size: size) ?? plain
}
for scale in [1, 2] {
    let ctx = CGContext(
        data: nil, width: scale * Int(w), height: scale * Int(h + spare), bitsPerComponent: 8, bytesPerRow: 0,
        space: profile, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.scaleBy(x: Double(scale), y: Double(scale))
    ctx.translateBy(x: 0, y: spare)
    ctx.interpolationQuality = .high
    ctx.setFillColor(gold)
    ctx.fill(CGRect(x: 0, y: -spare, width: w, height: h + spare))
    // Shadow in front of the moon, looking over the edge of the pale part.
    let floor = 176.0
    ctx.saveGState()
    ctx.clip(to: CGRect(x: 0, y: floor, width: w, height: h - floor))
    ctx.setFillColor(CGColor(gray: 1, alpha: 0.32))
    ctx.fillEllipse(in: CGRect(x: 392, y: 118, width: 262, height: 262))
    ctx.draw(head, in: CGRect(x: 409, y: 126, width: 228, height: 228))
    ctx.restoreGState()
    ctx.setFillColor(CGColor(gray: 1, alpha: 0.36))
    ctx.fill(CGRect(x: 0, y: -spare, width: w, height: floor + spare))
    NSGraphicsContext.current = NSGraphicsContext(cgContext: ctx, flipped: false)
    NSAttributedString(
        string: "Shadow", attributes: [.font: rounded(64, .heavy), .foregroundColor: ink, .kern: -1.8]
    ).draw(at: NSPoint(x: 42, y: 277))
    NSAttributedString(
        string: "Drag Shadow to Applications,\nthen open it.",
        attributes: [.font: rounded(17, .semibold), .foregroundColor: ink]
    ).draw(in: NSRect(x: 46, y: 214, width: 320, height: 56))
    // From one icon to the other.
    ctx.setStrokeColor(ink.cgColor)
    ctx.setLineCap(.round)
    ctx.setLineJoin(.round)
    ctx.setLineWidth(7)
    ctx.move(to: CGPoint(x: 303, y: 112))
    ctx.addLine(to: CGPoint(x: 377, y: 112))
    ctx.move(to: CGPoint(x: 356, y: 133))
    ctx.addLine(to: CGPoint(x: 377, y: 112))
    ctx.addLine(to: CGPoint(x: 356, y: 91))
    ctx.strokePath()
    let path = output.appendingPathComponent(scale == 1 ? "Shadow.png" : "Shadow@2x.png")
    let file = CGImageDestinationCreateWithURL(path as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(file, ctx.makeImage()!, nil)
    precondition(CGImageDestinationFinalize(file))
}
