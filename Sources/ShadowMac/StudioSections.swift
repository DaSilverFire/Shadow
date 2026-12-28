import SwiftUI

/// The destination order also defines arrow-key order. Each editor only
/// supplies the sections supported by its model and profile.
enum StudioSection: String, CaseIterable {
    case model = "Model"
    case looks = "Looks"
    case features = "Shape"
    case colors = "Colors"
    case details = "Details"
    case outfit = "Outfit"
    case sets = "Sets"
    case motion = "Motion"

    var symbol: String {
        switch self {
        case .model: return "cube"
        case .looks: return "pawprint"
        case .features: return "square.on.circle"
        case .colors: return "paintpalette"
        case .details: return "sparkles"
        case .outfit: return "tshirt"
        case .sets: return "square.stack.3d.up"
        case .motion: return "figure.walk"
        }
    }
}

struct StudioSections: View {
    let pages: [StudioSection]
    @Binding var page: StudioSection
    @Binding var choosingMovement: Bool
    let compact: Bool
    let reset: () -> Void
    @Environment(\.look) private var look

    // The movement picker temporarily owns the inspector. Returning to
    // the same section must still work by clicking its name.
    private var selection: Binding<StudioSection?> {
        Binding(
            get: { choosingMovement ? nil : page },
            set: {
                if let value = $0 {
                    choosingMovement = false
                    page = value
                }
            })
    }

    var body: some View {
        VStack(spacing: 0) {
            Choice(
                name: "Customization", items: pages.map(Optional.some), chosen: selection,
                gap: 4, columns: 1, words: { $0?.rawValue ?? "" }
            ) { option, active, lit, focused in
                if let item = option {
                    let separate = item == .motion || item == .outfit
                    HStack(spacing: compact ? 6 : 8) {
                        Image(systemName: item.symbol)
                            .symbolVariant(active ? .fill : .none)
                            .font(.system(size: 15, weight: .semibold)).frame(width: 18)
                        Text(item.rawValue).font(.round(compact ? 13 : 14, .bold))
                            .lineLimit(1).minimumScaleFactor(0.90)
                    }
                    .foregroundStyle(active ? look.onStrong : look.ink)
                    .padding(.horizontal, compact ? 8 : 10)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .frame(height: compact ? 34 : 38)
                    .background(
                        active ? look.strong : lit ? look.paleLit : .clear,
                        in: RoundedRectangle(cornerRadius: 11, style: .continuous)
                    )
                    .overlay(FocusRing(on: focused, corner: 11, gap: 0))
                    .padding(.top, separate ? 15 : 0)
                    .overlay(alignment: .top) {
                        if separate {
                            look.groove.frame(height: 0.5).padding(.horizontal, 8).padding(.top, 7)
                        }
                    }
                }
            }
            Spacer(minLength: 6)
            Button(action: reset) {
                Label("Reset", systemImage: "arrow.counterclockwise")
            }
            .press(Press(kind: .bare, height: 32, side: 6, size: 13, wide: true))
            .help("Restore the original name, appearance and shared motion")
        }
        .padding(.horizontal, compact ? 8 : 10).padding(.vertical, 15)
        .frame(width: compact ? 111 : 123)
        .background(look.ink.opacity(look.dark ? 0.024 : 0.035))
    }
}

/// Return and Escape belong to an active text field before they belong
/// to the editor's Create and Cancel buttons.
struct StudioTyping: PreferenceKey {
    static var defaultValue: Bool { false }
    static func reduce(value: inout Bool, nextValue: () -> Bool) { value = value || nextValue() }
}

/// The heading and the name field share a single place above the pet.
/// Editing stays in the draft. Escape restores the name from focus entry.
struct StudioName: View {
    let name: String
    let placeholder: String
    @Binding var nickname: String
    @Environment(\.look) private var look
    @FocusState private var focused: Bool
    @State private var initial: String?
    @State private var over = false

    var body: some View {
        if let original = initial {
            TextField(placeholder, text: $nickname)
                .font(.round(22, .bold)).textFieldStyle(.plain)
                .multilineTextAlignment(.center).focused($focused)
                .padding(.horizontal, 10).frame(height: 38)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 10))
                .overlay(FocusRing(on: focused, corner: 10, gap: 0))
                .accessibilityLabel("Pet name")
                .preference(key: StudioTyping.self, value: true)
                .onAppear { focused = true }
                .onChange(of: focused) { _, hasFocus in if !hasFocus { initial = nil } }
                .onSubmit { initial = nil }
                .onExitCommand {
                    nickname = original
                    initial = nil
                }
                .onChange(of: nickname) { _, value in
                    if value.count > PetProfile.nameLimit || value.utf8.count > PetProfile.nameByteLimit {
                        nickname = PetProfile.limited(value)
                    }
                }
        } else {
            Button {
                initial = nickname
            } label: {
                HStack(spacing: 7) {
                    Text.tight(name, by: 0.7).font(.round(28, .heavy))
                        .lineLimit(1).minimumScaleFactor(0.58)
                    Image(systemName: "pencil").font(.system(size: 14, weight: .bold))
                        .foregroundStyle(look.soft)
                }
                .foregroundStyle(look.dark ? look.strong : look.ink)
                .padding(.horizontal, 10).frame(height: 38)
                .background(over ? look.pale : .clear, in: RoundedRectangle(cornerRadius: 10))
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain).onHover { over = $0 }
            .accessibilityLabel("Rename " + name).help("Edit pet name")
        }
    }
}
