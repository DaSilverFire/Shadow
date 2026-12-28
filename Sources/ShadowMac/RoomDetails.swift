import SwiftUI

/// The Play room's own shelf is also the header illustration for the library.
/// The fixed aspect ratio prevents the books from stretching as the window grows.
struct BookShelf: View {
    @Environment(\.look) private var look

    var body: some View {
        Canvas { context, size in
            context.withCGContext { c in
                let art = RoomPainter(c: c, w: size.width, h: size.height, night: look.dark)
                let scale = min(size.width / 206, size.height / 121)
                art.at(size.width / 2, size.height - 30 * scale, scale) { art.shelf() }
            }
        }
        .aspectRatio(206.0 / 121, contentMode: .fit)
        .accessibilityHidden(true).allowsHitTesting(false)
    }
}

/// An album portrait shares its tint with the family chooser, even before a
/// model is installed. Only cached, shipped thumbnails appear while scrolling.
struct AlbumPortrait: View {
    let family: PetSpecies
    let face: NSImage?
    let side: Double
    @Environment(\.look) private var look

    var body: some View {
        let arch = UnevenRoundedRectangle(
            topLeadingRadius: side * 0.56, bottomLeadingRadius: 12,
            bottomTrailingRadius: 12, topTrailingRadius: side * 0.56,
            style: .circular)
        ZStack(alignment: .bottom) {
            LinearGradient(
                colors: [family.portraitTint, family.portraitTint.opacity(0.66)],
                startPoint: .bottom, endPoint: .top)
            if let face {
                Image(nsImage: face).resizable().interpolation(.high).scaledToFit()
                    .frame(width: side * 0.91, height: side * 0.91)
                    .offset(y: side * 0.015)
            } else {
                Image(systemName: "pawprint.fill").font(.system(size: side * 0.43))
                    .foregroundStyle(Look.tone(Look.soot)).frame(maxHeight: .infinity)
            }
        }
        .frame(width: side * 1.12, height: side)
        .clipShape(arch)
        .overlay(arch.strokeBorder(look.ink.opacity(0.09), lineWidth: 1))
        .accessibilityHidden(true)
    }
}

/// Narrow tools leave the sides of a desktop window free. Keep their
/// calibration surfaces and all text completely clear of the decoration.
struct RoomWall: View, Equatable {
    let look: Look
    let innerWidth: CGFloat

    var body: some View {
        Canvas { context, size in
            let side = (size.width - innerWidth) / 2
            guard side >= 92 else { return }
            context.withCGContext { c in
                c.setLineJoin(.round)
                c.setLineCap(.round)
                let art = RoomPainter(c: c, w: size.width, h: size.height, night: look.dark)
                let k = min(1, (side - 22) / 182)
                let wall = look.dark ? 0xeebbf1 : 0xc07846
                for i in stride(from: 7.0, to: side - 4, by: 31) {
                    let a = (1 - i / side) * 0.045
                    art.rect(i, 0, 15, size.height, 0, wall, a)
                    art.rect(size.width - i - 15, 0, 15, size.height, 0, wall, a)
                }
                art.at(side / 2, size.height * 0.43, min(1.05, k * 1.54), -0.032) { art.portrait() }
                art.at(size.width - side / 2, size.height * 0.52, k * 0.81) { art.shelf() }
            }
        }
        .accessibilityHidden(true).allowsHitTesting(false)
    }
}

/// SwiftUI only honors the first shortcut on a button. Give Escape the
/// same action as Return, even before a field in the tool takes focus.
/// Keep the alternate shortcut out of layout, hit testing and VoiceOver.
struct SettingsDone: View {
    let close: () -> Void
    var side: Double = 19
    var body: some View {
        Button("Done", action: close)
            .press(Press(kind: .strong, height: 36, side: side, size: 15))
            .keyboardShortcut(.defaultAction)
            .background {
                Button("Back to Settings", action: close)
                    .keyboardShortcut(.cancelAction)
                    .hidden().accessibilityHidden(true)
            }
    }
}
