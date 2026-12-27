import AppKit
import ShadowCore

/// A pet inherits shared settings until a personality is chosen.
struct PetMotion: Equatable, Codable {
    var speed: Double
    var sensitivity: Double
    var delay: Double
    var napAfter: Double

    static let standard = Self(speed: 1, sensitivity: 1, delay: 15, napAfter: 60)
    static let mellow = Self(speed: 0.8, sensitivity: 0.7, delay: 8, napAfter: 35)
    static let curious = Self(speed: 1.05, sensitivity: 1.2, delay: 15, napAfter: 60)
    static let playful = Self(speed: 1.3, sensitivity: 1.55, delay: 25, napAfter: 100)

    /// Both intervals start at the last movement. Leave time to lower the head.
    static func naps(after sit: Double) -> ClosedRange<Double> {
        (min(60, max(1, sit)) / 5).rounded(.up) * 5 + 5 ... 300
    }
    static func nap(_ seconds: Double, after sit: Double) -> Double {
        let range = naps(after: sit)
        return min(range.upperBound, max(range.lowerBound, seconds.isFinite ? seconds : 60))
    }

    var safe: Self {
        let limits = sc_sanitize(SCOptions(size: 108, speed: speed, sensitivity: sensitivity, idleDelay: delay))
        return Self(speed: limits.speed, sensitivity: limits.sensitivity, delay: max(1, limits.idleDelay),
                    napAfter: Self.nap(napAfter, after: limits.idleDelay))
    }
}

/// A created pet stores a recipe referencing its original rig. Two pets may
/// have the same name or share a rig without sharing edits.
struct PetProfile: Equatable, Codable {
    var nickname = ""
    var finish = PetFinish()
    var accent: UInt32?
    var motion: PetMotion?
    var template: String?
    var created: Date?
    var movement: PetSpecies?
    var fit: ModelFit?
    var favorite: Greeting?
    var welcome: Greeting {
        get { favorite ?? .surprise }
        set { favorite = newValue == .surprise ? nil:newValue }
    }

    static let nameLimit = 18
    func clean(for id: String) -> Self {
        var profile = self
        let name = nickname.components(separatedBy: .controlCharacters).joined(separator: " ")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        profile.nickname = name == id ? "" : String(name.prefix(Self.nameLimit))
        profile.motion = motion?.safe
        if let fit, !fit.valid { profile.fit = ModelFit() }
        return profile
    }

    func theme(_ original: SIMD3<Double>) -> SIMD3<Double> {
        guard let rgb = accent ?? finish.look?.accent else { return original }
        return Look.readable(SIMD3<Double>(PetFinish.rgb(rgb)))
    }
}

extension CatModel {
    /// The same pose and framing as the packaged menu icons. Render once on Save.
    func faceData() -> Data? {
        guard let image = faceImage() else { return nil }
        return NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
    }
    func faceImage() -> CGImage? {
        let side = 144
        let tall = longEars || meme != nil || finish.wardrobe.hat != .none || finish.wardrobe.ears == .tall
        let p = portrait(.sit, phase: 0.02, yaw: -0.42, size: Double(side) * (imported != nil ? 0.99 : meme != nil ? 1.21 : tall ? 1.34 : 1.62))
        let root = imported == nil
            ? CGPoint(x: Double(side) * 0.5 - p.head.x, y: Double(side) * (tall ? 0.64 : faceCenter) - p.head.y)
            : CGPoint(x: Double(side) * 0.54, y: Double(side) * 0.83)
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide: side, high: side),
            studio.draw(self, p, on: canvas, root: root, pixels: 1),
            let image = CatRenderer.image(canvas)
        else { return nil }
        return image
    }
}
