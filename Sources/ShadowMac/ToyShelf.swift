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
                let factor: Double = toy == .box ? 0.34 : toy == .laser ? 1.3 : 0.86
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
                    item == .mouse ? 1.2 : 1)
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

    /// The shelf and paused mouse use the first pose. During play its key,
    /// wheels, near ear and trailing thread turn as the toy moves. The small
    /// set of transparent drawings is made just once, off the drawing loop.
    static let clockwork = feltMouse(0)
    private static let windingFrames = (0..<12).map { n in
        n == 0 ? clockwork : feltMouse(Double(n) * .pi / 6)
    }
    static func mouse(at turns: Double) -> Picture {
        guard turns.isFinite, turns != 0 else { return clockwork }
        let fraction = turns - floor(turns)
        return windingFrames[min(11, Int(fraction * 12))]
    }

    private static func feltMouse(_ angle: Double) -> Picture {
        picture(CGRect(x: -36, y: -23, width: 72, height: 46)) { c in
            let plum = 0x493451, edge = 0xfffae9
            func disk(_ x: Double, _ y: Double, _ a: Double, _ b: Double) -> CGPath {
                CGPath(ellipseIn: CGRect(x: x-a, y: y-b, width: 2*a, height: 2*b), transform: nil)
            }
            func paint(_ p: CGPath, _ color: Int, _ alpha: Double = 1) {
                c.addPath(p)
                c.setFillColor(pigment(color, alpha))
                c.fillPath()
            }
            func trace(_ p: CGPath, _ color: Int, _ weight: Double, _ alpha: Double = 1) {
                c.addPath(p)
                c.setStrokeColor(pigment(color, alpha))
                c.setLineWidth(weight)
                c.strokePath()
            }
            func cloth(_ p: CGPath, _ colors: [Int], _ from: CGPoint, _ to: CGPoint) {
                let gradient = CGGradient(colorsSpace: CGColorSpace(name:CGColorSpace.sRGB)!,
                                          colors: colors.map { pigment($0) } as CFArray, locations: nil)!
                c.saveGState()
                c.addPath(p)
                c.clip()
                c.drawLinearGradient(gradient, start:from, end:to, options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
                c.restoreGState()
            }
            func point(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x:x,y:y) }
            func string(_ a: CGPoint, _ b: CGPoint, _ control: CGPoint) -> CGPath {
                let path = CGMutablePath()
                path.move(to:a)
                path.addQuadCurve(to:b,control:control)
                return path
            }

            // A single soft pear-shaped piece from the nose to the rump.
            let body = CGMutablePath()
            body.move(to:point(-29,-7))
            body.addCurve(to:point(-4,11),control1:point(-22,-1),control2:point(-19,10))
            body.addCurve(to:point(18,-4),control1:point(8,13.5),control2:point(18,6.5))
            body.addCurve(to:point(1,-15.7),control1:point(18,-13.1),control2:point(11,-15.7))
            body.addCurve(to:point(-29,-7),control1:point(-13,-16),control2:point(-26,-13.7))
            body.closeSubpath()
            let earLift = 0.83*sin(angle)
            let ear = disk(-7+earLift, 9.1+0.55*cos(angle), 10.0, 10.55)
            let farEar = disk(-15,9,6.2,7.4)
            let nose = disk(-28.3,-6.86,3.14,2.7)
            let keyX = 10.7, wind = 0.27 + 0.73*abs(cos(angle))
            let stem = string(point(7,6),point(keyX,14.6),point(9,10))
            let tail = CGMutablePath()
            tail.move(to:point(12,-8))
            tail.addCurve(to:point(25,1.4),control1:point(20,-10),control2:point(28,-8))
            tail.addCurve(to:point(32,7+2.8*sin(angle - .pi/4)),
                          control1:point(22,11),control2:point(30+1.6*cos(angle),14))
            // A pale keyline keeps the smallest toy legible in night rooms.
            trace(tail,edge,4.9)
            for x in [-14.5,8.0] { trace(disk(x,-14,4.9,4.9),edge,3.4) }
            trace(stem,edge,5.4)
            for side in [-1.0,1] { trace(disk(keyX+side*3.44*wind,15.8,3.56*wind,3.65),edge,4.8) }
            for p in [body as CGPath,farEar,ear,nose] { trace(p,edge,3.7) }

            trace(tail,0xa54d71,3.65)
            trace(tail,0xff9eb1,2.25)
            trace(tail,0xffdfcc,0.52)
            paint(disk(32,7+2.8*sin(angle - .pi/4),1.39,1.39),0xffb6bb)
            trace(stem,0x85503a,3.6)
            trace(stem,0xffca58,1.98)
            for side in [-1.0,1] {
                let x = keyX + side*3.44*wind
                let handle = disk(x,15.8,3.56*wind,3.65)
                trace(handle,0x915027,3.32)
                trace(handle,0xffbd42,2.02)
                trace(string(point(x-2*wind,18.6),point(x+1.2*wind,19.28),point(x,19.92)),0xfff1b0,0.86)
            }
            for x in [-14.5,8.0] {
                paint(disk(x,-14,5.24,5.24),plum)
                paint(disk(x,-14.7,3.63,3.65),0xd47838)
                paint(disk(x,-14,3.1,3.1),0xffcb5f)
                paint(disk(x+1.85*cos(angle*3),-14+1.85*sin(angle*3),0.72,0.72),0xfff5c9)
                paint(disk(x,-14,1.13,1.13),plum)
            }
            paint(farEar,0x8e72af)
            trace(farEar,plum,1.08)
            cloth(body,[0xe3dbff,0xb7a0ec,0x8d71bd,0x6d5291],point(-4,13),point(1,-16))
            let bib = CGMutablePath()
            bib.move(to:point(-31,-3.4))
            bib.addCurve(to:point(-10,-8.6),control1:point(-22,-9.8),control2:point(-20,-5.4))
            bib.addCurve(to:point(16,-12),control1:point(1,-12.9),control2:point(9,-11))
            bib.addLine(to:point(15,-19))
            bib.addLine(to:point(-32,-19))
            bib.closeSubpath()
            c.saveGState()
            c.addPath(body)
            c.clip()
            cloth(bib,[0xfff5de,0xecc1bf],point(-9,-8),point(-9,-17))
            let seam = string(point(-3,-14.1),point(4.6,10),point(6.7,-5))
            trace(seam,0x72579e,0.71,0.78)
            c.setLineDash(phase:0,lengths:[1.8,2.08])
            trace(string(point(-1.35,-14),point(5.7,10),point(8.18,-4.7)),0xffefd0,0.87,0.97)
            c.restoreGState()
            trace(body,plum,1.14)
            // Two nested velvet folds catch the light along the top of the ear.
            cloth(ear,[0xf6ecff,0xc8aeed,0x9376bd],point(-10,19),point(-3,0))
            trace(ear,plum,1.12)
            let inner = disk(-7.0+earLift,9.22+0.41*cos(angle),6.86,7.4)
            cloth(inner,[0xffccbf,0xff96ad,0xcb5a86],point(-7,16),point(-7,2))
            trace(inner,0x99517e,0.86)
            trace(string(point(-12.4+earLift,10),point(-7.8+earLift,15),point(-12.5+earLift,14.2)),0xffebda,1.12)
            trace(string(point(-9.6+earLift,4.54),point(-2.7+earLift,6.46),point(-6.19+earLift,9.07)),0xbd557b,1.20,0.68)
            paint(disk(-13.6,-5.66,3.30,1.86),0xff94ac,0.74)
            paint(disk(-18.44,-0.28,2.96,3.52),0x352443)
            paint(disk(-19.3,0.99,1.07,1.18),0xfffbf0)
            paint(disk(-17.75,-1.84,0.6,0.54),0xbea5ee)
            trace(string(point(-25.83,-9.22),point(-21.4,-9.23),point(-23,-11.1)),plum,0.86)
            trace(string(point(-22.7,-5.5),point(-32.02,0.3),point(-26.1,-1.13)),plum,0.73)
            trace(string(point(-22.8,-6.6),point(-33.1,-3.56),point(-26.1,-3.45)),plum,0.68)
            paint(nose,0xf77e99)
            trace(nose,plum,1.08)
            paint(disk(-29.24,-6.07,1.08,0.57),0xffecd9)
        }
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
