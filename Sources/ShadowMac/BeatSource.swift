import AppKit
import CoreAudio

/// Access is always scoped to the user's choice. The list of known browsers
/// only affects activity detection. It is never used as a tap allowlist.
enum BeatSource: Equatable {
    case game(pid_t)
    case player(String)

    struct Output: Equatable {
        let objects: [AudioObjectID]
        let device: AudioObjectID
    }

    /// Browser audio often belongs to a helper process. Require its executable
    /// to be inside the selected app, or verify its actual parent chain for
    /// out-of-bundle WebKit helpers. A matching name alone is insufficient.
    static func belongs(pid: pid_t, roots: Set<pid_t>, packages: [String],
                        executable: String?, attributedID: String? = nil, selectedID: String? = nil,
                        parent: (pid_t) -> pid_t?) -> Bool {
        guard pid > 1, !roots.isEmpty else { return false }
        if roots.contains(pid) { return true }
        if let file = executable, packages.contains(where: {
            !$0.isEmpty && file.hasPrefix($0 + "/Contents/")
        }) { return true }
        guard let path = executable, path.hasPrefix("/System/Library/"),
              path.contains("/com.apple.WebKit."), path.contains(".xpc/Contents/MacOS/") else { return false }
        // A launchd-hosted WebKit service may be explicitly billed to the
        // player by Core Audio. Never infer Safari from a generic GPU label.
        if let selectedID, !selectedID.isEmpty, attributedID == selectedID { return true }
        var current = pid
        for _ in 0..<6 {
            guard let next = parent(current), next > 1, next != current else { return false }
            if roots.contains(next) { return true }
            current = next
        }
        return false
    }

    // Foundation shortens /private/var to /var even after resolving links.
    // proc_pidpath returns the physical name. Compare the same representation
    // for both sides without matching by executable name or widening the scope.
    static func packagePath(_ url: URL) -> String? {
        guard url.isFileURL, url.pathExtension.lowercased() == "app",
              let canonical = realpath(url.path, nil) else { return nil }
        defer { free(canonical) }
        return String(cString: canonical)
    }

    private static func parent(_ pid: pid_t) -> pid_t? {
        var info = proc_bsdinfo()
        let size = Int32(MemoryLayout<proc_bsdinfo>.stride)
        guard proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, size) == size else { return nil }
        return pid_t(exactly: info.pbi_ppid)
    }
    private static func path(_ pid: pid_t) -> String? {
        var bytes = [CChar](repeating: 0, count: 4 * Int(MAXPATHLEN))
        guard proc_pidpath(pid,&bytes,UInt32(bytes.count)) > 0 else { return nil }
        return String(cString: bytes)
    }
    private static func number(_ id: AudioObjectID, _ key: AudioObjectPropertySelector) -> UInt32? {
        var address = AudioObjectPropertyAddress(mSelector:key, mScope:kAudioObjectPropertyScopeGlobal,
                                                 mElement:kAudioObjectPropertyElementMain)
        var n: UInt32 = 4, result: UInt32 = 0
        guard AudioObjectGetPropertyData(id,&address,0,nil,&n,&result) == noErr, n == 4 else { return nil }
        return result
    }
    func output() -> Output? {
        let roots: Set<pid_t>
        let packages: [String]
        switch self {
        case .game(let pid):
            roots = [pid]
            packages = []
        case .player(let id):
            guard !id.isEmpty, id != Bundle.main.bundleIdentifier else { return nil }
            let apps = NSRunningApplication.runningApplications(withBundleIdentifier:id).filter {
                !$0.isTerminated && $0.processIdentifier > 1 && $0.bundleIdentifier == id
            }
            guard !apps.isEmpty else { return nil }
            roots = Set(apps.map { $0.processIdentifier })
            packages = apps.compactMap { $0.bundleURL.flatMap(Self.packagePath) }
        }
        guard !roots.contains(ProcessInfo.processInfo.processIdentifier),
              let ids=MusicWatch.processes() else { return nil }
        var selected=[AudioObjectID]()
        for object in ids {
            guard let raw=Self.number(object,kAudioProcessPropertyPID), let pid=pid_t(exactly:raw), pid>1,
                  pid != ProcessInfo.processInfo.processIdentifier else { continue }
            if !roots.contains(pid) {
                guard case .player(let selected) = self else { continue }
                let path=Self.path(pid)
                let billed=path?.contains("/com.apple.WebKit.") == true ? MusicWatch.bundle(object) : nil
                guard Self.belongs(pid:pid, roots:roots, packages:packages, executable:path,
                                   attributedID:billed, selectedID:selected, parent:Self.parent) else { continue }
            }
            // Never turn a browser's live call into a music reaction.
            guard Self.number(object,kAudioProcessPropertyIsRunningInput) == 0 else { return nil }
            if Self.number(object,kAudioProcessPropertyIsRunningOutput) == 1 { selected.append(object) }
        }
        guard !selected.isEmpty else { return nil }
        let device = Self.number(AudioObjectID(kAudioObjectSystemObject),kAudioHardwarePropertyDefaultOutputDevice)
        return Output(objects:selected.sorted(), device:device ?? 0)
    }
}
