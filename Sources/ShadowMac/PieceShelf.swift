import SwiftUI

/// One wardrobe entry per independently wearable item. Slot and style are
/// both part of the identity, even where two sets share a fabric pattern.
struct OutfitPiece: Identifiable, Hashable {
    let style: PetMeme
    let slot: SetPiece
    var id: String { style.rawValue + "." + slot.rawValue }
    var name: String { slot.name(in: style) ?? slot.category }
    static func all(for family: PetSpecies) -> [Self] {
        PetMeme.allCases.filter { $0.family == family }.flatMap { style in
            style.pieces.map { Self(style: style, slot: $0) }
        }
    }
    func matches(_ words: String) -> Bool {
        words.isEmpty || [name, style.title, slot.category].contains { $0.localizedStandardContains(words) }
    }
    func worn(_ finish: PetFinish) -> Bool { finish.piece(slot) == style }
    func toggle(_ finish: inout PetFinish) {
        finish.equip(slot, from: worn(finish) ? nil : style)
    }
}

struct PieceShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish
    let play: (PetMeme?, Double?) -> Void
    @Environment(\.look) private var look
    @State private var query = ""
    @State private var wearingOnly = false
    @State private var pictures: [String: CGImage] = [:]
    @FocusState private var focus: String?

    private func toggle(_ item: OutfitPiece) {
        var next = finish
        item.toggle(&next)
        let active = next.meme(for: model.family)
        finish = next
        if active == item.style { play(active, nil) }
        else { play(nil, item.slot.yaw) }
        if next.pieceKeys.isEmpty { wearingOnly = false }
    }

    private func image(_ item: OutfitPiece) -> CGImage? {
        var plain = finish.withOutfit(PetFinish())
        plain.wearMeme(nil)
        plain.keepMemeCoat = true
        plain.equip(item.slot, from: item.style)
        let dressed = model.wearing(plain)
        switch item.slot {
        case .head, .detail, .back: return SetShelf.item(dressed, slot: item.slot)
        case .neck, .clothes:
            return StudioPreview.image(dressed, clip: item.slot == .neck ? .sit : .idle,
                                       yaw: item.slot.yaw, pixels: 220)
        }
    }

    var body: some View {
        let options = OutfitPiece.all(for: model.family)
        let words = query.trimmingCharacters(in: .whitespacesAndNewlines)
        let items = options.filter { (!wearingOnly || $0.worn(finish)) && $0.matches(words) }
        VStack(spacing: 8) {
            HStack(spacing: 7) {
                StudioSearch(prompt: "Search pieces or sets", query: $query, count: options.count,
                             identifier: "outfit.search") {
                    if items.count == 1, let item = items.first { toggle(item) }
                }
                Button { wearingOnly.toggle() } label: {
                    HStack(spacing: 5) {
                        Image(systemName: wearingOnly ? "checkmark.circle.fill" : "checkmark.circle")
                        Text("Worn \(finish.pieceKeys.count)").monospacedDigit()
                    }
                }
                .press(Press(kind: wearingOnly ? .strong : .pale, height: 34, side: 11, size: 13))
                .disabled(finish.pieceKeys.isEmpty && !wearingOnly)
                .accessibilityIdentifier("outfit.worn")
                .accessibilityLabel("Only show worn pieces")
                .accessibilityValue(wearingOnly ? "On" : "Off")
                .help(holdingHint)
            }
            if items.isEmpty {
                VStack(spacing: 9) {
                    Text("No matching pieces").font(.round(15, .bold))
                    Button("Show all") { query = ""; wearingOnly = false }.press(.pale(31))
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                GeometryReader { area in
                    // Fit complete rows so a piece never loses its set name at rest.
                    let count = area.size.height >= 418 ? 4.0 : 3.0
                    let row = max(82, floor((area.size.height - 4 - 7 * (count - 1)) / count))
                    ScrollViewReader { proxy in
                        ScrollView {
                            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 7), count: 3),
                                      spacing: 7) {
                                ForEach(items) { item in
                                    tile(item, height: row).id(item.id)
                                }
                            }.padding(.vertical, 2).padding(.trailing, 6)
                        }
                        .scrollBounceBehavior(.basedOnSize)
                        .onChange(of: query) { _, _ in
                            if let id = items.first?.id { proxy.scrollTo(id, anchor: .top) }
                        }
                        .onChange(of: wearingOnly) { _, _ in
                            if let id = items.first?.id { proxy.scrollTo(id, anchor: .top) }
                        }
                        .onChange(of: focus) { _, id in if let id { proxy.scrollTo(id) } }
                    }
                }
            }
        }
        .accessibilityElement(children: .contain).accessibilityLabel("Outfit pieces")
    }

    private var holdingHint: String {
        if wearingOnly { return "Show all pieces" }
        if let active = finish.meme(for: model.family) { return "Show worn pieces · " + active.action + " unlocked" }
        return "Show just the pieces your pet is wearing"
    }

    private func tile(_ item: OutfitPiece, height: Double) -> some View {
        let worn = item.worn(finish)
        let key = model.name + "/" + (finish.lookKey ?? "") + "/" + item.id
        let verb = worn ? "Remove " : "Wear "
        let isolated = item.slot == .head || item.slot == .detail || item.slot == .back
        return Button { toggle(item) } label: {
            VStack(spacing: 2) {
                Group {
                    if let picture = pictures[key] {
                        Image(decorative: picture, scale: 2).resizable().interpolation(.high).scaledToFit()
                            .padding(isolated ? min(8, height * 0.06) : 0)
                    } else {
                        Image(systemName: "hanger").font(.title2).foregroundStyle(look.soft)
                    }
                }.frame(maxWidth: .infinity).frame(height: max(36, height - 46))
                Text(item.name).font(.round(13, .bold)).lineLimit(1).allowsTightening(true).minimumScaleFactor(0.68)
                Text(item.style.title).font(.round(11.5, .semibold)).foregroundStyle(look.soft)
                    .lineLimit(1).minimumScaleFactor(0.80)
            }
            .frame(maxWidth: .infinity).padding(.horizontal, 2).frame(height: height)
            .contentShape(Rectangle())
        }
        .buttonStyle(PieceButton(worn: worn))
        .accessibilityIdentifier("piece." + item.id)
        .accessibilityLabel(item.name + ", " + item.slot.category + ", " + item.style.title)
        .accessibilityValue(worn ? "Equipped" : "Not equipped")
        .accessibilityHint(verb + item.name)
        .accessibilityAddTraits(worn ? .isSelected : [])
        .help(verb + item.name + " · " + item.slot.category + " · " + item.style.title)
        .focused($focus, equals: item.id).focusEffectDisabled()
        .overlay(FocusRing(on: focus == item.id, corner: 15, gap: 0))
        .task(id: key) {
            guard pictures[key] == nil else { return }
            await Task.yield()
            guard !Task.isCancelled else { return }
            pictures[key] = autoreleasepool { image(item) }
        }
    }
}

private struct PieceButton: ButtonStyle {
    let worn: Bool
    @Environment(\.look) private var look
    @State private var over = false
    func makeBody(configuration: Configuration) -> some View {
        let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
        configuration.label
            .foregroundStyle(look.ink)
            .background(shape.fill(worn ? look.full : over ? look.paleLit : look.pale))
            .overlay(shape.strokeBorder(worn ? look.strong : Color.clear, lineWidth: 2))
            .overlay(alignment: .topTrailing) {
                Image(systemName: worn ? "checkmark.circle.fill" : "plus.circle")
                    .font(.system(size: 16, weight: .bold)).foregroundStyle(worn ? look.strong : look.soft)
                    .padding(7).accessibilityHidden(true)
            }
            .contentShape(shape)
            .opacity(configuration.isPressed ? 0.8 : 1)
            .onHover { over = $0 }
    }
}
