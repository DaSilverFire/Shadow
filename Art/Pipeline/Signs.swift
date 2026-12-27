// Small pictures for the Windows app, exactly as the Mac draws them:
//   signs <folder>
// Signs.png has the little signs about him, one below the other in the order of SCMarkKind, and
// Toys.png the toys of his room, in the order of Toys.cpp. The others are his head for the
// notification area, light and dark, in every size it can need.
// script/windows_art.sh builds and runs this.
import AppKit
import ShadowCore
@testable import ShadowMac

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
        let woodland: [PetSpecies] = [.fox, .rabbit, .redPanda, .raccoon]
        let rows = woodland.count * 3
        let garden = page(168, rows * 144)
        for row in 0..<rows {
            let image = ToyArt.snack(woodland[row / 3], part: row % 3).image
            precondition(image.width == 168 && image.height == 144)
            garden.draw(image, in: CGRect(x: 0, y: (rows-1-row)*144, width: 168, height: 144))
        }
        save(garden, "Garden.png")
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
                for pet in ["fox", "rabbit", "panda", "raccoon"] {
                    let stamp = page(side, side)
                    stamp.translateBy(x: 0, y: CGFloat(side))
                    stamp.scaleBy(x: k, y: -k)
                    stamp.setFillColor(CGColor(gray: tone, alpha: 1))
                    stamp.addPath(familyIcon(pet))
                    stamp.fillPath(using: .evenOdd)
                    save(stamp, "\(pet)-\(name)-\(side).png")
                }
            }
        }
    }
    /// Preserve the eye cutouts even at 16 px.
    static func familyIcon(_ pet: String) -> CGPath {
        let p = CGMutablePath()
        func curve(_ x: Double, _ y: Double, _ a: Double, _ b: Double, _ u: Double, _ v: Double) {
            p.addCurve(to: CGPoint(x: u, y: v), control1: CGPoint(x: x, y: y), control2: CGPoint(x: a, y: b))
        }
        func cut(_ x: Double, _ y: Double, _ w: Double, _ h: Double) {
            p.addEllipse(in: CGRect(x: x-w, y: y-h, width: 2*w, height: 2*h))
        }
        if pet == "panda" || pet == "raccoon" {
            let panda = pet == "panda"
            // Round ear tufts and two teardrops for Jun, a pointed mask for Bandit.
            p.move(to: CGPoint(x: 2.9, y: 8.2))
            curve(-0.8, 0.7, 5.8, 0.9, 7.5, 5)
            curve(9, 4.6, 11, 4.6, 12.5, 5)
            curve(14.2, 0.9, 20.8, 0.7, 17.1, 8.2)
            if panda {
                curve(23.6, 21.8, -3.6, 21.8, 2.9, 8.2)
            } else {
                p.addLine(to: CGPoint(x: 19.8, y: 13.7))
                curve(16.2, 13.5, 13.6, 18.3, 10, 18.3)
                curve(6.4, 18.3, 3.8, 13.5, 0.2, 13.7)
                p.closeSubpath()
            }
            for x in [6.4, 13.6] {
                if panda {
                    cut(x, 8.2, 1.55, 0.95)
                    cut(x, 12.5, 1.4, 1.95)
                } else {
                    cut(x, 11.6, 3.0, 2.1)
                    cut(x, 11.6, 1.0, 1.0)
                }
            }
            cut(10, 14.9, 1.45, 1.1)
        } else if pet == "fox" {
            p.move(to: CGPoint(x: 1.8, y: 1.8))
            for (x, y) in [(7.8, 6.5), (12.2, 6.5), (18.2, 1.8), (17.1, 10.8), (19.4, 12.4)] {
                p.addLine(to: CGPoint(x: x, y: y))
            }
            curve(14.3, 13.9, 13.4, 18.4, 10, 18.8)
            curve(6.6, 18.4, 5.7, 13.9, 0.6, 12.4)
            p.addLine(to: CGPoint(x: 2.9, y: 10.8))
            p.closeSubpath()
            cut(6.6, 11.3, 1.25, 1.45)
            cut(13.4, 11.3, 1.25, 1.45)
            cut(10, 15.9, 1.5, 1)
        } else {
            p.move(to: CGPoint(x: 5.3, y: 9.3))
            curve(1.4, -1.2, 7.2, -2.5, 8.8, 7.7)
            p.addLine(to: CGPoint(x: 11.2, y: 7.7))
            curve(12.8, -2.5, 18.6, -1.2, 14.7, 9.3)
            curve(20.2, 16.3, 15.4, 19, 10, 19)
            curve(4.6, 19, -0.2, 16.3, 5.3, 9.3)
            p.closeSubpath()
            cut(7, 13.5, 1.3, 1.55)
            cut(13, 13.5, 1.3, 1.55)
            cut(10, 16.3, 1, 0.7)
        }
        return p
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
