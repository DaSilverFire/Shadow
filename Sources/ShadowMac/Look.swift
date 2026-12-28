import AppKit
import SwiftUI

/// Warm plaster by day, plum at night. The pet's own color runs through
/// the room, selected controls and fabrics, including custom swatches.
struct Look: Equatable {
    /// The colour of the eyes, red, green and blue from 0 to 1.
    let eye: SIMD3<Double>
    let dark: Bool
    /// On a card, which is so bright by day that a little more white would not be seen.
    var raised = false

    /// Nearly black, for words by day, and for words on the colour of the eyes by night.
    static let soot = SIMD3(0.177, 0.115, 0.117)
    static let night = SIMD3(0.144, 0.121, 0.178)
    static let cream = SIMD3(1.0, 0.969, 0.909)

    static func tone(_ c: SIMD3<Double>, _ opacity: Double = 1) -> Color {
        Color(.sRGB, red: c.x, green: c.y, blue: c.z, opacity: opacity)
    }
    static func mix(_ a: SIMD3<Double>, _ b: SIMD3<Double>, _ part: Double) -> SIMD3<Double> {
        a + (b - a) * part
    }

    /// The page, and further down the floor of the room in Play.
    var ground: SIMD3<Double> {
        dark ? Self.night : Self.mix(SIMD3(1, 0.951, 0.875), eye, 0.14)
    }
    var page: Color { Self.tone(ground) }
    var floor: SIMD3<Double> { dark ? SIMD3(0.177, 0.146, 0.213) : Self.mix(ground, .one, 0.21) }
    var room: Color { Self.tone(floor) }
    var words: SIMD3<Double> { dark ? Self.cream : Self.soot }
    var ink: Color { Self.tone(words) }
    /// For what comes second. Still easy to read on every page.
    var softness: Double { dark ? 0.78 : 0.81 }
    var soft: Color { Self.tone(words, softness) }
    /// The one strong thing on a page: what is chosen, and the first thing to press.
    var accent: SIMD3<Double> { dark ? eye : Self.soot }
    var accentLit: SIMD3<Double> { dark ? Self.mix(eye, .one, 0.28) : Self.mix(Self.soot, eye, 0.16) }
    var onAccent: SIMD3<Double> { dark ? Self.soot : eye }
    var strong: Color { Self.tone(accent) }
    var strongLit: Color { Self.tone(accentLit) }
    var onStrong: Color { Self.tone(onAccent) }
    /// Whatever else can be pressed, and the same under the pointer. Switched on, and that under
    /// the pointer. All of it is a little white over the page, or a little ink on a card.
    var fields: [Double] {
        raised ? [0.067, 0.115, 0.139, 0.20] : dark ? [0.093, 0.156, 0.19, 0.263] : [0.64, 0.89, 0.91, 0.99]
    }
    var tint: SIMD3<Double> { raised ? words : .one }
    var pale: Color { Self.tone(tint, fields[0]) }
    var paleLit: Color { Self.tone(tint, fields[1]) }
    var full: Color { Self.tone(tint, fields[2]) }
    var fullLit: Color { Self.tone(tint, fields[3]) }
    var groove: Color { Self.tone(words, dark ? 0.22 : 0.20) }
    /// Lies over a page, so nothing may shine through.
    var paper: SIMD3<Double> { dark ? SIMD3(0.211, 0.180, 0.246) : Self.mix(Self.cream, .one, 0.24) }
    var card: Color { Self.tone(paper) }
    /// The same cat with the light switched on or off, and on a card.
    var switched: Look { Look(eye: eye, dark: !dark, raised: raised) }
    var onCard: Look { Look(eye: eye, dark: dark, raised: true) }

    // ---- Whose eyes ----------------------------------------------------------------------
    private static var known: [URL: SIMD3<Double>] = [:]
    /// Every cat brings his colour along in his file.
    static func eye(of url: URL) -> SIMD3<Double> {
        if let c = known[url] { return c }
        let c = readable(CatModel.page(url))
        known[url] = c
        return c
    }
    /// Eyes can have any colour, and a page has to be read. A dark one gets lighter until it can.
    static func readable(_ c: SIMD3<Double>) -> SIMD3<Double> {
        var c = c.clamped(lowerBound: .zero, upperBound: .one)
        while light(c) < 0.40 { c = mix(c, .one, 0.04) }
        return c
    }
    /// How bright it is to the eye, from 0 to 1, and how far two colours are apart. As in WCAG.
    static func light(_ c: SIMD3<Double>) -> Double {
        func f(_ v: Double) -> Double { v <= 0.03928 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4) }
        return 0.2126 * f(c.x) + 0.7152 * f(c.y) + 0.0722 * f(c.z)
    }
    static func contrast(_ a: SIMD3<Double>, _ b: SIMD3<Double>) -> Double {
        let (x, y) = (light(a), light(b))
        return (max(x, y) + 0.05) / (min(x, y) + 0.05)
    }
}

private struct LookKey: EnvironmentKey {
    static let defaultValue = Look(eye: SIMD3(1, 0.8235, 0.3412), dark: false)
}
extension EnvironmentValues {
    var look: Look {
        get { self[LookKey.self] }
        set { self[LookKey.self] = newValue }
    }
}
extension Text {
    /// Letters set closer together. The last one keeps all of its width, or its edge is cut off.
    static func tight(_ words: String, by tracking: Double) -> Text {
        var set = AttributedString(words)
        if let last = set.characters.indices.last { set[set.startIndex..<last].tracking = -tracking }
        return Text(set)
    }
}
extension Font {
    static func round(_ size: Double, _ weight: Font.Weight = .semibold) -> Font {
        .system(size: size, weight: weight, design: .rounded)
    }
}

/// Gives everything in it the colour of these eyes, and goes over smoothly to the next ones.
struct Painted<Content: View>: View, Animatable {
    var eye: SIMD3<Double>
    let dark: Bool
    @ViewBuilder let content: Content
    var animatableData: AnimatablePair<Double, AnimatablePair<Double, Double>> {
        get { AnimatablePair(eye.x, AnimatablePair(eye.y, eye.z)) }
        set { eye = SIMD3(newValue.first, newValue.second.first, newValue.second.second) }
    }
    var body: some View { content.environment(\.look, Look(eye: eye, dark: dark)) }
}

/// The light switched in one part of a page, such as the room in Play.
private struct Switched: ViewModifier {
    let on: Bool
    @Environment(\.look) private var look
    func body(content: Content) -> some View {
        let here = on ? look.switched : look
        content.environment(\.look, here).environment(\.colorScheme, here.dark ? .dark : .light)
    }
}
extension View {
    func lightSwitched(_ on: Bool) -> some View { modifier(Switched(on: on)) }
}

// ---- Under the pointer, and under the keyboard ---------------------------------------------

/// Where the keyboard is. It lies around the thing and not on it, so that it shows on every colour.
struct FocusRing: View {
    let on: Bool
    /// The corners of what is in it. Without them it is round.
    var corner: Double?
    var gap = 3.0
    static let width = 2.5
    @Environment(\.look) private var look
    var body: some View {
        if on {
            let out = gap + Self.width
            Group {
                if let corner {
                    RoundedRectangle(cornerRadius: corner + out, style: .continuous).strokeBorder(
                        look.ink, lineWidth: Self.width)
                } else {
                    Capsule(style: .circular).strokeBorder(look.ink, lineWidth: Self.width)
                }
            }.padding(-out).allowsHitTesting(false)
        }
    }
}
/// A click gives focus as well, and so does a window that opens. Neither needs a ring. It comes
/// with a key.
enum Keys {
    static var down: Bool { NSApp.currentEvent?.type == .keyDown }
}

private struct Lit: ViewModifier {
    @Binding var on: Bool
    @Environment(\.accessibilityReduceMotion) private var reduced
    func body(content: Content) -> some View {
        content.onHover { on = $0 }.animation(reduced ? nil : .easeOut(duration: 0.12), value: on)
    }
}
extension View {
    /// Answers the pointer, calmly.
    fileprivate func lit(_ on: Binding<Bool>) -> some View { modifier(Lit(on: on)) }
}

/// Every button there is: strong, pale, or with nothing around it until it is pointed at.
struct Press: ButtonStyle {
    enum Kind { case strong, pale, bare }
    var kind = Kind.pale
    var height = 44.0
    var side = 20.0
    var size = 16.5
    var weight = Font.Weight.bold
    /// As wide as there is room, or as wide as it is high.
    var wide = false
    var circle = false
    /// Switched on, for those that stay down.
    var on = false
    var corner: Double?

    func makeBody(configuration: Configuration) -> some View { Face(style: self, press: configuration) }
    private struct Face: View {
        let style: Press
        let press: Configuration
        @State private var lit = false
        @Environment(\.look) private var look
        @Environment(\.isEnabled) private var enabled
        private var fill: Color {
            let lit = lit && enabled
            switch style.kind {
            case .strong: return lit ? look.strongLit : look.strong
            case .pale: return style.on ? (lit ? look.fullLit : look.full) : lit ? look.paleLit : look.pale
            case .bare: return style.on ? look.full : lit ? look.pale : .clear
            }
        }
        var body: some View {
            let shape = RoundedRectangle(
                cornerRadius: style.circle ? style.height / 2 : style.corner ?? min(15, style.height * 0.34),
                style: style.circle ? .circular : .continuous)
            press.label
                .font(.round(style.size, style.weight)).lineLimit(1)
                .foregroundStyle(style.kind == .strong ? look.onStrong : look.ink)
                .padding(.horizontal, style.circle ? 0 : style.side)
                .frame(maxWidth: style.wide ? .infinity : nil)
                .frame(width: style.circle ? style.height : nil, height: style.height)
                .background(shape.fill(fill))
                .overlay {
                    if style.kind != .bare && !style.circle {
                        shape.strokeBorder(look.ink.opacity(look.dark ? 0.052 : 0.08), lineWidth: 0.75)
                            .allowsHitTesting(false)
                    }
                }
                .contentShape(shape)
                .opacity(enabled ? 1 : 0.45)
                .scaleEffect(press.isPressed ? 0.97 : 1)
                .lit($lit)
        }
    }
}
extension Press {
    /// The first thing to press on a page.
    static func strong(_ height: Double = 52, wide: Bool = false) -> Press {
        Press(
            kind: .strong, height: height, side: height > 48 ? 26 : 20, size: height > 48 ? 18 : 16.5,
            wide: wide)
    }
    static func pale(_ height: Double = 44, wide: Bool = false) -> Press {
        Press(height: height, wide: wide)
    }
    /// A word among many.
    static func pill(side: Double = 10.5, size: Double = 15) -> Press {
        Press(height: 34, side: side, size: size, weight: .semibold)
    }
    static func disc(_ side: Double = 52, size: Double = 18, on: Bool = false) -> Press {
        Press(height: side, size: size, circle: true, on: on)
    }
}

/// A button's style is never told that the keyboard is on it. Only the button itself is.
private struct Pressed: ViewModifier {
    let style: Press
    @FocusState private var focused: Bool
    @State private var keyed = false
    func body(content: Content) -> some View {
        content.buttonStyle(style).focused($focused).focusEffectDisabled()
            .onChange(of: focused) { _, on in keyed = on && Keys.down }
            .overlay(FocusRing(on: focused && keyed, corner: style.corner))
    }
}
extension View {
    /// For a button: how it looks, and that it shows when the keyboard is on it.
    func press(_ style: Press) -> some View { modifier(Pressed(style: style)) }
}

/// One of several, side by side. A click takes one, and so do the arrow keys.
struct Choice<Item: Hashable, Face: View>: View {
    /// What there is to choose, for VoiceOver.
    let name: String
    let items: [Item]
    @Binding var chosen: Item
    var gap = 0.0
    var columns: Int? = nil
    let words: (Item) -> String
    var help: (Item) -> String? = { _ in nil }
    /// Chosen, under the pointer, and under the keyboard.
    @ViewBuilder let face: (Item, Bool, Bool, Bool) -> Face
    @FocusState private var focused: Bool
    @State private var keyed = false
    @State private var lit: Item?
    @Environment(\.isEnabled) private var enabled
    @Environment(\.accessibilityReduceMotion) private var reduced
    private func step(_ by: Int) {
        guard enabled else { return }
        keyed = true
        // A custom color or speed may fall between the presets.
        guard let i = items.firstIndex(of: chosen) else {
            if let entry = by < 0 ? items.last : items.first { chosen = entry }
            return
        }
        guard items.indices.contains(i + by) else { return }
        chosen = items[i + by]
    }
    private func row(_ group: ArraySlice<Item>) -> some View {
        HStack(spacing: gap) {
            ForEach(group, id: \.self) { item in
                Button {
                    if chosen != item { chosen = item }
                } label: {
                    face(item, item == chosen, item == lit, focused && keyed && item == chosen)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain).focusable(false)
                .onHover { inside in if inside { lit = item } else if lit == item { lit = nil } }
                .modifier(Help(text: help(item)))
                .accessibilityLabel(words(item)).accessibilityAddTraits(item == chosen ? .isSelected : [])
            }
        }
    }
    var body: some View {
        Group {
            if let columns, columns > 0, columns < items.count {
                VStack(spacing: gap) {
                    ForEach(Array(stride(from: 0, to: items.count, by: columns)), id: \.self) { first in
                        row(items[first..<min(first + columns, items.count)])
                    }
                }
            } else {
                row(items[...])
            }
        }
        .animation(reduced ? nil : .easeOut(duration: 0.12), value: lit)
        .focusable(enabled).focused($focused).focusEffectDisabled()
        .onChange(of: focused) { _, on in keyed = on && Keys.down }
        .onMoveCommand { way in
            switch way {
            case .left: step(-1)
            case .right: step(1)
            case .up: step(-(columns ?? 1))
            case .down: step(columns ?? 1)
            @unknown default: break
            }
        }
        .accessibilityElement(children: .contain).accessibilityLabel(name)
    }
}
struct Help: ViewModifier {
    let text: String?
    func body(content: Content) -> some View { if let text { content.help(text) } else { content } }
}

/// Limit event handling to this rectangle. Both the floating menu panel
/// and the movable settings window need to accept the first drag.
struct LocalDragSurface: NSViewRepresentable {
    @Environment(\.isEnabled) private var enabled
    var change: (CGPoint, CGSize, Bool) -> Void
    func makeNSView(context: Context) -> Pad {
        let view = Pad(frame: .zero)
        view.setAccessibilityElement(false)
        return view
    }
    func updateNSView(_ view: Pad, context: Context) { view.change = enabled ? change : nil }
    static func dismantleNSView(_ view: Pad, coordinator: ()) { view.change = nil }
    final class Pad: NSView {
        var change: ((CGPoint, CGSize, Bool) -> Void)?
        override func hitTest(_ point: NSPoint) -> NSView? {
            change == nil ? nil : super.hitTest(point)
        }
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

/// A slider that is easy to get hold of.
struct Slide: View {
    let name: String
    /// What it stands at, in words.
    let said: String
    @Binding var value: Double
    let range: ClosedRange<Double>
    let step: Double
    /// How many steps an arrow key takes at once.
    var stride = 1.0
    /// It has no effect at the moment, though it can be set.
    var quiet = false
    var ended: () -> Void = {}
    @State private var lit = false
    @State private var grip: Double?
    @FocusState private var focused: Bool
    @State private var keyed = false
    @Environment(\.look) private var look
    @Environment(\.isEnabled) private var enabled
    static let knob = 24.0

    static func place(_ value: Double, in range: ClosedRange<Double>, width: Double) -> Double {
        let part = (value - range.lowerBound) / (range.upperBound - range.lowerBound)
        return knob / 2 + (width - knob) * min(1, max(0, part))
    }
    /// The other way round: what the knob stands for with its middle at `x`.
    static func value(at x: Double, in range: ClosedRange<Double>, width: Double) -> Double {
        range.lowerBound + (x - knob / 2) / max(1, width - knob) * (range.upperBound - range.lowerBound)
    }
    static func snapped(_ v: Double, _ range: ClosedRange<Double>, _ step: Double) -> Double {
        min(
            range.upperBound,
            max(range.lowerBound, range.lowerBound + ((v - range.lowerBound) / step).rounded() * step))
    }
    private func move(to v: Double) {
        let next = Self.snapped(v, range, step)
        if abs(next - value) > 0.0001 { value = next }
    }
    private func nudge(_ by: Double) {
        keyed = true
        move(to: value + by * step * stride)
        ended()
    }
    var body: some View {
        GeometryReader { g in
            let x = Self.place(value, in: range, width: g.size.width)
            let y = g.size.height / 2
            ZStack {
                Capsule().fill(look.groove).frame(height: 10).position(x: g.size.width / 2, y: y)
                Capsule().fill(look.strong).frame(width: x, height: 10).position(x: x / 2, y: y)
                Circle().fill(lit || grip != nil ? look.strongLit : look.strong)
                    .frame(width: Self.knob, height: Self.knob).overlay(
                        FocusRing(on: focused && keyed, gap: 2)
                    )
                    .scaleEffect(lit || grip != nil ? 1.12 : 1).position(x: x, y: y)
            }
            .contentShape(Rectangle())
            .overlay {
                LocalDragSurface { point, bounds, down in
                    // Keep the grab offset until release. A click elsewhere
                    // in the track moves the knob to that position.
                    let offset = grip ?? (abs(point.x - x) < Self.knob * 0.7 ? point.x - x : 0)
                    if down {
                        if grip == nil {
                            focused = true
                            keyed = false
                            grip = offset
                        }
                        move(to: Self.value(at: point.x - offset, in: range, width: bounds.width))
                    } else {
                        if grip != nil {
                            move(to: Self.value(at: point.x - offset, in: range, width: bounds.width))
                            grip = nil
                            ended()
                        }
                    }
                }
            }
        }
        .frame(height: 28).opacity(quiet ? 0.45 : 1)
        .onDisappear { grip = nil }
        .lit($lit)
        .focusable(enabled).focused($focused).focusEffectDisabled()
        .onChange(of: focused) { _, on in keyed = on && Keys.down }
        .onMoveCommand { way in
            switch way {
            case .left, .down: nudge(-1)
            case .right, .up: nudge(1)
            @unknown default: break
            }
        }
        .accessibilityRepresentation {
            Slider(
                value: Binding(
                    get: { value },
                    set: {
                        move(to: $0)
                        ended()
                    }), in: range, step: step * stride
            ) { Text(name) }
            .accessibilityValue(said)
        }
    }
}

/// A slider in a row of its own, with its name in front and its value behind it.
struct Bar: View {
    let name: String
    let said: String
    /// For the ear, where the short form reads badly.
    var spoken: String?
    @Binding var value: Double
    let range: ClosedRange<Double>
    let step: Double
    var height = 52.0
    var grouped = false
    /// Room for the longest name, so that all sliders of a page begin on one line.
    static let label = 136.0, reading = 62.0, side = 16.0, gap = 9.0
    /// Where the knob is, from the left edge of a bar this wide.
    static func knob(_ value: Double, in range: ClosedRange<Double>, width: Double) -> Double {
        side + label + gap
            + Slide.place(value, in: range, width: width - 2 * side - label - reading - 2 * gap)
    }
    @Environment(\.look) private var look
    var body: some View {
        HStack(spacing: Self.gap) {
            Text(name).fixedSize().frame(width: Self.label, alignment: .leading).accessibilityHidden(true)
            Slide(name: name, said: spoken ?? said, value: $value, range: range, step: step)
            Text(said).monospacedDigit().lineLimit(1).minimumScaleFactor(0.85)
                .frame(width: Self.reading, alignment: .trailing)
                .accessibilityHidden(true)
        }
        .font(.round(grouped ? 15 : 16)).foregroundStyle(look.ink).padding(.horizontal, Self.side).frame(height: height)
        .background {
            if !grouped {
                RoundedRectangle(cornerRadius: min(18, height * 0.45), style: .continuous).fill(look.pale)
            }
        }
    }
}

/// A switch that is a whole row. On, it is bright and has its mark.
struct Tile: ToggleStyle {
    var height = 52.0
    var tight = false
    func makeBody(configuration: Configuration) -> some View {
        Button {
            configuration.isOn.toggle()
        } label: {
            HStack(spacing: 8) {
                configuration.label.lineLimit(1).minimumScaleFactor(0.77)
                Spacer(minLength: 0)
                Image(systemName: "checkmark").font(.system(size: 15, weight: .heavy)).modifier(
                    Mark(on: configuration.isOn))
            }
        }
        .press(
            Press(
                height: height, side: tight ? 11 : 18, size: tight ? 15 : 16, weight: .semibold, wide: true, on: configuration.isOn,
                corner: min(18, height * 0.45))
        )
        .accessibilityRepresentation { Toggle(isOn: configuration.$isOn) { configuration.label } }
    }
    private struct Mark: ViewModifier {
        let on: Bool
        @Environment(\.look) private var look
        func body(content: Content) -> some View {
            content.foregroundStyle(look.strong).opacity(on ? 1 : 0)
        }
    }
}

// ---- Laid over a page ------------------------------------------------------------------------

/// Something to read or to do before going on, on the page itself. A click beside it or Escape
/// puts it away. It stays clear of the names of the pages, and of Pause and Quit in the panel.
struct Card<Content: View>: View {
    let title: String
    let place: AppPages.Place
    var width = 440.0
    let close: () -> Void
    @ViewBuilder let content: Content
    @Environment(\.look) private var look
    var body: some View {
        ZStack {
            look.page.opacity(0.76).contentShape(Rectangle()).onTapGesture(perform: close)
                .accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 0) {
                HStack {
                    Text(title).font(.round(22, .heavy)).lineLimit(1).minimumScaleFactor(0.7)
                        .accessibilityAddTraits(.isHeader)
                    Spacer(minLength: 12)
                    Button("Done", action: close).press(.strong(36)).keyboardShortcut(.cancelAction)
                }.padding(.bottom, 10)
                content
            }
            .environment(\.look, look.onCard).foregroundStyle(look.ink).padding(.horizontal, 20).padding(
                .vertical, 18
            ).frame(maxWidth: place == .window ? width : 352)
            .background(
                RoundedRectangle(cornerRadius: 24, style: .continuous).fill(look.card)
                    .shadow(color: .black.opacity(look.dark ? 0.45 : 0.18), radius: 18, y: 8)
            )
            .padding(.top, AppPages.head + 2).padding(.bottom, place == .window ? 14 : AppPages.foot + 6)
        }
        .accessibilityElement(children: .contain).accessibilityAddTraits(.isModal)
        .accessibilitySortPriority(4)
    }
}
/// As high as it is, and if there is less room, it scrolls.
struct Scrolled<Content: View>: View {
    @ViewBuilder let content: Content
    var body: some View {
        ViewThatFits(in: .vertical) {
            content
            ScrollView { content }
        }
    }
}
