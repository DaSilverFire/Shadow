import Foundation

/// Follow the pointer around the outside of an alert. Interpolating screen
/// coordinates between opposite edges would pass straight over its buttons.
struct DialogTrack {
    private var position: CGFloat?
    private var side: Int?
    private var previous: Double?
    private var dimensions: CGSize = .zero

    mutating func follow(_ pointer: CGPoint, around box: CGRect, in area: CGRect,
                         size: Double, now: Double, reduced: Bool) -> CGPoint? {
        let radius = 0.82 * size
        let safe = area.insetBy(dx: radius + 2, dy: radius + 2)
        let rim = box.insetBy(dx: -radius - 18, dy: -radius - 18)
        let width = rim.width, height = rim.height
        let length = 2 * (width + height)
        let x = min(width, max(0, pointer.x - rim.minX))
        let y = min(height, max(0, pointer.y - rim.minY))
        let targets = [x, width + y, 2 * width + height - x, length - y]
        func point(_ offset: CGFloat) -> CGPoint {
            var s = offset.truncatingRemainder(dividingBy: length)
            if s < 0 { s += length }
            if s < width { return CGPoint(x: rim.minX + s, y: rim.minY) }
            if s < width + height { return CGPoint(x: rim.maxX, y: rim.minY + s - width) }
            if s < length - height { return CGPoint(x: rim.minX + length - height - s, y: rim.maxY) }
            return CGPoint(x: rim.minX, y: rim.minY + length - s)
        }
        let dt = now - (previous ?? now)
        if dimensions != rim.size || dt < 0 || dt > 0.25 { self = DialogTrack() }
        previous = now
        dimensions = rim.size
        // Prefer the current edge in a tie. A one-point twitch near the
        // middle of a large sheet must not send him around to the other side.
        func cost(_ i: Int) -> Double {
            let p = point(targets[i])
            return hypot(p.x - pointer.x, p.y - pointer.y) + (side == i ? 0 : size * 0.36)
        }
        let valid = targets.indices.filter { safe.contains(point(targets[$0])) }
        guard let next = valid.min(by: { cost($0) < cost($1) }) else {
            self = DialogTrack()
            return PointerGuide.position(at: pointer, in: area, size: size, avoiding: box)
        }
        side = next
        let target = targets[next]
        guard !reduced, let start = position, safe.contains(point(start)) else {
            position = target
            return point(target)
        }
        // A sheet against a display edge can leave only one way around.
        // The entire path is in bounds if every intervening corner is.
        func fits(_ delta: CGFloat) -> Bool {
            if safe.contains(rim) { return true }
            for corner in [0, width, width + height, length - height] {
                let forward = (corner - start + length).truncatingRemainder(dividingBy: length)
                let offset = delta < 0 ? forward - length : forward
                if abs(offset) < abs(delta) && !safe.contains(point(corner)) { return false }
            }
            return true
        }
        var delta = target - start
        if abs(delta) > length / 2 { delta += delta > 0 ? -length : length }
        if !fits(delta) {
            delta += delta > 0 ? -length : length
            if !fits(delta) { return point(start) }
        }
        let elapsed = max(0, min(dt, 1.0 / 30))
        let limit = max(760, 20 * size) * elapsed
        let step = abs(delta) < 0.25 ? delta : delta * (1 - exp(-elapsed / 0.060))
        let offset = start + min(limit, max(-limit, step))
        position = (offset + length).truncatingRemainder(dividingBy: length)
        return point(offset)
    }
}
