import SwiftUI

/// Edits stay in the same profile draft as the rest of the studio. Keep
/// the familiar swatches and native color mixer on every paintable region.
struct MakerPalette: View {
    @Binding var draft: PetProfile
    @Binding var turning: Double
    @Binding var paws: Bool
    @Environment(\.look) private var look

    private typealias Region = WritableKeyPath<FurColors, UInt32?>
    private var finish: PetFinish { draft.finish }
    private var fur: FurColors { finish.furColors }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 10) {
                coat
                Divider()
                face
                Divider()
                eyes
                Divider()
                bodyFur
                Divider()
                feet
                Divider()
                tail
                Divider()
                room
            }
            .padding(.trailing, 9).padding(.vertical, 4)
        }
        .scrollIndicatorsFlash(onAppear: true)
    }

    private func show(_ yaw: Double, pads: Bool = false) {
        paws = pads
        turning = yaw
    }

    private func row(
        _ title: String, _ dye: Dye, _ tint: Binding<UInt32?>, original: UInt32? = nil,
        yaw: Double = -0.48, pads: Bool = false
    ) -> some View {
        DyeRow(name: title, family: dye, tint: tint, picked: {
            show(yaw, pads: pads)
        }, original: original).frame(height: 38)
    }

    private func furRow(
        _ label: String, _ region: Region, _ yaw: Double, dye: Dye = .coat
    ) -> some View {
        let tint = Binding<UInt32?>(
            get: { draft.finish.furColors[keyPath: region] },
            set: { draft.finish.furColors[keyPath: region] = $0 }
        )
        return row(label, dye, tint, yaw: yaw)
    }

    private func note(_ text: String) -> some View {
        Text(text).font(.round(12.5, .medium)).foregroundStyle(look.soft)
            .fixedSize(horizontal: false, vertical: true)
    }

    private var coat: some View {
        let changed = finish.coat != nil || fur.light != nil || fur.dark != nil || finish.styling.pigment != nil || finish.wardrobe.markTint != nil
        return VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Coat", changed: changed) {
                var next = finish
                next.coat = nil
                next.furColors.light = nil
                next.furColors.dark = nil
                next.styling.pigment = nil
                next.wardrobe.markTint = nil
                draft.finish = next
                show(-0.62)
            }
            note("Choose a swatch or use the color well on the right to mix your own.")
            row("Base", .coat, $draft.finish.coat, original: finish.look?.coat, yaw: -0.64)
            furRow("Light fur", \.light, -0.56)
            furRow("Dark fur", \.dark, -0.85)
            if finish.styling.pattern != 0 {
                row("Pattern", .coat, $draft.finish.styling.pigment, original: 0x592e35, yaw: -0.85)
            }
            if finish.wardrobe.mark != .natural {
                row("Markings", .coat, $draft.finish.wardrobe.markTint, original: 0xffefcf)
            } else {
                note("Choose Marks in Shape to add extra markings.")
            }
        }
    }

    private var face: some View {
        let changed = fur.head != nil || fur.muzzle != nil || fur.nose != nil || fur.ears != nil || fur.innerEars != nil
        return VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Face & ears", changed: changed) {
                var next = fur
                next.head = nil
                next.muzzle = nil
                next.nose = nil
                next.ears = nil
                next.innerEars = nil
                draft.finish.furColors = next
                show(-0.12)
            }
            furRow("Head", \.head, -0.21)
            furRow("Muzzle", \.muzzle, -0.14)
            furRow("Nose", \.nose, -0.08, dye: .beans)
            furRow("Ears", \.ears, -0.54)
            furRow("Inner ears", \.innerEars, -0.12, dye: .beans)
        }
    }

    private var separateEyes: Binding<Bool> {
        Binding(get: { draft.finish.otherEye != nil }, set: { split in
            let different: UInt32 = draft.finish.eyes == 0x62c9ff ? 0xffb741 : 0x62c9ff
            draft.finish.otherEye = split ? different : nil
            show(0)
        })
    }

    private var originalRightEye: UInt32? {
        guard let design = finish.look, design.iris != design.otherIris else { return nil }
        return design.otherIris
    }

    private var eyes: some View {
        let changed = finish.eyes != nil || finish.otherEye != originalRightEye || finish.glintColor != nil
        return VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Eyes", changed: changed) {
                var next = finish
                next.eyes = nil
                next.otherEye = originalRightEye
                next.glintColor = nil
                draft.finish = next
                show(0)
            }
            Toggle("Different eye colors", isOn: separateEyes)
                .toggleStyle(.switch).controlSize(.small).font(.round(13.5, .medium))
                .tint(look.strong).padding(.vertical, 4)
            row(finish.otherEye == nil ? "Both eyes" : "Left eye", .eyes, $draft.finish.eyes,
                original: finish.look?.iris, yaw: 0)
            if finish.otherEye != nil {
                row("Right eye", .eyes, $draft.finish.otherEye, original: originalRightEye, yaw: 0)
            }
            DyeRow(name: "Glint", family: .pointer, tint: $draft.finish.glintColor, picked: {
                if draft.finish.glintColor != nil && draft.finish.glint == .natural {
                    draft.finish.glint = .sparkle
                }
                show(0)
            }, original: 0xfff8de).frame(height: 38)
        }
    }

    private var bodyFur: some View {
        VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Body", changed: fur.chest != nil || fur.belly != nil || fur.back != nil) {
                var next = fur
                next.chest = nil
                next.belly = nil
                next.back = nil
                draft.finish.furColors = next
                show(-0.76)
            }
            furRow("Chest", \.chest, -0.38)
            furRow("Belly", \.belly, -1.12)
            furRow("Back", \.back, -2.14)
        }
    }

    private var feet: some View {
        let legs = fur.frontLegs != nil || fur.backLegs != nil
        let pads = fur.frontPaws != nil || fur.backPaws != nil || finish.beans != nil
        return VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Legs & paws", changed: legs || pads) {
                var next = finish
                next.furColors.frontLegs = nil
                next.furColors.backLegs = nil
                next.furColors.frontPaws = nil
                next.furColors.backPaws = nil
                next.beans = nil
                draft.finish = next
                show(-0.72)
            }
            furRow("Front legs", \.frontLegs, -0.38)
            furRow("Back legs", \.backLegs, -2.22)
            furRow("Front paws", \.frontPaws, -0.32)
            furRow("Back paws", \.backPaws, -2.11)
            row("Toe beans", .beans, $draft.finish.beans, yaw: 0, pads: true)
            Button {
                show(paws ? -0.58 : 0, pads: !paws)
            } label: {
                Label(paws ? "Show whole pet" : "Show paw pads", systemImage: "pawprint.fill")
            }
            .press(Press(height: 32, side: 12, size: 13, wide: true))
        }
    }

    private var tail: some View {
        VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Tail", changed: fur.tail != nil || finish.tipColor != nil) {
                var next = finish
                next.furColors.tail = nil
                next.tipColor = nil
                draft.finish = next
                show(-1.48)
            }
            furRow("Tail", \.tail, -1.48)
            DyeRow(name: "Tip", family: .coat, tint: $draft.finish.tipColor, picked: {
                if draft.finish.tipColor != nil && draft.finish.tip == .natural {
                    draft.finish.tip = .tip
                }
                show(-1.48)
            }, original: 0xfff2d2).frame(height: 38)
        }
    }

    private var room: some View {
        VStack(alignment: .leading, spacing: 4) {
            MakerHeader(title: "Room", changed: draft.accent != nil) {
                draft.accent = nil
                show(-0.42)
            }
            row("Accent", .page, $draft.accent, original: finish.look?.accent)
        }
    }
}
