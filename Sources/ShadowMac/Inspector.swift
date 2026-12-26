import ShadowCore
import SwiftUI

/// What he stands on in the sprite sheet: the page itself, or something to judge him by.
enum Backdrop: Int, CaseIterable {
    case page, paper, ink, tiles
    var label: String {
        switch self {
        case .page: return "Page"
        case .paper: return "Light"
        case .ink: return "Dark"
        case .tiles: return "Transparency"
        }
    }
    static let light = SIMD3(0.955, 0.943, 0.913), night = SIMD3(0.138, 0.135, 0.161)
    /// For words that lie on it.
    func look(on page: Look) -> Look {
        switch self {
        case .page, .tiles: return page
        case .paper: return Look(eye: page.eye, dark: false)
        case .ink: return Look(eye: page.eye, dark: true)
        }
    }
}

/// The inspector advances one cell per callback, even when a macOS window
/// resize runs long. An inspection pass must never jump over a pose.
final class Transport: ObservableObject {
    @Published var clip = Clip.walk
    @Published var heading = 4
    @Published var index = 0
    @Published var speed = 1.0
    @Published var playing = true
    @Published var backdrop = Backdrop.page
    @Published var overview = false
    private var shown = false
    private var met = false
    private var timer: Timer?
    deinit { timer?.invalidate() }
    func visible(_ on: Bool) {
        // Whatever was set before anyone saw it, he first stands on his own page.
        if on, !met {
            met = true
            backdrop = .page
        }
        shown = on
        run()
    }
    func choose(_ item: Clip) {
        guard clip != item else { return }
        heading = Compass.wrapped((heading + item.stride / 2) / item.stride * item.stride)
        index = 0
        clip = item
        run()
    }
    func toggle() {
        playing.toggle()
        run()
    }
    func setSpeed(_ x: Double) {
        speed = x
        run()
    }
    func seek(_ i: Int) {
        playing = false
        index = min(max(0, i), clip.count - 1)
        run()
    }
    func step(_ amount: Int) { seek((index + amount + clip.count) % clip.count) }
    func turn(_ amount: Int) { heading = Compass.wrapped(heading + amount * clip.stride) }
    func switchView() {
        overview.toggle()
        if overview { seek(index) }
    }
    private func run() {
        timer?.invalidate()
        timer = nil
        guard playing, shown else { return }
        let frameTime = clip.seconds / Double(clip.count) / speed
        let clock = Timer(timeInterval: max(frameTime, 1.0 / 120), repeats: true) { [weak self] _ in
            guard let self else { return }
            self.index = (self.index + 1) % self.clip.count
        }
        clock.tolerance = min(0.002, frameTime * 0.08)
        clock.fireDate = Date(timeIntervalSinceNow: frameTime)
        RunLoop.main.add(clock, forMode: .common)
        timer = clock
    }
}

/// Where he looks, in words that VoiceOver can read out.
private func facing(_ heading: Int) -> String { Compass.labels[heading] }

#if DEBUG || SHADOW_AUDIT
struct Inspector: View {
    let place: AppPages.Place
    let album: CatAlbum
    @ObservedObject var player: Transport
    var running: Bool
    @State private var speeds = false
    @State private var list = false
    @FocusState private var turning: Bool
    @Environment(\.look) private var look

    var body: some View {
        Group {
            if place == .window { wide } else { narrow }
        }
        .disabled(list)
        .background(look.page)
        .overlay {
            if speeds {
                // A click anywhere else puts it away, and so does Escape.
                Button("Close") { speeds = false }.keyboardShortcut(.cancelAction).opacity(0)
                    .accessibilityHidden(true)
                Color.clear.contentShape(Rectangle()).onTapGesture { speeds = false }
                    .accessibilityHidden(true)
            }
        }
        .overlay(alignment: .bottomTrailing) {
            if speeds {
                // Over the strip of pictures, as high as that is.
                Speeds(player: player, height: place == .window ? 62 : 59) { speeds = false }
                    .padding(.trailing, place == .window ? 24 : 10).padding(
                        .bottom, place == .window ? 78 : 132)
            }
        }
        .overlay {
            if list {
                Card(title: "Performances", place: place, close: { list = false }) {
                    ClipBrowser(album: album, selected: player.clip) {
                        player.choose($0)
                        list = false
                    }
                    .equatable().padding(.horizontal, -10)
                }
            }
        }
        .background { keys }
        .onAppear { player.visible(running) }
        .onChange(of: running) { _, value in player.visible(value) }
        .onDisappear { player.visible(false) }
    }
    /// Up and down take the next performance, whatever has the keyboard.
    private var keys: some View {
        HStack {
            Button("Previous performance") { choose(-1) }.keyboardShortcut(.upArrow, modifiers: [])
            Button("Next performance") { choose(1) }.keyboardShortcut(.downArrow, modifiers: [])
        }.opacity(0).allowsHitTesting(false).accessibilityHidden(true)
    }
    private func choose(_ by: Int) {
        let all = Clip.shelf.flatMap(\.1)
        guard let i = all.firstIndex(of: player.clip), all.indices.contains(i + by) else { return }
        player.choose(all[i + by])
    }

    // ---- In the window --------------------------------------------------------------------
    private var wide: some View {
        GeometryReader { g in
            let side = min(260, max(208, g.size.width * 0.21))
            HStack(alignment: .top, spacing: 30) {
                ClipBrowser(album: album, selected: player.clip, choose: player.choose)
                    .equatable().padding(8).frame(width: side)
                    .background(RoundedRectangle(cornerRadius: 24, style: .continuous).fill(look.pale))
                    .padding(.top, 22)
                VStack(spacing: 0) {
                    if player.overview {
                        SheetOverview(album: album, player: player, wide: true).padding(.top, 22)
                    } else {
                        Viewer(album: album, player: player, wide: true, turning: $turning)
                        Filmstrip(album: album, player: player, side: 58).padding(.top, 10)
                    }
                    controls.padding(.top, 14)
                }
            }
            .padding(.top, AppPages.head).padding(.horizontal, 24).padding(.bottom, 24)
        }
    }
    // ---- In the panel ---------------------------------------------------------------------
    private var narrow: some View {
        VStack(spacing: 0) {
            if player.overview {
                SheetOverview(album: album, player: player, wide: false) { list = true }.padding(
                    .horizontal, 14)
            } else {
                Viewer(album: album, player: player, wide: false, turning: $turning) { list = true }
                    .padding(.horizontal, 12)
                Filmstrip(album: album, player: player, side: 55).padding(.top, 6)
            }
            controls.padding(.horizontal, 22).padding(.top, 14).padding(.bottom, 14)
        }
        .padding(.top, 58).padding(.bottom, AppPages.foot).frame(height: AppPages.height(.sheet))
    }

    private var controls: some View {
        HStack(spacing: place == .window ? 14 : 8) {
            HStack(spacing: 4) {
                Button {
                    player.step(-1)
                } label: {
                    Image(systemName: "backward.end.fill")
                }
                .press(Press(kind: .bare, height: 34, size: 15, circle: true))
                // On the turntable these keys turn him.
                .keyboardShortcut(turning ? nil : KeyboardShortcut(.leftArrow, modifiers: []))
                .help("Previous picture (←)").accessibilityLabel("Previous picture")
                Button {
                    player.toggle()
                } label: {
                    Image(systemName: player.playing ? "pause.fill" : "play.fill")
                }
                .press(Press(kind: .strong, height: 40, size: 15, circle: true)).keyboardShortcut(
                    .space, modifiers: []
                )
                .help(player.playing ? "Pause (Space)" : "Play (Space)").accessibilityLabel(
                    player.playing ? "Pause" : "Play")
                Button {
                    player.step(1)
                } label: {
                    Image(systemName: "forward.end.fill")
                }
                .press(Press(kind: .bare, height: 34, size: 15, circle: true))
                .keyboardShortcut(turning ? nil : KeyboardShortcut(.rightArrow, modifiers: []))
                .help("Next picture (→)").accessibilityLabel("Next picture")
            }
            Slide(
                name: "Picture", said: "\(player.index + 1) of \(player.clip.count)",
                value: Binding(get: { Double(player.index) }, set: { player.seek(Int($0.rounded())) }),
                range: 0...Double(player.clip.count - 1), step: 1)
            Text("\(player.index + 1) of \(player.clip.count)").monospacedDigit().foregroundStyle(look.soft)
                .fixedSize()
                .frame(minWidth: place == .window ? 78 : 66, alignment: .trailing).accessibilityHidden(true)
            Button(CompanionSettings.rate(player.speed)) { speeds.toggle() }
                .press(Press(kind: .bare, height: 34, side: 9, size: 15, on: speeds)).fixedSize()
                .help("Preview speed").accessibilityLabel("Preview speed").accessibilityValue(
                    CompanionSettings.rate(player.speed))
        }
        .font(.round(15)).foregroundStyle(look.ink).frame(height: 40)
    }
}

/// Everything he performs, in groups.
private struct ClipBrowser: View {
    @ObservedObject var album: CatAlbum
    let selected: Clip
    let choose: (Clip) -> Void
    @Environment(\.look) private var look
    var body: some View {
        ScrollViewReader { reader in
            ScrollView(.vertical, showsIndicators: false) {
                LazyVStack(alignment: .leading, spacing: 0) {
                    ForEach(Clip.shelf, id: \.0) { name, items in
                        Text(name).font(.round(13.5, .heavy)).foregroundStyle(look.soft).padding(
                            .leading, 14
                        )
                        .frame(height: 32).accessibilityAddTraits(.isHeader)
                        ForEach(items) { clip in
                            Button {
                                choose(clip)
                            } label: {
                                HStack(spacing: 6) {
                                    CatPicture(album: album, clip: clip, heading: 4, index: clip.poster)
                                        .frame(width: 42, height: 42)
                                    Text(album.model.label(clip))
                                    Spacer(minLength: 0)
                                }
                            }
                            .press(
                                Press(
                                    kind: .bare, height: 40, side: 6, size: 15,
                                    weight: clip == selected ? .heavy : .semibold, wide: true,
                                    on: clip == selected, corner: 12)
                            )
                            .help(
                                clip.seconds.formatted(.number.precision(.fractionLength(2))) + " seconds"
                            )
                            .accessibilityAddTraits(clip == selected ? .isSelected : []).id(clip)
                        }
                    }
                }
            }
            .accessibilityLabel("Performances")
            .onAppear { reader.scrollTo(selected, anchor: .center) }
            .onChange(of: selected) { _, item in reader.scrollTo(item) }
        }
    }
}
extension ClipBrowser: Equatable {
    static func == (lhs: Self, rhs: Self) -> Bool {
        lhs.selected == rhs.selected && lhs.album === rhs.album
    }
}

/// One picture, large, on a plate that can be turned.
private struct Viewer: View {
    let album: CatAlbum
    @ObservedObject var player: Transport
    let wide: Bool
    var turning: FocusState<Bool>.Binding
    var pick: (() -> Void)?
    @Environment(\.look) private var look
    private var here: Look { player.backdrop.look(on: look) }
    var body: some View {
        ZStack(alignment: .topLeading) {
            GeometryReader { g in
                let size = min(
                    g.size.height * (wide ? 0.70 : 0.64), g.size.width * (wide ? 0.42 : 0.56), 420)
                Turntable(album: album, player: player, size: size, turning: turning)
                    .position(x: g.size.width / 2, y: g.size.height - size * (wide ? 0.31 : 0.29) - 4)
            }
            HStack(alignment: .top) {
                VStack(alignment: .leading, spacing: 2) {
                    ClipName(album: album, clip: player.clip, size: wide ? 28 : 22, pick: pick)
                    Text(
                        "\(player.clip.count) pictures in \(player.clip.seconds.formatted(.number.precision(.fractionLength(2)))) s"
                    )
                    .font(.round(wide ? 15 : 14)).foregroundStyle(here.soft)
                }
                Spacer(minLength: 0)
                Backdrops(player: player, side: wide ? 24 : 22)
            }
            .foregroundStyle(here.ink).padding(
                .horizontal, player.backdrop == .page && wide ? 0 : wide ? 16 : 12
            )
            .padding(.top, wide ? (player.backdrop == .page ? 4 : 12) : 4)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background { Ground(backdrop: player.backdrop) }
        .padding(.top, wide ? 22 : 0)
        .environment(\.look, here).environment(\.colorScheme, here.dark ? .dark : .light)
    }
}

/// What he performs. In the panel it is the way to the others as well.
private struct ClipName: View {
    let album: CatAlbum
    let clip: Clip
    let size: Double
    let pick: (() -> Void)?
    @Environment(\.look) private var look
    var body: some View {
        if let pick {
            Button(action: pick) {
                HStack(spacing: 7) {
                    Text(album.model.label(clip))
                    Image(systemName: "chevron.down").font(.system(size: 13, weight: .bold))
                }
            }
            .press(Press(kind: .bare, height: 36, side: 10, size: size, weight: .heavy)).fixedSize()
            .padding(.leading, -10)
            .help("Choose a performance").accessibilityLabel(album.model.label(clip) + ", choose a performance")
        } else {
            Text(album.model.label(clip)).font(.round(size, .heavy)).foregroundStyle(look.ink).lineLimit(1)
                .minimumScaleFactor(0.7)
                .accessibilityAddTraits(.isHeader)
        }
    }
}

/// What is behind him. Nothing at all on the page's own colour.
private struct Ground: View {
    let backdrop: Backdrop
    @Environment(\.look) private var look
    var body: some View {
        if backdrop != .page {
            RoundedRectangle(cornerRadius: 24, style: .continuous).fill(Look.tone(tone))
                .overlay {
                    if backdrop == .tiles {
                        tiles.clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
                    }
                }
                .accessibilityHidden(true)
        }
    }
    private var tone: SIMD3<Double> {
        switch backdrop {
        case .paper: return Backdrop.light
        case .ink: return Backdrop.night
        default: return look.dark ? SIMD3(repeating: 0.17) : .one
        }
    }
    private var tiles: some View {
        Canvas { context, size in
            var path = Path()
            for y in 0...Int(size.height / 15) {
                for x in 0...Int(size.width / 15) where (x + y) % 2 == 0 {
                    path.addRect(CGRect(x: Double(x) * 15, y: Double(y) * 15, width: 15, height: 15))
                }
            }
            context.fill(path, with: .color(.gray.opacity(0.16)))
        }
    }
}

private struct Backdrops: View {
    @ObservedObject var player: Transport
    let side: Double
    @Environment(\.look) private var look
    var body: some View {
        HStack(spacing: 6) {
            Choice(
                name: "Backdrop", items: Backdrop.allCases, chosen: $player.backdrop,
                words: { $0.label + " background" }, help: { $0.label + " background" }
            ) {
                item, chosen, lit, focused in
                ZStack {
                    switch item {
                    case .page: Circle().fill(look.page)
                    case .paper: Circle().fill(Look.tone(Backdrop.light))
                    case .ink: Circle().fill(Look.tone(Backdrop.night))
                    case .tiles:
                        Circle().fill(.white)
                        Image(systemName: "checkerboard.rectangle").font(.system(size: 12)).foregroundStyle(
                            Look.tone(Look.soot))
                    }
                }
                .frame(width: side - 6, height: side - 6)
                .overlay(Circle().strokeBorder(look.ink.opacity(0.28), lineWidth: 1))
                .padding(3)
                .overlay(
                    Circle().strokeBorder(look.strong.opacity(chosen ? 1 : lit ? 0.45 : 0), lineWidth: 2)
                )
                .overlay(FocusRing(on: focused, gap: 1)).frame(width: side + 4, height: 28)
            }
            Button {
                player.switchView()
            } label: {
                Image(systemName: "square.grid.3x3")
            }
            .press(Press(kind: .bare, height: 30, size: 15, weight: .semibold, circle: true))
            .help("Show all pictures").accessibilityLabel("Show all pictures")
        }
    }
}

/// One moment, as large as there is room. Drawn when it is needed, as an album would soon be
/// full of these, and without his pale line where the page is light.
private struct LargePicture: View {
    @ObservedObject var album: CatAlbum
    let clip: Clip
    let heading: Int
    let index: Int
    let outline: Bool
    @Environment(\.displayScale) private var scale
    var body: some View {
        GeometryReader { g in
            if let image = CatRenderer.shared?.still(
                album.model, clip, phase: clip.phase(index), yaw: -Double(heading) * .pi / 16,
                side: Int((g.size.width * scale).rounded()), outline: outline || !album.model.hasPaleLine)
            {
                Image(decorative: image, scale: scale).frame(width: g.size.width, height: g.size.height)
            }
        }.allowsHitTesting(false)
    }
}

/// Take the knob round, or push the plate to the side, and he turns with it.
private struct Turntable: View {
    let album: CatAlbum
    @ObservedObject var player: Transport
    let size: Double
    var turning: FocusState<Bool>.Binding
    @State private var lit = false
    @State private var from: Int?
    @State private var keyed = false
    @Environment(\.look) private var look
    @Environment(\.isEnabled) private var enabled
    @Environment(\.accessibilityReduceMotion) private var reduced
    private func settle(_ heading: Double) {
        let stride = Double(player.clip.stride)
        let next = Compass.wrapped(Int((heading / stride).rounded() * stride))
        if next != player.heading { player.heading = next }
    }
    var body: some View {
        let rx = size * 0.71
        let ry = size * 0.242
        let a = Double(player.heading) * .pi / 16
        let picture = size * 1.54 / 0.9
        ZStack {
            Ellipse().fill(look.pale)
            Ellipse().strokeBorder(lit || from != nil ? look.ink.opacity(0.45) : look.groove, lineWidth: 2)
        }
        .frame(width: 2 * rx, height: 2 * ry)
        .contentShape(Rectangle().inset(by: -8))
        .overlay {
            LargePicture(
                album: album, clip: player.clip, heading: player.heading, index: player.index,
                outline: look.dark
            )
            .frame(width: picture, height: picture).offset(y: picture * (0.5 - sc_pivot_y()) + size * 0.02)
            .accessibilityHidden(true)
        }
        .contentShape(Rectangle())
        .gesture(
            DragGesture(minimumDistance: 2).onChanged { drag in
                if from == nil { from = player.heading }
                // It is held at the front, which goes the way the hand goes.
                settle(Double(from!) - drag.translation.width / 11)
            }.onEnded { _ in from = nil }
        )
        .overlay {
            Circle().fill(lit || from != nil ? look.strongLit : look.strong)
                .frame(width: 20, height: 20).overlay(FocusRing(on: turning.wrappedValue && keyed, gap: 2))
                .scaleEffect(lit || from != nil ? 1.15 : 1).padding(8).contentShape(Circle())
                .offset(x: -sin(a) * rx, y: cos(a) * ry)
                .gesture(
                    DragGesture(minimumDistance: 0, coordinateSpace: .named("plate")).onChanged { drag in
                        from = player.heading
                        settle(atan2(-(drag.location.x - rx) / rx, (drag.location.y - ry) / ry) * 16 / .pi)
                    }.onEnded { _ in from = nil })
        }
        .coordinateSpace(.named("plate"))
        .onHover { lit = $0 }.animation(reduced ? nil : .easeOut(duration: 0.12), value: lit)
        .focusable(enabled).focused(turning).focusEffectDisabled()
        .onChange(of: turning.wrappedValue) { _, on in keyed = on && Keys.down }
        .onMoveCommand { way in
            keyed = true
            switch way {
            case .left: player.turn(1)
            case .right: player.turn(-1)
            default: break
            }
        }
        .help("Drag to turn")
        .accessibilityRepresentation {
            let stride = Double(player.clip.stride)
            Slider(
                value: Binding(get: { Double(player.heading) }, set: { settle($0) }), in: 0...(32 - stride),
                step: stride
            ) {
                Text(album.model.label(player.clip) + " facing")
            }.accessibilityValue(facing(player.heading))
        }
    }
}

private struct Speeds: View {
    @ObservedObject var player: Transport
    let height: Double
    let close: () -> Void
    @Environment(\.look) private var look
    var body: some View {
        Choice(
            name: "Preview speed", items: [0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0],
            chosen: Binding(
                get: { player.speed },
                set: {
                    player.setSpeed($0)
                    close()
                }), words: CompanionSettings.rate
        ) { speed, chosen, lit, focused in
            Text(CompanionSettings.rate(speed)).font(.round(14.5, chosen ? .bold : .semibold))
                .foregroundStyle(chosen ? look.onStrong : look.ink).frame(width: 48, height: 32)
                .background(Capsule().fill(chosen ? look.strong : look.ink.opacity(lit ? 0.12 : 0)))
                .overlay(FocusRing(on: focused, gap: 1))
        }
        .padding(.horizontal, 12).frame(height: height)
        .background(
            RoundedRectangle(cornerRadius: 20, style: .continuous).fill(look.card)
                .shadow(color: .black.opacity(look.dark ? 0.45 : 0.18), radius: 12, y: 5)
        )
    }
}

/// A literal contact sheet alongside the enlarged view. Row order matches the distributed
/// PNGs. Selecting a picture freezes the transport.
private struct SheetOverview: View {
    let album: CatAlbum
    @ObservedObject var player: Transport
    let wide: Bool
    var pick: (() -> Void)?
    @Environment(\.look) private var look
    private var here: Look { player.backdrop.look(on: look) }
    var body: some View {
        GeometryReader { g in
            // About as large as in a window of the usual size, and more of them in a larger one.
            sheet(columns: wide ? max(8, Int(g.size.width / 84)) : 5)
        }
    }
    private func sheet(columns: Int) -> some View {
        VStack(spacing: 8) {
            HStack(spacing: 6) {
                ClipName(album: album, clip: player.clip, size: wide ? 28 : 22, pick: pick).padding(
                    .leading, wide ? 0 : 8)
                Spacer(minLength: 4)
                HStack(spacing: 0) {
                    Button {
                        player.turn(-1)
                    } label: {
                        Image(systemName: "chevron.left")
                    }
                    .press(Press(kind: .bare, height: 30, size: 13, circle: true)).help(
                        "Previous angle"
                    ).accessibilityLabel("Previous angle")
                    Text(Compass.initials[player.heading]).font(.round(15, .bold)).foregroundStyle(look.ink)
                        .frame(minWidth: 44).accessibilityLabel(facing(player.heading))
                    Button {
                        player.turn(1)
                    } label: {
                        Image(systemName: "chevron.right")
                    }
                    .press(Press(kind: .bare, height: 30, size: 13, circle: true)).help("Next angle")
                    .accessibilityLabel("Next angle")
                }
                Button {
                    player.switchView()
                } label: {
                    Image(systemName: "rectangle.inset.filled")
                }
                .press(Press(kind: .bare, height: 30, size: 15, weight: .semibold, circle: true))
                .help("Return to the selected picture").accessibilityLabel("Single picture")
            }
            .frame(height: 36).padding(.top, wide ? 0 : 4)
            ScrollViewReader { reader in
                ScrollView {
                    LazyVGrid(
                        columns: Array(
                            repeating: GridItem(.flexible(minimum: 33), spacing: 6), count: columns),
                        spacing: 6
                    ) {
                        ForEach(0..<player.clip.count, id: \.self) { i in
                            FrameButton(album: album, player: player, index: i, side: nil).id(i)
                        }
                    }.padding(10)
                }
                .background {
                    if player.backdrop == .page {
                        RoundedRectangle(cornerRadius: 24, style: .continuous).fill(look.pale)
                    } else {
                        Ground(backdrop: player.backdrop)
                    }
                }
                .clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
                .environment(\.look, here).environment(\.colorScheme, here.dark ? .dark : .light)
                .onAppear { reader.scrollTo(player.index, anchor: .center) }
                .onChange(of: player.index) { _, i in
                    if !player.playing || i % columns == 0 { reader.scrollTo(i) }
                }
                .onChange(of: player.clip) { _, _ in reader.scrollTo(player.index, anchor: .center) }
            }
        }
    }
}

private struct Filmstrip: View {
    let album: CatAlbum
    @ObservedObject var player: Transport
    let side: Double
    var body: some View {
        GeometryReader { geometry in
            ScrollViewReader { reader in
                ScrollView(.horizontal, showsIndicators: false) {
                    LazyHStack(spacing: 5) {
                        ForEach(0..<player.clip.count, id: \.self) { i in
                            FrameButton(album: album, player: player, index: i, side: side).id(i)
                        }
                    }.padding(.horizontal, 4)
                }
                .onChange(of: player.index) { _, i in
                    let page = max(1, Int((geometry.size.width - 8) / (side + 5)))
                    if !player.playing {
                        reader.scrollTo(i, anchor: .center)
                    } else if i % page == 0 {
                        reader.scrollTo(i, anchor: .leading)
                    }
                }
                .onAppear { reader.scrollTo(player.index, anchor: player.playing ? .leading : .center) }
                .onChange(of: player.clip) { _, _ in
                    DispatchQueue.main.async { reader.scrollTo(player.index, anchor: .center) }
                }
                .onChange(of: geometry.size.width) { _, _ in reader.scrollTo(player.index, anchor: .center)
                }
                .onChange(of: player.playing) { _, active in
                    if !active { reader.scrollTo(player.index, anchor: .center) }
                }
            }
        }.frame(height: side + 4)
    }
}

private struct FrameButton: View {
    let album: CatAlbum
    let player: Transport
    let index: Int
    /// In the strip they are this wide. In the grid they take what there is, and have numbers.
    let side: Double?
    let selected: Bool
    @State private var lit = false
    @Environment(\.look) private var look
    init(album: CatAlbum, player: Transport, index: Int, side: Double?) {
        self.album = album
        self.player = player
        self.index = index
        self.side = side
        selected = index == player.index
    }
    var body: some View {
        let shape = RoundedRectangle(cornerRadius: 12, style: .continuous)
        Button {
            player.seek(index)
        } label: {
            VStack(spacing: 0) {
                CatPicture(album: album, clip: player.clip, heading: player.heading, index: index)
                    .aspectRatio(1, contentMode: .fit).frame(
                        width: side.map { CGFloat($0) }, height: side.map { CGFloat($0) })
                if side == nil {
                    Text("\(index + 1)").monospacedDigit().font(.round(12.5)).foregroundStyle(
                        selected ? look.ink : look.soft
                    ).padding(.bottom, 5)
                }
            }
            .background(shape.fill(selected ? look.full : lit ? look.pale : .clear))
            .overlay(shape.strokeBorder(selected ? look.strong : .clear, lineWidth: 2))
            .contentShape(shape)
        }
        .buttonStyle(.plain).focusable(false).onHover { lit = $0 }
        .accessibilityLabel("Picture \(index + 1)").accessibilityAddTraits(selected ? .isSelected : [])
    }
}
#endif
