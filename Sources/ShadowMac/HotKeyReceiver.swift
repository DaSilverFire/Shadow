import Carbon.HIToolbox
import Foundation

/// The two bindings do the same thing. Only registered Carbon hot-key
/// notifications reach this object. It has no raw keyboard event source.
@MainActor final class HotKeyReceiver {
    @MainActor protocol Dispatcher: AnyObject, Sendable {
        func register(_ chord: HotKeyChord, id: UInt32, receive: @escaping @MainActor (Bool) -> Void)
            -> Bool
        func unregister(_ id: UInt32)
    }

    private let dispatcher: Dispatcher
    private let pressed: () -> Void
    private static var sequence: UInt32 = 0
    private var live = [HotKeyChord: UInt32]()
    private var held = Set<UInt32>()

    convenience init(pressed: @escaping () -> Void) {
        self.init(dispatcher: CarbonDispatcher(), pressed: pressed)
    }

    init(dispatcher: Dispatcher, pressed: @escaping () -> Void) {
        self.dispatcher = dispatcher
        self.pressed = pressed
    }

    @discardableResult
    func bind(function: HotKeyChord?, macro: HotKeyChord?, active: Bool) -> Set<Int> {
        guard active else {
            stop()
            return []
        }
        let slots = [function, macro]
        let wanted = Set(slots.compactMap { $0 })
        // Keep unchanged keys registered, including a swap between slots.
        // This avoids losing their release event while editing the other key.
        for (chord, id) in live where !wanted.contains(chord) {
            live.removeValue(forKey: chord)
            held.remove(id)
            dispatcher.unregister(id)
        }

        var failed = Set<Int>()
        for (index, item) in slots.enumerated() {
            guard let chord = item else { continue }
            if index == 1 && function == chord {
                failed.insert(2)
                continue
            }
            if live[chord] != nil { continue }
            // IDs never repeat within the application, including after
            // disabling and re-enabling the same chord.
            guard Self.sequence < UInt32.max else {
                failed.insert(index + 1)
                continue
            }
            Self.sequence += 1
            let id = Self.sequence
            let ok = dispatcher.register(chord, id: id) { [weak self] down in
                self?.receive(id, down: down)
            }
            if ok { live[chord] = id } else { failed.insert(index + 1) }
        }
        return failed
    }

    private func receive(_ id: UInt32, down: Bool) {
        guard live.values.contains(id) else { return }
        guard down else {
            held.remove(id)
            return
        }
        guard held.insert(id).inserted else { return }
        // Run after leaving the Carbon handler. A quick tap that already
        // ended is valid, but a stopped or replaced registration is stale.
        DispatchQueue.main.async { [weak self] in
            guard let self, self.live.values.contains(id) else { return }
            self.pressed()
        }
    }

    func stop() {
        let ids = Array(live.values)
        live.removeAll()
        held.removeAll()
        for id in ids { dispatcher.unregister(id) }
    }

    deinit {
        let ids = Array(live.values)
        if !ids.isEmpty {
            let driver = dispatcher
            if Thread.isMainThread {
                MainActor.assumeIsolated { for id in ids { driver.unregister(id) } }
            } else {
                DispatchQueue.main.async { for id in ids { driver.unregister(id) } }
            }
        }
    }
}

@MainActor private final class CarbonDispatcher: HotKeyReceiver.Dispatcher {
    // One application handler, even when two receivers coexist briefly.
    // No unretained Swift object is passed through Carbon's userData.
    nonisolated private static let signature: OSType = 0x5368_4477  // ShDw
    private static var handler: EventHandlerRef?
    private static var entries = [UInt32: (EventHotKeyRef, @MainActor (Bool) -> Void)]()

    private static func install() -> Bool {
        if handler != nil { return true }
        let types = [kEventHotKeyPressed, kEventHotKeyReleased].map {
            EventTypeSpec(eventClass: OSType(kEventClassKeyboard), eventKind: UInt32($0))
        }
        var ref: EventHandlerRef?
        // InstallApplicationEventHandler is a C macro for this call.
        let result = InstallEventHandler(
            GetApplicationEventTarget(),
            { _, event, _ in
                let skip = OSStatus(eventNotHandledErr)
                guard let event, Thread.isMainThread, GetEventClass(event) == OSType(kEventClassKeyboard)
                else { return skip }
                let kind = GetEventKind(event)
                guard kind == UInt32(kEventHotKeyPressed) || kind == UInt32(kEventHotKeyReleased) else {
                    return skip
                }
                var key = EventHotKeyID()
                guard
                    GetEventParameter(
                        event, EventParamName(kEventParamDirectObject), EventParamType(typeEventHotKeyID),
                        nil, MemoryLayout<EventHotKeyID>.size, nil, &key) == noErr,
                    key.signature == CarbonDispatcher.signature
                else { return skip }
                let token = key.id
                return MainActor.assumeIsolated {
                    guard let entry = CarbonDispatcher.entries[token] else { return skip }
                    entry.1(kind == UInt32(kEventHotKeyPressed))
                    return noErr
                }
            }, types.count, types, nil, &ref)
        guard result == noErr, let ref else { return false }
        handler = ref
        return true
    }

    private static func removeIfUnused() {
        guard entries.isEmpty, let current = handler else { return }
        if RemoveEventHandler(current) == noErr { handler = nil }
    }

    func register(_ chord: HotKeyChord, id: UInt32, receive: @escaping @MainActor (Bool) -> Void) -> Bool {
        guard Self.install() else { return false }
        var ref: EventHotKeyRef?
        let result = RegisterEventHotKey(
            chord.keyCode, chord.modifiers,
            EventHotKeyID(signature: Self.signature, id: id), GetApplicationEventTarget(),
            OptionBits(kEventHotKeyExclusive), &ref)
        guard result == noErr, let ref else {
            Self.removeIfUnused()
            return false
        }
        Self.entries[id] = (ref, receive)
        return true
    }

    func unregister(_ id: UInt32) {
        guard let entry = Self.entries.removeValue(forKey: id) else { return }
        UnregisterEventHotKey(entry.0)
        Self.removeIfUnused()
    }
}
