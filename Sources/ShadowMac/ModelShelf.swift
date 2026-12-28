import AppKit
import SwiftUI

struct MovementMenu: View {
    let selected: PetSpecies
    @Binding var choosing: Bool
    @Environment(\.look) private var look
    var body: some View {
        Button {
            choosing.toggle()
        } label: {
            HStack(spacing: 6) {
                VStack(alignment: .leading, spacing: -1) {
                    Text("Moves like").font(.round(11, .medium)).foregroundStyle(look.soft)
                    Text(selected.rawValue.capitalized).font(.round(14, .bold)).lineLimit(1)
                        .minimumScaleFactor(0.8)
                }.frame(maxWidth: .infinity, alignment: .leading)
                Image(systemName: choosing ? "chevron.up" : "chevron.down").font(
                    .system(size: 11, weight: .bold))
            }
            .foregroundStyle(look.ink).frame(width: 92, height: 38)
            .padding(.horizontal, 13).background(Capsule().fill(choosing ? look.full : look.pale))
            .contentShape(Capsule())
        }
        .buttonStyle(.plain)
        .accessibilityLabel("Moves like").accessibilityValue(selected.rawValue)
        .help("Choose the movement, reactions, treats and sounds.")
    }
}

struct MovementGrid: View {
    let selected: PetSpecies
    let pick: (PetSpecies) -> Void
    @Environment(\.look) private var look
    private var families: [PetSpecies] { PetSpecies.allCases }
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Choose a movement style").font(.round(17, .heavy))
            Text("Changes the walk, reactions, sounds and treats. Your design stays the same.")
                .font(.round(13)).foregroundStyle(look.soft).fixedSize(horizontal: false, vertical: true)
            GeometryReader { space in
                let rows = Double((families.count+3)/4)
                let height = max(48, (space.size.height-(rows-1)*7)/rows)
                let diameter = max(20, min(52, height-43))
                Choice(
                    name: "Movement style", items: families, chosen: Binding(get: { selected }, set: pick),
                    gap: 7,
                    columns: 4, words: { "Move like " + $0.withArticle }
                ) { family, on, lit, focused in
                    VStack(spacing: 4) {
                        if let picture = Faces.example(family) {
                            Image(nsImage: picture).resizable().scaledToFit()
                                .frame(width: diameter, height: diameter).background(
                                    Circle().fill(look.card)
                                )
                                .clipShape(Circle())
                        }
                        Text(family.rawValue.capitalized).font(.round(14, .bold))
                        if height >= 72 { Text(family.greeting.capitalized).font(.round(11, .medium)) }
                    }
                    .lineLimit(1).minimumScaleFactor(0.78).frame(maxWidth: .infinity, maxHeight: .infinity)
                    .frame(height:height)
                    .foregroundStyle(on ? look.onStrong : look.ink)
                    .background(
                        RoundedRectangle(cornerRadius: 18).fill(
                            on ? look.strong : lit ? look.paleLit : look.pale)
                    )
                    .overlay(FocusRing(on: focused, gap: 1))
                }
            }
        }
    }
}

struct ModelShelf: View {
    let mesh: PetMesh
    let model: CatModel
    let compact: Bool
    let apply: (ModelFit) -> Void
    let audition: Clip
    let play: (Clip) -> Void
    @Environment(\.look) private var look
    private var fit: ModelFit { mesh.fit }
    private func change(_ update: (inout ModelFit) -> Void) {
        var next = fit
        update(&next)
        if next != fit { apply(next) }
    }
    private var message: String {
        switch fit.mode {
        case .named: return "Uses the joint names, weights and proportions in your model."
        case .auto:
            return mesh.source.named
                ? "Fits your model to the paws and keeps its named joints."
                : "Fits the legs, ears and tail to a standing four-legged pet."
        case .solid: return "Keeps the whole shape together like a toy. Useful for objects."
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: compact ? 8 : 12) {
            PetSegments(
                title: "Model fit",
                items: mesh.source.inBindSpace ? ModelFit.Mode.allCases : [.auto, .solid],
                selection: Binding(
                    get: { fit.mode },
                    set: { value in
                        change { current in current = ModelFit(mode: value) }
                    }), label: \.title, height: compact ? 26 : 30)
            Text(message).font(.round(13, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true).lineLimit(2)
            if fit.mode != .named {
                HStack(spacing: 10) {
                    Text("Up").font(.round(14, .bold))
                    PetSegments(
                        title: "Up axis", items: [false, true],
                        selection: Binding(
                            get: { fit.zUp },
                            set: { value in
                                change { $0.zUp = value }
                            }), label: { $0 ? "Z" : "Y" }, height: 26)
                    Button {
                        change { $0.turns = ($0.turns + 1) % 4 }
                    } label: {
                        Label("Rotate 90°", systemImage: "rotate.right").font(.round(13, .bold))
                    }.press(.pale(34)).accessibilityLabel("Rotate model 90 degrees")
                }
                HStack(spacing: 8) {
                    Text("Fit").font(.round(14, .bold))
                    PetSegments(
                        title: "Model size", items: [0.82, 1.0, 1.13],
                        selection: Binding(
                            get: { fit.scale },
                            set: { value in
                                change { $0.scale = value }
                            }), label: { $0 < 1 ? "Smaller" : $0 > 1 ? "Bigger" : "Natural" }, height: 26)
                }
            }
            if fit.mode == .named {
                HStack(spacing: 7) {
                    ForEach([Clip.walk, .run, .purr, .sleep]) { clip in
                        Button {
                            play(clip)
                        } label: {
                            PoseCard(model: model, clip: clip, chosen: clip == audition)
                        }
                        .buttonStyle(.plain).accessibilityLabel("Try " + model.label(clip))
                    }
                }
            }
            Spacer(minLength: 0)
            Label(
                fit.mode == .solid ? "One piece" : mesh.source.named ? "Named joints" : "Automatic joints",
                systemImage: "cube"
            )
            .font(.round(13, .bold))
            Text("Try a walk, a run and a nap before saving. Drag to turn the preview.")
                .font(.round(13)).foregroundStyle(look.soft).fixedSize(horizontal: false, vertical: true)
        }
    }
}

private struct PoseCard: View {
    let model: CatModel
    let clip: Clip
    let chosen: Bool
    @Environment(\.look) private var look
    @State private var art: CGImage?
    private var title: String {
        let name = model.label(clip)
        if name == "Purr and knead" { return "Purr" }
        if name == "Forehead nudge" { return "Nudge" }
        return name
    }
    var body: some View {
        VStack(spacing: 3) {
            if let art { Image(decorative: art, scale: 2).resizable().scaledToFit() }
            Text(title).font(.round(12, .bold)).lineLimit(1).minimumScaleFactor(0.78)
        }
        .padding(7).frame(maxWidth: .infinity, maxHeight: 128)
        .background(RoundedRectangle(cornerRadius: 16).fill(chosen ? look.full : look.pale))
        .overlay(
            RoundedRectangle(cornerRadius: 16).strokeBorder(chosen ? look.strong : .clear, lineWidth: 2)
        )
        .task(id: ObjectIdentifier(model)) {
            art = StudioPreview.image(
                model, clip: clip, yaw: clip == .walk || clip == .run ? -1.22 : -0.31,
                pixels: 188, phase: clip == .purr ? 0.43 : clip == .run ? 0.49 : 0.17)
        }
    }
}

struct PetGuide: View {
    @Environment(\.dismiss) private var dismiss
    @State private var copied = false
    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Make a pet").font(.round(26, .heavy))
            GuideLine(
                icon: "plus.circle", title: "Start with a pet",
                text:
                    "Use + in Pets, or Make a copy in Customize. Pick a family in Moves like."
            )
            GuideLine(
                icon: "cube", title: "Bring your own model",
                text:
                    "Drop a standing GLB or OBJ into Pets. GLB can include textures, joints and clips. Use vertex colors for OBJ."
            )
            GuideLine(
                icon: "timeline.selection", title: "Animate a single action",
                text: "Choose Animate, then try a move or drop in a GLB. Select a time and move a slider to add a pose. Other actions keep their usual movement."
            )
            GuideLine(
                icon: "square.and.arrow.up", title: "Share your design",
                text:
                    "Export a .shadowpet from Customize. It includes your edits, poses and any imported mesh."
            )
            HStack {
                Button {
                    let paste = NSPasteboard.general
                    paste.clearContents()
                    copied = paste.setString(PetExchange.guide, forType: .string)
                } label: {
                    Label(
                        copied ? "Instructions copied" : "Copy instructions for AI",
                        systemImage: copied ? "checkmark" : "doc.on.doc")
                }
                Spacer()
                Button("Done") { dismiss() }.keyboardShortcut(.defaultAction)
            }.controlSize(.large)
        }.padding(26).frame(width: 465).fixedSize(horizontal: false, vertical: true)
    }
    private struct GuideLine: View {
        let icon, title, text: String
        var body: some View {
            HStack(alignment: .top, spacing: 13) {
                Image(systemName: icon).font(.system(size: 21, weight: .semibold))
                    .foregroundStyle(.tint).frame(width: 27)
                VStack(alignment: .leading, spacing: 4) {
                    Text(title).font(.round(15, .bold))
                    Text(text).font(.round(14)).foregroundStyle(.secondary).fixedSize(
                        horizontal: false, vertical: true)
                }
            }
        }
    }
}
