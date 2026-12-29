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
    private var earlier = Set<String>()
    // Only these bodies changed after 0.5.0. Their old packed hashes are
    // trusted solely for reading an existing local install. Pack extraction
    // and new writes must always match the current signed catalog.
    private static let installed050: [String: (length: Int, sha256: String)] = [
        "Boba": (3289243, "54369740aaaa0c40c76122a267f1f17cc7ed7cc23f0023499144fc87b2306899"),
        "Briar": (3398064, "4c8943d1fa3dd67067dea4e7be7b2d2f8d68034d4ed3f9171a85bab331990632"),
        "Chips": (3270198, "c70f918ed8f276b4c279554d2a2afc0ff9c329ed2ba09a8dd01ae4122a0f702d"),
        "Churro": (3330234, "7586494fdfe48f284c977a79e5b3c46f12068fce90ac49fd05350c1a3cefb947"),
        "Crumble": (3270938, "cd9e4d16f9b97f288a963d38abf0f4c01cc25e40f1790c10f832dfd0b83d67e3"),
        "Fudge": (3318435, "8a4631ce3b3eb9da2fc370287a14b582f63545321a478805bbe92feee090c2cc"),
        "Hazel": (3393603, "5e5498ab6365252ca514084bc7bf5e1593247d2df7e051434e4ca5374577156a"),
        "Mint": (3346795, "3c78b4a16749d885f20c70921c92638fbfe7b9a1a32fe2c4422bc62bae6ff371"),
        "Nibbles": (3280581, "d23e753f0f763ff4e5fdf54a2f8d7b86ceea64b43d7ad6d89bde39049cae243e"),
        "Noodle": (3336582, "7de73480c3629a96c01501d988e99d43a58aa6c8cd0560a748ef0bfa0e7eb02d"),
        "Pearl": (3308316, "f28aaea6548376fb8b160ecf9799b41fab7631b2d05ae9af69b5898c65bd98aa"),
        "Pecan": (3404726, "08388171fc744a3603e84e028bb670ae3f6fcacea08c58d2a46b237bccb06022"),
        "Sesame": (3280873, "cf50ca15521e9a340821e91352187942e18b4f18568b73c6e471756a308a667f"),
        "Smudge": (3357106, "03c02ca3acc3840e1ad1f6aedde11b5ea6bae567b01d28a75b84b40c30ad8d8d"),
        "Soot": (3398474, "a730af30450d7d763fbdcc8f8911f25a3f0e593b2cb9b4eb323754562aa298fa"),
        "Taffy": (3319583, "f728fd2d3ba52a51d3a866094f58fd1e33cb7535db83f782a5c1fc8b0107a99d"),
        "Toffee": (3312556, "590956cfbdfd4a87ebd7349bbebdb1379ce04267e8fb7c201a3df1d48fffdfa6"),
        "Wisp": (3284765, "809fab8dd722343875447b5d2e55decdb5d92a621b2e8f56b072b145fb960b28"),
    ]
    func updates() -> Set<String> {
        lock.lock()
        defer { lock.unlock() }
        return earlier
    }
    func installedLength(_ item: Entry) -> Int {
        lock.lock()
        defer { lock.unlock() }
        if earlier.contains(item.name), let prior = Self.installed050[item.name] { return prior.length }
        return item.length
    }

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
                if let local = try? verifiedBytes(item, at: url) {
                    optional[item.name] = url
                    if local.earlier { earlier.insert(item.name) }
                }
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
    private func regular(_ url: URL, size: Int, or prior: Int? = nil) throws {
        let info = try url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey])
        guard info.isRegularFile == true, info.isSymbolicLink != true, let length = info.fileSize,
              length == size || length == prior
        else { throw SupplyError.wrongPack }
    }
    private func verifiedBytes(_ item: Entry, at url: URL) throws -> (data: Data, earlier: Bool) {
        let prior = Self.installed050[item.name]
        guard url.standardizedFileURL == destination(item),
              (try root.resourceValues(forKeys: [.isSymbolicLinkKey])).isSymbolicLink != true
        else { throw SupplyError.protectedFile }
        try regular(url, size: item.length, or: prior?.length)
        let f = try FileHandle(forReadingFrom: url)
        defer { try? f.close() }
        let limit = max(item.length, prior?.length ?? 0)
        let data = try f.read(upToCount: limit + 1) ?? Data()
        guard data.starts(with: "SHDWPACK".utf8) else { throw SupplyError.damaged }
        let digest = Self.checksum(data)
        if data.count == item.length && digest == item.sha256 { return (data, false) }
        guard let prior, data.count == prior.length, digest == prior.sha256
        else { throw SupplyError.damaged }
        return (data, true)
    }
    /// Pass the exact verified buffer to the decoder instead of reopening
    /// the path. The packed-format reader owns its decompressed result.
    func open(_ url: URL, links: Int32?) -> OpaquePointer? {
        if url.deletingLastPathComponent().standardizedFileURL != root {
            return links.map { sc_model_actor(url.path, $0) } ?? sc_model_open(url.path)
        }
        guard let item = entries.first(where: { $0.name == CatModel.name(url) && !$0.included }),
            let local = try? verifiedBytes(item, at: url)
        else { return nil }
        return local.data.withUnsafeBytes { raw in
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
        try Task.checkCancellation()
        try data.write(to: url, options: .atomic)
        earlier.remove(item.name)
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
        _ = try verifiedBytes(item, at: url)
        try FileManager.default.removeItem(at: url)
        earlier.remove(item.name)
        optional.removeValue(forKey: item.name)
        rebuild()
    }
}
