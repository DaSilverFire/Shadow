import Foundation
import ShadowCore

/// The sound bank is read-only, local and common to both platforms. It is
/// mapped on the first audible request. No model or setting depends on it.
struct CompanionAudio {
    let contents: Data
    static let shared: CompanionAudio? = {
        guard let url = Bundle.main.url(forResource:"Companion", withExtension:"sfx", subdirectory:"Sounds"),
              let data = try? Data(contentsOf:url, options:.mappedIfSafe),
              data.count < 12 * 1024 * 1024 else { return nil }
        return CompanionAudio(contents:data)
    }()

    func effect(_ id: Int32, take: Int32) -> [Int16]? {
        read { data, length, output, count in
            sc_sound_effect(data, length, id, take, output, count)
        }
    }

    func voice(_ cue: Int32, pet: CatModel, speed: Double) -> [Int16]? {
        let family = Int32(sc_model_species(pet.motionHandle).rawValue)
        // Resolve the movement actor, never the user's nickname or imported filename.
        let actor = pet.actor?.name ?? pet.name
        return actor.withCString { name in
            read { data, length, output, count in
                sc_sound_voice(data,length,family,cue,name,speed,output,count)
            }
        }
    }

    private func read(_ sample: (UnsafeRawPointer, Int32, UnsafeMutablePointer<Int16>?, Int32) -> Int32) -> [Int16]? {
        contents.withUnsafeBytes { data in
            guard let address = data.baseAddress, let bytes = Int32(exactly:data.count) else { return nil }
            let length = sample(address,bytes,nil,0)
            guard (1...144000).contains(length) else { return nil }
            var pcm = [Int16](repeating:0, count:Int(length))
            let actual = pcm.withUnsafeMutableBufferPointer { sample(address,bytes,$0.baseAddress,length) }
            return actual == length ? pcm : nil
        }
    }
}

/// A take advances only after the player agrees to start. A suppressed or
/// muted event never consumes a variation. The short notes need room to ring.
struct EffectVoices {
    struct Key: Hashable {
        var effect: PetEffect
        var take: Int32
    }
    private var next = [PetEffect:Int32]()
    private var last = -Double.infinity
    static let polyphony = 6

    func choose(_ cue: PetEffect, now: Double, volume: Double, active: Set<Key>) -> Key? {
        guard volume > 0, active.count < Self.polyphony else { return nil }
        let musical: Bool
        switch cue {
        case .highPing,.lowPing,.tonic,.third,.fifth,.sixth,.chord,.drumL,.drumR,.flam,.chime,.twinkle:
            musical = true
        default: musical = false
        }
        guard now-last >= (musical ? 0.032 : 0.080) else { return nil }
        for i in 0..<Int32(SCSoundTakes) {
            let key = Key(effect:cue,take:((next[cue] ?? 0)+i) % Int32(SCSoundTakes))
            if !active.contains(key) { return key }
        }
        return nil
    }

    mutating func started(_ key: Key, at now: Double) {
        last = now
        next[key.effect] = (key.take+1) % Int32(SCSoundTakes)
    }
}
