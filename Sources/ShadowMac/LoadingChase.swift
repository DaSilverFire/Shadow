import AppKit
import QuartzCore
import ShadowCore

/// Coalesce overlapping launches and wait-cursor frames into one event.
/// Only live process IDs and deadlines are held, in memory, until completion.
struct LoadWatch {
    private var pending: [pid_t: Double] = [:]
    private var cursorUntil = -Double.infinity
    private var since: Double?
    private var cancelled = false
    private var chaseNext = true
    private(set) var style = SCWaitOff
    var anticipating: Bool { since != nil || !pending.isEmpty }

    var needsFrames: Bool { anticipating && !cancelled }

    mutating func launched(_ pid: pid_t, now: Double) {
        guard pid > 0, pid != getpid() else { return }
        pending[pid] = now + 90
    }
    mutating func finished(_ pid: pid_t) { pending[pid] = nil }
    mutating func reset() {
        pending.removeAll()
        cursorUntil = -.infinity
        style = SCWaitOff
        since = nil
        cancelled = false
    }
    mutating func step(now: Double, cursor: Bool, allowed: Bool, interrupt: Bool, reduce: Bool) -> Int32 {
        if !pending.isEmpty { pending = pending.filter { $0.value > now } }
        if cursor { cursorUntil = now + 0.084 }
        guard !pending.isEmpty || now < cursorUntil else {
            style = SCWaitOff
            since = nil
            cancelled = false
            return 0
        }
        if since == nil { since = now }
        // A drag or a click gets the pet back immediately. A long launch
        // must not reclaim the pet a second time after an interruption.
        if !allowed || interrupt { cancelled = true }
        if cancelled {
            style = SCWaitOff
        } else if style == SCWaitOff, now - (since ?? now) >= 0.080 {
            style = !reduce && chaseNext ? SCWaitChase : SCWaitSpinner
            if !reduce { chaseNext.toggle() }
        }
        if reduce && style == SCWaitChase { style = SCWaitSpinner }
        return Int32(style.rawValue)
    }
}

/// The turn continues uninterrupted as the radius contracts. Reversing
/// direction during the split simply walks the current radius back to zero.
struct LoadingChase {
    static let count = 5, frames = 16
    static func canStart(_ clip: Int32) -> Bool {
        switch Clip(rawValue: clip) {
        case .idle, .loading, .sit, .walk, .run, .trot, .canter, .tiptoe, .listen: return true
        default: return false
        }
    }
    private(set) var time = 0.0
    private(set) var spread = 0.0
    private(set) var merging = false
    private var interrupted = false
    var active: Bool { spread > 0 }
    // Hold at maximum tension for a beat. Both directions follow the same
    // curve, even if an overlapping request turns a merge back into a split.
    var extensionAmount: Double { spread + 0.041 * sin(2 * .pi * spread) }

    mutating func advance(_ dt: Double, running: Bool, speed: Double, interrupt: Bool = false) {
        guard running || active else { return }
        let elapsed = min(0.084, max(0, dt))
        let rate = min(1.5, max(0.78, speed))
        merging = !running
        if running { interrupted = false } else if interrupt { interrupted = true }
        // Pulling apart takes a little more effort than springing back.
        // A deliberate click should still show the actual paw contact.
        let velocity = running ? rate / 0.64 : interrupted ? -1 / 0.135 : -rate / 0.52
        spread = min(1, max(0, spread + elapsed * velocity))
        if spread <= 0 {
            self = Self()
            return
        }
        time = (time + elapsed * rate * (0.64 + 0.36 * spread)).truncatingRemainder(dividingBy: 2.4)
    }

    private func ease(_ a: Double, _ b: Double) -> Double {
        let x = min(1, max(0, (extensionAmount - a) / (b - a)))
        return x * x * (3 - 2 * x)
    }
    var mainOpacity: Double { 1 - ease(0.549, 0.67) }
    var mainScale: Double {
        1 - 0.92 * ease(0.168, 0.682)
    }
    var squash: Double {
        let press = sin(.pi * ease(0.06, 0.32))
        let settle = sin(.pi * ease(0, 0.113))
        return 0.142 * press - 0.052 * settle
    }
    struct Runner {
        let x, y, rotation, scale, opacity, pull: Double
        let frame: Int
    }
    func runner(_ index: Int) -> Runner {
        let fraction = Double(index) / Double(Self.count)
        // Slightly offset contacts keep the five necks from pinching off
        // on the same frame. The last runner takes the last drop with it.
        let delay = 0.131 * fraction
        let pull = min(1, max(0, (extensionAmount - delay) / (1 - delay)))
        let open = ease(0.061 + delay, 0.802 + delay)
        let hop = sin(Double.pi * open)
        let radius = 0.313 * open + 0.066 * hop
        let turns = time / 2.4 + fraction
        let a = 2 * Double.pi * turns - 0.25 * (1 - open)
        let stride = 6 * time / 2.4 + fraction
        let frame = Int((stride - floor(stride)) * Double(Self.frames)) % Self.frames
        return Runner(
            x: radius * sin(a), y: radius * cos(a), rotation: -a,
            scale: 0.383 * (0.17 + 0.83 * open + 0.195 * hop),
            opacity: ease(0.287 + delay, 0.446 + delay), pull: pull,
            frame: frame)
    }
}

/// Reuse actual skeletal run poses for every runner. Each pose is drawn once
/// at small size, then shared by all five layers. There are no new windows,
/// independent animations, engine instances, timers or screen captures.
final class LoadingArt {
    let model: CatModel
    let pixels: Int
    private var pictures: [Int: CatRenderer.Canvas] = [:]
    private(set) var layers: [CALayer] = []
    private var liquid: LoadingLiquid?
    private(set) var joined = false
    var rendered: Int { pictures.count }
    static func resolution(_ tile: Double, _ density: Double) -> Int {
        min(224, max(48, Int((tile * 0.42 * density / 16).rounded(.up)) * 16))
    }
    init(_ model: CatModel, pixels: Int, parent: CALayer? = nil) {
        self.model = model
        self.pixels = pixels
        if let parent {
            for _ in 0..<LoadingChase.count {
                let l = CALayer()
                l.contentsGravity = .resize
                l.magnificationFilter = .linear
                l.minificationFilter = .trilinear
                l.actions = [
                    "position": NSNull(), "contents": NSNull(), "opacity": NSNull(), "transform": NSNull(),
                ]
                parent.addSublayer(l)
                layers.append(l)
            }
        }
    }
    func frame(_ index: Int) -> CatRenderer.Canvas? {
        if let picture = pictures[index] { return picture }
        guard (0..<LoadingChase.frames).contains(index), let studio = CatRenderer.shared,
            let canvas = studio.canvas(wide: pixels, high: pixels)
        else { return nil }
        let t = Double(index) / Double(LoadingChase.frames)
        let side = Double(pixels)
        let heading = 1.39 + 0.073 * sin(2 * .pi * t)
        var pose = model.portrait(.run, phase: t, yaw: heading, size: side * 0.619)
        pose.poolCount = 0
        pose.markCount = 0
        guard
            studio.draw(
                model, pose, on: canvas, root: CGPoint(x: side * 0.51, y: side * 0.711), pixels: 1,
                outline: true)
        else {
            return nil
        }
        pictures[index] = canvas
        return canvas
    }
    func show(
        _ chase: LoadingChase, center: CGPoint, tile: Double, opacity: Double,
        portrait: SCPortrait, outline: Bool
    ) -> Bool {
        joined = false
        if chase.spread < 0.99, let first = layers.first {
            if liquid == nil { liquid = LoadingLiquid(model: model, pixels: pixels) }
            if let canvas = liquid?.draw(chase, portrait: portrait, outline: outline, runner: frame) {
                let d = tile * LoadingLiquid.width
                first.bounds = CGRect(x: 0, y: 0, width: d, height: d)
                first.position = center
                first.setAffineTransform(.identity)
                first.contents = canvas.surface
                first.opacity = Float(opacity)
                for layer in layers.dropFirst() { layer.opacity = 0 }
                joined = true
                return true
            }
        }
        // The steady orbit has no compositor work. Only the five shared
        // run poses remain. It also works on a Mac without the liquid pass.
        if chase.spread == 1 { liquid = nil }
        for (i, l) in layers.enumerated() {
            let runner = chase.runner(i)
            l.opacity = Float(opacity * runner.opacity)
            guard runner.opacity > 0.002 else { continue }
            guard let canvas = frame(runner.frame) else { return false }
            let d = tile * runner.scale
            l.bounds = CGRect(x: 0, y: 0, width: d, height: d)
            l.position = CGPoint(x: center.x + runner.x * tile, y: center.y + runner.y * tile)
            l.setAffineTransform(CGAffineTransform(rotationAngle: runner.rotation))
            l.contents = canvas.surface
        }
        return true
    }
    func clear() {
        for layer in layers {
            layer.contents = nil
            layer.removeFromSuperlayer()
        }
        pictures.removeAll()
        liquid = nil
        layers.removeAll()
    }
}
