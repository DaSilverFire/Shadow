import CoreAudio
import Foundation

/// Tells Shadow when the Mac's volume changes, so he can answer back. Reads only
/// that the level changed. It opens no audio stream and needs no permission.
final class VolumeWatch {
    private var device = AudioObjectID(kAudioObjectUnknown)
    private let changed: () -> Void
    private var watched: [AudioObjectPropertyAddress] = []
    private lazy var onVolume: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.changed() }
    private lazy var onDevice: AudioObjectPropertyListenerBlock = { [weak self] _, _ in self?.attach() }
    private var output = AudioObjectPropertyAddress(
        mSelector: kAudioHardwarePropertyDefaultOutputDevice,
        mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)

    init(_ changed: @escaping () -> Void) {
        self.changed = changed
        AudioObjectAddPropertyListenerBlock(
            AudioObjectID(kAudioObjectSystemObject), &output, .main, onDevice)
        attach()
    }
    private func detach() {
        for var address in watched {
            AudioObjectRemovePropertyListenerBlock(device, &address, .main, onVolume)
        }
        watched = []
    }
    private func attach() {
        detach()
        var size = UInt32(MemoryLayout<AudioObjectID>.size)
        guard
            AudioObjectGetPropertyData(
                AudioObjectID(kAudioObjectSystemObject), &output, 0, nil, &size, &device) == noErr,
            device != kAudioObjectUnknown
        else { return }
        // 'vmvc' is the level the volume keys move, on any kind of output.
        for selector in [AudioObjectPropertySelector(0x766D_7663), kAudioDevicePropertyMute] {
            var address = AudioObjectPropertyAddress(
                mSelector: selector, mScope: kAudioDevicePropertyScopeOutput,
                mElement: kAudioObjectPropertyElementMain)
            if AudioObjectHasProperty(device, &address),
                AudioObjectAddPropertyListenerBlock(device, &address, .main, onVolume) == noErr
            {
                watched.append(address)
            }
        }
    }
    deinit {
        detach()
        AudioObjectRemovePropertyListenerBlock(
            AudioObjectID(kAudioObjectSystemObject), &output, .main, onDevice)
    }
}
