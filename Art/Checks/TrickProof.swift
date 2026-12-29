// Offline contact sheets from the same solver and Metal renderer as the app.
// Call this test host with an output folder followed by .cat paths. No desktop
// window, screen capture, global input or preference changes are involved.
import AppKit
import CoreText
import ImageIO
import ShadowCore
@testable import ShadowMac

@main @MainActor enum TrickProof {
    static func main() throws {
        let args = CommandLine.arguments
        precondition(args.count >= 3)
        if args[1] == "--gallery" {
            precondition(args.count == 4)
            try gallery(CatRenderer.shared!, cats: URL(fileURLWithPath: args[2],isDirectory: true),
                        output: URL(fileURLWithPath: args[3]))
            return
        }
        let folder = URL(fileURLWithPath: args[1], isDirectory: true)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        guard let renderer = CatRenderer.shared else { fatalError("Metal unavailable") }
        let size = 170
        guard let canvas = renderer.canvas(wide: size, high: size) else { fatalError("Empty canvas") }

        func sheet(_ model: CatModel, times: [Double?], turns: [Double], suffix: String) throws {
            let cols = times.count * turns.count
            let rows = Int(sc_trick_count())
            let width = size * cols, height = size * rows
            let color = CGColorSpace(name: CGColorSpace.sRGB)!
            let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8,
                                    bytesPerRow: width * 4, space: color,
                                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            context.setFillColor(CGColor(srgbRed: 0.92, green: 0.85, blue: 0.73, alpha: 1))
            context.fill(CGRect(x: 0, y: 0, width: width, height: height))
            for row in 0..<rows {
                let id = Int32(row + 1)
                for col in 0..<cols {
                    let t = times[col % times.count] ?? sc_trick_peak(id)
                    let turn = turns[col / times.count]
                    let scale = Double(size) * 0.603
                    var p = SCPortrait()
                    sc_model_trick(model.motionHandle, id, t, 1, 0.085 + t * sc_trick_seconds(id) / 5.0,
                                   turn, scale, &p)
                    precondition(p.boneCount > 0)
                    let root = CGPoint(x: Double(size) / 2, y: Double(size) * 0.797)
                    precondition(renderer.draw(model, p, on: canvas, root: root, pixels: 1, outline: false))
                    let tile = CatRenderer.image(canvas)!
                    let x = col * size, y = (rows - 1 - row) * size
                    context.draw(tile, in: CGRect(x: x, y: y, width: size, height: size))
                }
            }
            let url = folder.appendingPathComponent(model.name + "-" + suffix + ".png")
            let encoder = CGImageDestinationCreateWithURL(url as CFURL, "public.png" as CFString, 1, nil)!
            CGImageDestinationAddImage(encoder, context.makeImage()!, nil)
            precondition(CGImageDestinationFinalize(encoder))
        }
        for path in args.dropFirst(2) {
            let model = CatModel(url: URL(fileURLWithPath: path))!
            try sheet(model, times: [nil], turns: [0, -0.67, 0.67, -1.4, 1.4, 3.14], suffix: "turns")
            try sheet(model, times: [0, 0.16, 0.27, 0.365, 0.46, 0.555, 0.655, 0.78, 0.89, 1],
                      turns: [-0.22], suffix: "beats")
            print(model.name, "checked", sc_trick_count(), "tricks at six angles and ten phases")
        }
    }

    /// Stationery for the release notes. Every tile reposes and redraws the
    /// mesh at output resolution, including its own ground shadows and marks.
    static func gallery(_ renderer: CatRenderer, cats: URL, output: URL) throws {
        struct Tile {
            let name: String
            let angle, lead: Double
            let wall, sky: Int
            init(_ name: String, _ angle: Double, _ lead: Double, _ wall: Int, _ sky: Int) {
                self.name = name
                self.angle = angle
                self.lead = lead
                self.wall = wall
                self.sky = sky
            }
        }
        let tiles = [
            Tile("Dahlia", -0.17, 1, 0xffbc97, 0xffd2b9),
            Tile("Dottie", 0.31, 1, 0xa7dad5, 0xc9efed),
            Tile("Flint", -0.62, -1, 0xccc3ff, 0xe0daff),
            Tile("Chili", 0.25, 1, 0xf9ce82, 0xffe4af),
            Tile("Shadow", 0.14, 1, 0xffd175, 0xffdf95),
            Tile("Luna", -0.41, 1, 0xffacbc, 0xffcdd7),
            Tile("Cocoa", -0.38, 1, 0xb2ddfa, 0xd6ecff),
            Tile("Orson", 0.24, -1, 0xc3d99d, 0xdff1c3),
        ]
        precondition(tiles.count == Int(sc_trick_count()))
        let width = 2320, height = 1220
        let space = CGColorSpace(name: CGColorSpace.sRGB)!
        let c = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8,
                          bytesPerRow: width * 4, space: space,
                          bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        func color(_ rgb: Int, _ alpha: CGFloat = 1) -> CGColor {
            CGColor(srgbRed: CGFloat(rgb >> 16 & 255)/255,
                    green: CGFloat(rgb >> 8 & 255)/255,
                    blue: CGFloat(rgb & 255)/255, alpha: alpha)
        }
        func path(_ rect: CGRect, radius: CGFloat) -> CGPath {
            CGPath(roundedRect: rect, cornerWidth: radius, cornerHeight: radius, transform: nil)
        }
        func wash(_ start: Int, _ end: Int, _ y0: CGFloat, _ y1: CGFloat) {
            let ramp = CGGradient(colorsSpace: space, colors: [color(start), color(end)] as CFArray,
                                  locations: [0,1])!
            c.drawLinearGradient(ramp, start: CGPoint(x: 0, y: y0), end: CGPoint(x: 0, y: y1),
                                 options: [.drawsBeforeStartLocation,.drawsAfterEndLocation])
        }
        func label(_ text: String, _ size: CGFloat, _ weight: NSFont.Weight, _ x: CGFloat, _ y: CGFloat) {
            let descriptor = NSFont.systemFont(ofSize: size, weight: weight).fontDescriptor
            let font = NSFont(descriptor: descriptor.withDesign(.rounded) ?? descriptor, size: size)!
            let str = NSAttributedString(string: text, attributes: [
                .font: font, .foregroundColor: NSColor(cgColor: color(0x2e263b))!
            ])
            let line = CTLineCreateWithAttributedString(str)
            let w = CTLineGetTypographicBounds(line, nil, nil, nil)
            c.textMatrix = .identity
            c.textPosition = CGPoint(x: x - w/2, y: y)
            CTLineDraw(line, c)
        }
        func spark(_ x: CGFloat, _ y: CGFloat, _ r: CGFloat) {
            c.saveGState()
            c.translateBy(x:x, y:y)
            c.setFillColor(color(0xfff9e7, 0.97))
            c.move(to: CGPoint(x: r, y: 0))
            for i in 1...4 {
                let a = Double(i) * Double.pi / 2
                c.addQuadCurve(to: CGPoint(x: cos(a) * r, y: sin(a) * r),
                               control: CGPoint(x: cos(a - .pi / 4) * r * 0.21, y: sin(a - .pi / 4) * r * 0.21))
            }
            c.closePath()
            c.fillPath()
            c.restoreGState()
        }
        let cream = 0xfff9ed
        c.setFillColor(color(cream))
        c.fill(CGRect(x: 0, y: 0, width: width, height: height))
        let preview = renderer.canvas(wide: 420, high: 420)!
        let target = renderer.canvas(wide: 548, high: 578)!
        for (index, tile) in tiles.enumerated() {
            let col = index % 4, row = index / 4
            let id = Int32(index+1)
            let model = CatModel(url: cats.appendingPathComponent(tile.name + ".cat"))!
            c.saveGState()
            c.translateBy(x: CGFloat(22+col*576), y: CGFloat(22+(1-row)*598))
            c.addPath(path(CGRect(x: 0, y: 0, width: 548, height: 578), radius: 53))
            c.clip()
            wash(tile.wall, tile.sky, 0, 578)
            // A sunlit window with a raised sill behind each performance.
            let arch = path(CGRect(x: 80,y: 146,width: 388,height: 386), radius: 193)
            c.setFillColor(color(cream, 0.53))
            c.addPath(arch)
            c.fillPath()
            c.setFillColor(color(cream, 0.28))
            c.fillEllipse(in: CGRect(x: -300, y: -240, width: 1148, height: 487))
            c.setFillColor(color(cream, 0.14))
            c.fillEllipse(in: CGRect(x: -110, y: -183, width: 768, height: 388))
            spark(69, index % 2 == 0 ? 409 : 310, 19)
            spark(471, index % 2 == 0 ? 311 : 418, 14)
            spark(449, index % 2 == 0 ? 286 : 445, 7)

            var small = SCPortrait()
            let phase = sc_trick_peak(id)
            sc_model_trick(model.motionHandle, id, phase, tile.lead, 0.085, tile.angle, 220, &small)
            small.poolCount = 0
            let reference = CGPoint(x: 210, y: 288)
            precondition(renderer.draw(model, small, on: preview, root: reference, pixels: 1, outline: true))
            let measured = CatRenderer.image(preview)!
            let stride = measured.bytesPerRow / 4
            var left=420, right=0, top=420, bottom=0
            (measured.dataProvider!.data! as Data).withUnsafeBytes { data in
                let pixels = data.bindMemory(to: UInt32.self)
                for y in 0..<420 {
                    for x in 0..<420 where pixels[y * stride + x] >> 24 > 16 {
                        left = min(x,left)
                        right = max(x,right)
                        top = min(y,top)
                        bottom = max(y,bottom)
                    }
                }
            }
            precondition(left > 0 && right < 419 && top > 0 && bottom < 419 && right > left && bottom > top)
            let ratio = min(381.0/Double(1+right-left), 344.0/Double(1+bottom-top))
            let centerX = 274 - (Double(left+right)*0.5 - reference.x)*ratio
            let centerY = 224 - (Double(top+bottom)*0.5 - reference.y)*ratio
            var pose = SCPortrait()
            sc_model_trick(model.motionHandle, id, phase, tile.lead, 0.085, tile.angle, 220*ratio, &pose)
            precondition(renderer.draw(model, pose, on: target, root: CGPoint(x:centerX,y:centerY),
                                       pixels: 1, outline: true))
            c.draw(CatRenderer.image(target)!, in: CGRect(x: 0, y: 0, width: 548, height: 578))
            label(String(cString: sc_trick_name(id)), 51, .heavy, 274, 87)
            label(tile.name, 31, .semibold, 274, 39)
            c.restoreGState()
        }
        let writer = CGImageDestinationCreateWithURL(output as CFURL,"public.png" as CFString,1,nil)!
        CGImageDestinationAddImage(writer,c.makeImage()!,nil)
        precondition(CGImageDestinationFinalize(writer))
    }
}
