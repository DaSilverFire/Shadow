import AppKit
import Foundation
import ShadowCore

@testable import ShadowMac

/// Separate bundle and application-support fixture. Keeps actual startup
/// state, network preferences and the installed copies out of the test.
@main @MainActor enum Library043 {
    static func mustFail(_ block: () throws -> Void) {
        do {
            try block()
            preconditionFailure("Should have failed")
        } catch {}
    }
    // A fresh process cannot see the parent's loaded model cache. Use the
    // verified optional-file reader again, without the pack or live defaults.
    static func reopen(assets: URL, installed: URL) {
        let cold = PetSupply(bundled: assets, root: installed)
        guard let catalog = cold.catalog else { preconditionFailure("missing catalog on reopen") }
        let expected = ["0.7.0", "0.7.1"].contains(catalog.version) ? 118 : 109
        precondition(catalog.pets.count == expected && cold.files().count == expected)
        precondition(cold.updates().isEmpty)
        for entry in catalog.pets {
            guard let file = cold.file(entry.name), let model = cold.open(file, links: nil)
            else { preconditionFailure("unreadable after reopen: " + entry.name) }
            defer { sc_model_close(model) }
            let mesh = sc_model_mesh(model)
            precondition(String(cString: mesh.name) == entry.name && mesh.boneCount == 48)
            precondition(PetSpecies(sc_model_species(model)) == entry.family)
            precondition(cold.face(entry.name) != nil)
        }
        print("Fresh process reopened all \(expected) bodies and portraits without a pack.")
    }

    static func main() async throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        setbuf(stdout, nil)
        if args.count == 4 && args[1] == "--reopen" {
            reopen(assets: URL(fileURLWithPath: args[2], isDirectory: true),
                   installed: URL(fileURLWithPath: args[3], isDirectory: true))
            return
        }
        let assets = URL(fileURLWithPath: args[1])
        let pack = URL(fileURLWithPath: args[2])
        let temp = URL(fileURLWithPath: args[3], isDirectory: true).appendingPathComponent(
            UUID().uuidString)
        let data = temp.appendingPathComponent("Installed", isDirectory: true)
        // Foundation can standardize /private/tmp to /tmp only once the
        // directory exists. Give the install and reopen paths one spelling.
        try FileManager.default.createDirectory(at: data, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: temp) }
        let supply = PetSupply(bundled: assets, root: data)
        guard let catalog = supply.catalog else { preconditionFailure("missing signed index") }
        let expected = ["0.7.0", "0.7.1"].contains(catalog.version) ? 118 : 109
        precondition(catalog.pets.count == expected && supply.files().count == 12)
        precondition(catalog.filename == pack.lastPathComponent)
        precondition(catalog.pets.filter(\.included).count == 12)
        precondition(supply.files().filter { CatModel.family(named: CatModel.name($0)) == .cat }.count == 6)
        precondition(supply.files().filter { CatModel.family(named: CatModel.name($0)) == .dog }.count == 6)
        precondition(supply.entries.filter { !$0.included }.count == expected - 12)
        try supply.matchesPack(pack)
        let bad = temp.appendingPathComponent("bad.shadowpack")
        try Data("NO".utf8).write(to: bad)
        mustFail { try supply.matchesPack(bad) }
        let link = temp.appendingPathComponent("link.shadowpack")
        try FileManager.default.createSymbolicLink(at: link, withDestinationURL: pack)
        mustFail { try supply.matchesPack(link) }
        for f in PetSpecies.allCases {
            let url = supply.movement(f)!
            let actor = CatModel(url: url, followingTail: 6)!
            precondition(actor.family == f && sc_tail_joints(actor.handle) == 6)
            for clip in Clip.allCases {
                let m = sc_model_clip(actor.handle, clip.rawValue)
                precondition(m.frames > 1 && m.seconds > 0)
                var portrait = SCPortrait()
                sc_model_portrait(actor.handle, clip.rawValue, 0.41, 0.6, 88, &portrait)
                precondition(portrait.head.x.isFinite && portrait.head.y.isFinite)
            }
        }
        print("Verified 14 movement profiles × 59 slots without installing an optional model.")
        let first = catalog.pets.first { !$0.included }!
        let from = try supply.extract(first, from: pack)
        var flipped = from
        flipped[flipped.count / 2] ^= 0x80
        mustFail { try supply.install(flipped, as: first) }
        mustFail { try supply.install(from, as: catalog.pets.first { $0.included }!) }
        mustFail { try supply.remove(catalog.pets.first { $0.included }!) }
        let other = catalog.pets.first { !$0.included && $0.name != first.name }!
        mustFail { try supply.install(from, as: other) }
        try supply.install(from, as: first)
        let url = supply.file(first.name)!
        precondition(
            supply.open(url, links: 4).map { m in
                defer { sc_model_close(m) }
                return sc_tail_joints(m) == 4 && PetSpecies(sc_model_species(m)) == first.family
            } == true)
        mustFail { try supply.install(flipped, as: first) }
        let safe = try Data(contentsOf: url)
        precondition(safe == from)
        try flipped.write(to: url)
        precondition(supply.open(url, links: nil) == nil)
        precondition(PetSupply(bundled: assets, root: data).file(first.name) == nil)
        try FileManager.default.removeItem(at: url)
        try FileManager.default.createSymbolicLink(at: url, withDestinationURL: bad)
        mustFail { try supply.install(from, as: first) }
        try FileManager.default.removeItem(at: url)
        try supply.install(from, as: first)
        let suite = "shadow.043.\(UUID().uuidString)"
        let defaults = UserDefaults(suiteName: suite)!
        defer { defaults.removePersistentDomain(forName: suite) }
        let prefs = Preferences(
            store: defaults, library: PetLibrary(temp.appendingPathComponent("users")), supply: supply)
        prefs.cat = first.name
        prefs.downloads.remove(first, prefs: prefs)
        precondition(supply.file(first.name) != nil)
        prefs.cat = "Shadow"
        prefs.favoritePets.insert(first.name)
        prefs.downloads.remove(first, prefs: prefs)
        precondition(supply.file(first.name) != nil)
        prefs.favoritePets.remove(first.name)
        prefs.downloads.remove(first, prefs: prefs)
        precondition(supply.files().count == 12)
        print(
            "Verified checksum failure, no replacement, corrupt file recovery, symlinks, active and favorite protection."
        )
        try prefs.downloads.choosePack(pack)
        prefs.browse()
        prefs.downloads.install([first, other], prefs: prefs, select: false)
        prefs.downloads.cancel()
        while prefs.downloads.current != nil { try await Task.sleep(nanoseconds: 15_000_000) }
        precondition(prefs.downloads.installed.count == 12 && prefs.downloads.issue == nil)
        let draft = PetFile(name: "Living Room", template: first.name)
        prefs.browse(first.family, pending: draft)
        prefs.downloads.install([first], prefs: prefs, select: true)
        for _ in 0..<500 {
            if prefs.downloads.current == nil && !prefs.importing { break }
            try await Task.sleep(nanoseconds: 20_000_000)
        }
        precondition(prefs.incoming?.model.name == first.name && prefs.creating && prefs.customizing)
        precondition(prefs.profile.nickname != "Living Room")
        prefs.customizing = false
        prefs.downloads.remove(first, prefs: prefs)
        precondition(supply.files().count == 12)
        print("Cancellation and deferred import passed. A missing template can open into an unsaved draft.")
        let allow = PetTransfer(start: 100, count: 128, total: 1024, report: { _ in })
        func accepts(_ code: Int, _ range: String, _ length: Int) -> Bool {
            allow.accepts(
                HTTPURLResponse(
                    url: catalog.url, statusCode: code, httpVersion: nil,
                    headerFields: ["Content-Range": range, "Content-Length": String(length)])!)
        }
        precondition(accepts(206, "bytes 100-227/1024", 128))
        precondition(!accepts(200, "bytes 100-227/1024", 128) && !accepts(206, "bytes 0-127/1024", 128))
        precondition(!accepts(206, "bytes 100-227/2048", 128) && !accepts(206, "bytes 100-227/1024", 3000))
        for item in catalog.pets where !item.included {
            try await supply.fetch(item, local: pack, progress: { _ in })
            let file = supply.file(item.name)!
            let model = CatModel(url: file)!
            precondition(model.name == item.name && model.family == item.family)
            precondition(sc_model_mesh(model.handle).boneCount == 48)
        }
        let child = Process()
        child.executableURL = Bundle.main.executableURL!
        child.arguments = ["--reopen", assets.path, data.path]
        try child.run()
        child.waitUntilExit()
        precondition(child.terminationReason == .exit && child.terminationStatus == 0)
        let again = PetSupply(bundled: assets, root: data)
        precondition(again.files().count == expected)
        for item in catalog.pets where !item.included { try again.remove(item) }
        precondition(again.files().count == 12)
        let cleared = PetSupply(bundled: assets, root: data)
        precondition(Set(cleared.files().map(CatModel.name)) == Set(catalog.pets.filter(\.included).map(\.name)))
        print("Installed, opened and removed \(expected - 12) extras. Only 12 starter models remain.")
        if args.contains("--live-range") {
            // A small range from an existing public Shadow release exercises
            // the real HTTPS redirect without requiring an unreleased pack.
            let request = PetTransfer(start: 256, count: 65536, total: 210_492_633, report: { _ in })
            let bytes = try await request.read(
                URL(
                    string:
                        "https://github.com/DaSilverFire/Shadow/releases/download/v0.4.2/Shadow-0.4.2-Windows-x64.zip"
                )!)
            let prior = URL(fileURLWithPath: args[4])
            let stream = try FileHandle(forReadingFrom: prior)
            defer { try? stream.close() }
            try stream.seek(toOffset: 256)
            let local = try stream.read(upToCount: 65536)
            precondition(bytes == local)
            print("GitHub range redirect passed, exactly 65,536 bytes of the known 0.4.2 ZIP.")
        }
    }
}
