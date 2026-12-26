// Render the local icon family. Input is the transparent Blender portrait.
import CoreGraphics
import Foundation
import ImageIO

let input = URL(fileURLWithPath: CommandLine.arguments[1])
let output = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
let space = CGColorSpace(name: CGColorSpace.sRGB)!
let source = CGImageSourceCreateWithURL(input as CFURL, nil)!
let head = CGImageSourceCreateImageAtIndex(source, 0, nil)!
let tile = CGMutablePath()
let exponent = 0.445
func signed(_ t: Double) -> Double { pow(abs(t), exponent) * (t < 0 ? -1 : 1) }
for i in 0...1024 {
    let t = Double(i) * Double.pi / 512
    let p = CGPoint(x: 512 + 408 * signed(cos(t)), y: 518 + 408 * signed(sin(t)))
    if i == 0 { tile.move(to: p) } else { tile.addLine(to: p) }
}
tile.closeSubpath()
func draw(_ n: Int, _ name: String) {
    let ctx = CGContext(
        data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 0, space: space,
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.scaleBy(x: CGFloat(n) / 1024, y: CGFloat(n) / 1024)
    ctx.interpolationQuality = .high
    ctx.saveGState()
    ctx.setShadow(offset: CGSize(width: 0, height: -13), blur: 25, color: CGColor(gray: 0, alpha: 0.3))
    ctx.addPath(tile)
    ctx.setFillColor(CGColor(red: 0.96, green: 0.66, blue: 0.092, alpha: 1))
    ctx.fillPath()
    ctx.restoreGState()
    ctx.addPath(tile)
    ctx.clip()
    let gold = CGGradient(
        colorsSpace: space,
        colors: [
            CGColor(red: 1, green: 0.891, blue: 0.515, alpha: 1),
            CGColor(red: 1, green: 0.759, blue: 0.223, alpha: 1),
            CGColor(red: 0.988, green: 0.654, blue: 0.119, alpha: 1),
        ] as CFArray,
        locations: [0, 0.6, 1])!
    ctx.drawLinearGradient(gold, start: CGPoint(x: 432, y: 940), end: CGPoint(x: 584, y: 70), options: [])
    ctx.addPath(tile)
    ctx.setStrokeColor(CGColor(gray: 1, alpha: 0.38))
    ctx.setLineWidth(11)
    ctx.strokePath()
    ctx.setShadow(
        offset: CGSize(width: 0, height: -9), blur: 14,
        color: CGColor(red: 0.46, green: 0.27, blue: 0, alpha: 0.24))
    ctx.draw(head, in: CGRect(x: -4, y: -7, width: 1032, height: 1032))
    let path = output.appendingPathComponent(name + ".png")
    let dst = CGImageDestinationCreateWithURL(path as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(dst, ctx.makeImage()!, nil)
    precondition(CGImageDestinationFinalize(dst))
}
for side in [16, 32, 128, 256, 512] {
    draw(side, "icon_\(side)x\(side)")
    draw(side * 2, "icon_\(side)x\(side)@2x")
}
