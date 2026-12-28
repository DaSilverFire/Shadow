import SwiftUI

/// In selection mode a card has a single action. Picking a pet never installs it or changes the
/// desktop. The same verified, bundled portrait is available even if the model has not been added.
struct PickPetCard: View {
    let pet: PetCatalog.Entry
    let title: String
    let selected: Bool
    let supply: PetSupply
    let compact: Bool
    let toggle: () -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @FocusState private var focused: Bool
    @State private var lit = false
    @State private var keyed = false

    private var shape: RoundedRectangle { RoundedRectangle(cornerRadius: 20, style: .continuous) }

    private var portrait: some View {
        let side: Double = compact ? 66 : 83
        return Group {
            if let image = supply.face(pet.name) {
                Image(nsImage: image).resizable().interpolation(.high).scaledToFit()
            } else { Image(systemName: "pawprint.fill").font(.system(size: 30)) }
        }
        .frame(width: side, height: side)
        .background(look.pale, in: Circle()).clipShape(Circle())
    }

    private var checkmark: some View {
        let ink: Color = selected ? look.onStrong : look.ink.opacity(0.55)
        return Image(systemName: selected ? "checkmark.circle.fill" : "circle")
            .font(.system(size: compact ? 20 : 22, weight: .semibold))
            .symbolRenderingMode(.palette)
            .foregroundStyle(ink, look.strong)
            .padding(10)
    }

    private var card: some View {
        let border: Color = selected ? look.strong : lit ? look.soft : .clear
        return VStack(spacing: 5) {
            portrait
            Text(title).font(.round(compact ? 16 : 18, .bold))
            Text(pet.breed).font(.round(compact ? 12 : 13, .medium)).foregroundStyle(look.soft)
            Text(pet.sizeText).font(.round(12, .bold)).monospacedDigit()
        }
        .foregroundStyle(look.ink)
        .lineLimit(1).minimumScaleFactor(0.70)
        .padding(.horizontal, 8).padding(.vertical, compact ? 10 : 12)
        .frame(maxWidth: .infinity)
        .background(look.card, in: shape)
        .overlay(alignment: .topTrailing) { checkmark }
        .overlay(shape.strokeBorder(border, lineWidth: selected ? 2.5 : 1.5))
        .contentShape(shape)
    }

    var body: some View {
        Button(action: toggle) { card }
        .buttonStyle(.plain)
        .onHover { lit = $0 }
        .focused($focused).focusEffectDisabled()
        .onChange(of: focused) { _, on in keyed = on && Keys.down }
        .overlay(FocusRing(on: keyed && focused, corner: 20, gap: 0))
        .animation(reduced ? nil : .easeOut(duration: 0.1), value: selected)
        .accessibilityIdentifier("pick." + pet.name)
        .accessibilityLabel(title + ", " + pet.breed + ", " + pet.sizeText)
        .accessibilityAddTraits(selected ? .isSelected : [])
        .accessibilityHint(selected ? "Remove from selection" : "Add to selection")
    }
}

struct PetSelectionBar: View {
    @ObservedObject var shelf: PetDownloads
    let pets: [PetCatalog.Entry]
    let size: String
    let compact: Bool
    let install: () -> Void
    @Environment(\.look) private var look

    var body: some View {
        HStack(spacing: 10) {
            if pets.isEmpty {
                Text("Choose one or more pets").font(.round(compact ? 13 : 15, .medium))
                    .foregroundStyle(look.soft).lineLimit(1).minimumScaleFactor(0.82)
            } else {
                HStack(spacing: -9) {
                    ForEach(pets.prefix(compact ? 3 : 5)) { pet in
                        if let image = shelf.supply.face(pet.name) {
                            Image(nsImage: image).resizable().scaledToFit()
                                .frame(width: compact ? 30 : 34, height: compact ? 30 : 34)
                                .background(look.card, in: Circle()).clipShape(Circle())
                                .overlay(Circle().strokeBorder(look.page, lineWidth: 1.5))
                        }
                    }
                }.accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 0) {
                    Text("\(pets.count) selected").font(.round(compact ? 14 : 16, .bold))
                    Text(size).font(.round(compact ? 12 : 13, .medium)).foregroundStyle(look.soft)
                }.lineLimit(1).minimumScaleFactor(0.8).monospacedDigit()
            }
            Spacer(minLength: 0)
            Button(action: install) {
                HStack(spacing: 6) {
                    Image(systemName: "arrow.down.circle")
                    Text(pets.count == 1 ? "Get pet" : "Get selected")
                }
            }
            .press(Press(kind: .strong, height: compact ? 37 : 41, side: compact ? 14 : 20,
                         size: compact ? 14 : 16))
            .disabled(pets.isEmpty)
            .accessibilityIdentifier("library.getSelected")
            .accessibilityLabel("Get \(pets.count) selected pets, \(size)")
            .help("Install the selected pets and keep your current companion")
        }
        .padding(.leading, 14).padding(.trailing, 6).frame(height: compact ? 49 : 53)
        .background(look.pale, in: Capsule())
    }
}
