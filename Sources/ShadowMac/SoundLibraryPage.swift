import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// One short audition per page, independent of the pet's reaction players.
@MainActor
final class SoundAudition: ObservableObject {
    @Published private(set) var current: String?
    private var sound: NSSound?
    private var completion: Task<Void, Never>?

    func start(_ bytes: Data, id: String, level: Double) -> Bool {
        stop()
        guard level > 0, let player = NSSound(data: bytes) else { return false }
        player.volume = Float(min(1, level))
        guard player.play() else { return false }
        sound = player
        current = id
        let duration = min(30, max(0.04, player.duration))
        completion = Task { [weak self] in
            do { try await Task.sleep(for: .seconds(duration)) } catch { return }
            self?.stop()
        }
        return true
    }

    func adjust(_ level: Double) {
        if level <= 0 { stop() } else { sound?.volume = Float(min(1, level)) }
    }

    func stop() {
        completion?.cancel()
        completion = nil
        sound?.stop()
        sound = nil
        current = nil
    }
}

struct SoundLibraryPage: View {
    @ObservedObject var prefs: Preferences
    let sounds: Soundboard
    let panel: Bool
    var close: () -> Void
    @ObservedObject var library: SoundLibrary = .shared
    @Environment(\.look) private var look
    @StateObject private var player = SoundAudition()
    @State private var individual = false
    @State private var search = ""
    @State private var editedOnly = false
    @State private var loading: String?
    @State private var request: UUID?
    @State private var message: String?

    private var pet: String { individual ? prefs.cat : "" }
    private var selectedName: String { prefs.displayName }
    private var items: [SoundChoice] {
        let term = search.trimmingCharacters(in: .whitespacesAndNewlines)
        return SoundChoice.choices(for: prefs.movement).filter { item in
            if editedOnly && library.entry(item.id, pet: pet) == nil { return false }
            let file = library.resolved(item.id, pet: pet).name ?? ""
            return term.isEmpty || [item.title, item.group, file].contains { $0.localizedCaseInsensitiveContains(term) }
        }
    }

    var body: some View {
        VStack(spacing: panel ? 10 : 14) {
            HStack(spacing: 12) {
                Text("Sound library").font(.round(panel ? 20 : 25, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                SettingsDone(close: finish, side: 15)
            }
            if panel {
                scope
                master
            } else {
                HStack(alignment: .center, spacing: 26) {
                    scope.frame(maxWidth: 342)
                    master
                }
            }
            controls
            list
        }
        .foregroundStyle(look.ink)
        .padding(.horizontal, panel ? 17 : 28).frame(maxWidth: 900)
        .padding(.top, AppPages.head + 5).padding(.bottom, panel ? AppPages.foot + 9 : 22)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onExitCommand { if !search.isEmpty { search = "" } else { finish() } }
        .onChange(of: individual) { _, _ in cancelWork() }
        .onChange(of: search) { _, _ in player.stop() }
        .onChange(of: editedOnly) { _, _ in player.stop() }
        .onChange(of: prefs.cat) { _, _ in cancelWork() }
        .onChange(of: prefs.movement) { _, _ in cancelWork() }
        .onChange(of: prefs.sound) { _, on in if !on { player.stop() } }
        .onChange(of: prefs.effectVolume) { _, _ in adjustPreview() }
        .onChange(of: library.revision) { _, _ in adjustPreview() }
        .onReceive(NotificationCenter.default.publisher(for: NSWindow.willCloseNotification)) { note in
            if let w = note.object as? NSWindow, !(w is NSSavePanel) { player.stop() }
        }
        .onDisappear { cancelWork(); try? library.flush() }
        .onReceive(NotificationCenter.default.publisher(for: NSWindow.didMiniaturizeNotification)) { _ in player.stop() }
        .alert("Sound library", isPresented: Binding(get: { message != nil }, set: { if !$0 { message = nil } })) {
            Button("OK") { message = nil }
        } message: { Text(message ?? "") }
    }

    private var scope: some View {
        VStack(alignment: .leading, spacing: 6) {
            PetSegments(title: "Apply changes to", items: [false, true], selection: $individual,
                        label: { $0 ? "Just this pet" : "All pets" }, height: 30)
            Text(individual ? "Only \(selectedName) will use these edits." : "Shared defaults for pets that use each sound.")
                .font(.round(12, .medium)).foregroundStyle(look.soft).lineLimit(1).truncationMode(.middle)
                .help(individual ? selectedName : "Edit a voice by selecting a pet that uses it.")
        }
    }

    private var master: some View {
        HStack(spacing: 10) {
            Toggle("Sounds", isOn: $prefs.sound).toggleStyle(.switch).controlSize(.small)
                .font(.round(14, .bold)).tint(look.strong)
            Divider().frame(height: 18)
            Image(systemName: prefs.sound && prefs.effectVolume > 0 ? "speaker.wave.2.fill" : "speaker.slash.fill")
                .font(.system(size: 14)).accessibilityHidden(true)
            Slider(value: $prefs.effectVolume, in: 0...1) { Text("Master volume") }
                .labelsHidden().tint(look.strong)
            Text(percent(prefs.effectVolume)).monospacedDigit().font(.round(13)).frame(width: 43, alignment: .trailing)
        }
        .padding(.horizontal, 12).frame(height: panel ? 38 : 48)
        .background(look.pale, in: RoundedRectangle(cornerRadius: 14))
        .help("Master volume for all pet sounds and previews")
    }

    private var controls: some View {
        HStack(spacing: 8) {
            HStack(spacing: 7) {
                Image(systemName: "magnifyingglass").foregroundStyle(look.soft)
                TextField("Find a sound", text: $search).textFieldStyle(.plain).font(.round(14, .medium))
                if !search.isEmpty {
                    Button { search = "" } label: { Image(systemName: "xmark.circle.fill") }
                        .buttonStyle(.plain).accessibilityLabel("Clear search")
                }
            }
            .padding(.horizontal, 12).frame(height: 33)
            .background(look.pale, in: RoundedRectangle(cornerRadius: 11))
            Button { editedOnly.toggle() } label: {
                Label("Edited", systemImage: editedOnly ? "checkmark.circle.fill" : "line.3.horizontal.decrease")
            }
            .press(Press(kind: editedOnly ? .strong : .pale, height: 33, side: 10, size: 13))
            .accessibilityValue(editedOnly ? "On" : "Off")
                .help("Show only changes for this selection")
        }
    }

    @ViewBuilder private var list: some View {
        let entries = items
        VStack(spacing: 0) {
            if entries.isEmpty {
                Spacer()
                Image(systemName: "waveform").font(.title2)
                Text(editedOnly ? "No matching edits" : "No matching sounds").font(.round(16, .bold)).padding(.top, 8)
                Button("Show all sounds") { editedOnly = false; search = "" }.press(.pill()).padding(.top, 12)
                Spacer()
            } else {
                ScrollView {
                    LazyVStack(spacing: 0) {
                        ForEach(Array(entries.enumerated()), id: \.element.id) { index, item in
                            if index == 0 || item.group != entries[index-1].group {
                                HStack(spacing: 6) {
                                    Image(systemName: item.symbol)
                                    Text(item.group).font(.round(13, .bold))
                                    Spacer()
                                }
                                .foregroundStyle(look.soft).font(.system(size: 13, weight: .bold))
                                .padding(.top, 14).padding(.bottom, 3).accessibilityAddTraits(.isHeader)
                            } else { Divider() }
                            soundRow(item)
                        }
                    }
                    .padding(.horizontal, panel ? 12 : 18).padding(.bottom, 12)
                }
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(look.card, in: RoundedRectangle(cornerRadius: 19))
        .clipShape(RoundedRectangle(cornerRadius: 19))
        .environment(\.look, look.onCard)
    }

    private func percent(_ value: Double) -> String { "\(Int((value * 100).rounded()))%" }

    private func soundRow(_ item: SoundChoice) -> some View {
        let id = item.id
        let value = library.resolved(id, pet: pet)
        let override = library.entry(id, pet: pet) != nil
        let source = value.name ?? "Original"
        let origin = individual ? (override ? "This pet" : "All pets") + " · " : ""
        let playing = player.current == id
        let muted = !prefs.sound || prefs.effectVolume <= 0 || value.level <= 0
        let level = Binding<Double>(
            get: { library.resolved(id, pet: pet).level },
            set: { x in change { try library.setLevel((100 * x).rounded() / 100, cue: id, pet: pet) } })
        let volume = HStack(spacing: 6) {
            Slider(value: level, in: 0...1) { Text("\(item.title) volume") }
                .labelsHidden().tint(look.strong)
            Text(percent(value.level)).monospacedDigit().font(.round(13)).frame(width: 43, alignment: .trailing)
        }
        return VStack(spacing: 3) {
            HStack(spacing: panel ? 9 : 13) {
                Button { audition(item) } label: {
                    Image(systemName: playing ? "stop.fill" : muted ? "speaker.slash.fill" : "play.fill")
                }
                .press(.disc(32, size: 13, on: playing))
                .disabled(muted && !playing)
                .accessibilityLabel((playing ? "Stop " : "Preview ") + item.title)
                .help(muted ? "Enable Sounds and raise the volume to preview" : "Preview " + item.title)
                VStack(alignment: .leading, spacing: 1) {
                    Text(item.title).font(.round(15, .bold))
                    Text(origin + source).font(.round(12, .medium)).foregroundStyle(look.soft)
                        .lineLimit(1).truncationMode(.middle).help(origin + source)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                if !panel { volume.frame(minWidth: 130, idealWidth: 210, maxWidth: 260) }
                if loading == id { ProgressView().controlSize(.small).frame(width: 56) }
                else {
                    Button("Replace…") { choose(item) }.press(Press(kind: .pale, height: 30, side: 9, size: 13))
                        .disabled(loading != nil).accessibilityLabel("Replace \(item.title)")
                        .help("Choose a local audio file up to 30 seconds and 64 MB")
                }
                Menu {
                    Button("Use original sound") { edit(id) { try library.useOriginal(id, pet: pet) } }
                        .disabled(value.fileID == nil)
                    Button(individual ? "Use all pets’ settings" : "Reset sound and volume") {
                        edit(id) { try library.restore(id, pet: pet) }
                    }.disabled(!override)
                } label: { Image(systemName: "ellipsis.circle").font(.system(size: 18)) }
                .menuStyle(.borderlessButton).menuIndicator(.hidden).fixedSize()
                .accessibilityLabel("\(item.title) options").help("Restore the original sound or reset this row")
            }
            if panel { volume.padding(.leading, 41) }
        }
        .padding(.vertical, panel ? 6 : 10)
    }

    private func change(_ action: () throws -> Void) {
        do { try action() } catch { message = error.localizedDescription }
    }

    private func edit(_ id: String, _ action: () throws -> Void) {
        if player.current == id { player.stop() }
        cancelImport()
        change(action)
    }

    private func cancelImport() { request = nil; loading = nil }
    private func cancelWork() { cancelImport(); player.stop() }
    private func finish() {
        cancelWork()
        change { try library.flush(); close() }
    }
    private func adjustPreview() {
        guard let id = player.current else { return }
        player.adjust(prefs.effectVolume * library.resolved(id, pet: pet).level)
    }

    private func choose(_ item: SoundChoice) {
        cancelWork()
        let picker = NSOpenPanel()
        picker.title = "Replace " + item.title
        picker.message = "Choose a local audio file up to 30 seconds and 64 MB. Shadow keeps a private copy."
        picker.prompt = "Choose Sound"
        picker.allowedContentTypes = SoundFileImport.extensions.compactMap { UTType(filenameExtension: $0) }
        picker.canChooseDirectories = false
        picker.allowsMultipleSelection = false
        let target = pet
        let ticket = UUID()
        request = ticket
        guard picker.runModal() == .OK, let url = picker.url, request == ticket else { cancelImport(); return }
        loading = item.id
        Task {
            do {
                let bytes = try await Task.detached(priority: .userInitiated) {
                    try SoundFileImport.read(url)
                }.value
                guard request == ticket, target == pet else { return }
                try library.replace(bytes, name: url.lastPathComponent, cue: item.id, pet: target)
            } catch {
                if request == ticket { message = error.localizedDescription }
            }
            if request == ticket { cancelImport() }
        }
    }

    private func audition(_ item: SoundChoice) {
        if player.current == item.id { player.stop(); return }
        player.stop()
        guard prefs.sound else { return }
        let setting = library.resolved(item.id, pet: pet)
        let bytes: Data?
        if setting.fileID != nil { bytes = library.audio(item.id, pet: pet) }
        else if let effect = item.effect { bytes = Soundboard.auditionData(effect: effect) }
        else if let cue = item.cue { bytes = sounds.auditionData(cue: cue) }
        else { bytes = nil }
        guard let bytes, player.start(bytes, id: item.id, level: setting.level * prefs.effectVolume) else {
            message = "Couldn’t play \(item.title). Choose another sound or restore the original."
            return
        }
    }
}
