import CoreAudio
import Foundation

/// Reads only the output level and mute flag. No audio stream, device name,
/// keyboard events or permissions. Callbacks arrive on the main queue.
final class VolumeWatch {
    private var device = AudioObjectID(kAudioObjectUnknown)
    private let changed: (Double) -> Void
    private var levels: [AudioObjectPropertyAddress] = []
    private var mute: AudioObjectPropertyAddress?
    private var previous: Double?
    private lazy var onVolume: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.notify() }
    private lazy var onDevice: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.attach() }
    private var output = AudioObjectPropertyAddress(
        mSelector: kAudioHardwarePropertyDefaultOutputDevice,
        mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)

    init(_ changed: @escaping (Double) -> Void) {
        self.changed = changed
        AudioObjectAddPropertyListenerBlock(
            AudioObjectID(kAudioObjectSystemObject), &output, .main, onDevice)
        attach()
    }

    private func read<Value>(_ address: AudioObjectPropertyAddress, _ zero: Value) -> Value? {
        var query = address
        var bytes = UInt32(MemoryLayout<Value>.size)
        var result = zero
        let code = withUnsafeMutableBytes(of: &result) { raw in
            AudioObjectGetPropertyData(device, &query, 0, nil, &bytes, raw.baseAddress!)
        }
        return code == noErr && bytes == MemoryLayout<Value>.size ? result : nil
    }
    var level: Double? {
        if let mute, read(mute, UInt32(0)) == 1 { return 0 }
        let values = levels.compactMap { read($0, Float32(0)) }.filter(\.isFinite)
        guard !values.isEmpty else { return nil }
        return min(1, max(0, Double(values.reduce(0, +)) / Double(values.count)))
    }
    private func notify() {
        guard let current = level, abs(current - (previous ?? -1)) > 0.0001 else { return }
        previous = current
        changed(current)
    }
    private func detach() {
        for var address in levels + [mute].compactMap({ $0 }) {
            AudioObjectRemovePropertyListenerBlock(device, &address, .main, onVolume)
        }
        levels = []
        mute = nil
        previous = nil
    }
    private func attach() {
        detach()
        var size = UInt32(MemoryLayout<AudioObjectID>.size)
        guard
            AudioObjectGetPropertyData(
                AudioObjectID(kAudioObjectSystemObject), &output, 0, nil, &size, &device) == noErr,
            device != kAudioObjectUnknown
        else { return }
        func listen(
            _ selector: AudioObjectPropertySelector,
            _ element: AudioObjectPropertyElement = kAudioObjectPropertyElementMain
        )
            -> AudioObjectPropertyAddress?
        {
            var query = AudioObjectPropertyAddress(
                mSelector: selector, mScope: kAudioDevicePropertyScopeOutput, mElement: element)
            guard AudioObjectHasProperty(device, &query),
                AudioObjectAddPropertyListenerBlock(device, &query, .main, onVolume) == noErr
            else { return nil }
            return query
        }
        // Prefer the same virtual volume as Control Center. Some interfaces
        // expose a main scalar or two channels instead.
        if let main = listen(0x766D_7663) ?? listen(kAudioDevicePropertyVolumeScalar) {
            levels = [main]
        } else {
            levels = [1, 2].compactMap { listen(kAudioDevicePropertyVolumeScalar, $0) }
        }
        mute = listen(kAudioDevicePropertyMute)
        previous = level
    }

    deinit {
        detach()
        AudioObjectRemovePropertyListenerBlock(
            AudioObjectID(kAudioObjectSystemObject), &output, .main, onDevice)
    }
}
