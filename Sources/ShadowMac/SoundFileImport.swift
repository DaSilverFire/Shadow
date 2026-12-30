import AVFoundation
import AudioToolbox
import Darwin
import Foundation

/// Import on a worker. Only the returned WAVE is kept. No media asset,
/// player, output device, audio session or persistent bookmark is needed.
enum SoundFileImport {
    static let extensions = ["wav", "wave", "mp3", "aiff", "aif", "aifc", "m4a", "flac", "caf"]
    private static let rate = 24_000
    private static let seconds = 30
    private static let byteLimit = 64 * 1_024 * 1_024

    private enum Failure: LocalizedError {
        case local, size, length, type, badAudio
        var errorDescription: String? {
            switch self {
            case .local: return "Choose an audio file saved on this Mac."
            case .size: return "Choose a file no larger than 64 MB."
            case .length: return "Choose a sound that lasts 30 seconds or less."
            case .type: return "Choose a WAV, MP3, AIFF, M4A, FLAC or CAF sound."
            case .badAudio:
                return "Shadow couldn’t read this sound. Try a complete, unprotected audio file."
            }
        }
    }

    static func read(_ url: URL) throws -> Data {
        guard url.isFileURL, ["", "localhost"].contains(url.host?.lowercased() ?? ""),
            !url.hasDirectoryPath, !url.path.utf8.contains(0)
        else { throw Failure.local }
        guard extensions.contains(url.pathExtension.lowercased()) else { throw Failure.type }
        let scoped = url.startAccessingSecurityScopedResource()
        defer { if scoped { url.stopAccessingSecurityScopedResource() } }

        let fd = url.withUnsafeFileSystemRepresentation { name -> Int32 in
            var initial = stat()
            guard let name, lstat(name, &initial) == 0, initial.st_mode & S_IFMT == S_IFREG,
                initial.st_flags & UInt32(SF_DATALESS) == 0
            else { return -1 }
            return Darwin.open(name, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW)
        }
        guard fd >= 0 else { throw Failure.local }
        let file = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
        defer { try? file.close() }
        var info = stat()
        var volume = statfs()
        guard fstat(fd, &info) == 0, info.st_mode & S_IFMT == S_IFREG,
            info.st_flags & UInt32(SF_DATALESS) == 0,
            fstatfs(fd, &volume) == 0, volume.f_flags & UInt32(MNT_LOCAL) != 0
        else {
            throw Failure.local
        }
        guard info.st_size <= byteLimit else { throw Failure.size }
        guard info.st_size > 0,
            let data = try? file.read(upToCount: Int(info.st_size) + 1),
            data.count == info.st_size
        else { throw Failure.badAudio }
        let hint = try container(data)
        // Give Core Audio the bounded bytes, never a URL to resolve.
        return try data.withUnsafeBytes { raw in
            var source = raw
            return try withUnsafeMutablePointer(to: &source) { context in
                var id: AudioFileID?
                let status = AudioFileOpenWithCallbacks(
                    context,
                    { context, offset, count, buffer, copied in
                        copied.pointee = 0
                        let view = context.assumingMemoryBound(to: UnsafeRawBufferPointer.self).pointee
                        guard offset >= 0, offset < view.count else { return noErr }
                        let size = min(Int(count), view.count - Int(offset))
                        buffer.copyMemory(
                            from: view.baseAddress!.advanced(by: Int(offset)), byteCount: size)
                        copied.pointee = UInt32(size)
                        return noErr
                    }, nil,
                    { context in
                        Int64(context.assumingMemoryBound(to: UnsafeRawBufferPointer.self).pointee.count)
                    }, nil, hint, &id)
                guard status == noErr, let id else { throw Failure.badAudio }
                defer { AudioFileClose(id) }
                return try decode(id, expected: hint, data: data)
            }
        }
    }

    private static func container(_ data: Data) throws -> AudioFileTypeID {
        guard data.count >= 12 else { throw Failure.badAudio }
        func isTag(_ i: Int, _ s: String) -> Bool { data[i..<i + 4].elementsEqual(s.utf8) }
        if isTag(0, "RIFF") && isTag(8, "WAVE") {
            guard data.count - 8 >= number(data, 4).byteSwapped else { throw Failure.badAudio }
            return kAudioFileWAVEType
        }
        if isTag(0, "FORM") && (isTag(8, "AIFF") || isTag(8, "AIFC")) {
            guard data.count - 8 >= number(data, 4) else { throw Failure.badAudio }
            return isTag(8, "AIFC") ? kAudioFileAIFCType : kAudioFileAIFFType
        }
        if isTag(0, "caff") { return kAudioFileCAFType }
        if isTag(0, "fLaC") { return kAudioFileFLACType }
        if isTag(4, "ftyp") {
            try selfContained(data)
            return kAudioFileM4AType
        }
        if mp3Frame(data) != nil { return kAudioFileMP3Type }
        throw Failure.badAudio
    }

    private static func number(_ data: Data, _ at: Int) -> UInt32 {
        data.withUnsafeBytes { UInt32(bigEndian: $0.loadUnaligned(fromByteOffset: at, as: UInt32.self)) }
    }

    // Require a self-contained MPEG-4 audio file with media in this file.
    // Never resolve reference movies, external URLs, aliases or playlists.
    private static func selfContained(_ data: Data) throws {
        var references = 0
        var boxes = 0
        var hasMedia = false
        func scan(_ range: Range<Int>, _ depth: Int) throws {
            guard depth <= 6 else { throw Failure.badAudio }
            var pos = range.lowerBound
            while pos < range.upperBound {
                let available = range.upperBound - pos
                boxes += 1
                guard available >= 8, boxes <= 16_384 else { throw Failure.badAudio }
                let kind = number(data, pos + 4)
                var size = Int(number(data, pos))
                var header = 8
                if size == 0 { size = available }
                if size == 1 {
                    guard available >= 16, number(data, pos + 8) == 0 else { throw Failure.badAudio }
                    size = Int(number(data, pos + 12))
                    header = 16
                }
                guard size >= header, size <= available else { throw Failure.badAudio }
                let payload = (pos + header)..<(pos + size)
                switch kind {
                case 0x6d6f_6f76, 0x7472_616b, 0x6d64_6961, 0x6d69_6e66, 0x6469_6e66:  // moov, trak, mdia, minf, dinf
                    try scan(payload, depth + 1)
                case 0x6d64_6174:  // mdat
                    if depth == 0 && !payload.isEmpty { hasMedia = true }
                case 0x6472_6566:  // dref, a single local “url ” entry
                    let p = payload.lowerBound
                    guard payload.count == 20, number(data, p + 4) == 1, number(data, p + 8) == 12,
                        number(data, p + 12) == 0x7572_6c20, number(data, p + 16) == 1
                    else { throw Failure.badAudio }
                    references += 1
                case 0x726d_7261, 0x7073_7368: throw Failure.badAudio  // rmra, pssh
                default: break
                }
                pos += size
            }
        }
        try scan(0..<data.count, 0)
        guard references > 0, hasMedia else { throw Failure.badAudio }
    }

    // Skip an optional ID3v2 tag, then verify MPEG version, Layer III,
    // bitrate and sample-rate fields before asking a decoder to scan it.
    private static func mp3Frame(_ data: Data) -> Int? {
        var start = 0
        if data.prefix(3).elementsEqual("ID3".utf8) {
            for byte in data[6..<10] {
                guard byte < 128 else { return nil }
                start = start * 128 + Int(byte)
            }
            start += 10
            if data[3] == 4 && data[5] & 16 != 0 { start += 10 }
        }
        guard start <= data.count - 4 else { return nil }
        let h = number(data, start)
        guard h & 0xffe6_0000 == 0xffe2_0000, (h >> 19) & 3 != 1,
            (h >> 12) & 15 != 15, (h >> 10) & 3 != 3
        else { return nil }
        return start
    }

    // Some Core Audio versions honor the LAME delay in stereo MP3s but
    // report every packet in mono ones. Use the tag only when that exact
    // untrimmed count matches. Preserve intentional leading/trailing silence.
    private static func padding(_ data: Data, source: AudioStreamBasicDescription, frames: Int64)
        -> (first: Int64, last: Int64)
    {
        let none: (Int64, Int64) = (0, 0)
        guard source.mFormatID == kAudioFormatMPEGLayer3, let start = mp3Frame(data) else { return none }
        let header = number(data, start)
        let mono = (header >> 6) & 3 == 3
        let sideInfo = ((header >> 19) & 3) == 3 ? (mono ? 17 : 32) : (mono ? 9 : 17)
        let mark = start + 4 + sideInfo
        guard mark <= data.count - 12,
            [0x5869_6e67, 0x496e_666f].contains(number(data, mark))
        else { return none }  // Xing or Info
        let flags = number(data, mark + 4)
        guard flags & 1 != 0, flags < 16, source.mFramesPerPacket <= 1152,
            Int64(number(data, mark + 8)) * Int64(source.mFramesPerPacket) == frames
        else { return none }
        var tag = mark + 12
        if flags & 2 != 0 { tag += 4 }
        if flags & 4 != 0 { tag += 100 }
        if flags & 8 != 0 { tag += 4 }
        guard tag <= data.count - 25, [0x4c41_4d45, 0x4c61_7663].contains(number(data, tag)) else {
            return none
        }
        let word = number(data, tag + 21) >> 8
        let head = Int64(word >> 12)
        let tail = Int64(word & 4095)
        guard head > 0, head <= 1152, tail <= 2304, frames > head + tail else { return none }
        return (head, tail)
    }

    private static func decode(_ id: AudioFileID, expected: AudioFileTypeID, data: Data) throws -> Data {
        var kind: AudioFileTypeID = 0
        var bytes = UInt32(MemoryLayout.size(ofValue: kind))
        guard AudioFileGetProperty(id, kAudioFilePropertyFileFormat, &bytes, &kind) == noErr,
            kind == expected || (expected == kAudioFileM4AType && kind == kAudioFileMPEG4Type)
        else {
            throw Failure.badAudio
        }
        var source = AudioStreamBasicDescription()
        bytes = UInt32(MemoryLayout.size(ofValue: source))
        guard AudioFileGetProperty(id, kAudioFilePropertyDataFormat, &bytes, &source) == noErr,
            (1...8).contains(source.mChannelsPerFrame), source.mSampleRate.isFinite,
            (1_000...384_000).contains(source.mSampleRate),
            source.mBytesPerFrame <= 4096, source.mFramesPerPacket <= 1_048_576,
            source.mBytesPerPacket <= 4 * 1024 * 1024
        else { throw Failure.badAudio }
        if kind == kAudioFileMP3Type && source.mFormatID != kAudioFormatMPEGLayer3 {
            throw Failure.badAudio
        }
        var wrapper: ExtAudioFileRef?
        guard ExtAudioFileWrapAudioFileID(id, false, &wrapper) == noErr, let decoder = wrapper else {
            throw Failure.badAudio
        }
        defer { ExtAudioFileDispose(decoder) }
        var frames: Int64 = 0
        bytes = UInt32(MemoryLayout.size(ofValue: frames))
        guard
            ExtAudioFileGetProperty(decoder, kExtAudioFileProperty_FileLengthFrames, &bytes, &frames)
                == noErr,
            frames > 0
        else { throw Failure.badAudio }
        let trim = padding(data, source: source, frames: frames)
        let valid = frames - trim.first - trim.last
        guard Double(valid) <= source.mSampleRate * Double(seconds) else { throw Failure.length }

        let channels = source.mChannelsPerFrame
        guard
            let format = AVAudioFormat(
                commonFormat: .pcmFormatFloat32, sampleRate: Double(rate),
                channels: channels, interleaved: false),
            let buffer = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: 4096)
        else { throw Failure.badAudio }
        bytes = UInt32(MemoryLayout<AudioStreamBasicDescription>.size)
        guard
            ExtAudioFileSetProperty(
                decoder, kExtAudioFileProperty_ClientDataFormat, bytes, format.streamDescription) == noErr,
            let samples = buffer.floatChannelData
        else { throw Failure.badAudio }

        var output = [Int16]()
        let scale = Double(rate) / source.mSampleRate
        let extra = Int(ceil(Double(trim.first + trim.last) * scale))
        let limit = rate * seconds + extra
        while true {
            // Check an extra frame so inaccurate duration metadata can't
            // turn a longer recording into a silently truncated effect.
            var count = min(buffer.frameCapacity, UInt32(limit + 1 - output.count))
            buffer.frameLength = count
            guard ExtAudioFileRead(decoder, &count, buffer.mutableAudioBufferList) == noErr,
                count <= buffer.frameCapacity
            else { throw Failure.badAudio }
            if count == 0 { break }
            guard output.count + Int(count) <= limit else { throw Failure.length }
            for frame in 0..<Int(count) {
                var sum = 0.0
                for channel in 0..<Int(channels) { sum += Double(samples[channel][frame]) }
                guard sum.isFinite else { throw Failure.badAudio }
                let value = (sum * 32768 / Double(channels)).rounded()
                output.append(Int16(min(32767, max(-32768, value))))
            }
        }
        if extra > 0 {
            let first = Int((Double(trim.first) * scale).rounded())
            let count = Int((Double(valid) * scale).rounded())
            guard abs(Double(output.count) - Double(frames) * scale) <= 2, output.count >= first + count
            else {
                throw Failure.badAudio
            }
            output = Array(output[first..<(first + count)])
        }
        guard !output.isEmpty && output.count <= rate * seconds else { throw Failure.badAudio }
        // Two milliseconds of smooth edge taper. Preserve the user's gain.
        let fade = min(48, max(1, output.count / 4))
        for i in 0..<fade {
            let gain = 0.5 - 0.5 * cos(Double.pi * Double(i) / Double(fade))
            let last = output.count - 1 - i
            output[i] = Int16((Double(output[i]) * gain).rounded())
            output[last] = Int16((Double(output[last]) * gain).rounded())
        }
        return PetAudio.wav(output, rate: rate)
    }
}
