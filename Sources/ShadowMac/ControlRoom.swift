import AppKit
import ShadowCore
import SwiftUI
import UniformTypeIdentifiers

struct CompanionSettings: View {
    let place: AppPages.Place
    @ObservedObject var prefs: Preferences
    let album: CatAlbum
    let sounds: Soundboard
    let running: Bool
    @State private var apps = false
    @State private var editingDot = false
    @State private var editingSight = false
    @State private var editingEdges = false
    @State private var editingUpdates = false
    @State private var editingGames = false
    @State private var adjustingOutput = false
    private var editing: Bool { editingDot || editingSight || editingEdges || editingUpdates || editingGames }
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced

    static let sizes = SizeGuide.pet.range

    /// Where everything goes in a window of this size. The rows of both sides are on one line.
    struct Plan {
        let left: Double
        let column: Double
        let gap = 22.0
        let row: Double
        let space: Double
        /// Where the first row begins. The largest cat fits between that and the page's names.
        let top: Double
        init(_ size: CGSize) {
            let wide = min(size.width - 72, 1000)
            left = (size.width - wide) / 2
            column = (wide - gap) / 2
            row = min(58, max(48, 52 + (size.height - 541) * 0.1))
            space = min(14, max(10, 12 + (size.height - 541) * 0.05))
            top = 186 + (size.height - 541) * (size.height > 541 ? 0.45 : 0.25)
        }
        private func knob(_ size: Double) -> Double {
            left + Bar.knob(size, in: CompanionSettings.sizes, width: column)
        }
        /// For his name. He may be very small, and then he stands right behind it.
        var words: Double { knob(CompanionSettings.sizes.lowerBound) - left - 10 }
        /// Where his forepaws stand: on the size slider, with the rest of him over its knob.
        func paws(_ size: Double) -> CGPoint {
            CGPoint(x: max(left + words + 8 + 0.08 * size, knob(size) - Stance.middle * size), y: top + 3)
        }
    }

    var body: some View {
        Group {
            if place == .window { wide } else { narrow }
        }
        .disabled(apps || editing)
        .accessibilityHidden(apps || editing)
        .opacity(editing ? 0 : 1)
        .background(look.page)
        .overlay {
            if editingGames {
                GameSettings(prefs: prefs, model: album.model, panel: place == .panel, running: running,
                    crosshair: {
                        editingGames = false
                        editingSight = true
                    }, close: { editingGames = false })
            } else if editingUpdates {
                UpdatePage(panel: place == .panel, close: { editingUpdates = false })
            } else if editingEdges {
                EdgeEditor(prefs:prefs, model:album.model, panel:place == .panel,
                           running:running, close:{ editingEdges = false })
            } else if editingSight {
                SightEditor(prefs:prefs, model:album.model, panel:place == .panel, close:{ editingSight = false })
            } else if editingDot {
                DotEditor(prefs: prefs, panel: place == .panel, close: { editingDot = false })
            } else if apps {
                AppList(prefs: prefs, place: place, close: { apps = false })
            }
        }
    }
    static func rate(_ x: Double) -> String { x.formatted(.number.precision(.fractionLength(0...2))) + "×" }
    static func wait(_ x: Double) -> String {
        let (minutes, seconds) = Int(x.rounded()).quotientAndRemainder(dividingBy: 60)
        if minutes == 0 { return "\(seconds) sec" }
        return seconds == 0 ? "\(minutes) min" : "\(minutes)m \(seconds)s"
    }

    // ---- In the window --------------------------------------------------------------------
    private var wide: some View {
        GeometryReader { g in
            let size = CGSize(width: max(1, g.size.width), height: max(1, g.size.height))
            let plan = Plan(size)
            let paws = plan.paws(prefs.size)
            ZStack(alignment: .topLeading) {
                VStack(alignment: .leading, spacing: 0) {
                    Text.tight(prefs.displayName, by: 1).font(.round(46, .heavy))
                        .foregroundStyle(look.dark ? look.strong : look.ink)
                        .minimumScaleFactor(0.4).accessibilityAddTraits(.isHeader)
                    Text(prefs.status).font(.round(17)).foregroundStyle(look.ink).minimumScaleFactor(0.7)
                        .padding(.leading, 2)
                }
                .lineLimit(1)
                .frame(width: plan.words, height: plan.top - 14, alignment: .bottomLeading)
                .padding(.leading, plan.left + 1).accessibilityElement(children: .contain)
                .accessibilitySortPriority(2)
                LiveCat(
                    ground: Playground(
                        album: album, sounds: sounds, options: prefs.options, audible: prefs.sound,
                        running: running && !editing,
                        command: nil, reducedMotion: reduced, pointerMode: prefs.pointerMode,
                        reaction: { _ in },
                        portrait: CatPortrait(
                            size: prefs.size,
                            paws: UnitPoint(x: paws.x / size.width, y: paws.y / size.height),
                            asleep: !prefs.enabled),
                        outline: look.dark))
                HStack(alignment: .top, spacing: plan.gap) {
                    VStack(alignment: .leading, spacing: 8) {
                        motion(height: (4 * plan.row + 3 * plan.space - 32) / 5)
                        HStack {
                            reset
                            Spacer()
                            dotButton
                        }.padding(.top, 8)
                    }
                    .padding(.top, plan.top).frame(width: plan.column)
                    .accessibilityElement(children: .contain).accessibilityLabel("Size and movement")
                    VStack(alignment: .leading, spacing: 0) {
                        VStack(alignment: .leading, spacing: 0) {
                            pointer(height: 44)
                            excuse.padding(.top, 4).padding(.leading, 4)
                            Spacer(minLength: 0)
                            heading.padding(.bottom, 8)
                        }.frame(height: excused ? 117:104).padding(.top, plan.top - (excused ? 117:104))
                        VStack(alignment: .leading, spacing: plan.space) {
                            interests(height: plan.row, gap: plan.space)
                            manners(height: plan.row, gap: plan.space)
                            HStack {
                                makeWay
                                Spacer()
                                PauseButton(prefs: prefs, height: 44)
                            }.padding(.top, 16 - plan.space)
                        }
                    }
                    .frame(width: plan.column)
                    .accessibilityElement(children: .contain).accessibilityLabel("Pointer and habits")
                }
                .padding(.leading, plan.left)
                UpdateButton(panel: false) { editingUpdates = true }
                    .padding(.leading, 98).frame(height: AppPages.head)
            }
        }
    }

    // ---- In the panel ---------------------------------------------------------------------
    private var narrow: some View {
        // One line more when the arrow can't be hidden, and every row gives a little for it.
        let row = excused ? 31.0 : 34
        return VStack(alignment: .leading, spacing: 6) {
            pointer(height: 34)
            excuse.padding(.leading, 4)
            motion(height: row)
            HStack {
                heading
                Spacer()
                dotButton
            }
            interests(height: row, gap: 6)
            manners(height: row, gap: 6)
            HStack {
                Button("Make way in apps…") { apps = true }.press(.pill())
                Spacer(minLength: 0)
                UpdateButton(panel: true) { editingUpdates = true }
                Spacer(minLength: 0)
                Button("Reset motion") { prefs.resetMotion() }.press(.pill())
                    .help("Restore size, animation speed, sensitivity and rest times")
            }.padding(.top, 3)
            Spacer(minLength: 0)
        }
        .padding(.horizontal, 18).padding(.top, 63).padding(.bottom, AppPages.foot)
        .frame(height: AppPages.height(.settings))
    }

    // ---- The parts ------------------------------------------------------------------------
    private func pointer(height: Double) -> some View {
        Pointers(mode: $prefs.pointerMode, height: height)
            .help(
                "Pet cursor hides the arrow and keeps your pet’s paws at your pointer, with a little give. A small dot marks where you click. Pinned has no give. Beside arrow keeps the system cursor."
            )
    }
    private var excused: Bool { prefs.cursorOnly && !prefs.cursorAvailable }
    @ViewBuilder private var excuse: some View {
        if excused {
            Text("The arrow has to stay visible here. \(prefs.displayName) keeps beside it.").font(.round(13))
                .foregroundStyle(look.ink)
                .lineLimit(1).minimumScaleFactor(0.8)
        }
    }
    @ViewBuilder private func motion(height: Double) -> some View {
        Bar(
            name: "Pet size", said: SizeGuide.pet.label(prefs.size),
            value: $prefs.size, range: Self.sizes, step: 2, height: height)
        Bar(
            name: "Animation speed", said: Self.rate(prefs.activeSpeed), value: $prefs.activeSpeed, range: 0.5...2,
            step: 0.05, height: height)
        Bar(
            name: "Mouse sensitivity", said: "\(Int((prefs.activeSensitivity * 100).rounded()))%",
            value: $prefs.activeSensitivity,
            range: 0.45...2.25, step: 0.05, height: height)
        Bar(
            name: "Sit after", said: "\(Int(prefs.activeDelay)) sec",
            spoken: prefs.activeDelay == 1 ? "1 second" : "\(Int(prefs.activeDelay)) seconds", value: $prefs.activeDelay,
            range: 1...60, step: 1, height: height
        )
        .help("How long \(prefs.displayName) stands after the mouse stops.")
        Bar(
            name: "Sleep after", said: Self.wait(prefs.activeNap),
            spoken: "\(Int(prefs.activeNap)) seconds", value: $prefs.activeNap,
            range: PetMotion.naps(after: prefs.activeDelay), step: 5, height: height
        )
        .help("Total time from the last mouse movement until sleep, including the time spent standing.")
    }
    private var dotButton: some View {
        Button { editingDot = true } label: {
            HStack(spacing: 7) {
                DotSample(style: prefs.dotStyle, scale: 1.45)
                    .frame(width: 24, height: 24)
                Text("Cursor dot")
            }
        }
        .press(Press(kind:.pale,height:place == .panel ? 27:44,side:place == .panel ? 7:12,size:place == .panel ? 14:15))
        .help("Customize the dot and text pointer")
    }
    private var heading: some View {
        HStack(spacing:6) {
            Button { editingSight = true } label: {
                HStack(spacing:5) {
                    Image(systemName:"scope")
                    Text("Crosshair").lineLimit(1).minimumScaleFactor(0.85)
                }
            }
            .press(Press(height:place == .panel ? 27:32,side:place == .panel ? 5:10,size:14,wide:true,on:prefs.gameSight.enabled))
            .help("Place a stationary crosshair in games")
            Button { editingEdges = true } label: {
                HStack(spacing:5) {
                    Image(systemName:"rectangle.leadinghalf.inset.filled")
                    Text("Edges")
                }
            }
            .press(Press(height:place == .panel ? 27:32,side:9,size:14,wide:place != .panel))
            .help("Set up peeking, reaching, and greetings when your pet comes back")
        }
    }
    private func interests(height: Double, gap: Double) -> some View {
        VStack(spacing: gap) {
            HStack(spacing: gap) {
                Toggle("Typing", isOn: $prefs.typing)
                    .help(
                        "Walks clear of the text field and taps along. Uses a count of presses, never the keys or text."
                    )
                Toggle("Music", isOn: $prefs.music)
                    .help("Bobs along while a music app, video player or browser is playing something.")
            }
            HStack(spacing: gap) {
                Toggle("Battery", isOn: $prefs.power)
                    .help(
                        "Jumps for joy when you plug in the charger, and gets tired when the battery is low."
                    )
                Toggle("Little tricks", isOn: $prefs.tricks)
                    .help("An occasional yawn, tail chase, pounce or dream bubble during sleep.")
            }
        }.toggleStyle(Tile(height: height))
    }
    @ViewBuilder private func manners(height: Double, gap: Double) -> some View {
        Group {
            HStack(spacing: gap) {
                Toggle("Gestures", isOn: $prefs.gestures)
                    .help(
                        "Goes along with your fingers when you pinch, twist or swipe on the trackpad."
                    )
                HStack(spacing: 4) {
                    Toggle("Sounds", isOn: $prefs.sound).toggleStyle(Tile(height:height,tight:true)).help(prefs.movement.sounds)
                    Button { adjustingOutput = true } label: {
                        Image(systemName: prefs.effectVolume > 0 ? "speaker.wave.2.fill" : "speaker.slash")
                    }
                    .press(.disc(min(height, 36), size: 15))
                    .accessibilityLabel("Effects volume")
                    .accessibilityValue(prefs.effectVolume.formatted(.percent.precision(.fractionLength(0))))
                    .help("Adjust sound effects and pet voices in Play and on the desktop")
                    .popover(isPresented: $adjustingOutput) {
                        VStack(alignment: .leading, spacing: 12) {
                            HStack {
                                Text("Effects volume").font(.round(17, .bold))
                                Spacer()
                                Text(prefs.effectVolume.formatted(.percent.precision(.fractionLength(0))))
                                    .monospacedDigit()
                            }
                            Slider(value: $prefs.effectVolume, in: 0...1) { Text("Effects volume") }
                                .labelsHidden()
                            Toggle("Sounds in Play and on the desktop", isOn: $prefs.sound)
                                .toggleStyle(.switch).controlSize(.small)
                        }.padding(18).frame(width: 292)
                    }
                }
            }
            Button { editingGames = true } label: {
                HStack(spacing: 8) {
                    Image(systemName: "display.2").accessibilityHidden(true)
                    Text("Games & Apps")
                    Spacer(minLength: 4)
                    Text(prefs.gameMode.title).foregroundStyle(look.soft)
                    Image(systemName: "chevron.right").font(.system(size: 12, weight: .bold))
                        .accessibilityHidden(true)
                }.lineLimit(1).minimumScaleFactor(0.8)
            }
            .press(Press(height: height, side: 18, size: 16, weight: .semibold, wide: true,
                         corner: min(18, height * 0.45)))
            .accessibilityLabel("Games & Apps").accessibilityValue(prefs.gameMode.title)
            .help("Set up Free Roam, follow a pointer or stay still as a crosshair.")
        }.toggleStyle(Tile(height: height))
    }
    private var makeWay: some View { Button("Make way in apps…") { apps = true }.press(.pale()) }
    private var reset: some View {
        Button("Reset motion") { prefs.resetMotion() }.press(.pale())
            .help("Restore size, animation speed, sensitivity and rest times")
    }
}

/// How he and the pointer go together.
private struct Pointers: View {
    @Binding var mode: Int32
    let height: Double
    @Environment(\.look) private var look
    private static let names: [Int32: String] = [2: "Pet cursor", 1: "Pinned", 0: "Beside arrow"]
    var body: some View {
        Choice(name: "Pointer", items: [2, 1, 0], chosen: $mode, words: { Self.names[$0]! }) {
            item, chosen, lit, focused in
            let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
            ZStack {
                Text(Self.names[item]!).font(.round(16, .bold)).hidden()
                Text(Self.names[item]!).font(.round(16, chosen ? .bold : .semibold))
            }
            .lineLimit(1).fixedSize().foregroundStyle(chosen ? look.onStrong : look.ink)
            .frame(maxWidth: .infinity).frame(height: height)
            .background(shape.fill(chosen ? look.strong : lit ? look.pale : .clear))
            .overlay(FocusRing(on: focused, corner: 15, gap: 1.5))
        }
        .padding(4).background(RoundedRectangle(cornerRadius: 18, style: .continuous).fill(look.pale))
    }
}

private struct AppRow: View {
    let name: String
    let remove: () -> Void
    @Environment(\.look) private var look
    var body: some View {
        HStack {
            Text(name).font(.round(15)).lineLimit(1)
            Spacer()
            Button(action: remove) { Image(systemName: "minus") }
                .press(Press(kind: .bare, height: 28, size: 13, circle: true)).help("Remove")
                .accessibilityLabel("Remove " + name)
        }
        .padding(.leading, 14).padding(.trailing, 6).frame(height: 38)
        .background(RoundedRectangle(cornerRadius: 13, style: .continuous).fill(look.pale))
    }
}

/// The apps he leaves the pointer to.
private struct AppList: View {
    @ObservedObject var prefs: Preferences
    let place: AppPages.Place
    let close: () -> Void
    @State private var error = ""
    var body: some View {
        Card(title: "Make way in apps", place: place, width: 420, close: close) {
            Text(
                "Your pet leaves the pointer alone in these apps. This takes priority over the setting in games."
            )
            .font(.round(14, .medium)).opacity(0.85).fixedSize(horizontal: false, vertical: true)
            ScrollView {
                VStack(spacing: 6) {
                    ForEach(
                        prefs.exclusions.keys.sorted {
                            name($0).localizedStandardCompare(name($1)) == .orderedAscending
                        }, id: \.self
                    ) { id in
                        AppRow(name: name(id)) { prefs.exclusions.removeValue(forKey: id) }
                    }
                }
            }
            .scrollBounceBehavior(.basedOnSize).frame(height: 170).padding(.vertical, 14)
            .overlay {
                if prefs.exclusions.isEmpty { Text("No apps added").font(.round(15)).opacity(0.75) }
            }
            if !error.isEmpty { Text(error).font(.round(13.5)).padding(.bottom, 10) }
            Button("Add app…") { choose() }.press(Press(kind: .strong, height: 40))
        }
    }
    private func name(_ id: String) -> String { prefs.exclusions[id] ?? id }
    private func choose() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = false
        panel.allowedContentTypes = [.applicationBundle]
        panel.directoryURL = URL(fileURLWithPath: "/Applications")
        panel.allowsMultipleSelection = true
        panel.prompt = "Add"
        guard panel.runModal() == .OK else { return }
        error = ""
        for url in panel.urls {
            guard let id = Bundle(url: url)?.bundleIdentifier, id != Bundle.main.bundleIdentifier else {
                error = "Pick another app with a bundle identifier."
                continue
            }
            prefs.exclusions[id] = url.deletingPathExtension().lastPathComponent
        }
    }
}
