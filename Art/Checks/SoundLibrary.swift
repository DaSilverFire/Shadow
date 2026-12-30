// Standalone check, using only a unique temporary directory. The two input
// Swift files share a basename, so pass them as a single input.
// cat Sources/ShadowMac/SoundLibrary.swift Art/Checks/SoundLibrary.swift | swiftc -parse-as-library -o /tmp/check-sound-library -
// /tmp/check-sound-library
import Foundation
import Combine

@main
private struct SoundLibraryCheck {
    private static var count = 0
    private static let files = FileManager.default

    static func main() throws {
        let root = files.temporaryDirectory.appendingPathComponent("SoundCheck-" + UUID().uuidString,
                                                                    isDirectory: true)
        try files.createDirectory(at: root, withIntermediateDirectories: false,
                                  attributes: [.posixPermissions: 0o700])
        defer { try? files.removeItem(at: root) }
        try independence(root.appendingPathComponent("two scopes"))
        try waveformChecks(root.appendingPathComponent("validation"))
        try volumeChanges(root.appendingPathComponent("levels"))
        try damagedFiles(root)
        print("PASS SoundLibrary \(count) checks, temporary stores only")
    }

    private static func expect(_ value: @autoclosure () -> Bool, line: Int = #line) {
        count += 1
        if !value() { fatalError("SoundLibrary check failed on line \(line)") }
    }

    private static func reject(_ action: () throws -> Void, line: Int = #line) {
        do { try action(); expect(false, line: line) }
        catch { count += 1 }
    }

    private static func wave(samples: Int = 120, byte: UInt8 = 0) -> Data {
        var wav = Data()
        func text(_ value: String) { wav.append(contentsOf: value.utf8) }
        func add(_ word: Int, _ length: Int = 4) {
            for i in 0..<length { wav.append(UInt8(truncatingIfNeeded: word >> (8*i))) }
        }
        text("RIFF"); add(36 + samples*2); text("WAVEfmt "); add(16); add(1,2); add(1,2)
        add(24_000); add(48_000); add(2,2); add(16,2); text("data"); add(samples*2)
        wav.append(Data(repeating: byte, count: samples*2))
        return wav
    }

    private static func mode(_ url: URL) throws -> Int {
        let attributes = try files.attributesOfItem(atPath: url.path)
        return (attributes[.posixPermissions] as? NSNumber)?.intValue ?? -1
    }

    private static func independentFile(_ root: URL, _ value: SoundSetting) -> URL {
        guard let id = value.fileID, UUID(uuidString: id)?.uuidString == id else { fatalError("Missing UUID") }
        return root.appendingPathComponent(id + ".wav")
    }

    private static func independence(_ root: URL) throws {
        let lib = SoundLibrary(root: root)
        let cue = "../../call/🐾", pet = "pets/../Léa", other = "Léa"
        let initial = wave(), new = wave(byte: 73)
        expect(lib.revision == 0 && lib.entry(cue, pet: "") == nil)
        expect(lib.resolved(cue, pet: pet) == SoundSetting() && lib.audio(cue, pet: pet) == nil)
        try lib.flush()
        expect(!files.fileExists(atPath: root.path))
        try lib.setLevel(0.44, cue: cue, pet: "")
        try lib.replace(initial, name: "/private/path/Chirp.wav", cue: cue, pet: "")
        let common = lib.resolved(cue, pet: "")
        let original = independentFile(root, common)
        expect(common.name == "Chirp.wav" && common.level == 0.44)
        expect(lib.entry(cue, pet: pet) == nil && lib.resolved(cue, pet: pet) == common)
        expect(lib.audio(cue, pet: pet) == initial)
        let folderMode = try mode(root)
        let clipMode = try mode(original)
        let manifestMode = try mode(root.appendingPathComponent("Library.json"))
        expect(folderMode == 0o700 && clipMode == 0o600 && manifestMode == 0o600)
        try lib.setLevel(0.68, cue: cue, pet: pet)
        try lib.replace(new, name: "C:\\Audio\\New.wav", cue: cue, pet: "")
        let updated = lib.resolved(cue, pet: "")
        expect(updated.fileID != common.fileID && updated.name == "New.wav")
        expect(lib.resolved(cue, pet: pet).level == 0.68 && lib.audio(cue, pet: pet) == initial)
        expect(lib.audio(cue, pet: other) == new && lib.resolved(cue, pet: other).level == 0.44)
        expect(files.fileExists(atPath: original.path))
        let reread = SoundLibrary(root: root)
        expect(reread.resolved(cue, pet: pet) == lib.resolved(cue, pet: pet))
        expect(reread.audio(cue, pet: pet) == initial && reread.audio(cue, pet: other) == new)
        try lib.useOriginal(cue, pet: pet)
        expect(lib.resolved(cue, pet: pet) == SoundSetting(level: 0.68))
        expect(lib.audio(cue, pet: pet) == nil && !files.fileExists(atPath: original.path))
        try lib.restore(cue, pet: pet)
        expect(lib.entry(cue, pet: pet) == nil && lib.resolved(cue, pet: pet) == updated)
        try lib.replace(new, name: "Renamed", cue: cue, pet: pet)
        let local = lib.resolved(cue, pet: pet)
        expect(local.level == 0.44 && local.fileID != updated.fileID)
        try lib.replace(new, name: "Renamed twice", cue: cue, pet: pet)
        expect(lib.resolved(cue, pet: pet).fileID != local.fileID)
        expect(!files.fileExists(atPath: independentFile(root, local).path))
        try lib.useOriginal(cue, pet: "")
        expect(lib.resolved(cue, pet: "") == SoundSetting(level: 0.44))
        try lib.restore(cue, pet: "")
        expect(lib.resolved(cue, pet: other) == SoundSetting())
        expect(lib.audio(cue, pet: pet) == new)
        try lib.restore(cue, pet: pet)
        let left = try files.contentsOfDirectory(atPath: root.path)
        expect(left == ["Library.json"])
        try lib.setLevel(1, cue: cue, pet: pet)
        try lib.setLevel(0.25, cue: cue, pet: "")
        try lib.flush()
        expect(SoundLibrary(root: root).resolved(cue, pet: pet) == SoundSetting())
        let moved = root.deletingLastPathComponent().appendingPathComponent("renamed library")
        try lib.replace(new, name: "Moved", cue: cue, pet: pet)
        try files.moveItem(at: root, to: moved)
        expect(SoundLibrary(root: moved).audio(cue, pet: pet) == new)
    }

    private static func waveformChecks(_ root: URL) throws {
        let lib = SoundLibrary(root: root)
        func store(_ bytes: Data) throws { try lib.replace(bytes, name: "", cue: "bark", pet: "") }
        let data = wave()
        for i in 0..<44 {
            var broken = data
            broken[i] ^= 1
            reject { try store(broken) }
        }
        for bytes in [Data(), wave(samples: 0), wave(samples: 720_001), data.dropLast(), data + Data([1,2])] {
            reject { try store(bytes) }
        }
        reject { try lib.replace(data, name: "", cue: "", pet: "") }
        expect(!files.fileExists(atPath: root.path) && lib.revision == 0)
        try store((Data([1]) + wave(samples: 1)).dropFirst())
        expect(lib.audio("bark", pet: "") == wave(samples: 1))
        let maximum = wave(samples: 720_000, byte: 17)
        try store(maximum)
        let saved = lib.resolved("bark", pet: "")
        expect(saved.name == "Custom sound")
        reject { try store(Data([0])) }
        expect(lib.audio("bark", pet: "Fifi") == maximum)
        expect(lib.resolved("bark", pet: "") == saved)
        expect(lib.audio("pant", pet: "") == nil)
    }

    private static func volumeChanges(_ root: URL) throws {
        let lib = SoundLibrary(root: root)
        let index = root.appendingPathComponent("Library.json")
        reject { try lib.setLevel(.nan, cue: "c", pet: "p") }
        reject { try lib.setLevel(.infinity, cue: "c", pet: "p") }
        try lib.setLevel(-1, cue: "c", pet: "p")
        expect(lib.entry("c", pet: "p")?.level == 0)
        let first = try Data(contentsOf: index)
        var revisions = 0
        let token = lib.$revision.sink { _ in revisions += 1 }
        for n in 1...500 { try lib.setLevel(Double(n) / 1000, cue: "c", pet: "p") }
        expect(revisions == 501)
        token.cancel()
        expect(lib.resolved("c", pet: "p").level == 0.5)
        let during = try Data(contentsOf: index)
        expect(first == during)
        try lib.flush()
        expect(SoundLibrary(root: root).entry("c", pet: "p")?.level == 0.5)
        try lib.setLevel(2, cue: "c", pet: "p")
        expect(lib.entry("c", pet: "p")?.level == 1)
        try lib.setLevel(0.72, cue: "c", pet: "p")
        RunLoop.main.run(until: Date().addingTimeInterval(0.55))
        expect(SoundLibrary(root: root).entry("c", pet: "p")?.level == 0.72)
        expect(lib.saveError == nil)

        // A late disk failure keeps the final slider value for a retry.
        try lib.setLevel(0.56, cue: "c", pet: "p")
        try lib.setLevel(0.49, cue: "c", pet: "p")
        let backup = root.appendingPathComponent("previous")
        try files.moveItem(at: index, to: backup)
        try files.createDirectory(at: index, withIntermediateDirectories: false)
        reject { try lib.flush() }
        expect(lib.saveError != nil && lib.entry("c", pet: "p")?.level == 0.49)
        try files.removeItem(at: index)
        try files.moveItem(at: backup, to: index)
        try lib.flush()
        expect(lib.saveError == nil && SoundLibrary(root: root).entry("c", pet: "p")?.level == 0.49)

        var next: SoundLibrary? = SoundLibrary(root: root)
        try next?.setLevel(0.71, cue: "c", pet: "p")
        try next?.setLevel(0.70, cue: "c", pet: "p")
        next = nil
        expect(SoundLibrary(root: root).entry("c", pet: "p")?.level == 0.70)
    }

    private static func damagedFiles(_ parent: URL) throws {
        let root = parent.appendingPathComponent("damage")
        let lib = SoundLibrary(root: root)
        let index = root.appendingPathComponent("Library.json")
        let data = wave()
        try lib.replace(data, name: "p", cue: "c", pet: "")
        let entry = lib.resolved("c", pet: "")
        let original = independentFile(root, entry)
        let good = try Data(contentsOf: index)
        try files.removeItem(at: index)
        try files.createDirectory(at: index, withIntermediateDirectories: false)
        reject { try lib.replace(data, name: "new", cue: "c", pet: "") }
        expect(lib.entry("c", pet: "") == entry && lib.audio("c", pet: "") == data)
        let contents = try files.contentsOfDirectory(atPath: root.path)
        expect(contents.count == 2)
        try files.removeItem(at: index)
        try good.write(to: index)
        try Data([0,1]).write(to: original)
        expect(SoundLibrary(root: root).audio("c", pet: "") == nil)
        try files.removeItem(at: original)
        expect(SoundLibrary(root: root).audio("c", pet: "") == nil)
        let outside = parent.appendingPathComponent("separate.wav")
        try data.write(to: outside)
        try files.createSymbolicLink(at: original, withDestinationURL: outside)
        expect(lib.audio("c", pet: "") == nil)
        let alias = parent.appendingPathComponent("link", isDirectory: true)
        try files.createSymbolicLink(at: alias, withDestinationURL: root)
        reject { try SoundLibrary(root: alias).setLevel(0.2, cue: "c", pet: "") }
        let injected = String(decoding: good, as: UTF8.self).replacingOccurrences(of: entry.fileID!, with: "../separate")
        for bytes in [Data(injected.utf8), Data([1,2,3])] {
            try bytes.write(to: index)
            let damaged = SoundLibrary(root: root)
            expect(damaged.audio("c", pet: "") == nil && damaged.saveError != nil)
            reject { try damaged.restore("c", pet: "") }
            let after = try Data(contentsOf: index)
            expect(after == bytes)
        }
        let kept = try Data(contentsOf: outside)
        expect(kept == data)
    }
}
