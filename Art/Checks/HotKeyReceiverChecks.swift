import Foundation

#if STANDALONE_HOTKEY
    struct HotKeyChord: Hashable, Codable {
        let keyCode: UInt32
        let modifiers: UInt32
    }
#else
    @testable import ShadowMac
#endif

// Only this in-process fake is instantiated. No installation, system event
// posting, keyboard monitoring, permissions, UI or physical input.
@main @MainActor enum HotKeyReceiverChecks {
    @MainActor final class Fake: HotKeyReceiver.Dispatcher {
        var keys = [HotKeyChord: UInt32]()
        var callbacks = [UInt32: @MainActor (Bool) -> Void]()
        var blocked = Set<HotKeyChord>()
        var removed = Set<UInt32>()
        var attempts = [HotKeyChord]()
        func register(_ chord: HotKeyChord, id: UInt32, receive: @escaping @MainActor (Bool) -> Void)
            -> Bool
        {
            attempts.append(chord)
            guard keys[chord] == nil && !blocked.contains(chord) else { return false }
            precondition(callbacks[id] == nil && id != 0)
            keys[chord] = id
            callbacks[id] = receive
            return true
        }
        func unregister(_ id: UInt32) {
            precondition(removed.insert(id).inserted, "duplicate cleanup")
            guard let chord = keys.first(where: { $0.value == id })?.key else { fatalError("unknown key") }
            keys[chord] = nil
            // Keep the old callback to simulate Carbon events already in flight.
        }
        func send(_ chord: HotKeyChord, _ down: Bool) {
            guard let id = keys[chord], let fire = callbacks[id] else { fatalError("missing mock binding") }
            fire(down)
        }
    }

    static func drain() async {
        await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
    }

    static func main() async {
        var hits = 0
        let fake = Fake()
        let f = HotKeyChord(keyCode: 122, modifiers: 0)
        let h = HotKeyChord(keyCode: 4, modifiers: 0x1800)
        let a = HotKeyChord(keyCode: 0, modifiers: 0x300)
        let g = HotKeyChord(keyCode: 90, modifiers: 0)
        let receiver = HotKeyReceiver(dispatcher: fake) { hits += 1 }
        precondition(receiver.bind(function: f, macro: h, active: false).isEmpty)
        precondition(
            receiver.bind(function: nil, macro: nil, active: true).isEmpty && fake.attempts.isEmpty)
        precondition(receiver.bind(function: f, macro: h, active: true).isEmpty)
        precondition(fake.attempts == [f, h])
        let old = fake.keys
        for _ in 0..<64 { fake.send(f, true) }
        precondition(hits == 0, "action ran in the handler")
        await drain()
        precondition(hits == 1)
        fake.send(h, true)
        fake.send(h, true)
        fake.send(h, false)
        fake.send(f, true)
        await drain()
        precondition(hits == 2, "a key released its neighbor")
        precondition(receiver.bind(function: f, macro: h, active: true).isEmpty)
        precondition(receiver.bind(function: h, macro: f, active: true).isEmpty)
        precondition(fake.keys == old && fake.attempts.count == 2)
        fake.send(f, true)
        await drain()
        precondition(hits == 2, "swap repeated held key")
        fake.send(f, false)
        fake.send(f, true)
        fake.send(f, false)
        fake.send(f, true)
        fake.send(f, false)
        await drain()
        precondition(hits == 4, "independent taps")
        fake.send(h, true)
        precondition(receiver.bind(function: a, macro: f, active: true).isEmpty)
        fake.callbacks[old[h]!]!(true)
        fake.callbacks[old[h]!]!(false)
        precondition(fake.keys[h] == nil && fake.keys[a] != nil && fake.keys[f] == old[f])
        await drain()
        precondition(hits == 4, "stale press delivered")
        fake.send(a, true)
        fake.blocked = [g]
        precondition(receiver.bind(function: a, macro: g, active: true) == [2])
        precondition(fake.keys.count == 1 && fake.keys[a] != nil)
        fake.send(a, true)
        await drain()
        precondition(hits == 5, "successful slot lost after conflict")
        fake.blocked = []
        precondition(receiver.bind(function: a, macro: g, active: true).isEmpty)
        fake.send(g, true)
        fake.send(g, false)
        await drain()
        precondition(hits == 6 && fake.keys.count == 2)
        precondition(receiver.bind(function: a, macro: a, active: true) == [2])
        precondition(fake.keys.count == 1)
        precondition(receiver.bind(function: nil, macro: a, active: true).isEmpty)
        fake.send(a, true)
        fake.send(a, false)
        await drain()
        precondition(hits == 6)
        fake.blocked = [f, g]
        precondition(receiver.bind(function: f, macro: g, active: true) == [1, 2] && fake.keys.isEmpty)
        precondition(receiver.bind(function: f, macro: h, active: true) == [1])
        let queued = fake.keys[h]!
        fake.send(h, true)
        precondition(receiver.bind(function: f, macro: h, active: false).isEmpty && fake.keys.isEmpty)
        fake.blocked.removeAll()
        precondition(receiver.bind(function: nil, macro: h, active: true).isEmpty && fake.keys[h] != queued)
        fake.callbacks[queued]!(true)
        fake.callbacks[queued]!(false)
        await drain()
        precondition(hits == 6, "deactivated callback")
        fake.send(h, true)
        receiver.stop()
        receiver.stop()
        await drain()
        precondition(hits == 6 && fake.keys.isEmpty, "stop must invalidate pending action")
        for code: UInt32 in [
            122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111, 105, 107, 113, 106, 64, 79, 80, 90,
        ] {
            let chord = HotKeyChord(keyCode: code, modifiers: 0)
            precondition(
                receiver.bind(function: nil, macro: chord, active: true).isEmpty && fake.keys.count == 1)
            for _ in 0..<30 { fake.send(chord, true) }
            fake.send(chord, false)
            await drain()
        }
        receiver.stop()
        precondition(hits == 26 && fake.keys.isEmpty, "function-key pass")
        var transient: HotKeyReceiver? = HotKeyReceiver(dispatcher: fake) { hits += 1 }
        precondition(transient!.bind(function: a, macro: g, active: true).isEmpty)
        fake.send(a, true)
        transient = nil
        await drain()
        precondition(
            hits == 26 && fake.keys.isEmpty && fake.removed.count == fake.callbacks.count, "deinit")
        print(
            "PASS two editable slots, F1–F20, conflict retries, swap, repeat suppression, stale events, stop and teardown"
        )
        print(
            "PASS", hits, "actions,", fake.removed.count, "registrations removed, zero system registrations"
        )
    }
}
