import AppKit
import IOSurface
import ShadowCore

@testable import ShadowMac

/// Read only the tiny light and shadow surfaces rendered in this process.
@MainActor enum PaperChecks {
    private static func pixels(_ plane: ToyLayer) -> (alpha: Data, width: Int, height: Int) {
        let page = plane.layer!.sublayers!.first!
        precondition(!page.isHidden)
        let surface = page.contents as! IOSurface
        surface.lock(options: .readOnly, seed: nil)
        defer { surface.unlock(options: .readOnly, seed: nil) }
        let bytes = surface.baseAddress.assumingMemoryBound(to: UInt8.self)
        var alpha = Data(count: surface.width * surface.height)
        alpha.withUnsafeMutableBytes { (dst: UnsafeMutableRawBufferPointer) in
            for y in 0..<surface.height {
                for x in 0..<surface.width {
                    let a = bytes[y * surface.bytesPerRow + x * 4 + 3]
                    dst[y * surface.width + x] = a
                }
            }
        }
        return (alpha, surface.width, surface.height)
    }

    // Check the whole premultiplied texture, not just silhouette alpha.
    // At a same-edge pivot the tip of the snout crosses the halfway point.
    private static func channels(_ plane: ToyLayer) -> [UInt8] {
        let surface = plane.layer!.sublayers!.first!.contents as! IOSurface
        surface.lock(options: .readOnly, seed: nil)
        defer { surface.unlock(options: .readOnly, seed: nil) }
        let bytes = surface.baseAddress.assumingMemoryBound(to: UInt8.self)
        var result = [UInt8]()
        result.reserveCapacity(surface.width * surface.height * 4)
        for y in 0..<surface.height {
            let start = bytes.advanced(by: y * surface.bytesPerRow)
            result.append(contentsOf: UnsafeBufferPointer(start: start, count: surface.width * 4))
        }
        return result
    }

    // In the short-tail crossing the rump can disappear before the broad
    // travelling shape develops. Compare with the identical crease alone
    // so its bright lip cannot satisfy the visibility check by itself.
    private static func handoff(_ paper: RaisedPaper, _ back: ToyLayer) {
        let display = SCDisplay(left: 0, top: 0, width: 640, height: 360)
        var weakest = Int.max
        var tested = 0
        for side in [-1.0, 1.0] {
            let start = SCPoint(x: display.width * (0.5 + 0.14 * side), y: display.height * 0.63)
            let route = FreeRoam(seed: 1207)
            route.start(display, size: 106, at: start, yaw: side, pet: "Biscuit", movement: SCSpeciesDog)
            route.observe([], now: 0)
            route.tryMove(SCRoamDive)
            var frames = 0
            for _ in 0..<360 {
                var f = route.advance(1.0 / 60, tempo: 1, attention: start,
                                      settings: RoamSettings(), tricks: true)
                if f.activity == SCRoamUnder { break }
                guard f.activity == SCRoamDive, (1.66...2.02).contains(f.elapsed) else { continue }
                precondition(f.direction == side)
                func alpha() -> (Data, Int) {
                    precondition(paper.draw(f, family: .dog, longEars: true, at: .zero,
                                             scale: 2, covers: [], live: false, links: 6))
                    let image = pixels(back)
                    return (image.alpha, image.width)
                }
                let (lifted, width) = alpha()
                f.ripple = 0
                let (empty, _) = alpha()
                var visible = 0
                for i in lifted.indices where Int(lifted[i]) > Int(empty[i]) + 10 {
                    let x = Double(i % width) + 0.5 - Double(width) * 0.5
                    if x * side < 0.94 * f.size * 2 - 68 { visible += 1 }
                }
                weakest = min(weakest, visible)
                frames += 1
            }
            route.stop()
            precondition(frames >= 12)
            tested += frames
        }
        print("Short-tail paper contact", tested, "frames, minimum footprint", weakest)
        precondition(weakest > 250)
    }

    // Use the actual model resource directory. An isolated check app can
    // point this to the entire catalog, including the optional downloads.
    private static func meshes(_ paper: RaisedPaper, _ back: ToyLayer) {
        let root = Bundle.main.resourceURL!.appendingPathComponent("Cats", isDirectory: true).resolvingSymlinksInPath()
        let bodies = try! FileManager.default.contentsOfDirectory(at: root, includingPropertiesForKeys: nil)
            .filter { $0.pathExtension == "cat" }.sorted { $0.lastPathComponent < $1.lastPathComponent }
        precondition(!bodies.isEmpty)
        var f = SCRoamFrame()
        f.size = 106
        f.age = 0.3
        f.sink = 1
        f.ripple = 1
        f.beat = 0.67
        f.move = Int32(SCRoamUnder.rawValue)
        var checked = 0
        let outside = SCDisplay(left: -255, top: -290, width: 510, height: 570)
        let field = PaperImprint()
        weak var last: CatModel?
        for url in bodies {
            autoreleasepool {
                let pet = CatModel(url: url)!
                let family = pet.movement
                let links = Int(sc_tail_joints(pet.motionHandle))
                let tall = family == .dog ? sc_paper_prick_ears(pet.handle) != 0 : pet.longEars
                field.prepare(pet)
                precondition(field.width == 384, "No exterior mesh for " + pet.name)
                func light(_ direction: Double, covers: [SCDisplay] = []) {
                    f.direction = direction
                    precondition(field.sample(f, family: family, tall: tall, links: links))
                    precondition(field.width == 384)
                    precondition(paper.draw(f, family: family, longEars: tall, at: .zero, scale: 1,
                                            covers: covers, live: false, links: links, model: pet))
                }
                light(-0.0001)
                let turn = channels(back)
                light(0.0001)
                precondition(channels(back) == turn, "Unstable turn on " + pet.name)
                for d in [-1.0, 1.0] {
                    light(d)
                    let visible = pixels(back)
                    precondition(visible.alpha.max()! >= 55 && visible.alpha.contains(0))
                    light(d, covers: [outside])
                    precondition(pixels(back).alpha.allSatisfy { $0 == 0 })
                }
                precondition(last == nil, "The old pet stayed in the render cache")
                last = pet
                checked += 1
            }
        }
        field.prepare(nil)
        f.direction = 1
        precondition(paper.draw(f, family: .cat, longEars: false, at: .zero, scale: 1,
                                covers: [], live: false))
        precondition(field.width == 192 && last == nil && pixels(back).alpha.max()! > 0)
        print("Metal imprint", checked, "models, stable pivots, both directions, masking, release and fallback")
    }

    static func check() {
        let view = CGRect(x: 0, y: 0, width: 640, height: 440)
        let back = ToyLayer(frame: view)
        let front = ToyLayer(frame: view)
        let paper = RaisedPaper(back: back, front: front)
        meshes(paper, back)
        handoff(paper, back)
        var f = SCRoamFrame()
        f.size = 92
        f.ripple = 1
        f.sink = 1
        f.anchor = SCPoint(x: -518, y: 396)
        f.direction = 1
        f.age = 0.18
        f.pace = 426
        f.move = Int32(SCRoamUnder.rawValue)
        let point = CGPoint(x: 232, y: 183)
        func paint(
            _ family: PetSpecies = .cat, _ boxes: [SCDisplay] = [], _ scale: Double = 2,
            tall: Bool = false, live: Bool = false
        ) {
            precondition(
                paper.draw(
                    f, family: family, longEars: tall, at: point, scale: scale, covers: boxes, live: live))
        }
        let window = SCDisplay(left: f.anchor.x, top: f.anchor.y - 200, width: 340, height: 420)
        var signatures = Set<Data>()
        for family in PetSpecies.allCases {
            paint(family)
            let original = pixels(back)
            precondition(original.alpha.max()! > 50 && original.alpha.contains(0))
            signatures.insert(original.alpha)
            paint(family, [window])
            let clipped = pixels(back)
            var before = 0
            var after = 0
            for i in original.alpha.indices {
                if i % original.width >= original.width / 2 {
                    precondition(clipped.alpha[i] == 0)
                    before += Int(original.alpha[i])
                } else {
                    precondition(clipped.alpha[i] == original.alpha[i])
                    after += Int(clipped.alpha[i])
                }
            }
            precondition(before > 512 && after > 512)
            if family == .rabbit || family == .fox || family == .dog {
                paint(family, tall: true)
                precondition(signatures.insert(pixels(back).alpha).inserted)
            }
        }
        // The red panda and the raccoon have separate muzzles and tail
        // profiles. Rabbits, foxes and dogs can show taller ears.
        precondition(signatures.count == PetSpecies.allCases.count + 3)
        let prior = f
        // Motion, family and tail length each affect the light. Reusing the
        // patch must leave no old pixels when another animal follows.
        paint()
        let cat = channels(back)
        f.beat += 1.47
        paint()
        precondition(channels(back) != cat)
        f = prior
        precondition(paper.draw(f, family: .cat, longEars: false, at: point, scale: 2,
                                covers: [], live: false, links: 0))
        precondition(channels(back) != cat)
        paint(.fox, tall: true)
        f.move = Int32(SCRoamDive.rawValue)
        f.ripple = 0
        paint()
        precondition(pixels(back).alpha.allSatisfy { $0 == 0 })
        f = prior
        paint()
        precondition(channels(back) == cat)
        f.age = 1.3
        f.pace = 270
        f.size = 116
        var peak = 0
        for family in PetSpecies.allCases {
            f.direction = -0.0001
            paint(family, [], 1)
            let before = channels(back)
            f.direction = 0.0001
            paint(family, [], 1)
            let after = channels(back)
            precondition(before.count == after.count)
            for i in before.indices {
                peak = max(peak, abs(Int(before[i]) - Int(after[i])))
            }
        }
        precondition(peak <= 2, "A shadow jumped across the wallpaper when the pet turned around")
        print("Same-edge wallpaper turn, maximum channel step", peak)
        f = prior
        let all = SCDisplay(left: f.anchor.x - 280, top: f.anchor.y - 250, width: 600, height: 560)
        paint(.dog, [all])
        precondition(pixels(back).alpha.allSatisfy { $0 == 0 })
        for scale in [1.0, 2.0] {
            f.ripple = 0
            f.fold = 0.85
            f.elapsed = 1.20
            f.move = Int32(SCRoamDive.rawValue)
            f.direction = 1
            paint(.cat, [], scale)
            let right = pixels(front)
            precondition(right.alpha.max() == 255)
            f.direction = -1
            paint(.cat, [], scale)
            let left = pixels(front)
            for i in right.alpha.indices {
                let x = i % right.width
                let mirror = i - x + (right.width - 1 - x)
                precondition(abs(Int(right.alpha[i]) - Int(left.alpha[mirror])) < 2)
            }
        }
        // Check the last strip of each layer at both extremes. The arch
        // now lies across the animal. Its leading hem ends earlier than
        // the old triangular point, and the shadow reaches past the hem.
        for side in [-1.0, 1.0] {
            f.direction = side
            f.size = 108
            for (phase, height, sink) in [(0.85,0.25,1.0), (0.60,0.99,0.46)] {
                f.elapsed = 2.55 * phase
                f.fold = height
                f.sink = sink
                for layer in [back, front] {
                    paint()
                    let tip = pixels(layer)
                    func distance(_ index: Int) -> Double {
                        -side * (Double(index % tip.width) + 0.5 - Double(tip.width) * 0.5) / (2 * f.size)
                    }
                    let end = tip.alpha.indices.filter { tip.alpha[$0] > 0 }.map(distance).max()!
                    if layer === front && sink == 0.46 {
                        // The paw passes under just the near section. The
                        // front stops at the far end of the shelter ramp.
                        let t = (sink - 0.119) / 0.669
                        let expected = 0.525 + 0.966 * t * t * (3 - 2 * t) + 0.08 - 0.94
                        precondition(abs(end - expected) < 0.017)
                    } else {
                        precondition(end > 0.50 && end < 1.61, "Cropped edge or missing rise")
                    }
                    let start = end - 0.11
                    let limit = f.anchor.x - side * start * f.size
                    let cover = SCDisplay(left: side > 0 ? limit - 200 : limit, top: f.anchor.y - 300,
                                          width: 200, height: 600)
                    paint(.cat, [cover])
                    let masked = pixels(layer)
                    var hidden = 0, present = 0
                    for i in tip.alpha.indices {
                        let d = distance(i)
                        if d > start + 0.005 {
                            if tip.alpha[i] > 0 { hidden += 1 }
                            precondition(masked.alpha[i] == 0)
                        } else if d < start - 0.005 {
                            if tip.alpha[i] > 0 { present += 1 }
                            precondition(masked.alpha[i] == tip.alpha[i])
                        }
                    }
                    print("Rolled edge", side, phase, layer === front, "extent", end, "masked", hidden, "kept", present)
                    precondition(hidden > 25 && present > 500)
                }
            }
        }
        // A late command buffer cannot put any part of the pet back
        // after a monitor disappears or a full-screen movie takes over.
        paint(.fox, live: true)
        paper.clear()
        let until = Date(timeIntervalSinceNow: 2.0)
        while paper.drawing && Date() < until { RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.004)) }
        precondition(!paper.drawing)
        for layer in [back, front] {
            let page = layer.layer!.sublayers!.first!
            precondition(page.isHidden && page.contents == nil)
        }
        print(
            "Wallpaper checks passed for all families, long ears, both edges, partial and full occlusion, and cancelled rendering"
        )
    }
}
