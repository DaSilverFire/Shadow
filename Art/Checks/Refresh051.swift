import AppKit
import ShadowCore
@testable import ShadowMac

/// Usage: Refresh051 old/PetCatalog.json old.shadowpack new/Cats new.shadowpack scratch
/// Drive a separate library and preferences domain. Never contact the network or open a window.
@main @MainActor enum Refresh051 {
    static let affected = Set("Noodle Pearl Churro Taffy Smudge Mint Hazel Pecan Soot Briar Nibbles Sesame Boba Chips Crumble Fudge Wisp Toffee"
        .split(separator: " ").map(String.init))
    static func wait(_ downloads: PetDownloads) async throws {
        let limit = ProcessInfo.processInfo.systemUptime + 120
        while downloads.current != nil {
            precondition(ProcessInfo.processInfo.systemUptime < limit)
            try await Task.sleep(nanoseconds: 10_000_000)
        }
    }
    static func reject(_ body: () throws -> Void) {
        do { try body(); preconditionFailure("Invalid model accepted") } catch {}
    }
    static func main() async throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let paths = CommandLine.arguments.dropFirst().map { URL(fileURLWithPath: $0) }
        precondition(paths.count == 5)
        let fm = FileManager.default
        let suite = "local.shadow.refresh." + UUID().uuidString
        let scratch = paths[4].appendingPathComponent(suite, isDirectory: true)
        let root = scratch.appendingPathComponent("Picked", isDirectory: true)
        let prefsStore = UserDefaults(suiteName: suite)!
        try fm.createDirectory(at: root, withIntermediateDirectories: true)
        defer { prefsStore.removePersistentDomain(forName: suite); try? fm.removeItem(at: scratch) }
        let old = try JSONDecoder().decode(PetCatalog.self, from: Data(contentsOf: paths[0]))
        try old.validate()
        precondition(old.version == "0.5.0")
        let pack = try FileHandle(forReadingFrom: paths[1])
        defer { try? pack.close() }
        func bytes(_ item: PetCatalog.Entry) throws -> Data {
            try pack.seek(toOffset: UInt64(item.offset!))
            let blob = try pack.read(upToCount: item.length)!
            precondition(blob.count == item.length && PetSupply.checksum(blob) == item.sha256)
            return blob
        }
        func url(_ name: String) -> URL { root.appendingPathComponent(name + ".cat") }
        for item in old.pets where affected.contains(item.name) || item.name == "Ash" {
            try bytes(item).write(to: url(item.name))
        }
        let supply = PetSupply(bundled: paths[2], root: root)
        let catalog = supply.catalog!
        precondition(supply.updates() == affected && supply.file("Ash") != nil)
        let current = catalog.pets.filter { affected.contains($0.name) }
        precondition(current.count == 18)
        let noodle = current.first { $0.name == "Noodle" }!
        let initial = try Data(contentsOf: url(noodle.name))
        for entry in current {
            let file = supply.file(entry.name)!
            let h = supply.open(file, links: nil)!
            precondition(String(cString: sc_model_mesh(h).name) == entry.name)
            sc_model_close(h)
        }
        reject { try supply.install(initial, as: noodle) }
        reject { _ = try supply.extract(noodle, from: paths[1]) }
        var damaged = initial
        damaged[initial.count / 2] ^= 0x80
        try damaged.write(to: url(noodle.name))
        precondition(supply.open(url(noodle.name), links: nil) == nil)
        try initial.write(to: url(noodle.name))
        let hold = scratch.appendingPathComponent("unrelated")
        try fm.moveItem(at: url(noodle.name), to: hold)
        try fm.createSymbolicLink(at: url(noodle.name), withDestinationURL: hold)
        precondition(supply.open(url(noodle.name), links: nil) == nil)
        reject { try supply.install(supply.extract(noodle, from: paths[3]), as: noodle) }
        try fm.removeItem(at: url(noodle.name))
        try fm.moveItem(at: hold, to: url(noodle.name))
        print("All 18 existing files are usable. Prior pack, stale installs, corruption and links rejected.")

        let custom = "custom-" + UUID().uuidString
        var saved = PetProfile()
        saved.nickname = "Marmalade"
        saved.template = noodle.name
        saved.finish.coat = 0xF8CB55
        saved.created = Date(timeIntervalSince1970: 1_800_000_000)
        precondition(PetProfileArchive.save([custom:saved], to: prefsStore))
        prefsStore.set(custom, forKey: "cat")
        let prefs = Preferences(store: prefsStore, library: PetLibrary(scratch.appendingPathComponent("Drafts")), supply: supply)
        let shelf = prefs.downloads
        let active = prefs.profile
        precondition(prefs.cat == custom && prefs.base == noodle.name && active.nickname == saved.nickname)
        precondition(shelf.updates == affected && current.allSatisfy { shelf.available($0) })
        prefs.collectionOpen = true
        let empty = scratch.appendingPathComponent("invalid.shadowpack")
        try Data("SHDWLIB1".utf8).write(to: empty)
        let emptyStream = try FileHandle(forWritingTo: empty)
        try emptyStream.truncate(atOffset: UInt64(catalog.size))
        try emptyStream.close()
        try shelf.choosePack(empty)
        shelf.beginSelection()
        shelf.toggle(noodle)
        shelf.installSelected(prefs: prefs)
        try await wait(shelf)
        precondition(shelf.issue != nil && shelf.completed == 0 && shelf.selection == [noodle.name])
        precondition(shelf.installed.contains(noodle.name) && shelf.updates == affected)
        let untouched = try Data(contentsOf: url(noodle.name))
        precondition(untouched == initial && prefs.cat == custom)
        try shelf.choosePack(paths[3])
        shelf.installSelected(prefs: prefs)
        shelf.cancel()
        try await wait(shelf)
        precondition(shelf.updates == affected && shelf.selection == [noodle.name])
        var changes = 0
        prefs.onChange = { changes += 1 }
        shelf.installSelected(prefs: prefs)
        try await wait(shelf)
        precondition(shelf.issue == nil && shelf.completed == 1 && shelf.updates.count == 17)
        precondition(prefs.cat == custom && prefs.profile == active && prefs.collectionOpen)
        precondition(shelf.revision(for: noodle.name) == 1 && changes == 1)
        let replacement = try Data(contentsOf: url(noodle.name))
        precondition(PetSupply.checksum(replacement) == noodle.sha256 && replacement != initial)
        print("Damaged and cancelled updates retained the active custom design. Retry notified a single active replacement.")

        let removed = current.first { $0.name == "Wisp" }!
        shelf.remove(removed, prefs: prefs)
        precondition(!fm.fileExists(atPath: url(removed.name).path))
        precondition(!shelf.updates.contains(removed.name) && shelf.available(removed))
        shelf.beginSelection()
        shelf.toggleShown(current)
        precondition(shelf.selectedPets.count == 17)
        shelf.installSelected(prefs: prefs)
        try await wait(shelf)
        precondition(shelf.issue == nil && shelf.completed == 17 && shelf.updates.isEmpty)
        let reopened = PetSupply(bundled: paths[2], root: root)
        precondition(reopened.updates().isEmpty)
        for entry in current {
            let data = try Data(contentsOf: reopened.file(entry.name)!)
            precondition(PetSupply.checksum(data) == entry.sha256)
        }
        precondition(prefs.cat == custom && prefs.profile == active && changes == 1)
        print("Mixed install/update batch and cold reopen passed. Every new file matches the catalog.")
    }
}
