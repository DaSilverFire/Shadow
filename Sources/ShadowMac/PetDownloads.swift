import SwiftUI
import UniformTypeIdentifiers

/// Shared between the menu panel and the window. Closing a view doesn't
/// start another transfer. Only the current pet is kept in memory.
final class PetDownloads: ObservableObject {
    typealias Entry = PetCatalog.Entry
    let supply: PetSupply
    @Published private(set) var installed: Set<String>
    // A verified previous edition remains selectable during an update.
    @Published private(set) var updates: Set<String>
    private var revisions: [String: UInt64] = [:]
    func revision(for name: String) -> UInt64 { revisions[name, default: 0] }
    @Published private(set) var current: String?
    @Published private(set) var fraction = 0.0
    @Published var issue: String?
    @Published var pack: URL?
    private var job: Task<Void, Never>?
    private var generation = UUID()
    init(supply: PetSupply = .shared) {
        self.supply = supply
        installed = Set(supply.files().map(CatModel.name))
        updates = supply.updates()
    }
    @MainActor func choosePack(_ url: URL) throws {
        try supply.matchesPack(url)
        pack = url
        issue = nil
    }
    @MainActor func pickFile() {
        let chooser = NSOpenPanel()
        chooser.canChooseDirectories = false
        chooser.allowsMultipleSelection = false
        chooser.message =
            "Choose Shadow’s optional pets for this version. Only pets you select will be installed."
        chooser.prompt = "Use Pack"
        if let type = UTType(filenameExtension: "shadowpack") { chooser.allowedContentTypes = [type] }
        chooser.begin { [weak self] result in
            guard result == .OK, let url = chooser.url else { return }
            do { try self?.choosePack(url) } catch { self?.issue = error.localizedDescription }
        }
    }
    @MainActor func remove(_ item: Entry, prefs: Preferences) {
        guard !prefs.protects(item.name), current == nil else { return }
        do {
            try supply.remove(item)
            updates.remove(item.name)
            installed.remove(item.name)
            issue = nil
            prefs.objectWillChange.send()
        } catch { issue = error.localizedDescription }
    }

    /// Editing a selection never starts a transfer. The two library surfaces share the selection.
    @Published private(set) var selection: Set<String>?
    @Published private(set) var completed = 0
    @Published private(set) var pending = Set<String>()
    @Published var notice: String?
    private(set) var total = 0
    private var received: [String: Double] = [:]
    private var expected = 0.0

    var selectedPets: [Entry] {
        guard let selection else { return [] }
        return supply.entries.filter { selection.contains($0.name) && available($0) }
    }

    func available(_ entry: Entry) -> Bool {
        !entry.included && (!installed.contains(entry.name) || updates.contains(entry.name))
    }

    @MainActor func beginSelection() {
        guard current == nil, selection == nil, supply.entries.contains(where: available) else { return }
        issue = nil
        notice = nil
        selection = []
    }

    @MainActor func endSelection() {
        guard current == nil else { return }
        selection = nil
        issue = nil
        notice = nil
    }

    @MainActor func toggle(_ entry: Entry) {
        guard current == nil, var updated = selection, available(entry), supply.entries.contains(entry)
        else { return }
        if !updated.insert(entry.name).inserted { updated.remove(entry.name) }
        selection = updated
    }

    /// Only affect entries shown by the current filter. Preserve choices made in other families.
    @MainActor func toggleShown(_ entries: [Entry]) {
        guard current == nil, var updated = selection else { return }
        let visible = Set(entries.map(\.name))
        let eligible = Set(supply.entries.filter { visible.contains($0.name) && available($0) }.map(\.name))
        guard !eligible.isEmpty else { return }
        if eligible.isSubset(of: updated) { updated.subtract(eligible) }
        else { updated.formUnion(eligible) }
        selection = updated
    }

    @MainActor func installSelected(prefs: Preferences) {
        install(selectedPets, prefs: prefs, select: false)
    }

    @MainActor private func report(_ progress: Double, item: Entry, batch: UUID) {
        guard generation == batch, pending.contains(item.name), expected > 0,
              progress.isFinite else { return }
        let amount = Double(item.length) * min(1, max(0, progress))
        let previous = received[item.name] ?? 0
        guard amount > previous else { return }
        received[item.name] = amount
        fraction = min(1, fraction + (amount - previous) / expected)
    }

    private enum Destination { case desktop, library, creator }

    @MainActor func install(_ requested: [Entry], prefs: Preferences, select: Bool) {
        install(requested, prefs: prefs, destination: select ? .desktop : .library)
    }

    /// The editor owns the preview. Fetching a rig must not select it on
    /// the desktop or discard a selection made in the other library window.
    @MainActor func prepare(_ item: Entry, prefs: Preferences) {
        install([item], prefs: prefs, destination: .creator)
    }

    @MainActor private func install(_ requested: [Entry], prefs: Preferences, destination: Destination) {
        guard current == nil else { return }
        var seen = Set<String>()
        let items = requested.filter {
            available($0) && supply.entries.contains($0) && seen.insert($0.name).inserted
        }
        guard let first = items.first else { return }
        let replacing = updates.intersection(seen)
        let batch = UUID()
        let from = pack
        let supply = self.supply
        // Keep only a pair of network slices in flight. Read an offline archive sequentially.
        let limit = supply.localPack(from) == nil ? 2 : 1
        total = items.count
        completed = 0
        expected = items.reduce(0) { $0 + Double($1.length) }
        received.removeAll(keepingCapacity: true)
        pending = seen
        generation = batch
        current = first.name
        fraction = 0
        issue = nil
        notice = nil
        if destination != .creator { selection = nil }
        job = Task { @MainActor [weak self, weak prefs] in
            guard let self else { return }
            do {
                try await withThrowingTaskGroup(of: Entry.self) { group in
                    var sent = 0
                    var active = 0
                    while sent < items.count || active > 0 {
                        try Task.checkCancellation()
                        while active < limit && sent < items.count {
                            let item = items[sent]
                            sent += 1
                            active += 1
                            let update: @MainActor @Sendable (Double) -> Void = { [weak self] value in
                                self?.report(value, item: item, batch: batch)
                            }
                            group.addTask {
                                try Task.checkCancellation()
                                try await supply.fetch(item, local: from) { value in
                                    DispatchQueue.main.async { update(value) }
                                }
                                return item
                            }
                        }
                        guard let finished = try await group.next() else { break }
                        active -= 1
                        self.report(1, item: finished, batch: batch)
                        self.pending.remove(finished.name)
                        self.updates.remove(finished.name)
                        self.installed.insert(finished.name)
                        self.completed += 1
                        if let next = items.first(where: { self.pending.contains($0.name) }) {
                            self.current = next.name
                        }
                    }
                }
            } catch {
                if !Task.isCancelled { issue = error.localizedDescription }
            }
            // A sibling can finish its atomic write while another request is cancelled.
            // Reconcile with verified files once every child has stopped before offering retry.
            installed = Set(supply.files().map(CatModel.name))
            updates = supply.updates()
            let currentFiles = installed.subtracting(updates)
            let unfinished = seen.subtracting(currentFiles)
            let replaced = replacing.intersection(currentFiles)
            for name in replaced { revisions[name, default: 0] &+= 1 }
            completed = total - unfinished.count
            generation = UUID()
            pending = []
            job = nil
            current = nil
            if destination == .creator {
                selection = selection?.subtracting(currentFiles)
                if unfinished.isEmpty { fraction = 1 }
            } else if unfinished.isEmpty {
                fraction = 1
                if destination == .desktop, replacing.isEmpty, let prefs, !Task.isCancelled,
                   prefs.collectionOpen {
                    prefs.useInstalled(first.name)
                } else if !replaced.isEmpty {
                    let added = completed - replaced.count
                    if added > 0 { notice = "Added \(added) · Updated \(replaced.count)" }
                    else { notice = completed == 1 ? "Updated one pet" : "Updated \(completed) pets" }
                } else if destination == .library {
                    notice = completed == 1 ? "Added one pet" : "Added \(completed) pets"
                }
            } else if destination == .library {
                selection = unfinished
                if Task.isCancelled {
                    notice = completed == 0 ? "Download cancelled" : "Kept \(completed) installed"
                }
            }
            if let prefs, replaced.contains(prefs.base) { prefs.onChange?() }
            prefs?.objectWillChange.send()
        }
    }
    func cancel() { job?.cancel() }
}
