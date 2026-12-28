import AppKit
import ShadowCore
import SwiftUI

struct RoamSettingsPage: View {
    @ObservedObject var prefs: Preferences
    let model: CatModel
    let panel: Bool
    let running: Bool
    @State private var request: RoamDemo?
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced

    var body: some View {
        if panel {
            VStack(spacing: 8) {
                sample.frame(height: 122)
                actions
                switches
                explanation
            }
        } else {
            HStack(alignment: .top, spacing: 20) {
                VStack(spacing: 11) {
                    sample.frame(height: 222)
                    actions
                }.frame(maxWidth: .infinity)
                VStack(alignment: .leading, spacing: 14) {
                    switches
                    explanation
                }.frame(width: 300)
            }.frame(minHeight: 300, alignment: .top)
        }
    }
    private var sample: some View {
        RoamPreview(
            pet: model, settings: prefs.roaming, running: running,
            tricks: prefs.tricks, request: request
        )
        .clipShape(RoundedRectangle(cornerRadius: 17, style: .continuous))
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Free Roam preview")
        .accessibilityHint("An example spare screen. Try the actions below.")
    }
    private var actions: some View {
        HStack(spacing: 5) {
            tryButton("Jump", SCRoamJump)
                .disabled(!prefs.roaming.windows)
            tryButton("Toy", SCRoamChase)
                .contextMenu {
                    ForEach(PlayItem.allCases) { item in
                        Button(item.title(model.movement)) {
                            request = RoamDemo(SCRoamChase, toy: item)
                        }
                    }
                }
                .help("Try a random Play toy. Right-click to pick one.")
                .disabled(!prefs.roaming.play || !prefs.tricks)
            tryButton(model.movement.canine ? "Ball" : "Yarn", SCRoamToss, toy: .ball)
                .disabled(!prefs.roaming.play || !prefs.tricks)
            tryButton("Hide", SCRoamDive)
                .disabled(!prefs.roaming.wallpaper || !prefs.tricks)
            Button("Act") { request = RoamDemo(SCRoamWatch, meme: 0) }
                .press(Press(height: 32, side: 4, size: 14, wide: true))
                .contextMenu {
                    ForEach(RoamMeme.all.filter { $0.family == model.movement }) { act in
                        Button(act.title) { request = RoamDemo(SCRoamWatch, meme: act.id) }
                    }
                }
                .help("Try the next Free Roam act. Right-click to choose one. No set needed.")
                .accessibilityHint("Try the next Free Roam act in the preview")
                .disabled(!prefs.roaming.memes || !prefs.tricks)
        }.disabled(reduced || !prefs.roaming.enabled)
    }
    private func tryButton(_ label: String, _ move: SCRoamMove, toy: PlayItem? = nil) -> some View {
        Button(label) { request = RoamDemo(move, toy: toy) }
            .press(Press(height: 32, side: 4, size: 14, wide: true))
            .accessibilityHint("Try this in the preview")
    }
    private var switches: some View {
        VStack(spacing: panel ? 0 : 4) {
            Toggle("Full-screen apps", isOn: $prefs.roaming.fullscreen)
                .help("Make room for full-screen apps. Video stays clear until a pause is confirmed or full screen ends.")
            Toggle("Roam the whole screen", isOn: $prefs.roaming.enabled)
                .help("Turn this off to watch quietly from one spot.")
            Toggle("Jump onto windows", isOn: $prefs.roaming.windows)
                .disabled(!prefs.roaming.enabled)
                .help("Land on visible window tops using only their positions and sizes.")
            Toggle("Bring Play toys", isOn: $prefs.roaming.play)
                .disabled(!prefs.roaming.enabled || !prefs.tricks)
                .help("Pick from every Play toy in a different order each time.")
            Toggle("Hide in the wallpaper", isOn: $prefs.roaming.wallpaper)
                .disabled(!prefs.roaming.enabled || !prefs.tricks)
                .help("A little fold appears in the overlay. Your wallpaper stays untouched.")
            Toggle("Play Free Roam acts", isOn: $prefs.roaming.memes)
                .disabled(!prefs.roaming.enabled || !prefs.tricks)
                .help("Occasional antics on a spare screen. Each movement family has its own set.")
        }.toggleStyle(ExtraCursorToggle())
            .padding(.horizontal, 12).padding(.vertical, panel ? 5 : 10)
            .background(look.card, in: RoundedRectangle(cornerRadius: 16, style: .continuous))
            .environment(\.look, look.onCard)
    }
    private var explanation: some View {
        Text(hint).font(.round(panel ? 13 : 14, .medium)).foregroundStyle(look.soft)
            .fixedSize(horizontal: false, vertical: true).frame(maxWidth: .infinity, alignment: .leading)
    }
    private var hint: String {
        if reduced { return "Reduce Motion keeps your pet watching quietly." }
        if !prefs.roaming.enabled {
            return "Your pet watches from one spot on a spare display or waits offscreen."
        }
        if !prefs.tricks { return "Turn on Little tricks in Settings for toys, acts and wallpaper hiding." }
        if prefs.gameMode != .away {
            return "Select Free Roam in Behavior to use this in games. A crosshair stays still."
        }
        if !prefs.roaming.fullscreen {
            return "Games and custom cursors start Free Roam. On one display, your pet waits offscreen."
        }
        return
            "Games, full-screen apps and custom cursors start Free Roam. On one display, your pet waits offscreen."
    }
}
