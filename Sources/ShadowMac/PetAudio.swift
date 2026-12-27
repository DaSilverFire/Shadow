import Foundation
import ShadowCore

enum PetAudio {
    /// The purr lives beside its motion in the pet file. Only ask for
    /// audio when sounds are enabled and the cat actually starts to purr.
    static func purr(_ cat: CatModel, speed: Double) -> Data? {
        let count = sc_model_purr(cat.motionHandle, speed, nil, 0)
        guard count > 0 else { return nil }
        var pcm = [Int16](repeating: 0, count: Int(count))
        guard sc_model_purr(cat.motionHandle, speed, &pcm, count) == count else { return nil }
        return wav(pcm, rate: Int(SCPurrSampleRate))
    }

    static func wav(_ samples: [Int16], rate: Int) -> Data {
        var data = Data(capacity: 44 + 2 * samples.count)
        func tag(_ name: String) { data.append(contentsOf: name.utf8) }
        func write<T: FixedWidthInteger>(_ number: T) {
            var little = number.littleEndian
            withUnsafeBytes(of: &little) { data.append(contentsOf: $0) }
        }
        tag("RIFF")
        write(UInt32(36 + samples.count * 2))
        tag("WAVEfmt ")
        write(UInt32(16))
        write(UInt16(1))
        write(UInt16(1))
        write(UInt32(rate))
        write(UInt32(rate * 2))
        write(UInt16(2))
        write(UInt16(16))
        tag("data")
        write(UInt32(samples.count * 2))
        // Both supported Mac architectures are little endian.
        samples.withUnsafeBytes { data.append(contentsOf: $0) }
        return data
    }
}
