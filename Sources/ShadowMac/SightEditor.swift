import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// Calibration uses the same art as the live panel. Nothing is placed on
/// another app while the user is adjusting the sight in Settings.
struct SightEditor: View {
    enum Page: String, CaseIterable {
        case design = "Design"
        case position = "Position"
        case games = "Games"
    }
    @ObservedObject var prefs: Preferences
    let model: CatModel
    let panel: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    @State private var page = Page.design
    @State private var error = ""
    @State private var art: CGImage?
    @State private var touched = false
    @FocusState private var mapFocus: Bool

    private var sight: GameSight { prefs.gameSight }
    private var style: GameSight { sight.appearance }
    private func fraction(_ horizontal: Bool) -> Binding<Double> {
        Binding(
            get: { (horizontal ? sight.x : sight.y) * 100 },
            set: {
                if horizontal { prefs.gameSight.x = $0 / 100 } else { prefs.gameSight.y = $0 / 100 }
            })
    }
    private func pct(_ n: Double) -> String {
        (n * 100).formatted(.number.precision(.fractionLength(0...1))) + "%"
    }
    private func center() {
        var n = sight
        n.x = 0.5
        n.y = 0.5
        prefs.gameSight = n
    }

    var body: some View {
        VStack(spacing: panel ? 9 : 16) {
            HStack(spacing: 10) {
                Text("Game crosshair").font(.round(panel ? 19 : 24, .heavy)).accessibilityAddTraits(
                    .isHeader)
                Spacer(minLength: 2)
                Toggle("In games", isOn: $prefs.gameSight.enabled)
                    .labelsHidden().toggleStyle(.switch).tint(.green).accessibilityLabel(
                        "Game crosshair enabled"
                    )
                    .help("Only show a fixed mark when a game is in front")
                Button("Done", action: close).press(Press(kind: .strong, height: 36, side: 16, size: 15))
                    .keyboardShortcut(.defaultAction)
            }
            if panel {
                map.frame(height: 132)
                readout
                picker
            } else {
                HStack(alignment: .top, spacing: 20) {
                    VStack(spacing: 10) {
                        map.frame(height: 207)
                        readout
                        help
                    }.frame(maxWidth: .infinity)
                    picker.frame(width: 346)
                }
            }
            if panel { help }
        }
        .padding(.horizontal, panel ? 18 : 28)
        .frame(maxWidth: 850)
        .padding(.top, AppPages.head + 5)
        .padding(.bottom, panel ? AppPages.foot + 8 : 16)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .foregroundStyle(look.ink)
        .task(id: style) { art = style.artwork(model, scale: 2) }
        .onChange(of: ObjectIdentifier(model)) { _, _ in art = style.artwork(model, scale: 2) }
        .onExitCommand(perform: close)
    }

    private var help: some View {
        Text(
            sight.enabled
                ? "Only in games. Your pet stays still and the game keeps its own mouse controls."
                : "Preview only. Turn on the switch to use a fixed crosshair in games."
        )
        .font(.round(panel ? 13 : 14, .medium)).multilineTextAlignment(.leading)
        .frame(maxWidth: .infinity, alignment: .leading).fixedSize(horizontal: false, vertical: true)
    }
    private var readout: some View {
        HStack {
            Text("X \(pct(sight.x))    Y \(pct(sight.y))")
                .monospacedDigit().font(.round(14, .bold))
            Spacer()
            Button {
                center()
            } label: {
                Label("Center", systemImage: "scope")
            }.press(Press(height: 31, side: 11, size: 14))
        }
    }

    private var map: some View {
        GeometryReader { g in
            let p = CGPoint(x: g.size.width * sight.x, y: g.size.height * sight.y)
            ZStack(alignment: .topLeading) {
                SightField()
                if touched || page == .position || mapFocus {
                    Path { path in
                        path.move(to: CGPoint(x: p.x, y: 0))
                        path.addLine(to: CGPoint(x: p.x, y: g.size.height))
                        path.move(to: CGPoint(x: 0, y: p.y))
                        path.addLine(to: CGPoint(x: g.size.width, y: p.y))
                    }.stroke(Color.white.opacity(0.45), style: StrokeStyle(lineWidth: 0.8, dash: [3, 4]))
                }
                if let art {
                    Image(decorative: art, scale: 2).resizable()
                        .frame(width: 2 * sight.radius, height: 2 * sight.radius)
                        .opacity(sight.opacity / 100).position(p)
                }
                if !touched {
                    Label("Drag to position", systemImage: "move.3d")
                        .font(.round(12, .bold)).foregroundStyle(Color.white.opacity(0.93))
                        .padding(.horizontal, 11).padding(.vertical, 6)
                        .background(.black.opacity(0.28), in: Capsule())
                        .frame(
                            maxWidth: .infinity, maxHeight: .infinity,
                            alignment: sight.y > 0.72 && sight.x < 0.5 ? .topLeading : .bottomLeading
                        )
                        .padding(10)
                }
            }
            .frame(width: g.size.width, height: g.size.height)
            .clipShape(RoundedRectangle(cornerRadius: 21, style: .continuous))
            .contentShape(Rectangle())
            .overlay {
                SightPad { point, bounds, down in
                    touched = down
                    if down && !mapFocus { mapFocus = true }
                    var next = sight
                    next.place(point, in: bounds)
                    if prefs.gameSight != next { prefs.gameSight = next }
                }
            }
            .focusable().focused($mapFocus).focusEffectDisabled()
            .overlay(FocusRing(on: mapFocus, corner: 21, gap: 1))
            .onMoveCommand { direction in
                var s = sight
                switch direction {
                case .up: s.y -= 0.0005
                case .down: s.y += 0.0005
                case .left: s.x -= 0.0005
                case .right: s.x += 0.0005
                default: break
                }
                prefs.gameSight = s.safe
            }
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("Game crosshair position")
            .accessibilityValue("Horizontal \(pct(sight.x)), vertical \(pct(sight.y))")
            .help("Click or drag to place the mark. Use the arrow keys to fine-tune.")
        }
    }
    private var picker: some View {
        VStack(spacing: panel ? 7 : 11) {
            PetSegments(
                title: "Crosshair settings", items: Page.allCases, selection: $page, label: \.rawValue,
                height: 28)
            Group {
                switch page {
                case .design:
                    PetSegments(
                        title: "Shape", items: GameSight.Shape.allCases, selection: $prefs.gameSight.shape,
                        label: \.rawValue, height: 28)
                    DyeRow(
                        name: "Color", family: .pointer, tint: $prefs.gameSight.color, picked: {},
                        original: GameSight.original
                    )
                    .frame(height: panel ? 32 : 38)
                    Bar(
                        name: "Size", said: "\(Int(sight.size)) pt", value: $prefs.gameSight.size,
                        range: 14...54, step: 1, height: panel ? 32 : 40)
                    Bar(
                        name: "Opacity", said: "\(Int(sight.opacity))%", value: $prefs.gameSight.opacity,
                        range: 25...100, step: 5, height: panel ? 32 : 40)
                case .position:
                    Bar(
                        name: "Horizontal", said: pct(sight.x), value: fraction(true), range: 0...100,
                        step: 0.1, height: panel ? 34 : 40)
                    Bar(
                        name: "Vertical", said: pct(sight.y), value: fraction(false), range: 0...100,
                        step: 0.1, height: panel ? 34 : 40)
                    if sight.shape == .pet {
                        HStack {
                            Text("Pet side").font(.round(15, .bold))
                            PetSegments(
                                title: "Pet side", items: GameSight.Side.allCases,
                                selection: $prefs.gameSight.side, label: \.rawValue, height: 26)
                        }
                    }
                    Text("Position follows the game window, even on another display.")
                        .font(.round(13, .medium)).frame(maxWidth: .infinity, alignment: .leading)
                        .fixedSize(horizontal: false, vertical: true)
                case .games:
                    gameList
                }
            }
            if !panel && page != .games {
                Button("Reset crosshair") {
                    var next = GameSight()
                    next.enabled = sight.enabled
                    next.games = sight.games
                    prefs.gameSight = next
                }.press(Press(height: 34, side: 14, size: 14))
            }
        }
        .frame(maxWidth: .infinity, minHeight: panel ? 192 : 268, alignment: .top)
    }
    private var gameList: some View {
        VStack(spacing: 6) {
            Text(
                error.isEmpty
                    ? "Most games are detected automatically. Add a game here if it’s missed. Excluded apps stay hidden."
                    : error
            )
            .font(.round(13, .medium)).frame(maxWidth: .infinity, alignment: .leading).fixedSize(
                horizontal: false, vertical: true)
            ScrollView {
                ForEach(sight.games.keys.sorted(), id: \.self) { id in
                    HStack {
                        Text(sight.games[id] ?? id).font(.round(14, .bold)).lineLimit(1)
                        Spacer()
                        Button {
                            prefs.gameSight.games.removeValue(forKey: id)
                        } label: {
                            Image(systemName: "xmark")
                        }.press(.disc(24, size: 11)).accessibilityLabel("Remove \(sight.games[id] ?? id)")
                    }
                }
            }.frame(height: panel ? 47 : 96).scrollBounceBehavior(.basedOnSize)
            Button("Add game…", action: choose).press(Press(height: 34, side: 15, size: 14))
        }
    }
    private func choose() {
        let p = NSOpenPanel()
        p.allowedContentTypes = [.applicationBundle]
        p.directoryURL = URL(fileURLWithPath: "/Applications")
        p.allowsMultipleSelection = true
        p.prompt = "Add"
        guard p.runModal() == .OK else { return }
        error = ""
        for url in p.urls {
            guard let id = Bundle(url: url)?.bundleIdentifier, id != Bundle.main.bundleIdentifier else {
                error = "Choose a game application."
                continue
            }
            prefs.gameSight.games[id] = url.deletingPathExtension().lastPathComponent
        }
    }
}

/// Limit event handling to this rectangle. Both the floating menu panel
/// and the movable settings window need to accept the first drag.
private struct SightPad: NSViewRepresentable {
    var change: (CGPoint, CGSize, Bool) -> Void
    func makeNSView(context: Context) -> Pad {
        let view = Pad(frame: .zero)
        view.setAccessibilityElement(false)
        return view
    }
    func updateNSView(_ view: Pad, context: Context) { view.change = change }
    static func dismantleNSView(_ view: Pad, coordinator: ()) { view.change = nil }
    final class Pad: NSView {
        var change: ((CGPoint, CGSize, Bool) -> Void)?
        override var isFlipped: Bool { true }
        override var mouseDownCanMoveWindow: Bool { false }
        override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
        private func send(_ event: NSEvent) {
            change?(convert(event.locationInWindow, from: nil), bounds.size, event.type != .leftMouseUp)
        }
        override func mouseDown(with event: NSEvent) { send(event) }
        override func mouseDragged(with event: NSEvent) { send(event) }
        override func mouseUp(with event: NSEvent) { send(event) }
    }
}

/// Quiet, high-contrast calibration field. Drawn once at the current size.
private struct SightField: View {
    var body: some View {
        Canvas { c, size in
            let w = size.width
            let h = size.height
            let rect = CGRect(origin: .zero, size: size)
            c.fill(
                Path(rect),
                with: .linearGradient(
                    Gradient(colors: [
                        Color(red: 0.094, green: 0.106, blue: 0.22),
                        Color(red: 0.245, green: 0.273, blue: 0.465),
                    ]), startPoint: .zero, endPoint: CGPoint(x: 0, y: h)))
            for i in 0...16 {
                for j in 0...8 {
                    let x = Double(i) * w / 16
                    let y = Double(j) * h / 8
                    c.fill(
                        Path(ellipseIn: CGRect(x: x - 0.7, y: y - 0.7, width: 1.4, height: 1.4)),
                        with: .color(.white.opacity(0.22)))
                }
            }
            for i in 0...1 {
                let depth = Double(i)
                var hills = Path()
                hills.move(to: CGPoint(x: 0, y: h))
                for n in 0...64 {
                    let t = Double(n) / 64
                    let y =
                        0.73 + 0.118 * depth - 0.068 * sin(t * 8 + depth * 3.4) - 0.043
                        * sin(t * 17 + depth * 4)
                    hills.addLine(to: CGPoint(x: w * t, y: h * y))
                }
                hills.addLine(to: CGPoint(x: w, y: h))
                hills.closeSubpath()
                c.fill(
                    hills,
                    with: .color(Color(red: 0.055, green: 0.068, blue: 0.159).opacity(0.38 + 0.34 * depth)))
            }
            let x = 0.86 * w
            let y = 0.23 * h
            c.fill(
                Path(ellipseIn: CGRect(x: x - 10, y: y - 10, width: 20, height: 20)),
                with: .color(Color(red: 1, green: 0.85, blue: 0.54)))
            c.fill(
                Path(ellipseIn: CGRect(x: x - 5, y: y - 13, width: 18, height: 18)),
                with: .color(Color(red: 0.13, green: 0.15, blue: 0.274)))
        }
    }
}
