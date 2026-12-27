import AppKit
import SwiftUI

/// Settings for the foreground game. Changing the preview never moves
/// the system pointer or changes the user's normal desktop choice.
struct GameSettings: View {
    @ObservedObject var prefs: Preferences
    let model: CatModel
    let panel: Bool
    let running: Bool
    let crosshair: () -> Void
    let close: () -> Void
    @Environment(\.look) private var look
    private enum Page: String, CaseIterable {
        case behavior = "Behavior"
        case roam = "Free Roam"
        case apps = "Follow apps"
        case list = "Game list"
    }
    @State private var page = Page.behavior

    var body: some View {
        VStack(spacing: panel ? 9 : 14) {
            HStack(spacing: 10) {
                Text("Games & Apps").font(.round(panel ? 21 : 24, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button("Done", action: close).press(.strong(36)).keyboardShortcut(.defaultAction)
            }
            PetSegments(
                title: "Games and apps", items: Page.allCases, selection: $page,
                label: \.rawValue, height: 30)
            if page == .roam {
                RoamSettingsPage(prefs: prefs, model: model, panel: panel, running: running)
            } else if page == .apps {
                FollowApps(prefs: prefs, model: model, panel: panel)
            } else if page == .list {
                VStack(alignment: .leading, spacing: 12) {
                    Label("Automatic detection is on", systemImage: "gamecontroller")
                        .font(.round(16, .bold))
                    GameList(prefs: prefs, panel: panel, expanded: true)
                }
                .frame(maxWidth: 460, alignment: .leading)
                .frame(minHeight: panel ? 366 : 300, alignment: .top)
            } else {
                if panel {
                    sample.frame(height: 112)
                    options
                    explanation
                } else {
                    HStack(alignment: .top, spacing: 20) {
                        VStack(spacing: 14) {
                            sample.frame(height: 184)
                            explanation
                        }
                        .frame(maxWidth: .infinity)
                        options.frame(width: 334)
                    }
                    .frame(minHeight: 300, alignment: .top)
                }
            }
        }
        .padding(.horizontal, panel ? 18 : 28)
        .frame(maxWidth: 834)
        .padding(.top, AppPages.head + 6)
        .padding(.bottom, panel ? AppPages.foot + 6 : 12)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: panel ? .top : .center)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .foregroundStyle(look.ink)
        .onExitCommand(perform: close)
    }

    private var sample: some View {
        Group {
            if prefs.gameMode == .away {
                RoamPreview(pet: model, settings: prefs.roaming, running: running, tricks: prefs.tricks)
            } else {
                GameSample(model: model, sight: prefs.gameSight, dot: prefs.dotStyle, size: prefs.size)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 19, style: .continuous))
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Game preview")
        .accessibilityValue(prefs.gameMode.detail)
    }

    private var options: some View {
        VStack(spacing: panel ? 5 : 8) {
            Text("Default for games").font(.round(14, .bold)).foregroundStyle(look.soft)
                .frame(maxWidth: .infinity, alignment: .leading)
            ForEach(GameMode.allCases, id: \.self) { mode in
                let picked = prefs.gameMode == mode
                Button {
                    if !picked { prefs.gameMode = mode } else if mode == .away { page = .roam }
                } label: {
                    HStack(spacing: 10) {
                        Image(systemName: mode.symbol).font(.system(size: 17, weight: .semibold))
                            .frame(width: 22).accessibilityHidden(true)
                        VStack(alignment: .leading, spacing: 1) {
                            Text(mode.title).font(.round(15.5, .bold))
                            Text(mode.detail).font(.round(13, .medium)).foregroundStyle(look.soft)
                                .minimumScaleFactor(0.85)
                        }
                        Spacer(minLength: 2)
                        Image(systemName: picked ? "checkmark.circle.fill" : "circle")
                            .font(.system(size: 19, weight: .medium))
                            .foregroundStyle(picked ? look.strong : look.groove)
                            .accessibilityHidden(true)
                    }
                }
                .press(Press(height: panel ? 48 : 65, side: 13, wide: true, on: picked, corner: 16))
                .accessibilityLabel(mode == .away ? "Use Free Roam" : mode.title)
                .accessibilityHint(mode.detail)
                .accessibilityAddTraits(picked ? .isSelected : [])
            }
            Button {
                page = .apps
            } label: {
                HStack(spacing: 10) {
                    Image(systemName: "cursorarrow").frame(width: 22)
                    VStack(alignment: .leading, spacing: 1) {
                        Text("Follow in selected apps").font(.round(15.5, .bold))
                        Text(
                            prefs.followedApps.isEmpty
                                ? "Choose apps…"
                                : (prefs.followedApps.count == 1
                                    ? "1 app" : "\(prefs.followedApps.count) apps")
                        )
                        .font(.round(13, .medium)).foregroundStyle(look.soft)
                    }
                    Spacer()
                    Image(systemName: "chevron.right").font(.system(size: 14, weight: .bold))
                }
            }.press(Press(height: panel ? 50 : 65, side: 13, wide: true, corner: 16))
                .accessibilityLabel("Follow in selected apps")
        }
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Pet behavior in games")
    }

    @ViewBuilder private var explanation: some View {
        VStack(alignment: .leading, spacing: 6) {
            if prefs.gameMode == .crosshair {
                Button("Adjust crosshair…", action: crosshair).press(Press(height: 34, side: 14, size: 14))
            }
            Text(note).font(.round(13.5, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    private var note: String {
        switch prefs.gameMode {
        case .away:
            if !prefs.roaming.fullscreen { return "Free Roam starts for games and custom cursors." }
            return "Free Roam starts for games, full-screen apps and custom cursors."
        case .crosshair:
            return "A fixed mark stays still and silent. Apps in Follow apps use your selection instead."
        }
    }
}

/// The whole line is one target, including the words to the left of the switch.
struct ExtraCursorToggle: ToggleStyle {
    @Environment(\.look) private var look
    @Environment(\.isEnabled) private var enabled
    func makeBody(configuration: Configuration) -> some View {
        Button {
            configuration.isOn.toggle()
        } label: {
            HStack(spacing: 8) {
                configuration.label.font(.round(14, .bold))
                Spacer(minLength: 0)
                Image(systemName: configuration.isOn ? "checkmark.circle.fill" : "circle")
                    .font(.system(size: 18, weight: .medium))
                    .foregroundStyle(configuration.isOn ? look.strong : look.groove)
                    .accessibilityHidden(true)
            }.frame(minHeight: 28).contentShape(Rectangle())
        }
        .buttonStyle(.plain).opacity(enabled ? 1 : 0.52)
        .accessibilityRepresentation {
            Toggle(isOn: configuration.$isOn) { configuration.label }
        }
    }
}

/// A still from the pet renderer travels with the sample pointer. No
/// display link runs here, even if this page is left open while gaming.
struct GameSample: View {
    let model: CatModel
    let sight: GameSight
    let dot: DotStyle
    let size: Double
    var choice: GamePointer? = nil
    @State private var pet: CGImage?
    @State private var mark: CGImage?
    @State private var pointer: CGPoint?
    @Environment(\.accessibilityReduceMotion) private var reduced

    var body: some View {
        GeometryReader { g in
            let w = g.size.width
            let h = g.size.height
            let side = min(h - 12, size * 1.04)
            let sample = pointer ?? CGPoint(x: w * (choice == .game ? 0.41 : 0.5), y: h * 0.58)
            let x = min(w - 22, max(16, sample.x))
            let y = min(h - 20, max(16, sample.y))
            let half = side / 2
            let dx = choice == .dot ? side * 0.47 : side * 0.62
            ZStack(alignment: .topLeading) {
                SightField()
                if choice == nil && sight.enabled {
                    if let mark {
                        let d = min(h - 4, 2 * sight.radius)
                        Image(decorative: mark, scale: 2).resizable().frame(width: d, height: d)
                            .position(x: w * sight.x, y: h * sight.y).opacity(sight.opacity / 100)
                    }
                } else {
                    if choice != nil, let pet {
                        Image(decorative: pet, scale: 2).resizable()
                            .frame(width: side, height: side)
                            .position(
                                x: min(w - half, x + dx), y: min(h - half, max(half, y - side * 0.19))
                            )
                            .animation(reduced ? nil : .easeOut(duration: 0.11), value: pointer)
                    }
                    if choice == .dot {
                        DotSample(style: dot, scale: 1).position(x: x, y: y)
                    } else {
                        Image(systemName: "cursorarrow").font(.system(size: 23, weight: .semibold))
                            .foregroundStyle(.white).shadow(color: .black, radius: 1)
                            .position(x: x + 6, y: y + 9)
                    }
                }
            }
            .frame(width: w, height: h)
            .contentShape(Rectangle())
            .overlay {
                if choice != nil {
                    LocalDragSurface { point, _, _ in pointer = point }
                }
            }
            .onContinuousHover { phase in
                switch phase {
                case .active(let point): if choice != nil { pointer = point }
                case .ended: pointer = nil
                }
            }
        }
        .task(id: ObjectIdentifier(model)) {
            pet = StudioPreview.image(model, clip: .idle, yaw: -0.58, pixels: 320, onDark: true)
            if sight.enabled { mark = sight.artwork(model, scale: 2) }
        }
        .onChange(of: sight.mode) { _, mode in
            pointer = nil
            if mode == .crosshair { mark = sight.artwork(model, scale: 2) }
        }
    }
}
