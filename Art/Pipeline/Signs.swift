// Small pictures for the Windows app, exactly as the Mac draws them:
//   signs <folder>
// Signs.png has the little signs about him, one below the other in the order of SCMarkKind, and
// Toys.png the toys of his room, in the order of Toys.cpp. The others are his head for the
// notification area, light and dark, in every size it can need.
// script/windows_art.sh builds and runs this.
import AppKit
import ShadowCore

@main enum Main {
    static let folder = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
    static func page(_ wide: Int, _ high: Int) -> CGContext {
        CGContext(
            data: nil, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: 0,
            space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    }
    static func save(_ page: CGContext, _ name: String) {
        let png = NSBitmapImageRep(cgImage: page.makeImage()!).representation(using: .png, properties: [:])!
        try! png.write(to: folder.appendingPathComponent(name))
    }
    static func main() {
        let side = Signs.side, count = Int(SCMarkKindCount.rawValue)
        let all = page(side, side * count)
        for kind in 0..<count {
            all.saveGState()
            all.translateBy(x: 0, y: CGFloat(side * (count - kind))) // measured from the top left
            all.scaleBy(x: 1, y: -1)
            Signs.draw(SCMarkKind(UInt32(kind)), all)
            all.restoreGState()
        }
        save(all, "Signs.png")
        let toys = [ToyArt.shade] + ToyArt.fish + [ToyArt.laser, ToyArt.wing, ToyArt.body, ToyArt.boxBack, ToyArt.boxFront,
            ToyArt.tennis] + ToyArt.biscuit
        let shelf = page(toys.map(\.image.width).max()!, toys.map(\.image.height).reduce(0, +))
        var top = shelf.height
        for toy in toys {
            top -= toy.image.height
            shelf.draw(toy.image, in: CGRect(x: 0, y: top, width: toy.image.width, height: toy.image.height))
            print("Toys.png: \(toy.image.width) x \(toy.image.height), anchor \(toy.anchor.x), \(1 - toy.anchor.y)")
        }
        save(shelf, "Toys.png")
        for side in [16, 20, 24, 28, 32, 40, 48, 64] {
            for (name, tone) in [("light", 1.0), ("dark", 0.08)] {
                let c = page(side, side), k = Double(side) / 20
                c.scaleBy(x: k, y: k)
                c.translateBy(x: 0, y: 0.9)
                c.setFillColor(CGColor(gray: tone, alpha: 1))
                c.addPath(head())
                c.fillPath(using: .evenOdd)
                save(c, "head-\(name)-\(side).png")
                c.clear(CGRect(x: 0, y: -1, width: 20, height: 21))
                c.addPath(dog())
                c.fillPath()
                save(c, "dog-\(name)-\(side).png")
            }
        }
    }
    /// The same as in MenuBar.swift.
    static func head() -> CGPath {
        let p = CGMutablePath()
        func curve(_ x: Double, _ y: Double, _ a: Double, _ b: Double, _ c: Double, _ d: Double) {
            p.addCurve(to: CGPoint(x: x, y: y), control1: CGPoint(x: a, y: b), control2: CGPoint(x: c, y: d))
        }
        p.move(to: CGPoint(x: 1.8, y: 8.8))
        curve(3.2, 16.8, 1.8, 11.5, 1.8, 16.8)
        curve(8.3, 13.1, 4.4, 16.8, 6.3, 14.3)
        curve(11.7, 13.1, 9.2, 12.65, 10.8, 12.65)
        curve(16.8, 16.8, 13.7, 14.3, 15.6, 16.8)
        curve(18.2, 8.8, 18.2, 16.8, 18.2, 11.5)
        curve(10, 1.4, 18.6, 3.2, 14.9, 1.4)
        curve(1.8, 8.8, 5.1, 1.4, 1.4, 3.2)
        p.closeSubpath()
        for x in [6.55, 13.45] {
            p.addEllipse(in: CGRect(x: x - 2.03, y: 5.3, width: 4.06, height: 4.06))
            p.addEllipse(in: CGRect(x: x - 0.93, y: 6.4, width: 1.86, height: 1.86))
        }
        return p
    }
    /// A dog, made to go with him: a rounder head with a nose, and ears that hang.
    static func dog() -> CGPath {
        let skull = CGMutablePath()
        skull.move(to: CGPoint(x: 10, y: 1.3))
        skull.addCurve(to: CGPoint(x: 15.6, y: 7.2), control1: CGPoint(x: 13.2, y: 1.3), control2: CGPoint(x: 15.0, y: 3.9))
        skull.addCurve(to: CGPoint(x: 10, y: 16.9), control1: CGPoint(x: 16.7, y: 13.1), control2: CGPoint(x: 14.0, y: 16.9))
        skull.addCurve(to: CGPoint(x: 4.4, y: 7.2), control1: CGPoint(x: 6.0, y: 16.9), control2: CGPoint(x: 3.3, y: 13.1))
        skull.addCurve(to: CGPoint(x: 10, y: 1.3), control1: CGPoint(x: 5.0, y: 3.9), control2: CGPoint(x: 6.8, y: 1.3))
        let ear = CGMutablePath()
        ear.move(to: CGPoint(x: 6.9, y: 16.9))
        ear.addCurve(to: CGPoint(x: 0.7, y: 9.0), control1: CGPoint(x: 3.3, y: 17.8), control2: CGPoint(x: 0.7, y: 13.6))
        ear.addCurve(to: CGPoint(x: 3.1, y: 4.9), control1: CGPoint(x: 0.7, y: 6.3), control2: CGPoint(x: 1.6, y: 4.9))
        ear.addCurve(to: CGPoint(x: 5.6, y: 9.0), control1: CGPoint(x: 4.9, y: 4.9), control2: CGPoint(x: 5.2, y: 6.9))
        ear.addCurve(to: CGPoint(x: 6.9, y: 16.9), control1: CGPoint(x: 6.0, y: 11.6), control2: CGPoint(x: 6.4, y: 14.4))
        var mirror = CGAffineTransform(translationX: 20, y: 0).scaledBy(x: -1, y: 1)
        let ears = ear.union(ear.copy(using: &mirror)!)
        // The ears lie on the head, with a line of nothing around them.
        let around = ears.copy(strokingWithWidth: 1.7, lineCap: .round, lineJoin: .round, miterLimit: 4).union(ears)
        let holes = CGMutablePath()
        for x in [7.55, 12.45] { holes.addEllipse(in: CGRect(x: x - 1.02, y: 7.5, width: 2.04, height: 2.3)) }
        holes.addEllipse(in: CGRect(x: 8.5, y: 3.7, width: 3.0, height: 2.1))
        return skull.subtracting(around).union(ears).subtracting(holes)
    }
}
