import Foundation
import Combine

struct SoundSetting: Equatable, Codable {
    var level: Double = 1
    var name: String?
    var fileID: String?
}

/// Main-thread store. Empty pet is the common setting. An override is a snapshot
/// of both fields, so changing the common clip never changes an edited pet.
final class SoundLibrary: ObservableObject {
    static let shared: SoundLibrary = {
        let id = Bundle.main.bundleIdentifier ?? ""
        let folder = id.isEmpty || id == "." || id == ".." || id.contains("/") || id.contains("\0")
            ? "local.shadowcat.sounds" : id
        return SoundLibrary(root: URL.applicationSupportDirectory
            .appendingPathComponent(folder, isDirectory: true)
            .appendingPathComponent("Sound Library", isDirectory: true))
    }()

    @Published private(set) var revision = 0
    private(set) var saveError: Error?

    private struct Manifest: Codable {
        let version: Int
        var settings: [String: [String: SoundSetting]]
    }

    private enum Problem: LocalizedError {
        case invalid, format, unreadable, save
        var errorDescription: String? {
            switch self {
            case .invalid: return "Choose a sound and a valid volume."
            case .format: return "Choose up to 30 seconds of mono 24 kHz, 16-bit PCM audio."
            case .unreadable: return "Shadow couldn’t read the sound library. Your files are unchanged."
            case .save: return "Shadow couldn’t save the sound library."
            }
        }
    }

    private let root: URL
    private var manifest = Manifest(version: 1, settings: [:])
    private var index: URL { root.appendingPathComponent("Library.json") }
    private var unreadable = false
    private let files = FileManager.default
    private static let waveLimit = 44 + 30 * 24_000 * 2
    private static let manifestLimit = 4 * 1024 * 1024
    private let quietTime = 0.20
    private var lastEdit = -Double.infinity
    private var pending: DispatchWorkItem?
    private var dirty = false

    /// The explicit directory is also the boundary for every local file.
    /// Merely reading or opening preferences never creates it.
    init(root: URL) {
        self.root = root
        do {
            guard root.isFileURL else { throw Problem.unreadable }
            guard let folder = try attributes(root) else { return }
            guard folder[.type] as? FileAttributeType == .typeDirectory else { throw Problem.unreadable }
            guard try attributes(index) != nil else { return }
            let data = try read(index, limit: Self.manifestLimit)
            let loaded = try JSONDecoder().decode(Manifest.self, from: data)
            guard loaded.version == 1 else { throw Problem.unreadable }
            for group in loaded.settings.values {
                for (cue, value) in group {
                    guard !cue.isEmpty, (0...1).contains(value.level),
                          (value.fileID == nil) == (value.name == nil) else { throw Problem.unreadable }
                    if let id = value.fileID, UUID(uuidString: id)?.uuidString != id {
                        throw Problem.unreadable
                    }
                }
            }
            manifest = loaded
        } catch {
            // A future format or damaged index must never be overwritten by a
            // new empty library. Built-in audio remains available.
            unreadable = true
            saveError = Problem.unreadable
        }
    }

    deinit {
        pending?.cancel()
        try? flush()
    }

    func entry(_ cue: String, pet: String) -> SoundSetting? {
        manifest.settings[pet]?[cue]
    }

    func resolved(_ cue: String, pet: String) -> SoundSetting {
        entry(cue, pet: pet) ?? entry(cue, pet: "") ?? SoundSetting()
    }

    func audio(_ cue: String, pet: String) -> Data? {
        guard let id = resolved(cue, pet: pet).fileID,
              let data = try? read(clip(id), limit: Self.waveLimit),
              Self.isWave(data) else { return nil }
        return data
    }

    func setLevel(_ gain: Double, cue: String, pet: String) throws {
        guard gain.isFinite else { throw Problem.invalid }
        var value = resolved(cue, pet: pet)
        value.level = min(1, max(0, gain))
        let now = ProcessInfo.processInfo.systemUptime
        // Commit a single click immediately. A drag updates readers immediately
        // too, but its trailing value is written once after the slider settles.
        let delay = now - lastEdit < quietTime && saveError == nil
        try change(value, cue: cue, pet: pet, delay: delay)
        lastEdit = now
    }

    func replace(_ wav: Data, name: String, cue: String, pet: String) throws {
        guard Self.isWave(wav) else { throw Problem.format }
        try check(cue)
        try prepareFolder()
        let id = UUID().uuidString
        let target = clip(id)
        let leaf = name.split(whereSeparator: { $0 == "/" || $0 == "\\" }).last.map(String.init) ?? ""
        let label = leaf.components(separatedBy: .controlCharacters)
            .joined(separator: " ").trimmingCharacters(in: .whitespacesAndNewlines)
        var value = resolved(cue, pet: pet)
        value.name = label.isEmpty ? "Custom sound" : String(label.prefix(160))
        value.fileID = id
        try write(wav, to: target)
        do {
            try change(value, cue: cue, pet: pet)
        } catch {
            _ = unlink(target.path)
            throw error
        }
    }

    func restore(_ cue: String, pet: String) throws {
        try change(nil, cue: cue, pet: pet)
    }

    func useOriginal(_ cue: String, pet: String) throws {
        let value = SoundSetting(level: resolved(cue, pet: pet).level)
        try change(value, cue: cue, pet: pet)
    }

    /// Flush when terminating so the last slider movement reaches disk.
    func flush() throws {
        guard dirty else { return }
        do {
            try save()
            saveError = nil
        } catch {
            saveError = error
            throw error
        }
    }

    private func check(_ cue: String) throws {
        guard !unreadable else { throw Problem.unreadable }
        guard !cue.isEmpty else { throw Problem.invalid }
    }

    private func assign(_ value: SoundSetting?, cue: String, pet: String) {
        manifest.settings[pet, default: [:]][cue] = value
        if manifest.settings[pet]?.isEmpty == true { manifest.settings[pet] = nil }
    }

    private func change(_ value: SoundSetting?, cue: String, pet: String, delay: Bool = false) throws {
        try check(cue)
        let old = entry(cue, pet: pet)
        let next = pet.isEmpty && value == SoundSetting() ? nil : value
        guard old != next else {
            if !delay { try flush() }
            return
        }
        assign(next, cue: cue, pet: pet)
        if delay {
            dirty = true
            scheduleSave()
        } else {
            do {
                try save()
                saveError = nil
            } catch {
                assign(old, cue: cue, pet: pet)
                throw error
            }
            // A pet's independent gain may still reference the previous shared
            // clip. Delete only after the replacement index is committed.
            if let id = old?.fileID, id != next?.fileID,
               !manifest.settings.values.contains(where: { $0.values.contains { $0.fileID == id } }) {
                _ = unlink(clip(id).path)
            }
        }
        revision &+= 1
    }

    private func scheduleSave() {
        guard pending == nil else { return }
        let task = DispatchWorkItem { [weak self] in
            guard let self else { return }
            self.pending = nil
            if ProcessInfo.processInfo.systemUptime - self.lastEdit < self.quietTime {
                self.scheduleSave()
            } else {
                try? self.flush()
            }
        }
        pending = task
        DispatchQueue.main.asyncAfter(deadline: .now() + quietTime, execute: task)
    }

    private func save() throws {
        try prepareFolder()
        let data = try JSONEncoder().encode(manifest)
        guard data.count <= Self.manifestLimit else { throw Problem.save }
        if let current = try attributes(index), current[.type] as? FileAttributeType != .typeRegular {
            throw Problem.save
        }
        try write(data, to: index)
        dirty = false
        pending?.cancel()
        pending = nil
    }

    private func attributes(_ url: URL) throws -> [FileAttributeKey: Any]? {
        do { return try files.attributesOfItem(atPath: url.path) }
        catch let error as CocoaError where error.code == .fileReadNoSuchFile || error.code == .fileNoSuchFile {
            return nil
        }
    }

    private func prepareFolder() throws {
        if try attributes(root) == nil {
            try files.createDirectory(at: root, withIntermediateDirectories: true,
                                      attributes: [.posixPermissions: 0o700])
        }
        guard try attributes(root)?[.type] as? FileAttributeType == .typeDirectory else {
            throw Problem.unreadable
        }
        try files.setAttributes([.posixPermissions: 0o700], ofItemAtPath: root.path)
    }

    // No pet, cue or user-provided filename ever participates in a path.
    private func clip(_ id: String) -> URL { root.appendingPathComponent(id + ".wav") }

    private func read(_ url: URL, limit: Int) throws -> Data {
        guard try attributes(root)?[.type] as? FileAttributeType == .typeDirectory,
              let meta = try attributes(url), meta[.type] as? FileAttributeType == .typeRegular,
              let length = meta[.size] as? NSNumber, length.intValue <= limit else {
            throw Problem.unreadable
        }
        let file = try FileHandle(forReadingFrom: url)
        defer { try? file.close() }
        guard let data = try file.read(upToCount: length.intValue + 1), data.count == length.intValue else {
            throw Problem.unreadable
        }
        return data
    }

    // Create the private file beside its final name, then commit in one rename.
    // A failed save leaves the previous index and its audio intact.
    private func write(_ data: Data, to url: URL) throws {
        let tmp = root.appendingPathComponent(".\(UUID().uuidString).tmp")
        try data.write(to: tmp, options: .withoutOverwriting)
        do {
            try files.setAttributes([.posixPermissions: 0o600], ofItemAtPath: tmp.path)
            guard rename(tmp.path, url.path) == 0 else { throw Problem.save }
        } catch {
            _ = unlink(tmp.path)
            throw error
        }
    }

    // The decoder supplies canonical little-endian PCM. Extra chunks, partial
    // samples and mismatched lengths fail before any new file is written.
    private static func isWave(_ wav: Data) -> Bool {
        guard (46...waveLimit).contains(wav.count), wav.count.isMultiple(of: 2) else { return false }
        return wav.withUnsafeBytes { (p: UnsafeRawBufferPointer) -> Bool in
            func u16(_ i: Int) -> Int { Int(p[i]) | Int(p[i+1]) << 8 }
            func u32(_ i: Int) -> Int { u16(i) | u16(i+2) << 16 }
            return u32(0) == 0x46464952 && u32(4) == wav.count - 8 && u32(8) == 0x45564157 &&
                u32(12) == 0x20746d66 && u32(16) == 16 && u16(20) == 1 && u16(22) == 1 &&
                u32(24) == 24_000 && u32(28) == 48_000 && u16(32) == 2 && u16(34) == 16 &&
                u32(36) == 0x61746164 && u32(40) == wav.count - 44
        }
    }
}
