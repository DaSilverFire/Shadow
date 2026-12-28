import AppKit
import SwiftUI

enum Dye {
    case coat, eyes, beans, page, fabric, pointer, clothing
    typealias Swatch = (String, UInt32)

    var palette: [Swatch] {
        switch self {
        case .pointer:
            return [("Snow", 0xffffff), ("Ink", 0x1a141f), ("Gold", 0xffba40),
                    ("Rose", 0xff557f), ("Mint", 0x32d797), ("Sky", 0x459fff), ("Iris", 0x9c72fa)]
        case .coat:
            return [("Midnight", 0x282239), ("Slate", 0x707a96), ("Cocoa", 0x8c533e),
                    ("Ginger", 0xde7131), ("Honey", 0xf1b051), ("Cream", 0xffe7c5), ("Snow", 0xfaf8ff)]
        case .eyes:
            return [("Gold", 0xffb741), ("Chestnut", 0x985938), ("Green", 0x8ed359),
                    ("Sea glass", 0x52c6ab), ("Sky", 0x62c9ff), ("Iris", 0x9992ff), ("Rose", 0xfd90af)]
        case .beans:
            return [("Pink", 0xfa95ae), ("Coral", 0xf3736b), ("Peach", 0xffbd9a),
                    ("Mulberry", 0xa35873), ("Lavender", 0xc6a6fb), ("Mocha", 0x985e53), ("Ink", 0x362b45)]
        case .page:
            return [("Sunshine", 0xffd357), ("Melon", 0xffa477), ("Blossom", 0xffbbd1),
                    ("Lilac", 0xc0afff), ("Bluebell", 0x91caff), ("Mint", 0x82dfb9), ("Milk", 0xf2e9d9)]
        case .fabric, .clothing:
            return [("Red", 0xe84850), ("Honey", 0xf99829), ("Emerald", 0x009269),
                    ("Lake", 0x2a94de), ("Navy", 0x334584), ("Grape", 0x8861cc), ("Candy", 0xec639b)]
        }
    }
}

struct DyeRow: View {
    let name: String
    let family: Dye
    @Binding var tint: UInt32?
    let picked: () -> Void
    var original: UInt32?
    @Environment(\.look) private var look

    private func value(_ number: UInt32) -> SIMD3<Double> { SIMD3<Double>(PetFinish.rgb(number)) }
    private var customColor: Binding<Color> {
        Binding(get: { Look.tone(value(tint ?? original ?? family.palette[0].1)) }, set: { color in
            guard let c = NSColor(color).usingColorSpace(.sRGB) else { return }
            func channel(_ v: CGFloat) -> UInt32 { UInt32((min(1, max(0, v)) * 255).rounded()) }
            tint = channel(c.redComponent) << 16 | channel(c.greenComponent) << 8 | channel(c.blueComponent)
            picked()
        })
    }
    var body: some View {
        let colors = family.palette
        let choices = (family == .fabric ? [] : [nil]) + colors.map { Optional.some($0.1) }
        let title: (UInt32?) -> String = { v in
            name + " · " + (colors.first(where: { $0.1 == v })?.0 ?? "Original")
        }
        return HStack(spacing: 6) {
            // Keep “Toe beans” and “Markings” readable in the smallest
            // inspector. Let the swatches give up a few points first.
            Text(name).font(.round(14, .bold)).lineLimit(1).minimumScaleFactor(0.85)
                .frame(minWidth: 69, maxWidth: .infinity, alignment: .leading)
            Choice(name: name, items: choices,
                   chosen: Binding(get: { tint }, set: { tint = $0; picked() }),
                   gap: 3, words: title, help: title) { number, chosen, lit, focused in
                let c = number.map(value)
                ZStack {
                    Circle().fill(c.map { Look.tone($0) } ?? look.pale).padding(2)
                    Circle().strokeBorder(look.ink.opacity(0.16)).padding(2)
                    if c == nil {
                        Image(systemName: "arrow.counterclockwise").font(.system(size: 11, weight: .bold))
                    } else if chosen {
                        Image(systemName: "checkmark").font(.system(size: 11, weight: .black))
                            .foregroundStyle(Look.light(c!) > 0.35 ? Look.tone(Look.soot) : Color.white)
                    }
                    Circle().strokeBorder(chosen ? look.ink : lit ? look.soft : Color.clear,
                                          lineWidth: chosen ? 2 : 1)
                }
                .frame(minWidth: 22, idealWidth: 26, maxWidth: 26).frame(height: 26)
                .overlay(FocusRing(on: focused, gap: 0.5))
            }
            .layoutPriority(1)
            ColorPicker("Custom " + name.lowercased(), selection: customColor, supportsOpacity: false)
                .labelsHidden().controlSize(.small).frame(width: 32, height: 30)
                .help("Custom " + name.lowercased())
        }
        .frame(minHeight: 36, maxHeight: 63)
    }
}
