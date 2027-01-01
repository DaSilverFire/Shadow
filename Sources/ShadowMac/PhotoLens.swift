import AppKit
import CoreText
import ImageIO
import ShadowCore
import UniformTypeIdentifiers

/// A still photo is a sample from the selected actor, including custom motion,
/// model, wardrobe and coat. Sampling never changes the desktop simulation.
enum PhotoPose: Hashable {
    case clip(Clip)
    case trick(Int32)

    static let favorites: [PhotoPose] = [.sit, .idle, .both, .stretch, .sleep, .meow, .wonder, .run].map {
        PhotoPose.clip($0)
    }
    static var tricks: [PhotoPose] { (0..<sc_trick_count()).map { .trick($0 + 1) } }
    static var choices: [PhotoPose] {
        favorites + tricks
            + Clip.shelf.flatMap { $0.1.map(PhotoPose.clip) }.filter { !favorites.contains($0) }
    }
    var peak: Double {
        switch self {
        case .clip(let clip): return clip.phase(clip.poster)
        case .trick(let id): return sc_trick_peak(id)
        }
    }
    func title(for model: CatModel) -> String {
        switch self {
        case .clip(let clip): return model.label(clip)
        case .trick(let id): return String(cString: sc_trick_name(id))
        }
    }
    func sample(_ actor: CatModel, phase: Double, yaw: Double, size: Double) -> SCPortrait {
        switch self {
        case .clip(let clip): return actor.portrait(clip, phase: phase, yaw: yaw, size: size)
        case .trick(let id):
            var p = SCPortrait()
            sc_model_trick(actor.motionHandle, id, phase, -1, 0.085, yaw, size, &p)
            return p
        }
    }
}

enum PhotoScene: String, CaseIterable {
    case moon = "Moonrise"
    case meadow = "Meadow"
    case coast = "Sundown"
    case cabin = "Cabin"
    case sticker = "Sticker"
    case newYear = "New Year"
    var transparent: Bool { self == .sticker }
    var aspect: Double { transparent ? 1 : 4.0 / 3 }
}

struct PhotoShot: Equatable {
    var scene = PhotoScene.moon
    var pose = PhotoPose.clip(.sit)
    var phase = PhotoPose.clip(.sit).peak
    var degrees = -18.0
    var size = 0.90
    var portrait = false
    var caption = ""
    var newYear = NewYearCard()

    var aspect: Double { scene.aspect }
    var output: Int { scene.transparent ? 1536 : 2048 }
    var captionText: String {
        scene.transparent ? "" : Self.caption(caption).trimmingCharacters(in: .whitespacesAndNewlines)
    }
    static func caption(_ input: String) -> String {
        // A single emoji can span many Unicode scalars. Preserve joiners
        // in family names and cap the work on pathological pasted strings.
        var text = ""
        var budget = 1024
        for character in input.prefix(32) {
            budget -= character.utf8.count
            if budget < 0 { break }
            text.append(character)
        }
        let breaks = CharacterSet.controlCharacters.union(.newlines)
            .subtracting(CharacterSet(charactersIn: "\u{200C}\u{200D}"))
        return text.components(separatedBy: breaks).joined(separator: " ")
    }
    @MainActor func filename(for name: String) -> String {
        let clean = PetExchange.suggestedFilename(name) as NSString
        let suffix = " – " + scene.rawValue + ".png"
        let stem = PetProfile.limited(clean.deletingPathExtension, bytes: 255 - suffix.utf8.count)
        return (stem.isEmpty ? "Pet" : stem) + suffix
    }
    mutating func choose(_ next: PhotoPose) {
        pose = next
        phase = next.peak
    }
    mutating func step(_ by: Int) {
        let options = PhotoPose.choices
        let index = options.firstIndex(of: pose) ?? 0
        choose(options[(index + by + options.count) % options.count])
    }
}

/// Floor contacts stay relative to the measured photograph. Reuse the rig's
/// shadow pools so each planted paw is grounded and a leap still has lift.
struct PhotoCutout {
    struct Contact {
        let x, y, rx, ry, weight: Double
    }
    let image: CGImage
    let contacts: [Contact]
    /// Pose coordinates in the trimmed bitmap, with the origin at its top left.
    let head: CGPoint
    let span: Double

    init(_ image: CGImage, pose: SCPortrait, origin: CGPoint, frame: CGRect) {
        self.image = image
        let scale = Double(max(image.width, image.height)) / max(frame.width, frame.height)
        head = CGPoint(x: (origin.x + pose.head.x - frame.minX) * scale,
                       y: (origin.y + pose.head.y - frame.minY) * scale)
        span = pose.span * scale
        let c = cos(pose.yaw)
        let s = sin(pose.yaw)
        contacts = withUnsafeBytes(of: pose.pools) { bytes in
            let pools = bytes.bindMemory(to: Float.self)
            var result = [Contact]()
            for i in 0..<Int(pose.poolCount) {
                let x = Double(pools[i * 5])
                let y = Double(pools[i * 5 + 1])
                let z = Double(pools[i * 5 + 2])
                let r = Double(pools[i * 5 + 3])
                let gap = max(0, z - 0.83 * r)
                let weight = Double(pools[i * 5 + 4]) * exp(-gap * 1.82)
                guard weight > 0.006 else { continue }
                let px = origin.x + pose.span * (x * c - y * s + 0.046 * z)
                let py = origin.y - pose.span * (x * s + y * c - 0.055 * z) * sin(pose.elevation)
                result.append(
                    Contact(
                        x: (px - frame.minX) / frame.width, y: (py - frame.minY) / frame.height,
                        rx: pose.span * (1.60 * r + 0.32 * gap) / frame.width,
                        ry: pose.span * (0.79 * r + 0.22 * gap) / frame.height,
                        weight: min(0.38, weight * 0.86)))
            }
            return result
        }
    }
}

/// Two passes keep unusual poses, ears, long tails and imported shapes inside
/// the frame. Only the small proof is searched for the silhouette. The final
/// pass redraws the rig at full size with the measured camera, never scaling
/// a thumbnail up for export.
@MainActor final class PhotoLens {
    private struct Sample: Equatable {
        let pose: PhotoPose
        let phase, degrees: Double
        let pixels: Int
        init(_ shot: PhotoShot, pixels: Int) {
            pose = shot.pose
            phase = shot.phase
            degrees = shot.degrees
            self.pixels = pixels
        }
    }
    private weak var lastModel: CatModel?
    private var last: (Sample, PhotoCutout)?

    private static func bounds(_ image: CGImage) -> CGRect? {
        guard let data = image.dataProvider?.data, let bytes = CFDataGetBytePtr(data),
            image.bitsPerPixel == 32
        else { return nil }
        var x0 = image.width
        var x1 = -1
        var y0 = image.height
        var y1 = -1
        // CatRenderer.image always produces little-endian premultiplied BGRA.
        for y in 0..<image.height {
            let row = bytes + y * image.bytesPerRow
            for x in 0..<image.width where row[x * 4 + 3] != 0 {
                x0 = min(x0, x)
                x1 = max(x1, x)
                y0 = min(y0, y)
                y1 = max(y1, y)
            }
        }
        guard x0 <= x1 else { return nil }
        return CGRect(x: x0, y: y0, width: x1 - x0 + 1, height: y1 - y0 + 1)
    }

    private func subject(_ model: CatModel, _ sample: Sample) -> PhotoCutout? {
        if lastModel === model, let last, last.0 == sample { return last.1 }
        guard let studio = CatRenderer.shared else { return nil }
        let proof = 224
        let side = Double(proof)
        let anchor = CGPoint(x: side * 0.5, y: side * 0.68)
        let yaw = sample.degrees * .pi / 180
        guard let tile = studio.canvas(wide: proof, high: proof) else { return nil }
        var size = side * 0.48
        for _ in 0..<5 {
            var pose = sample.pose.sample(model, phase: sample.phase, yaw: yaw, size: size)
            guard pose.span > 0 && pose.span.isFinite else { return nil }
            let contacts = pose.poolCount
            // Keep the tricks' wrist sparks and hearts. Speech balloons
            // and floor shadows do not belong in a transparent sticker.
            if case .clip = sample.pose { pose.markCount = 0 }
            pose.poolCount = 0
            guard studio.draw(model, pose, on: tile, root: anchor, pixels: 1, outline: false),
                let proofImage = CatRenderer.image(tile), let box = Self.bounds(proofImage)
            else { return nil }
            guard box.minX >= 2 && box.minY >= 2 && box.maxX <= side - 2 && box.maxY <= side - 2 else {
                size *= 0.70
                continue
            }
            let frame = box.insetBy(dx: -2, dy: -2)
            let scale = Double(sample.pixels) / max(frame.width, frame.height)
            let target = CGPoint(x: (anchor.x - frame.minX) * scale, y: (anchor.y - frame.minY) * scale)
            guard let canvas = studio.canvas(wide: sample.pixels, high: sample.pixels),
                studio.draw(model, pose, on: canvas, root: target, pixels: scale, outline: false),
                let image = CatRenderer.image(canvas),
                let made = image.cropping(
                    to: CGRect(
                        origin: .zero,
                        size: CGSize(
                            width: ceil(frame.width * scale), height: ceil(frame.height * scale))))
            else { return nil }
            // The editor owns only one small cutout. The export dies after encoding.
            pose.poolCount = contacts
            let cutout = PhotoCutout(made, pose: pose, origin: anchor, frame: frame)
            if sample.pixels <= 768 {
                lastModel = model
                last = (sample, cutout)
            }
            return cutout
        }
        return nil
    }

    func badge(_ model: CatModel, trick: Int32) -> CGImage? {
        var frame = PhotoShot()
        frame.choose(.trick(trick))
        frame.degrees = -13
        return subject(model, Sample(frame, pixels: 112))?.image
    }

    func image(_ model: CatModel, shot: PhotoShot, export: Bool = false) -> CGImage? {
        let pixels = export ? shot.output : shot.scene.transparent ? 576 : 768
        // Keep the larger close-up sharp at print size. The editor reuses one cutout.
        let close = shot.portrait && !shot.scene.transparent
        let sample = Sample(shot, pixels: export ? (close ? 2048 : 1408) : 576)
        guard let pet = subject(model, sample) else { return nil }
        return PhotoArt.picture(shot, pet: pet, pixels: pixels)
    }
    func png(_ model: CatModel, shot: PhotoShot) -> Data? {
        guard let image = image(model, shot: shot, export: true) else { return nil }
        return Self.png(image)
    }
    static func copy(_ data: Data, to board: NSPasteboard) -> Bool {
        let item = NSPasteboardItem()
        guard item.setData(data, forType: .png) else { return false }
        board.clearContents()
        return board.writeObjects([item])
    }

    static func png(_ image: CGImage) -> Data? {
        let data = NSMutableData()
        guard let out = CGImageDestinationCreateWithData(data, UTType.png.identifier as CFString, 1, nil)
        else { return nil }
        CGImageDestinationAddImage(out, image, nil)
        return CGImageDestinationFinalize(out) ? data as Data : nil
    }
}
