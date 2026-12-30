import AppKit
import CoreAudio
import CoreGraphics
import Foundation
import IOKit.ps

/// How many keys have been pressed since the Mac was started. macOS tells this to any app,
/// and tells it nothing about which keys they were.
enum KeyCount {
    static var now: UInt32 { CGEventSource.counterForEventType(.combinedSessionState, eventType: .keyDown) }
}

/// Knows whether music is on, by which apps are sending sound out. It can't hear any of it.
/// Only players and browsers count: an equalizer, a game or a call would otherwise be
/// music all day long.
final class MusicWatch {
    // Web players can live in a helper even when the browser itself is
    // silent. Match app families only. No tabs, titles or URLs are needed.
    private static let players = [
        "com.apple.music", "com.apple.tv", "com.apple.podcasts", "com.apple.quicktimeplayer",
        "com.apple.quicktimeplayerx", "com.spotify", "com.tidal", "com.deezer", "com.amazon.music",
        "com.soundcloud", "com.plexamp", "tv.plex", "sh.cider", "com.colliderli.iina", "org.videolan.vlc",
        "com.swinsian", "com.coppertino.vox", "org.mozilla.plugincontainer",
    ]
    static func isPlayer(_ bundle: String, browser: (String) -> Bool = BrowserApps.contains) -> Bool {
        guard !bundle.isEmpty else { return false }
        let name = bundle.lowercased()
        return players.contains { name == $0 || name.hasPrefix($0 + ".") } || browser(name)
    }

    // Only the main thread sees the published state. All hardware calls,
    // including removing the final listener, run on the utility queue.
    private(set) var playing = false
    private let queue = DispatchQueue(label: "Shadow.music", qos: .utility)
    private var session: Session?

    convenience init(_ changed: @escaping () -> Void) {
        self.init(make: Backend.hardware, changed: changed)
    }

    init(make: (DispatchQueue) -> Backend, changed: @escaping () -> Void) {
        let worker = Session(make(queue)) { [weak self] value in
            DispatchQueue.main.async { [weak self] in
                guard let self, self.session != nil, self.playing != value else { return }
                self.playing = value
                changed()
            }
        }
        session = worker
        queue.async { worker.start() }
    }

    /// Invalidate queued main-thread notifications before returning. Core
    /// Audio can be restarting, so never wait here for it to respond.
    func stop() {
        guard let worker = session else { return }
        session = nil
        playing = false
        queue.async { worker.stop() }
    }
    deinit { stop() }

    typealias Cancel = () -> Void
    typealias Selector = AudioObjectPropertySelector

    struct Backend {
        var now: () -> Double
        var after: (Double, @escaping () -> Void) -> Cancel
        var list: () -> Set<AudioObjectID>?
        var bundle: (AudioObjectID) -> String?
        var flag: (AudioObjectID, Selector) -> Bool?
        var listen: (AudioObjectID, Selector, @escaping () -> Void) -> Cancel?

        var browser: (String) -> Bool = BrowserApps.contains

        static func hardware(_ queue: DispatchQueue) -> Self {
            Self(
                now: { ProcessInfo.processInfo.systemUptime },
                after: { delay, action in
                    let work = DispatchWorkItem(block: action)
                    queue.asyncAfter(deadline: .now() + delay, execute: work)
                    return { work.cancel() }
                },
                list: MusicWatch.processes, bundle: MusicWatch.bundle, flag: MusicWatch.flag,
                listen: { id, key, action in
                    let block: AudioObjectPropertyListenerBlock = { _, _ in action() }
                    var property = address(key)
                    guard AudioObjectAddPropertyListenerBlock(id, &property, queue, block) == noErr else {
                        return nil
                    }
                    return {
                        var property = address(key)
                        AudioObjectRemovePropertyListenerBlock(id, &property, queue, block)
                    }
                })
        }
    }

    /// Serialized by the listener queue. A single deadline covers both
    /// notification bursts and a slow safety check for missed notifications.
    final class Session {
        private struct Property: Hashable {
            let id: AudioObjectID
            let key: Selector
        }

        private let source: Backend
        private let publish: (Bool) -> Void
        private var registrations: [Property: Cancel] = [:]
        private var running = false
        private var rebind = false
        private var playing = false
        private var candidateSince: Double?
        private var due = Double.infinity
        private var cancel: Cancel?
        private var retry = 0.35

        init(_ source: Backend, publish: @escaping (Bool) -> Void) {
            self.source = source
            self.publish = publish
        }

        func start() {
            guard !running else { return }
            running = true
            survey()
        }

        func stop() {
            running = false
            cancel?()
            cancel = nil
            for remove in registrations.values { remove() }
            registrations.removeAll()
        }

        private func schedule(at deadline: Double) {
            guard running, deadline < due else { return }
            cancel?()
            due = deadline
            cancel = source.after(max(0, deadline - source.now())) { [weak self] in
                guard let self, self.running, self.due == deadline else { return }
                self.due = .infinity
                self.cancel = nil
                self.survey()
            }
        }

        private func observe(_ id: AudioObjectID, _ key: Selector) -> Bool {
            let property = Property(id: id, key: key)
            if registrations[property] != nil { return true }
            guard let remove = source.listen(id, key, { [weak self] in
                guard let self, self.running else { return }
                if key == kAudioHardwarePropertyServiceRestarted { self.rebind = true }
                self.schedule(at: self.source.now() + 0.08)
            }) else { return false }
            registrations[property] = remove
            return true
        }

        private func survey() {
            // A service reset invalidates even system listeners. Register
            // before reading so a concurrent change produces another check.
            if rebind {
                rebind = false
                for remove in registrations.values { remove() }
                registrations.removeAll()
            }
            let system = AudioObjectID(kAudioObjectSystemObject)
            var incomplete = false
            for key in [kAudioHardwarePropertyProcessObjectList, kAudioHardwarePropertyDefaultOutputDevice,
                        kAudioHardwarePropertyDefaultSystemOutputDevice, kAudioHardwarePropertyServiceRestarted] {
                if !observe(system, key) { incomplete = true }
            }
            var audible = false
            if let ids = source.list() {
                var keep = Set<AudioObjectID>()
                for id in ids {
                    guard let name = source.bundle(id), !name.isEmpty else {
                        incomplete = true
                        keep.insert(id)
                        continue
                    }
                    guard MusicWatch.isPlayer(name, browser: source.browser) else { continue }
                    keep.insert(id)
                    for key in [kAudioProcessPropertyIsRunningOutput, kAudioProcessPropertyIsRunningInput] {
                        if !observe(id, key) { incomplete = true }
                    }
                    // Even a player with a failed listener can be polled.
                    // An unknown input state must not turn a call into music.
                    guard let output = source.flag(id, kAudioProcessPropertyIsRunningOutput) else {
                        incomplete = true
                        continue
                    }
                    if output {
                        guard let input = source.flag(id, kAudioProcessPropertyIsRunningInput) else {
                            incomplete = true
                            continue
                        }
                        if !input { audible = true }
                    }
                }
                for p in registrations.keys.filter({ $0.id != system && !keep.contains($0.id) }) {
                    registrations.removeValue(forKey: p)?()
                }
            } else {
                // A failed read doesn't mean the player disappeared.
                incomplete = true
            }

            let now = source.now()
            var next = now + (incomplete ? retry : 5)
            retry = incomplete ? min(2, retry * 2) : 0.35
            // Time the change in playback, not the last notification. A
            // chime or a gap between songs shouldn't change the pet's mood.
            if audible == playing {
                candidateSince = nil
            } else {
                let since = candidateSince ?? now
                candidateSince = since
                if now >= since + 2.5 {
                    playing = audible
                    candidateSince = nil
                    publish(audible)
                } else {
                    next = min(next, since + 2.5)
                }
            }
            schedule(at: next)
        }
    }

    private static func address(_ selector: Selector) -> AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(
            mSelector: selector, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)
    }

    private static func flag(_ id: AudioObjectID, _ selector: Selector) -> Bool? {
        var property = address(selector), value: UInt32 = 0, size = UInt32(MemoryLayout<UInt32>.size)
        guard AudioObjectGetPropertyData(id, &property, 0, nil, &size, &value) == noErr,
            size == MemoryLayout<UInt32>.size else { return nil }
        return value != 0
    }

    static func bundle(_ id: AudioObjectID) -> String? {
        var property = address(kAudioProcessPropertyBundleID), size = UInt32(MemoryLayout<CFString?>.size)
        var name: Unmanaged<CFString>?
        if withUnsafeMutablePointer(to: &name, {
            AudioObjectGetPropertyData(id, &property, 0, nil, &size, $0)
        }) == noErr, let value = name?.takeRetainedValue() as String?, !value.isEmpty {
            return value
        }
        // Helpers may register with the HAL before their bundle ID arrives.
        // Only consult the owning app's bundle identifier on this slow path.
        var pid: pid_t = 0
        property = address(kAudioProcessPropertyPID)
        size = UInt32(MemoryLayout<pid_t>.size)
        guard AudioObjectGetPropertyData(id, &property, 0, nil, &size, &pid) == noErr,
            size == MemoryLayout<pid_t>.size, pid > 0 else { return nil }
        return NSRunningApplication(processIdentifier: pid)?.bundleIdentifier
    }

    static func processes() -> Set<AudioObjectID>? {
        var property = address(kAudioHardwarePropertyProcessObjectList), size: UInt32 = 0
        let system = AudioObjectID(kAudioObjectSystemObject)
        let stride = MemoryLayout<AudioObjectID>.stride
        guard AudioObjectGetPropertyDataSize(system, &property, 0, nil, &size) == noErr,
            Int(size).isMultiple(of: stride) else { return nil }
        if size == 0 { return [] }
        var ids = [AudioObjectID](repeating: 0, count: Int(size) / stride)
        let status = ids.withUnsafeMutableBytes { bytes in
            AudioObjectGetPropertyData(system, &property, 0, nil, &size, bytes.baseAddress!)
        }
        guard status == noErr, Int(size) <= ids.count * stride, Int(size).isMultiple(of: stride) else {
            return nil
        }
        return Set(ids.prefix(Int(size) / stride))
    }
}

/// Knows when the charger goes in, and when the battery runs low.
final class PowerWatch {
    enum Event { case pluggedIn, low, fine }
    struct State: Equatable {
        var charger = true
        var percent = 100
    }
    private(set) var tired = false
    private var last: State?
    private let changed: (Event) -> Void
    private var source: CFRunLoopSource?

    /// Low at 20 percent, and not over until it is clearly past that again.
    static let low = 20

    init(_ changed: @escaping (Event) -> Void) {
        self.changed = changed
        let context = Unmanaged.passUnretained(self).toOpaque()
        source = IOPSNotificationCreateRunLoopSource(
            { Unmanaged<PowerWatch>.fromOpaque($0!).takeUnretainedValue().look() }, context)?.takeRetainedValue()
        if let source { CFRunLoopAddSource(CFRunLoopGetMain(), source, .commonModes) }
        look()
    }
    deinit { if let source { CFRunLoopRemoveSource(CFRunLoopGetMain(), source, .commonModes) } }

    private func look() { if let state = Self.read() { note(state) } }
    /// Nothing on a Mac without a battery.
    static func read() -> State? {
        guard let info = IOPSCopyPowerSourcesInfo()?.takeRetainedValue(),
            let list = IOPSCopyPowerSourcesList(info)?.takeRetainedValue() as? [CFTypeRef]
        else { return nil }
        for one in list {
            guard let about = IOPSGetPowerSourceDescription(info, one)?.takeUnretainedValue() as? [String: Any],
                about[kIOPSTypeKey] as? String == kIOPSInternalBatteryType,
                let now = about[kIOPSCurrentCapacityKey] as? Int, let most = about[kIOPSMaxCapacityKey] as? Int, most > 0
            else { continue }
            return State(
                charger: about[kIOPSPowerSourceStateKey] as? String == kIOPSACPowerValue, percent: now * 100 / most)
        }
        return nil
    }
    /// The first look only says how things are. He reacts to what changes.
    func note(_ state: State) {
        defer { last = state }
        let isLow = !state.charger && state.percent <= (tired ? Self.low + 2 : Self.low)
        if isLow != tired {
            tired = isLow
            if last != nil || isLow { changed(isLow ? .low : .fine) }
        }
        if let last, state.charger, !last.charger { changed(.pluggedIn) }
    }
}
