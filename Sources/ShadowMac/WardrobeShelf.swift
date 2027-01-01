import AppKit
import SwiftUI

/// One independent slot. Each rack shows a try-on picture of the current
/// pet, with other pieces taken off so nothing hides a small accessory.
struct WardrobeShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish
    let rack: PetStudio.Rack
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var images: [Int: CGImage] = [:]
    @State private var page = 0
    private struct RackPage: PreferenceKey {
        static let defaultValue = 0
        static func reduce(value: inout Int, nextValue: () -> Int) { value = nextValue() }
    }

    private var names: [String] {
        switch rack {
        case .hats: return PetFinish.Hat.allCases.map(\.rawValue)
        case .clothes: return PetFinish.Clothes.allCases.map(\.rawValue)
        case .glasses: return PetFinish.Eyewear.allCases.map(\.rawValue)
        case .back: return PetFinish.Back.allCases.map(\.rawValue)
        case .neck, .sets, .pieces: return []
        }
    }
    private var piece: (name: String, label: String, color: UInt32, tint: Binding<UInt32?>) {
        let item = finish.wardrobe
        switch rack {
        case .hats: return (item.hat.rawValue, "Hat", item.hat.color, $finish.wardrobe.hatTint)
        case .clothes: return (item.clothes.rawValue, "Clothes", item.clothes.color, $finish.wardrobe.clothTint)
        case .glasses:
            let label = item.glasses == .rudolf ? "Nose" : "Frame"
            return (item.glasses.rawValue, label, item.glasses.color, $finish.wardrobe.eyeTint)
        case .back: return (item.back.rawValue, "Back", item.back.color, $finish.wardrobe.backTint)
        case .neck, .sets, .pieces: return ("", "", 0, .constant(nil))
        }
    }
    private func select(_ index: Int, in item: inout PetFinish) {
        switch rack {
        case .hats: item.wardrobe.hat = PetFinish.Hat.allCases[index]
        case .clothes: item.wardrobe.clothes = PetFinish.Clothes.allCases[index]
        case .glasses: item.wardrobe.glasses = PetFinish.Eyewear.allCases[index]
        case .back: item.wardrobe.back = PetFinish.Back.allCases[index]
        case .neck, .sets, .pieces: break
        }
    }
    private var special: String? {
        guard model.allowsCostumes else { return nil }
        let slots: [SetPiece]
        switch rack {
        case .hats: slots = [.head, .detail]
        case .back: slots = [.back]
        default: return nil
        }
        for slot in slots {
            if let style = finish.piece(slot) { return slot.name(in: style) }
        }
        return nil
    }
    private var chosen: Int { special != nil ? -1 : names.firstIndex(of: piece.name) ?? 0 }
    private var description: String {
        let number = names.count - 1
        switch rack {
        case .hats: return "\(number) hats"
        case .clothes: return "\(number) outfits"
        case .glasses: return "\(number) face accessories"
        case .back: return "\(number) back accessories"
        case .neck, .sets, .pieces: return ""
        }
    }

    var body: some View {
        VStack(spacing: 8) {
            GeometryReader { area in
                // Two complete rows per stop. The color well stays in reach.
                let row = max(68, (area.size.height - 12) / 2)
                ScrollViewReader { scroll in
                    HStack(spacing: 6) {
                        ScrollView(.vertical, showsIndicators: false) {
                            Choice(name: rack.rawValue, items: Array(names.indices),
                                   chosen: Binding(get: { chosen }, set: { select($0, in: &finish) }),
                                   gap: 6, columns: 3, words: { names[$0] }) { index, selected, lit, focused in
                                tile(index, selected, lit, focused)
                                    .frame(height: row)
                                    .id(index)
                            }
                            .padding(3)
                            .background(GeometryReader { g in
                                let y = area.frame(in: .global).minY - g.frame(in: .global).minY
                                let stop = Self.pageIndex(offset: y, rowStride: row + 6, count: names.count)
                                Color.clear.preference(key: RackPage.self, value: stop)
                            })
                        }
                        .scrollBounceBehavior(.basedOnSize)
                        .onPreferenceChange(RackPage.self) { page = max(0, min(pages - 1, $0)) }
                        .onAppear {
                            page = chosen/6
                            if chosen > 5 { scroll.scrollTo(page*6, anchor: .top) }
                        }
                        .onChange(of: chosen) { _, index in
                            if index/6 != page { scroll.scrollTo(index) }
                        }
                        navigator(scroll)
                    }
                }
            }
            if let special {
                HStack {
                    Image(systemName: "checkmark.circle.fill")
                    Text(special).font(.round(14, .bold)).lineLimit(1)
                    Spacer()
                    Text("From Pieces").font(.round(13, .medium)).foregroundStyle(look.soft)
                }.padding(.horizontal, 6).frame(height: 36)
            } else if chosen != 0 {
                DyeRow(name: piece.label, family: .clothing, tint: piece.tint, picked: {}, original: piece.color)
                    .frame(height: 36)
            } else {
                HStack(spacing: 8) {
                    Image(systemName: "square.grid.3x2.fill")
                    Text(description).font(.round(14, .bold))
                    Spacer()
                    Text("Scroll to browse").font(.round(13, .medium))
                    Image(systemName: "chevron.down")
                }
                .font(.system(size: 12, weight: .bold)).foregroundStyle(look.soft)
                .padding(.horizontal, 6).frame(height: 36)
            }
        }
        .task(id: model.name) {
            // Prioritize the first visible rows. Yield between pictures so
            // clicks never have to wait for the whole collection.
            let first = max(0, chosen / 3 - 1) * 3
            let order = names.indices.dropFirst().sorted { abs($0-first) < abs($1-first) }
            for i in order {
                guard !Task.isCancelled else { return }
                images[i] = autoreleasepool { thumbnail(i) }
                await Task.yield()
            }
        }
    }

    private var pages: Int { (names.count + 5) / 6 }

    /// The last page may be a single row. At the bottom a two-row viewport
    /// then stops halfway through a normal page interval. Use the midpoint
    /// between the actual scroll stops so subpixel rounding cannot skip it.
    static func pageIndex(offset: CGFloat, rowStride: CGFloat, count: Int) -> Int {
        guard count > 6, rowStride > 0 else { return 0 }
        let rows = (count + 2) / 3
        let last = (rows - 1) / 2
        let position = offset / rowStride
        if !rows.isMultiple(of: 2), position >= CGFloat(rows - 2) - 0.5 {
            return last
        }
        return min(last, max(0, Int((position / 2).rounded())))
    }

    private func navigator(_ scroll: ScrollViewProxy) -> some View {
        func show(_ index: Int) {
            guard (0..<pages).contains(index) else { return }
            page = index
            withAnimation(reduced ? nil : .easeOut(duration: 0.18)) {
                scroll.scrollTo(6 * index, anchor: .top)
            }
        }
        return VStack(spacing: 6) {
            Button { show(page - 1) } label: { Image(systemName: "chevron.up") }
                .press(.disc(27, size: 12)).disabled(page == 0)
                .accessibilityLabel("Previous \(rack.rawValue.lowercased())")
                .help("Previous page")
            VStack(spacing: 0) {
                ForEach(0..<pages, id: \.self) { n in
                    Button { show(n) } label: {
                        Group {
                            if n == pages - 1 {
                                Image(systemName: "sparkles").font(.system(size: 13, weight: .bold))
                                    .foregroundStyle(n == page ? look.strong : look.soft)
                            } else {
                                Circle().fill(n == page ? look.strong : look.soft.opacity(0.37))
                                    .frame(width: 7, height: 7)
                            }
                        }
                        .frame(width: 24, height: 17)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .help(n == pages - 1 ? "New Year pieces" : "Page \(n+1)")
                    .accessibilityLabel(n == pages - 1 ? "New Year pieces, page \(pages)" : "Page \(n+1) of \(pages)")
                    .accessibilityAddTraits(n == page ? .isSelected : [])
                }
            }
            Button { show(page + 1) } label: { Image(systemName: "chevron.down") }
                .press(.disc(27, size: 12)).disabled(page == pages - 1)
                .accessibilityLabel("More \(rack.rawValue.lowercased())")
                .help("Next page")
        }
    }

    private func tile(_ i: Int, _ selected: Bool, _ lit: Bool, _ focused: Bool) -> some View {
        let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
        return VStack(spacing: 2) {
            if i == 0 {
                Image(systemName: "nosign").font(.system(size: 21, weight: .medium))
                    .foregroundStyle(look.soft).frame(maxHeight: .infinity)
            } else if let picture = images[i] {
                let crop = rack == .glasses || rack == .hats
                Image(decorative: picture, scale: 2).resizable().scaledToFit()
                    .background(Circle().fill(crop ? look.card.opacity(0.70) : .clear))
                    .clipShape(RoundedRectangle(cornerRadius: crop ? 200 : 0, style: .circular))
                    .frame(maxHeight: .infinity)
            } else {
                Color.clear
            }
            Text(names[i]).font(.round(13, selected ? .heavy : .semibold))
                .lineLimit(1).allowsTightening(true).minimumScaleFactor(0.72).padding(.horizontal, 5)
        }
        .padding(.vertical, 6)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(shape.fill(selected ? look.full : lit ? look.paleLit : look.pale))
        .overlay(shape.strokeBorder(selected ? look.strong : Color.clear, lineWidth: 2))
        .overlay(alignment: .topTrailing) {
            if selected {
                Image(systemName: "checkmark.circle.fill")
                    .font(.system(size: 15)).foregroundStyle(look.strong).padding(6)
            }
        }
        .overlay(FocusRing(on: focused, corner: 15, gap: 1))
    }

    private func thumbnail(_ i: Int) -> CGImage? {
        var sample = finish
        sample.wearMeme(nil)
        sample.wear = .none
        sample.wardrobe.hat = .none
        sample.wardrobe.clothes = .none
        sample.wardrobe.glasses = .none
        sample.wardrobe.back = .none
        sample.wardrobe.hatTint = nil
        sample.wardrobe.clothTint = nil
        sample.wardrobe.eyeTint = nil
        sample.wardrobe.backTint = nil
        select(i, in: &sample)
        let pet = model.wearing(sample)
        if rack == .hats || rack == .glasses { return pet.faceImage() }
        if rack == .back { return pet.packImage(yaw: rack.yaw) }
        return StudioPreview.image(pet, clip: .idle, yaw: rack.yaw, pixels: 184)
    }
}

private extension CatModel {
    /// Close-up for the small cards. The full silhouette is on the left.
    func packImage(yaw: Double) -> CGImage? {
        let side = 164
        let p = portrait(.idle, phase: 0.052, yaw: yaw, size: 188)
        let height = dachshund ? 1.26 : 1.41
        let root = CGPoint(x: 82 + sin(yaw)*0.18*p.span,
                           y: 82 + (height*cos(p.elevation) + 0.18*cos(yaw)*sin(p.elevation))*p.span)
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide: side, high: side),
              studio.draw(self, p, on: canvas, root: root, pixels: 1)
        else { return nil }
        return CatRenderer.image(canvas)
    }
}

/// Each picture is a true try-on of the edited pet. A single action can
/// restore the outfit that was on the pet before trying the collection.
struct OutfitShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish
    @Binding var previous: PetFinish?
    @Environment(\.look) private var look
    @State private var images: [String: CGImage] = [:]
    @State private var chosenPage: OutfitSet.Collection?

    // Lotus's gills cover the watch from the usual three-quarter angle.
    static func midnightYaw(for pet: CatModel, wearing finish: PetFinish) -> Double? {
        pet.name == "Lotus" && finish.neckChoice == .midnight ? -1.4 : nil
    }

    private var page: OutfitSet.Collection {
        chosenPage ?? .suggested(for: finish)
    }
    private var outfits: [OutfitSet] { page.outfits }
    private var selected: String? {
        guard finish.pieceKeys.isEmpty else { return nil }
        return outfits.first { finish.withOutfit($0.clothes) == finish }?.id
    }
    private func change(_ item: PetFinish) {
        if previous == nil { previous = finish }
        var changed = finish.withOutfit(item)
        changed.wearMeme(nil)
        finish = changed
    }

    var body: some View {
        VStack(spacing: 6) {
            PetSegments(title: "Outfit sets", items: OutfitSet.Collection.allCases,
                        selection: Binding(get: { page }, set: { chosenPage = $0 }),
                        label: { $0.rawValue }, height: 24)
            Choice(name: page.rawValue, items: outfits.map { Optional($0.id) },
                   chosen: Binding(get: { selected }, set: { choice in
                       if let choice, let item = outfits.first(where: { $0.id == choice }) {
                           chosenPage = page
                           change(item.clothes)
                       }
                   }), gap: 6, columns: 3, words: { $0 ?? "" }) { option, chosen, lit, focus in
                if let item = option {
                    let shape = RoundedRectangle(cornerRadius: 15, style: .continuous)
                    VStack(spacing: 0) {
                        if let image = images[item] {
                            Image(decorative: image, scale: 2).resizable().scaledToFit().frame(maxHeight: .infinity)
                        } else { Color.clear }
                        Text(item).font(.round(13, chosen ? .heavy : .semibold))
                            .minimumScaleFactor(0.84).lineLimit(1)
                    }
                    .padding(.top, 2).padding(.bottom, 6)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .background(shape.fill(chosen ? look.full : lit ? look.paleLit : look.pale))
                    .overlay(shape.strokeBorder(chosen ? look.strong : Color.clear, lineWidth: 2))
                    .overlay(alignment: .topTrailing) {
                        if chosen {
                            Image(systemName: "checkmark.circle.fill")
                                .font(.system(size: 15)).foregroundStyle(look.strong).padding(6)
                        }
                    }
                    .overlay(FocusRing(on: focus, corner: 15, gap: 1))
                }
            }
            HStack(spacing: 7) {
                Image(systemName: page.symbol)
                Text(selected ?? "Mix & match").font(.round(14, .bold))
                    .lineLimit(1).minimumScaleFactor(0.78)
                Spacer(minLength: 2)
                if let restore = previous {
                    Button("Undo set") {
                        var changed = finish.withOutfit(restore)
                        changed.memeKey = restore.memeKey
                        changed.setPieces = restore.setPieces
                        changed.keepMemeCoat = restore.keepMemeCoat
                        changed.useRegularReaction = restore.useRegularReaction
                        finish = changed
                        previous = nil
                    }.press(Press(height: 32, side: 12, size: 14))
                }
                Button("Take off") { change(PetFinish()) }.press(Press(height: 32, side: 12, size: 14))
                    .help("Remove all clothing and accessories")
                    .disabled(finish.pieceKeys.isEmpty && finish.withOutfit(PetFinish()) == finish)
            }.frame(height: 36)
        }
        .task(id: model.name + page.rawValue) {
            for item in outfits {
                guard !Task.isCancelled else { return }
                var regular = finish
                regular.wearMeme(nil)
                let pet = model.wearing(regular.withOutfit(item.clothes))
                let yaw = Self.midnightYaw(for: model, wearing: item.clothes) ?? -0.67
                images[item.id] = StudioPreview.image(pet, clip: .idle, yaw: yaw, pixels: 246)
                await Task.yield()
            }
        }
    }
}
