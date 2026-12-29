import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// The chooser stores two names and a cursor setting. It does not keep an
/// installation path or need continuing access to the application bundle.
@MainActor enum FollowPicker {
    static func choose(message: String = "Choose where your pet should follow the pointer.") -> [FollowedApp] {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.applicationBundle]
        panel.canChooseDirectories = false
        panel.allowsMultipleSelection = true
        panel.directoryURL = URL(fileURLWithPath: "/Applications")
        panel.message = message
        panel.prompt = "Add"
        guard panel.runModal() == .OK else { return [] }
        return panel.urls.compactMap(FollowedApp.init(url:))
    }
    static func openApps() -> [FollowedApp] {
        var seen = Set<String>()
        return NSWorkspace.shared.runningApplications.compactMap { app -> FollowedApp? in
            guard app.activationPolicy == .regular,
                app.processIdentifier != ProcessInfo.processInfo.processIdentifier,
                let id = app.bundleIdentifier, seen.insert(id).inserted
            else { return nil }
            return FollowedApp(id: id, name: app.localizedName ?? id)
        }.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }
}

struct FollowApps: View {
    @ObservedObject var prefs: Preferences
    let model: CatModel
    let panel: Bool
    @Environment(\.look) private var look
    @State private var selected: String?

    private var focus: FollowedApp? {
        selected.flatMap { prefs.followedApps[$0] } ?? prefs.followedList.first
    }
    var body: some View {
        if panel {
            VStack(spacing: 9) {
                tools
                preview.frame(height: 84)
                list
                hint
            }.frame(height: 367)
        } else {
            HStack(alignment: .top, spacing: 20) {
                VStack(alignment: .leading, spacing: 13) {
                    preview.frame(height: 182)
                    hint
                }.frame(maxWidth: .infinity)
                VStack(spacing: 11) {
                    tools
                    list
                }.frame(width: 350)
            }.frame(height: 300)
        }
    }
    private var preview: some View {
        GameSample(
            model: model, sight: prefs.gameSight, dot: prefs.dotStyle, size: prefs.size,
            choice: focus?.cursor ?? .game
        )
        .clipShape(RoundedRectangle(cornerRadius: 18, style: .continuous))
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("App cursor preview")
        .accessibilityValue(focus?.cursor.title ?? "App cursor")
    }
    private var hint: some View {
        let message: String
        if let app = focus, prefs.exclusions[app.id] != nil {
            message = "\(app.name) is excluded. Remove it from Make way in apps to start following."
        } else if let app = focus {
            message =
                app.cursor == .game
                ? "In \(app.name), your pet follows the app’s pointer. Other games keep their usual behavior."
                : "In \(app.name), your pet follows your dot. Apps that draw their own cursor may show both."
        } else {
            message =
                "Choose apps individually. Other games and full-screen apps keep their usual behavior."
        }
        return Text(message).font(.round(panel ? 13 : 14, .medium)).foregroundStyle(look.soft)
            .lineLimit(3).fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, alignment: .leading)
    }
    private func add(_ app: FollowedApp) {
        if prefs.followedApps[app.id] == nil { prefs.follow(app) }
        selected = app.id
    }
    private var tools: some View {
        HStack(spacing: 8) {
            Button {
                for app in FollowPicker.choose() { add(app) }
            } label: {
                Label("Choose apps…", systemImage: "plus").lineLimit(1)
            }.press(Press(kind: .strong, height: 36, side: 10, size: 14, wide: true))
            Menu {
                let open = FollowPicker.openApps()
                if open.isEmpty { Text("No other apps open") }
                ForEach(open) { app in
                    Button {
                        add(app)
                    } label: {
                        if prefs.followedApps[app.id] == nil {
                            Text(app.name)
                        } else {
                            Label(app.name, systemImage: "checkmark")
                        }
                    }
                }
            } label: {
                Label("Open apps", systemImage: "macwindow.on.rectangle")
                    .font(.round(14, .bold)).lineLimit(1)
            }
            .menuStyle(.borderlessButton).fixedSize()
            .padding(.horizontal, 12).frame(height: 36)
            .background(look.pale, in: Capsule())
            .help("Choose an app that’s running now")
        }
    }
    @ViewBuilder private var list: some View {
        let apps = prefs.followedList
        if apps.isEmpty {
            VStack(spacing: 8) {
                Image(systemName: "cursorarrow.rays").font(.system(size: 28)).foregroundStyle(look.soft)
                Text("No apps selected").font(.round(16, .bold))
                Text("Add a game or app to follow its cursor.").font(.round(13, .medium)).foregroundStyle(
                    look.soft)
            }.frame(maxWidth: .infinity, maxHeight: .infinity)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 18, style: .continuous))
        } else {
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(spacing: 7) {
                        ForEach(apps) { app in row(app).id(app.id) }
                    }
                }
                .scrollBounceBehavior(.basedOnSize)
                .onChange(of: selected) { _, id in if let id { reader.scrollTo(id) } }
            }
        }
    }
    private func row(_ app: FollowedApp) -> some View {
        let blocked = prefs.exclusions[app.id] != nil
        return VStack(spacing: 5) {
            HStack(spacing: 6) {
                Button {
                    selected = app.id
                } label: {
                    HStack(spacing: 6) {
                        if blocked {
                            Image(systemName: "exclamationmark.circle")
                        } else {
                            SelectedAppIcon(id: app.id)
                        }
                        Text(app.name).font(.round(15, .bold)).lineLimit(1)
                        if blocked {
                            Text("Excluded").font(.round(12, .semibold)).foregroundStyle(look.soft)
                        }
                        Spacer(minLength: 0)
                    }.contentShape(Rectangle())
                }.buttonStyle(.plain).help(app.id)
                Button {
                    prefs.stopFollowing(app.id)
                } label: {
                    Image(systemName: "xmark")
                }
                .press(.disc(26, size: 12)).accessibilityLabel("Stop following in " + app.name)
                .help("Remove " + app.name)
            }
            HStack(spacing: 4) {
                ForEach(GamePointer.allCases, id: \.self) { cursor in
                    let picked = app.cursor == cursor
                    Button {
                        selected = app.id
                        var rule = app
                        rule.cursor = cursor
                        prefs.follow(rule)
                    } label: {
                        HStack(spacing: 6) {
                            Image(systemName: cursor.symbol)
                            Text(cursor.title).lineLimit(1)
                        }
                    }
                    .press(Press(kind: picked ? .strong : .pale, height: 29, side: 5, size: 13, wide: true))
                    .accessibilityLabel(app.name + ", " + cursor.title)
                    .accessibilityAddTraits(picked ? .isSelected : [])
                }
            }
        }.padding(.horizontal, 11).padding(.vertical, 7)
            .background(look.card, in: RoundedRectangle(cornerRadius: 15, style: .continuous))
            .environment(\.look, look.onCard)
    }
}

private struct SelectedAppIcon: View {
    let id: String
    @State private var icon: NSImage?
    var body: some View {
        Group {
            if let icon {
                Image(nsImage: icon).resizable().scaledToFit()
            } else {
                Image(systemName: "macwindow")
            }
        }.frame(width: 21, height: 21).accessibilityHidden(true)
            .task(id: id) {
                if let url = NSWorkspace.shared.urlForApplication(withBundleIdentifier: id) {
                    icon = NSWorkspace.shared.icon(forFile: url.path)
                }
            }
    }
}
