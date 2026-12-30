import AppKit
import SwiftUI

/// Explicit handoff to the system color picker. Shadow never writes
/// accessibility preferences or assumes a protected screen uses these colors.
struct MacPointerColors: View {
    @ObservedObject var prefs: Preferences
    let panel: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    @State private var copied: String?
    @State private var failed = false

    static let settings = URL(string:"x-apple.systempreferences:com.apple.Accessibility-Settings.extension?Seeing_Display")!

    static func hex(_ value: UInt32) -> String { String(format:"%06X",value & 0xffffff) }

    private var style: DotStyle {
        prefs.pointerTheme?.style(size:prefs.themeSize) ?? prefs.dotStyle
    }

    var body: some View {
        VStack(alignment: .leading, spacing: panel ? 12 : 15) {
            HStack {
                Text("Mac pointer colors").font(.round(panel ? 20 : 24, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                SettingsDone(close:close)
            }
            Text("Your pet and cursor follow you into screenshot selection and ordinary app prompts. macOS controls the pointer on protected screens.")
                .font(.round(panel ? 14 : 15,.medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal:false,vertical:true)
            VStack(spacing: 0) {
                chip("Pointer fill", value:style.inner ?? DotStyle.gold, color:style.center)
                Divider()
                chip("Pointer outline", value:style.outline ?? DotStyle.ink, color:style.line)
            }
            .padding(.horizontal, 15)
            .environment(\.look, look.onCard)
            .background(look.card,in:RoundedRectangle(cornerRadius:20))
            Text("Match your colors in macOS").font(.round(17,.heavy))
            Text("In Accessibility → Display → Pointer, open a color. Choose Color Sliders → RGB Sliders and paste its hex value. Repeat for the other color.")
                .font(.round(14,.medium)).fixedSize(horizontal:false,vertical:true)
            Button {
                failed = !NSWorkspace.shared.open(Self.settings)
            } label: { Label("Open Accessibility",systemImage:"arrow.up.forward.app") }
            .press(Press(kind:.strong,height:38,side:12,size:15,wide:true))
            Text(failed ? "Open System Settings → Accessibility → Display." :
                "Colors you apply in Settings affect your whole Mac. Some screens keep their own colors.")
                .font(.round(13,.medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal:false,vertical:true)
        }
        .foregroundStyle(look.ink)
        .padding(.horizontal, panel ? 18 : 24).frame(maxWidth: 536)
        .padding(.top, AppPages.head + 4).padding(.bottom, panel ? AppPages.foot + 8 : 12)
        .frame(maxWidth:.infinity,maxHeight:.infinity)
        .frame(height:panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform:close)
    }

    private func chip(_ name:String,value:UInt32,color:CGColor) -> some View {
        let code = Self.hex(value)
        return HStack(spacing:12) {
            Circle().fill(Color(cgColor:color)).frame(width:32,height:32)
                .overlay(Circle().strokeBorder(look.ink.opacity(0.3),lineWidth:1))
            VStack(alignment:.leading,spacing:3) {
                Text(name).font(.round(15,.bold))
                Text("#" + code).font(.system(size:13,weight:.medium,design:.monospaced))
                    .foregroundStyle(look.soft).textSelection(.enabled)
            }
            Spacer()
            Button {
                let board = NSPasteboard.general
                board.clearContents()
                if board.setString(code,forType:.string) { copied = name + code }
            } label: {
                if copied == name + code { Label("Copied",systemImage:"checkmark") }
                else { Label("Copy",systemImage:"doc.on.doc") }
            }
            .press(Press(kind:.pale,height:32,side:10,size:13))
            .accessibilityLabel("Copy " + name.lowercased() + " color")
        }
        .frame(height:62)
    }
}
