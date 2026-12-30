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
    private enum Topic: String, CaseIterable {
        case motion = "Motion", cursor = "Cursor", reactions = "Reactions", apps = "Apps"
        var icon: String {
            switch self {
            case .motion: return "figure.walk"
            case .cursor: return "cursorarrow"
            case .reactions: return "heart"
            case .apps: return "macwindow"
            }
        }
    }
    private enum Detail: Equatable {
        case dot, moves, macPointer, edges, sight, updates, exceptions, drawing, soundLibrary, shortcuts, game(GameSettings.Page)
    }
    @State private var topic: Topic
    @State private var detail: Detail?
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

    init(place: AppPages.Place, prefs: Preferences, album: CatAlbum, sounds: Soundboard, running: Bool) {
        self.place = place
        self.prefs = prefs
        self.album = album
        self.sounds = sounds
        self.running = running
        _topic = State(initialValue: place == .panel ? .motion : .cursor)
    }

    var body: some View {
        Group {
            if place == .window { wide } else { narrow }
        }
        .disabled(detail != nil)
        .accessibilityHidden(detail != nil)
        .opacity(detail == nil || detail == .exceptions ? 1 : 0)
        .background(look.page)
        .overlay {
            if place == .window && (detail == .dot || detail == .macPointer || detail == .updates) {
                RoomWall(look: look, innerWidth: detail == .macPointer ? 552 : detail == .dot ? 516 : 452).equatable()
            }
        }
        .overlay {
            let panel = place == .panel
            switch detail {
            case .game(let page):
                GameSettings(
                    prefs: prefs, model: album.model, panel: panel, running: running,
                    crosshair: { detail = .sight }, close: { detail = nil }, page: page)
            case .updates: UpdatePage(panel: panel, close: { detail = nil })
            case .moves:
                MovePractice(prefs:prefs,album:album,panel:panel,running:running,close:{detail = nil})
            case .macPointer:
                MacPointerColors(prefs:prefs,panel:panel,close:{detail = nil})
            case .shortcuts:
                ShortcutPage(keys: .shared, panel: panel, close: { detail = nil })
            case .soundLibrary:
                SoundLibraryPage(prefs: prefs, sounds: sounds, panel: panel, close: { detail = nil })
            case .drawing:
                DrawingStudio(prefs: prefs, album: album, panel: panel, running: running, close: { detail = nil })
            case .edges:
                EdgeEditor(
                    prefs: prefs, model: album.model, panel: panel, running: running,
                    close: { detail = nil })
            case .sight:
                SightEditor(prefs: prefs, model: album.model, panel: panel, close: { detail = nil })
            case .dot: DotEditor(prefs: prefs, panel: panel, close: { detail = nil })
            case .exceptions: AppList(prefs: prefs, place: place, close: { detail = nil })
            case nil: EmptyView()
            }
        }
    }

    static func rate(_ x: Double) -> String { x.formatted(.number.precision(.fractionLength(0...2))) + "×" }
    static func wait(_ x: Double) -> String {
        let (minutes, seconds) = Int(x.rounded()).quotientAndRemainder(dividingBy: 60)
        if minutes == 0 { return "\(seconds) sec" }
        return seconds == 0 ? "\(minutes) min" : "\(minutes)m \(seconds)s"
    }

    // The window keeps motion and the pet visible while the inspector changes.
    // In the panel, Motion is another destination in the same keyboard group.
    private var wide: some View {
        GeometryReader { g in
            let size = g.size
            let plan = Plan(size)
            let available = plan.top + 4 * plan.row + 3 * plan.space + 60
            let start = max(64.0, plan.top - 138)
            ZStack(alignment: .topLeading) {
                if let theme=prefs.pointerTheme {
                    VStack(spacing:16) {
                        CursorDesk(theme:theme,size:prefs.themeSize)
                        HStack {
                            Button("Show pet") { prefs.pointerTheme=nil }
                                .press(Press(kind:.bare,height:44,side:14,size:15))
                            Spacer()
                            PauseButton(prefs:prefs,quiet:true,height:44)
                        }
                    }
                    .frame(width:plan.column,height:available-start).padding(.leading,plan.left).padding(.top,start)
                } else {
                motionDesk(width: plan.column, height: plan.top - start, words: plan.words)
                    .offset(x: plan.left, y: start)
                portrait(size: size, paws: plan.paws(prefs.size))
                VStack(spacing: 16) {
                    motionGroup(height: (4 * plan.row + 3 * plan.space) / 5)
                    HStack {
                        reset
                        Spacer()
                        PauseButton(prefs: prefs, quiet: true, height: 44)
                    }
                }
                .frame(width: plan.column).padding(.top, plan.top).padding(.leading, plan.left)
                .accessibilityElement(children: .contain).accessibilityLabel("Size and movement")
                }
                inspector(compact: false)
                    .frame(width: plan.column, height: available - start, alignment: .top)
                    .padding(.leading, plan.left + plan.column + plan.gap)
                    .padding(.top, start)
                UpdateButton(panel: false) { detail = .updates }
                    .padding(.leading, 98).frame(height: AppPages.head)
            }
        }
    }

    private var narrow: some View {
        GeometryReader { g in
            ZStack(alignment: .topLeading) {
                if topic == .motion {
                    let x = Bar.knob(prefs.size, in: Self.sizes, width: 344)
                    motionDesk(width: 344, height: 131, words: 148).offset(x: 18, y: 117)
                    portrait(size: g.size, paws: CGPoint(x: 18 + x - Stance.middle * prefs.size, y: 250))
                    motionGroup(height: 46)
                        .frame(width: 344).offset(x: 18, y: 248)
                }
                VStack(spacing: 9) {
                    inspector(compact: true)
                    Spacer(minLength: 0)
                    HStack {
                        UpdateButton(panel: false) { detail = .updates }
                        Spacer()
                        if topic == .motion { reset }
                    }
                }
                .padding(.horizontal, 18).padding(.top, 68).padding(.bottom, AppPages.foot + 14)
            }
        }.frame(width: AppPages.panelWidth, height: AppPages.height(.settings))
    }

    private func portrait(size: CGSize, paws: CGPoint) -> some View {
        LiveCat(
            ground: Playground(
                album: album, sounds: sounds, options: prefs.options, audible: prefs.sound,
                running: running && detail == nil, command: nil, reducedMotion: reduced,
                pointerMode: prefs.pointerMode, reaction: { _ in },
                portrait: CatPortrait(
                    size: prefs.size,
                    paws: UnitPoint(
                        x: paws.x / max(1, size.width), y: paws.y / max(1, size.height)),
                    asleep: !prefs.enabled),
                outline: look.dark)
        )
        .allowsHitTesting(false)
    }

    private func motionDesk(width: Double, height: Double, words: Double) -> some View {
        ZStack(alignment: .leading) {
            DeskScene(look: look, scene: prefs.playScene).equatable()
            VStack(alignment: .leading, spacing: 3) {
                Text.tight(prefs.displayName, by: 0.8).font(.round(35, .heavy))
                    .foregroundStyle(look.dark ? look.strong : look.ink)
                    .minimumScaleFactor(0.45).accessibilityAddTraits(.isHeader)
                Text(prefs.status).font(.round(14)).foregroundStyle(look.soft)
                    .lineLimit(2).minimumScaleFactor(0.8)
            }
            .lineLimit(1).frame(width: words - 13, alignment: .leading)
            .padding(.leading, 15)
            .accessibilityElement(children: .contain).accessibilitySortPriority(2)
        }
        .frame(width: width, height: height)
        .clipShape(UnevenRoundedRectangle(topLeadingRadius: 22, topTrailingRadius: 22))
    }

    private func motionGroup(height: Double) -> some View {
        VStack(spacing: 0) { motion(height: height) }
            .environment(\.look, look.onCard)
            .background(
                look.card, in: UnevenRoundedRectangle(bottomLeadingRadius: 22, bottomTrailingRadius: 22))
    }

    @ViewBuilder private func inspector(compact: Bool) -> some View {
        let topics: [Topic] = compact ? Topic.allCases : [.cursor, .reactions, .apps]
        VStack(spacing: compact ? 10 : 14) {
            PetSegments(
                title: "Settings", items: topics, selection: $topic, label: \.rawValue,
                icon: { compact ? nil : $0.icon }, height: 32)
            if topic != .motion {
                Group {
                    switch topic {
                    case .motion: EmptyView()
                    case .cursor: cursorSettings
                    case .reactions:
                        VStack(spacing: 0) {
                            ReactionSettings(prefs: prefs, model: album.model, openSounds: { detail = .soundLibrary })
                            Divider()
                            settingsLink("Drawing tools", prefs.drawingMode.summary,
                                         icon: "paintbrush.pointed.fill", target: .drawing)
                                .frame(height: compact ? 49 : 50)
                        }
                    case .apps: appSettings
                    }
                }
                .padding(.horizontal, compact ? 15 : 16).padding(.vertical, 10)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .top)
                .background(look.card, in: RoundedRectangle(cornerRadius: 22, style: .continuous))
                .environment(\.look, look.onCard)
            }
        }
    }

    private var pointerDescription: String {
        if prefs.pointerTheme != nil {
            return prefs.cursorAvailable ? "Just your cursor. The theme follows text, links, resizing and busy states." : "The system cursor is active here."
        }
        if prefs.cursorOnly && !prefs.cursorAvailable {
            return "The arrow stays visible here. Your pet walks beside it."
        }
        switch prefs.pointerMode {
        case 2: return "Your pet follows the pointer. The dot shows exactly where you click."
        case 1: return "Your pet stays at the dot, even when you move quickly."
        default: return "Keep the system pointer in view. Your pet follows beside it."
        }
    }

    private var cursorSettings: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack {
                Text("Pointer").font(.round(18,.heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button { detail = .macPointer } label: {
                    Text("Mac colors")
                }
                .press(Press(height:28,side:9,size:13))
                .help("Match pointer colors in macOS Accessibility settings")
                Button {
                    prefs.living.tab = .cursor
                    prefs.living.roomOpen=true
                    prefs.page = .studio
                } label:{Text("Trails & clicks")}
                .press(Press(height:28,side:10,size:13))
            }
            Pointers(mode: $prefs.cursorChoice, height: 34).padding(.vertical, 8)
            Text(pointerDescription).font(.round(13.5, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true).padding(.bottom, 6)
            if prefs.pointerTheme != nil {
                ScrollView { PointerThemes(panel:place == .panel,prefs:prefs).padding(.vertical,2) }
            } else {
            settingsLink(
                "Cursor dot", "Shape, colors and typing cursor", icon: "circle.inset.filled", target: .dot)
            Divider()
            settingsLink("Try moves", "Drag, roll and stumble", icon: "hand.draw", target: .moves)
            Divider()
            settingsLink(
                "Edges", "Peeks, sprints and returns", icon: "rectangle.leadinghalf.inset.filled",
                target: .edges)
            Divider()
            settingsLink(
                "Crosshair", prefs.gameSight.enabled ? "On in games" : "Fixed aim point in games",
                icon: "scope", target: .sight)
            }
        }
    }

    private var appSettings: some View {
        VStack(alignment: .leading, spacing: 0) {
            settingsLink(
                "Games & Apps", "Current behavior · " + prefs.gameMode.title,
                icon: "display.2", target: .game(.behavior))
            Divider()
            settingsLink(
                "Free Roam", "Toys and tricks on another display", icon: "pawprint", target: .game(.roam))
            Divider()
            settingsLink(
                "Follow apps", "Pick which cursors to follow", icon: "cursorarrow.motionlines",
                target: .game(.apps))
            Divider()
            settingsLink(
                "Game list", "Include games Shadow missed", icon: "gamecontroller", target: .game(.list))
            Divider()
            settingsLink(
                "Make way in apps…", "Hide your pet in specific apps", icon: "eye.slash",
                target: .exceptions)
            Divider()
            settingsLink("Pet shortcuts", PetShortcuts.shared.settings.title, icon: "keyboard", target: .shortcuts)
            Divider()
            LoginItemRow(item: .shared)
        }
    }

    private func settingsLink(_ title: String, _ summary: String, icon: String, target: Detail) -> some View
    {
        Button {
            detail = target
        } label: {
            HStack(spacing: 12) {
                Group {
                    if target == .dot {
                        DotSample(style: prefs.dotStyle, scale: 1.45)
                    } else {
                        Image(systemName: icon).font(.system(size: 19, weight: .semibold))
                            .foregroundStyle(look.strong)
                    }
                }
                .frame(width: 29, height: 29)
                VStack(alignment: .leading, spacing: 2) {
                    Text(title).font(.round(15.5, .bold))
                    Text(summary).font(.round(13, .medium)).foregroundStyle(look.soft)
                        .minimumScaleFactor(0.84).lineLimit(2)
                }
                Spacer(minLength: 4)
                Image(systemName: "chevron.right").font(.system(size: 12, weight: .bold)).foregroundStyle(
                    look.soft)
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
            .contentShape(Rectangle())
        }
        .buttonStyle(DeskLinkStyle())
        .accessibilityLabel(title).accessibilityValue(summary)
    }

    @ViewBuilder private func motion(height: Double) -> some View {
        Bar(
            name: "Pet size", said: SizeGuide.pet.label(prefs.size),
            value: $prefs.size, range: Self.sizes, step: 2, height: height, grouped: true)
        Bar(
            name: "Animation speed", said: Self.rate(prefs.activeSpeed), value: $prefs.activeSpeed,
            range: 0.5...2,
            step: 0.05, height: height, grouped: true)
        Bar(
            name: "Mouse sensitivity", said: "\(Int((prefs.activeSensitivity * 100).rounded()))%",
            value: $prefs.activeSensitivity,
            range: 0.45...2.25, step: 0.05, height: height, grouped: true)
        Bar(
            name: "Sit after", said: "\(Int(prefs.activeDelay)) sec",
            spoken: prefs.activeDelay == 1 ? "1 second" : "\(Int(prefs.activeDelay)) seconds",
            value: $prefs.activeDelay,
            range: 1...60, step: 1, height: height, grouped: true
        )
        .help("How long \(prefs.displayName) stands after the mouse stops.")
        Bar(
            name: "Sleep after", said: Self.wait(prefs.activeNap),
            spoken: "\(Int(prefs.activeNap)) seconds", value: $prefs.activeNap,
            range: PetMotion.naps(after: prefs.activeDelay), step: 5, height: height, grouped: true
        )
        .help("Total time from the last mouse movement until sleep, including the time spent standing.")
    }
    private var reset: some View {
        Button("Reset motion") { prefs.resetMotion() }.press(
            Press(height: place == .panel ? 36 : 44, side: 15, size: 15)
        )
            .help("Restore size, animation speed, sensitivity and rest times")
    }
}

/// How he and the pointer go together.
private struct Pointers: View {
    @Binding var mode: Int32
    let height: Double
    @Environment(\.look) private var look
    private static let names: [Int32: String] = [2: "Pet cursor", 1: "Pinned", 0: "Beside", 3: "Cursor only"]
    var body: some View {
        Choice(name: "Pointer", items: [2, 1, 0, 3], chosen: $mode, words: { Self.names[$0]! }) {
            item, chosen, lit, focused in
            let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
            ZStack {
                Text(Self.names[item]!).font(.round(13, .bold)).hidden()
                Text(Self.names[item]!).font(.round(13, chosen ? .bold : .semibold))
            }
            .lineLimit(1).minimumScaleFactor(0.78).foregroundStyle(chosen ? look.onStrong : look.ink)
            .padding(.horizontal, 2)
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
            if prefs.exclusions.isEmpty {
                VStack(spacing: 10) {
                    BookShelf().frame(width: 140, height: 82)
                    Text("No apps selected").font(.round(15, .bold))
                }
                .frame(maxWidth: .infinity).padding(.vertical, 18)
            } else {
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
