import SwiftUI

/// The same three concentric circles in the Settings button and the close-up.
struct DotSample: View {
    let style: DotStyle
    let scale: Double

    var body: some View {
        let size = 2 * style.innerRadius * scale
        ZStack {
            Circle().fill(Color(cgColor: style.rim))
            Circle().fill(Color(cgColor: style.center))
                .overlay(Circle().strokeBorder(Color(cgColor: style.line), lineWidth: style.lineWidth * scale))
                .frame(width: size, height: size)
        }
        .frame(width: 2 * style.radius * scale, height: 2 * style.radius * scale)
        .accessibilityHidden(true)
    }
}

/// Dot size and colours belong to the pointer and travel between pets.
struct DotEditor: View {
    @ObservedObject var prefs: Preferences
    let panel: Bool
    let close: () -> Void
    @Environment(\.look) private var look

    var body: some View {
        VStack(spacing: panel ? 10 : 12) {
            HStack {
                Text("Cursor dot").font(.round(21, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button("Reset") { prefs.dotStyle = DotStyle() }
                    .press(Press(kind: .bare, height: 36, side: 12, size: 15))
                    .help("Restore the original gold dot")
                Button("Done", action: close).press(.strong(36)).keyboardShortcut(.defaultAction)
            }
            let preview = HStack(spacing: 0) {
                forBackground(0xfff9f1)
                forBackground(0x282434)
            }
            preview.frame(height: panel ? 99 : 91)
                .clipShape(RoundedRectangle(cornerRadius: 22, style: .continuous))
                .accessibilityElement(children: .ignore)
                .accessibilityLabel("Actual size and enlarged on light and dark backgrounds")
            VStack(spacing: 1) {
                DyeRow(name: "Outer", family: .pointer, tint: $prefs.dotStyle.outer, picked: {}, original: DotStyle.cream)
                DyeRow(name: "Outline", family: .pointer, tint: $prefs.dotStyle.outline, picked: {}, original: DotStyle.ink)
                DyeRow(name: "Inner", family: .pointer, tint: $prefs.dotStyle.inner, picked: {}, original: DotStyle.gold)
            }.frame(height: panel ? 125 : 118)
            VStack(spacing: 7) {
                Bar(name: "Dot size", said: "\(Int(prefs.dotStyle.diameter)) pt",
                    value: $prefs.dotStyle.diameter, range: 7...18, step: 1, height: 38)
                Bar(name: "Inner circle", said: "\(Int(prefs.dotStyle.innerPercent))%",
                    value: $prefs.dotStyle.innerPercent, range: 55...90, step: 5, height: 38)
            }
            Text("Applies to all pets. The center stays on your click point.")
                .font(.round(14, .medium)).foregroundStyle(look.ink)
                .multilineTextAlignment(.center).fixedSize(horizontal: false, vertical: true)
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

    private func forBackground(_ rgb: UInt32) -> some View {
        HStack(spacing: panel ? 20 : 27) {
            DotSample(style: prefs.dotStyle, scale: 1).frame(width: 20)
            DotSample(style: prefs.dotStyle, scale: 4).frame(width: 74, height: 74)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Look.tone(SIMD3<Double>(PetFinish.rgb(rgb))))
    }
}
