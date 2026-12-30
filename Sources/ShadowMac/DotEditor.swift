import SwiftUI

/// Native-size and enlarged samples use the same outline as the desktop.
struct DotSample: View {
    let style: DotStyle
    let scale: Double

    var body: some View {
        let width = 2 * style.radius * scale
        if let icon = style.details.shape.image(style, pixels:Int(ceil(width*4))) {
            Image(decorative:icon,scale:4).resizable().interpolation(.high).frame(width:width,height:width)
                .accessibilityHidden(true)
        }
    }
}

/// Dot size and colours belong to the pointer and travel between pets.
struct DotEditor: View {
    @ObservedObject var prefs: Preferences
    let panel: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    private enum Tab: String, CaseIterable {
        case dot = "Dot"
        case style = "Styles"
        case text = "Text"
        case arrows = "Arrows"
    }
    @State private var tab = Tab.dot
    private var editingText: Bool { tab == .text }
    @State private var practice = "Shadow is sleeping."

    var body: some View {
        VStack(spacing: panel ? 10 : 8) {
            HStack {
                Text("Cursor").font(.round(21, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button("Reset") {
                    switch tab {
                    case .text: prefs.dotStyle.writing = TextPointer()
                    case .arrows: prefs.dotStyle.arrows = ArrowStyle()
                    case .style:
                        prefs.dotStyle = prefs.dotStyle.shaped(.circle).colored(.honey)
                        prefs.dotStyle.ornaments = nil
                    case .dot:
                        prefs.dotStyle = DotStyle(
                            text: prefs.dotStyle.text, arrowSettings: prefs.dotStyle.arrowSettings,
                            ornaments:prefs.dotStyle.ornaments)
                    }
                }
                .press(Press(kind: .bare, height: 36, side: 12, size: 15))
                .help(
                    tab == .arrows
                        ? "Restore the original arrows"
                        : tab == .style ? "Reset the shape, effects and palette" : editingText ? "Restore the original text cursor" : "Restore the original gold dot"
                )
                SettingsDone(close: close)
            }
            PetSegments(
                title: "Cursor appearance", items: Tab.allCases, selection: $tab,
                label: \.rawValue, height: 29)
            if tab == .style {
                CursorStyles(style:$prefs.dotStyle,panel:panel)
            } else if tab == .arrows {
                ArrowControls(prefs: prefs, panel: panel)
            } else {
                appearance
            }
        }
        .foregroundStyle(look.ink)
        .frame(maxWidth: panel ? 344 : 482)
        .padding(.horizontal, 18)
        .padding(.top, AppPages.head + 6)
        .padding(.bottom, panel ? AppPages.foot + 6 : 12)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform: close)
    }

    @ViewBuilder private var appearance: some View {
        let preview = HStack(spacing: 0) {
            forBackground(0xfff9f1)
            forBackground(0x282434)
        }
        preview.frame(height: panel ? 100 : 82)
            .clipShape(RoundedRectangle(cornerRadius: 22, style: .continuous))
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("Actual size and enlarged on light and dark backgrounds")
        if editingText {
            PetSegments(
                title: "Text cursor style", items: TextPointer.Kind.allCases,
                selection: $prefs.dotStyle.writing.kind, label: \.rawValue, height: 30)
            if prefs.dotStyle.writing.kind == .dot {
                VStack(spacing: 11) {
                    Text("Try selecting a word or typing here.")
                        .font(.round(15, .bold))
                    TextField("Try your text cursor", text: $practice)
                        .textFieldStyle(.plain).font(.round(16, .medium))
                        .padding(.horizontal, 16).frame(height: 40)
                        .background(Capsule().fill(look.pale))
                        .accessibilityLabel("Try your text cursor")
                    Text("Uses your dot colors. This sample isn’t saved.")
                        .font(.round(13, .medium))
                }
                .frame(height: 128)
            } else if prefs.dotStyle.writing.kind == .ring {
                Text("The ring uses your dot colors and leaves the center clear for reading.")
                    .font(.round(15, .medium)).multilineTextAlignment(.center)
                    .frame(height: 128).padding(.horizontal, 12)
            } else {
                DyeRow(
                    name: "Ink", family: .pointer, tint: $prefs.dotStyle.writing.color, picked: {},
                    original: DotStyle.ink
                )
                .frame(height: 44)
                Bar(
                    name: "Height", said: SizeGuide.beam.label(prefs.dotStyle.writing.length),
                    value: $prefs.dotStyle.writing.height, range: SizeGuide.beam.range, step: 1, height: 38)
                Bar(
                    name: "Weight", said: SizeGuide.ink.label(prefs.dotStyle.writing.width),
                    value: $prefs.dotStyle.writing.weight, range: SizeGuide.ink.range, step: 0.5, height: 38
                )
            }
        } else {
            VStack(spacing: 1) {
                DyeRow(
                    name: "Outer", family: .pointer, tint: $prefs.dotStyle.outer, picked: {},
                    original: DotStyle.cream)
                DyeRow(
                    name: "Outline", family: .pointer, tint: $prefs.dotStyle.outline, picked: {},
                    original: DotStyle.ink)
                DyeRow(
                    name: "Inner", family: .pointer, tint: $prefs.dotStyle.inner, picked: {},
                    original: DotStyle.gold)
            }.frame(height: panel ? 125 : 112)
            VStack(spacing: 7) {
                Bar(
                    name: "Dot size", said: SizeGuide.dot.label(prefs.dotStyle.diameter),
                    value: $prefs.dotStyle.diameter, range: SizeGuide.dot.range, step: 1, height: 38)
                Bar(
                    name: "Inner circle", said: SizeGuide.inner.label(prefs.dotStyle.innerPercent),
                    value: $prefs.dotStyle.innerPercent, range: SizeGuide.inner.range, step: 5, height: 38)
            }
        }
        Text(hint)
            .font(.round(14, .medium)).foregroundStyle(look.ink)
            .multilineTextAlignment(.center).fixedSize(horizontal: false, vertical: true)
    }

    private var hint: String {
        guard editingText else { return "Applies to all pets. The center stays on your click point." }
        if prefs.dotStyle.writing.kind == .dot {
            return prefs.typing
                ? "The dot gets smaller when you select text. It hides as you type and returns when you move the mouse."
                : "The dot gets smaller when you select text. Turn on Typing to hide it as you type."
        }
        return "Over text, this marks the mouse position. The app controls its own insertion caret."
    }

    private func forBackground(_ rgb: UInt32) -> some View {
        HStack(spacing: panel ? 20 : 27) {
            if editingText {
                textSample(1).frame(width: 22, height: 40)
                textSample(2.25).frame(width: 54, height: 80)
            } else {
                DotSample(style: prefs.dotStyle, scale: 1).frame(width: 20)
                DotSample(style: prefs.dotStyle, scale: 4).frame(width: 74, height: 74)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Look.tone(SIMD3<Double>(PetFinish.rgb(rgb))))
    }

    @ViewBuilder private func textSample(_ zoom: Double) -> some View {
        let style = prefs.dotStyle
        let pen = style.writing
        if pen.kind == .dot {
            DotSample(style: style.shaped(.circle), scale: zoom * style.textScale(selecting: false))
        } else {
            Canvas { c, size in
                c.translateBy(x: size.width / 2, y: size.height / 2)
                c.scaleBy(x: zoom, y: zoom)
                if pen.kind == .ring {
                    let r = style.innerRadius
                    let circle = Path(ellipseIn: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r))
                    c.opacity = 0.9
                    c.stroke(
                        circle, with: .color(Color(cgColor: style.rim)), lineWidth: 2 * (style.radius - r))
                    c.stroke(circle, with: .color(Color(cgColor: style.line)), lineWidth: 0.96)
                    var shine=Path()
                    shine.addArc(center:.zero,radius:max(0.35,r-1.28),startAngle:.radians(-0.66),
                                 endAngle:.radians(-2.92),clockwise:true)
                    c.stroke(shine,with:.color(Color(cgColor:style.center)),style:StrokeStyle(lineWidth:0.9,lineCap:.round))
                } else {
                    for outer in [true, false] {
                        c.stroke(
                            Path(pen.path), with: .color(Color(cgColor: outer ? pen.outline : pen.ink)),
                            style: StrokeStyle(
                                lineWidth: pen.width + (outer ? 2 : 0), lineCap: .round, lineJoin: .round))
                    }
                    let caps = Path(pen.caps)
                    c.stroke(caps,with:.color(Color(cgColor:pen.outline)),style:StrokeStyle(lineWidth:3.1,lineJoin:.round))
                    c.stroke(caps,with:.color(Color(cgColor:pen.ink)),style:StrokeStyle(lineWidth:1.36,lineJoin:.round))
                    c.fill(caps,with:.color(Color(cgColor:style.center)))
                }
            }
        }
    }
}
