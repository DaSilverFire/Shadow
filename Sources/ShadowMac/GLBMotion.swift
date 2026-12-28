import Foundation
import simd

/// Tracks are converted while the GLB is open. No GLB bytes, native callbacks
/// or file references need to be kept for an animation-only import.
struct GLBTake: Decodable {
    struct Sampler: Decodable {
        let input, output: Int
        let interpolation: String?
    }
    struct Channel: Decodable {
        struct Target: Decodable {
            let node: Int?
            let path: String
        }
        let target: Target
        let sampler: Int
    }
    let name: String?
    let samplers: [Sampler]
    let channels: [Channel]
}

struct GLBCurve {
    enum Path: String { case rotation, translation, scale }
    enum Mode: String {
        case linear = "LINEAR"
        case step = "STEP"
        case cubic = "CUBICSPLINE"
    }
    let bone: String
    let path: Path
    let mode: Mode
    let times: [Float]
    let samples: [SIMD4<Float>]
    let rest: SIMD4<Float>
    let parent: simd_float3x3
    let basis: simd_quatf

    static func part(_ label: String?) -> String? {
        guard let label, label.utf8.count <= 256 else { return nil }
        if let i = PetMeshSource.bone(label) { return PetMeshSource.names[Int(i)] }
        let bare = label.split(separator: ":").last?.lowercased().filter(\.isLetter) ?? ""
        switch bare {
        case "hips", "hip": return "Pelvis"
        case "body", "armature": return "Root"
        case "leftear", "earleft", "earl": return "Ear.L"
        case "rightear", "earright", "earr": return "Ear.R"
        case "leftpaw", "leftfrontpaw", "pawl", "lefthand", "handl": return "Hand.L"
        case "rightpaw", "rightfrontpaw", "pawr", "righthand", "handr": return "Hand.R"
        case "leftfoot", "footl", "lefthindpaw": return "Foot.L"
        case "rightfoot", "footr", "righthindpaw": return "Foot.R"
        case "tail", "tailbase": return "Tail.01"
        case "tailtip": return "Tail.12"
        case "head": return "Head"
        case "jaw": return "Jaw"
        case "neck": return "Neck"
        case "chest": return "Chest"
        case "spine": return "Spine"
        default: return nil
        }
    }

    func value(at t: Float) throws -> SIMD4<Float> {
        var lo = 0
        var hi = times.count
        while lo < hi {
            let j = (lo + hi) / 2
            if times[j] > t { hi = j } else { lo = j + 1 }
        }
        let a = max(0, lo - 1)
        let b = min(times.count - 1, lo)
        let v = samples[mode == .cubic ? 3 * a + 1 : a]
        if a == b || mode == .step { return v }
        let span = times[b] - times[a]
        let u = (t - times[a]) / span
        if mode == .cubic {
            // glTF stores incoming tangent, value, outgoing tangent.
            let w = samples[3 * b + 1]
            let result = v + (w - v) * (u * u * (3 - 2 * u))
            let s = samples[3 * a + 2] * (1 - u) - samples[3 * b] * u
            let x = result + s * (span * u * (1 - u))
            guard simd_length_squared(x).isFinite else { throw PetFileError.animation }
            if path != .rotation { return x }
            guard simd_length_squared(x) > 1e-10 else { throw PetFileError.animation }
            return simd_normalize(x)
        }
        let w = samples[b]
        if path != .rotation { return v + (w - v) * u }
        return simd_slerp(simd_quatf(vector: v), simd_quatf(vector: w), u).vector
    }

    func add(at t: Float, to values: inout [String: Double]) throws {
        let v = try value(at: t)
        func put(_ channel: PoseLane, _ x: Float) {
            values[channel.rawValue, default: 0] += Double(x)
        }
        let left = bone.hasSuffix(".L")
        let sign: Float = left ? 1 : -1
        if path == .scale {
            if bone == "Jaw" { put(.jaw, (v.y - rest.y) * 1.5) }
            if ["Root", "Pelvis", "Chest", "Spine"].contains(bone), abs(rest.y) > 0.00001 {
                put(.squash, (1 - v.y / rest.y) / 0.16)
            }
            return
        }
        if path == .translation {
            let d = parent * SIMD3<Float>(v.x - rest.x, v.y - rest.y, v.z - rest.z)
            switch bone {
            case "Root":
                put(.hop, max(0, d.y) / 0.47)
                put(.squash, -min(0, d.y) / 0.15)
                put(.sway, d.x / 0.34)
            case "Pelvis", "Spine", "Chest":
                put(.sway, d.x / 0.22)
                put(.rise, d.y / 0.22)
            case "Neck", "Head":
                put(.bow, -d.y / 0.25)
                put(.sway, d.x / 0.25)
            case "Jaw": put(.jaw, -d.y / 0.13)
            case "Hand.L", "Hand.R":
                put(left ? .pawL : .pawR, d.y / 0.66)
                put(left ? .reachL : .reachR, d.z / 0.39)
            case "Foot.L", "Foot.R": put(left ? .footL : .footR, d.y / 0.39)
            case "Lid.L", "Lid.R": put(.blink, -d.y / 0.2)
            case "Gaze.L", "Gaze.R":
                put(.gazeX, d.x / 0.16)
                put(.gazeY, d.y / 0.16)
            default: break
            }
            return
        }
        // A local rotation delta is expressed in the parent's rest frame.
        // Reorient from Y-up glTF into the Z-up puppet before decomposition.
        let q = simd_normalize(simd_quatf(vector: v) * simd_quatf(vector: rest).inverse)
        let magnitude = simd_length(q.imag)
        if magnitude < 1e-7 { return }
        let angle = 2 * atan2(magnitude, abs(q.real)) * 180 / Float.pi
        let d = basis.act(q.imag * ((q.real < 0 ? -angle : angle) / magnitude))
        let pitch = d.x
        let cant = -d.z
        let yaw = d.y
        switch bone {
        case "Neck", "Head":
            put(.nod, pitch / 29)
            put(.tilt, cant / 31)
            put(.look, yaw / 44)
        case "Ear.L", "Ear.R": put(left ? .earL : .earR, (-pitch + sign * (cant - yaw) * 0.52) / 54)
        case "Gaze.L", "Gaze.R", "Eye.L", "Eye.R":
            put(.gazeX, yaw / 50)
            put(.gazeY, -pitch / 46)
        case "Lid.L", "Lid.R": put(.blink, abs(pitch) / 65)
        case "Jaw": put(.jaw, abs(pitch) / 30)
        case "Pelvis", "Root":
            put(.roll, cant / 14)
            put(.pitch, pitch / 13)
            put(.twist, yaw / 37)
        case "Spine", "Chest":
            put(.bow, pitch / 24)
            put(.sway, cant / 26)
            put(.twist, yaw / 42)
        case "Arm.L", "Arm.R", "Forearm.L", "Forearm.R", "Hand.L", "Hand.R":
            put(left ? .pawL : .pawR, (-pitch + sign * cant * 0.36) / 56)
            put(left ? .reachL : .reachR, sign * yaw / 64)
        case "Thigh.L", "Thigh.R", "Shin.L", "Shin.R", "Hock.L", "Hock.R", "Foot.L", "Foot.R":
            put(left ? .footL : .footR, pitch / 52)
        default:
            if bone.hasPrefix("Tail.") {
                let u = Float(bone.suffix(2)) ?? 1
                put(.tail, yaw / 48)
                if u < 4 { put(.raise, pitch / 32) } else { put(.curl, pitch / 54) }
            }
        }
    }

    /// Keep the timeline editable after an export that baked every frame.
    /// Preserve steep turns and extrema. The largest allowed error in any
    /// axis at any original sample is 0.65 percent of one control's range.
    static func simplified(_ keys: [PetKey]) -> [PetKey] {
        guard keys.count > 3, let first = keys.first, let last = keys.last else { return keys }
        let lanes = PoseLane.allCases.filter { lane in keys.contains { $0[lane] != 0 } }
        var selected = [first]
        func split(_ a: Int, _ b: Int) {
            if b <= a + 1 { return }
            var worst = 0.0065
            var pick = -1
            for i in (a + 1)..<b {
                let fraction = (keys[i].at - keys[a].at) / (keys[b].at - keys[a].at)
                for lane in lanes {
                    let predicted = keys[a][lane] + (keys[b][lane] - keys[a][lane]) * fraction
                    let error = abs(keys[i][lane] - predicted)
                    if error > worst {
                        worst = error
                        pick = i
                    }
                }
            }
            guard pick >= 0 else { return }
            split(a, pick)
            selected.append(keys[pick])
            split(pick, b)
        }
        split(0, keys.count - 1)
        selected.append(last)
        return selected
    }

    static func convert(_ tracks: [GLBCurve], name: String?, number: Int, cap: Int) throws -> PetAction? {
        guard let first = tracks.compactMap({ $0.times.first }).min(),
            let last = tracks.compactMap({ $0.times.last }).max(), last > first
        else { return nil }
        let span = last - first
        guard span >= 0.001, span <= 3600 else { throw PetFileError.animation }
        let steps = tracks.allSatisfy { $0.mode == .step }
        // Preserve irregular authoring times. Fill intervals for arcs, and
        // fit very dense exports to the same 60 fps motion budget as a pet.
        var points = Set<Float>()
        for track in tracks {
            points.formUnion(track.times)
            if points.count > cap { break }
        }
        let fill = min(cap - 1, max(2, Int((span * 30).rounded(.up))))
        if !steps && tracks.contains(where: { $0.mode == .cubic || $0.path == .rotation }) {
            for i in 0...fill { points.insert(first + span * (Float(i) / Float(fill))) }
        }
        var ordered: [Double] = [0]
        if points.count > cap {
            ordered = (0..<(cap - 1)).map { Double($0) / Double(cap - 1) }
        } else {
            for time in points.sorted() {
                let x = Double((time - first) / span)
                if x - ordered[ordered.count - 1] > 0.0002 && x < 0.9998 { ordered.append(x) }
            }
        }
        ordered.append(1)
        var keys: [PetKey] = []
        for phase in ordered {
            let t = phase == 1 ? last : first + Float(phase) * span
            var values: [String: Double] = [:]
            for track in tracks { try track.add(at: t, to: &values) }
            guard values.values.allSatisfy(\.isFinite) else { throw PetFileError.animation }
            let packed = values.compactMapValues { v -> Double? in
                let q = min(1, max(-1, (v * 10_000).rounded() / 10_000))
                return q == 0 ? nil : q
            }
            keys.append(PetKey(phase, packed, curve: steps ? .hold : .linear))
        }
        guard keys.contains(where: { !$0.values.isEmpty }) else { return nil }
        let label = (name ?? "").components(separatedBy: .controlCharacters).joined(separator: " ")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        let suffix =
            label.components(separatedBy: "|").last?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
        let title = String(suffix.unicodeScalars.prefix(46))
        return PetAction(
            name: title.isEmpty ? "Take \(number)" : title,
            slot: Clip.matching(title)?.actionID, frames: steps ? keys : simplified(keys))
    }
}
