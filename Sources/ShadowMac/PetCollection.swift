import SwiftUI
import UniformTypeIdentifiers

/// Shared between the menu panel and the window. Closing a view doesn't
/// start another transfer. Only the current pet is kept in memory.
final class PetDownloads: ObservableObject {
    typealias Entry = PetCatalog.Entry
    let supply: PetSupply
    @Published private(set) var installed: Set<String>
    @Published private(set) var current: String?
    @Published private(set) var fraction = 0.0
    @Published var issue: String?
    @Published var pack: URL?
    private var job: Task<Void, Never>?
    private var generation = UUID()
    init(supply: PetSupply = .shared) {
        self.supply = supply
        installed = Set(supply.files().map(CatModel.name))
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
            installed.remove(item.name)
            issue = nil
            prefs.objectWillChange.send()
        } catch { issue = error.localizedDescription }
    }
    @MainActor func install(_ requested: [Entry], prefs: Preferences, select: Bool) {
        guard current == nil else { return }
        let items = requested.filter { !installed.contains($0.name) && !$0.included }
        guard let first = items.first else { return }
        current = first.name
        fraction = 0
        issue = nil
        let from = pack
        let batch = UUID()
        let supply = supply
        generation = batch
        job = Task { @MainActor [weak self, weak prefs] in
            guard let self else { return }
            defer {
                current = nil
                job = nil
                generation = UUID()
                installed = Set(supply.files().map(CatModel.name))
                prefs?.objectWillChange.send()
            }
            do {
                for (i, entry) in items.enumerated() {
                    try Task.checkCancellation()
                    current = entry.name
                    fraction = Double(i) / Double(items.count)
                    let update: @MainActor @Sendable (Double) -> Void = { [weak self] progress in
                        guard let self, self.generation == batch, self.current == entry.name else { return }
                        self.fraction = (Double(i) + progress) / Double(items.count)
                    }
                    try await supply.fetch(entry, local: from) { progress in
                        DispatchQueue.main.async { update(progress) }
                    }
                    installed.insert(entry.name)
                    fraction = Double(i + 1) / Double(items.count)
                }
                if let prefs, !Task.isCancelled && select && prefs.collectionOpen {
                    prefs.useInstalled(first.name)
                }
            } catch {
                if !Task.isCancelled { issue = error.localizedDescription }
            }
        }
    }
    func cancel() { job?.cancel() }
}

extension Preferences {
    @MainActor func browse(_ family: PetSpecies? = nil, pending: PetFile? = nil) {
        page = .cats
        customizing = false
        collectionFamily = family
        pendingPet = pending
        collectionOpen = true
    }
    @MainActor func chooseDesign(_ id: String) {
        guard let template = profile(for: id).template else { return }
        if downloads.installed.contains(template) {
            collectionOpen = false
            if restoreID == id { restoreID = nil }
            cat = id
        } else {
            restoreID = id
            browse(CatModel.family(named: template))
        }
    }
    func protects(_ name: String) -> Bool {
        name == base || favoritePets.contains(name)
            || customIDs.contains(where: { profile(for: $0).template == name })
    }
    func libraryReason(_ name: String) -> String? {
        if name == base { return "In use" }
        if favoritePets.contains(name) { return "Favorite" }
        if customIDs.contains(where: { profile(for: $0).template == name }) { return "Saved design" }
        return nil
    }
    @MainActor func useInstalled(_ name: String) {
        guard downloads.supply.file(name) != nil else { return }
        if let recipe = pendingPet, recipe.template == name {
            importRecipe(recipe)
            return
        }
        let select = restoreID.flatMap { (profile(for: $0).template ?? $0) == name ? $0 : nil }
        if select != nil { restoreID = nil }
        collectionOpen = false
        cat = select ?? name
    }
    @MainActor func importRecipe(_ recipe: PetFile) {
        let files = downloads.supply.files()
        importing = true
        Task {
            defer { importing = false }
            do {
                let draft = try await Task.detached(priority: .userInitiated) {
                    try recipe.draft(files: files)
                }.value
                collectionOpen = false
                preview(draft)
            } catch { fileIssue = error.localizedDescription }
        }
    }
}

struct PetCollection: View {
    typealias Entry = PetCatalog.Entry
    @ObservedObject var prefs: Preferences
    @ObservedObject var shelf: PetDownloads
    let compact: Bool
    @Environment(\.look) private var look
    @State private var query = ""
    @State private var tab = Filter.all
    @State private var toAdd: [Entry] = []
    @State private var remove: Entry?
    private enum Filter: String, CaseIterable {
        case all = "All"
        case here = "On Mac"
        case loved = "Favorites"
        case more = "Available"
        case mine = "Mine"
    }
    private var entries: [Entry] { shelf.supply.entries }
    private var canDownload: Bool { shelf.supply.catalog != nil }
    private var family: PetSpecies? { prefs.collectionFamily }
    private var wanted: String? {
        prefs.pendingPet?.template ?? prefs.restoreID.map { prefs.profile(for: $0).template ?? $0 }
    }
    private var designs: [String] {
        guard tab == .mine else { return [] }
        let needle = query.trimmingCharacters(in: .whitespacesAndNewlines)
        return (family.map { prefs.designs(in: $0) } ?? prefs.customIDs).filter { id in
            let pet = prefs.profile(for: id)
            return needle.isEmpty
                || [prefs.name(for: id), pet.template ?? "", pet.movement?.title ?? ""].contains {
                    $0.localizedStandardContains(needle)
                }
        }.reversed()
    }
    private var filtered: [Entry] {
        let needle = query.trimmingCharacters(in: .whitespacesAndNewlines)
        return entries.filter { item in
            if let family, item.family != family { return false }
            switch tab {
            case .all: break
            case .mine: return false
            case .here: if !shelf.installed.contains(item.name) { return false }
            case .loved: if !prefs.favoritePets.contains(item.name) { return false }
            case .more: if shelf.installed.contains(item.name) { return false }
            }
            return needle.isEmpty
                || [item.name, item.family.title, item.breed, prefs.name(for: item.name)].contains {
                    $0.localizedStandardContains(needle)
                }
        }.sorted { a, b in
            if a.name == b.name { return false }
            if a.name == wanted { return true }
            if b.name == wanted { return false }
            if (a.name == prefs.base) != (b.name == prefs.base) { return a.name == prefs.base }
            let left = shelf.installed.contains(a.name)
            let right = shelf.installed.contains(b.name)
            return left == right ? a.name < b.name : left
        }
    }
    private func bytes(_ items: [Entry]) -> String {
        ByteCountFormatter.string(
            fromByteCount: items.reduce(0) { $0 + Int64($1.length) }, countStyle: .file)
    }
    var body: some View {
        let list = filtered
        let personal = designs
        let available = list.filter { !shelf.installed.contains($0.name) }
        let extras = entries.filter { !$0.included && shelf.installed.contains($0.name) }
        VStack(alignment: .leading, spacing: compact ? 10 : 14) {
            HStack(spacing: 10) {
                Button {
                    prefs.collectionOpen = false
                } label: {
                    Image(systemName: "chevron.backward")
                }
                .press(.disc(36, size: 15)).keyboardShortcut(.cancelAction).accessibilityLabel(
                    "Back to Pets")
                VStack(alignment: .leading, spacing: 1) {
                    Text("Pet library").font(.round(compact ? 22 : 27, .heavy))
                    Text(
                        "\(shelf.installed.count) of \(entries.count) on this Mac"
                            + (extras.isEmpty ? "" : "  ·  \(bytes(extras)) extra")
                    )
                    .font(.round(compact ? 11 : 13, .medium)).foregroundStyle(look.soft)
                }
                Spacer(minLength: 1)
                Menu {
                    if canDownload {
                        Button("Use a local pack…") { shelf.pickFile() }
                        if let pack = shelf.pack {
                            Button("Stop using \(pack.lastPathComponent)") { shelf.pack = nil }
                        }
                        Divider()
                        Button("Get \(available.count) pets · \(bytes(available))") { toAdd = available }
                            .disabled(available.isEmpty || shelf.current != nil)
                        Button("Show installed pets") { tab = .here }
                    }
                    Button("Import pet or animation…") {
                        prefs.collectionOpen = false
                        prefs.openEditor?()
                        PetExchange.choose(prefs)
                    }
                    Button("Import geometry only…") {
                        prefs.collectionOpen = false
                        prefs.openEditor?()
                        PetExchange.choose(prefs, bodyOnly: true)
                    }
                } label: {
                    Image(systemName: "ellipsis.circle").font(.system(size: 21, weight: .medium))
                }
                .menuStyle(.borderlessButton).menuIndicator(.hidden).fixedSize().accessibilityLabel(
                    "Pet library options")
            }
            HStack(spacing: 9) {
                HStack(spacing: 6) {
                    Image(systemName: "magnifyingglass").foregroundStyle(look.soft)
                    TextField("Search pets", text: $query).textFieldStyle(.plain).font(.round(14, .medium))
                    if !query.isEmpty {
                        Button {
                            query = ""
                        } label: {
                            Image(systemName: "xmark.circle.fill")
                        }
                        .buttonStyle(.plain).accessibilityLabel("Clear search")
                    }
                }.padding(.horizontal, 11).frame(maxWidth: .infinity).frame(height: 36)
                    .background(look.full, in: RoundedRectangle(cornerRadius: 12))
                Menu {
                    Picker("Family", selection: $prefs.collectionFamily) {
                        Text("All families").tag(PetSpecies?.none)
                        ForEach(PetSpecies.allCases, id: \.self) { f in Text(f.title).tag(Optional(f)) }
                    }
                } label: {
                    Text(family?.title ?? "All families").font(.round(14, .bold))
                }
                .menuStyle(.borderlessButton).padding(.horizontal, 11)
                .frame(width: compact ? 131 : 172, height: 36)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 12))
            }
            PetSegments(
                title: "Show",
                items: Filter.allCases.filter {
                    (canDownload || $0 != .more) && (!prefs.customIDs.isEmpty || $0 != .mine)
                },
                selection: $tab, label: { $0.rawValue }, height: compact ? 27 : 30
            )
            .frame(maxWidth: 528)
            if let key = shelf.current {
                HStack(spacing: 8) {
                    Text("Getting \(key)").font(.round(13, .semibold))
                    ProgressView(value: shelf.fraction).progressViewStyle(.linear).tint(look.ink)
                    Button("Cancel") { shelf.cancel() }.buttonStyle(.plain).font(.round(13, .bold))
                }
            } else if let issue = shelf.issue {
                HStack {
                    Text(issue).font(.round(13, .medium)).fixedSize(horizontal: false, vertical: true)
                    Button("Pack…") { shelf.pickFile() }.press(.pale(31))
                    Button {
                        shelf.issue = nil
                    } label: {
                        Image(systemName: "xmark")
                    }
                    .buttonStyle(.plain).accessibilityLabel("Dismiss")
                }
            } else if let wanted, let item = entries.first(where: { $0.name == wanted }) {
                HStack {
                    Text(
                        prefs.pendingPet != nil
                            ? "Your import needs \(wanted)." : "Bring \(wanted) back to your desktop."
                    )
                    .font(.round(14, .semibold)).fixedSize(horizontal: false, vertical: true)
                    Spacer()
                    Button(shelf.installed.contains(wanted) ? "Use" : "Get \(wanted)") { activate(item) }
                        .press(.strong(34))
                }
            } else if let pack = shelf.pack {
                Label("Local pack  ·  " + pack.lastPathComponent, systemImage: "externaldrive")
                    .lineLimit(1).font(.round(12, .medium)).foregroundStyle(look.soft)
            }
            if list.isEmpty && personal.isEmpty {
                VStack(spacing: 13) {
                    Image(systemName: tab == .loved ? "heart" : "magnifyingglass").font(.system(size: 27))
                    Text(
                        tab == .loved && prefs.favoritePets.isEmpty
                            ? "Tap a heart to save a favorite."
                            : tab == .mine
                                ? "No saved designs match this search."
                                : tab == .more && shelf.installed.count == entries.count
                                    ? "All pets are installed." : "No matching pets"
                    )
                    .font(.round(16, .semibold))
                    Button("Show all pets") {
                        query = ""
                        tab = .all
                        prefs.collectionFamily = nil
                    }.press(.pale(36))
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                ScrollView {
                    LazyVGrid(
                        columns: [
                            GridItem(
                                .adaptive(minimum: compact ? 151 : 182, maximum: 292),
                                spacing: compact ? 9 : 14)
                        ],
                        spacing: compact ? 9 : 14
                    ) {
                        ForEach(personal, id: \.self) { id in design(id) }
                        ForEach(list) { item in cell(item) }
                    }.padding(.vertical, 3).padding(.horizontal, 2)
                }.scrollBounceBehavior(.basedOnSize)
                    .id((family?.rawValue ?? "all") + tab.rawValue + query)
            }
        }
        .padding(.horizontal, compact ? 16 : 30).padding(.top, compact ? 16 : 34).padding(.bottom, 14)
        .foregroundStyle(look.ink).background(look.page)
        .confirmationDialog(
            "Get \(toAdd.count) pets?",
            isPresented: Binding(
                get: { !toAdd.isEmpty }, set: { if !$0 { toAdd = [] } }), titleVisibility: .visible
        ) {
            Button("Get \(bytes(toAdd))") { shelf.install(toAdd, prefs: prefs, select: false) }
        } message: {
            Text("Only the pets shown by your filters will be added. You can remove them here later.")
        }
        .alert(
            "Remove this download?",
            isPresented: Binding(get: { remove != nil }, set: { if !$0 { remove = nil } }),
            presenting: remove
        ) { item in
            Button("Remove \(item.name)", role: .destructive) { shelf.remove(item, prefs: prefs) }
            Button("Cancel", role: .cancel) {}
        } message: { item in
            Text(
                "Frees \(item.sizeText). Settings and outfits stay on this Mac. You can get \(item.name) again."
            )
        }
    }

    private func design(_ id: String) -> some View {
        let p = prefs.profile(for: id)
        let template = p.template ?? "Shadow"
        let display = prefs.name(for: id)
        let ready = shelf.installed.contains(template)
        let active = prefs.cat == id
        let moves = p.movement ?? CatModel.family(named: template)
        let count = p.assignedActions?.count ?? 0
        return VStack(spacing: 6) {
            Group {
                if let face = prefs.thumbnail(for: id) ?? shelf.supply.face(template) {
                    Image(nsImage: face).resizable().scaledToFit()
                } else {
                    Image(systemName: "pawprint.fill")
                }
            }.frame(width: compact ? 71 : 92, height: compact ? 71 : 92)
                .background(look.pale, in: Circle()).clipShape(Circle())
            Text(display).font(.round(compact ? 16 : 18, .bold)).lineLimit(1).minimumScaleFactor(0.68)
            Text(
                ready
                    ? moves.rawValue.capitalized + (count == 0 ? "" : " · \(count) edited")
                    : "Needs " + template
            )
            .font(.round(compact ? 11.5 : 13, .medium)).lineLimit(1).foregroundStyle(look.soft)
            HStack(spacing: 5) {
                Button {
                    prefs.chooseDesign(id)
                    if !ready {
                        tab = .all
                        query = ""
                    }
                } label: {
                    Text(ready ? (active ? "Selected" : "Use") : "Restore")
                }
                .press(
                    Press(
                        kind: active || !ready ? .strong : .pale, height: 32, side: 10, size: 13, wide: true
                    )
                )
                .accessibilityLabel((ready ? "Use " : "Restore ") + display)
                if ready {
                    Button {
                        prefs.chooseDesign(id)
                        prefs.customize()
                    } label: {
                        Image(systemName: "pencil")
                    }
                    .press(.disc(32, size: 14)).accessibilityLabel("Customize " + display)
                }
            }
        }.padding(compact ? 9 : 12).frame(maxWidth: .infinity)
            .background(look.card, in: RoundedRectangle(cornerRadius: 20))
            .overlay(
                RoundedRectangle(cornerRadius: 20).strokeBorder(active ? look.strong : .clear, lineWidth: 2)
            )
    }

    private func activate(_ pet: Entry) {
        if shelf.installed.contains(pet.name) {
            prefs.useInstalled(pet.name)
        } else {
            shelf.install([pet], prefs: prefs, select: true)
        }
    }

    private func cell(_ pet: Entry) -> some View {
        let id = pet.name
        let here = shelf.installed.contains(id)
        let chosen = prefs.cat == id
        let loved = prefs.favoritePets.contains(id)
        return VStack(spacing: 6) {
            ZStack(alignment: .topTrailing) {
                Button {
                    activate(pet)
                } label: {
                    Group {
                        if let image = shelf.supply.face(id) {
                            Image(nsImage: image).resizable().interpolation(.high).scaledToFit()
                        } else {
                            Image(systemName: "pawprint.fill").font(.system(size: 36))
                        }
                    }.frame(width: compact ? 71 : 92, height: compact ? 71 : 92)
                        .background(look.pale, in: Circle()).clipShape(Circle())
                        .frame(maxWidth: .infinity).contentShape(Rectangle())
                }.buttonStyle(.plain)
                    .disabled(!here && shelf.current != nil)
                    .accessibilityLabel((here ? "Use " : "Get ") + id)
                Button {
                    if loved { prefs.favoritePets.remove(id) } else { prefs.favoritePets.insert(id) }
                } label: {
                    Image(systemName: loved ? "heart.fill" : "heart").font(
                        .system(size: 16, weight: .semibold)
                    ).frame(width: 28, height: 28)
                }
                .buttonStyle(.plain).accessibilityLabel((loved ? "Unfavorite " : "Favorite ") + id)
                .help(loved ? "Remove from favorites" : "Keep in favorites")
            }
            VStack(spacing: 2) {
                Text(prefs.name(for: id)).font(.round(compact ? 16 : 18, .bold))
                Text(pet.breed).font(.round(compact ? 11.5 : 13, .medium)).foregroundStyle(look.soft)
            }.lineLimit(1).minimumScaleFactor(0.75).frame(maxWidth: .infinity)
            HStack(spacing: 6) {
                Button {
                    activate(pet)
                } label: {
                    if here {
                        Text(chosen ? "Selected" : "Use")
                    } else if shelf.current == id {
                        Text("Getting…")
                    } else {
                        Label("Get · " + pet.sizeText, systemImage: "arrow.down.circle")
                    }
                }.press(
                    Press(
                        kind: here && !chosen ? .pale : .strong, height: 32, side: 10, size: 13, wide: true)
                )
                .disabled(!here && shelf.current != nil)
                .accessibilityLabel((here ? (chosen ? "Using " : "Use ") : "Download ") + id)
                if here && !pet.included {
                    if let reason = prefs.libraryReason(id) {
                        Image(systemName: "checkmark.circle").foregroundStyle(look.soft)
                            .help("Kept on this Mac · " + reason).accessibilityLabel(reason)
                    } else {
                        Button {
                            remove = pet
                        } label: {
                            Image(systemName: "minus.circle")
                        }
                        .press(.disc(30, size: 14)).disabled(shelf.current != nil)
                        .accessibilityLabel("Remove \(id) download").help("Free " + pet.sizeText)
                    }
                }
            }
        }
        .padding(compact ? 9 : 12).background(
            look.card, in: RoundedRectangle(cornerRadius: 20, style: .continuous)
        )
        .overlay(
            RoundedRectangle(cornerRadius: 20).strokeBorder(chosen ? look.strong : .clear, lineWidth: 2))
    }
}
