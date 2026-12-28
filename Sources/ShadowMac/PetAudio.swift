import Foundation
import ShadowCore

enum PetAudio {
    /// Bring short effects and long voices into the same useful range. The
    /// quieter taps stay softer than the calls. Only run on first use of a
    /// sample, before the ordinary player volume and system output level.
    static func balanced(_ samples: [Int16], soft: Bool = false) -> [Int16] {
        guard !samples.isEmpty else { return [] }
        var energy = 0.0, peak = 0.0
        for sample in samples {
            let x = Double(sample)
            peak = max(peak, abs(x))
            energy += x*x
        }
        guard peak > 0 else { return samples }
        let rms = sqrt(energy / Double(samples.count))
        let gain = min(soft ? 9_200/peak : 12_800/peak, (soft ? 1_960 : 2_530)/rms, soft ? 3.8 : 5.0)
        return samples.map { Int16((Double($0) * gain).rounded()) }
    }

    /// The bundled meow includes a LIST chunk. Look up the data chunk
    /// instead of treating a fixed 44-byte header as part of the waveform.
    static func playback(_ wavData: Data, soft: Bool = false) -> Data? {
        guard wavData.count >= 44, wavData.prefix(4) == Data("RIFF".utf8),
              wavData[8..<12] == Data("WAVE".utf8) else { return nil }
        func number(_ index: Int) -> Int {
            Int(wavData.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: index, as: UInt32.self) })
        }
        var offset = 12
        var rate: Int?
        while offset <= wavData.count - 8 {
            let tag = wavData[offset..<offset+4]
            let count = number(offset+4)
            offset += 8
            guard count <= wavData.count-offset else { return nil }
            if tag == Data("fmt ".utf8) {
                guard count >= 16, number(offset) == 0x00010001, number(offset+12) == 0x00100002 else { return nil }
                rate = number(offset+4)
            } else if tag == Data("data".utf8), let rate, (8_000...96_000).contains(rate) {
                guard count > 0, count % 2 == 0 else { return nil }
                let samples = wavData.withUnsafeBytes { b in
                    stride(from:offset, to:offset+count, by:2).map {
                        b.loadUnaligned(fromByteOffset:$0, as:Int16.self)
                    }
                }
                return wav(balanced(samples,soft:soft), rate:rate)
            }
            offset += count + (count & 1)
        }
        return nil
    }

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
