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
    private(set) var playing = false
    private let changed: () -> Void
    private let queue = DispatchQueue(label: "Shadow.music", qos: .utility)
    private var watched: [AudioObjectID: AudioObjectPropertyListenerBlock] = [:]
    private var list: AudioObjectPropertyListenerBlock?
    private var check: DispatchWorkItem?

    static let players = [
        "com.apple.Music", "com.apple.WebKit.GPU", "com.apple.Safari", "com.apple.TV", "com.apple.podcasts",
        "com.apple.QuickTimePlayer", "com.spotify.", "com.google.Chrome", "org.mozilla.", "com.microsoft.edgemac",
        "com.brave.Browser", "company.thebrowser.", "com.operasoftware.", "com.vivaldi.", "com.kagi.kagimacOS",
        "com.tidal.", "com.deezer.", "com.amazon.music", "com.soundcloud.", "com.plexamp.", "tv.plex.", "sh.cider.",
        "com.colliderli.iina", "org.videolan.vlc", "com.swinsian.", "com.coppertino.Vox",
    ]
    static func isPlayer(_ bundle: String) -> Bool { players.contains { bundle.hasPrefix($0) } }

    /// `changed` is called on the main thread.
    init(_ changed: @escaping () -> Void) {
        self.changed = changed
        queue.async { [weak self] in self?.begin() }
    }
    private func begin() {
        let block: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.survey() }
        list = block
        var address = Self.address(kAudioHardwarePropertyProcessObjectList)
        AudioObjectAddPropertyListenerBlock(AudioObjectID(kAudioObjectSystemObject), &address, queue, block)
        survey()
    }
    /// No more calls after this returns.
    func stop() {
        queue.sync {
            check?.cancel()
            var address = Self.address(kAudioHardwarePropertyProcessObjectList)
            if let list {
                AudioObjectRemovePropertyListenerBlock(AudioObjectID(kAudioObjectSystemObject), &address, queue, list)
            }
            list = nil
            for id in Array(watched.keys) { forget(id) }
        }
    }

    private static func address(_ selector: AudioObjectPropertySelector) -> AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(
            mSelector: selector, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)
    }
    private static func flag(_ id: AudioObjectID, _ selector: AudioObjectPropertySelector) -> Bool {
        var address = address(selector), value: UInt32 = 0, size = UInt32(MemoryLayout<UInt32>.size)
        return AudioObjectGetPropertyData(id, &address, 0, nil, &size, &value) == 0 && value != 0
    }
    private static func bundle(_ id: AudioObjectID) -> String? {
        var address = address(kAudioProcessPropertyBundleID), size = UInt32(MemoryLayout<CFString?>.size)
        var name: Unmanaged<CFString>?
        guard withUnsafeMutablePointer(to: &name, { AudioObjectGetPropertyData(id, &address, 0, nil, &size, $0) }) == 0
        else { return nil }
        return name?.takeRetainedValue() as String?
    }
    private static func processes() -> [AudioObjectID] {
        var address = address(kAudioHardwarePropertyProcessObjectList), size: UInt32 = 0
        let system = AudioObjectID(kAudioObjectSystemObject)
        guard AudioObjectGetPropertyDataSize(system, &address, 0, nil, &size) == 0 else { return [] }
        var ids = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
        guard AudioObjectGetPropertyData(system, &address, 0, nil, &size, &ids) == 0 else { return [] }
        return ids
    }

    /// Apps come and go. Keep an eye on those that could be playing something.
    private func survey() {
        guard list != nil else { return }
        let here = Set(Self.processes())
        for id in watched.keys where !here.contains(id) { watched[id] = nil }
        for id in here where watched[id] == nil {
            guard let name = Self.bundle(id), Self.isPlayer(name) else { continue }
            let block: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.soon() }
            var address = Self.address(kAudioProcessPropertyIsRunningOutput)
            if AudioObjectAddPropertyListenerBlock(id, &address, queue, block) == 0 { watched[id] = block }
        }
        soon()
    }
    private func forget(_ id: AudioObjectID) {
        guard let block = watched.removeValue(forKey: id) else { return }
        var address = Self.address(kAudioProcessPropertyIsRunningOutput)
        AudioObjectRemovePropertyListenerBlock(id, &address, queue, block)
    }
    /// A chime or the gap between two songs is not worth sitting up for.
    private func soon() {
        check?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.settle() }
        check = work
        queue.asyncAfter(deadline: .now() + 2.5, execute: work)
    }
    private func settle() {
        // Someone who also records is on a call.
        let now = watched.keys.contains {
            Self.flag($0, kAudioProcessPropertyIsRunningOutput) && !Self.flag($0, kAudioProcessPropertyIsRunningInput)
        }
        DispatchQueue.main.async { [weak self] in
            guard let self, self.playing != now else { return }
            self.playing = now
            self.changed()
        }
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
