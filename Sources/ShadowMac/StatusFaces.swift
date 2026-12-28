import AppKit

/// One template at 20 × 18 points. The system supplies the foreground
/// for light, dark, disabled and highlighted menu items. All the small
/// details are cutouts, including Shadow's original pair of gold rings.
extension MenuBar {
    private static let faces = Dictionary(uniqueKeysWithValues: PetSpecies.allCases.map {
        ($0, $0 == .cat ? symbol() : drawFace($0))
    })

    static func icon(for family: PetSpecies) -> NSImage { faces[family]! }

    private static func drawFace(_ family: PetSpecies) -> NSImage {
        let art = NSImage(size: NSSize(width: 20, height: 18), flipped: false) { _ in
            guard let c = NSGraphicsContext.current?.cgContext else { return false }
            c.saveGState()
            defer { c.restoreGState() }
            c.setFillColor(CGColor(gray: 0, alpha: 1))
            c.setStrokeColor(CGColor(gray: 0, alpha: 1))
            c.setLineCap(.round)
            func dot(_ x: Double, _ y: Double, _ w: Double, _ h: Double) {
                c.fillEllipse(in: CGRect(x: x - w/2, y: y - h/2, width: w, height: h))
            }
            func start(_ x: Double, _ y: Double) {
                c.move(to: CGPoint(x: x, y: y))
            }
            func line(_ x: Double, _ y: Double) {
                c.addLine(to: CGPoint(x: x, y: y))
            }
            func curve(_ x: Double, _ y: Double, _ ax: Double, _ ay: Double, _ bx: Double, _ by: Double) {
                c.addCurve(to: CGPoint(x: x, y: y), control1: CGPoint(x: ax, y: ay), control2: CGPoint(x: bx, y: by))
            }
            func pair(_ half: () -> Void) {
                c.saveGState()
                half()
                c.restoreGState()
                c.saveGState()
                c.translateBy(x: 20, y: 0)
                c.scaleBy(x: -1, y: 1)
                half()
                c.restoreGState()
            }
            switch family {
            case .cat:
                return false // The cache uses the original Shadow artwork.
            case .dog:
                // The narrow open strokes separate the floppy ears.
                dot(10, 8.1, 13.8, 13.7)
                pair {
                    start(7, 14)
                    curve(1, 8.4, 3.8, 15.5, 1, 12.4)
                    curve(4.6, 5.2, 0.4, 4.2, 2.4, 3.5)
                    line(7, 14)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    c.setLineWidth(1.04)
                    start(3.3, 4.2)
                    curve(5, 11.8, 4.4, 5.9, 3.9, 9.4)
                    c.strokePath()
                    dot(7.05, 9.02, 2.18, 2.34)
                }
                c.setBlendMode(.clear)
                dot(10, 5.3, 7.2, 5.2)
                c.setBlendMode(.normal)
                dot(10, 6.07, 3.9, 2.57)
                c.setLineWidth(1.09)
                start(10, 5.2)
                line(10, 2)
                c.strokePath()
            case .squirrel, .hamster, .guineaPig, .skunk, .bear:
                let tall = family == .squirrel
                let tiny = family == .guineaPig
                let large = family == .bear
                let striped = family == .skunk
                let ex = tall ? 5.65 : large ? 4.3 : tiny ? 3.5 : 4.79
                pair {
                    dot(ex, tall ? 13.18 : tiny ? 10.6 : 12.45, large ? 6.75 : 5, tall ? 8.5 : 6)
                    c.setBlendMode(.clear)
                    dot(ex, tall ? 13.07 : tiny ? 10.7 : 12.45, large ? 3.3 : 2.28, tall ? 5.6 : 3.3)
                }
                dot(10, 7.87, tiny ? 16.1 : 15.35, large ? 13.41 : 12.21)
                if !large && !striped {
                    pair { dot(5.36, 5.7, tiny ? 7.3 : 8.1, 7.12) }
                }
                c.setBlendMode(.clear)
                pair { dot(6.55, 8.16, tall ? 2.9 : 2.1, tall ? 3.14 : 2.36) }
                if striped || tiny {
                    start(tiny ? 6.5 : 7.95, 14)
                    curve(10, 8, 9, 12.45, 9.22, 8.15)
                    curve(12.05, 14, 10.82, 8.42, 11, 12.4)
                    c.fillPath()
                }
                if large {
                    dot(10, 5.75, 7.35, 5.37)
                    c.setBlendMode(.normal)
                    dot(10, 6.5, 3.62, 2.24)
                    c.setLineWidth(1.2)
                    start(10, 6.5); line(10, 3.5); c.strokePath()
                } else {
                    dot(10, 5.8, striped ? 3.4 : 2.2, 1.7)
                    if family == .hamster || tall { dot(10, 3.2, 1.82, 1.63) }
                }
            case .wolf:
                pair {
                    start(1.55, 16.9)
                    curve(9.95, 13.6, 5.35, 16.7, 6.35, 13.4)
                    line(10.1, 1.06)
                    line(1.4, 6.13)
                    line(3, 6.55)
                    line(0.6, 9.02)
                    line(2.2, 9.34)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    start(3.2, 14.9); line(6.2, 13.08); line(3.7, 11.4); c.fillPath()
                    start(4.7, 9.65); curve(8.44, 8, 5.77, 9.67, 7.54, 8.54)
                    curve(4.7, 9.65, 7.31, 6.26, 5.29, 7.73); c.fillPath()
                }
                c.setBlendMode(.clear)
                dot(10, 4.01, 3.45, 1.98)
            case .fox:
                // High straight ears and a narrow white wedge on each cheek.
                dot(10, 8.35, 14.9, 11.35)
                pair {
                    start(2.7, 8.8)
                    curve(1.8, 16.6, 1.7, 12.4, 1.2, 16.1)
                    curve(8.9, 12.9, 2.6, 17.1, 7.1, 14.3)
                    c.fillPath()
                    start(1.05, 6.61)
                    curve(3.6, 10.7, 2.25, 7.92, 2.66, 9.4)
                    line(10.1, 12)
                    line(10.1, 1.24)
                    curve(1.05, 6.61, 8.35, 1.34, 4.9, 4.99)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    start(3.16, 14.61)
                    line(6.1, 13.19)
                    line(3.63, 11.45)
                    c.fillPath()
                    dot(6.91, 9.26, 2.04, 2.21)
                    start(3.65, 7.12)
                    curve(9.42, 3.4, 6.24, 7.28, 7.45, 6.76)
                    curve(3.65, 7.12, 6.31, 5.29, 5.24, 5.49)
                    c.fillPath()
                }
                c.setBlendMode(.clear)
                dot(10, 4.23, 2.58, 1.7)
            case .rabbit:
                pair {
                    start(5, 8)
                    curve(3.66, 16.84, 3.38, 10.91, 2.31, 16.18)
                    curve(9.02, 9.04, 6.4, 18.04, 8.56, 13.57)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    c.setLineWidth(1.19)
                    start(5.13, 14.87)
                    curve(6.56, 9.44, 5.38, 14.65, 6.31, 11.62)
                    c.strokePath()
                }
                dot(10, 6.44, 13.6, 10.64)
                c.setBlendMode(.clear)
                for x in [7.08, 12.92] { dot(x, 6.93, 2.07, 2.37) }
                dot(10, 4.8, 2.1, 1.57)
            case .redPanda:
                // Tufts, pale brow spots and the two wide tear markings.
                pair {
                    start(2.8, 9.37)
                    curve(2.64, 16.11, 1.17, 12.33, 1.31, 15.72)
                    curve(8.27, 12.43, 4.09, 16.73, 7.16, 14.86)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    dot(4.52, 12.94, 3.32, 3.38)
                }
                dot(10, 7.76, 17.33, 12.84)
                pair {
                    c.setBlendMode(.clear)
                    dot(6.5, 11.37, 3.12, 1.94)
                    dot(6.78, 8.51, 1.9, 2.02)
                    start(3.3, 8.68)
                    curve(7.5, 4.23, 5.93, 6.44, 5.16, 6.23)
                    curve(3.3, 8.68, 4.8, 4.66, 3.07, 5.47)
                    c.fillPath()
                }
                c.setBlendMode(.clear)
                dot(10, 5.26, 5.87, 4.53)
                c.setBlendMode(.normal)
                dot(10, 6, 2.66, 1.81)
            case .raccoon:
                // Pointed ears over a broad dark eye band.
                dot(10, 8.02, 16.88, 12.5)
                pair {
                    start(2.86, 9.46)
                    curve(3.43, 16.3, 2.41, 11.3, 2.61, 16.23)
                    curve(8.75, 12.87, 4.79, 16.28, 7.94, 14.48)
                    c.fillPath()
                    c.setBlendMode(.clear)
                    start(2.65, 8.38)
                    curve(9.55, 8.78, 4.45, 11.66, 6.58, 13.6)
                    curve(2.65, 8.38, 6.33, 10.41, 5.37, 10.24)
                    c.fillPath()
                    dot(6.05, 7.82, 2.2, 1.98)
                }
                c.setBlendMode(.clear)
                start(10, 7.49)
                curve(16.2, 5.23, 12.02, 7.53, 12.07, 4.33)
                curve(3.8, 5.23, 13.93, 1.42, 6.07, 1.42)
                curve(10, 7.49, 7.93, 4.33, 7.98, 7.53)
                c.fillPath()
                c.setBlendMode(.normal)
                dot(10, 5.16, 3.38, 2.15)
            case .otter:
                // Low ears, two bright cheeks and a short pair of whiskers.
                for x in [3.5, 16.5] { dot(x, 12, 4.7, 4.8) }
                dot(10, 8.5, 16.5, 14.2)
                c.setLineWidth(1.1)
                for s in [-1.0, 1.0] {
                    for k in [0.0, 1.0] {
                        c.move(to: CGPoint(x: 10+s*5.5, y: 5.6+1.6*k))
                        c.addLine(to: CGPoint(x: 10+s*(8.35+0.75*k), y: 4.6+2.5*k))
                        c.strokePath()
                    }
                }
                c.setBlendMode(.clear)
                for x in [6.0, 14.0] { dot(x, 9.8, 2.3, 2.3) }
                c.move(to: CGPoint(x: 10, y: 3.95))
                curve(5.3, 5.25, 8.2, 2.68, 5.3, 3.3)
                curve(10, 8.25, 5.3, 7.38, 7.85, 8.25)
                curve(14.7, 5.25, 12.15, 8.25, 14.7, 7.38)
                curve(10, 3.95, 14.7, 3.3, 11.8, 2.68)
                c.fillPath()
            case .ferret:
                // Round ear rims and a swept mask meeting at the nose.
                for x in [4.2, 15.8] {
                    dot(x, 13.1, 6.25, 6.4)
                    c.setBlendMode(.clear)
                    dot(x, 13.1, 2.85, 3.15)
                    c.setBlendMode(.normal)
                }
                c.move(to: CGPoint(x: 10, y: 15))
                curve(18, 8.1, 14.9, 15, 18, 11.9)
                curve(10, 1.45, 18, 4.8, 12.85, 1.45)
                curve(2, 8.1, 7.15, 1.45, 2, 4.8)
                curve(10, 15, 2, 11.9, 5.1, 15)
                c.fillPath()
                c.setBlendMode(.clear)
                c.move(to: CGPoint(x: 10, y: 8.55))
                curve(4.1, 10.35, 8.25, 8.85, 5.9, 11.65)
                curve(7.5, 5.85, 2.85, 8.28, 5.2, 6.2)
                curve(12.5, 5.85, 9.25, 2.6, 10.75, 2.6)
                curve(15.9, 10.35, 14.8, 6.2, 17.15, 8.28)
                curve(10, 8.55, 14.1, 11.65, 11.75, 8.85)
                c.fillPath()
                c.setBlendMode(.normal)
                for x in [6.6, 13.4] { dot(x, 8.35, 2.2, 2.35) }
            }
            if family == .otter || family == .ferret {
                c.setBlendMode(.normal)
                dot(10, family == .otter ? 6.35 : 5.72, family == .otter ? 3.35 : 2.5, 2.05)
            }
            return true
        }
        art.isTemplate = true
        return art
    }
}
