import AppKit
import CryptoKit
import ShadowCore

/// A release contains a small immutable index, portraits, movement data
/// and a starter collection. External packs contain only independent slices
/// of the existing .cat format. No paths or URLs are read from a download.
struct PetCatalog: Codable {
    struct Entry: Codable, Identifiable, Equatable {
        let name: String
        let species: Int
        let included: Bool
        let length: Int
        let sha256: String
        let offset: Int?
        var id: String { name }
        var family: PetSpecies { CatModel.family(named: name) }
        var breed: String { CatModel.breeds[name] ?? (name == "Shadow" ? "Black cat" : family.title) }
        var sizeText: String { ByteCountFormatter.string(fromByteCount: Int64(length), countStyle: .file) }
    }
    let format: Int
    let version, filename: String
    let pets: [Entry]
    let size: Int
    var url: URL {
        URL(string: "https://github.com/DaSilverFire/Shadow/releases/download/v\(version)/\(filename)")!
    }
    func validate() throws {
        guard format == 1, (1...512).contains(pets.count), (8...1_500_000_000).contains(size),
            version.range(of: #"^\d{1,5}(\.\d{1,5}){1,3}$"#, options: .regularExpression) != nil,
            filename == "Shadow-Pets-\(version).shadowpack"
        else { throw SupplyError.index }
        var cursor = 8
        var seen = Set<String>()
        for pet in pets {
            guard pet.name.range(of: #"^[A-Za-z][A-Za-z0-9]{0,30}$"#, options: .regularExpression) != nil,
                seen.insert(pet.name.lowercased()).inserted, (128...32 * 1024 * 1024).contains(pet.length),
                pet.sha256.count == 64, pet.sha256.allSatisfy({ $0.isHexDigit }),
                PetSpecies.allCases.indices.contains(pet.species),
                PetSpecies.allCases[pet.species] == pet.family
            else { throw SupplyError.index }
            if pet.included {
                guard pet.offset == nil else { throw SupplyError.index }
            } else {
                guard pet.offset == cursor, cursor <= size - pet.length else { throw SupplyError.index }
                cursor += pet.length
            }
        }
        guard cursor == size else { throw SupplyError.index }
    }
}

enum SupplyError: LocalizedError {
    case index, wrongPack, damaged, offline, protectedFile, notInLibrary
    var errorDescription: String? {
        switch self {
        case .index: return "Shadow’s pet list is missing or damaged. Try the original app."
        case .wrongPack: return "That pack is for another version. Choose the matching Shadow pets pack."
        case .damaged: return "This pet didn’t pass verification. The previous copy is safe. Try again."
        case .offline: return "The download isn’t available. Try again or choose a local .shadowpack file."
        case .protectedFile: return "This item is in use or the folder is unavailable."
        case .notInLibrary: return "This pet is missing. Get it in Pets to open your design."
        }
    }
}

/// Only known models can enter the live file list. The only writes happen
/// after explicit selection. A damaged optional file never shadows a starter.
final class PetSupply: @unchecked Sendable {
    typealias Entry = PetCatalog.Entry
    static let shared = PetSupply()
    private static let magic = Data("SHDWLIB1".utf8)
    let catalog: PetCatalog?
    let entries: [Entry]
    let root, bundled: URL
    private let adjacent: URL?
    private let builtIn: [String: URL]
    private let lock = NSLock()
    private var optional: [String: URL] = [:]
    private var ordered: [URL] = []

    private convenience init() {
        let bundle = Bundle.main
        let folder = (bundle.resourceURL ?? bundle.bundleURL).appendingPathComponent(
            "Cats", isDirectory: true)
        let support =
            FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
            ?? FileManager.default.homeDirectoryForCurrentUser
        let appID = bundle.bundleIdentifier ?? "shadow.test"
        let name = appID == "local.shadowcat.companion" ? "Shadow" : appID
        self.init(
            bundled: folder,
            root: support.appendingPathComponent(name, isDirectory: true)
                .appendingPathComponent("Companions", isDirectory: true),
            sibling: bundle.bundleURL.deletingLastPathComponent())
    }

    init(bundled: URL, root: URL, sibling: URL? = nil) {
        self.root = root.standardizedFileURL
        self.bundled = bundled.standardizedFileURL
        var originals = [String: URL]()
        let contents =
            (try? FileManager.default.contentsOfDirectory(
                at: bundled.resolvingSymlinksInPath(),
                includingPropertiesForKeys: nil, options: .skipsHiddenFiles)) ?? []
        for file in contents where file.pathExtension == "cat" {
            originals[CatModel.name(file)] = file
        }
        builtIn = originals
        let index = bundled.appendingPathComponent("PetCatalog.json")
        let loaded = (try? Data(contentsOf: index)).flatMap {
            try? JSONDecoder().decode(PetCatalog.self, from: $0)
        }
        if let loaded, (try? loaded.validate()) != nil,
            Set(loaded.pets.filter(\.included).map(\.name)) == Set(originals.keys)
        {
            catalog = loaded
            entries = loaded.pets
            adjacent = sibling?.appendingPathComponent(loaded.filename)
        } else {
            // Development builds and old full installs have no optional content.
            catalog = nil
            adjacent = nil
            entries = originals.keys.sorted().map { name in
                Entry(
                    name: name,
                    species: PetSpecies.allCases.firstIndex(of: CatModel.family(named: name)) ?? 0,
                    included: true, length: 0, sha256: "", offset: nil)
            }
        }
        if catalog != nil {
            for item in entries where !item.included {
                let url = destination(item)
                if (try? verifiedBytes(item, at: url)) != nil { optional[item.name] = url }
            }
        }
        rebuild()
    }
    private func destination(_ item: Entry) -> URL {
        root.appendingPathComponent(item.name + ".cat")
    }
    private let portraits = NSCache<NSString, NSImage>()
    func face(_ name: String) -> NSImage? {
        if let image = portraits.object(forKey: name as NSString) { return image }
        guard entries.contains(where: { $0.name == name }) else { return nil }
        guard let image = NSImage(contentsOf: bundled.appendingPathComponent(name + ".png")) else {
            return nil
        }
        portraits.setObject(image, forKey: name as NSString)
        return image
    }
    func movement(_ family: PetSpecies) -> URL? {
        let id = family.favorite
        if let file = file(id) { return file }
        let candidate = bundled.appendingPathComponent(id + ".actor")
        return FileManager.default.fileExists(atPath: candidate.path) ? candidate : nil
    }
    func file(_ name: String) -> URL? {
        lock.lock()
        defer { lock.unlock() }
        return builtIn[name] ?? optional[name]
    }
    func files() -> [URL] {
        lock.lock()
        defer { lock.unlock() }
        return ordered
    }
    private func rebuild() {
        ordered = Array(builtIn.values) + Array(optional.values)
        ordered.sort {
            let (x, y) = (CatModel.name($0), CatModel.name($1))
            return x == "Shadow" ? y != "Shadow" : y != "Shadow" && x < y
        }
    }
    static func checksum(_ data: Data) -> String {
        SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
    }
    private func check(_ data: Data, item: Entry) throws {
        guard data.count == item.length, data.starts(with: "SHDWPACK".utf8),
            Self.checksum(data) == item.sha256
        else { throw SupplyError.damaged }
    }
    private func regular(_ url: URL, size: Int) throws {
        let info = try url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey])
        guard info.isRegularFile == true, info.isSymbolicLink != true, info.fileSize == size
        else { throw SupplyError.wrongPack }
    }
    private func verifiedBytes(_ item: Entry, at url: URL) throws -> Data {
        try regular(url, size: item.length)
        let f = try FileHandle(forReadingFrom: url)
        defer { try? f.close() }
        let data = try f.read(upToCount: item.length + 1) ?? Data()
        try check(data, item: item)
        return data
    }
    /// Pass the exact verified buffer to the decoder instead of reopening
    /// the path. The packed-format reader owns its decompressed result.
    func open(_ url: URL, links: Int32?) -> OpaquePointer? {
        if url.deletingLastPathComponent().standardizedFileURL != root {
            return links.map { sc_model_actor(url.path, $0) } ?? sc_model_open(url.path)
        }
        guard let item = entries.first(where: { $0.name == CatModel.name(url) && !$0.included }),
            let data = try? verifiedBytes(item, at: url)
        else { return nil }
        return data.withUnsafeBytes { raw in
            sc_model_load_actor(raw.baseAddress, UInt64(raw.count), links ?? -1)
        }
    }

    func matchesPack(_ file: URL) throws {
        guard let catalog, file.isFileURL else { throw SupplyError.wrongPack }
        try regular(file, size: catalog.size)
        let f = try FileHandle(forReadingFrom: file)
        defer { try? f.close() }
        guard try f.read(upToCount: Self.magic.count) == Self.magic else { throw SupplyError.wrongPack }
    }
    func localPack(_ chosen: URL?) -> URL? {
        if let chosen { return chosen }
        guard let adjacent, (try? matchesPack(adjacent)) != nil else { return nil }
        return adjacent
    }

    func extract(_ item: Entry, from file: URL) throws -> Data {
        guard let offset = item.offset, entries.contains(item) else { throw SupplyError.index }
        let scoped = file.startAccessingSecurityScopedResource()
        defer { if scoped { file.stopAccessingSecurityScopedResource() } }
        try matchesPack(file)
        let stream = try FileHandle(forReadingFrom: file)
        defer { try? stream.close() }
        try stream.seek(toOffset: UInt64(offset))
        guard let data = try stream.read(upToCount: item.length) else { throw SupplyError.wrongPack }
        try check(data, item: item)
        return data
    }

    func install(_ data: Data, as item: Entry) throws {
        guard !item.included, entries.contains(item) else { throw SupplyError.index }
        try check(data, item: item)
        try data.withUnsafeBytes { raw in
            guard let model = sc_model_load(raw.baseAddress, UInt64(data.count)) else {
                throw SupplyError.damaged
            }
            defer { sc_model_close(model) }
            guard String(cString: sc_model_mesh(model).name) == item.name,
                PetSpecies(sc_model_species(model)) == item.family
            else { throw SupplyError.damaged }
        }
        try Task.checkCancellation()
        let url = destination(item)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        guard (try root.resourceValues(forKeys: [.isSymbolicLinkKey])).isSymbolicLink != true,
            (try? url.resourceValues(forKeys: [.isSymbolicLinkKey]))?.isSymbolicLink != true
        else { throw SupplyError.protectedFile }
        lock.lock()
        defer { lock.unlock() }
        try data.write(to: url, options: .atomic)
        optional[item.name] = url
        rebuild()
    }
    func remove(_ item: Entry) throws {
        guard !item.included, entries.contains(item),
            (try root.resourceValues(forKeys: [.isSymbolicLinkKey])).isSymbolicLink != true
        else { throw SupplyError.protectedFile }
        lock.lock()
        defer { lock.unlock() }
        guard let url = optional[item.name], url == destination(item) else { return }
        try regular(url, size: item.length)
        try FileManager.default.removeItem(at: url)
        optional.removeValue(forKey: item.name)
        rebuild()
    }
}
