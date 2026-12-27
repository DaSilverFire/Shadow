import AppKit
import ShadowCore

@testable import ShadowMac

/// Exercise the same renderer and window-server handoff as a real nap.
/// The clock is advanced by the test, without sending events to the desktop.
@MainActor enum DreamChecks {
    static func check(_ files: [URL]) {
        var rng = ZoomChecks.Dice()
        var picker = DreamPicker()
        for family in PetSpecies.allCases + PetSpecies.allCases {
            var previous: DreamKind?
            for _ in 0..<25 {
                var bag = Set<DreamKind>()
                for _ in 0..<4 {
                    let new = picker.next(for: family, using: &rng)
                    precondition(new != previous)
                    previous = new
                    bag.insert(new)
                }
                precondition(bag == Set(DreamKind.subjects(for: family)))
            }
        }
        let bounds = CGRect(x: 0, y: 0, width: 380, height: 260)
        for size in [38.0, 62, 108, 132] {
            let tile = 1.54 * size
            for x in [0.27 * tile, 190, bounds.maxX - 0.27 * tile] {
                for y in [tile * 0.18, 124, bounds.maxY - tile * 0.38] {
                    let root = CGPoint(x: x, y: y)
                    let head = CGPoint(x: x - tile * 0.135, y: y + tile * 0.14)
                    guard let layout = DreamLayout(head: head, root: root, tile: tile, bounds: bounds)
                    else { preconditionFailure("No room for a bubble at \(root), size \(size)") }
                    let middle = CGPoint(x: head.x + layout.center.x, y: head.y + layout.center.y)
                    let cloud = CGRect(
                        x: middle.x - layout.unit * 60, y: middle.y - layout.unit * 48,
                        width: layout.unit * 120, height: layout.unit * 96)
                    precondition(bounds.contains(cloud) && !cloud.contains(head))
                }
            }
        }
        let layout = DreamLayout(
            head: .init(x: 150, y: 77), root: .init(x: 172, y: 54), tile: 166, bounds: bounds)!
        for kind in DreamKind.allCases {
            let motion = DreamMotion(kind: kind, layout: layout, duration: 7.2)
            let toy = motion.parts.first { $0.part == .subject }!
            let count = kind == .fish || kind == .butterfly ? 6 : 1
            precondition(toy.frames.count == count)
            precondition(toy.frames.allSatisfy { $0.width == 192 && $0.height == 192 })
            precondition(motion.parts.contains { $0.part == .droplet } == kind.food)
            precondition(motion.snores(0) == 1 && motion.snores(1) == 1)
            var poses = Set<Int>()
            for i in 0...600 {
                let t = Double(i) / 600
                let n = motion.frameIndex(t)
                precondition(toy.frames.indices.contains(n))
                poses.insert(n)
                for (j, element) in motion.parts.enumerated() {
                    let f = motion.sample(j, t)
                    let m = f.matrix
                    precondition((0...1).contains(f.opacity))
                    precondition((m.tx + m.ty + m.a + m.b + m.c + m.d).isFinite)
                    if f.opacity > 0.001 { precondition(motion.snores(t) <= 0.001) }
                    if element.part == .droplet && f.opacity > 0.2 {
                        let tip = CGPoint(x: 0, y: 15).applying(m)
                        precondition(hypot(tip.x, tip.y) < 0.01, "Drool separated from its lip")
                    }
                }
            }
            precondition(poses.count == count)
        }
        let studio = CatRenderer.shared!
        for url in files {
            autoreleasepool {
                let model = CatModel(url: url)!
                let lip = DreamLip(model)!
                for phase in [0.0, 0.25, 0.5, 0.75] {
                    let face = model.portrait(.sleep, phase: phase, yaw: -0.785, size: 108)
                    let back = model.portrait(.sleep, phase: phase, yaw: .pi, size: 108)
                    let point = lip.position(face)!
                    precondition(point.y < -face.head.y)
                    precondition(hypot(point.x - face.head.x, point.y + face.head.y) < 1.1 * face.span)
                    precondition(lip.position(back) == nil)
                }
                let engine = sc_create(74)!
                defer { sc_destroy(engine) }
                sc_use_model(engine, model.handle)
                sc_cursor_mode(engine, 2)
                // Keep the body asleep across several visits. Rolling over
                // in the old sleep tricks intentionally releases this cache.
                sc_tell(engine, SCWorld(tricks: 0, music: 0, tired: 0, typed: 0))
                var input = SCInput()
                input.screen = SCDisplay(left: 0, top: 0, width: 800, height: 520)
                input.scale = 1
                input.pointer = SCPoint(x: 432, y: 326)
                var options = sc_defaults()
                options.size = 108
                let scene = StageView(frame: NSRect(x: 0, y: 0, width: 800, height: 520))
                var portrait = SCPortrait()
                let clock = CACurrentMediaTime()
                input.now = clock
                @MainActor func show(_ dt: Double) {
                    input.now += dt
                    let frame = sc_step(engine, options, input)
                    sc_portrait(engine, &portrait)
                    scene.show(
                        model, portrait, frame, dotted: true, now: input.now,
                        foresee: { Desktop.foresee(engine, $0) }
                    ) { p in
                        CGPoint(x: p.x, y: 520 - p.y)
                    }
                }
                while !scene.isPlaying && input.now - clock < 15 { show(1.0 / 15) }
                precondition(scene.isPlaying, "No cached nap for \(model.name)")
                let drawings = studio.drawings
                let root = scene.root
                let sleeping = input.now
                var previous: DreamKind?
                var visits = 0
                var start = 0.0
                var lastEnd = 0.0
                var showing = false
                let cat = scene.subviews.compactMap { $0 as? CatView }.first!
                let base = cat.layer!.sublayers!.count
                while input.now - sleeping < 200 {
                    show(0.5)
                    precondition(scene.isPlaying && root == scene.root && studio.drawings == drawings,
                                 "Cache at \(input.now - sleeping)s for \(model.name)")
                    if let new = scene.dreaming {
                        if !showing {
                            precondition(
                                previous != new && DreamKind.subjects(for: model.family).contains(new))
                            start = input.now
                            if visits == 0 {
                                precondition((4...16).contains(start - sleeping))
                            } else {
                                precondition((19...44).contains(start - lastEnd))
                            }
                            previous = new
                            visits += 1
                            showing = true
                        }
                        let layers = cat.layer!.sublayers!
                        let bubble = layers.flatMap { $0.sublayers ?? [] }.first {
                            $0.name == "Dream bubble"
                        }!
                        let art = bubble.sublayers!.first { $0.name == "subject" }!
                        precondition(
                            art.animation(forKey: "float") != nil && art.animation(forKey: "show") != nil)
                        precondition(
                            (art.animation(forKey: "art") != nil) == (new == .fish || new == .butterfly))
                        if let drip = layers.first(where: { $0.name == "Sleeping mouth" }) {
                            precondition(new.food && drip.animation(forKey: "follow") != nil)
                        } else {
                            precondition(!new.food, "No lip tracking for \(model.name)")
                        }
                        if visits == 3 { break }
                    } else if showing {
                        showing = false
                        lastEnd = input.now
                        precondition((6...9.1).contains(lastEnd - start))
                        precondition(cat.layer!.sublayers!.count == base)
                    }
                }
                precondition(visits == 3 && scene.dreaming != nil)
                scene.dreamsEnabled = false
                show(0.5)
                precondition(
                    scene.isPlaying && scene.dreaming == nil && cat.layer!.sublayers!.count == base)
                for _ in 0..<104 {
                    show(0.5)
                    precondition(scene.dreaming == nil)
                }
                scene.dreamsEnabled = true
                for _ in 0..<90 where scene.dreaming == nil { show(0.5) }
                precondition(scene.dreaming != nil && studio.drawings == drawings)
                input.pointer.x += 76
                show(1.0 / 60)
                precondition(!scene.isPlaying && scene.dreaming == nil)
                scene.clear()
                precondition(scene.isEmpty && cat.layer!.sublayers!.count == 1)
            }
        }
        print(
            "Dreams checked for \(files.count) pets, \(DreamKind.allCases.count) miniatures, 36 placements, sleep cache, cancellation and wake"
        )
    }
}
