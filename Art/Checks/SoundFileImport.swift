// Offline macOS regression check. Creates only synthetic tones in its own
// temporary directory. Pass --mp3 to add the local FFmpeg encoder fixture.
import Darwin
import Foundation

#if !IMPORT_STANDALONE
    @testable import ShadowMac
#endif

@main enum SoundFileImportChecks {
    static func require(_ value: Bool, _ reason: String, line: UInt = #line) {
        if !value {
            print("FAIL", line, reason)
            exit(1)
        }
    }

    static func value<T: FixedWidthInteger>(_ data: Data, _ offset: Int, _ type: T.Type) -> T {
        data.withUnsafeBytes { T(littleEndian: $0.loadUnaligned(fromByteOffset: offset, as: T.self)) }
    }

    static func write<T: FixedWidthInteger>(_ word: T, _ offset: Int, to data: inout Data) {
        withUnsafeBytes(of: word.littleEndian) { bytes in
            data.replaceSubrange(offset..<(offset + bytes.count), with: bytes)
        }
    }

    static func samples(_ wave: Data) -> [Int16] {
        require((46...1_440_044).contains(wave.count) && wave.count % 2 == 0, "size")
        require(
            wave[0..<4].elementsEqual("RIFF".utf8) && wave[8..<16].elementsEqual("WAVEfmt ".utf8),
            "RIFF WAVE")
        require(wave[36..<40].elementsEqual("data".utf8), "no imported metadata")
        require(
            value(wave, 4, UInt32.self) == wave.count - 8 && value(wave, 16, UInt32.self) == 16
                && value(wave, 40, UInt32.self) == wave.count - 44, "chunk lengths")
        require(
            value(wave, 20, UInt32.self) == 0x0001_0001 && value(wave, 24, UInt32.self) == 24000
                && value(wave, 28, UInt32.self) == 48000 && value(wave, 32, UInt32.self) == 0x0010_0002,
            "mono 24 kHz PCM16")
        let pcm = wave.withUnsafeBytes { bytes in
            stride(from: 44, to: wave.count, by: 2).map {
                Int16(littleEndian: bytes.loadUnaligned(fromByteOffset: $0, as: Int16.self))
            }
        }
        require(pcm.first == 0 && pcm.last == 0, "gentle edges")
        return pcm
    }

    static func convert(_ arguments: [String]) throws {
        let job = Process()
        job.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        job.arguments = arguments
        try job.run()
        job.waitUntilExit()
        require(job.terminationStatus == 0, "could not encode a local test tone")
    }

    static func main() throws {
        let fm = FileManager.default
        let dir = fm.temporaryDirectory.appendingPathComponent(
            "SoundFileImport-" + UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: dir, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: dir) }
        func file(_ name: String) -> URL { dir.appendingPathComponent(name) }
        func save(_ data: Data, _ name: String) throws -> URL {
            let url = file(name)
            try data.write(to: url)
            return url
        }
        var rejections = 0
        func reject(_ url: URL) {
            do {
                _ = try SoundFileImport.read(url)
                require(false, "accepted " + url.lastPathComponent)
            } catch {
                require(error is LocalizedError && !error.localizedDescription.isEmpty, "localized problem")
                rejections += 1
            }
        }
        func tone(rate: Int) -> Data {
            let floats = (0..<(rate / 2)).map { i in sin(2 * Double.pi * 440 * Double(i) / Double(rate)) }
            return PetAudio.wav(floats.map { Int16(($0 * 8192).rounded()) }, rate: rate)
        }
        func checkTone(_ url: URL) throws {
            let pcm = samples(try SoundFileImport.read(url))
            require(abs(pcm.count - 12000) < 240, "half-second duration for " + url.lastPathComponent)
            let middle = pcm.dropFirst(1200).dropLast(1200)
            let rms = sqrt(middle.reduce(0.0) { $0 + Double($1) * Double($1) } / Double(middle.count))
            require(abs(rms - 5792) < 900, "amplitude for " + url.lastPathComponent)
            let cycles = zip(middle, middle.dropFirst()).filter { $0 <= 0 && $1 > 0 }.count
            require(
                abs(Double(cycles) * 24000 / Double(middle.count) - 440) < 5,
                "pitch for " + url.lastPathComponent)
        }
        require(
            Set(SoundFileImport.extensions).isSuperset(of: [
                "wav", "mp3", "aiff", "aif", "aifc", "flac", "caf", "m4a",
            ]), "picker types")
        for rate in [8000, 16000, 22050, 24000, 32000, 44100, 48000, 96000] {
            try checkTone(save(tone(rate: rate), "tone-\(rate).WAV"))
        }
        let mono = PetAudio.wav([Int16](repeating: -8013, count: 2400), rate: 24000)
        let url = try save(mono, "Quiet.wave")
        let converted = try SoundFileImport.read(url)
        let pcm = samples(converted)
        require(
            pcm.count == 2400 && pcm[100..<2300].allSatisfy { $0 == -8013 },
            "preserve a quiet negative level")
        require(pcm[24] == -4006 || pcm[24] == -4007, "half edge gain")
        require(
            pcm[1] > pcm[24] && pcm[24] > pcm[48] && pcm[24] == pcm[pcm.count - 25], "symmetric anti-click")
        require(
            try Data(contentsOf: url) == mono && SoundFileImport.read(url) == converted,
            "deterministic import, original untouched")

        func stereo(_ a: Int16, _ b: Int16) -> Data {
            var wav = PetAudio.wav(Array(repeating: [a, b], count: 2400).flatMap { $0 }, rate: 24000)
            write(UInt16(2), 22, to: &wav)
            write(UInt32(96000), 28, to: &wav)
            write(UInt16(4), 32, to: &wav)
            return wav
        }
        for pair: (Int16, Int16) in [
            (24000, 0), (0, -24000), (19000, -19000), (32400, 32400), (-32768, -32768),
        ] {
            let expected = Int16((Int(pair.0) + Int(pair.1)) / 2)
            let output = samples(try SoundFileImport.read(save(stereo(pair.0, pair.1), "Pair.WAV")))
            require(
                output.count == 2400 && output[120..<2280].allSatisfy { $0 == expected }, "channel average")
        }
        print("PASS resampling, pitch, gain, signed samples, stereo, taper and input preservation")

        let original = try save(tone(rate: 44100), "Seed.wav")
        for (type, codec, name) in [
            ("AIFF", "BEI16", "Apple.aif"), ("AIFC", "BEI16", "Apple.aifc"),
            ("caff", "LEI16", "Apple.caf"), ("m4af", "aac", "Apple.m4a"), ("m4af", "alac", "Lossless.m4a"),
            ("flac", "flac", "Apple.flac"),
        ] {
            try convert(["/usr/bin/afconvert", "-f", type, "-d", codec, original.path, file(name).path])
            try checkTone(file(name))
        }
        if CommandLine.arguments.contains("--mp3") {
            try convert([
                "ffmpeg", "-nostdin", "-loglevel", "error", "-threads", "1", "-i", original.path,
                "-map_metadata", "-1", "-codec:a", "libmp3lame", "-q:a", "2", file("Local.mp3").path,
            ])
            try checkTone(file("Local.mp3"))
            try convert([
                "ffmpeg", "-nostdin", "-loglevel", "error", "-threads", "1", "-i", original.path,
                "-af", "pan=stereo|c0=c0|c1=c0", "-map_metadata", "-1", "-codec:a", "libmp3lame", "-q:a",
                "2", file("Stereo.mp3").path,
            ])
            try checkTone(file("Stereo.mp3"))
            print("PASS mono and stereo MP3")
        }
        print("PASS AIFF, AIFF-C, CAF, AAC and Apple Lossless M4A, FLAC")

        var atLimit = [Int16](repeating: 2048, count: 30 * 48000)
        let edge = try save(PetAudio.wav(atLimit, rate: 48000), "Boundary.wav")
        require(try SoundFileImport.read(edge).count == 1_440_044, "exact 30-second boundary")
        if CommandLine.arguments.contains("--mp3") {
            try convert([
                "ffmpeg", "-nostdin", "-loglevel", "error", "-threads", "1", "-i", edge.path,
                "-map_metadata", "-1", "-codec:a", "libmp3lame", "-b:a", "64k", file("Thirty.mp3").path,
            ])
            require(
                try SoundFileImport.read(file("Thirty.mp3")).count == 1_440_044,
                "exact MP3 boundary with padding")
        }
        atLimit.append(2048)
        reject(try save(PetAudio.wav(atLimit, rate: 48000), "Too long.wav"))
        let large = try save(Data(), "Large.wav")
        let writer = try FileHandle(forWritingTo: large)
        try writer.truncate(atOffset: 64 * 1024 * 1024 + 1)
        try writer.close()
        reject(large)
        reject(URL(string: "https://example.invalid/sound.wav")!)
        reject(URL(string: "file://example.invalid/sound.wav")!)
        let link = file("Link.wav")
        try fm.createSymbolicLink(at: link, withDestinationURL: original)
        reject(link)
        let directory = file("Folder.wav")
        try fm.createDirectory(at: directory, withIntermediateDirectories: false)
        reject(directory)
        let fifo = file("Pipe.wav")
        require(mkfifo(fifo.path, 0o600) == 0, "fixture pipe")
        reject(fifo)
        reject(file("Absent.wav"))
        reject(try save(mono, "clip.m3u"))
        for size in [0, 4, 8, 11, 12, 20, 43, 44, 60, mono.count - 1] {
            reject(try save(Data(mono.prefix(size)), "Truncated.wav"))
        }
        for (prefix, name) in [
            ("#EXTM3U\nhttps://example.invalid/audio", "Playlist.mp3"), ("ID3", "ID3.mp3"),
            ("caff", "Invalid.caf"), ("fLaC", "Invalid.flac"),
        ] {
            reject(try save(Data((prefix + String(repeating: "!", count: 28)).utf8), name))
        }
        var invalid = mono
        write(UInt16(0), 22, to: &invalid)
        reject(try save(invalid, "Zero channels.wav"))
        invalid = mono
        write(UInt32(0), 24, to: &invalid)
        reject(try save(invalid, "Zero rate.wav"))
        invalid = mono
        write(UInt16(3), 20, to: &invalid)
        write(UInt16(32), 34, to: &invalid)
        write(UInt32(96000), 28, to: &invalid)
        write(UInt16(4), 32, to: &invalid)
        write(Float.nan.bitPattern, 128, to: &invalid)
        reject(try save(invalid, "Not a number.wav"))
        let apple = try Data(contentsOf: file("Apple.m4a"))
        guard let reference = apple.range(of: Data("url ".utf8)) else {
            fatalError("test lacks a local reference")
        }
        var external = apple
        external[reference.upperBound + 3] = 0
        reject(try save(external, "Reference.m4a"))
        var overflow = apple
        write(UInt32.max, 0, to: &overflow)
        reject(try save(overflow, "Overrun.m4a"))
        reject(try save(Data(apple.dropLast(1)), "Short.m4a"))
        print("PASS 30-second boundary and", rejections, "rejected unsafe, malformed or excessive inputs")
    }
}
