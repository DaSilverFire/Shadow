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

    static func check() {
        let view = CGRect(x: 0, y: 0, width: 640, height: 440)
        let back = ToyLayer(frame: view)
        let front = ToyLayer(frame: view)
        let paper = RaisedPaper(back: back, front: front)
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
            if family == .rabbit || family == .fox {
                paint(family, tall: true)
                precondition(signatures.insert(pixels(back).alpha).inserted)
            }
        }
        // Red pandas and raccoons share a rounded ear and full tail.
        // Add the otter's small ears and the ferret's slender brush. The
        // two long-ear options remain separate from the ordinary outlines.
        precondition(signatures.count == 15)
        let all = SCDisplay(left: f.anchor.x - 280, top: f.anchor.y - 250, width: 600, height: 560)
        paint(.dog, [all])
        precondition(pixels(back).alpha.allSatisfy { $0 == 0 })
        for scale in [1.0, 2.0] {
            f.ripple = 0
            f.fold = 0.85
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
