import AppKit
@testable import ShadowMac

/// Offline coverage. This never contacts GitHub, starts the installer or edits
/// a real preference domain. Exercise the real Sparkle helper separately.
@MainActor enum UpdateChecks {
    static func check() {
        typealias Releases = MacReleases
        func listing(_ tag: String, _ mac: String?, signed: Bool = false,
                     draft: Bool = false, preview: Bool = false) -> [String: Any] {
            var names = ["Shadow-99.0-Windows-x64.zip"]
            if let mac { names.append("Shadow-\(mac)-macOS-universal.dmg") }
            if signed { names.append(Releases.feedName) }
            return ["tag_name": tag, "draft": draft, "prerelease": preview,
                    "assets": names.map { ["name": $0, "state": "uploaded",
                        "browser_download_url": "https://invalid.example/untrusted"] }]
        }
        func choose(_ items: [[String:Any]]) -> Releases.Release? {
            let data = try! JSONSerialization.data(withJSONObject: items)
            return try! Releases.latest(in: data)
        }
        let fallback = listing("v3.4", "3.4")
        let present = listing("v3.6", "3.6")
        let next = listing("v3.10", "3.10", signed: true)
        let result = choose([listing("v99.0",nil,signed:true), present, next, fallback,
                             listing("v6.0","6.0",draft:true), listing("v4.0","4.0",preview:true)])
        precondition(result?.version == "3.10")
        precondition(result?.feed?.absoluteString ==
            "https://github.com/DaSilverFire/Shadow/releases/download/v3.10/Shadow-macOS.xml")
        precondition(choose([fallback])?.feed == nil)
        precondition(choose([listing("v3.11", "3.10"),next]) == result)
        for invalid in ["3", "3.x", "", "v9.0", "9.0-beta", "9.0/../", "0..9", "7.5\n", "99999999.0"] {
            precondition(choose([listing("v7.0", invalid, signed: true)]) == nil)
            precondition(choose([listing("v"+invalid, "7.0", signed: true)]) == nil)
        }
        let maintenance = listing("v0.4.3.1", "0.4.3.1", signed: true)
        let previous = listing("v0.4.3", "0.4.3", signed: true)
        precondition(choose([maintenance, previous])?.version == "0.4.3.1")
        precondition(choose([previous, maintenance])?.version == "0.4.3.1")
        precondition(Releases.older("0.4.3", than: "0.4.3.1"))
        precondition(Releases.older("0.4.3.1", than: "0.4.4"))
        precondition(!Releases.older("0.4.3.1", than: "0.4.3"))
        precondition(Releases.older("3.7", than: "3.10"))
        precondition(Releases.older("3.5", than: "3.5.1"))
        precondition(!Releases.older("3.7", than: "3.7.0"))
        precondition(!Releases.older("3.7.1", than: "3.6.99"))
        // A client installed at Play must be able to find the new series
        // even while GitHub also lists higher-looking legacy labels.
        let play = listing("v3.8.4", "3.8.4", signed: true)
        let pets = listing("v0.4.0", "0.4.0", signed: true)
        let fix = listing("v0.4.10", "0.4.10", signed: true)
        let stable = listing("v1.0.0.0", "1.0.0.0", signed: true)
        precondition(choose([play,pets,present])?.version == "0.4.0")
        precondition(choose([pets,play])?.feed?.absoluteString ==
            "https://github.com/DaSilverFire/Shadow/releases/download/v0.4.0/Shadow-macOS.xml")
        precondition(choose([play,fix,listing("v0.4.9","0.4.9"),pets])?.version == "0.4.10")
        precondition(choose([fix,play,stable,listing("v0.9.30","0.9.30")])?.version == "1.0.0.0")
        precondition(choose([play,listing("v0.4.0","0.4.0",signed:true,preview:true)])?.version == "3.8.4")
        precondition(Releases.older("3.8.4",than:"0.4.0") && !Releases.older("0.4.0",than:"3.8.4"))
        precondition(Releases.older("0.4.9",than:"0.4.10") && Releases.older("0.4.10",than:"0.5.0"))
        precondition(Releases.older("0.9.10",than:"1.0.0.0") && !Releases.older("1.0.0.0",than:"0.9.10"))
        precondition((try? Releases.latest(in: Data("not json".utf8))) == nil)
        precondition((try? Releases.latest(in: Data(count:2_000_001))) == nil)
        precondition(choose([]) == nil)
        var pending = listing("v4.0","4.0",signed:true)
        pending["assets"] = [["name":"Shadow-4.0-macOS-universal.dmg","state":"open"]]
        precondition(choose([pending]) == nil)

        let suite = "local.shadow.updates.tests.\(UUID().uuidString)"
        let store = UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        var calls = 0
        let answer = choose([fallback])
        let updater = ShadowUpdates(store:store) { _ in
            calls += 1
            try await Task.sleep(nanoseconds: 20_000_000)
            return answer
        }
        func finish(_ update: ShadowUpdates) {
            let until = Date(timeIntervalSinceNow:4)
            while update.looking && Date() < until {
                RunLoop.main.run(until:Date(timeIntervalSinceNow:0.01))
            }
            precondition(!update.looking)
        }
        precondition(updater.daily && updater.checked == nil)
        precondition(store.object(forKey: ShadowUpdates.dailyKey) == nil)
        updater.start { false }
        updater.check(automatic:true)
        precondition(!updater.looking && calls == 0)
        updater.start { true }
        updater.check(automatic:true)
        finish(updater)
        precondition(calls == 1 && updater.checked != nil && updater.message == nil)
        updater.enableDaily(false)
        let optedOut = ShadowUpdates(store:store)
        precondition(!optedOut.daily && optedOut.checked == updater.checked)
        calls = 0
        updater.check(automatic:true)
        precondition(!updater.looking && calls == 0)
        updater.check()
        updater.check()
        finish(updater)
        precondition(calls == 1 && updater.checked != nil && updater.available == nil)
        updater.enableDaily(true)
        let reopened = ShadowUpdates(store:store)
        precondition(reopened.daily && reopened.checked != nil)
        let last = updater.checked
        updater.check(automatic:true)
        updater.enableDaily(false)
        precondition(!updater.looking && !store.bool(forKey:ShadowUpdates.dailyKey))
        updater.check()
        updater.cancelCheck()
        RunLoop.main.run(until:Date(timeIntervalSinceNow:0.05))
        precondition(!updater.looking && updater.checked == last)
        let offline = ShadowUpdates(store:store) { _ in throw URLError(.notConnectedToInternet) }
        offline.check()
        finish(offline)
        precondition(offline.message?.contains("unchanged") == true && offline.checked == last)
        print("Mac release selection, strict version parsing, manual checks, daily default and persistent opt-out, cancellation and offline status passed")
    }
}
