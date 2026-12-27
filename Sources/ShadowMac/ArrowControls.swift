import AppKit
import SwiftUI

/// The live pointer and these five enlarged samples use the same renderer.
struct ArrowControls: View {
    @ObservedObject var prefs: Preferences
    let panel: Bool
    @Environment(\.look) private var look

    var body: some View {
        ArrowSamples(style: prefs.dotStyle, panel: panel)
            .equatable()
            .frame(height: panel ? 78 : 68)
            .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("Horizontal, vertical, both diagonals and move arrows")
        PetSegments(
            title: "Arrow tips", items: [false, true], selection: $prefs.dotStyle.arrows.open,
            label: { $0 ? "Open tips" : "Solid tips" }, height: 29)
        Bar(
            name: "Arrow size", said: SizeGuide.arrow.label(prefs.dotStyle.arrows.span),
            value: $prefs.dotStyle.arrows.length, range: SizeGuide.arrow.range, step: 1, height: 38)
        Toggle("Move arrows on title bars", isOn: $prefs.dotStyle.arrows.titleBars)
            .toggleStyle(ExtraCursorToggle())
            .help("Show four arrows when you move a window by its title bar.")
        let live = prefs.enabled && prefs.cursorOnly && prefs.cursorAvailable && prefs.suspension == .active
        PracticeDivider(preview: live ? nil : prefs.dotStyle)
            .frame(height: panel ? 66 : 60)
        VStack(spacing: 3) {
            Text("Drag the divider to try your arrows.").font(.round(14, .bold))
            Text(live ? "Change the colors in Dot." : "Works with Pet cursor and Pinned.")
                .font(.round(13, .medium)).foregroundStyle(look.soft)
        }.multilineTextAlignment(.center)
    }
}

private struct ArrowSamples: View, Equatable {
    let style: DotStyle
    let panel: Bool
    var body: some View {
        HStack(spacing: 0) {
            ForEach(CursorArrow.allCases, id: \.self) { role in
                Image(decorative: ArrowInk.image(role, style: style, scale: 4), scale: 4)
                    .resizable().interpolation(.high)
                    .frame(width: panel ? 50 : 55, height: panel ? 50 : 55)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }.background {
            GeometryReader { geo in
                Color(red: 1, green: 0.977, blue: 0.946)
                    .frame(width: (geo.size.width * 0.4).rounded())
            }
            .background(Color(red: 0.157, green: 0.141, blue: 0.204))
        }
    }
}

/// Only the grip inside Shadow's own window receives drags. Its two panes
/// are a miniature document and never persist their widths.
private struct PracticeDivider: View {
    let preview: DotStyle?
    @Environment(\.look) private var look
    @State private var split = 0.4
    @State private var lit = false
    @State private var held = false
    @State private var original = 0.4
    @FocusState private var focused: Bool

    private func update(_ value: Double) { split = min(0.80, max(0.20, value)) }
    private func pane(_ sidebar: Bool, _ width: Double) -> some View {
        let space = max(0, width - 30)
        return VStack(alignment: .leading, spacing: 7) {
            ForEach(0..<(sidebar ? 3 : 2), id: \.self) { i in
                Capsule().fill(look.soft)
                    .frame(
                        width: min(sidebar ? 80 : 115, space) * (i == 1 ? 0.62 : 1),
                        height: sidebar ? 4 : i == 0 ? 6 : 4)
            }
        }
        .padding(.leading, sidebar ? 11 : 15)
        .frame(width: max(0, width - 10), alignment: .leading)
        .frame(maxHeight: .infinity)
        .background(RoundedRectangle(cornerRadius: 11).fill(sidebar ? look.groove : .clear))
        .padding(5)
    }

    var body: some View {
        GeometryReader { geo in
            let width = max(1, geo.size.width)
            let x = split * width
            HStack(spacing: 0) {
                pane(true, x)
                pane(false, width - x)
            }.background(RoundedRectangle(cornerRadius: 16, style: .continuous).fill(look.pale))
            ZStack {
                Capsule().fill(look.ink)
                    .frame(width: held || lit ? 5 : 3)
                    .padding(.vertical, 10)
                DividerGrip(preview: preview) { delta, down in
                    if !held { original = split }
                    held = down
                    update(original + delta / width)
                }
            }
            .frame(width: 28)
            .contentShape(Rectangle())
            .onHover { lit = $0 }
            .focusable().focused($focused).focusEffectDisabled()
            .overlay(FocusRing(on: focused, gap: 0))
            .onMoveCommand { direction in
                if direction == .left { update(split - 0.04) }
                if direction == .right { update(split + 0.04) }
            }
            .offset(x: x - 14)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Practice divider")
        .accessibilityValue(split.formatted(.percent.precision(.fractionLength(0))))
        .accessibilityAdjustableAction { update(split + ($0 == .increment ? 0.04 : -0.04)) }
    }
}

private struct DividerGrip: NSViewRepresentable {
    let preview: DotStyle?
    let change: (Double, Bool) -> Void
    func makeNSView(context: Context) -> Grip {
        let view = Grip()
        view.setAccessibilityElement(false)
        return view
    }
    func updateNSView(_ view: Grip, context: Context) {
        view.change = change
        if view.preview != preview {
            view.preview = preview
            view.window?.invalidateCursorRects(for: view)
        }
    }
    static func dismantleNSView(_ view: Grip, coordinator: ()) { view.change = nil }

    final class Grip: NSView {
        var change: ((Double, Bool) -> Void)?
        var preview: DotStyle?
        private var start: Double?
        override var mouseDownCanMoveWindow: Bool { false }
        override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
        override func resetCursorRects() {
            if let preview {
                let size = CGSize(width: ArrowInk.side, height: ArrowInk.side)
                let image = NSImage(
                    cgImage: ArrowInk.image(.horizontal, style: preview, scale: 2), size: size)
                addCursorRect(
                    bounds,
                    cursor: NSCursor(image: image, hotSpot: CGPoint(x: size.width / 2, y: size.height / 2)))
            } else if #available(macOS 15, *) {
                addCursorRect(bounds, cursor: .columnResize)
            } else {
                addCursorRect(bounds, cursor: .resizeLeftRight)
            }
        }
        override func mouseDown(with event: NSEvent) {
            start = event.locationInWindow.x
            change?(0, true)
        }
        override func mouseDragged(with event: NSEvent) { send(event, down: true) }
        override func mouseUp(with event: NSEvent) { send(event, down: false) }
        private func send(_ event: NSEvent, down: Bool) {
            guard let start else { return }
            if !down { self.start = nil }
            change?(event.locationInWindow.x - start, down)
        }
    }
}
