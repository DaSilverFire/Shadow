import SwiftUI

struct DeskLinkStyle: ButtonStyle {
    @Environment(\.look) private var look
    @State private var over = false

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .foregroundStyle(look.ink)
            .padding(.horizontal, 6)
            .background(
                configuration.isPressed ? look.paleLit : over ? look.pale : .clear,
                in: RoundedRectangle(cornerRadius: 12, style: .continuous)
            )
            .contentShape(Rectangle())
            .onHover { over = $0 }
    }
}

struct ReactionSettings: View {
    @ObservedObject var prefs: Preferences
    @Environment(\.look) private var look
    let model: CatModel
    var openSounds: () -> Void
    @State private var choosingBeats = false
    @State private var adjustingOutput = false

    var body: some View {
        VStack(spacing: 0) {
            option("Typing", "Steps away from text fields", "keyboard", $prefs.typing)
                .help("Taps along and moves clear. Shadow never stores keys or text.")
            Divider()
            HStack(spacing:8) {
                option("Music", "Beat reactions", "music.note", $prefs.music)
                Button("Beats") { choosingBeats = true }
                    .press(Press(kind:.bare,height:30,side:8,size:13))
                    .accessibilityLabel("Beats for music and games")
                    .help("Choose a music player, browser or rhythm game")
                    .sheet(isPresented: $choosingBeats) {
                        RhythmSettings(prefs:prefs,model:model)
                    }
            }
            Divider()
            option("Battery", "Reacts to power and low battery", "battery.75percent", $prefs.power)
            Divider()
            option("Little tricks", "Yawns, dreams and plays", "sparkles", $prefs.tricks)
            Divider()
            option("Gestures", "Follows trackpad gestures", "hand.draw", $prefs.gestures)
            Divider()
            HStack(spacing: 8) {
                option("Sounds", "Voices & FX", "waveform", $prefs.sound).help(
                    prefs.movement.sounds)
                Button("Library", action: openSounds)
                    .press(Press(kind: .bare, height: 30, side: 6, size: 13))
                    .accessibilityLabel("Sound library").help("Replace a sound or change its volume")
                volume
            }
        }
        .toggleStyle(.switch)
        .controlSize(.small)
        .tint(look.strong)
    }

    private func option(_ name: String, _ note: String, _ symbol: String, _ value: Binding<Bool>)
        -> some View
    {
        Toggle(isOn: value) {
            HStack(spacing: 12) {
                Image(systemName: symbol).font(.system(size: 17, weight: .semibold))
                    .foregroundStyle(look.strong).frame(width: 26)
                VStack(alignment: .leading, spacing: 1) {
                    Text(name).font(.round(15, .bold))
                    Text(note).font(.round(12.5, .medium)).foregroundStyle(look.soft)
                        .lineLimit(2).minimumScaleFactor(0.83)
                }
                Spacer(minLength: 2)
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .accessibilityLabel(name).accessibilityHint(note)
    }

    private var volume: some View {
        Button {
            adjustingOutput = true
        } label: {
            Image(systemName: prefs.effectVolume > 0 ? "speaker.wave.2.fill" : "speaker.slash")
        }
        .press(.disc(32, size: 14))
        .accessibilityLabel("Effects volume")
        .accessibilityValue(prefs.effectVolume.formatted(.percent.precision(.fractionLength(0))))
        .help("Adjust sound effects and pet voices in Play and on the desktop")
        .popover(isPresented: $adjustingOutput) {
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Text("Effects volume").font(.round(16, .bold))
                    Spacer()
                    Text(prefs.effectVolume.formatted(.percent.precision(.fractionLength(0))))
                        .monospacedDigit()
                }
                Slider(value: $prefs.effectVolume, in: 0...1) { Text("Effects volume") }.labelsHidden()
                Toggle("Sounds in Play and on the desktop", isOn: $prefs.sound)
            }
            .padding(18).frame(width: 292)
        }
    }
}
