import Foundation

/// The editor stages changes in memory until the person saves the pet.
/// An unassigned take stays in the portable file and has no live effect.
struct PoseBook: Equatable {
    var actions: [PetAction] = []
    var slot: Clip = .idle
    var phase = 0.42
    var index: Int? { actions.firstIndex { $0.slot == slot.actionID } }
    var current: PetAction? { index.map { actions[$0] } }
    var frames: [PetKey] { current?.frames ?? [] }
    var selected: Int? { frames.firstIndex { abs($0.at - phase) < 0.00018 } }
    var values: PetKey {
        if let selected { return frames[selected] }
        return PetKey.interpolated(in: frames, at: phase)
    }
    var free: [Int] { actions.indices.filter { actions[$0].slot == nil } }

    mutating func put(_ action: PetAction) {
        if let index { actions[index] = action } else { actions.append(action) }
    }
    mutating func edit(_ apply: (inout PetKey) -> Void) {
        var action =
            current ?? PetAction(name: slot.title, slot: slot.actionID, frames: [PetKey(0), PetKey(1)])
        if let hit = action.frames.firstIndex(where: { abs($0.at - phase) < 0.00018 }) {
            phase = action.frames[hit].at
            apply(&action.frames[hit])
        } else {
            var new = PetKey.interpolated(in: action.frames, at: phase)
            apply(&new)
            action.frames.insert(new, at: action.frames.firstIndex { $0.at > phase } ?? action.frames.count)
        }
        put(action)
    }
    mutating func add() {
        if let i = selected {
            let j = min(i, frames.count - 2)
            phase = (frames[j].at + frames[j + 1].at) / 2
        }
        edit { _ in }
    }
    mutating func removeKey() {
        guard let index, let i = selected, i > 0, i < frames.count - 1 else { return }
        actions[index].frames.remove(at: i)
        phase = frames[i - 1].at
    }
    mutating func use(_ position: Int?) {
        if let index { actions[index].slot = nil }
        if let position, actions.indices.contains(position) {
            actions[position].slot = slot.actionID
            phase =
                actions[position].frames.dropFirst().first(where: { $0.at < 1 && !$0.values.isEmpty })?.at
                ?? 0.5
        }
    }

    mutating func append(_ imported: [PetAction]) {
        guard !imported.isEmpty else { return }
        var used = Set(actions.compactMap(\.slot))
        let first = actions.count
        for var take in imported {
            if let id = take.slot, !used.insert(id).inserted { take.slot = nil }
            actions.append(take)
        }
        // A single file with an unfamiliar action name can still be tried
        // immediately. Never displace an existing edit on import.
        if let assigned = actions[first...].compactMap(\.clip).first {
            slot = assigned
        } else if index == nil {
            actions[first].slot = slot.actionID
        }
        phase = 0.42
    }

    enum Example: String, CaseIterable {
        case wink = "Curious ears"
        case wave = "Little wave"
        case skip = "Double bounce"
        case bow = "Take a bow"
        case tail = "Tail swish"
        case listen = "What’s that?"
        var frames: [PetKey] {
            switch self {
            case .wink:
                return [
                    PetKey(0), PetKey(0.17, ["tilt": 0.18, "look": 0.2]),
                    PetKey(0.27, ["tilt": 0.36, "earL": 0.96, "earR": -0.22, "gazeX": 0.32]),
                    PetKey(0.32, ["tilt": 0.31, "earL": -0.14, "earR": 0.42]),
                    PetKey(0.42, ["tilt": 0.3, "earL": 0.31, "earR": 0.79]),
                    PetKey(0.51, ["tilt": 0.14, "blink": 0.94, "nod": 0.16]),
                    PetKey(0.61, ["nod": -0.05]), PetKey(0.82), PetKey(1),
                ]
            case .wave:
                return [
                    PetKey(0), PetKey(0.13, ["sway": -0.42, "squash": 0.42]),
                    PetKey(
                        0.29, ["pawL": 0.92, "reachL": 0.54, "tilt": -0.41, "sway": -0.52, "rise": 0.22]),
                    PetKey(0.4, ["pawL": 0.64, "reachL": 0.1, "tilt": -0.3, "sway": -0.5, "blink": 0.45]),
                    PetKey(0.51, ["pawL": 1, "reachL": 0.66, "tilt": -0.46, "sway": -0.5, "jaw": 0.21]),
                    PetKey(0.68, ["pawL": 0.26, "tilt": -0.13, "sway": -0.33]),
                    PetKey(0.76, ["bow": 0.21]), PetKey(0.94), PetKey(1),
                ]
            case .skip:
                return [
                    PetKey(0), PetKey(0.14, ["squash": 0.77, "bow": 0.46]),
                    PetKey(
                        0.29,
                        [
                            "hop": 0.92, "rise": 0.47, "pawL": 0.21, "pawR": 0.38, "tail": 0.43,
                            "squash": -0.26,
                        ]),
                    PetKey(0.44, ["squash": 0.73, "bow": 0.37, "blink": 0.65]),
                    PetKey(0.57, ["hop": 0.6, "rise": 0.29, "pawL": 0.25, "pawR": 0.1, "tail": -0.33]),
                    PetKey(0.7, ["squash": 0.48, "bow": 0.34]), PetKey(0.83, ["rise": 0.17]), PetKey(1),
                ]
            case .bow:
                return [
                    PetKey(0), PetKey(0.18, ["rise": 0.57, "raise": 0.37, "nod": -0.26]),
                    PetKey(0.44, ["bow": 0.94, "nod": 0.46, "blink": 1, "raise": 0.29, "squash": 0.42]),
                    PetKey(0.6, ["bow": 0.83, "nod": 0.38, "blink": 0.92, "raise": 0.16]),
                    PetKey(0.84, ["rise": 0.16, "nod": -0.15]), PetKey(1),
                ]
            case .tail:
                return [
                    PetKey(0), PetKey(0.2, ["tail": 0.8, "curl": 0.18, "sway": -0.28]),
                    PetKey(0.43, ["tail": -0.81, "raise": 0.25, "sway": 0.23, "earR": 0.33]),
                    PetKey(0.65, ["tail": 0.55, "raise": 0.15, "sway": -0.18]),
                    PetKey(0.86, ["tail": -0.27, "sway": 0.08]), PetKey(1),
                ]
            case .listen:
                return [
                    PetKey(0), PetKey(0.1, ["blink": 0.8, "squash": 0.28]),
                    PetKey(
                        0.21, ["tilt": 0.53, "look": -0.56, "gazeX": -0.4, "earR": -0.42, "rise": 0.52]),
                    PetKey(0.44, ["tilt": 0.39, "look": -0.41, "gazeX": 0.23, "earR": 0.43]),
                    PetKey(0.61, ["tilt": -0.4, "look": 0.31, "earL": 0.47]),
                    PetKey(0.8, ["tilt": -0.17]), PetKey(1),
                ]
            }
        }
    }
    mutating func example(_ example: Example) {
        let track = example.frames
        if let index { actions[index].slot = nil }
        put(PetAction(name: example.rawValue, slot: slot.actionID, frames: track))
        phase = track[2].at
    }
}
