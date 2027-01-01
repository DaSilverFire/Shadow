import AppKit
import SwiftUI

/// The preview shares the desktop's pointer renderer. This is the only
/// simulated input. The live cursor simply follows existing input samples.
private struct PathPreview: NSViewRepresentable {
    var style: DotStyle
    var point: CGPoint
    var time: Double
    var beat: Int
    var big: Bool

    final class Coordinator {
        var last: Int?
    }
    func makeCoordinator() -> Coordinator { Coordinator() }
    func makeNSView(context: Context) -> PointerDot { PointerDot(frame: .zero) }
    func updateNSView(_ view: PointerDot, context: Context) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        let hit = context.coordinator.last.map { $0 != beat } ?? false
        context.coordinator.last = beat
        view.show(at: point, away: big ? 1.4 : 0, style: style, clicked: hit, time: time)
    }
    static func dismantleNSView(_ view: PointerDot, coordinator: Coordinator) {
        view.show(at: nil, away: 0)
    }
}

struct CursorStyles: View {
    @Binding var style: DotStyle
    let panel: Bool
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var stamp = Date()
    @State private var taps = 0

    private var demo: some View {
        GeometryReader { geo in
            let size = geo.size
            let animate = !reduced && (style.details.trail != .off || style.details.click != .off)
            TimelineView(.animation(minimumInterval: 1 / 40, paused: !animate)) { tick in
                let t = max(0, tick.date.timeIntervalSince(stamp))
                let x = animate ? size.width * (0.5 + 0.395 * sin(t * 1.86)) : size.width * 0.5
                let y = animate ? size.height * (0.5 + 0.17 * sin(t * 3.72)) : size.height * 0.5
                let event = animate && style.details.click != .off ? Int(t / 1.69) : 0
                HStack(spacing: 0) {
                    Color(red: 1, green: 0.977, blue: 0.93)
                    Color(red: 0.148, green: 0.139, blue: 0.196)
                }.overlay {
                    PathPreview(
                        style: style, point: CGPoint(x: x, y: y), time: t, beat: event + taps, big: true)
                }.clipShape(RoundedRectangle(cornerRadius: 18, style: .continuous))
            }
        }.frame(height: panel ? 92 : 76)
            .contentShape(Rectangle()).onTapGesture { taps &+= 1 }
            .accessibilityElement().accessibilityLabel("Try the cursor on light and dark backgrounds")
            .accessibilityAddTraits(.isButton).accessibilityAction { taps &+= 1 }
            .help("Click here to try your click effect")
    }
    private var shapes: some View {
        Choice(
            name: "Pointer shape", items: CursorShape.allCases, chosen: $style.details.shape,
            gap: 3, words: { $0 == .circle ? "Circle" : $0.rawValue }
        ) { item, on, lit, focused in
            DotSample(style: style.shaped(item), scale: 12 / style.radius)
                .frame(maxWidth: .infinity).frame(height: 37)
                .background(Capsule().fill(on ? look.strong : lit ? look.paleLit : look.pale))
                .overlay(FocusRing(on: focused, gap: 1)).help(item.rawValue)
        }
    }
    private var palettes: some View {
        HStack(spacing: 3) {
            ForEach(CursorDetails.Palette.allCases, id: \.self) { palette in
                let choice = style.colored(palette)
                Button {
                    style = choice
                } label: {
                    DotSample(style: choice, scale: 10 / choice.radius)
                        .frame(maxWidth: .infinity).frame(height: 32)
                        .background(Capsule().fill(look.pale)).contentShape(Capsule())
                        .overlay(
                            Capsule().strokeBorder(choice == style ? look.strong : .clear, lineWidth: 2))
                }.buttonStyle(.plain)
                    .accessibilityLabel(palette.rawValue).accessibilityAddTraits(
                        choice == style ? .isSelected : []
                    )
                    .help(palette.rawValue)
            }
        }
    }
    private func setting<T: Hashable & RawRepresentable & CaseIterable>(
        _ label: String, _ binding: Binding<T>
    ) -> some View
    where T.RawValue == String {
        HStack(spacing: 6) {
            Text(label).font(.round(14, .bold)).frame(width: panel ? 54 : 68, alignment: .leading)
            PetSegments(
                title: label, items: Array(T.allCases), selection: binding, label: { $0.rawValue },
                height: 28)
        }
    }
    private var trails: some View {
        HStack(spacing: 6) {
            Text("Trail").font(.round(14, .bold)).frame(width: panel ? 54 : 68, alignment: .leading)
            Choice(name: "Trail", items: CursorDetails.Trail.allCases, chosen: $style.details.trail,
                   gap: 2, words: { $0.rawValue }) { item, chosen, lit, focused in
                Text(item.rawValue).font(.round(14, .bold)).lineLimit(1).minimumScaleFactor(0.75)
                    .padding(.horizontal, 3)
                    .frame(minWidth: item == .shootingStar ? 87 : nil, maxWidth: .infinity)
                    .frame(height: 28)
                    .foregroundStyle(chosen ? look.onStrong : look.ink)
                    .background(chosen ? look.strong : lit ? look.paleLit : .clear,
                                in: RoundedRectangle(cornerRadius: 10, style: .continuous))
                    .overlay(FocusRing(on: focused, corner: 10, gap: 1))
            }
            .padding(4)
            .background(look.pale, in: RoundedRectangle(cornerRadius: 14, style: .continuous))
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: panel ? 13 : 9) {
            demo
            shapes
            palettes
            setting("Motion", $style.details[dynamicMember: \.animation])
            trails
            setting("Click", $style.details.click)
            Text(
                reduced
                    ? "Reduce Motion keeps your pointer still. Your choices are saved."
                    : "Try a click above. Effects pause while you select text."
            )
            .font(.round(13, .medium)).foregroundStyle(look.soft)
            .frame(maxWidth: .infinity).multilineTextAlignment(.center).fixedSize(
                horizontal: false, vertical: true)
        }
    }
}
