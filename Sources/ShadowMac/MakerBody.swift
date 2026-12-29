import SwiftUI

/// Each header resets its own edits, without discarding the rest of the draft.
struct MakerHeader: View {
    let title: String
    var changed: Bool
    var reset: () -> Void
    @Environment(\.look) private var look

    var body: some View {
        HStack(spacing: 6) {
            Text(title).font(.round(17, .heavy)).accessibilityAddTraits(.isHeader)
            Spacer(minLength: 4)
            Button(action: reset) {
                Label("Reset", systemImage: "arrow.counterclockwise").lineLimit(1)
            }
            .press(Press(kind: .bare, height: 28, side: 7, size: 12.5))
            .foregroundStyle(look.soft)
            .disabled(!changed)
            .accessibilityLabel("Reset " + title.lowercased())
            .help("Reset " + title.lowercased())
        }
    }
}

struct MakerBody: View {
    let model: CatModel
    @Binding var finish: PetFinish
    @Binding var turning: Double
    @Environment(\.look) private var look
    @State private var pictures: [Int: CGImage] = [:]

    private static let builds = [-100, 0, 100]
    private static let profile = -0.88

    private func name(_ amount: Int) -> String {
        switch amount {
        case ..<(-65): return "Slim"
        case ..<0: return "Lean"
        case 0: return "Original"
        case 1...65: return "Plump"
        default: return "Chunky"
        }
    }

    private var preset: Binding<Int> {
        Binding(get: { finish.bodyShape.build }, set: { amount in
            finish.bodyShape.build = amount
            turning = Self.profile
        })
    }

    private var previewKey: String {
        model.name + "/" + (finish.lookKey ?? "") + (look.dark ? "/dark" : "/light")
    }

    /// Keep the three examples stable while changing individual proportions.
    /// This key omits the sliders, so scrubbing never regenerates thumbnails.
    private var presets: some View {
        Choice(name: "Body build", items: Self.builds, chosen: preset, gap: 6, words: name) {
            amount, selected, lit, focused in
            let shape = RoundedRectangle(cornerRadius: 13, style: .continuous)
            VStack(spacing: 0) {
                Group {
                    if let image = pictures[amount] {
                        Image(decorative: image, scale: 2).resizable().interpolation(.high).scaledToFit()
                    } else {
                        Color.clear
                    }
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
                Text(name(amount)).font(.round(13, .bold))
                    .foregroundStyle(selected ? look.strong : look.ink)
            }
            .padding(.top, 4).padding(.bottom, 7)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .background(selected ? look.full : lit ? look.paleLit : look.pale, in: shape)
            .overlay(shape.strokeBorder(selected ? look.strong : .clear, lineWidth: 2))
            .overlay(alignment: .topTrailing) {
                if selected {
                    Image(systemName: "checkmark.circle.fill").font(.system(size: 13))
                        .symbolRenderingMode(.palette).foregroundStyle(look.onStrong, look.strong)
                        .padding(6)
                }
            }
            .overlay(FocusRing(on: focused, corner: 13, gap: 0))
        }
        .frame(height: 105)
        .task(id: previewKey) {
            var sample = PetFinish()
            sample.selectLook(finish.look)
            for amount in Self.builds {
                await Task.yield()
                guard !Task.isCancelled else { return }
                sample.bodyShape.build = amount
                pictures[amount] = autoreleasepool {
                    StudioPreview.image(model.wearing(sample), clip: .idle, yaw: Self.profile,
                                        pixels: 220, onDark: look.dark)
                }
            }
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            MakerHeader(title: "Body shape", changed: finish.bodyShape != BodyShape()) {
                finish.bodyShape = BodyShape()
                turning = Self.profile
            }
            presets
            adjustment("Build", \.build, yaw: Self.profile, low: "Slim", high: "Chunky")
            Divider()
            adjustment("Chest", \.chest, yaw: -0.56)
            adjustment("Belly", \.belly, yaw: -1.22)
            adjustment("Hips", \.hips, yaw: -2.14)
            adjustment("Legs", \.legs, yaw: -0.82, low: "Thinner", high: "Thicker")
            adjustment("Paws", \.paws, yaw: -0.42)
            adjustment("Head", \.head, yaw: -0.24)
            adjustment("Ears", \.ears, yaw: -0.15)
            adjustment("Tail", \.tail, yaw: -1.52, low: "Thinner", high: "Thicker")
        }
    }

    private func adjustment(
        _ title: String, _ key: WritableKeyPath<BodyShape, Int>, yaw: Double,
        low: String = "Smaller", high: String = "Larger"
    ) -> some View {
        let value = finish.bodyShape[keyPath: key]
        let label = key == \BodyShape.build ? name(value) : value == 0 ? "Original" : value < 0 ? low : high
        let binding = Binding<Double>(get: { Double(finish.bodyShape[keyPath:key]) }, set: { new in
            finish.bodyShape[keyPath:key] = Int(new.rounded())
            turning = yaw
        })
        return HStack(spacing: 8) {
            Text(title).frame(width: 52, alignment: .leading)
            Slide(name: title, said: value == 0 ? label : "\(label), \(abs(value)) percent",
                  value: binding, range: -100...100, step: 2)
            Text(label).font(.round(12.5, .semibold)).foregroundStyle(look.soft)
                .frame(width: 59, alignment: .trailing).accessibilityHidden(true)
            Button { binding.wrappedValue = 0 } label: {
                Image(systemName: "arrow.counterclockwise")
            }
            .press(.disc(26, size: 11))
            .disabled(value == 0).help("Reset " + title.lowercased())
            .accessibilityLabel("Reset " + title.lowercased())
        }
        .font(.round(14, .bold)).frame(height: 33)
    }
}
