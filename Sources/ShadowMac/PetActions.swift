import Foundation
import ShadowCore

/// All poses are deltas from a family performance. The clock, foot contacts,
/// interruptions and the transition to the next action still belong to Shadow.
extension Clip {
    var actionID: String { String(cString: spec.key) }
    static let actionSlots = Dictionary(uniqueKeysWithValues: allCases.map { ($0.actionID, $0) })
    static func matching(_ label: String) -> Clip? {
        let key = label.lowercased().filter(\.isLetter)
        if let match = actionSlots[key] { return match }
        if let match = allCases.first(where: { $0.title.lowercased().filter(\.isLetter) == key }) {
            return match
        }
        switch key {
        case "standing", "stand", "idleloop", "breathe": return .idle
        case "walking", "walkcycle", "walkloop": return .walk
        case "running", "sprint", "runloop", "gallop": return .run
        case "sitting": return .sit
        case "sleeping", "asleep", "nap": return .sleep
        case "bark", "squeak", "howl", "call", "speak", "voice": return .meow
        case "petted", "petting", "cuddle", "nuzzle": return .purr
        case "jump", "hop": return .leap
        case "leftclick", "pawleft": return .left
        case "rightclick", "pawright": return .right
        case "middleclick", "paws": return .both
        case "wag", "tailwag": return .tail
        default: return nil
        }
    }
}

enum PoseLane: String, CaseIterable {
    case nod, tilt, look, earL, earR, blink, jaw, gazeX, gazeY, tail, curl, raise
    case pawL, pawR, reachL, reachR, footL, footR, bow, sway, rise, hop, twist, roll, pitch, squash
    static let columns = Dictionary(uniqueKeysWithValues: allCases.enumerated().map { ($1.rawValue, $0) })
    var label: String {
        switch self {
        case .nod: return "Nod"
        case .tilt: return "Tilt"
        case .look: return "Turn head"
        case .earL: return "Left ear"
        case .earR: return "Right ear"
        case .blink: return "Close eyes"
        case .jaw: return "Open mouth"
        case .gazeX: return "Look across"
        case .gazeY: return "Look up"
        case .tail: return "Swing"
        case .curl: return "Curl tip"
        case .raise: return "Lift tail"
        case .pawL: return "Left paw"
        case .pawR: return "Right paw"
        case .reachL: return "Reach left"
        case .reachR: return "Reach right"
        case .footL: return "Left foot"
        case .footR: return "Right foot"
        case .bow: return "Bow"
        case .sway: return "Sway"
        case .rise: return "Stand tall"
        case .hop: return "Jump"
        case .twist: return "Turn"
        case .roll: return "Lean"
        case .pitch: return "Rock"
        case .squash: return "Squash"
        }
    }
}

enum PoseCurve: String, Codable, CaseIterable {
    case smooth, linear, hold
    var code: Int32 { self == .smooth ? 0 : self == .linear ? 1 : 2 }
}

struct PetKey: Codable, Equatable {
    var at: Double
    var values: [String: Double]
    var curve: PoseCurve?

    init(_ at: Double, _ values: [String: Double] = [:], curve: PoseCurve? = nil) {
        self.at = at
        self.values = values
        self.curve = curve
    }
    subscript(_ lane: PoseLane) -> Double {
        get { values[lane.rawValue] ?? 0 }
        set { values[lane.rawValue] = abs(newValue) < 0.00001 ? nil : newValue }
    }

    // Editor insertion samples the unscaled curve so adding a pose starts
    // at the current value even when preview strength is below 100 percent.
    static func interpolated(in frames: [PetKey], at t: Double) -> Self {
        guard let b = frames.firstIndex(where: { $0.at >= t }), b > 0 else { return PetKey(t) }
        let a = b - 1
        let width = frames[b].at - frames[a].at
        let u = (t - frames[a].at) / width
        var key = PetKey(t, curve: frames[a].curve)
        for lane in PoseLane.allCases {
            let v = frames[a][lane]
            let w = frames[b][lane]
            func slope(_ i: Int) -> Double {
                (frames[i][lane] - frames[i - 1][lane]) / (frames[i].at - frames[i - 1].at)
            }
            func tangent(_ i: Int) -> Double {
                guard i > 0, i + 1 < frames.count, frames[i - 1].curve != .hold,
                    frames[i].curve != .hold
                else { return 0 }
                let l = slope(i)
                let r = slope(i + 1)
                return l * r <= 0 ? 0 : width * 2 * l * r / (l + r)
            }
            switch frames[a].curve ?? .smooth {
            case .smooth:
                key[lane] =
                    v + (w - v) * u * u * (3 - 2 * u) + u * (1 - u)
                    * (tangent(a) * (1 - u) - tangent(b) * u)
            case .linear: key[lane] = v + (w - v) * u
            case .hold: key[lane] = u == 1 ? w : v
            }
        }
        return key
    }
}

struct PetAction: Codable, Equatable {
    var name: String
    var slot: String?
    var frames: [PetKey]
    var strength: Double?
    var clip: Clip? { slot.flatMap { Clip.actionSlots[$0] } }

    static func checked(_ list: [PetAction]?) throws -> [PetAction]? {
        guard let list, !list.isEmpty else { return nil }
        guard list.count <= 64 else { throw PetFileError.motionLimit }
        var claimed = Set<String>()
        var total = 0
        for action in list {
            total += action.frames.count
            guard total <= 4096, action.frames.count <= 181 else { throw PetFileError.motionLimit }
            if let key = action.slot {
                guard action.clip != nil, claimed.insert(key).inserted else { throw PetFileError.animation }
            }
            guard action.name.utf8.count <= 192,
                !action.name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                action.name.rangeOfCharacter(from: .controlCharacters) == nil,
                (0...1).contains(action.strength ?? 1),
                action.frames.count >= 2, action.frames.first?.at == 0, action.frames.last?.at == 1
            else { throw PetFileError.animation }
            var prior: Float = -1
            for key in action.frames {
                guard (0...1).contains(key.at), Float(key.at) - prior >= 0.0001,
                    key.values.allSatisfy({ PoseLane.columns[$0.key] != nil && (-1...1).contains($0.value) }
                    )
                else { throw PetFileError.animation }
                prior = Float(key.at)
            }
        }
        return list
    }

    static func native(_ list: [PetAction]) throws -> [SCMotionKey] {
        guard PoseLane.allCases.count == Int(SCMotionChannelCount.rawValue),
            let actions = try checked(list)
        else { return [] }
        var result = [SCMotionKey]()
        for item in actions {
            guard let clip = item.clip else { continue }
            for key in item.frames {
                var k = SCMotionKey()
                k.clip = clip.rawValue
                k.curve = (key.curve ?? .smooth).code
                k.phase = Float(key.at)
                withUnsafeMutableBytes(of: &k.channel) { bytes in
                    let channels = bytes.bindMemory(to: Float.self)
                    for (name, value) in key.values {
                        if let i = PoseLane.columns[name] {
                            channels[i] = Float(value * (item.strength ?? 1))
                        }
                    }
                }
                result.append(k)
            }
        }
        return result
    }

    static func readClips(_ file: URL) throws -> [PetAction] {
        let bytes = try PetFile.data(from: file)
        let list: [PetAction]?
        switch file.pathExtension.lowercased() {
        case "glb": list = try PetGLB.actions(bytes)
        case PetFile.type:
            let recipe = try JSONDecoder().decode(PetFile.self, from: bytes)
            guard recipe.format == "shadow.pet", recipe.version == 1 else { throw PetFileError.version }
            list = recipe.animations
        default: throw PetFileError.format
        }
        guard let actions = try checked(list) else { throw PetFileError.noClips }
        return actions
    }
}

extension PetProfile {
    var assignedActions: [PetAction]? {
        guard let animations, animations.contains(where: { $0.slot != nil }) else { return nil }
        return animations.filter { $0.slot != nil }
    }
}
