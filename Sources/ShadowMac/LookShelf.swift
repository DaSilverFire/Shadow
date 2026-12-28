import SwiftUI

/// Both a native body and an alternate coat are choices in the same gallery.
/// Their stable IDs are independent of sort order, language and installation state.
struct LookOption: Identifiable, Equatable {
    let base: PetCatalog.Entry
    let coat: PetLook?
    var sameBreed = false
    var id: String { coat.map { "coat." + $0.id } ?? "base." + base.name }
    var title: String {
        if let coat {
            // Yuzu has a dedicated Shiba rig. The painted version uses Koda's shape.
            if coat.id == "shiba" { return "Shiba coat" }
            return sameBreed ? coat.title + " coat" : coat.title
        }
        return base.breed
    }
    var description: String {
        if let coat { return coat.title + " on " + base.name }
        return base.name + " · " + base.breed
    }
    static func all(in family: PetSpecies, entries: [PetCatalog.Entry]) -> [Self] {
        let bases = entries.filter { $0.family == family }
        var choices = bases.map { Self(base: $0, coat: nil) }
        for look in PetLook.catalog {
            guard let base = bases.first(where: { $0.name == look.base }) else { continue }
            let duplicate = bases.contains { $0.breed.localizedStandardCompare(look.title) == .orderedSame }
            choices.append(Self(base: base, coat: look, sameBreed: duplicate))
        }
        return choices.sorted {
            let order = $0.title.localizedStandardCompare($1.title)
            return order == .orderedSame ? $0.id < $1.id : order == .orderedAscending
        }
    }
    /// Use a local pastel when a downloadable model has no eye color available yet.
    var backdrop: Color {
        let swatches: [UInt32] = [0xadd0ff, 0xffc690, 0x9be5d1, 0xf6b6d4, 0xc7bdf9, 0xffdb83]
        let index = base.name.utf8.reduce(0) { ($0 + Int($1)) % swatches.count }
        return Look.tone(SIMD3<Double>(PetFinish.rgb(swatches[index])))
    }
    func matches(_ words: String) -> Bool {
        words.isEmpty || title.localizedStandardContains(words) || description.localizedStandardContains(words)
    }
    func active(model: CatModel, selected: PetLook?) -> Bool {
        base.name == model.name && coat?.id == selected?.id
    }
}

struct StudioSearch: View {
    let prompt: String
    @Binding var query: String
    let count: Int
    let identifier: String
    let submit: () -> Void
    @FocusState private var focused: Bool
    @Environment(\.look) private var look

    var body: some View {
        HStack(spacing: 7) {
            Image(systemName: "magnifyingglass").font(.system(size: 13, weight: .semibold))
            TextField(prompt, text: $query)
                .textFieldStyle(.plain).font(.round(14, .semibold))
                .foregroundStyle(look.ink)
                .focused($focused)
                .accessibilityIdentifier(identifier)
                .preference(key: StudioTyping.self, value: focused)
                .onSubmit { focused = false; submit() }
                .onExitCommand {
                    if query.isEmpty { focused = false } else { query = "" }
                }
            if query.isEmpty {
                Text("\(count)").font(.round(13, .bold)).monospacedDigit()
                    .accessibilityLabel("\(count) options")
            } else {
                Button { query = ""; focused = true } label: {
                    Image(systemName: "xmark.circle.fill").font(.system(size: 15))
                }.buttonStyle(.plain).accessibilityLabel("Clear search")
            }
        }
        .foregroundStyle(look.soft)
        .padding(.horizontal, 12).frame(height: 34)
        .background(look.pale, in: RoundedRectangle(cornerRadius: 11, style: .continuous))
        .overlay(FocusRing(on: focused, corner: 11, gap: 0))
    }
}

struct LookShelf: View {
    @ObservedObject var shelf: PetDownloads
    let prefs: Preferences
    let model: CatModel
    let selected: PetLook?
    let choose: (URL, PetLook?) -> Void
    @Environment(\.look) private var theme
    @State private var query = ""
    @State private var pending: LookOption?
    @State private var getting: String?
    @State private var hovered: String?
    @FocusState private var focus: String?

    private func pick(_ item: LookOption) {
        guard let url = shelf.supply.file(item.base.name) else { pending = item; return }
        pending = nil
        choose(url, item.coat)
    }

    var body: some View {
        let all = LookOption.all(in: model.family, entries: shelf.supply.entries)
        let words = query.trimmingCharacters(in: .whitespacesAndNewlines)
        let matches = all.filter { $0.matches(words) }
        let current = all.first { $0.active(model: model, selected: selected) }?.id
        VStack(spacing: 9) {
            StudioSearch(prompt: "Search breeds and coats", query: $query, count: all.count,
                         identifier: "looks.search") {
                if matches.count == 1, let item = matches.first { pick(item) }
            }
            if matches.isEmpty {
                VStack(spacing: 9) {
                    Text("No matching looks").font(.round(16, .bold))
                    Button("Show all") { query = "" }.press(.pale(31))
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                gallery(matches, current: current)
            }
            if let pending { offer(pending) }
        }
        .onChange(of: shelf.current) { _, value in
            guard value == nil, let getting else { return }
            self.getting = nil
            // A later choice, a closed editor or a cancelled transfer invalidates the preview.
            if let pending, pending.id == getting, shelf.installed.contains(pending.base.name) {
                pick(pending)
            }
        }
        .onChange(of: query) { _, _ in if getting == nil { pending = nil } }
        .accessibilityElement(children: .contain).accessibilityLabel("Breeds and coats")
    }

    private func gallery(_ items: [LookOption], current: String?) -> some View {
        GeometryReader { g in
            let columns = g.size.width >= 424 ? 5 : 4
            let side = min(70, (g.size.width - 12) / CGFloat(columns) - 19)
            ScrollViewReader { proxy in
                ScrollView {
                    LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 5), count: columns),
                              spacing: 6) {
                        ForEach(items) { item in
                            tile(item, selected: item.id == current, side: side)
                                .id(item.id)
                        }
                    }
                    .padding(.trailing, 7).padding(.vertical, 2)
                }
                .scrollBounceBehavior(.basedOnSize)
                .onAppear { if let current, query.isEmpty { proxy.scrollTo(current) } }
                .onChange(of: query) { _, _ in
                    if let id = items.first?.id { proxy.scrollTo(id, anchor: .top) }
                }
                .onChange(of: focus) { _, id in if let id { proxy.scrollTo(id) } }
            }
        }
    }

    private func tile(_ item: LookOption, selected: Bool, side: CGFloat) -> some View {
        let ready = shelf.installed.contains(item.base.name)
        let lit = hovered == item.id || pending?.id == item.id
        let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
        let accent = item.coat.map { Look.tone(SIMD3<Double>(PetFinish.rgb($0.accent))) }
            ?? shelf.supply.file(item.base.name).map { Look.tone(Look.eye(of: $0)) }
        return Button { pick(item) } label: {
            VStack(spacing: 3) {
                ZStack {
                    Circle().fill(accent ?? item.backdrop)
                    if let face = item.coat?.face {
                        Image(decorative: face, scale: 2).resizable().scaledToFit().padding(3)
                    } else if let face = shelf.supply.face(item.base.name) {
                        Image(nsImage: face).resizable().interpolation(.high).scaledToFit().padding(3)
                    }
                    Circle().strokeBorder(theme.ink.opacity(0.10))
                }
                .frame(width: side, height: side).clipShape(Circle())
                .overlay(alignment: .bottomTrailing) {
                    if !ready || selected {
                        Image(systemName: selected ? "checkmark" : "arrow.down")
                            .font(.system(size: 11, weight: .black))
                            .frame(width: 19, height: 19)
                            .foregroundStyle(selected ? theme.onStrong : theme.card)
                            .background(Circle().fill(selected ? theme.strong : theme.ink))
                            .overlay(Circle().strokeBorder(theme.card, lineWidth: 1.5))
                    }
                }
                Text(item.title).font(.round(13, selected ? .heavy : .bold))
                    .lineLimit(2).minimumScaleFactor(0.84).multilineTextAlignment(.center)
                    .frame(maxWidth: .infinity).frame(height: 31, alignment: .top)
            }
            .padding(.top, 6).padding(.horizontal, 2).padding(.bottom, 1)
            .frame(maxWidth: .infinity)
            .background(shape.fill(selected ? theme.full : lit ? theme.paleLit : .clear))
            .overlay(shape.strokeBorder(selected ? theme.strong : .clear, lineWidth: 2))
            .contentShape(shape)
        }
        .buttonStyle(.plain)
        .focused($focus, equals: item.id).focusEffectDisabled()
        .overlay(FocusRing(on: focus == item.id, corner: 15, gap: 0))
        .onHover { on in if on { hovered = item.id } else if hovered == item.id { hovered = nil } }
        .accessibilityIdentifier("looks." + item.id)
        .accessibilityLabel(item.description)
        .accessibilityValue(ready ? (selected ? "Selected" : "Installed") : "Available, \(item.base.sizeText)")
        .accessibilityAddTraits(selected ? .isSelected : [])
        .help(item.description + (ready ? "" : " · Get " + item.base.name + " · " + item.base.sizeText))
    }

    private func offer(_ item: LookOption) -> some View {
        let entry = item.base
        let active = shelf.pending.contains(entry.name)
        return HStack(spacing: 8) {
            VStack(alignment: .leading, spacing: 2) {
                Text(item.title).font(.round(14, .bold))
                if active {
                    ProgressView(value: shelf.fraction).progressViewStyle(.linear)
                        .accessibilityLabel("Getting " + entry.name)
                } else {
                    Text(shelf.issue ?? (shelf.current == nil ? "\(entry.name) · \(entry.sizeText)" : "Another download is in progress"))
                        .font(.round(12, .medium)).foregroundStyle(theme.soft).lineLimit(2)
                }
            }.frame(maxWidth: .infinity, alignment: .leading)
            if active && getting != nil && shelf.total == 1 {
                Button("Cancel") { getting = nil; shelf.cancel() }.press(.pale(32))
            } else if shelf.installed.contains(entry.name) {
                Button("Use") { pick(item) }.press(.strong(32))
            } else {
                Button(shelf.issue == nil ? "Get" : "Retry") {
                    getting = item.id
                    shelf.prepare(entry, prefs: prefs)
                }.press(.strong(32)).disabled(shelf.current != nil)
                    .accessibilityIdentifier("looks.get")
                    .help("Install \(entry.name) and preview \(item.title)")
            }
            Button { pending = nil } label: { Image(systemName: "xmark") }
                .press(.disc(29, size: 12)).accessibilityLabel("Dismiss look details")
        }
        .padding(.top, 5)
        .overlay(alignment: .top) { Divider() }
    }
}
