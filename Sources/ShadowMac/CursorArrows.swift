import AppKit
import SwiftUI

/// The tip length uses logical points. The same shape is sampled at the
/// screen's scale and at a higher density for the enlarged previews.
struct ArrowStyle: Codable, Equatable {
    var length = 24.0
    var open = false
    var titleBars = true
    var span: Double { length.isFinite ? min(28, max(20, length)) : 24 }
}

enum CursorArrow: String, CaseIterable {
    case horizontal = "Horizontal"
    case vertical = "Vertical"
    case falling = "Top left to bottom right"
    case rising = "Bottom left to top right"
    case move = "Move"

    init?(resource name: String) {
        switch name.lowercased() {
        case "resizeleftright", "resizeleft", "resizeright", "resizeeast", "resizewest", "resizeeastwest":
            self = .horizontal
        case "resizeupdown", "resizeup", "resizedown", "resizenorth", "resizesouth", "resizenorthsouth":
            self = .vertical
        case "resizenorthwest", "resizesoutheast", "resizenorthwestsoutheast":
            self = .falling
        case "resizenortheast", "resizesouthwest", "resizenortheastsouthwest":
            self = .rising
        case "move": self = .move
        default: return nil
        }
    }

    /// A custom splitter has two long rails between two short arrows.
    /// Work only on cursor alpha, never the pixels behind the cursor.
    static func divider(_ mask: [Bool], width: Int, height: Int, hot: CGPoint) -> CursorArrow? {
        guard (9...256).contains(width), (9...256).contains(height), mask.count == width * height else {
            return nil
        }
        var x0 = width
        var y0 = height
        var x1 = 0
        var y1 = 0
        for i in mask.indices where mask[i] {
            x0 = min(x0, i % width)
            y0 = min(y0, i / width)
            x1 = max(x1, i % width)
            y1 = max(y1, i / width)
        }
        let w = x1 - x0 + 1
        let h = y1 - y0 + 1
        let across = w > h
        let a = max(w, h)
        let b = min(w, h)
        guard a >= 12, b >= 9, Double(a) >= 1.06 * Double(b), Double(a) <= 1.75 * Double(b),
            abs(Double(x0 + x1 + 1) * 0.5 - hot.x) <= Double(w) * 0.16,
            abs(Double(y0 + y1 + 1) * 0.5 - hot.y) <= Double(h) * 0.16
        else { return nil }
        var bars = 0
        var wings = [0, 0]
        var shafts = [0, 0]
        var prior = false
        for u in 0..<a {
            var load = 0
            var middle = false
            for v in 0..<b {
                let x = x0 + (across ? u : v)
                let y = y0 + (across ? v : u)
                if mask[y * width + x] {
                    load += 1
                    if abs(Double(v) + 0.5 - Double(b) * 0.5) < Double(b) * 0.13 { middle = true }
                }
            }
            let rail = Double(load) >= 0.74 * Double(b)
            let outside = abs(Double(u) + 0.5 - Double(a) * 0.5) >= Double(a) * 0.19
            if rail && outside { return nil }
            if rail && !prior { bars += 1 }
            prior = rail
            if outside {
                let side = u < a / 2 ? 0 : 1
                wings[side] += load
                if middle { shafts[side] += 1 }
            }
        }
        let small = Double(min(wings[0], wings[1]))
        guard bars == 2, small >= Double(b) * 0.5, small >= Double(max(wings[0], wings[1])) * 0.46,
            Double(min(shafts[0], shafts[1])) >= Double(a) * 0.12
        else { return nil }
        return across ? .horizontal : .vertical
    }
}

enum ArrowInk {
    static let side = 32.0

    /// One wing reflected about the shaft. The open cradle has a shallow
    /// bend. A solid wing doubles back into a scooped shoulder at its heel.
    private static func arm(_ dx: Double, _ dy: Double, _ reach: Double, _ open: Bool, _ four: Bool) -> Double {
        let x = abs(dx), y = abs(dy)
        let tip = reach - (open ? 2.81 : 2.38)
        let wing = four ? 2.32 + (reach - 10) * 0.32 : 4.52 + (reach - 12) * 0.31
        let shaft = hypot(max(0, x - tip + 0.54), y) - (four ? 0.93 : 1.08)
        // A circular arc between the tip and heel, bowed outward by
        // about a tenth of the chord. Clip to the two end radii.
        let heel = four ? max(tip - wing, wing + 4.05) : tip - wing * 1.01
        let depth = tip - heel
        let length = hypot(depth, wing)
        let along = ((tip - x) * depth + y * wing) / length - length * 0.5
        let normal = ((x - tip) * wing + y * depth) / length
        let offset = (open ? 1.28 : 1.16) * length
        let circle = hypot(along, normal + offset) - hypot(offset, length * 0.5)
        let outside = abs(along) * offset <= (normal + offset) * length * 0.5
            ? abs(circle) : hypot(along - (along < 0 ? -0.5 : 0.5) * length, normal)
        if open { return min(shaft, outside - (four ? 0.84 : 1.0)) }
        // Slightly concave trailing edge. Its normal gives a close local
        // distance within the wing, with a round cap just past the end.
        let scoop = depth * 0.24
        let u = min(1, y / wing)
        let inner = heel + scoop * (1 - u * u)
        let shoulder = y > wing ? hypot(x - heel, y - wing) : abs(x - inner) / hypot(1, 2 * scoop * u / wing)
        let distance = min(outside, shoulder)
        let inside = y <= wing && x >= inner && circle <= 0
        return min(shaft, (inside ? -distance : distance) - 0.57)
    }

    static func image(_ role: CursorArrow, style: DotStyle, scale: Double) -> CGImage {
        let size = Int((side * min(6, max(1, scale))).rounded())
        let factor = Double(size) / side
        let set = style.arrows
        let reach = set.span / 2
        func rgb(_ value: UInt32) -> SIMD3<Double> {
            SIMD3(Double((value >> 16) & 255), Double((value >> 8) & 255), Double(value & 255))
        }
        let cream = rgb(style.outer ?? DotStyle.cream)
        let line = rgb(style.outline ?? DotStyle.ink)
        let enamel = rgb(style.inner ?? DotStyle.gold)
        let shine = rgb(DotStyle.cream)
        let shade = style.inner == nil ? rgb(0xca5d10) : line
        let axis = 1 / sqrt(2.0)
        func shape(_ x: Double, _ y: Double) -> Double {
            switch role {
            case .horizontal: return arm(x, y, reach, set.open, false)
            case .vertical: return arm(y, x, reach, set.open, false)
            case .falling: return arm((x + y) * axis, (y - x) * axis, reach, set.open, false)
            case .rising: return arm((x - y) * axis, (y + x) * axis, reach, set.open, false)
            case .move: return arm(max(abs(x), abs(y)), min(abs(x), abs(y)), reach, set.open, true)
            }
        }
        // Sample the outlines and the central rivet in point coordinates.
        // Only the enamel catches light, so the hit point and coverage stay
        // rotationally symmetric even when the highlight faces upper left.
        let pivot = 2.03 + (reach - 12) * 0.08
        let samples = factor < 1.75 ? 3 : factor < 3.5 ? 2 : 1
        let density = factor * Double(samples)
        func cover(_ distance: Double) -> Double { min(1, max(0, 0.5 - density * distance)) }
        func blend(_ a: SIMD3<Double>, _ b: SIMD3<Double>, _ weight: Double) -> SIMD3<Double> {
            a + (b - a) * weight
        }
        var bytes = [UInt8](repeating: 0, count: size * size * 4)
        for row in 0..<size {
            for col in 0..<size {
                var sum = SIMD4<Double>.zero
                for i in 0..<samples {
                    for j in 0..<samples {
                        let x = (Double(col * samples + j) + 0.5 - Double(size * samples) / 2) / density
                        let y = (Double(row * samples + i) + 0.5 - Double(size * samples) / 2) / density
                        let rim = hypot(x, y) - pivot
                        let d = shape(x, y)
                        let alpha = cover(min(d - 1.81, rim - 1.74))
                        if alpha == 0 { continue }
                        var color = blend(cream, line, cover(min(d - 1.10, rim - 1.07)))
                        if d < 0.5 && rim > 0.75 {
                            let light = shape(x - 0.30, y - 0.43) - shape(x + 0.30, y + 0.43)
                            let bevel = min(1, max(0, 1.14 + d))
                            let body = light > 0
                                ? blend(enamel, shine, min(0.80, 0.76 * light * bevel))
                                : blend(enamel, shade, min(0.55, -0.52 * light * bevel))
                            color = blend(color, body, cover(d))
                        }
                        if rim < 1.3 {
                            color = blend(color, line, cover(rim - 1.02))
                            let shadow = min(0.58, max(0, (0.52 * x + y - 0.57) * 0.39))
                            let gem = blend(enamel, shade, shadow)
                            color = blend(color, gem, cover(rim))
                            let gleam = hypot((x + 0.66) * 0.91, (y + 0.86) * 1.09)
                            color = blend(color, shine, cover(gleam - 0.55))
                        }
                        sum += SIMD4(color.x, color.y, color.z, 255) * alpha
                    }
                }
                let index = (row * size + col) * 4
                for channel in 0..<4 {
                    bytes[index + channel] = UInt8((sum[channel] / Double(samples * samples) + 1e-9).rounded())
                }
            }
        }
        return CGImage(
            width: size, height: size, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: size * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
            provider: CGDataProvider(data: Data(bytes) as CFData)!, decode: nil,
            shouldInterpolate: true, intent: .defaultIntent)!
    }
}

/// A tab, a toolbar and a title bar can all be under the same ordinary arrow.
/// Confirm translation of this window without reading its contents or title.
struct WindowDrag {
    private var start: (number: Int, frame: CGRect, mouse: CGPoint, time: Double)?
    private var pressed = false
    private var lastMouse: CGPoint?
    private var queryUntil = -Double.infinity
    private(set) var moving = false
    var checking: Bool { start != nil }
    func requestsFrame(at time: Double) -> Bool { checking && time <= queryUntil }

    mutating func sample(
        _ mouse: CGPoint, down: Bool, candidate: Bool, number: Int,
        frame: CGRect?, now: Double
    ) -> Bool {
        guard down else {
            self = Self()
            return false
        }
        defer {
            pressed = true
            lastMouse = mouse
        }
        if moving { return true }
        if !pressed, candidate, number > 0, let frame, frame.width >= 160, frame.height >= 70,
            frame.contains(mouse), mouse.y - frame.minY <= 54, mouse.x - frame.minX > 68
        {
            start = (number, frame, mouse, now)
        }
        guard let origin = start else { return false }
        guard origin.number == number, let frame, frame.size == origin.frame.size,
            now - origin.time < 4
        else {
            start = nil
            return false
        }
        let dx = frame.minX - origin.frame.minX
        let dy = frame.minY - origin.frame.minY
        let travel = hypot(dx, dy)
        let px = mouse.x - origin.mouse.x
        let py = mouse.y - origin.mouse.y
        let distance = hypot(px, py)
        // A stationary press on a toolbar should cost no more than a normal
        // click. Allow the last geometry reply to catch up after motion ends.
        if distance >= 2 && lastMouse != mouse { queryUntil = now + 0.12 }
        if travel >= 2 && distance >= 2 && dx * px + dy * py >= travel * distance * 0.65 {
            moving = true
            start = nil
        } else if distance > 160 && travel < 2 && now - origin.time > 0.25 {
            start = nil
        }
        return moving
    }
}

/// Preserve the indicated direction from pointer-down to release even when
/// an app temporarily reverts to its standard arrow during the drag.
struct ArrowFeedback {
    private var held: CursorArrow?
    private var pressed = false
    mutating func sample(
        _ hint: CursorArrow?, overTitle: Bool, down: Bool,
        enabled: Bool, titleBars: Bool, text: TextMouse.Phase
    ) -> CursorArrow? {
        guard enabled else {
            self = Self()
            return nil
        }
        let current = text == .plain ? hint : nil
        defer { pressed = down }
        if !down {
            held = nil
            return current
        }
        if !pressed { held = current }
        if held == nil && overTitle && titleBars { held = .move }
        return held
    }
}
