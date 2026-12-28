import AppKit
import SwiftUI

struct UpdateButton: View {
    let panel: Bool
    let open: () -> Void
    @ObservedObject private var state = ShadowUpdates.shared
    var body: some View {
        Button(action: open) {
            HStack(spacing: 7) {
                Image(systemName: state.available == nil ? "arrow.triangle.2.circlepath" : "arrow.down.circle.fill")
                if !panel { Text(state.available == nil ? "Updates" : "Update ready") }
            }
        }
        .press(panel ? .disc(32, size: 14, on: state.available != nil) : .pale(36))
        .accessibilityLabel("Updates")
        .accessibilityValue(state.available ?? "")
        .help("Check for updates and choose when to look for new versions")
    }
}

struct UpdatePage: View {
    let panel: Bool
    let close: () -> Void
    @ObservedObject var state = ShadowUpdates.shared
    @Environment(\.look) private var look

    private var lastCheck: String {
        guard let date = state.checked else { return "No checks yet" }
        return "Last checked " + date.formatted(date: .abbreviated, time: .shortened)
    }
    var body: some View {
        VStack(spacing: panel ? 14 : 12) {
            HStack {
                Text("App updates").font(.round(panel ? 21 : 24, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                SettingsDone(close: close)
            }
            VStack(spacing: 14) {
                HStack(spacing: 13) {
                    Image(nsImage: NSApp.applicationIconImage)
                        .resizable().interpolation(.high).frame(width: 64, height: 64)
                        .accessibilityHidden(true)
                    VStack(alignment: .leading, spacing: 3) {
                        Text("Shadow for Mac").font(.round(19, .bold))
                        Text("Version \(state.version)  ·  Build \(state.build)").font(.round(14, .medium)).lineLimit(2).fixedSize(horizontal: false, vertical: true)
                            .foregroundStyle(look.soft)
                    }
                    Spacer(minLength: 0)
                }
                .accessibilityElement(children: .combine)
                if let text = state.message {
                    Text(text).font(.round(15, .semibold)).multilineTextAlignment(.center)
                        .fixedSize(horizontal: false, vertical: true)
                }
                Button {
                    if state.looking { state.cancelCheck() }
                    else { state.check() }
                } label: {
                    HStack(spacing: 8) {
                        if state.looking { ProgressView().controlSize(.small).tint(look.onStrong) }
                        Text(state.looking ? "Cancel check" : state.available == nil ? "Check for Updates" : "Review Update…")
                    }
                }
                .press(.strong(42, wide: true))
                Text(state.looking ? "Checking GitHub…" : lastCheck)
                    .font(.round(13, .medium)).foregroundStyle(look.soft).lineLimit(1).minimumScaleFactor(0.8)
            }
            .padding(16)
            .background(look.card, in: RoundedRectangle(cornerRadius: 24, style: .continuous))
            HStack {
                Text("Check for updates daily").font(.round(16, .bold)).accessibilityHidden(true)
                Spacer()
                Toggle("Check for updates daily", isOn: Binding(get: { state.daily }, set: { state.enableDaily($0) }))
                    .toggleStyle(.switch).tint(look.strong).labelsHidden().accessibilityLabel("Check for updates daily")
                    .help("Only checks while Shadow is open. You choose whether to install.")
            }
            Text("Shadow checks GitHub while the app is open. Your pets and settings stay on this Mac. You decide when to install.")
                .font(.round(14, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
            Button {
                NSWorkspace.shared.open(MacReleases.site)
            } label: {
                Label("Release notes on GitHub", systemImage: "arrow.up.right")
            }
            .press(Press(kind: .bare, height: 30, side: 6, size: 14))
        }
        .foregroundStyle(look.ink)
        .frame(maxWidth: panel ? 344 : 410)
        .padding(.horizontal, 18)
        .padding(.top, AppPages.head + 6)
        .padding(.bottom, panel ? AppPages.foot + 6 : 12)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform: close)
    }
}
