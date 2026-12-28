import SwiftUI

/// A neutral view of one feature on the chosen body. A tall hat, a complete
/// set or a jacket should never hide the difference between the options.
struct ShapeShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish

    var body: some View {
        GeometryReader { proxy in
            let row = min(117, floor((proxy.size.height - 24 - 42) / 4))
            VStack(spacing: 8) {
                feature("Face", \.face, yaw: -0.06, height: row, close: true)
                feature("Ears", \.ears, yaw: -0.22, height: row, close: true)
                feature("Tail", \.tail, yaw: -1.54, height: row)
                feature("Marks", \.mark, yaw: -0.63, height: row)
                if finish.wardrobe.mark != .natural {
                    DyeRow(
                        name: "Markings", family: .coat, tint: $finish.wardrobe.markTint,
                        picked: {}, original: 0xffefcf
                    ).frame(height: 34)
                } else {
                    Text("Previews show each shape without accessories.")
                        .font(.round(12.5, .medium)).foregroundStyle(.secondary)
                        .fixedSize(horizontal: false, vertical: true)
                        .frame(maxWidth: .infinity, minHeight: 30, alignment: .leading)
                }
            }
        }
    }

    private func feature<Value>(
        _ name: String, _ key: WritableKeyPath<PetFinish.Wardrobe, Value>,
        yaw: Double, height: Double, close: Bool = false
    ) -> some View
    where Value: CaseIterable & RawRepresentable & Hashable, Value.RawValue == String {
        ShapeChoices(model: model, finish: $finish, title: name, key: key, yaw: yaw, close: close)
            .frame(height: height)
    }
}

private struct ShapeChoices<Value>: View
where Value: CaseIterable & RawRepresentable & Hashable, Value.RawValue == String {
    let model: CatModel
    @Binding var finish: PetFinish
    let title: String
    let key: WritableKeyPath<PetFinish.Wardrobe, Value>
    let yaw: Double
    let close: Bool
    @Environment(\.look) private var look
    @State private var pictures: [Value: CGImage] = [:]

    private var selection: Binding<Value> {
        Binding(get: { finish.wardrobe[keyPath: key] }, set: { finish.wardrobe[keyPath: key] = $0 })
    }

    var body: some View {
        HStack(spacing: 7) {
            Text(title).font(.round(14, .bold)).frame(width: 44, alignment: .leading)
            Choice(
                name: title, items: Array(Value.allCases), chosen: selection,
                gap: 5, words: \.rawValue
            ) { option, selected, lit, focused in
                let shape = RoundedRectangle(cornerRadius: 12, style: .continuous)
                VStack(spacing: 1) {
                    Group {
                        if let image = pictures[option] {
                            Image(decorative: image, scale: 2).resizable()
                                .interpolation(.high).scaledToFit()
                        } else {
                            Color.clear
                        }
                    }
                    .frame(maxWidth: .infinity, maxHeight: .infinity).clipped()
                    Text(option.rawValue).font(.round(12.5, .bold)).lineLimit(1)
                        .minimumScaleFactor(0.84)
                }
                .padding(.horizontal, 3).padding(.top, 3).padding(.bottom, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .foregroundStyle(look.ink)
                .background(shape.fill(selected ? look.full : lit ? look.paleLit : look.pale))
                .overlay(shape.strokeBorder(selected ? look.strong : .clear, lineWidth: 2))
                .overlay(alignment: .topTrailing) {
                    if selected {
                        Image(systemName: "checkmark.circle.fill").font(.system(size: 12))
                            .symbolRenderingMode(.palette).foregroundStyle(look.onStrong, look.strong)
                            .padding(5)
                    }
                }
                .overlay(FocusRing(on: focused, corner: 12, gap: 0))
            }
        }
        .task(id: model.name + "/" + (finish.lookKey ?? "") + (look.dark ? ".night" : ".day")) {
            var sample = finish.withOutfit(PetFinish())
            sample.wearMeme(nil)
            sample.wardrobe = PetFinish.Wardrobe()
            for item in Value.allCases {
                await Task.yield()
                guard !Task.isCancelled else { return }
                sample.wardrobe[keyPath: key] = item
                pictures[item] = autoreleasepool {
                    let body = model.wearing(sample)
                    if close { return head(body) }
                    return StudioPreview.image(body, clip: .idle, yaw: yaw, pixels: 180, onDark: look.dark)
                }
            }
        }
    }

    /// A stable distance for every ear option, including tall ears. Keep
    /// the eye line level across the row even for long bodies and tails.
    private func head(_ pet: CatModel) -> CGImage? {
        let side = 150
        let factor = pet.longEars ? 1.15 : 1.34
        let pose = pet.portrait(.sit, phase: 0.02, yaw: yaw, size: Double(side) * factor)
        let root = CGPoint(
            x: Double(side) * 0.5 - pose.head.x,
            y: Double(side) * (pet.longEars ? 0.69 : 0.61) - pose.head.y)
        guard let renderer = CatRenderer.shared, let canvas = renderer.canvas(wide: side, high: side),
            renderer.draw(pet, pose, on: canvas, root: root, pixels: 1, outline: look.dark)
        else { return nil }
        return CatRenderer.image(canvas)
    }
}
