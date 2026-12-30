import AppKit
import ServiceManagement
import SwiftUI

/// macOS owns this setting. Never re-register at startup or override a
/// decision made in System Settings. Portable copies cannot register.
@MainActor
final class LoginItem: ObservableObject {
    enum State: Equatable { case portable, off, on, approval, unavailable }

    static let shared = LoginItem(
        installed: inApplications(Bundle.main.bundleURL),
        read: { SMAppService.mainApp.status },
        enable: { try SMAppService.mainApp.register() },
        disable: { try SMAppService.mainApp.unregister() },
        review: { SMAppService.openSystemSettingsLoginItems() }
    )

    static func inApplications(_ url: URL, home: URL = FileManager.default.homeDirectoryForCurrentUser) -> Bool {
        guard url.isFileURL, url.pathExtension == "app" else { return false }
        let app = url.resolvingSymlinksInPath().standardizedFileURL
        let parent = app.deletingLastPathComponent().path
        return [URL(fileURLWithPath: "/Applications"), home.appendingPathComponent("Applications")]
            .contains { parent == $0.resolvingSymlinksInPath().standardizedFileURL.path }
    }

    static func loginLaunch(_ event: NSAppleEventDescriptor?) -> Bool {
        guard let event, event.eventID == kAEOpenApplication else { return false }
        return event.paramDescriptor(forKeyword: keyAEPropData)?.enumCodeValue == keyAELaunchedAsLogInItem
            || event.paramDescriptor(forKeyword: keyAELaunchedAsLogInItem)?.booleanValue == true
    }

    @Published private(set) var state: State = .portable
    private let installed: Bool
    private let read: () -> SMAppService.Status
    private let enable: () throws -> Void
    private let disable: () throws -> Void
    let review: () -> Void

    init(installed: Bool, read: @escaping () -> SMAppService.Status, enable: @escaping () throws -> Void,
         disable: @escaping () throws -> Void, review: @escaping () -> Void) {
        self.installed = installed
        self.read = read
        self.enable = enable
        self.disable = disable
        self.review = review
        refresh()
    }

    func refresh() {
        guard installed else { return }
        let actual: State
        switch read() {
        case .notRegistered: actual = .off
        case .enabled: actual = .on
        case .requiresApproval: actual = .approval
        case .notFound: actual = .unavailable
        @unknown default: actual = .unavailable
        }
        if state != actual { state = actual }
    }

    func request(_ turnOn: Bool) {
        refresh()
        guard installed else { return }
        if state == .approval && turnOn { review(); return }
        do {
            if turnOn && state == .off { try enable() }
            else if !turnOn && (state == .on || state == .approval) { try disable() }
            refresh()
        } catch {
            refresh()
            if state == .approval || (state == .on) == turnOn { return }
            let alert = NSAlert()
            alert.messageText = "Couldn’t change Open at Login"
            alert.informativeText = error.localizedDescription
            alert.addButton(withTitle: "OK")
            alert.addButton(withTitle: "Login Items…")
            if alert.runModal() == .alertSecondButtonReturn { review() }
        }
    }

    var note: String {
        switch state {
        case .portable: "Install in Applications first"
        case .approval: "Allow in System Settings"
        case .unavailable: "Check Login Items on this Mac"
        case .off, .on: "Start quietly in the menu bar"
        }
    }
}

struct LoginItemRow: View {
    @ObservedObject var item: LoginItem
    @Environment(\.look) private var look
    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: "power").font(.system(size: 18, weight: .semibold))
                .foregroundStyle(look.strong).frame(width: 29)
            VStack(alignment: .leading, spacing: 1) {
                Text("Open at login").font(.round(15.5, .bold))
                Text(item.note).font(.round(13, .medium)).foregroundStyle(look.soft)
                    .minimumScaleFactor(0.85).lineLimit(2)
            }
            Spacer(minLength: 2)
            if item.state == .approval || item.state == .unavailable {
                Button("Review…", action: item.review)
                    .press(Press(kind: .pale, height: 30, side: 8, size: 13))
                    .accessibilityLabel("Review Login Items in System Settings")
            } else {
                Toggle("Open at login", isOn: Binding(get: { item.state == .on }, set: { item.request($0) }))
                    .labelsHidden().toggleStyle(.switch).controlSize(.small).tint(look.strong)
                    .disabled(item.state == .portable).accessibilityHint(item.note)
            }
        }
        .padding(.horizontal, 6)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
        .onAppear { item.refresh() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in item.refresh() }
    }
}
