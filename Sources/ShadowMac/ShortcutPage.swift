import AppKit
import SwiftUI

struct ShortcutPage: View {
    @ObservedObject var keys: PetShortcuts
    let panel: Bool
    let close: () -> Void
    @State private var draft: PetKeySettings
    @State private var warning: String?
    @State private var copied = ""
    @Environment(\.look) private var look

    init(keys: PetShortcuts, panel: Bool, close: @escaping () -> Void) {
        self.keys = keys
        self.panel = panel
        self.close = close
        _draft = State(initialValue: keys.settings)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: panel ? 8 : 16) {
            HStack(spacing: 8) {
                Text("Pet shortcuts").font(.round(panel ? 19 : 25, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button("Cancel", action: close).press(.pill()).keyboardShortcut(.cancelAction)
                Button("Save") {
                    warning = keys.save(draft)
                    if warning == nil { close() }
                }
                .press(Press(kind: .strong, height: 34, side: 14, size: 14))
                .keyboardShortcut(.defaultAction)
                .disabled(draft.issue != nil)
            }
            Text("Press either shortcut to hide your pets and restore the system pointer. Press again to resume.")
                .font(.round(panel ? 13 : 15, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
            if panel {
                first
                second
            } else {
                HStack(spacing: 16) { first; second }
            }
            if let problem = draft.issue ?? warning {
                Label(problem, systemImage: "exclamationmark.triangle.fill")
                    .font(.round(13, .bold)).fixedSize(horizontal: false, vertical: true)
            } else if !keys.active && LivingBuild.preview {
                Text("Preview shortcuts work while Try on desktop is on.")
                    .font(.round(13, .medium)).foregroundStyle(look.soft)
            } else {
                Text("If your top row controls media, hold Fn or Globe with the function key.")
                    .font(.round(13, .medium)).foregroundStyle(look.soft)
            }
            VStack(alignment: .leading, spacing: panel ? 5 : 9) {
                HStack {
                    Text("Macro commands").font(.round(15, .bold))
                    Spacer()
                    if !copied.isEmpty {
                        Label("Copied " + copied, systemImage: "checkmark.circle.fill")
                            .font(.round(12, .semibold)).foregroundStyle(look.strong)
                    }
                }
                Text("Copy a command for a macro key. Shadow must be running.")
                    .font(.round(panel ? 12 : 13, .medium)).foregroundStyle(look.soft)
                    .fixedSize(horizontal: false, vertical: true)
                HStack(spacing: 8) {
                    ForEach(["Hide", "Show", "Toggle"], id: \.self) { action in
                        Button {
                            let command = PetShortcuts.command(action.lowercased())
                            guard !command.isEmpty else { return }
                            NSPasteboard.general.clearContents()
                            if NSPasteboard.general.setString(command, forType: .string) {
                                copied = action
                            }
                        } label: {
                            Label(action, systemImage: "doc.on.doc")
                        }
                        .press(Press(kind: .pale, height: 32, side: 8, size: 13, wide: true))
                        .accessibilityLabel("Copy " + action + " command")
                        .help("Copy " + action + " command for this application")
                    }
                }
            }
            Spacer(minLength: 0)
        }
        .foregroundStyle(look.ink)
        .padding(.horizontal, panel ? 17 : 28).frame(maxWidth: 860)
        .padding(.top, AppPages.head + 5).padding(.bottom, panel ? AppPages.foot + 9 : 22)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onChange(of: draft) { _, _ in warning = nil }
    }

    private var first: some View {
        BindingEditor(title: "Primary", chord: $draft.primary, enabled: $draft.primaryOn,
                      standard: .standard, unavailable: keys.conflicts.contains(1) && draft.primary == keys.settings.primary)
    }
    private var second: some View {
        BindingEditor(title: "Alternate", chord: $draft.secondary, enabled: $draft.secondaryOn,
                      standard: .secondary, unavailable: keys.conflicts.contains(2) && draft.secondary == keys.settings.secondary)
    }
}

private struct BindingEditor: View {
    let title: String
    @Binding var chord: HotKeyChord
    @Binding var enabled: Bool
    let standard: HotKeyChord
    let unavailable: Bool
    @Environment(\.look) private var look

    var body: some View {
        VStack(spacing: 10) {
            HStack(spacing: 8) {
                Toggle(title, isOn: $enabled).toggleStyle(.switch).controlSize(.small)
                    .tint(look.strong).font(.round(15, .bold)).fixedSize()
                Spacer(minLength: 2)
                if unavailable && enabled {
                    Image(systemName: "exclamationmark.triangle.fill")
                        .accessibilityLabel("Unavailable").help("This shortcut is unavailable. Choose another.")
                }
                Text(enabled ? chord.title : "Off").font(.round(16, .heavy)).lineLimit(1)
                Button { chord = standard; enabled = true } label: { Image(systemName: "arrow.counterclockwise") }
                    .press(.disc(26, size: 12)).help("Restore " + standard.title)
                    .accessibilityLabel("Restore " + title.lowercased() + " to " + standard.title)
            }
            HStack {
                Text("Key").font(.round(13, .semibold)).foregroundStyle(look.soft)
                Menu {
                    keys(HotKeyChord.functionKeys.prefix(12))
                    Menu("F13 to F20") { keys(HotKeyChord.functionKeys.dropFirst(12)) }
                    Divider()
                    Menu("Letters") { keys(HotKeyChord.letters[...]) }
                    Menu("Numbers") { keys(HotKeyChord.numbers[...]) }
                } label: {
                    Text(HotKeyChord.keyName(chord.keyCode)).font(.round(14, .bold))
                }
                .menuStyle(.button).accessibilityLabel(title + " key")
                .accessibilityValue(HotKeyChord.keyName(chord.keyCode))
            }.disabled(!enabled)
            HStack(spacing: 6) {
                ForEach(HotKeyChord.options, id: \.flag) { item in
                    let on = chord.modifiers & item.flag != 0
                    Button {
                        chord = HotKeyChord(keyCode: chord.keyCode, modifiers: chord.modifiers ^ item.flag)
                    } label: {
                        Text(item.glyph + " " + shortName(item.name))
                            .font(.round(13, .bold)).lineLimit(1).minimumScaleFactor(0.85)
                    }
                    .press(Press(kind: on ? .strong : .pale, height: 30, side: 4, size: 13, wide: true))
                    .accessibilityLabel(title + " " + item.name).accessibilityValue(on ? "On" : "Off")
                    .help(item.name)
                }
            }.disabled(!enabled)
        }
        .padding(13)
        .environment(\.look, look.onCard)
        .frame(maxWidth: .infinity)
        .background(look.card, in: RoundedRectangle(cornerRadius: 19))
    }

    private func shortName(_ name: String) -> String {
        switch name {
        case "Command": return "Cmd"
        case "Option": return "Opt"
        case "Control": return "Ctrl"
        default: return name
        }
    }

    @ViewBuilder private func keys(_ codes: ArraySlice<UInt32>) -> some View {
        ForEach(codes, id: \.self) { code in
            Button {
                chord = HotKeyChord(keyCode: code, modifiers: chord.modifiers)
            } label: {
                if chord.keyCode == code { Label(HotKeyChord.keyName(code), systemImage: "checkmark") }
                else { Text(HotKeyChord.keyName(code)) }
            }
        }
    }
}
