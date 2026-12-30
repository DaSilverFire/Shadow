import AppKit
import ShadowCore
import simd

enum DreamKind: String, CaseIterable {
    case fish, yarn, mouse, butterfly, bone, ball, disc, carrot, berry, bamboo, apple
    var food: Bool {
        switch self {
        case .fish, .bone, .carrot, .berry, .bamboo, .apple: return true
        default: return false
        }
    }
    static func subjects(for family: PetSpecies) -> [Self] {
        switch family {
        case .cat: return [.fish, .yarn, .mouse, .butterfly]
        case .dog: return [.bone, .ball, .disc, .butterfly]
        case .fox: return [.berry, .mouse, .ball, .butterfly]
        case .rabbit: return [.carrot, .butterfly, .yarn, .ball]
        case .redPanda: return [.bamboo, .butterfly, .ball, .mouse]
        case .raccoon: return [.apple, .yarn, .disc, .ball]
        case .squirrel: return [.apple, .butterfly, .ball, .yarn]
        case .skunk: return [.butterfly, .apple, .yarn, .disc]
        case .hamster: return [.apple, .ball, .yarn, .disc]
        case .guineaPig: return [.carrot, .apple, .butterfly, .ball]
        case .wolf: return [.disc, .ball, .mouse, .fish]
        case .bear: return [.fish, .apple, .butterfly, .ball]
        case .otter: return [.fish, .ball, .butterfly, .disc]
        case .ferret: return [.mouse, .yarn, .disc, .butterfly]
        }
    }
}

/// A different take on every visit. A cat's daydream never enters a dog's rotation.
struct DreamPicker {
    private var previous: DreamKind?
    private var bag: [DreamKind] = []
    private var lastFamily: PetSpecies?

    mutating func next<R: RandomNumberGenerator>(for family: PetSpecies, using random: inout R) -> DreamKind {
        if lastFamily != family {
            previous = nil
            bag.removeAll()
            lastFamily = family
        }
        if bag.isEmpty {
            bag = DreamKind.subjects(for: family).shuffled(using: &random)
            if previous == nil && Bool.random(using: &random),
                let food = bag.firstIndex(where: \.food)
            {
                bag.swapAt(food, bag.count - 1)
            } else if bag.last == previous {
                bag.swapAt(0, bag.count - 1)
            }
        }
        let result = bag.removeLast()
        previous = result
        return result
    }
}

/// Follow the surface of Head (5) over the sleeping breath. Dogs meet the
/// upper lip just below the projecting button nose, including the long snout.
/// Projection uses the same rotations as poseVertex in the live renderer.
struct DreamLip {
    let rest: SIMD4<Float>
    init?(_ model: CatModel) {
        let mesh = sc_model_mesh(model.handle)
        guard mesh.boneCount > 6, let vertices = mesh.vertices else { return nil }
        if model.isDog, mesh.partCount > 3, mesh.parts[3].count > 0 {
            // These pets have nostril markings on a broad muzzle or beak.
            // Align bubbles and toys to the same center cut as the jaw.
            let plane: Float? = switch model.name {
            case "Lotus" where model.family == .otter: 1.282
            case "Kiwi" where model.family == .ferret: 1.238
            case "Shelly" where model.family == .guineaPig: 1.195
            case "Oat" where model.family == .guineaPig, "Clove" where model.family == .guineaPig: 1.203
            default: nil
            }
            if let plane, model.imported == nil {
                let head = mesh.parts[2]
                var edge: Float = 0
                for i in 0..<Int(head.count) {
                    let v = vertices[Int(mesh.indices[Int(head.first) + i])].position
                    if abs(v.0) < 0.07 && v.2 < 1.33 { edge = min(edge, v.1) }
                }
                if edge > -2.1 && edge < -1.12 {
                    rest = SIMD4(0, edge, plane, 1)
                    return
                }
            }
            let nose = mesh.parts[3]
            var tip = Float.greatestFiniteMagnitude
            for i in 0..<Int(nose.count) {
                tip = min(tip, vertices[Int(mesh.indices[Int(nose.first) + i])].position.1)
            }
            rest = SIMD4(0, tip + 0.068, 1.183, 1)
            return
        }
        var sum = SIMD3<Float>.zero
        var count = 0
        for index in 0..<Int(mesh.vertexCount) where vertices[index].bones.0 == 6 {
            let v = vertices[index].position
            sum += SIMD3(v.0, v.1, v.2)
            count += 1
        }
        guard count > 0 else { return nil }
        var middle = sum / Float(count)
        middle.y -= 0.061
        middle.z += model.isDog ? 0.031 : 0.017
        rest = SIMD4(middle, 1)
    }

    func position(_ p: SCPortrait) -> CGPoint? {
        p.projectFacePoint(rest)
    }
}

extension SCPortrait {
    /// Both the nose hit area and sleeping droplet follow the rigid skull,
    /// including its pitch, elevation and distance from the paws.
    func projectFacePoint(_ rest: SIMD4<Float>, minimumFacing: Double = 0.32) -> CGPoint? {
        let p = self
        guard p.boneCount > 6 else { return nil }
        return withUnsafeBytes(of: p.skin) { bytes in
            let m = bytes.bindMemory(to: Float.self)
            func row(_ i: Int) -> SIMD4<Float> { SIMD4(m[i], m[i + 1], m[i + 2], m[i + 3]) }
            let a = row(60)
            let b = row(64)
            let c = row(68)
            let s = sin(p.yaw)
            let co = cos(p.yaw)
            let se = sin(p.elevation)
            let ce = cos(p.elevation)
            let toward = (Double(a.y) * s + Double(b.y) * co) * ce - Double(c.y) * se
            guard toward > minimumFacing else { return nil }
            let x = Double(simd_dot(a, rest))
            let y = Double(simd_dot(b, rest))
            let z = Double(simd_dot(c, rest))
            return CGPoint(x: (x * co - y * s) * p.span, y: ((x * s + y * co) * se + z * ce) * p.span)
        }
    }
}

/// Local coordinates, relative to the head. Allow space for the spring at
/// the start of the dream, including on narrow Play panels and corner naps.
struct DreamLayout {
    let center: CGPoint
    let unit: Double
    let rise: Double
    let direction: CGVector
    let dropSize: Double
    let bead1: Double
    let bead2: Double

    init?(head: CGPoint, root: CGPoint, tile: Double, bounds: CGRect) {
        guard tile > 0, bounds.width > 50, bounds.height > 50 else { return nil }
        let w = min(78, max(36, tile * 0.345), bounds.width * 0.58, bounds.height * 0.63)
        let inside = bounds.insetBy(dx: w * 0.56 + 3, dy: w * 0.48 + 5)
        guard !inside.isEmpty, bounds.contains(head) else { return nil }
        let obstacle = CGRect(
            x: root.x - tile * 0.29, y: root.y - tile * 0.076, width: tile * 0.58, height: tile * 0.435)
        var best = CGPoint.zero
        var bestCost = Double.infinity
        let x = max(w * 0.6, tile * 0.24)
        let y = max(w * 0.94, tile * 0.377)
        let out = max(w * 1.04, tile * 0.415)
        let right = max(out, obstacle.maxX + w * 0.55 - head.x)
        let left = min(-out, obstacle.minX - w * 0.55 - head.x)
        for (i, pair) in [
            (x, y), (-x, y), (0.0, y * 1.12), (out, 0.62 * y), (-out, 0.62 * y),
            (right, 0.22 * y), (left, 0.22 * y), (0.65 * out, -y), (-0.65 * out, -y),
        ].enumerated() {
            let ideal = CGPoint(x: head.x + pair.0, y: head.y + pair.1)
            let spot = CGPoint(
                x: min(inside.maxX, max(inside.minX, ideal.x)),
                y: min(inside.maxY, max(inside.minY, ideal.y)))
            let d = hypot(spot.x - head.x, spot.y - head.y)
            guard d > 0.185 * tile + w * 0.52 else { continue }
            let cloud = CGRect(x: spot.x - w / 2, y: spot.y - w * 0.39, width: w, height: w * 0.78)
            let overlap = cloud.intersection(obstacle)
            let cost =
                hypot(spot.x - ideal.x, spot.y - ideal.y) + Double(i) * 0.075 * w
                + (pair.1 < 0 ? w * 1.30 : 0)
                + (overlap.isNull ? 0 : overlap.width * overlap.height / w * 7)
            if cost < bestCost {
                bestCost = cost
                best = spot
            }
        }
        guard bestCost.isFinite else { return nil }
        center = CGPoint(x: best.x - head.x, y: best.y - head.y)
        unit = w / 120
        let length = hypot(center.x, center.y)
        rise = center.y < tile * 0.16 ? min(max(0, bounds.maxY - head.y - 10), 0.137 * tile) : 0
        direction = CGVector(dx: center.x / length, dy: center.y / length)
        let air = length - w * 0.38
        bead1 = min(air * 0.75, max(0.195 * tile, air * 0.67))
        bead2 = (bead1 + air) * 0.5
        dropSize = min(0.35, max(0.145, tile * 0.00140))
    }
}

/// A single performance sampled for Core Animation. The window server
/// animates the pieces while the normal, low-rate sleep check keeps running.
struct DreamMotion {
    let kind: DreamKind
    let layout: DreamLayout
    let duration: Double
    let parts: [DreamInk.Cut]
    init(kind: DreamKind, layout: DreamLayout, duration: Double) {
        self.kind = kind
        self.layout = layout
        self.duration = duration
        parts = DreamInk.pieces(for: kind)
    }
    struct Pose {
        let matrix: CGAffineTransform
        let opacity: Double
    }
    private func ease(_ a: Double, _ b: Double, _ t: Double) -> Double {
        let u = min(1, max(0, (t - a) / (b - a)))
        return u * u * (3 - 2 * u)
    }
    func snores(_ t: Double) -> Double {
        1 - ease(0, 0.028, t) + ease(0.957, 1, t)
    }
    /// Six rendered poses, sampled in the same order as the 3D hinges.
    func frameIndex(_ t: Double) -> Int {
        switch kind {
        case .fish:
            let f = (t * 6).truncatingRemainder(dividingBy: 1)
            return [0, 1, 2, 3, 2, 1, 0, 4, 5, 4][max(0, min(9, Int(f * 10)))]
        case .butterfly:
            return Int((2.5 - 2.5 * cos(t * 2 * .pi * 6.5)).rounded())
        default: return 0
        }
    }

    func sample(_ i: Int, _ t: Double) -> Pose {
        let piece = parts[i].part
        let u = layout.unit
        let pi = Double.pi
        let w = 2 * pi * t
        let a = ease(0.075, 0.155, t) * (1 - ease(0.87, 0.956, t))
        let bounce = 0.085 * exp(-pow((t - 0.156) / 0.024, 2)) - 0.027 * exp(-pow((t - 0.202) / 0.028, 2))
        let pop = max(0.01, 0.23 + 0.77 * a + bounce)
        let center = layout.center
        var x = center.x + u * 1.8 * sin(w - 0.5)
        var y = center.y + u * 3.7 * sin(1.82 * w - 0.3) - (1 - a) * u * 14
        var opacity = ease(0.075, 0.117, t) * (1 - ease(0.913, 0.956, t))
        var dx = 0.0
        var dy = 0.0
        var angle = 0.0
        var sx = 1.0
        var sy = 1.0
        var size = pop * u
        switch piece {
        case .pearl:
            let first = i == 0
            let f =
                first
                ? ease(0.031, 0.078, t) * (1 - ease(0.893, 0.937, t))
                : ease(0.055, 0.106, t) * (1 - ease(0.911, 0.952, t))
            let distance = (first ? layout.bead1 : layout.bead2) - (1 - f) * u * 6
            let cross = (first ? -1.0 : 1.0) * u * (3 + 1.4 * sin(w * 1.82))
            x = distance * layout.direction.dx - cross * layout.direction.dy
            y = distance * layout.direction.dy + cross * layout.direction.dx + sin(w * 1.82) * u
            y += layout.rise * (first ? 1 : 0.65)
            opacity = f
            size = u * (first ? 0.45 : 0.72) * (0.18 + 0.82 * f)
        case .cloud: break
        case .glint:
            let glimmer = pow(max(0, cos(3 * w + 0.25)), 2)
            dx = 34
            dy = 18
            sx = 0.38 + 0.43 * glimmer
            sy = sx
            angle = sin(w * 3) * 0.28
            opacity *= glimmer
        case .droplet:
            let grow = ease(0.187, 0.39, t)
            let swallow = ease(0.757, 0.855, t)
            let wet = grow * (1 - swallow)
            let swing = sin(3.6 * w - 1.2)
            size = layout.dropSize
            sx = 0.25 + 0.75 * sqrt(wet)
            sy = 0.02 + wet * (0.96 + 0.10 * cos(3.6 * w) + 0.14 * ease(0.57, 0.74, t))
            angle = 0.12 * swing
            x = sin(angle) * size * sy * 15
            y = -cos(angle) * size * sy * 15
            opacity = ease(0.19, 0.25, t) * (1 - ease(0.81, 0.855, t))
        case .subject, .breath:
            opacity *= ease(0.098, 0.133, t) * (1 - ease(0.88, 0.937, t))
            switch kind {
            case .fish:
                dx = -1 + 3.4 * sin(2 * w)
                dy = 0.6 + 3 * sin(w * 2.6)
                angle = 0.11 * cos(2.6 * w)
                if piece == .breath {
                    let age = (3.4 * t + 0.65).truncatingRemainder(dividingBy: 1)
                    dx -= 34 + 2 * sin(age * pi)
                    dy += 2 + 19 * age
                    sx = 0.38 + 0.36 * age
                    sy = sx
                    opacity *= sin(pi * age)
                }
            case .yarn:
                dx = -1 + sin(w * 1.9) * 7
                angle = -dx / 27
                dy = 0.5 + 1.6 * abs(sin(w * 2.4))
            case .mouse:
                let f = max(0, sin(3.8 * w))
                dx = -5 * sin(2 * w)
                dy = -5 + 8 * f * f
                angle = -0.11 * cos(w * 3.8)
            case .butterfly:
                dx = 7 * cos(1.75 * w)
                dy = 2 + 5 * sin(2.3 * w)
                angle = 0.14 * cos(2 * w)
            case .carrot:
                let nudge = pow(max(0, sin(3*w)), 4)
                angle = -0.18 + 0.15 * sin(2.25*w) + 0.12 * nudge
                dx = 1.1 + 3.1 * nudge
                dy = 1.7 * cos(2.25*w) + 2.5 * nudge
            case .berry:
                dx = -3.5 * sin(1.3*w)
                dy = 3.2 * cos(2.1*w)
                angle = 0.21 * sin(1.7*w)
                sx = 1 + 0.072 * sin(3.2*w)
                sy = 2 - sx
            case .bamboo:
                // A springy stem leans over, then flicks back.
                let bend = sin(2.4*w)
                angle = -0.08 + 0.21 * bend
                dx = -3.2 * bend
                dy = 1.3 + 2.2 * cos(4.8*w)
            case .apple:
                let roll = sin(1.8*w)
                dx = 6 * roll
                dy = 1.75 - 2.15 * roll * roll
                angle = -0.32 * roll
            case .bone:
                angle = 0.32 + 0.11 * sin(2.4 * w)
                dy = 1.7 + 2.8 * cos(2.4 * w)
                sx = 0.94 + 0.04 * sin(2.4 * w)
                sy = sx
            case .ball:
                let f = (t * 3.8 + 0.18).truncatingRemainder(dividingBy: 1)
                let height = 4 * f * (1 - f)
                dx = 7 * sin(1.5 * w)
                dy = -7 + 14 * height
                sx = 0.91 + 0.13 * (1 - ease(0, 0.21, height))
                sy = 0.92 - 0.2 * (1 - ease(0, 0.21, height))
                angle = -1.5 * w
            case .disc:
                dx = 5 * sin(2 * w)
                dy = 1 + 6 * sin(2 * w + 0.45)
                sy = 0.88 + 0.25 * cos(3.5 * w)
                angle = 0.2 * cos(2 * w)
            }
        }
        let m = CGAffineTransform(translationX: x + dx * size, y: y + dy * size)
            .rotated(by: angle).scaledBy(x: sx * size, y: sy * size)
        return Pose(matrix: m, opacity: opacity)
    }
}

/// Only layers belonging to this visit are removed at its end. In particular
/// the snore loop keeps its place while the Zs are invisible.
final class DreamPlayer {
    let kind: DreamKind
    let end: Double
    let bounds: CGRect
    private let sign: CALayer
    private let thought = CALayer()
    private let lip = CALayer()

    init(
        _ motion: DreamMotion, start: Double, parent: CALayer, sign: CALayer,
        carried: CALayer, offset: CGPoint, mouth: CAKeyframeAnimation?
    ) {
        self.sign = sign
        end = start + motion.duration
        bounds = parent.bounds
        kind = motion.kind
        let samples = max(60, Int(ceil(motion.duration * 15)))
        let phases = (0...samples).map { Double($0) / Double(samples) }
        let times = phases.map { NSNumber(value: $0) }
        let rate = CAFrameRateRange(minimum: 10, maximum: 30, preferred: 20)
        func track(_ property: String, _ values: [Any], in host: CALayer) -> CAKeyframeAnimation {
            let t = CAKeyframeAnimation(keyPath: property)
            t.values = values
            t.keyTimes = times
            t.calculationMode = .linear
            t.duration = motion.duration
            t.beginTime = host.convertTime(start, from: nil)
            t.preferredFrameRateRange = rate
            return t
        }
        thought.name = "Dream bubble"
        thought.position = offset
        carried.addSublayer(thought)
        if let mouth {
            lip.name = "Sleeping mouth"
            parent.addSublayer(lip)
            lip.add(mouth, forKey: "follow")
        }
        for (index, piece) in motion.parts.enumerated() {
            let drop = piece.part == .droplet
            if drop && mouth == nil { continue }
            let layer = CALayer()
            layer.contents = piece.image
            layer.name = String(describing: piece.part)
            layer.bounds = piece.bounds
            layer.contentsScale = 2
            layer.opacity = 0
            layer.minificationFilter = .trilinear
            (drop ? lip : thought).addSublayer(layer)
            if piece.frames.count > 1 {
                let timing = (0...150).map { Double($0) / 150 }
                let pictures = timing.dropLast().map {
                    piece.frames[min(piece.frames.count - 1, motion.frameIndex($0))]
                }
                let ink = track("contents", pictures, in: layer)
                ink.keyTimes = timing.map { NSNumber(value: $0) }
                ink.calculationMode = .discrete
                layer.add(ink, forKey: "art")
            }
            let poses = phases.map { motion.sample(index, $0) }
            let motionKeys = poses.map {
                NSValue(caTransform3D: CATransform3DMakeAffineTransform($0.matrix))
            }
            layer.add(track("transform", motionKeys, in: layer), forKey: "float")
            layer.add(
                track("opacity", poses.map { NSNumber(value: $0.opacity) }, in: layer), forKey: "show")
        }
        sign.add(
            track("opacity", phases.map { NSNumber(value: motion.snores($0)) }, in: sign), forKey: "dream")
    }
    func stop() {
        sign.removeAnimation(forKey: "dream")
        lip.removeFromSuperlayer()
        thought.removeFromSuperlayer()
    }
}
