import SwiftUI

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
        libraryReason(name) != nil
    }
    func libraryReason(_ name: String) -> String? {
        if name == base { return "In use" }
        if favoritePets.contains(name) { return "Favorite" }
        if living.layout.occupants.contains(where:{$0.member==name || $0.guestTemplate==name}) {
            return "Living Desktop"
        }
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
    let showFamilies: () -> Void
    @Environment(\.look) private var look
    @State private var query = ""
    @State private var tab = Filter.all
    @State private var chooseTab = SelectionTab.available
    private var reviewing: Bool { selecting && chooseTab == .selected }
    @FocusState private var searching: Bool
    @State private var toAdd: [Entry] = []
    @State private var remove: Entry?
    private enum Filter: String, CaseIterable {
        case all = "All"
        case here = "On Mac"
        case loved = "Favorites"
        case more = "Available"
        case mine = "Mine"
        case fresh = "New"
    }
    private enum SelectionTab: String, CaseIterable {
        case available = "Available"
        case loved = "Favorites"
        case fresh = "New"
        case selected = "Selected"
    }
    private var selecting: Bool { shelf.selection != nil }
    private var entries: [Entry] { shelf.supply.entries }
    private var canDownload: Bool { shelf.supply.catalog != nil }
    private var family: PetSpecies? { prefs.collectionFamily }
    private var wanted: String? {
        prefs.pendingPet?.template ?? prefs.restoreID.map { prefs.profile(for: $0).template ?? $0 }
    }
    private var designs: [String] {
        guard !selecting, tab == .mine else { return [] }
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
            if selecting && chooseTab == .selected {
                return shelf.available(item) && shelf.selection?.contains(item.name) == true
            }
            if let family, item.family != family { return false }
            if selecting {
                guard shelf.available(item) else { return false }
                if chooseTab == .fresh && CatModel.habitats[item.name] == nil { return false }
                if chooseTab == .loved && !prefs.favoritePets.contains(item.name) { return false }
            } else { switch tab {
            case .all: break
            case .fresh: if CatModel.habitats[item.name] == nil { return false }
            case .mine: return false
            case .here: if !shelf.installed.contains(item.name) { return false }
            case .loved: if !prefs.favoritePets.contains(item.name) { return false }
            case .more: if !shelf.available(item) { return false }
            } }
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
            if left != right { return left }
            let newPet = CatModel.habitats[a.name] != nil
            if newPet != (CatModel.habitats[b.name] != nil) { return newPet }
            return a.name < b.name
        }
    }
    private func bytes(_ items: [Entry], installed: Bool = false) -> String {
        let count = items.reduce(Int64(0)) { total, pet in
            total + Int64(installed ? shelf.supply.installedLength(pet) : pet.length)
        }
        return ByteCountFormatter.string(fromByteCount: count, countStyle: .file)
    }
    private func heading(_ list: [Entry], available: [Entry]) -> some View {
        let extras = entries.filter { !$0.included && shelf.installed.contains($0.name) }
        let shown = !query.isEmpty || family != nil || chooseTab == .loved || chooseTab == .fresh
        let allMarked = !available.isEmpty && available.allSatisfy { shelf.selection?.contains($0.name) == true }
        let availableText = "\(list.count) " + (list.count == 1 ? "pet" : "pets")
        return HStack(spacing: compact ? 8 : 10) {
            Button {
                if selecting { shelf.endSelection() }
                else { prefs.collectionOpen = false }
            } label: {
                Image(systemName: selecting ? "xmark" : "chevron.backward")
            }
            .press(.disc(36, size: 15)).keyboardShortcut(searching ? nil : .cancelAction)
            .accessibilityLabel(selecting ? "Cancel selection" : "Back to Pets")
            .accessibilityIdentifier("library.back")
            .help(selecting ? "Cancel selection" : "Back to Pets")
            VStack(alignment: .leading, spacing: 1) {
                Text(selecting ? "Select pets" : "Pet library").font(.round(compact ? 22 : 27, .heavy))
                    .accessibilityAddTraits(.isHeader)
                if selecting {
                    Text(availableText + (reviewing ? " selected" : " available"))
                        .font(.round(compact ? 12 : 13, .medium)).foregroundStyle(look.soft)
                } else {
                    Text("\(shelf.installed.count) of \(entries.count) on this Mac"
                         + (extras.isEmpty || compact ? "" : "  ·  \(bytes(extras, installed: true)) extra"))
                        .font(.round(compact ? 11 : 13, .medium)).foregroundStyle(look.soft)
                }
            }.lineLimit(1).minimumScaleFactor(0.8)
            Spacer(minLength: 0)
            if selecting {
                let scope = shown && !reviewing ? "shown" : "all"
                Button((allMarked ? "Clear " : "Select ") + scope) {
                    shelf.toggleShown(available)
                }
                .press(Press(height: 34, side: compact ? 11 : 15, size: 14))
                .disabled(available.isEmpty)
                .accessibilityIdentifier("library.selectShown")
                .help((allMarked ? "Uncheck" : "Check") + " the \(available.count) pets shown here")
            } else if canDownload && (shelf.installed.count < entries.count || !shelf.updates.isEmpty) && shelf.current == nil {
                Button {
                    searching = false
                    chooseTab = tab == .fresh && available.contains(where: { CatModel.habitats[$0.name] != nil }) ? .fresh : (tab == .loved && !available.isEmpty ? .loved : .available)
                    shelf.beginSelection()
                } label: {
                    HStack(spacing: 5) {
                        Image(systemName: "checkmark.circle")
                        Text("Select")
                    }
                }
                .press(Press(height: 34, side: compact ? 11 : 15, size: 14))
                .help("Choose several pets to install together")
                .accessibilityLabel("Select multiple pets")
                .accessibilityIdentifier("library.select")
            }
            options(available)
        }
        .background {
            if !compact {
                BookShelf().frame(width: 111, height: 65)
            }
        }
    }

    private func options(_ available: [Entry]) -> some View {
        Menu {
            if canDownload {
                Button("Use a local pack…") { shelf.pickFile() }.disabled(shelf.current != nil)
                if let pack = shelf.pack {
                    Button("Stop using \(pack.lastPathComponent)") { shelf.pack = nil }
                        .disabled(shelf.current != nil)
                }
                if !selecting {
                    Divider()
                    let missing = available.filter { !shelf.installed.contains($0.name) }
                    let updates = available.filter { shelf.updates.contains($0.name) }
                    if !updates.isEmpty {
                        Button("Update installed pets · \(bytes(updates))") { toAdd = updates }
                            .disabled(shelf.current != nil)
                    }
                    Button("Get \(missing.count) pets · \(bytes(missing))") { toAdd = missing }
                        .disabled(missing.isEmpty || shelf.current != nil)
                    Button("Show installed pets") { tab = .here }
                }
            }
            if !selecting {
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
            }
        } label: {
            Image(systemName: "ellipsis.circle").font(.system(size: 21, weight: .medium))
        }
        .menuStyle(.borderlessButton).menuIndicator(.hidden).fixedSize()
        .accessibilityLabel("Pet library options")
    }

    @ViewBuilder private var filterTabs: some View {
        if selecting {
            PetSegments(title: "Selection", items: SelectionTab.allCases, selection: $chooseTab,
                        label: { $0 == .selected ? "Selected (\(shelf.selection?.count ?? 0))" : $0.rawValue },
                        height: compact ? 27 : 30)
        } else {
            PetSegments(title: "Show", items: Filter.allCases.filter {
                (canDownload || $0 != .more) && (!prefs.customIDs.isEmpty || $0 != .mine)
            }, selection: $tab, label: { item in
                if compact && !prefs.customIDs.isEmpty {
                    if item == .here { return "Here" }
                    if item == .loved { return "Loved" }
                    if item == .more { return "Get" }
                }
                return item.rawValue
            }, spoken: { $0.rawValue }, height: compact ? 27 : 30)
        }
    }

    @ViewBuilder private var search: some View {
        if !reviewing {
            HStack(spacing: 9) {
                HStack(spacing: 6) {
                    Image(systemName: "magnifyingglass").foregroundStyle(look.soft)
                    TextField("Search pets", text: $query).textFieldStyle(.plain).font(.round(14, .medium))
                        .focused($searching).accessibilityIdentifier("library.search")
                        .onExitCommand {
                            if query.isEmpty { searching = false } else { query = "" }
                        }
                    if !query.isEmpty {
                        Button { query = ""; searching = true } label: { Image(systemName: "xmark.circle.fill") }
                            .buttonStyle(.plain).accessibilityLabel("Clear search")
                    }
                }
                .padding(.horizontal, 11).frame(minWidth: 142, maxWidth: .infinity).frame(height: 36)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 12))
                .overlay(FocusRing(on: searching, corner: 12, gap: 0))
                FamilyButton(family: family, supply: shelf.supply, filter: true) {
                    searching = false
                    showFamilies()
                }.frame(width: compact ? 144 : 153)
            }
        }
    }

    @ViewBuilder private var filters: some View {
        if compact {
            filterTabs
            search
        } else {
            HStack(spacing: 14) {
                filterTabs.frame(minWidth: 355, maxWidth: 423)
                if reviewing { Spacer() }
                else { search }
            }
        }
    }

    var body: some View {
        let list = filtered
        let personal = designs
        let available = list.filter(shelf.available)
        let selected = shelf.selectedPets
        VStack(alignment: .leading, spacing: compact ? 10 : 12) {
            heading(list, available: available)
            filters
            if let key = shelf.current {
                HStack(spacing: 8) {
                    let verb = shelf.updates.contains(key) ? "Updating" : "Getting"
                    Text(shelf.total == 1 ? "\(verb) \(key)" : "Installed \(shelf.completed) of \(shelf.total)")
                        .font(.round(13, .semibold)).monospacedDigit().lineLimit(1)
                    ProgressView(value: shelf.fraction).progressViewStyle(.linear).tint(look.ink)
                        .accessibilityLabel("Installing pets")
                    Button("Cancel") { shelf.cancel() }.press(Press(height: 29, side: 11, size: 13))
                        .accessibilityIdentifier("library.cancelTransfer")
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
            } else if let notice = shelf.notice {
                HStack(spacing: 8) {
                    Label(notice, systemImage: selecting ? "pause.circle" : "checkmark.circle.fill")
                        .font(.round(14, .semibold))
                    Spacer(minLength: 0)
                    if !selecting {
                        Button("Show on Mac") {
                            tab = .here
                            query = ""
                            prefs.collectionFamily = nil
                            shelf.notice = nil
                        }.press(Press(height: 29, side: 10, size: 13))
                    }
                    Button { shelf.notice = nil } label: { Image(systemName: "xmark") }
                        .press(.disc(26, size: 11)).accessibilityLabel("Dismiss")
                }
            } else if !selecting, let wanted, let item = entries.first(where: { $0.name == wanted }) {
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
                        reviewing ? "No pets selected yet."
                        : selecting ? "No available pets match."
                        : tab == .loved && prefs.favoritePets.isEmpty
                            ? "Tap a heart to save a favorite."
                            : tab == .mine
                                ? "No saved designs match this search."
                                : tab == .more && shelf.installed.count == entries.count && shelf.updates.isEmpty
                                    ? "All pets are installed." : "No matching pets"
                    )
                    .font(.round(16, .semibold))
                    Button(reviewing ? "Choose pets" : "Show all pets") {
                        if !reviewing {
                            query = ""
                            tab = .all
                            prefs.collectionFamily = nil
                        }
                        chooseTab = .available
                    }.press(.pale(36))
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                ScrollView {
                    LazyVGrid(
                        columns: [
                            GridItem(
                                .adaptive(minimum: compact ? 151 : 161, maximum: 292),
                                spacing: compact ? 9 : 12)
                        ],
                        spacing: compact ? 9 : 12
                    ) {
                        ForEach(personal, id: \.self) { id in design(id) }
                        ForEach(list) { item in
                            if let selected = shelf.selection {
                                PickPetCard(pet: item, title: prefs.name(for: item.name),
                                            selected: selected.contains(item.name),
                                            update: shelf.updates.contains(item.name),
                                            supply: shelf.supply, compact: compact) {
                                    shelf.toggle(item)
                                }
                            } else { cell(item) }
                        }
                    }.padding(.vertical, 3).padding(.horizontal, 2)
                }.scrollBounceBehavior(.basedOnSize)
                    .id((family?.rawValue ?? "all") + (selecting ? chooseTab.rawValue : tab.rawValue) + query)
            }
            if selecting {
                PetSelectionBar(shelf: shelf, pets: selected, size: bytes(selected), compact: compact) {
                    shelf.installSelected(prefs: prefs)
                }
            }
        }
        .onChange(of: selecting, initial: true) { _, active in
            if active && !selected.isEmpty { chooseTab = .selected }
        }
        .onChange(of: chooseTab) { _, _ in searching = false }
        .padding(.horizontal, compact ? 16 : 26).padding(.top, compact ? 16 : 35).padding(.bottom, 14)
        .foregroundStyle(look.ink).background(look.page)
        .confirmationDialog(
            updating ? "Update \(toAdd.count) pets?" : "Get \(toAdd.count) pets?",
            isPresented: Binding(
                get: { !toAdd.isEmpty }, set: { if !$0 { toAdd = [] } }), titleVisibility: .visible
        ) {
            Button((updating ? "Update " : "Get ") + bytes(toAdd)) {
                shelf.install(toAdd, prefs: prefs, select: false)
            }
        } message: {
            Text(updating ? "Keep your active pet, saved designs and outfits. Each model is checked before replacing the old one."
                          : "Only the pets shown by your filters will be added. You can remove them here later.")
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
                "Frees \(bytes([item], installed: true)). Settings and outfits stay on this Mac. You can get \(item.name) again."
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
        return VStack(spacing: 5) {
            AlbumPortrait(family: moves, face: prefs.thumbnail(for: id) ?? shelf.supply.face(template),
                          side: compact ? 66 : 72)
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

    private var updating: Bool {
        !toAdd.isEmpty && toAdd.allSatisfy { shelf.updates.contains($0.name) }
    }

    private func activate(_ pet: Entry) {
        if shelf.installed.contains(pet.name) {
            prefs.useInstalled(pet.name)
        } else {
            shelf.install([pet], prefs: prefs, select: true)
        }
    }

    @ViewBuilder private func keepOrRemove(_ pet: Entry) -> some View {
        let id = pet.name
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
            .accessibilityLabel("Remove \(id) download").help("Free " + bytes([pet], installed: true))
        }
    }

    private func cell(_ pet: Entry) -> some View {
        let id = pet.name
        let here = shelf.installed.contains(id)
        let refresh = shelf.updates.contains(id)
        let chosen = prefs.cat == id
        let loved = prefs.favoritePets.contains(id)
        return VStack(spacing: 5) {
            ZStack(alignment: .topTrailing) {
                Button {
                    activate(pet)
                } label: {
                    AlbumPortrait(family: pet.family, face: shelf.supply.face(id), side: compact ? 66 : 72)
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
                        .foregroundStyle(loved ? (look.dark ? Color(red: 1, green: 0.6, blue: 0.64)
                                                       : Color(red: 0.68, green: 0.16, blue: 0.25)) : look.soft)
                }
                .buttonStyle(.plain).accessibilityLabel((loved ? "Unfavorite " : "Favorite ") + id)
                .help(loved ? "Remove from favorites" : "Keep in favorites")
            }
            .overlay(alignment: .topLeading) {
                if refresh { keepOrRemove(pet) }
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
                        if chosen && refresh { Image(systemName: "checkmark") }
                        else { Text(chosen ? "Selected" : "Use") }
                    } else if shelf.current == id {
                        Text("Getting…")
                    } else if shelf.pending.contains(id) {
                        Text("Queued")
                    } else {
                        Label("Get · " + pet.sizeText, systemImage: "arrow.down.circle")
                    }
                }.press(
                    Press(
                        kind: chosen ? .strong : .pale, height: 30, side: 8, size: 13, wide: true)
                )
                .disabled(!here && shelf.current != nil)
                .accessibilityLabel((here ? (chosen ? "Using " : "Use ") : "Download ") + id)
                if here && !pet.included {
                    if refresh {
                        Button {
                            shelf.install([pet], prefs: prefs, select: false)
                        } label: {
                            Text(shelf.pending.contains(id) ? "Updating…" : "Update")
                                .lineLimit(1).minimumScaleFactor(0.75)
                        }
                        .press(Press(kind: .strong, height: 30, side: 9, size: 13))
                        .disabled(shelf.current != nil)
                        .help("Update " + id + " · " + pet.sizeText)
                        .accessibilityLabel("Update " + id + ", " + pet.sizeText)
                        .accessibilityIdentifier("library.update." + id)
                    } else {
                        keepOrRemove(pet)
                    }
                }
            }
        }
        .padding(9).frame(maxWidth: .infinity).background(
            look.card, in: RoundedRectangle(cornerRadius: 20, style: .continuous)
        )
        .environment(\.look, look.onCard)
        .overlay(
            RoundedRectangle(cornerRadius: 20).strokeBorder(chosen ? look.strong : .clear, lineWidth: 2))
    }
}
