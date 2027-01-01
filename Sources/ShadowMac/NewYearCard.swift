import AppKit
import ShadowCore

/// A draft keeps the same greeting and exact fireworks instant for preview,
/// copy and save, even if a save panel remains open across midnight.
struct NewYearCard: Equatable {
    static func year(at date: Date, zone: TimeZone = .current) -> Int {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = zone
        let d = calendar.dateComponents([.year, .month], from: date)
        return Int(sc_new_year_number(Int32(d.year ?? 1), Int32(d.month ?? 1)))
    }

    let year: Int
    private(set) var time = 0.0
    static let duration = Double(SCNewYearSeconds)

    init(date: Date = Date(), zone: TimeZone = .current) {
        year = Self.year(at: date, zone: zone)
    }

    /// A completed show rests on the fully open bursts again.
    mutating func seek(_ seconds: Double) {
        time = (0..<Self.duration).contains(seconds) ? seconds : 0
    }

    func paint(in bounds: CGRect, on c: CGContext) {
        c.saveGState()
        defer { c.restoreGState() }
        c.clip(to: bounds)
        c.translateBy(x: bounds.minX, y: bounds.minY)
        c.scaleBy(x: bounds.width / 612, y: bounds.height / 400)
        c.setLineCap(.round)
        let art = RoomPainter(c: c, w: 612, h: 400, night: true)
        withUnsafeTemporaryAllocation(of: SCNewYearMark.self, capacity: Int(SCNewYearLimit)) { marks in
            let n = sc_new_year_draw(marks.baseAddress, Int32(marks.count), time, Int32(year), 0)
            for i in 0..<Int(n) {
                let m = marks[i]
                let x = Double(m.x), y = Double(m.y), u = Double(m.u), v = Double(m.v)
                let rgb = Int(m.rgb), alpha = Double(m.alpha)
                switch Int(m.kind) {
                case SCNewYearLine:
                    c.setStrokeColor(art.color(rgb, alpha))
                    c.setLineWidth(CGFloat(m.width))
                    c.move(to: CGPoint(x: x, y: y))
                    c.addLine(to: CGPoint(x: u, y: v))
                    c.strokePath()
                case SCNewYearDisc: art.oval(x, y, u, v, rgb, alpha)
                case SCNewYearRect: art.rect(x, y, u, v, 0, rgb, alpha)
                case SCNewYearGlow:
                    art.at(x, y) {
                        c.scaleBy(x: u, y: v)
                        art.glow(0, 0, 1, rgb, alpha)
                    }
                case SCNewYearSpark: art.spark(x, y, u, rgb, alpha)
                case SCNewYearTri: art.fill([x, y, u, v, Double(m.width), Double(m.height)], rgb, alpha)
                case SCNewYearWash: art.wash(y, y + v, rgb, Int(m.endRGB), alpha)
                default: break
                }
            }
        }
    }
}
