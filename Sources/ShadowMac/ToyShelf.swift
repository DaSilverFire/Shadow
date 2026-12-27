import AppKit
import SwiftUI

/// One bag per room or roaming pet. The end of a bag can't be the
/// beginning of the next one, even when moving between displays.
struct ToyBag {
    private var remaining: [PlayItem] = []
    private var last: PlayItem?
    mutating func peek() -> PlayItem {
        if remaining.isEmpty {
            remaining = PlayItem.allCases.shuffled()
            if remaining.count > 1, remaining.last == last { remaining.swapAt(0, remaining.count - 1) }
        }
        return remaining.last!
    }
    @discardableResult mutating func draw() -> PlayItem {
        let item = peek()
        remaining.removeLast()
        last = item
        return item
    }
}

/// The same eight toys are available in Play and during Free Roam.
enum PlayItem: String, CaseIterable, Identifiable {
    case ball, food, bubbles, mouse, feather, laser, butterfly, box
    var id: String { rawValue }

    var classic: Toy? {
        switch self {
        case .food: return .fish
        case .laser: return .laser
        case .butterfly: return .butterfly
        case .box: return .box
        default: return nil
        }
    }

    func title(_ family: PetSpecies) -> String {
        switch self {
        case .ball: return family.canine ? "Ball" : "Yarn"
        case .food: return family.treat
        case .bubbles: return "Bubbles"
        case .mouse: return "Mouse"
        case .feather: return "Feather"
        case .laser: return "Laser"
        case .butterfly: return "Butterfly"
        case .box: return "Box"
        }
    }
    func hint(_ family: PetSpecies) -> String {
        switch self {
        case .ball: return family.canine ? "Throw the ball to play fetch" : "Flick the yarn across the room"
        case .food: return "Drop a \(family.treat.lowercased()) for your pet"
        case .bubbles: return "Blow a stream of bubbles. Click them to pop."
        case .mouse: return "Wind up the mouse. Drag or tap to change its course."
        case .feather: return "Drag the feather to make your pet jump"
        case .laser: return "Catch the moving red dot"
        case .butterfly: return "Let a butterfly in or out"
        case .box: return "Set down a hiding place"
        }
    }
}

struct ShelfIcon: View {
    let item: PlayItem
    let family: PetSpecies
    let side: Double
    @ViewBuilder var body: some View {
        ZStack {
            if let toy = item.classic {
                let factor: Double = toy == .box ? 0.32 : toy == .laser ? 1.3 : 0.86
                ToyThing(toy: toy, family: family, scale: factor * side / 40).offset(
                    y: toy == .box ? side * 0.22 : 0)
            } else if item == .ball && !family.canine {
                picture(ToyArt.yarn, 1)
            } else if item == .bubbles {
                picture(ToyArt.soap, 0.72).offset(x: -side * 0.16, y: side * 0.10)
                picture(ToyArt.soap, 0.53).offset(x: side * 0.22, y: -side * 0.22)
                picture(ToyArt.soap, 0.27).offset(x: side * 0.27, y: side * 0.23)
            } else {
                picture(
                    item == .mouse ? ToyArt.clockwork : item == .feather ? ToyArt.plume : ToyArt.tennis,
                    item == .mouse ? 1.14 : 1)
            }
        }.frame(width: side, height: side).accessibilityHidden(true)
    }
    private func picture(_ art: ToyArt.Picture, _ factor: Double) -> some View {
        Image(decorative: art.image, scale: ToyArt.density).resizable().scaledToFit()
            .frame(width: side * factor, height: side * factor)
    }
}

extension ToyArt {
    static let yarn: Picture = {
        guard
            let image = NSImage(named: "Tangerine")?.cgImage(forProposedRect: nil, context: nil, hints: nil)
        else { return tennis }
        return Picture(image: image, size: CGSize(width: 46, height: 46), anchor: CGPoint(x: 0.5, y: 0.5))
    }()

    private static func pigment(_ n: Int, _ a: Double = 1) -> CGColor {
        CGColor(
            srgbRed: Double(n >> 16 & 255) / 255, green: Double(n >> 8 & 255) / 255,
            blue: Double(n & 255) / 255, alpha: a)
    }

    static let soap = picture(CGRect(x: -25, y: -25, width: 50, height: 50)) { c in
        c.saveGState()
        c.addEllipse(in: CGRect(x: -22, y: -22, width: 44, height: 44))
        c.clip()
        let colors = [
            pigment(0x83dcff, 0.92), pigment(0xbceaff, 0.48), pigment(0xb7b2ff, 0.23),
            pigment(0xffafd6, 0.77), pigment(0xf9ffd2, 0.9),
        ]
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!, colors: colors as CFArray, locations: nil)!
        c.drawLinearGradient(
            g, start: CGPoint(x: -9, y: 21), end: CGPoint(x: 9, y: -21),
            options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
        c.restoreGState()
        func arc(
            _ radius: Double, _ start: Double, _ end: Double, _ width: Double, _ n: Int, _ a: Double = 1
        ) {
            c.beginPath()
            c.addArc(center: .zero, radius: radius, startAngle: start, endAngle: end, clockwise: false)
            c.setLineWidth(width)
            c.setStrokeColor(pigment(n, a))
            c.strokePath()
        }
        arc(21.8, 0, .pi * 2, 3.1, 0x514587, 0.72)
        arc(21.6, 0, .pi * 2, 1.85, 0xffffff, 0.91)
        arc(19.3, 1.4, 3.65, 2.8, 0x64eaff)
        arc(18.8, 4.05, 5.95, 3.7, 0xf897da)
        arc(17.6, 5.15, 5.61, 2, 0xffefb9)
        arc(15.7, 1.63, 2.49, 4.3, 0xffffff)
        arc(15.4, 2.89, 3.0, 3.2, 0xffffff)
        c.setFillColor(pigment(0xffffff, 0.87))
        c.fillEllipse(in: CGRect(x: 9, y: -11, width: 5, height: 4))
    }

    static let clockwork = picture(CGRect(x: -36, y: -23, width: 72, height: 46)) { c in
        let line = pigment(0x463458)
        func oval(_ x: Double, _ y: Double, _ rx: Double, _ ry: Double, _ n: Int, _ outline: Bool = false) {
            c.addEllipse(in: CGRect(x: x - rx, y: y - ry, width: 2 * rx, height: 2 * ry))
            c.setStrokeColor(line)
            c.setLineWidth(1.6)
            c.setFillColor(pigment(n))
            c.drawPath(using: outline ? .fillStroke : .fill)
        }
        for mark in [4.6, 2.1] {
            c.setStrokeColor(mark > 3 ? line : pigment(0xffaab7))
            c.setLineWidth(mark)
            c.move(to: CGPoint(x: 11, y: -9))
            c.addCurve(
                to: CGPoint(x: 32, y: 6), control1: CGPoint(x: 39, y: -13), control2: CGPoint(x: 18, y: 4))
            c.strokePath()
        }
        for x in [-13.0, 9.0] {
            oval(x, -14, 5, 5, 0x422e56, true)
            oval(x, -14, 2.4, 2.4, 0xffbe57)
        }
        c.setLineWidth(3)
        c.setStrokeColor(line)
        c.move(to: CGPoint(x: 9, y: 3))
        c.addLine(to: CGPoint(x: 12, y: 14))
        c.strokePath()
        for x in [8.0, 16.0] {
            oval(x, 14, 4.5, 4.6, 0xffb324, true)
            oval(x, 14, 1.6, 1.7, 0xffeb98)
        }
        oval(-3, -3, 21.5, 13.5, 0x9483d9, true)
        oval(-15, -7, 13.5, 8, 0xd7c8fc, true)
        oval(-4, 5, 9, 9.5, 0xa698df, true)
        oval(-4, 5, 6, 6.5, 0xfca0be)
        oval(-18, -3, 3, 3.8, 0x332845)
        oval(-19, -1.4, 0.95, 1.1, 0xffffff)
        oval(-29, -8, 3.1, 2.6, 0xfb7699, true)
        oval(8, -5, 4, 2.7, 0xbfb7f5)
    }

    static let plume = picture(CGRect(x: -26, y: -32, width: 52, height: 64)) { c in
        for (angle, base, edge) in [
            (-0.44, 0xff8778, 0xb04060), (0.74, 0x7bc9bc, 0x217b84), (0.13, 0xffc14e, 0xc56332),
        ] {
            c.saveGState()
            c.translateBy(x: -4, y: -16)
            c.rotate(by: -angle)
            c.move(to: CGPoint(x: 0, y: 0))
            c.addCurve(
                to: CGPoint(x: 1, y: 43), control1: CGPoint(x: -13, y: 10), control2: CGPoint(x: -11, y: 28)
            )
            c.addCurve(
                to: CGPoint(x: 8, y: 16), control1: CGPoint(x: 9, y: 34), control2: CGPoint(x: 11, y: 26))
            c.addLine(to: CGPoint(x: 4, y: 14))
            c.addLine(to: CGPoint(x: 8, y: 13))
            c.addQuadCurve(to: CGPoint(x: 0, y: 0), control: CGPoint(x: 7, y: 5))
            c.setFillColor(pigment(base))
            c.setStrokeColor(pigment(edge))
            c.setLineWidth(1.7)
            c.drawPath(using: .fillStroke)
            c.move(to: CGPoint(x: 0, y: -5))
            c.addLine(to: CGPoint(x: 0, y: 33))
            c.setStrokeColor(pigment(0xfff5cd))
            c.setLineWidth(1.4)
            c.strokePath()
            c.restoreGState()
        }
        c.setFillColor(pigment(0xb74354))
        c.fillEllipse(in: CGRect(x: -11, y: -24, width: 14, height: 14))
        c.setFillColor(pigment(0xffdb59))
        c.fillEllipse(in: CGRect(x: -9, y: -28, width: 10, height: 10))
        c.setStrokeColor(pigment(0x943747))
        c.setLineWidth(1.7)
        c.strokeEllipse(in: CGRect(x: -9, y: -28, width: 10, height: 10))
    }
    static let twinkle = picture(CGRect(x: -12, y: -12, width: 24, height: 24)) { c in
        for k in 0..<8 {
            let t = Double(k) * Double.pi / 4
            let r = k % 2 == 0 ? 10.5 : 3.8
            let p = CGPoint(x: r * cos(t), y: r * sin(t))
            if k == 0 { c.move(to: p) } else { c.addLine(to: p) }
        }
        c.closePath()
        c.setLineWidth(1.4)
        c.setStrokeColor(pigment(0xff8e39))
        c.setFillColor(pigment(0xfff095))
        c.drawPath(using: .fillStroke)
    }
    static let target = picture(CGRect(x: -66, y: -43, width: 132, height: 86)) { c in
        for (w, h, n) in [
            (122.0, 76.0, 0xffffff), (116, 70, 0xdf5863), (84, 50, 0xfff3d0), (52, 31, 0xd75163),
            (26, 14, 0xffd357),
        ] {
            c.setFillColor(pigment(n, 0.89))
            c.fillEllipse(in: CGRect(x: -w / 2, y: -h / 2, width: w, height: h))
        }
    }
}
