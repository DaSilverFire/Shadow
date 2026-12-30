// Offline Free Roam review. Link against the testable Mac module and run as
// an isolated LSBackgroundOnly helper with Cats in its bundle. No windows,
// desktop data, screen captures, system input or monitor APIs.
// Usage: check OUTPUT [--movie [--close]] for silent 1280 x 720 H.264 at 60 fps.
// Use --trace to record movement and catalog or fallback height fields for stride analysis.
// The same sampled frames run through the asynchronous desktop path and
// the synchronous preview path. The test compares those layers directly.
import AppKit
import IOSurface
import ShadowCore

@testable import ShadowMac

@main @MainActor enum WallpaperReview {
    static let w = 640, h = 360
    static let zone = SCDisplay(left: -640, top: 111, width: 640, height: 360)
    static let space = CGColorSpace(name: CGColorSpace.sRGB)!
    static func target(_ wide: Int, _ high: Int) -> CGContext {
        CGContext(
            data: nil, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
            space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    }
    static func picture(_ s: IOSurface) -> CGImage {
        s.lock(options: .readOnly, seed: nil)
        defer { s.unlock(options: .readOnly, seed: nil) }
        let data = Data(bytes: s.baseAddress, count: s.height * s.bytesPerRow)
        let layout = CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue
        return CGImage(
            width: s.width, height: s.height, bitsPerComponent: 8, bitsPerPixel: 32,
            bytesPerRow: s.bytesPerRow, space: space, bitmapInfo: CGBitmapInfo(rawValue: layout),
            provider: CGDataProvider(data: data as CFData)!, decode: nil,
            shouldInterpolate: true, intent: .defaultIntent)!
    }
    static func draw(_ stage: StageView, _ f: SCRoamFrame, _ back: CGImage, paperOnly: Bool = false)
        -> CGImage
    {
        let c = target(w * 2, h * 2)
        c.draw(back, in: CGRect(x: 0, y: 0, width: 2 * w, height: 2 * h))
        c.scaleBy(x: 2, y: 2)
        var cat = 0
        var paper = 0
        for v in stage.subviews where !v.isHidden && (!paperOnly || v is ToyLayer) {
            c.saveGState()
            c.translateBy(x: v.frame.minX, y: v.frame.minY)
            if v.clipsToBounds { c.clip(to: v.bounds) }
            if v is ToyLayer || v is CatView {
                for l in v.layer?.sublayers ?? [] where !l.isHidden && l.opacity > 0 {
                    if let s = l.contents as? IOSurface {
                        if v is CatView { cat += 1 } else { paper += 1 }
                        c.saveGState()
                        c.setAlpha(CGFloat(l.opacity))
                        c.draw(picture(s), in: l.frame)
                        c.restoreGState()
                    } else if l.contents != nil {
                        c.saveGState()
                        c.translateBy(x: l.position.x, y: l.position.y)
                        c.concatenate(l.affineTransform())
                        c.translateBy(
                            x: -l.anchorPoint.x * l.bounds.width, y: -l.anchorPoint.y * l.bounds.height)
                        l.render(in: c)
                        c.restoreGState()
                    }
                }
            } else {
                v.layer?.render(in: c)
            }
            c.restoreGState()
        }
        if f.activity == SCRoamUnder {
            precondition(cat == 0 && paper > 0, "Expected the rendered paper without a visible pet layer")
        }
        if !paperOnly && f.sink < 0.01 { precondition(cat == 1) }
        return c.makeImage()!
    }
    // Fixture-only wallpapers. The two palettes give the seam and the relief
    // a dark and a light test, with the same pattern at each end of the trip.
    static func ground(_ rose: Bool) -> CGImage {
        let c = target(2 * w, 2 * h)
        let width = Double(w * 2)
        let height = Double(h * 2)
        func color(_ hex: Int, _ alpha: Double = 1) -> CGColor {
            CGColor(
                srgbRed: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255,
                blue: Double(hex & 255) / 255, alpha: alpha)
        }
        let tones =
            rose ? [0x573e65, 0xaa6a84, 0xd99888, 0xf3c8a2] : [0x234965, 0x39767c, 0x77ad9c, 0xd8d6a6]
        let g = CGGradient(
            colorsSpace: space, colors: tones.map { color($0) } as CFArray,
            locations: [0, 0.34, 0.66, 1])!
        c.drawLinearGradient(
            g, start: CGPoint(x: 0, y: rose ? height : 0), end: CGPoint(x: width, y: rose ? 0 : height),
            options: [])
        c.setLineCap(.round)
        // Two alternating threads, light enough to keep the pet shadow readable.
        for vertical in [true, false] {
            for line in 0...(vertical ? w : h) {
                let a = Double(line) * 2 + 0.5
                let x = vertical ? a : 0
                let y = vertical ? 0 : a
                c.setStrokeColor(color(line % 3 == 0 ? 0xfff3cd : 0x2e2247, line % 3 == 0 ? 0.035 : 0.022))
                c.setLineWidth(0.72)
                c.move(to: CGPoint(x: x, y: y))
                c.addLine(to: CGPoint(x: vertical ? x : width, y: vertical ? height : y))
                c.strokePath()
            }
        }
        func leaf(at p: CGPoint, angle: Double, length: Double) {
            c.saveGState()
            c.translateBy(x: p.x, y: p.y)
            c.rotate(by: angle)
            c.scaleBy(x: length, y: length)
            c.move(to: .zero)
            c.addCurve(
                to: CGPoint(x: 0.89, y: 0.08), control1: CGPoint(x: 0.24, y: 0.33),
                control2: CGPoint(x: 0.61, y: 0.23))
            c.addCurve(
                to: .zero, control1: CGPoint(x: 0.67, y: -0.13), control2: CGPoint(x: 0.30, y: -0.30))
            c.fillPath()
            c.restoreGState()
        }
        func sprig(_ k: Int, x: Double, y: Double) {
            c.saveGState()
            c.translateBy(x: x, y: y)
            if k % 2 == 0 { c.scaleBy(x: -1, y: 1) }
            c.rotate(by: k % 2 == 0 ? -0.27 : -0.48)
            let gold = color(0xffefbf, rose ? 0.127 : 0.13)
            let deep = color(rose ? 0x632e58 : 0x194e52, 0.104)
            let ink = k % 3 == 0 ? deep : gold
            c.setLineWidth(1.8)
            c.setStrokeColor(ink)
            c.setFillColor(ink)
            c.move(to: .zero)
            c.addQuadCurve(to: CGPoint(x: 14, y: 82), control: CGPoint(x: 0, y: 47))
            c.strokePath()
            for n in 0..<5 {
                let t = Double(n) / 6 + 0.17
                let p = CGPoint(x: 14 * t * t, y: 94 * t - 12 * t * t)
                leaf(at: p, angle: n % 2 == 0 ? 2.52 : 0.34, length: 42 - Double(n) * 3)
            }
            leaf(at: CGPoint(x: 13, y: 79), angle: 1.24, length: 31)
            c.setFillColor(gold)
            for (u, v, r) in [(37.0, 72.0, 3.8), (42, 84, 2.6), (31, 82, 2.3)] {
                c.fillEllipse(in: CGRect(x: u - r, y: v - r, width: 2 * r, height: 2 * r))
            }
            c.restoreGState()
        }
        for row in -1...4 {
            for col in -1...7 {
                let x = Double(col) * 195 + Double((row + 2) % 2) * 97.5
                let y = Double(row) * 172 + 40
                sprig(row + col + 8, x: x, y: y)
                c.setFillColor(color(0xffedcb, 0.135))
                for n in 0..<5 {
                    let a = Double(n) * 2 * .pi / 5
                    let u = x + 90 + 8 * cos(a)
                    let v = y + 4 + 8 * sin(a)
                    c.fillEllipse(in: CGRect(x: u - 4, y: v - 4, width: 8, height: 8))
                }
            }
        }
        return c.makeImage()!
    }

    // A moving crop on the *same completed frame*. No extra rendering,
    // retiming, new animation or repositioning of the pet relative to the fold.
    static func closer(_ image: CGImage, _ f: SCRoamFrame, entry: Double) -> CGImage {
        let width = 704.0
        let height = 396.0
        let p = f.anchor
        let margin = 0.94 * f.size
        let fraction = max(0, min(1, (p.x - zone.left - margin) / (zone.width - 2 * margin)))
        let progress: Double
        if f.activity == SCRoamUnder { progress = fraction } else { progress = entry < 0 ? 0 : 1 }
        let x = progress * (2 * zone.width - width)
        let y = max(0, min(2 * zone.height - height, 2 * (p.y - zone.top - 0.34 * f.size) - height / 2))
        let c = target(2 * w, 2 * h)
        let factor = 2 * zone.width / width
        c.interpolationQuality = .high
        c.draw(
            image,
            in: CGRect(
                x: -factor * x, y: -factor * (2 * zone.height - height - y),
                width: factor * 2 * zone.width, height: factor * 2 * zone.height))
        return c.makeImage()!
    }
    // Stream in memory. A generated PPM/PNG sequence at 60 fps would waste
    // disk space. The optional export requires ffmpeg in PATH.
    final class Film {
        private let writer = Process()
        private let pipe = Pipe()
        private(set) var count = 0
        init(_ destination: URL) throws {
            writer.executableURL = URL(fileURLWithPath: "/usr/bin/env")
            writer.arguments = [
                "ffmpeg", "-filter_threads", "1", "-loglevel", "error", "-nostdin", "-y", "-f", "rawvideo",
                "-pixel_format", "rgba",
                "-video_size", "1280x720", "-framerate", "60", "-i", "pipe:0", "-an", "-map_metadata", "-1",
                "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1",
                "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                "-c:v", "libx264", "-preset", "veryfast", "-threads", "1", "-crf", "15", "-g", "120",
                "-movflags", "+faststart", destination.path,
            ]
            writer.standardInput = pipe
            try writer.run()
        }
        func append(_ frame: CGImage) {
            precondition(frame.width == 1280 && frame.height == 720 && frame.bytesPerRow == 5120)
            pipe.fileHandleForWriting.write(frame.dataProvider!.data! as Data)
            count += 1
        }
        func finish() throws {
            try pipe.fileHandleForWriting.close()
            writer.waitUntilExit()
            precondition(writer.terminationStatus == 0)
            print("Film", count, "frames in", Double(count) / 60, "seconds")
        }
    }

    // Discover each phase from the route. The walk in, opening, crossing
    // and return need not have the same length for every pet or build.
    struct Crossing {
        let frames: [SCRoamFrame]
        let groups: [[Int]]
        let start: Int
        let end: Int
        init(_ route: FreeRoam, focus: SCPoint) {
            var frames = [SCRoamFrame]()
            var returned: Int?
            while frames.count < 1800 {
                let f = route.advance(
                    1.0 / 60, tempo: 1, attention: focus, settings: RoamSettings(), tricks: true)
                frames.append(f)
                if f.activity == SCRoamEmerge { returned = frames.count - 1 }
                if let returned, frames.count > returned + 34 { break }
            }
            let moves = [SCRoamDive, SCRoamUnder, SCRoamEmerge]
            let groups = moves.map { move in frames.indices.filter { frames[$0].activity == move } }
            precondition(groups.allSatisfy { $0.count > 10 && $0.count == $0.last! - $0.first! + 1 })
            precondition(groups[0].last! + 1 == groups[1][0] && groups[1].last! + 1 == groups[2][0])
            start = max(0, groups[0][0] - 46)
            end = groups[2].last! + 34
            precondition(frames.indices.contains(end))
            self.frames = frames
            self.groups = groups
        }
        func sample(_ phase: Int, _ u: Double) -> Int {
            let g = groups[phase]
            return g[Int(Double(g.count - 1) * u)]
        }
        var lengths: [Int] {
            [groups[0][0] - start] + groups.map { $0.count } + [end - groups[2].last!]
        }
    }

    // Optional numerical check of the same relief the Metal pass receives.
    // Save the raw local footprints before camera movement and the visible
    // root alongside them. The path indices are local to the pet's film.
    @MainActor final class Trace {
        var rows =
            "frame,move,elapsed,x,y,size,dx,dy,heading,tread,pressureX,pressureY,pace,fold,sink,ripple,headX,headY\n"
        var maps = Data()
        let imprint = PaperImprint()
        func record(_ index: Int, _ f: SCRoamFrame, _ pose: SCPortrait, _ pet: CatModel) {
            let p = sc_roam_paper(f)
            let columns: [Double] = [
                Double(index), Double(f.move), f.elapsed, f.anchor.x - zone.left, f.anchor.y - zone.top,
                f.size,
                p.dx, p.dy, p.heading, p.tread, p.pressureX, p.pressureY, f.pace, f.fold, f.sink, f.ripple,
                pose.head.x, pose.head.y,
            ]
            precondition(columns.allSatisfy { $0.isFinite })
            rows += columns.map { String($0) }.joined(separator: ",") + "\n"
            guard f.activity == SCRoamUnder else { return }
            let tall = pet.movement == .dog ? sc_paper_prick_ears(pet.handle) != 0 : pet.longEars
            var stance = f
            stance.direction = p.heading
            imprint.prepare(pet)
            precondition(imprint.sample(stance, family: pet.movement, tall: tall,
                                         links: Int(sc_tail_joints(pet.motionHandle))))
            precondition(imprint.width == 384 && imprint.pixels.contains(where: { $0 > 64 }))
            maps.append(contentsOf: imprint.pixels)
        }
        func save(_ name: String, _ directory: URL) throws {
            let dir = directory.appendingPathComponent("Trace", isDirectory: true)
            try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
            try Data(rows.utf8).write(to: dir.appendingPathComponent(name + ".csv"))
            try maps.write(to: dir.appendingPathComponent(name + ".r8"))
        }
    }

    static func validateControls(_ model: CatModel) {
        let origin = SCPoint(x: zone.left + zone.width * 0.36, y: zone.top + zone.height * 0.63)
        let blocker = SCRoamSurface(key: 102, box: zone, perch: 0)
        let selection = RoamDemo(SCRoamDive)
        var durations = [Int]()
        for tempo: Double in [0.5, 1, 1.9] {
            let route = FreeRoam(seed: 1207)
            route.start(
                zone, size: 106, at: origin, yaw: -1, pet: model.name,
                movement: sc_model_species(model.motionHandle))
            route.observe([], now: 0)
            route.tryMove(selection.move, toy: selection.toy)
            let settings = RoamSettings()
            var elapsed = 0
            var seen = Set<Int32>()
            var current = Set<Int32>()
            var last: Int32 = -1
            for _ in 0..<2400 {
                let f = route.advance(
                    1.0 / 60, tempo: tempo, attention: origin, settings: settings, tricks: true)
                elapsed += 1
                precondition(f.sink.isFinite && (0...1).contains(f.sink) && (0...1).contains(f.fold))
                if seen.contains(Int32(SCRoamEmerge.rawValue)) && f.activity != SCRoamEmerge { break }
                if f.activity == SCRoamDive || f.activity == SCRoamUnder || f.activity == SCRoamEmerge {
                    if f.move != last {
                        precondition(seen.insert(f.move).inserted)
                        last = f.move
                    }
                    if f.elapsed > 0.41 && current.insert(f.move).inserted {
                        let frozen = route.advance(
                            0, tempo: tempo, attention: origin, settings: settings, tricks: true)
                        precondition(
                            frozen.phase == f.phase && frozen.anchor.x == f.anchor.x
                                && frozen.anchor.y == f.anchor.y && frozen.sink == f.sink
                                && frozen.fold == f.fold)
                    }
                }
            }
            precondition(seen.count == 3 && seen == current && elapsed < 2400)
            durations.append(elapsed)
            route.stop()
        }
        precondition(durations[0] > durations[1] && durations[1] > durations[2])
        // No action when unavailable. Also cover a previously exposed seam
        // while approaching it, before the first paw has raised the paper.
        for pass in 0..<4 {
            let route = FreeRoam(seed: 1207)
            route.start(zone, size: 106, at: origin, yaw: -1)
            route.observe(pass == 0 ? [blocker] : [], now: 0)
            if pass < 2 { route.tryMove(selection.move) }
            var settings = RoamSettings()
            settings.wallpaper = pass != 2
            for frame in 0..<(pass < 2 ? 300 : 3600) {
                if pass == 1 && frame == 11 { route.observe([blocker], now: 0.18) }
                let f = route.advance(
                    1.0 / 60, tempo: 1, attention: origin, settings: settings, tricks: pass != 3)
                precondition(
                    f.sink == 0 && f.fold == 0 && f.ripple == 0,
                    "unexpected hide, pass \(pass) frame \(frame)")
            }
            route.stop()
        }
        print("Hide request, frozen frames, blocked seams, wallpaper off, tricks off and tempos", durations)
    }

    static func diff(_ first: CGImage, _ second: CGImage, in region: CGRect, threshold: Int = 3) -> Int {
        let a = first.dataProvider!.data!
        let b = second.dataProvider!.data!
        defer { withExtendedLifetime((a, b)) {} }
        let bytes = CFDataGetBytePtr(a)!
        let ref = CFDataGetBytePtr(b)!
        var changes = 0
        for y in Int(region.minY)..<Int(region.maxY) {
            for x in Int(region.minX)..<Int(region.maxX) {
                let i = y * first.bytesPerRow + x * 4
                if abs(Int(bytes[i]) - Int(ref[i])) > threshold || abs(Int(bytes[i + 1]) - Int(ref[i + 1])) > threshold
                    || abs(Int(bytes[i + 2]) - Int(ref[i + 2])) > threshold
                {
                    changes += 1
                }
            }
        }
        return changes
    }
    // A solid vertical wipe passed the old empty-pocket test. Look for
    // one uninterrupted slice of the actor that spans the inside of the
    // opening and the hindquarters, with the real lit hem over its nose.
    // These bounds are independent of the shader's equation.
    static func passage(_ image: CGImage, _ blank: CGImage, _ f: SCRoamFrame) -> Int {
        let a = image.dataProvider!.data!, b = blank.dataProvider!.data!
        defer { withExtendedLifetime((a, b)) {} }
        let actor = CFDataGetBytePtr(a)!, reference = CFDataGetBytePtr(b)!
        let px = f.size * 2
        func offset(_ x: Int, _ y: Int) -> Int {
            let col = f.direction < 0 ? x : image.width - 1 - x
            return (image.height - 1 - y) * image.bytesPerRow + 4 * col
        }
        let inner = Int(0.37 * px), outer = Int(0.70 * px)
        // Require a bright curled edge visible above the crossing and
        // the dark backing in the same column, under the raised sheet.
        var hem = 0
        for y in Int(0.48 * px)...Int(1.1 * px) {
            let at = offset(inner, y)
            if (0..<3).allSatisfy({ actor[at + $0] > 155 && reference[at + $0] > 155 }) {
                hem = y
            }
        }
        guard hem > Int(0.48 * px) else { return 0 }
        var rows = 0
        for y in Int(0.23 * px)..<hem {
            let inside = offset(inner, y)
            guard (0..<3).allSatisfy({ reference[inside + $0] < 135 }) else { continue }
            var through = true
            for x in inner...outer {
                let at = offset(x, y)
                if (0..<3).allSatisfy({ abs(Int(actor[at + $0]) - Int(reference[at + $0])) <= 8 }) {
                    through = false
                    break
                }
            }
            if through { rows += 1 }
        }
        return rows
    }
    // Render the actual MiniDesktop wallpaper into a local bitmap. The view
    // stays detached. Drive its same Hide request through a deterministic
    // FreeRoam route, without starting a screen-attached display link.
    static func mini(_ model: CatModel, out: URL) throws {
        let preview = MiniDesktop(frame: NSRect(x: 0, y: 0, width: w, height: h))
        let button = RoamDemo(SCRoamDive)
        preview.configure(
            model, settings: RoamSettings(), active: false, calm: false, tricks: true, request: button)
        let base = target(2 * w, 2 * h)
        base.scaleBy(x: 2, y: 2)
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: base, flipped: false)
        preview.draw(preview.bounds)
        NSGraphicsContext.restoreGraphicsState()
        let image = base.makeImage()!
        let stage = preview.subviews.compactMap { $0 as? StageView }.first!
        stage.frame = preview.bounds
        precondition(preview.window == nil && preview.hitTest(.zero) == nil)
        let board = target(480 * 3, 270 * 2)
        let engine = sc_create(341)!
        sc_use_model(engine, model.motionHandle)
        let route = FreeRoam(seed: 8821)
        defer {
            route.stop()
            stage.rest()
            sc_destroy(engine)
        }
        let work = SCDisplay(left: 0, top: 0, width: Double(w), height: Double(h))
        var options = sc_defaults()
        options.size = 68
        let feet = SCPoint(x: options.size * 1.18, y: Double(h) - options.size * 0.46)
        let look = SCPoint(x: Double(w) * 0.64, y: Double(h) * 1.4)
        route.start(
            work, size: options.size, at: feet, yaw: 0.55, pet: model.name,
            movement: sc_model_species(model.motionHandle))
        route.observe(preview.desks, now: 0)
        route.tryMove(button.move, toy: button.toy)
        let motion = Crossing(route, focus: look)
        let samples = [
            motion.sample(0, 0.25), motion.sample(0, 0.56), motion.sample(1, 0.25),
            motion.sample(1, 0.57), motion.sample(2, 0.41), motion.sample(2, 0.78),
        ]
        var n = 0
        for (i, f) in motion.frames.enumerated() where n < samples.count {
            let stamp = Double(i) / 60
            var pose = SCPortrait()
            let result = sc_roam_pose(engine, f, options, stamp, &pose)
            guard samples[n] == i else { continue }
            stage.show(
                model, pose, result, dotted: false, speaks: false, now: stamp, roaming: f, work: work,
                covers: route.covers
            ) {
                CGPoint(x: $0.x, y: work.height - $0.y)
            }
            let frame = draw(stage, f, image)
            board.draw(frame, in: CGRect(x: n % 3 * 480, y: (1 - n / 3) * 270, width: 478, height: 268))
            n += 1
        }
        precondition(n == samples.count)
        try PhotoLens.png(board.makeImage()!)!.write(to: out.appendingPathComponent("Settings.png"))
        print("Hide preset on detached Settings canvas", n)
    }

    // Follow the live async path without a real window, event tap or display
    // link. Surface identities change only after each command completes.
    static func confirm(
        _ stage: StageView, _ model: CatModel, _ pose: SCPortrait, _ output: SCOutput,
        _ f: SCRoamFrame, _ now: Double, _ back: CGImage, _ expected: CGImage
    ) {
        func pages() -> [IOSurface] {
            stage.subviews.filter { !$0.isHidden && ($0 is CatView || $0 is ToyLayer) }.flatMap {
                $0.layer?.sublayers ?? []
            }.compactMap { !$0.isHidden && $0.opacity > 0 ? $0.contents as? IOSurface : nil }
        }
        let old = pages()
        stage.show(
            model, pose, output, dotted: false, speaks: false, now: now, roaming: f, work: zone, covers: []
        ) {
            CGPoint(x: $0.x - zone.left, y: zone.height - ($0.y - zone.top))
        }
        let limit = Date(timeIntervalSinceNow: 2.0)
        var matched = false
        repeat {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.003))
            let current = pages()
            if current.isEmpty || current.contains(where: { s in old.contains(where: { $0 === s }) }) {
                continue
            }
            let actor = stage.subviews.compactMap { $0 as? CatView }.first!
            if f.sink < 0.999 && actor.isEmpty { continue }
            if (f.activity == SCRoamUnder || f.fold > 0.001)
                && !current.contains(where: { s in
                    actor.layer?.sublayers?.first?.contents as? IOSurface !== s
                })
            {
                continue
            }
            let actual = draw(stage, f, back)
            matched = (actual.dataProvider!.data! as Data) == (expected.dataProvider!.data! as Data)
            if matched { break }
        } while Date() < limit
        precondition(matched, "async vs preview mismatch at \(model.name), \(now)")
    }

    static func trip(_ name: String, _ side: Double, _ out: URL, _ film: Film?, _ close: Film?) throws {
        let url = Bundle.main.resourceURL!.appendingPathComponent("Cats/\(name).cat")
        let model = CatModel(url: url)!
        let stage = StageView(frame: NSRect(x: 0, y: 0, width: w, height: h))
        if side < 0 {
            validateControls(model)
            try mini(model, out: out)
        }
        let route = FreeRoam(seed: 1207)
        let engine = sc_create(7465)!
        defer {
            route.stop()
            stage.rest()
            sc_destroy(engine)
        }
        sc_use_model(engine, model.motionHandle)
        var options = sc_defaults()
        options.size = 106
        let origin = SCPoint(
            x: zone.left + zone.width * (0.5 + 0.14 * side), y: zone.top + zone.height * 0.63)
        route.start(
            zone, size: options.size, at: origin, yaw: side, pet: model.name,
            movement: sc_model_species(model.motionHandle))
        route.observe([], now: 0)
        route.tryMove(SCRoamDive)
        let live = StageView(frame: stage.frame)
        live.followPointer()
        defer { live.rest() }
        let flight = Crossing(route, focus: origin)
        let ticks = flight.frames
        let groups = flight.groups
        let checkContact = CommandLine.arguments.contains("--contact")
        let control = StageView(frame: stage.frame)
        defer { control.rest() }
        var minima = Array(repeating: Int.max, count: 3)
        var coverage = [String]()
        var consecutive = 0, longest = 0, duckRows = 0
        let trace = CommandLine.arguments.contains("--trace") ? Trace() : nil
        precondition(ticks[groups[0][0]].direction == side && ticks[groups[2][0]].direction == -side)
        let selected = groups.flatMap { frames in
            [0.12, 0.29, 0.38, 0.49, 0.67, 0.88].map { frames[Int(Double(frames.count - 1) * $0)] }
        }
        let board = target(312 * 6, 240 * 3)
        let back = ground(side > 0)
        let first = flight.start
        let last = flight.end
        let mid = groups[1][groups[1].count / 2]
        print("Sequence", name, first, last, groups.map { $0.count })
        print("Timings", name, flight.lengths)
        print(name, "tail links", sc_tail_joints(model.motionHandle))
        let sample = CGRect(x: 0, y: 0, width: 2 * w, height: 2 * h)
        for (i, f) in ticks.enumerated() {
            autoreleasepool {
                let now = Double(i) / 60
                var pose = SCPortrait()
                let output = sc_roam_pose(engine, f, options, now, &pose)
                if (first...last).contains(i) { trace?.record(i - first, f, pose, model) }
                let rolling = film != nil && (first...last).contains(i)
                let phase = groups.firstIndex { $0.contains(i) }
                if !rolling && i != mid && !selected.contains(i) && !(checkContact && phase != nil) { return }
                precondition(pose.boneCount == 48)
                stage.show(
                    model, pose, output, dotted: false, speaks: false, now: now, roaming: f, work: zone,
                    covers: route.covers
                ) {
                    CGPoint(x: $0.x - zone.left, y: zone.height - ($0.y - zone.top))
                }
                let frame = draw(stage, f, back)
                if checkContact, let phase {
                    // Subtract a matching empty fold. A moving flap alone
                    // must never count as the pet passing under the paper.
                    var empty = back
                    if phase != 1 {
                        var bare = f
                        bare.ripple = 0
                        control.show(model, pose, output, dotted: false, speaks: false,
                                     now: now, roaming: bare, work: zone, covers: route.covers) {
                            CGPoint(x: $0.x - zone.left, y: zone.height - ($0.y - zone.top))
                        }
                        empty = draw(control, bare, back, paperOnly: true)
                    }
                    if phase == 0 && f.elapsed >= 0.90 && f.elapsed <= 1.25 {
                        precondition(f.ripple == 0, "The raised walker cannot stand in for the visible body")
                        let span = passage(frame, empty, f)
                        if i - first == 114 { duckRows = span }
                        consecutive = span >= 6 ? consecutive + 1 : 0
                        longest = max(longest, consecutive)
                    }
                    let points = diff(frame, empty, in: sample, threshold: 8)
                    minima[phase] = min(minima[phase], points)
                    coverage.append("\(i - first),\(phase),\(points)")
                }
                if rolling {
                    film?.append(frame)
                    if let close {
                        let entering = i < groups[1][0]
                        close.append(closer(frame, f, entry: entering ? side : -side))
                    }
                }
                if i == mid {
                    let shown = diff(frame, back, in: sample)
                    precondition(shown > 2500, "missing moving relief")
                    let cover = SCDisplay(
                        left: f.anchor.x - 22, top: zone.top, width: 44, height: zone.height)
                    let strip = CGRect(
                        x: 2 * (cover.left - zone.left) + 2, y: 0, width: 84, height: Double(h * 2))
                    for (n, boxes) in [[cover], [zone], []].enumerated() {
                        stage.show(
                            model, pose, output, dotted: false, speaks: false, now: now, roaming: f,
                            work: zone, covers: boxes
                        ) {
                            CGPoint(x: $0.x - zone.left, y: zone.height - ($0.y - zone.top))
                        }
                        let changed = draw(stage, f, back)
                        let hidden = diff(changed, back, in: n == 0 ? strip : sample)
                        print("Moving cover", n, hidden, "of", shown)
                        if n == 0 { precondition(diff(changed, back, in: sample) > 1000) }
                        precondition(n == 2 ? hidden == shown : hidden == 0, "cover occlusion")
                        if n == 2 {
                            precondition(
                                (frame.dataProvider!.data! as Data) == (changed.dataProvider!.data! as Data)
                            )
                        }
                    }
                }
                guard let tile = selected.firstIndex(of: i) else { return }
                confirm(live, model, pose, output, f, now, back, frame)
                // A new window can cover an edge after the animation has
                // started. Check the front fold separately from the actor.
                if tile == 2 || tile == 15 {
                    let fold = draw(stage, f, back, paperOnly: true)
                    precondition(diff(fold, back, in: sample) > 500)
                    stage.show(
                        model, pose, output, dotted: false, speaks: false, now: now,
                        roaming: f, work: zone, covers: [zone]
                    ) {
                        CGPoint(x: $0.x - zone.left, y: zone.height - ($0.y - zone.top))
                    }
                    let masked = draw(stage, f, back, paperOnly: true)
                    let outside = diff(masked, back, in: sample)
                    print("Overlapped seam", name, f.move, "excess pixels", outside)
                    precondition(outside == 0, "paper leaked over a window")
                }
                let x = max(0, min(2 * w - 520, Int(2 * (f.anchor.x - zone.left)) - 260))
                let y = max(0, min(2 * h - 400, Int(2 * (f.anchor.y - zone.top)) - 256))
                let cropped = frame.cropping(to: CGRect(x: x, y: y, width: 520, height: 400))!
                board.draw(
                    cropped,
                    in: CGRect(x: (tile % 6) * 312, y: (2 - tile / 6) * 240, width: 310, height: 238))
                print(name, i, f.move, f.elapsed, f.sink, f.fold)
            }
        }
        if checkContact {
            print("Connected crossing", name, "span at 114", duckRows, "rows, held", longest, "frames")
            precondition(duckRows >= 6 && longest >= 8, "Pet must crawl into the open space below the edge")
            print("Paper contact", name, coverage.count, "phase minima", minima)
            try coverage.joined(separator: "\n").write(
                to: out.appendingPathComponent(name + "-contact.csv"), atomically: true, encoding: .utf8)
            precondition(coverage.count == groups.reduce(0) { $0 + $1.count })
            precondition(minima.allSatisfy { $0 >= 35 }, "Entire pet disappeared behind the fold")
        }
        try PhotoLens.png(board.makeImage()!)!.write(to: out.appendingPathComponent(name + ".png"))
        try trace?.save(name, out)
        print("Matched desktop and preview frames", name, selected.count)
        stage.clear()
        live.clear()
        precondition(stage.isEmpty && live.isEmpty && stage.window == nil && live.window == nil)
    }
    static func main() throws {
        setbuf(stdout, nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let out = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
        let movie = CommandLine.arguments.contains("--movie") || CommandLine.arguments.contains("--close")
        let film = try movie ? Film(out.appendingPathComponent("Wallpaper.mp4")) : nil
        let close =
            try movie && CommandLine.arguments.contains("--close")
            ? Film(out.appendingPathComponent("Close.mp4")) : nil
        try trip("Shadow", -1, out, film, close)
        try trip("Biscuit", 1, out, film, close)
        if CommandLine.arguments.contains("--contact") {
            try trip("Clover", -1, out, nil, nil)
        }
        try film?.finish()
        try close?.finish()
        precondition(NSApp.windows.isEmpty && !NSApp.isActive && NSApp.activationPolicy() == .prohibited)
        print("PASS")
    }
}
