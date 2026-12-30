import AppKit
import Carbon.HIToolbox
import SwiftUI

/// Only choices from the menus are registered. Never observe typed keys.
struct HotKeyChord: Hashable, Codable {
    let keyCode: UInt32
    let modifiers: UInt32

    static let functionKeys: [UInt32] = [
        122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111,
        105, 107, 113, 106, 64, 79, 80, 90
    ]
    static let letters: [UInt32] = [
        0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6
    ]
    static let numbers: [UInt32] = [29, 18, 19, 20, 21, 23, 22, 26, 28, 25]
    static let options: [(flag: UInt32, glyph: String, name: String)] = [
        (UInt32(controlKey), "⌃", "Control"), (UInt32(optionKey), "⌥", "Option"),
        (UInt32(shiftKey), "⇧", "Shift"), (UInt32(cmdKey), "⌘", "Command")
    ]
    static let standard = Self(keyCode: UInt32(kVK_F8), modifiers: 0)
    static let secondary = Self(keyCode: UInt32(kVK_ANSI_H), modifiers: UInt32(controlKey | optionKey))

    static func keyName(_ code: UInt32) -> String {
        if let n = functionKeys.firstIndex(of: code) { return "F\(n + 1)" }
        if let n = numbers.firstIndex(of: code) { return String(n) }
        guard let n = letters.firstIndex(of: code) else { return "?" }
        // Resolve the physical key for the current keyboard layout. No
        // key press or text field is sampled to produce this label.
        if let source = TISCopyCurrentASCIICapableKeyboardLayoutInputSource()?.takeRetainedValue(),
           let value = TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData) {
            let data = Unmanaged<CFData>.fromOpaque(value).takeUnretainedValue()
            if let bytes = CFDataGetBytePtr(data) {
                let layout = UnsafeRawPointer(bytes).assumingMemoryBound(to: UCKeyboardLayout.self)
                var dead: UInt32 = 0, count = 0
                var chars = [UniChar](repeating: 0, count: 4)
                let status = UCKeyTranslate(layout, UInt16(code), UInt16(kUCKeyActionDisplay), 0,
                    UInt32(LMGetKbdType()), OptionBits(kUCKeyTranslateNoDeadKeysMask), &dead, 4, &count, &chars)
                if status == noErr, (1...4).contains(count) {
                    return String(decoding: chars.prefix(count), as: UTF16.self).uppercased()
                }
            }
        }
        return String(Array("ABCDEFGHIJKLMNOPQRSTUVWXYZ")[n])
    }

    var valid: Bool {
        guard modifiers & ~Self.options.reduce(0, { $0 | $1.flag }) == 0 else { return false }
        if Self.functionKeys.contains(keyCode) { return true }
        let modified = modifiers & UInt32(controlKey | optionKey | cmdKey) != 0
        return modified && (Self.letters.contains(keyCode) || Self.numbers.contains(keyCode))
    }

    var title: String {
        Self.options.filter { modifiers & $0.flag != 0 }.map(\.glyph).joined() + Self.keyName(keyCode)
    }
}

struct PetKeySettings: Equatable, Codable {
    var primary = HotKeyChord.standard
    var secondary = HotKeyChord.secondary
    var primaryOn = true
    var secondaryOn = true

    var first: HotKeyChord? { primaryOn ? primary : nil }
    var second: HotKeyChord? { secondaryOn ? secondary : nil }
    var issue: String? {
        if let first, first == second { return "Choose two different shortcuts." }
        if first?.valid == false || second?.valid == false {
            return "Add Control, Option or Command to a letter or number."
        }
        return nil
    }
    var title: String {
        let enabled = [first, second].compactMap { $0?.title }
        return enabled.isEmpty ? "Both shortcuts off" : enabled.joined(separator: "  ·  ")
    }
}

@MainActor
final class PetShortcuts: ObservableObject {
    static let shared = PetShortcuts()
    typealias Bind = (HotKeyChord?, HotKeyChord?, Bool) -> Set<Int>
    private static let storage = "shadow.petHotkeys.v1"
    private let defaults: UserDefaults
    private var binding: Bind?
    private var receiver: HotKeyReceiver?
    private var macro: PetMacro?
    private weak var preferences: Preferences?
    @Published private(set) var settings: PetKeySettings
    @Published private(set) var active = false
    @Published private(set) var conflicts = Set<Int>()

    init(defaults: UserDefaults = .standard, bind: Bind? = nil) {
        self.defaults = defaults
        binding = bind
        if let data = defaults.data(forKey: Self.storage) {
            if let decoded = try? JSONDecoder().decode(PetKeySettings.self, from: data), decoded.issue == nil {
                settings = decoded
            } else {
                settings = PetKeySettings(primaryOn: false, secondaryOn: false)
            }
        } else { settings = PetKeySettings() }
    }

    func start(_ prefs: Preferences) {
        preferences = prefs
        if binding == nil {
            let keys = HotKeyReceiver { [weak self] in _ = self?.setVisible(nil) }
            receiver = keys
            binding = { keys.bind(function: $0, macro: $1, active: $2) }
            let channel = PetMacro()
            channel.start { [weak self] in self?.setVisible($0) ?? false }
            macro = channel
        }
        refresh()
    }

    func refresh() {
        guard let prefs = preferences else { return }
        // Stay registered while paused so the very same key can resume.
        let live = prefs.living.optedIn && (!LivingBuild.preview || !LivingBuild.regularRunning)
        guard live != active else { return }
        active = live
        conflicts = register(settings)
    }

    private func register(_ value: PetKeySettings) -> Set<Int> {
        binding?(value.first, value.second, active) ?? []
    }

    func save(_ next: PetKeySettings) -> String? {
        if let issue = next.issue { return issue }
        let failed = register(next)
        if !failed.isEmpty {
            conflicts = register(settings)
            let names = [failed.contains(1) ? next.first?.title : nil, failed.contains(2) ? next.second?.title : nil]
                .compactMap { $0 }.joined(separator: " and ")
            return "\(names) is unavailable. Choose another shortcut or turn it off."
        }
        guard let bytes = try? JSONEncoder().encode(next) else { return "Couldn’t save these shortcuts." }
        defaults.set(bytes, forKey: Self.storage)
        settings = next
        conflicts = []
        return nil
    }

    @discardableResult
    func setVisible(_ requested: Bool?) -> Bool {
        guard active, let prefs = preferences else { return false }
        let visible = requested ?? !prefs.enabled
        if prefs.enabled != visible { prefs.enabled = visible }
        return true
    }

    func stop() {
        if active { _ = binding?(nil, nil, false) }
        active = false
        receiver?.stop()
        receiver = nil
        macro?.stop()
        macro = nil
        binding = nil
        preferences = nil
    }

    static func command(_ action: String) -> String {
        guard ["hide", "show", "toggle"].contains(action), let path = Bundle.main.executableURL?.path else { return "" }
        return "'" + path.replacingOccurrences(of: "'", with: "'\\''") + "' --" + action + "-pet"
    }
}
