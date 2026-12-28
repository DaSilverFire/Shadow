import SwiftUI

/// The same grid changes the current pet on the home page or just the filter in the library.
enum FamilyDestination {
    case pets, library
    var all: String { self == .pets ? "All pets" : "All families" }
}

struct FamilyAnchor: PreferenceKey {
    static var defaultValue: Anchor<CGRect>? { nil }
    static func reduce(value: inout Anchor<CGRect>?, nextValue: () -> Anchor<CGRect>?) {
        value = nextValue() ?? value
    }
}

extension PetSpecies {
    // Keep the backgrounds distinct from the coat, even for a family with no installed models.
    var portraitTint: Color {
        let rgb: Int
        switch self {
        case .cat: rgb = 0xffda79
        case .dog: rgb = 0xa9e7d5
        case .fox: rgb = 0xffc19e
        case .rabbit: rgb = 0xc8c3f6
        case .redPanda: rgb = 0xffc2c2
        case .raccoon: rgb = 0xabcdfd
        case .otter: rgb = 0x98e2e8
        case .ferret: rgb = 0xecd3ad
        case .squirrel: rgb = 0xf7c48c
        case .skunk: rgb = 0xdcc2f7
        case .hamster: rgb = 0xffda92
        case .guineaPig: rgb = 0xffbddc
        case .wolf: rgb = 0xadcff6
        case .bear: rgb = 0xbfe6af
        }
        return Color(.sRGB, red: Double(rgb >> 16) / 255, green: Double(rgb >> 8 & 255) / 255,
                     blue: Double(rgb & 255) / 255)
    }
}

struct FamilyPortrait: View {
    let family: PetSpecies?
    let supply: PetSupply
    let diameter: Double
    var selected = false
    @Environment(\.look) private var look

    private var tint: Color {
        family?.portraitTint ?? (selected ? look.onStrong : look.ink).opacity(0.11)
    }

    var body: some View {
        ZStack {
            Circle().fill(tint)
            if let family, let face = supply.face(family.favorite) {
                Image(nsImage: face).resizable().interpolation(.high).scaledToFit()
                    .frame(width: diameter * 0.87, height: diameter * 0.87)
                    .offset(y: diameter * 0.066)
            } else {
                Image(systemName: family == nil ? "square.grid.2x2.fill" : "pawprint.fill")
                    .font(.system(size: diameter * 0.49, weight: .bold))
                    .foregroundStyle(family == nil ? (selected ? look.onStrong : look.ink) : Look.tone(Look.soot))
            }
        }
        .frame(width: diameter, height: diameter)
        .clipShape(Circle())
        .accessibilityHidden(true)
    }
}

struct FamilyButton: View {
    let family: PetSpecies?
    let supply: PetSupply
    var filter = false
    let action: () -> Void
    var body: some View {
        Button(action: action) {
            HStack(spacing: filter ? 6 : 8) {
                FamilyPortrait(family: family, supply: supply, diameter: filter ? 24 : 28)
                Text(family?.title ?? "All families").lineLimit(1).minimumScaleFactor(0.82)
                Spacer(minLength: 0)
                Image(systemName: "chevron.down").font(.system(size: 10.5, weight: .bold))
                    .padding(.trailing, filter ? 3 : 6)
            }
        }
        .press(Press(height: filter ? 36 : 40, side: filter ? 7 : 8, size: filter ? 14 : 15,
                     weight: .bold, wide: true, corner: filter ? 12 : nil))
        .accessibilityLabel(filter ? "Filter by family" : "Pet family")
        .accessibilityValue(family?.title ?? "All families")
        .accessibilityIdentifier(filter ? "library.family" : "pets.family")
        .help(filter ? "Filter the pet library by family" : "Choose a pet family")
        .anchorPreference(key: FamilyAnchor.self, value: .bounds) { $0 }
    }
}

/// All measurements are in the host view's coordinates. No popup window can escape the panel.
struct FamilyLayout {
    let columns, rows: Int
    let compact: Bool
    let inset, gap, header, cell: Double
    let frame: CGRect
    var portrait: Double { min(54, cell - 26) }
    var gridHeight: Double { cell * Double(rows) + gap * Double(rows - 1) }
    var scrolls: Bool { frame.height < gridHeight + header + 2 * inset }
    var itemWidth: Double { (frame.width - 2 * inset - (scrolls ? 14 : 0) - Double(columns - 1) * gap) / Double(columns) }

    init(size: CGSize, button: CGRect, destination: FamilyDestination) {
        compact = size.width < 568
        columns = compact ? 3 : 5
        rows = (PetSpecies.allCases.count + columns) / columns
        inset = compact ? 10 : 14
        gap = compact ? 5 : 6
        header = compact ? 39 : 42
        let width = min(compact ? 354 : 524, max(0, size.width - 24))
        let edge = compact ? 12.0 : 16
        let top = compact ? 12.0 : 50
        let fromBelow = destination == .library
        let headroom = fromBelow ? size.height - button.maxY - 8 - edge : button.minY - 8 - top
        let fixed = 2 * inset + header + gap * Double(rows - 1)
        let fit = compact ? size.height - top - edge : max(fixed + Double(rows) * 65, headroom)
        cell = min(compact ? 76 : 82, max(compact ? 60 : 65, ((fit - fixed) / Double(rows)).rounded(.down)))
        let height = min(fixed + Double(rows) * cell, max(0, size.height - top - edge))
        let x = compact ? (size.width - width) * 0.5 : fromBelow ? button.maxX - width : button.minX
        let y = compact && !fromBelow ? (size.height - height) * 0.5
            : fromBelow ? button.maxY + 8 : button.minY - 8 - height
        frame = CGRect(x: max(edge, min(x, size.width - edge - width)).rounded(),
                       y: max(top, min(y, size.height - edge - height)).rounded(),
                       width: width, height: height)
    }
}

struct FamilyPicker: View {
    let destination: FamilyDestination
    let layout: FamilyLayout
    @ObservedObject var prefs: Preferences
    @ObservedObject var shelf: PetDownloads
    let close: () -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @Environment(\.colorSchemeContrast) private var contrast
    @State private var focus: Int?
    @State private var usingKeys = false
    @State private var hovered: Int?

    static let choices: [PetSpecies?] = PetSpecies.allCases.map(Optional.some) + [nil]

    private var selected: PetSpecies? {
        destination == .pets ? prefs.family : prefs.collectionFamily
    }
    private var selectedIndex: Int {
        Self.choices.firstIndex(of: selected) ?? Self.choices.count - 1
    }

    static func availableFamilies(prefs: Preferences, installed: Set<String>) -> Set<PetSpecies> {
        var available = Set(installed.map { CatModel.family(named: $0) })
        for family in PetSpecies.allCases where !available.contains(family) {
            if prefs.designs(in: family).contains(where: { name in
                prefs.profile(for: name).template.map(installed.contains) == true
            }) { available.insert(family) }
        }
        return available
    }

    @MainActor static func select(_ family: PetSpecies?, for destination: FamilyDestination,
                                  prefs: Preferences) {
        switch destination {
        case .library:
            prefs.collectionFamily = family
        case .pets:
            guard let family else { prefs.browse(); return }
            prefs.choose(family)
        }
    }

    private func choose(_ index: Int) {
        guard Self.choices.indices.contains(index) else { return }
        close()
        Self.select(Self.choices[index], for: destination, prefs: prefs)
    }

    static func next(from index: Int, direction: MoveCommandDirection, columns: Int) -> Int {
        let offset: Int
        switch direction {
        case .left: offset = -1
        case .right: offset = 1
        case .up: offset = -columns
        case .down: offset = columns
        @unknown default: return index
        }
        return Self.choices.indices.contains(index + offset) ? index + offset : index
    }

    var body: some View {
        let ready = Self.availableFamilies(prefs: prefs, installed: shelf.installed)
        let shape = RoundedRectangle(cornerRadius: 24, style: .continuous)
        ZStack {
            Color.black.opacity(look.dark ? 0.34 : 0.19).ignoresSafeArea()
                .contentShape(Rectangle()).onTapGesture(perform: close).accessibilityHidden(true)
            VStack(spacing: 0) {
                HStack(spacing: 8) {
                    Text(destination == .pets ? "Pet families" : "Filter by family")
                        .font(.round(layout.compact ? 19 : 21, .heavy))
                        .accessibilityAddTraits(.isHeader)
                    Spacer(minLength: 0)
                    if destination == .pets && ready.count < PetSpecies.allCases.count {
                        Label("Get in library", systemImage: "arrow.down.circle")
                            .font(.round(12, .semibold)).foregroundStyle(look.soft)
                    }
                    Button(action: close) { Image(systemName: "xmark") }
                        .press(.disc(28, size: 12)).keyboardShortcut(.cancelAction)
                        .accessibilityLabel("Close family picker")
                        .accessibilityIdentifier("family.close")
                }
                .padding(.horizontal, 5)
                .frame(height: layout.header, alignment: .top)
                Group {
                    if layout.scrolls {
                        ScrollViewReader { proxy in
                            ScrollView { grid(ready) }
                                .onAppear { proxy.scrollTo(selectedIndex) }
                                .onChange(of: focus) { _, index in
                                    if let index { proxy.scrollTo(index) }
                                }
                        }
                    } else { grid(ready) }
                }
                .background {
                    FamilyNavigation(move: { direction in
                        usingKeys = true
                        focus = Self.next(from: focus ?? selectedIndex, direction: direction,
                                          columns: layout.columns)
                    }, accept: { choose(focus ?? selectedIndex) }, dismiss: close)
                }
            }
            .padding(layout.inset)
            .frame(width: layout.frame.width, height: layout.frame.height)
            .foregroundStyle(look.ink)
            .background(look.card, in: shape)
            .overlay(shape.strokeBorder(look.ink.opacity(contrast == .increased ? 0.5 : 0.12)))
            .shadow(color: .black.opacity(look.dark ? 0.28 : 0.16), radius: 19, y: 7)
            .environment(\.look, look.onCard)
            .accessibilityElement(children: .contain)
            .accessibilityAddTraits(.isModal)
            .accessibilityIdentifier("family.grid")
            .position(x: layout.frame.midX, y: layout.frame.midY)
        }
        .onAppear {
            focus = selectedIndex
        }
        .onExitCommand(perform: close)
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didResignActiveNotification)) { _ in close() }
    }

    private func grid(_ ready: Set<PetSpecies>) -> some View {
        Grid(horizontalSpacing: layout.gap, verticalSpacing: layout.gap) {
            ForEach(0..<layout.rows, id: \.self) { row in
                GridRow {
                    ForEach(0..<layout.columns, id: \.self) { column in
                        let index = row * layout.columns + column
                        if Self.choices.indices.contains(index) {
                            let family = Self.choices[index]
                            let needed = destination == .pets && family.map { !ready.contains($0) } == true
                            option(index, family: family, needsDownload: needed).id(index)
                        }
                    }
                }
            }
        }
    }

    private func option(_ index: Int, family: PetSpecies?, needsDownload: Bool) -> some View {
        let title = family?.title ?? destination.all
        let current = index == selectedIndex
        let lit = hovered == index
        let tile = RoundedRectangle(cornerRadius: 15, style: .continuous)
        let hint = needsDownload ? "Browse \(title.lowercased()) in the pet library"
            : destination == .library ? "Show \(title.lowercased())" : family == nil ? "Browse all pets" : "Switch to \(title.lowercased())"
        return Button { choose(index) } label: {
            VStack(spacing: 3) {
                FamilyPortrait(family: family, supply: shelf.supply, diameter: layout.portrait, selected: current)
                    .overlay(alignment: .bottomTrailing) {
                        if current || needsDownload {
                            Image(systemName: current ? "checkmark.circle.fill" : "arrow.down.circle.fill")
                                .font(.system(size: 16, weight: .bold))
                                .symbolRenderingMode(.palette)
                                .foregroundStyle(current ? look.strong : look.card,
                                                 current ? look.onStrong : look.ink)
                                .background(Circle().fill(current ? look.strong : look.card).padding(-1))
                                .offset(x: 3, y: 1)
                        }
                    }
                Text(title).font(.round(layout.compact ? 13 : 13.5, .bold))
                    .foregroundStyle(current ? look.onStrong : look.ink)
                    .lineLimit(1).minimumScaleFactor(0.88)
            }
            .frame(width: layout.itemWidth, height: layout.cell)
            .background(tile.fill(current ? look.strong : lit ? look.onCard.paleLit : .clear))
            .contentShape(tile)
        }
        .buttonStyle(.plain)
        .focusable(false)
        .onHover { on in
            if on { hovered = index } else if hovered == index { hovered = nil }
        }
        .overlay(FocusRing(on: usingKeys && focus == index, corner: 15, gap: 0))
        .animation(reduced ? nil : .easeOut(duration: 0.1), value: lit)
        .accessibilityLabel(title)
        .accessibilityHint(hint)
        .accessibilityAddTraits(current ? .isSelected : [])
        .accessibilityIdentifier("family." + (family?.rawValue ?? "all"))
        .help(hint)
    }
}


/// SwiftUI sometimes restores the page selector as first responder when a
/// dismissed overlay is shown again. Keep arrows local to this one window.
/// No application-wide shortcut or event monitor is installed.
private struct FamilyNavigation: NSViewRepresentable {
    let move: (MoveCommandDirection) -> Void
    let accept: () -> Void
    let dismiss: () -> Void

    final class Responder: NSView {
        var actions: FamilyNavigation?
        private weak var previous: NSResponder?
        override var acceptsFirstResponder: Bool { true }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            guard window != nil else { return }
            DispatchQueue.main.async { [weak self] in
                guard let self, let window = self.window, self.actions != nil,
                      window.firstResponder !== self else { return }
                self.previous = window.firstResponder
                window.makeFirstResponder(self)
            }
        }
        override func keyDown(with event: NSEvent) {
            guard let actions, event.modifierFlags.intersection([.command, .option, .control]).isEmpty
            else { super.keyDown(with: event); return }
            switch event.keyCode {
            case 123: actions.move(.left)
            case 124: actions.move(.right)
            case 125: actions.move(.down)
            case 126: actions.move(.up)
            case 36, 49, 76: if !event.isARepeat { actions.accept() }
            case 53: actions.dismiss()
            default: super.keyDown(with: event)
            }
        }
        func finish() {
            actions = nil
            if let window, window.firstResponder === self {
                if let view = previous as? NSView, view.window === window {
                    window.makeFirstResponder(view)
                } else { window.makeFirstResponder(nil) }
            }
        }
    }

    func makeNSView(context: Context) -> Responder {
        let view = Responder()
        view.setAccessibilityElement(false)
        view.actions = self
        return view
    }
    func updateNSView(_ view: Responder, context: Context) { view.actions = self }
    static func dismantleNSView(_ view: Responder, coordinator: ()) { view.finish() }
}
