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
    private static func arm(_ dx: Double, _ dy: Double, _ tip: Double, _ open: Bool, _ four: Bool) -> Double
    {
        let x = abs(dx)
        let y = abs(dy)
        let depth = tip * (four ? 0.31 : 0.40)
        let base = tip - depth
        let width = depth * (four ? 0.8 : 0.88)
        let shaft = hypot(max(0, x - base - depth * 0.68), y) - 0.97
        let t = min(1, max(0, ((x - base) * depth - (y - width) * width) / (depth * depth + width * width)))
        let slash = hypot(x - base - t * depth, y - width + t * width)
        if open { return min(shaft, slash - 1.07) }
        let point = min(slash, hypot(x - base, max(0, y - width)))
        return min(shaft, (x >= base && y * depth <= (tip - x) * width ? -point : point) - 0.46)
    }
    /// Signed distances in the arrow's own coordinates, so diagonal tips
    /// get the same outlines as the horizontal and vertical ones.
    static func image(_ role: CursorArrow, style: DotStyle, scale: Double) -> CGImage {
        let size = Int((side * min(6, max(1, scale))).rounded())
        let factor = Double(size) / side
        let set = style.arrows
        let tip = set.span * 0.5 - (set.open ? 2.85 : 2.32)
        let light = style.outer ?? DotStyle.cream
        let dark = style.outline ?? DotStyle.ink
        let accent = style.inner ?? DotStyle.gold
        let axis = 1 / sqrt(2.0)
        var bytes = [UInt8](repeating: 0, count: size * size * 4)
        for row in 0..<size {
            for col in 0..<size {
                let x = (Double(col) + 0.5 - Double(size) / 2) / factor
                let y = (Double(row) + 0.5 - Double(size) / 2) / factor
                let d: Double
                switch role {
                case .horizontal: d = arm(x, y, tip, set.open, false)
                case .vertical: d = arm(y, x, tip, set.open, false)
                case .falling: d = arm((x + y) * axis, (y - x) * axis, tip, set.open, false)
                case .rising: d = arm((x - y) * axis, (y + x) * axis, tip, set.open, false)
                case .move: d = min(arm(x, y, tip, set.open, true), arm(y, x, tip, set.open, true))
                }
                let radius = min(d, hypot(x, y) - 1.85)
                let opacity = min(1, max(0, (1.92 - radius) * factor + 0.5))
                guard opacity > 0 else { continue }
                let rim = min(1, max(0, (1.03 - radius) * factor + 0.5))
                let ink = min(1, max(0, -radius * factor + 0.5))
                let index = (row * size + col) * 4
                for c in 0..<3 {
                    let shift = (2 - c) * 8
                    let l = Double((light >> shift) & 255)
                    let m = Double((dark >> shift) & 255)
                    let v = Double((accent >> shift) & 255)
                    let outer = l + (m - l) * rim
                    bytes[index + c] = UInt8(((outer + (v - outer) * ink) * opacity).rounded())
                }
                bytes[index + 3] = UInt8((255 * opacity).rounded())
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
