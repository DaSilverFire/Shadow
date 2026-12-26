import AppKit
import ShadowCore
import SwiftUI

struct PlayControls {
    var reset: Int
    var call: Int
    var volume: Double
    var event: (String) -> Void
    /// The toy that was asked for last, and what to do when toys come and go.
    var gift = Gift()
    var toysChanged: (Set<Toy>) -> Void = { _ in }
    var napAfter = PetMotion.standard.napAfter
    struct Gift: Equatable {
        var toy = Toy.fish
        var count = 0
        var at: CGPoint?
    }
}

#if DEBUG
/// Reference clips for the engine's reaction checks.
enum Reactions {
    static let all: [(name: String, clip: Clip)] = [
        ("Paws", .both), ("Roll", .roll), ("Spin", .spin), ("Meow", .meow), ("Nap", .sleep),
        ("Yawn", .yawn),
        ("Scratch", .scratch), ("Chase tail", .tail), ("Biscuits", .knead), ("Pounce", .pounce),
        ("Perk up", .perk),
    ]
    /// In the narrow panel, in lines of about one width.
    static let lines = [all[0..<5], all[5..<8], all[8..<11]]
}
#endif

extension Clip {
    /// What it is called about any cat.
    var name: String { title.replacingOccurrences(of: " his ", with: " ") }
}

/// Life-size mouse interaction. The desktop instance stands down over this
/// window. This room and the independent overlay share their motion engine.
struct PlayField: View {
    let place: AppPages.Place
    @ObservedObject var prefs: Preferences
    let album: CatAlbum
    let sounds: Soundboard
    let running: Bool
    /// The pointer is on the names of the pages, which lie over the top of the room.
    let atHead: Bool
    /// The room has the other light than the page.
    @Binding var switched: Bool
    @Binding var volume: Double
    @Environment(\.accessibilityReduceMotion) private var reduced
    @Environment(\.look) private var look
    @State private var reset = 0
    @State private var call = 0
    @State private var help = false
    @State private var status = ""
    @State private var notice = 0
    @State private var gift = PlayControls.Gift()
    @State private var toys: Set<Toy> = []
    @State private var floor = CGSize.zero
    @GestureState private var dragging: (toy: Toy, point: CGPoint)?
    private var window: Bool { place == .window }
    private var pointerMode: Int32 { atHead || help ? 0 : prefs.pointerMode }
    private var hint: String {
        if !status.isEmpty { return status }
        return prefs.isDog ? "Throw the ball to play fetch" : "Flick the yarn across the room"
    }
    private func event(_ message: String) {
        notice += 1
        status = message
    }
    var body: some View {
        VStack(spacing: 0) {
            room.lightSwitched(switched).frame(height: window ? nil : 402)
                .onGeometryChange(for: CGSize.self, of: { $0.size }) { floor = $0 }
            if window { strip } else { narrowStrip }
        }
        .disabled(help)
        .onChange(of: prefs.cat) { _, _ in
            status = ""
            notice += 1
        }
        .background(look.page)
        .coordinateSpace(name: "playroom")
        .overlay(alignment: .topLeading) {
            if let dragging {
                ToyThing(toy: dragging.toy, dog: prefs.isDog, scale: dragging.toy == .box ? 0.77 : 1.12)
                    .shadow(color: .black.opacity(0.18), radius: 4, y: 5)
                    .position(dragging.point)
                    .allowsHitTesting(false).accessibilityHidden(true)
            }
        }
        .overlay {
            if help {
                HowToPlay(cat: prefs.displayName, dog: prefs.isDog, place: place) { help = false }
            }
        }
        .task(id: notice) {
            if status.isEmpty { return }
            try? await Task.sleep(for: .milliseconds(1300))
            if !Task.isCancelled { status = "" }
        }
    }

    private var room: some View {
        Room(message: hint) { dark in
            Playground(
                album: album, sounds: sounds, options: prefs.options, audible: prefs.sound,
                running: running, command: nil, reducedMotion: reduced, pointerMode: pointerMode,
                reaction: { _ in }, dotStyle: prefs.dotStyle, edges: prefs.edges, dreams: prefs.tricks,
                room: PlayControls(
                    reset: reset, call: call, volume: volume, event: event, gift: gift,
                    toysChanged: { toys = $0 }, napAfter: prefs.activeNap),
                outline: dark)
        }
    }

    private var strip: some View {
        HStack(spacing: 18) {
            sound(height: 54).frame(maxWidth: 238)
            pads(width: 74, height: 58)
            discs(side: 48)
        }
        .frame(maxWidth: 940).padding(.horizontal, 30).padding(.top, 16).padding(.bottom, 21)
    }
    private var narrowStrip: some View {
        VStack(spacing: 13) {
            pads(width: nil, height: 52)
            HStack(spacing: 10) {
                sound(height: 46)
                discs(side: 46)
            }
            Spacer(minLength: 0)
        }
        .padding(.horizontal, 18).padding(.top, 13).frame(maxHeight: .infinity)
    }
    private func sound(height: Double) -> some View {
        HStack(spacing: 6) {
            Button {
                prefs.sound.toggle()
                if prefs.sound { call += 1 }
            } label: {
                Image(systemName: prefs.sound ? "speaker.wave.2.fill" : "speaker.slash.fill")
            }
            .press(Press(kind: .bare, height: 38, size: 16, circle: true))
            .help(prefs.sound ? "Mute \(prefs.displayName)" : "Unmute \(prefs.displayName)")
            .accessibilityLabel(prefs.sound ? "Mute \(prefs.displayName)" : "Unmute \(prefs.displayName)")
            Slide(
                name: "Play volume", said: "\(Int((volume * 100).rounded()))%", value: $volume,
                range: 0...1, step: 0.01,
                stride: 5, quiet: !prefs.sound
            ) { call += 1 }
            .help("Adjust the sound in Play. There is no sound while muted.")
        }
        .padding(.leading, 10).padding(.trailing, 18).frame(height: height)
        .background(RoundedRectangle(cornerRadius: 18, style: .continuous).fill(look.pale))
    }
    private func pads(width: Double?, height: Double) -> some View {
        HStack(spacing: 10) {
            ForEach(Toy.allCases) { toy in
                Button {
                    gift = PlayControls.Gift(toy: toy, count: gift.count + 1)
                } label: {
                    ToyThing(toy: toy, dog: prefs.isDog, scale: toy == .box ? 0.44 : toy == .laser ? 1.15 : 1.04)
                        .offset(y: toy == .box ? 10 : 0).frame(width: width.map { CGFloat($0) })
                }
                .press(
                    Press(height: height, side: 0, wide: width == nil, on: toys.contains(toy), corner: 18)
                )
                .simultaneousGesture(DragGesture(minimumDistance: 6, coordinateSpace: .named("playroom"))
                    .updating($dragging) { value, state, _ in state = (toy, value.location) }
                    .onEnded { value in
                        guard CGRect(origin: .zero, size: floor).contains(value.location) else { return }
                        let point = CGPoint(x: value.location.x, y: floor.height - value.location.y)
                        gift = PlayControls.Gift(toy: toy, count: gift.count + 1, at: point)
                    })
                .help(prefs.isDog && toy == .fish ? "Give a biscuit" : toy.help)
                .accessibilityLabel(prefs.isDog && toy == .fish ? "Biscuit" : toy.name)
                .accessibilityAddTraits(toys.contains(toy) ? .isSelected : [])
            }
        }
    }
    private func discs(side: Double) -> some View {
        HStack(spacing: 10) {
            Button {
                switched.toggle()
            } label: {
                Image(systemName: "circle.lefthalf.filled")
            }.press(.disc(side)).help("Switch backdrop").accessibilityLabel("Switch backdrop")
            Button {
                reset += 1
                event("Toys reset")
            } label: {
                Image(systemName: "arrow.counterclockwise")
            }.press(.disc(side)).help("Reset toys").accessibilityLabel("Reset toys")
            Button {
                help = true
            } label: {
                Image(systemName: "questionmark")
            }.press(.disc(side)).help("What to try").accessibilityLabel("What to try")
        }
    }
}

private struct Room: View {
    let message: String
    let ground: (Bool) -> Playground
    @Environment(\.look) private var look
    var body: some View {
        ZStack(alignment: .bottom) {
            look.room
            Text(message).font(.round(15)).foregroundStyle(look.soft).lineLimit(1)
                .padding(.bottom, 12).allowsHitTesting(false)
            LiveCat(ground: ground(look.dark))
        }
        .clipped()
    }
}

/// A toy the way it lies in the room, as a picture for its button.
struct ToyThing: View {
    let toy: Toy
    var dog = false
    var scale = 1.0
    private func part(_ p: ToyArt.Picture, wide: Double = 1) -> some View {
        Image(decorative: p.image, scale: ToyArt.density).resizable()
            .frame(width: p.size.width * scale, height: p.size.height * scale)
            .scaleEffect(x: wide, y: 1, anchor: UnitPoint(x: p.anchor.x, y: 1 - p.anchor.y))
            .offset(
                x: (0.5 - p.anchor.x) * p.size.width * scale, y: (p.anchor.y - 0.5) * p.size.height * scale
            )
            .frame(width: 0, height: 0)
    }
    var body: some View {
        ZStack {
            switch toy {
            case .fish: part(dog ? ToyArt.biscuit[0] : ToyArt.fish[0])
            case .laser: part(ToyArt.laser)
            case .butterfly:
                part(ToyArt.wing, wide: -0.9)
                part(ToyArt.wing, wide: 0.9)
                part(ToyArt.body)
            case .box:
                part(ToyArt.boxBack)
                part(ToyArt.boxFront)
            }
        }
    }
}

private struct HowToPlay: View {
    let cat: String
    let dog: Bool
    let place: AppPages.Place
    let close: () -> Void

    var body: some View {
        Card(title: "Playing with " + cat, place: place, width: 452, close: close) {
            VStack(alignment: .leading, spacing: 18) {
                idea("hand.draw.fill", dog ? "Play fetch" : "Toss the yarn",
                     dog ? "Drag the ball and let go with a flick. Keep still while \(cat) brings it back."
                         : "Grab the yarn, throw it and wait. A click beside the ball bats it away.")
                idea("pawprint.fill", "Play together",
                     dog ? "Click for a paw. Wiggle gently for a play bow, shake faster for a tumble, or scroll to roll over."
                         : "Click for a paw. Wiggle gently for a purr, shake faster for a tumble, or scroll for a roll.")
                idea("sparkles", "Try the toys",
                     "Drag a toy into the room or click to drop it. Move the dot to start a chase. Leave the box out and watch.")
                idea("rectangle.leadinghalf.inset.filled", "Play at the edges",
                     "Rest your pointer at a side. Slide along it for a paw, or watch for a surprise sprint.")
            }.padding(.vertical, 5)
        }
    }
    private func idea(_ icon: String, _ name: String, _ words: String) -> some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: icon).frame(width: 24, height: 22)
            VStack(alignment: .leading, spacing: 3) {
                Text(name).font(.round(16, .bold))
                Text(words).font(.round(14, .medium)).opacity(0.84).fixedSize(horizontal: false, vertical: true)
            }
        }
    }
}
