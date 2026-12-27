import AppKit
import ShadowCore

/// Fast asleep he does the same thing over and over: one breath, and his little z's. It is
/// the same when he listens to music. So each is drawn once, a few pictures at a time, and
/// then the window server plays them by itself for as long as it lasts. This app has next
/// to nothing to do meanwhile, which is how he spends most of his day.
final class Reel {
    /// What the pictures were made for. If any of it changes they have to be made again.
    struct Scene: Equatable {
        let cat: ObjectIdentifier
        let root: CGPoint
        let span: Double
        let yaw: Double
        let density: Double
        /// How long the two rounds are, his own and that of his signs.
        let breath: Double
        let snore: Double
        /// Time between two pictures, more or less. In his sleep nothing is quick.
        let beat: Double
        var asleep: Bool { beat > 0.08 }
    }
    /// How he will look, some seconds from now.
    typealias Foresight = (Double) -> SCPortrait?

    let scene: Scene
    let from: Double
    /// Time between two pictures. Asleep both rounds keep to the same one, so that the
    /// screen changes no more often than it has to.
    private let breathStep: Double
    private let snoreStep: Double
    private let breaths: Int
    private let snores: Int
    private(set) var bodies: [CatRenderer.Canvas] = []
    private(set) var signs: [CatRenderer.Canvas] = []
    /// Where his head is at each picture of the breath. The z's go along with it.
    private(set) var heads: [CGPoint] = []
    private let body = CALayer()
    private let carried = CALayer()
    private let sign = CALayer()
    private var lip: DreamLip?
    private(set) var mouths: [CGPoint] = []
    private var dream: DreamPlayer?
    private(set) var nextDream: Double
    var dreaming: DreamKind? { dream?.kind }
    private(set) var isPlaying = false
    var isReady: Bool { bodies.count == breaths && signs.count == snores }

    /// Parts of the tile around the anchor. Leave room for the full muzzle
    /// of a sleeping dachshund and the tip of a swaying cat tail.
    private var room: (left: Double, up: Double, right: Double, down: Double) {
        if !scene.asleep { return (0.51, 0.62, 0.51, 0.22) }
        if family == .rabbit || family == .fox { return (0.451, 0.552, 0.451, 0.165) }
        if dressed { return dog ? (0.415, 0.505, 0.415, 0.155) : (0.391, 0.505, 0.391, 0.14) }
        return dog ? (0.41, 0.45, 0.41, 0.145) : (0.36, 0.45, 0.36, 0.13)
    }
    private var family: PetSpecies = .cat
    private var dog: Bool { family.canine }
    private var dressed = false
    /// The z's, from the middle of his head.
    private static let air = (left: -0.10, up: 0.44, right: 0.28, down: -0.06)

    init(_ scene: Scene, now: Double) {
        self.scene = scene
        from = now
        nextDream = scene.asleep ? now + .random(in: 7...15) : .infinity
        breaths = max(1, Int((scene.breath / scene.beat).rounded()))
        snores = max(1, Int((scene.snore / max(scene.beat, 1.0 / 15)).rounded()))
        breathStep = scene.breath / Double(breaths)
        snoreStep = scene.snore / Double(snores)
        for layer in [body, carried, sign] {
            layer.anchorPoint = .zero
            layer.contentsGravity = .bottomLeft
            layer.contentsScale = scene.density
            layer.actions = [
                "contents": NSNull(), "position": NSNull(), "bounds": NSNull(), "sublayers": NSNull(),
            ]
        }
        carried.addSublayer(sign)
    }

    /// The part of the view that a picture covers, on whole pixels, and where the point
    /// it hangs from is in it, in pixels from its top left.
    private func frame(
        around p: CGPoint, _ parts: (left: Double, up: Double, right: Double, down: Double)
    ) -> (corner: CGPoint, wide: Int, high: Int, point: CGPoint) {
        let tile = scene.span * 4.76
        let k = scene.density
        let x = ((p.x - parts.left * tile) * k).rounded(.down) / k
        let y = ((p.y - parts.down * tile) * k).rounded(.down) / k
        let wide = Int(((parts.left + parts.right) * tile * k).rounded(.up)) + 1
        let high = Int(((parts.up + parts.down) * tile * k).rounded(.up)) + 1
        return (CGPoint(x: x, y: y), wide, high, CGPoint(x: (p.x - x) * k, y: Double(high) - (p.y - y) * k))
    }
    private func ahead(of time: Double, now: Double, every loop: Double) -> Double {
        let d = (time - now).truncatingRemainder(dividingBy: loop)
        return d < 0 ? d + loop : d
    }
    /// Draw up to `count` more pictures. False if he can't be foreseen or drawn.
    func prepare(
        _ count: Int, _ model: CatModel, now: Double, _ studio: CatRenderer, foresee: Foresight
    ) -> Bool {
        if bodies.isEmpty {
            family = model.family
            dressed = model.meme != nil || !model.finish.wardrobe.isPlain
            if scene.asleep { lip = DreamLip(model) }
        }
        for _ in 0..<count where !isReady {
            if bodies.count < breaths {
                let time = from + Double(bodies.count) * breathStep
                guard var p = foresee(ahead(of: time, now: now, every: scene.breath)) else { return false }
                p.markCount = 0
                let f = frame(around: scene.root, room)
                guard let canvas = studio.canvas(wide: f.wide, high: f.high),
                    studio.draw(model, p, on: canvas, root: f.point, pixels: scene.density)
                else { return false }
                bodies.append(canvas)
                heads.append(CGPoint(x: p.head.x, y: -p.head.y))
                if let spot = lip?.position(p) {
                    mouths.append(CGPoint(x: scene.root.x + spot.x, y: scene.root.y + spot.y))
                }
            } else {
                let time = from + Double(signs.count) * snoreStep
                guard let p = foresee(ahead(of: time, now: now, every: scene.snore)) else { return false }
                let f = frame(around: .zero, Self.air)
                // The marks are measured from his root, and here his head is what stays put.
                let root = CGPoint(
                    x: f.point.x - p.head.x * scene.density, y: f.point.y - p.head.y * scene.density)
                guard let canvas = studio.canvas(wide: f.wide, high: f.high),
                    studio.draw(model, p, on: canvas, root: root, pixels: scene.density, body: false)
                else { return false }
                signs.append(canvas)
            }
        }
        return true
    }

    /// What shows at some moment: which pictures, and where their lower left corners are.
    func shown(at time: Double) -> (body: Int, corner: CGPoint, sign: Int, over: CGPoint) {
        func turn(_ loop: Double, _ step: Double, _ n: Int) -> Int {
            min(n - 1, Int(ahead(of: time, now: from, every: loop) / step))
        }
        let i = turn(scene.breath, breathStep, breaths)
        return (i, frame(around: scene.root, room).corner, turn(scene.snore, snoreStep, snores), over(i))
    }
    private func over(_ i: Int) -> CGPoint {
        let k = scene.density
        let base = frame(around: .zero, Self.air).corner
        let x = scene.root.x + heads[i].x
        let y = scene.root.y + heads[i].y
        return CGPoint(x: (x * k).rounded() / k + base.x, y: (y * k).rounded() / k + base.y)
    }

    private func repeatTrack(_ key: String, _ values: [Any], _ seconds: Double, in layer: CALayer)
        -> CAKeyframeAnimation
    {
        let track = CAKeyframeAnimation(keyPath: key)
        track.calculationMode = .discrete
        track.values = values
        track.keyTimes = (0...values.count).map { NSNumber(value: Double($0) / Double(values.count)) }
        track.duration = seconds
        track.repeatCount = .infinity
        track.isRemovedOnCompletion = false
        track.beginTime = layer.convertTime(from, from: nil)
        // Nothing happens between two pictures.
        let rate = Float(1 / scene.beat)
        track.preferredFrameRateRange = CAFrameRateRange(
            minimum: rate * 0.8, maximum: rate * 2.4, preferred: rate)
        return track
    }

    /// Hand the pictures over. They start in the middle, wherever he is by now.
    func play(in layer: CALayer) {
        guard isReady, !isPlaying else { return }
        isPlaying = true
        func loop(_ key: String, _ values: [Any], _ seconds: Double) -> CAKeyframeAnimation {
            repeatTrack(key, values, seconds, in: layer)
        }
        func size(_ canvas: CatRenderer.Canvas) -> CGRect {
            CGRect(
                x: 0, y: 0, width: Double(canvas.wide) / scene.density,
                height: Double(canvas.high) / scene.density)
        }
        body.bounds = size(bodies[0])
        body.position = frame(around: scene.root, room).corner
        body.contents = bodies[0].surface
        sign.bounds = size(signs[0])
        sign.contents = signs[0].surface
        carried.position = over(0)
        layer.addSublayer(body)
        layer.addSublayer(carried)
        body.add(loop("contents", bodies.map(\.surface), scene.breath), forKey: "breath")
        sign.add(loop("contents", signs.map(\.surface), scene.snore), forKey: "snore")
        carried.add(
            loop("position", heads.indices.map { NSValue(point: over($0)) }, scene.breath), forKey: "head")
    }

    /// Called on the existing half-second sleep check. A visit owns no
    /// timers or canvases, and never changes the time of the next breath.
    func dreamIfDue(in layer: CALayer, now: Double, allowed: Bool, picker: inout DreamPicker) {
        guard isPlaying, scene.asleep else { return }
        if let dream {
            if allowed && now < dream.end && dream.bounds == layer.bounds { return }
            dream.stop()
            self.dream = nil
        }
        guard now >= nextDream else { return }
        nextDream = now + .random(in: 20...42)
        guard allowed else { return }
        let base = frame(around: .zero, Self.air).corner
        let h = over(0)
        let head = CGPoint(x: h.x - base.x, y: h.y - base.y)
        guard
            let layout = DreamLayout(
                head: head, root: scene.root, tile: scene.span * 4.76, bounds: layer.bounds)
        else { return }
        var random = SystemRandomNumberGenerator()
        let kind = picker.next(for: family, using: &random)
        let duration = Double.random(in: 6.2...8.6, using: &random)
        let motion = DreamMotion(kind: kind, layout: layout, duration: duration)
        let mouth =
            kind.food && mouths.count == heads.count
            ? repeatTrack("position", mouths.map { NSValue(point: $0) }, scene.breath, in: layer) : nil
        dream = DreamPlayer(
            motion, start: now, parent: layer, sign: sign, carried: carried,
            offset: CGPoint(x: -base.x, y: -base.y), mouth: mouth)
        nextDream += duration
    }

    func end() {
        dream?.stop()
        dream = nil
        for layer in [body, carried, sign] {
            layer.removeAllAnimations()
            layer.contents = nil
        }
        body.removeFromSuperlayer()
        carried.removeFromSuperlayer()
        isPlaying = false
    }
}
