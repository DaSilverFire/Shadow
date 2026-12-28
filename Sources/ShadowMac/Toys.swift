import AppKit
import ShadowCore

/// What the pet can play with, besides the loose ball.
enum Toy: String, CaseIterable, Identifiable {
    case fish, laser, butterfly, box
    var id: String { rawValue }
    var name: String {
        switch self {
        case .fish: return "Fish"
        case .laser: return "Laser dot"
        case .butterfly: return "Butterfly"
        case .box: return "Cardboard box"
        }
    }
    var help: String {
        switch self {
        case .fish: return "Drop a fish"
        case .laser: return "Switch the laser dot on or off"
        case .butterfly: return "Let a butterfly in or out"
        case .box: return "Put a box down, or take it away"
        }
    }
}

/// Lets the toys live: the fish falls, the laser dot darts about, the butterfly flutters,
/// and the box stands there. Every refresh it says what he would like best, and hears from
/// the engine what he did about it. Plain layers, some below him and some above, so that
/// moving one costs next to nothing. All positions are on the floor of the room, measured
/// from the bottom left.
final class Toys {
    /// Below him, and above him.
    let floor = ToyLayer(frame: .zero)
    let cover = ToyLayer(frame: .zero)
    private(set) var out: Set<Toy> = [] { didSet { if out != oldValue { changed?(out) } } }
    var changed: ((Set<Toy>) -> Void)?
    var didPlay: ((String) -> Void)?
    var reduceMotion = false
    var family: PetSpecies = .cat
    private var size = CGSize.zero
    private var random = SystemRandomNumberGenerator()
    private var unit = 1.0

    var occupied: Bool { !out.isEmpty || !fish.isEmpty || picked != nil }
    var handling: Bool { picked != nil }
    var heldItem: PlayItem? {
        guard let picked else { return nil }
        return PlayItem.allCases.first { $0.classic == picked.toy }
    }
    func putAway(_ item: Toy) {
        if picked?.toy == item { letGo() }
        if item == .fish {
            fish.removeAll()
            eaten = 0
        } else {
            out.remove(item)
        }
    }

    /// Something is moving that he may not be looking at.
    var needsFrame: Bool {
        !fish.allSatisfy(\.resting) || eaten > 0 || out.contains(.laser) || out.contains(.butterfly)
            || boxAge < 0.6 || rock > 0.01
    }

    func setArea(_ new: CGSize) {
        guard new.width > 120, new.height > 120, new != size else { return }
        let was = size
        size = new
        for view in [floor, cover] { view.frame = CGRect(origin: .zero, size: new) }
        guard was.width > 0 else { return }
        let k = CGPoint(x: new.width / was.width, y: new.height / was.height)
        for i in fish.indices { fish[i].at = CGPoint(x: fish[i].at.x * k.x, y: fish[i].at.y * k.y) }
        box = CGPoint(x: box.x * k.x, y: box.y * k.y)
        dot = CGPoint(x: dot.x * k.x, y: dot.y * k.y)
        fly = CGPoint(x: fly.x * k.x, y: fly.y * k.y)
    }
    func reset() {
        fish = []
        eaten = 0
        out = []
        letGo()
    }
    func give(_ toy: Toy, pointer: CGPoint, at point: CGPoint? = nil) {
        letGo()
        let drop = point.map { inside($0, for: toy) }
        switch toy {
        case .fish:
            guard fish.count < 5 else { return }
            fish.append(Fish(at: drop ?? spot(awayFrom: pointer, by: 130), turned: Bool.random(using: &random),
                             high: reduceMotion ? 0 : drop == nil ? 300 : 35))
            didPlay?("A " + family.treat.lowercased() + "!")
        case .laser, .butterfly, .box:
            if drop == nil && out.contains(toy) {
                out.remove(toy)
                return
            }
            out.insert(toy)
            if toy == .laser {
                dot = drop ?? spot(awayFrom: pointer, by: 110)
                rest = .random(in: 1.4...2.2, using: &random)
                dark = 0
                dash = nil
            } else if toy == .butterfly {
                fly = drop ?? CGPoint(x: Bool.random(using: &random) ? -20 : size.width + 20, y: size.height * 0.5)
                flyPace = .zero
                height = drop == nil ? 90 : 46
                if drop != nil { fly.y -= 41 }
                goalFor = 0
                misses = 0
                perched = 0
            } else {
                box = drop ?? spot(awayFrom: pointer, by: 150, margin: 80)
                boxAge = 0
            }
            didPlay?(toy.name)
        }
    }
    private func inside(_ point: CGPoint, for toy: Toy) -> CGPoint {
        let margin = toy == .box ? 74 * unit : max(18, 30 * unit)
        let floor = toy == .box ? 42 * unit : toy == .butterfly ? 56.0 : 28.0
        let ceiling = 50 + (toy == .box ? 75 * unit : 40)
        return CGPoint(x: min(size.width - margin, max(margin, point.x)),
                       y: min(size.height - ceiling, max(floor, point.y)))
    }
    /// Pick up a toy already on the floor. A click without a drag still plays a paw.
    private var picked: (toy: Toy, start: CGPoint, moved: Bool)?
    func letGo() {
        if picked?.toy == .laser { rest = 2 }
        picked = nil
    }
    func handle(_ event: NSEvent, at point: CGPoint) -> PlayProps.Response {
        switch event.type {
        case .leftMouseDown:
            guard !event.modifierFlags.contains(.control) else { return .ignored }
            let toy: Toy
            if out.contains(.butterfly), hypot(point.x - fly.x, point.y - fly.y - height * 0.927) < 26 {
                toy = .butterfly
            } else if out.contains(.laser), dark <= 0, hypot(point.x - dot.x, point.y - dot.y) < 22 {
                toy = .laser
            } else if out.contains(.box), !wasInside, abs(point.x - box.x) < 57 * unit,
                abs(point.y - box.y - 18 * unit) < 43 * unit
            {
                toy = .box
            } else if let i = fish.lastIndex(where: { hypot(point.x - $0.at.x, point.y - $0.at.y) < 29 * unit }) {
                guard i != 0 || eaten == 0 else { return .ignored }
                fish.append(fish.remove(at: i))
                toy = .fish
            } else { return .ignored }
            picked = (toy, point, false)
            return .taken
        case .leftMouseDragged:
            guard let item = picked else { return .ignored }
            guard item.moved || hypot(point.x - item.start.x, point.y - item.start.y) > 4 else { return .taken }
            picked?.moved = true
            let to = inside(point, for: item.toy)
            switch item.toy {
            case .laser:
                dot = to
                dash = nil
                dark = 0
            case .box: box = to
            case .butterfly:
                fly = CGPoint(x: to.x, y: to.y - 41)
                height = 46
                perched = 0
                goalFor = 0
                flyPace = .zero
            case .fish:
                if let i = fish.indices.last {
                    fish[i] = Fish(at: to, turned: fish[i].turned, high: 0, bounces: 3)
                }
            }
            return .taken
        case .leftMouseUp:
            guard let item = picked else { return .ignored }
            letGo()
            return item.moved ? .taken : .tapped
        default: return .ignored
        }
    }
    /// Somewhere in the room, not right where he is.
    private func spot(awayFrom p: CGPoint, by far: Double, margin: Double = 56) -> CGPoint {
        var best = CGPoint(x: size.width / 2, y: size.height / 3)
        for _ in 0..<24 {
            let q = CGPoint(
                x: .random(in: margin...max(margin + 1, size.width - margin), using: &random),
                y: .random(in: 40...max(41, size.height - 130), using: &random))
            best = q
            if hypot(q.x - p.x, q.y - p.y) > far, !out.contains(.box) || hypot(q.x - box.x, q.y - box.y) > 90 { break }
        }
        return best
    }

    // ---- The fish ------------------------------------------------------------
    private struct Fish {
        var at: CGPoint
        var turned: Bool
        var high = 300.0
        var falling = 0.0
        var bounces = 0
        var resting: Bool { bounces >= 3 }
        mutating func fall(_ dt: Double) {
            guard !resting else { return }
            falling -= 2300 * dt
            high += falling * dt
            if high <= 0 {
                high = 0
                falling = -falling * 0.34
                bounces += 1
                if resting { falling = 0 }
            }
        }
    }
    private var fish: [Fish] = []
    /// Seconds he has been at the first one. Three rounds of chewing, and it is gone.
    private var eaten = 0.0
    static let meal = 2.7

    // ---- The laser dot --------------------------------------------------------
    private var dot = CGPoint.zero
    private var dash: (from: CGPoint, to: CGPoint, age: Double, seconds: Double)?
    private var rest = 0.0
    private var dark = 0.0
    private func dart() {
        let way = Double.random(in: 0...(2 * .pi), using: &random)
        let far = Double.random(in: 130...330, using: &random)
        var to = CGPoint(x: dot.x + cos(way) * far, y: dot.y + sin(way) * far * 0.6)
        if to.x < 40 || to.x > size.width - 40 { to.x = dot.x - cos(way) * far }
        if to.y < 30 || to.y > size.height - 110 { to.y = dot.y - sin(way) * far * 0.6 }
        to = CGPoint(x: min(size.width - 30, max(30, to.x)), y: min(size.height - 90, max(26, to.y)))
        dash = (dot, to, 0, max(0.16, hypot(to.x - dot.x, to.y - dot.y) / 1050))
        rest = .random(in: 2.2...3.6, using: &random)
    }
    private func runLaser(_ f: SCOutput, landed: CGPoint?, dt: Double) {
        if dark > 0 {
            dark -= dt
            if dark <= 0 {
                dot = spot(awayFrom: dot, by: 120)
                rest = .random(in: 1.8...2.8, using: &random)
            }
            return
        }
        if var d = dash {
            d.age += dt
            let u = min(1, d.age / d.seconds), e = u * u * (3 - 2 * u)
            dot = CGPoint(x: d.from.x + (d.to.x - d.from.x) * e, y: d.from.y + (d.to.y - d.from.y) * e)
            dash = u >= 1 ? nil : d
            return
        }
        rest -= dt
        if let landed, hypot(landed.x - dot.x, landed.y - dot.y) < 44 * unit {
            // Under his paws. Now and then it really is gone, for a moment.
            if Double.random(in: 0...1, using: &random) < 0.3 {
                dark = 1.3
                didPlay?("Got it! Or not?")
            } else {
                didPlay?("Almost!")
                dart()
            }
        } else if rest <= 0 {
            dart()
        }
    }

    // ---- The butterfly --------------------------------------------------------
    private var fly = CGPoint.zero
    private var flyPace = CGVector.zero
    private var height = 70.0
    private var goal = CGPoint.zero
    private var goalFor = 0.0
    private var lifted = 0.0
    private var misses = 0
    private var wasLeaping = false
    /// Seconds left of sitting on his head, and how long until it is brave enough again.
    private var perched = 0.0
    private var clock = 0.0
    private func runButterfly(_ f: SCOutput, crown: CGPoint, his: CGPoint, dt: Double) {
        let leaping = f.clip == Clip.leap.rawValue
        if leaping && !wasLeaping, hypot(fly.x - his.x, fly.y - his.y) < 110 * unit {
            misses += 1
            lifted = 1
            flyPace.dx += (fly.x > his.x ? 1 : -1) * 150
            didPlay?("Missed!")
        }
        wasLeaping = leaping
        if perched > 0 {
            perched -= dt
            // It holds on to one of his ears.
            fly = CGPoint(x: crown.x, y: his.y)
            height = (crown.y - his.y) / 0.927
            if perched <= 0 {
                lifted = 0.8
                misses = 0
                goalFor = 0
            }
            return
        }
        goalFor -= dt
        if goalFor <= 0 {
            // Mostly round and about, and then right over his nose.
            let close = Double.random(in: 0...1, using: &random) < 0.55
            goal =
                close
                ? CGPoint(
                    x: his.x + .random(in: -60...60, using: &random), y: his.y + .random(in: -36...22, using: &random))
                : spot(awayFrom: his, by: 90)
            goalFor = .random(in: 1.3...2.9, using: &random)
        }
        lifted = max(0, lifted - dt / 1.1)
        // Tired of the game, it sits down on the best seat in the room.
        let brave = misses >= 3 && lifted == 0 && !leaping
        if brave { goal = his }
        let to = CGVector(dx: goal.x - fly.x, dy: goal.y - fly.y)
        let far = max(1, hypot(to.dx, to.dy)), pace = min(135, far * 1.8)
        flyPace.dx += (to.dx / far * pace - flyPace.dx) * min(1, dt * 2.6) + sin(clock * 5.1) * 46 * dt * 6
        flyPace.dy += (to.dy / far * pace - flyPace.dy) * min(1, dt * 2.6) + cos(clock * 4.3) * 26 * dt * 6
        fly.x = min(size.width - 14, max(14, fly.x + flyPace.dx * dt))
        fly.y = min(size.height - 70, max(16, fly.y + flyPace.dy * dt))
        let level = (brave ? 72 : 64) + 17 * sin(clock * 2.3) + 6 * sin(clock * 7.9) + 74 * sin(.pi * min(1, lifted))
        height += (level * unit - height) * min(1, dt * 7)
        if brave, hypot(fly.x - his.x, fly.y - his.y) < 13 * unit {
            perched = 3.6
            didPlay?("Shh. Don’t move.")
        }
    }

    // ---- The box --------------------------------------------------------------
    private var box = CGPoint.zero
    private var boxAge = 9.0
    private var rock = 0.0
    private var wasInside = false

    // ---- All of them -----------------------------------------------------------
    /// One refresh. What he would like best comes back, in the engine's coordinates.
    func animate(_ f: SCOutput, now: Double, elapsed dt: Double, preferred: Toy? = nil) -> SCLure {
        func flip(_ p: SCPoint) -> CGPoint { CGPoint(x: p.x, y: size.height - p.y) }
        unit = f.tile / sc_tile_for_size(108)
        clock += dt
        let his = flip(f.anchor), crown = flip(f.crown)
        let landed = PointerMark.active(f).first { $0.age == 0 }.map { flip($0.at) }

        for i in fish.indices { fish[i].fall(dt) }
        if f.clip == Clip.eat.rawValue, !fish.isEmpty, picked?.toy != .fish {
            eaten += dt
            if eaten > Self.meal {
                fish.removeFirst()
                eaten = 0
                didPlay?(fish.isEmpty ? "All gone" : "And another one")
            }
        }
        if out.contains(.laser), picked?.toy != .laser { runLaser(f, landed: landed, dt: dt) }
        if out.contains(.butterfly), picked?.toy != .butterfly {
            runButterfly(f, crown: crown, his: his, dt: dt)
        }
        boxAge += dt
        let inside = f.boxed != 0
        if inside != wasInside { rock = 1 }
        wasInside = inside
        rock *= exp(-dt / 0.16)

        draw(f, his: his, inside: inside)
        if picked != nil { return SCLure() }
        var lure = SCLure()
        func want(_ kind: SCLureKind, _ p: CGPoint, _ high: Double = 0) {
            lure = SCLure(kind: Int32(kind.rawValue), at: SCPoint(x: p.x, y: size.height - p.y), high: high)
        }
        if let first = fish.first, first.bounces > 0 {
            want(SCLureFood, first.at)
        } else if preferred == .box && out.contains(.box) {
            want(SCLureBox, box)
        } else if preferred == .butterfly && out.contains(.butterfly) && perched <= 0 {
            want(SCLureWings, fly, height)
        } else if out.contains(.laser), dark <= 0 {
            want(SCLurePrey, dot)
        } else if out.contains(.butterfly), perched <= 0 {
            want(SCLureWings, fly, height)
        } else if out.contains(.box) {
            want(SCLureBox, box)
        }
        return lure
    }

    private func draw(_ f: SCOutput, his: CGPoint, inside: Bool) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        // Fish. The one he is at gets less with every round.
        floor.trim("fish", to: fish.count)
        for (i, one) in fish.enumerated() {
            let part = i == 0 ? min(2, Int(eaten / Self.meal * 3)) : 0
            let nibble = i == 0 && eaten > 0 ? 0.6 * sin(eaten * 14) : 0
            floor.place(
                "shade", of: ToyArt.shade, "fish\(i)s", at: one.at, scale: unit * (0.36 + one.high / 900),
                opacity: 0.9 / (1 + one.high / 60))
            floor.place(
                "fish", of: ToyArt.snack(family, part: part), "fish\(i)",
                at: CGPoint(x: one.at.x + nibble, y: one.at.y + 5 * unit + one.high * 0.927), scale: unit,
                flipped: one.turned, turn: one.resting ? 0 : one.high / 160)
        }
        // The dot of light lies flat on the floor, on top of the box if it runs over it.
        let lit = out.contains(.laser) && dark <= 0
        floor.show("laser", lit)
        if lit {
            let flicker = 1 + 0.10 * sin(clock * 31) + 0.05 * sin(clock * 53)
            floor.place(
                "laser", of: ToyArt.laser, "laser",
                at: CGPoint(x: dot.x + 0.7 * sin(clock * 13), y: dot.y + 0.5 * cos(clock * 11)), scale: unit * flicker)
        }
        // The butterfly beats its wings, and more slowly when it sits.
        let flies = out.contains(.butterfly)
        floor.show("wingshade", flies && perched <= 0)
        for name in ["wingL", "wingR", "wingbody"] { cover.show(name, flies) }
        if flies {
            let beat = perched > 0 ? 0.62 + 0.38 * cos(clock * 5) : abs(cos(clock * 27)) * 0.86 + 0.14
            let p = CGPoint(x: fly.x, y: fly.y + height * 0.927)
            let lean = max(-0.5, min(0.5, -flyPace.dx / 260)) * (perched > 0 ? 0 : 1)
            floor.place(
                "shade", of: ToyArt.shade, "wingshade", at: fly, scale: unit * 0.26, opacity: 0.55 / (1 + height / 130))
            cover.place("wing", of: ToyArt.wing, "wingL", at: p, scale: unit, wide: -beat, turn: lean)
            cover.place("wing", of: ToyArt.wing, "wingR", at: p, scale: unit, wide: beat, turn: lean)
            cover.place("wing", of: ToyArt.body, "wingbody", at: p, scale: unit, turn: lean)
        }
        // The box is behind him, in front of him, or round him.
        let stands = out.contains(.box), behind = his.y > box.y + 2
        for (name, view, there) in [
            ("back", floor, stands && (inside || !behind)), ("front", floor, stands && !inside && !behind),
            ("back", cover, stands && !inside && behind), ("front", cover, stands && (inside || behind)),
        ] {
            view.show("box" + name, there)
            guard there else { continue }
            let t = min(1, boxAge / 0.32), pop = reduceMotion ? 1 : 1 + 0.16 * sin(.pi * t) * (1 - t) - 0.45 * pow(1 - t, 3)
            view.place(
                "box", of: name == "back" ? ToyArt.boxBack : ToyArt.boxFront, "box" + name, at: box,
                scale: unit * pop, turn: 0.035 * rock * sin(clock * 24))
        }
    }
}

/// A view full of small pictures that are moved about by name.
final class ToyLayer: NSView {
    private var parts: [String: CALayer] = [:]
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }

    func place(
        _ kind: String, of art: ToyArt.Picture, _ name: String, at p: CGPoint, scale: Double = 1, wide: Double = 1,
        flipped: Bool = false, turn: Double = 0, opacity: Double = 1
    ) {
        let part: CALayer
        if let known = parts[name] {
            part = known
        } else {
            part = CALayer()
            part.contentsScale = ToyArt.density
            parts[name] = part
            layer?.addSublayer(part)
        }
        if (part.contents as! CGImage?) !== art.image {
            part.contents = art.image
            part.bounds = CGRect(origin: .zero, size: art.size)
            part.anchorPoint = art.anchor
        }
        part.isHidden = false
        part.position = p
        part.opacity = Float(opacity)
        part.setAffineTransform(
            CGAffineTransform(rotationAngle: turn).scaledBy(x: scale * wide * (flipped ? -1 : 1), y: scale))
    }
    func show(_ name: String, _ there: Bool) { if !there { parts[name]?.isHidden = true } }
    /// Take away what is numbered beyond `count`.
    func trim(_ name: String, to count: Int) {
        for (key, part) in parts where key.hasPrefix(name) {
            let number = Int(key.dropFirst(name.count).prefix(while: \.isNumber)) ?? 0
            if number >= count { part.isHidden = true }
        }
    }
}

/// The toys, drawn once each.
enum ToyArt {
    struct Picture {
        let image: CGImage
        let size: CGSize
        /// The point of it that is put somewhere, from its bottom left, 0 to 1.
        let anchor: CGPoint
    }
    static let density = 3.0

    static func snack(_ family: PetSpecies, part: Int) -> Picture {
        switch family {
        case .cat, .otter, .bear: return fish[part]
        case .dog, .ferret, .wolf: return biscuit[part]
        case .fox, .skunk: return berries[part]
        case .rabbit, .guineaPig: return carrots[part]
        case .redPanda: return shoots[part]
        case .raccoon, .squirrel, .hamster: return apples[part]
        }
    }

    private static let carrots = garden(.carrot)
    private static let berries = garden(.berry)
    private static let shoots = garden(.bamboo)
    private static let apples = garden(.apple)
    private static func garden(_ kind: DreamKind) -> [Picture] {
        let light, dark: CGColor
        switch kind {
        case .carrot: light = tone(1, 0.62, 0.18); dark = tone(0.71, 0.28, 0.08)
        case .bamboo: light = tone(0.79, 0.91, 0.39); dark = tone(0.21, 0.44, 0.14)
        case .apple: light = tone(1, 0.88, 0.62); dark = tone(0.74, 0.17, 0.13)
        default: light = tone(1, 0.38, 0.42); dark = tone(0.59, 0.09, 0.21)
        }
        let long = kind == .bamboo || kind == .carrot
        let box = CGRect(x: -28, y: -24, width: 56, height: 48)
        let image = DreamTiles.frames(kind).first
        return (0..<3).map { part in
            picture(box) { c in
                if part < 2, let image {
                    c.saveGState()
                    if part == 1 {
                        let bite = CGMutablePath()
                        bite.move(to: CGPoint(x: -30, y: 30))
                        bite.addLine(to: CGPoint(x: -30, y: -1))
                        for i in 0..<6 {
                            let x = Double(i) * 10 - 30
                            bite.addQuadCurve(to: CGPoint(x: x+10, y: -1.5), control: CGPoint(x: x+5, y: 6))
                        }
                        bite.addLine(to: CGPoint(x: 30, y: 30))
                        bite.closeSubpath()
                        c.translateBy(x: 0, y: -5)
                        c.addPath(bite)
                        c.clip()
                    }
                    c.interpolationQuality = .high
                    c.rotate(by: long ? -0.51 : 0.13)
                    let r: CGFloat = long ? 27 : 23
                    c.draw(image, in: CGRect(x: -r, y: -r, width: 2*r, height: 2*r))
                    c.restoreGState()
                }
                if part > 0 {
                    for i in (part == 1 ? -2 : -1)...2 {
                        let radius = (i == 0 ? 3.8 : 2.1)
                        let bit = CGPath(ellipseIn: CGRect(x: Double(i*8)-radius,
                            y: sin(Double(i*7))*4 - (part == 1 ? 11 : 3),
                            width: radius*2, height: radius*1.45), transform: nil)
                        stroke(c, bit, dark, 2.2)
                        fill(c, bit, light)
                    }
                }
            }
        }
    }

    private static func tone(_ r: Double, _ g: Double, _ b: Double, _ a: Double = 1) -> CGColor {
        CGColor(srgbRed: r, green: g, blue: b, alpha: a)
    }
    private static let ink = tone(0.17, 0.14, 0.18), cream = tone(1, 0.97, 0.90, 0.92)

    /// `box` is what it covers around the point it hangs from.
    static func picture(_ box: CGRect, _ draw: (CGContext) -> Void) -> Picture {
        let c = CGContext(
            data: nil, width: Int(box.width * density), height: Int(box.height * density), bitsPerComponent: 8,
            bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.scaleBy(x: density, y: density)
        c.translateBy(x: -box.minX, y: -box.minY)
        c.setLineJoin(.round)
        c.setLineCap(.round)
        draw(c)
        return Picture(
            image: c.makeImage()!, size: box.size,
            anchor: CGPoint(x: -box.minX / box.width, y: -box.minY / box.height))
    }
    private static func fill(_ c: CGContext, _ path: CGPath, _ colour: CGColor) {
        c.addPath(path)
        c.setFillColor(colour)
        c.fillPath()
    }
    private static func stroke(_ c: CGContext, _ path: CGPath, _ colour: CGColor, _ width: Double) {
        c.addPath(path)
        c.setStrokeColor(colour)
        c.setLineWidth(width)
        c.strokePath()
    }
    private static func shape(_ points: [(Double, Double)], closed: Bool = true) -> CGPath {
        let path = CGMutablePath()
        path.addLines(between: points.map { CGPoint(x: $0.0, y: $0.1) })
        if closed { path.closeSubpath() }
        return path
    }

    /// A soft pool of shade. Everything stands on one of these.
    static let shade = picture(CGRect(x: -40, y: -16, width: 80, height: 32)) { c in
        let colours = [tone(0.10, 0.06, 0.12, 0.34), tone(0.10, 0.06, 0.12, 0)] as CFArray
        let fade = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!, colors: colours, locations: [0, 1])!
        c.scaleBy(x: 1, y: 0.39)
        c.drawRadialGradient(
            fade, startCenter: .zero, startRadius: 4, endCenter: .zero, endRadius: 40, options: .drawsBeforeStartLocation)
    }

    /// The same little ball on the ground, in the air and in the puppy's mouth.
    static let tennis = picture(CGRect(x: -23, y: -23, width: 46, height: 46)) { c in
        let rim = CGPath(ellipseIn: CGRect(x: -19, y: -19, width: 38, height: 38), transform: nil)
        stroke(c, rim, cream, 6)
        c.saveGState()
        c.addPath(rim)
        c.clip()
        let colours = [tone(1, 1, 0.65), tone(0.80, 0.93, 0.19), tone(0.48, 0.70, 0.09)] as CFArray
        let glow = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!, colors: colours,
                              locations: [0, 0.48, 1])!
        c.drawRadialGradient(glow, startCenter: CGPoint(x: -8, y: 10), startRadius: 1,
                             endCenter: CGPoint(x: -8, y: 10), endRadius: 30, options: .drawsAfterEndLocation)
        for _ in 0...1 {
            let seam = CGMutablePath()
            seam.move(to: CGPoint(x: -19, y: 17))
            seam.addCurve(to: CGPoint(x: 19, y: 17), control1: CGPoint(x: -9, y: 1),
                          control2: CGPoint(x: 9, y: 1))
            stroke(c, seam, tone(0.52, 0.69, 0.20), 3.6)
            stroke(c, seam, cream, 2.5)
            c.rotate(by: .pi)
        }
        c.restoreGState()
        stroke(c, rim, ink, 2.1)
    }

    /// A golden dog biscuit with two bites taken out, then a few small crumbs.
    static let biscuit: [Picture] = (0..<3).map { part in
        picture(CGRect(x: -31, y: -21, width: 62, height: 42)) { c in
            c.rotate(by: -0.20)
            let crust = tone(0.68, 0.33, 0.10), top = tone(1, 0.72, 0.31)
            if part != 2 {
                let edge = CGMutablePath()
                edge.move(to: CGPoint(x: -13, y: 6))
                if part == 0 {
                    edge.addLine(to: CGPoint(x: 13, y: 6))
                    edge.addCurve(to: CGPoint(x: 22, y: 0), control1: CGPoint(x: 17, y: 20),
                                  control2: CGPoint(x: 34, y: 9))
                    edge.addCurve(to: CGPoint(x: 13, y: -6), control1: CGPoint(x: 34, y: -9),
                                  control2: CGPoint(x: 17, y: -20))
                } else {
                    edge.addLines(between: [CGPoint(x: 6, y: 6), CGPoint(x: 2, y: 2),
                                            CGPoint(x: 6, y: -2), CGPoint(x: 3, y: -6)])
                }
                edge.addLine(to: CGPoint(x: -13, y: -6))
                edge.addCurve(to: CGPoint(x: -22, y: 0), control1: CGPoint(x: -17, y: -20),
                              control2: CGPoint(x: -34, y: -9))
                edge.addCurve(to: CGPoint(x: -13, y: 6), control1: CGPoint(x: -34, y: 9),
                              control2: CGPoint(x: -17, y: 20))
                edge.closeSubpath()
                stroke(c, edge, cream, 6)
                stroke(c, edge, ink, 3.7)
                fill(c, edge, crust)
                c.translateBy(x: 0, y: 1)
                fill(c, edge, top)
                c.setFillColor(crust)
                for i in -1...(part == 0 ? 1 : 0) {
                    c.fillEllipse(in: CGRect(x: Double(i * 8) - 1.5, y: -1, width: 3, height: 3))
                }
            }
            if part > 0 {
                for i in (part == 1 ? 1 : -2)...2 {
                    let r = i == 0 ? 3.5 : 2.2
                    let bit = CGPath(ellipseIn: CGRect(x: Double(i * 8), y: sin(Double(i * 9)) * 7,
                                                      width: r * 2, height: r * 1.8), transform: nil)
                    stroke(c, bit, crust, 2.5)
                    fill(c, bit, top)
                }
            }
        }
    }

    /// Whole, with a good few bites out of it, and only the bones.
    static let fish: [Picture] = (0..<3).map { part in
        picture(CGRect(x: -27, y: -14, width: 54, height: 28)) { c in
            let body = CGMutablePath()
            body.move(to: CGPoint(x: -20, y: 0))
            body.addCurve(to: CGPoint(x: 11, y: 1), control1: CGPoint(x: -14, y: 11.5), control2: CGPoint(x: 1, y: 9.5))
            body.addLine(to: CGPoint(x: 21, y: 8))
            body.addQuadCurve(to: CGPoint(x: 21, y: -7), control: CGPoint(x: 16.5, y: 0.5))
            body.addLine(to: CGPoint(x: 11, y: -1))
            body.addCurve(to: CGPoint(x: -20, y: 0), control1: CGPoint(x: 1, y: -9), control2: CGPoint(x: -14, y: -10.5))
            body.closeSubpath()
            let bones = CGMutablePath()
            bones.move(to: CGPoint(x: -9, y: 0))
            bones.addLine(to: CGPoint(x: 14, y: 0))
            for (x, h) in [(-4.5, 5.6), (0.5, 5.4), (5.5, 4.2)] {
                bones.move(to: CGPoint(x: x + 1.4, y: h))
                bones.addLine(to: CGPoint(x: x, y: 0))
                bones.addLine(to: CGPoint(x: x + 1.4, y: -h))
            }
            let bitten = CGMutablePath()
            for (x, y, r) in [(-3.0, 8.0, 6.4), (5.0, 7.0, 5.6), (1.0, -8.0, 5.8)] {
                bitten.addEllipse(in: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r))
            }
            let left = part == 0 ? body : part == 1 ? body.subtracting(bitten) : body.intersection(
                CGPath(rect: CGRect(x: -30, y: -20, width: 21, height: 40), transform: nil)
            ).union(body.intersection(CGPath(rect: CGRect(x: 12, y: -20, width: 20, height: 40), transform: nil)))
            stroke(c, left, cream, 5)
            if part > 0 {
                stroke(c, bones, cream, 6)
                stroke(c, bones, ink, 3.4)
                stroke(c, bones, tone(0.98, 0.95, 0.88), 1.9)
            }
            c.saveGState()
            c.addPath(left)
            c.clip()
            let skin = CGGradient(
                colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
                colors: [tone(0.33, 0.52, 0.68), tone(0.55, 0.74, 0.84), tone(0.90, 0.94, 0.93)] as CFArray,
                locations: [0, 0.5, 1])!
            c.drawLinearGradient(skin, start: CGPoint(x: 0, y: 8), end: CGPoint(x: 0, y: -8), options: [.drawsAfterEndLocation, .drawsBeforeStartLocation])
            for x in stride(from: -4.0, to: 12, by: 5) {
                let scale = CGMutablePath()
                scale.addArc(center: CGPoint(x: x, y: 1.5), radius: 4.4, startAngle: -1.1, endAngle: 1.1, clockwise: false)
                stroke(c, scale, tone(1, 1, 1, 0.42), 1.1)
            }
            c.restoreGState()
            stroke(c, left, ink, 1.5)
            let gill = CGMutablePath()
            gill.addArc(center: CGPoint(x: -14, y: 0), radius: 5.6, startAngle: -0.9, endAngle: 0.9, clockwise: false)
            stroke(c, gill, ink, 1.1)
            fill(c, CGPath(ellipseIn: CGRect(x: -16.4, y: 0.6, width: 3.2, height: 3.2), transform: nil), ink)
        }
    }

    static let laser = picture(CGRect(x: -16, y: -16, width: 32, height: 32)) { c in
        let space = CGColorSpace(name: CGColorSpace.sRGB)!
        c.scaleBy(x: 1, y: 0.72)
        let glow = CGGradient(
            colorsSpace: space,
            colors: [tone(1, 0.10, 0.06, 0.85), tone(1, 0.12, 0.08, 0.30), tone(1, 0.12, 0.08, 0)] as CFArray,
            locations: [0, 0.36, 1])!
        c.drawRadialGradient(glow, startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: 15.5, options: [])
        fill(c, CGPath(ellipseIn: CGRect(x: -4.4, y: -4.4, width: 8.8, height: 8.8), transform: nil), tone(1, 0.13, 0.10))
        fill(c, CGPath(ellipseIn: CGRect(x: -2.1, y: -2.1, width: 4.2, height: 4.2), transform: nil), tone(1, 0.78, 0.72))
    }

    /// One wing. The other is the same again the other way round.
    static let wing = picture(CGRect(x: -3, y: -15, width: 22, height: 31)) { c in
        let upper = CGMutablePath()
        upper.move(to: CGPoint(x: 0.6, y: 1))
        upper.addCurve(to: CGPoint(x: 15.5, y: 12), control1: CGPoint(x: 1.5, y: 10), control2: CGPoint(x: 9, y: 16))
        upper.addCurve(to: CGPoint(x: 0.6, y: -0.5), control1: CGPoint(x: 18, y: 4), control2: CGPoint(x: 9, y: -1.5))
        upper.closeSubpath()
        let lower = CGMutablePath()
        lower.move(to: CGPoint(x: 0.6, y: 0.4))
        lower.addCurve(to: CGPoint(x: 9.5, y: -11), control1: CGPoint(x: 9, y: 1), control2: CGPoint(x: 14, y: -5))
        lower.addCurve(to: CGPoint(x: 0.6, y: -3), control1: CGPoint(x: 5, y: -14), control2: CGPoint(x: 1, y: -8))
        lower.closeSubpath()
        for path in [lower, upper] { stroke(c, path, cream, 4.4) }
        for (path, colour) in [(lower, tone(0.97, 0.64, 0.79)), (upper, tone(0.63, 0.55, 0.95))] {
            fill(c, path, colour)
            stroke(c, path, ink, 1.3)
        }
        for (x, y, r) in [(10.6, 9.2, 2.1), (7.2, 5.0, 1.4), (7.0, -7.0, 1.6)] {
            fill(c, CGPath(ellipseIn: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r), transform: nil), tone(1, 0.98, 0.93, 0.95))
        }
    }
    static let body = picture(CGRect(x: -7, y: -11, width: 14, height: 24)) { c in
        let feelers = CGMutablePath()
        for s in [-1.0, 1.0] {
            feelers.move(to: CGPoint(x: 0, y: 5.5))
            feelers.addQuadCurve(to: CGPoint(x: s * 4, y: 11), control: CGPoint(x: s * 0.6, y: 9.6))
        }
        stroke(c, feelers, cream, 3)
        stroke(c, feelers, ink, 1.1)
        let trunk = CGPath(roundedRect: CGRect(x: -1.6, y: -7.5, width: 3.2, height: 14.5), cornerWidth: 1.6, cornerHeight: 1.6, transform: nil)
        stroke(c, trunk, cream, 2.6)
        fill(c, trunk, ink)
    }

    // A front panel and a deeper tray share one hinge line. The floor is
    // still (0,0), so the pose and hit areas don't move when the pet dives in.
    private struct Parcel {
        let c: CGContext
        let cut = 0x7c412e, liner = 0xfff3d6
        func ink(_ n: Int, _ a: Double = 1) -> CGColor {
            CGColor(srgbRed: Double((n>>16)&255)/255, green: Double((n>>8)&255)/255,
                    blue: Double(n&255)/255, alpha: a)
        }
        func edge(_ p: CGPath, _ n: Int, _ weight: Double, _ alpha: Double = 1) {
            stroke(c,p,ink(n,alpha),weight)
        }
        func line(_ points: [(Double,Double)], _ n:Int, _ width: Double, _ alpha: Double = 1) {
            edge(shape(points,closed:false),n,width,alpha)
        }
        func wash(_ p: CGPath, _ shades: [Int], top: Double, bottom: Double, tilt: Double = 0) {
            let ramp = CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,
                                  colors:shades.map { ink($0) } as CFArray,locations:nil)!
            c.saveGState()
            c.addPath(p)
            c.clip()
            c.drawLinearGradient(ramp,start:CGPoint(x:-tilt,y:top),end:CGPoint(x:tilt,y:bottom),
                                 options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
            c.restoreGState()
        }
        func oval(_ x:Double,_ y:Double,_ rx:Double,_ ry:Double,_ n:Int,_ alpha:Double = 1) {
            c.setFillColor(ink(n,alpha))
            c.fillEllipse(in:CGRect(x:x-rx,y:y-ry,width:rx*2,height:ry*2))
        }
        // The right flap straddles the split between the two depth layers.
        // Paint one continuous path in both so its crease and grain line up.
        var right: CGPath { shape([(32,24),(51,42),(73,36),(74,34),(55,15.5),(52,15.5)]) }
        func sideFlap() {
            wash(right,[0xf8bb73,0xdf8c4b,0xbf6033],top:40,bottom:15,tilt:3.2)
            line([(34,24),(52,40.2),(72,34.8)],0xffdc91,1.21)
            line([(52,17),(71.4,34)],0xeea360,0.82)
            edge(right,cut,1.33)
        }
        func back() {
            c.saveGState()
            c.scaleBy(x:1,y:0.30)
            let pool = CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,
                                  colors:[ink(0x3a1723,0.42),ink(0x3a1723,0.20),ink(0x3a1723,0)] as CFArray,
                                  locations:[0.14,0.60,1])!
            c.drawRadialGradient(pool,startCenter:CGPoint(x:1,y:-18),startRadius:0,
                                 endCenter:CGPoint(x:1,y:-18),endRadius:72,options:.drawsBeforeStartLocation)
            c.restoreGState()
            let tray = shape([(-49,-8),(-49,28),(-32,48),(49,44),(51,42),(51,-3),(32,-12)])
            let lid = shape([(-32,48),(-38,62),(-36,64),(2,62.1),(4,60.6),(7,62),
                             (43,60),(45,59),(51,42)])
            let left = shape([(-49,28),(-32,48),(-53,50),(-56,49),(-74,28),(-71,26)])
            for part in [tray,lid,left,right] { edge(part,liner,4.7) }
            // The far flap, torn at the folded tape. Stagger the corners
            // and give the corrugation a thin highlight along the cut.
            wash(lid,[0xffd89b,0xf4af69,0xd5894d],top:64,bottom:43,tilt:1.1)
            fill(c,shape([(-23,48),(-28,63.5),(-16,63),(-11,47)]),ink(0xffe2b0,0.84))
            line([(-35,62.6),(1,60.84),(4,59.7),(7,60.6),(43,58.5)],0xffebbe,1.12)
            edge(lid,cut,1.22)
            wash(tray,[0xc57c48,0x8c4a32,0x623729,0x44252c],top:47,bottom:13,tilt:1.17)
            fill(c,shape([(-49,28),(-32,48),(-32,24),(-49,18)]),ink(0x673032,0.61))
            line([(-31.7,47),(-31,25)],0x46232a,1.28,0.63)
            line([(-31.4,47.3),(49,43.2)],0xffd494,1.24)
            line([(-31,45.6),(49,41.7)],0x6d3826,0.60)
            // A slit for the original packing tab in the back wall.
            let slot = CGPath(roundedRect:CGRect(x:0,y:36.4,width:18,height:4.3),
                              cornerWidth:2.15,cornerHeight:2.15,transform:nil)
            fill(c,slot,ink(0x58312e))
            line([(2,36.5),(15,36.5)],0xd28d53,0.81)
            edge(tray,cut,1.22)
            wash(left,[0xffda99,0xffbe6d,0xd48242],top:50,bottom:24,tilt:3.05)
            line([(-72,28),(-55,48),(-35,47)],0xffedbd,1.07)
            edge(left,cut,1.36)
            line([(-49,28),(-32,48)],0x9a502c,1.7)
            sideFlap()
        }
        func front() {
            let face = shape([(-49,28),(32,24),(32,-12),(-48,-8.2)])
            let side = shape([(32,24),(51,31.5),(51,-3),(32,-12)])
            line([(-49,26),(-48,-8.2),(32,-12),(51,-3),(51,14.4)],liner,4.55)
            // The near wall shades the two shorter folds at the side.
            wash(side,[0x9e5732,0xcb7737,0xe39745,0xb56432],top:21,bottom:-12,tilt:2.8)
            line([(33,-10.45),(50.4,-2.6)],0xf9bc74,1.06)
            line([(42.2,3.7),(47.4,6.15)],0x7d432c,0.96)
            line([(42.3,6.3),(47.4,8.75)],0x7d432c,0.96)
            line([(51,16.5),(51,-3),(32,-12)],cut,1.21)
            // This is above the pet but below the right flap. Restore the
            // piece of the flap that crosses the near panel in projection.
            sideFlap()
            wash(face,[0x9a502d,0xd78843,0xf3b564,0xe69a4c],top:25,bottom:-12,tilt:0.94)
            c.saveGState()
            c.addPath(face)
            c.clip()
            // Brass-coloured packing paper, a translucent seam and a
            // pair of arrows stamped into the corner of the box.
            fill(c,shape([(-38,28),(-26,27),(-25,-11),(-37,-11)]),ink(0xffe4ac,0.73))
            line([(-31.3,14),(-30.7,-9)],0xfff1cf,0.85,0.70)
            line([(-47,-6.9),(32,-10.7)],0xffcb82,1.38)
            line([(-47,7),(-42,6.75)],0xe08749,0.9)
            for x in [15.6,21.0] {
                line([(x,-3.7),(x,3.0)],0x944723,1.47)
                line([(x-2.11,0.77),(x,3.3),(x+2.11,0.77)],0x944723,1.38)
            }
            line([(12.76,-5.8),(23.94,-6.28)],0x944723,1.14)
            c.restoreGState()
            edge(face,cut,1.27)
            line([(30.8,21.6),(30.8,-10)],0xffce83,1.09)
            line([(-47.6,24),(-46.9,-6.86)],0xffd99c,0.97)
            let fold = shape([(-49.7,28.2),(32.3,24.2),(28.55,13.9),(27.6,13.1),
                              (-2,14.7),(-4,16.05),(-6.3,14.79),(-45.6,16.96),(-46.6,17.8)])
            c.saveGState()
            c.setShadow(offset:CGSize(width:0,height:-2.58),blur:3.1,color:ink(0x612931,0.56))
            fill(c,fold,ink(0xb96b37))
            c.restoreGState()
            wash(fold,[0xffdda0,0xf7be73,0xec9f51],top:28,bottom:13,tilt:0.9)
            fill(c,shape([(-38,27.4),(-26,26.84),(-25,18.63),(-28.4,19.6),
                          (-30,17.5),(-33,19.15),(-36,17.5)]),ink(0xffebbf,0.86))
            line([(-48,26.8),(31.1,22.98)],0xffebc0,1.34)
            edge(fold,cut,1.14)
            line([(-44.8,17.94),(-7,15.83)],0xffcf83,0.82)
            line([(-1.1,15.6),(27.8,14.04)],0xffcf83,0.82)
            // Cream-bordered, die-cut paw sticker. Keep a clear silhouette
            // down to the row of tiny toys in the menu panel.
            c.saveGState()
            c.translateBy(x:-6,y:2.36)
            c.rotate(by:-0.16)
            oval(0,-0.87,11.85,11.29,0x9c4d34,0.46)
            oval(0,0,11.9,11.38,0xfff1c9)
            oval(0,0,10.12,9.73,0x32757a)
            oval(-0.4,0.64,9.53,8.94,0x3a9b97)
            let pad = CGMutablePath()
            pad.move(to: CGPoint(x:-5.5,y:-3.69))
            pad.addCurve(to: CGPoint(x:0,y:1.18),control1: CGPoint(x:-5.7,y:-1.43),control2: CGPoint(x:-2.1,y:1.26))
            pad.addCurve(to: CGPoint(x:5.5,y:-3.69),control1: CGPoint(x:2.1,y:1.26),control2: CGPoint(x:5.7,y:-1.43))
            pad.addCurve(to: CGPoint(x:0,y:-5.29),control1: CGPoint(x:5.36,y:-6.79),control2: CGPoint(x:2.14,y:-5.1))
            pad.addCurve(to: CGPoint(x:-5.5,y:-3.69),control1: CGPoint(x:-2.14,y:-5.1),control2: CGPoint(x:-5.36,y:-6.79))
            fill(c,pad,ink(liner))
            for sign in [-1.0,1] {
                oval(sign*2.08,4.22,1.62,2.06,liner)
                oval(sign*5.66,1.61,1.39,1.82,liner)
            }
            c.restoreGState()
        }
    }
    static let boxBack = picture(CGRect(x:-82,y:-34,width:164,height:104)) { Parcel(c:$0).back() }
    static let boxFront = picture(CGRect(x:-56,y:-16,width:112,height:50)) { Parcel(c:$0).front() }
}
