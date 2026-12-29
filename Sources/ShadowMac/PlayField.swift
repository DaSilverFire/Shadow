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
    var action: RoomAction?
    var autoplay = false
    var liveToys: (Set<PlayItem>) -> Void = { _ in }
    var progress: (RoundProgress?) -> Void = { _ in }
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

/// Toys and games share the play surface. Only the controls below it
/// change when a round starts, so the pet never blinks out of the room.
struct PlayField: View {
    let place: AppPages.Place
    @ObservedObject var prefs: Preferences
    let album: CatAlbum
    let sounds: Soundboard
    let running: Bool
    let atHead: Bool
    @Binding var switched: Bool
    @Binding var volume: Double
    @Environment(\.accessibilityReduceMotion) private var reduced
    @Environment(\.look) private var look
    @State private var reset = 0
    @State private var call = 0
    @State private var help = false
    @State private var games = false
    @State private var soundOpen = false
    @State private var status = ""
    @State private var notice = 0
    @State private var action: RoomAction?
    @State private var classic: Set<Toy> = []
    @State private var special: Set<PlayItem> = []
    @State private var score: RoundProgress?
    @State private var records = PlayRecords()
    @State private var newBest = false
    @State private var floor = CGSize.zero
    @GestureState private var dragging: (item: PlayItem, point: CGPoint)?
    private var wide: Bool { place == .window }
    // Cursor themes own the pointer over Play, too. Suppress the room's
    // local dot and blank cursor rect without changing the saved pet mode.
    private var pointerMode: Int32 { atHead || help || prefs.pointerTheme != nil ? 0 : prefs.pointerMode }
    private var family: PetSpecies { prefs.movement }
    private var shelfLook: Look { switched ? look.switched : look }
    private var solo: Bool { prefs.independentPlay && !reduced }

    private func event(_ text: String) {
        notice += 1
        status = text
    }
    private func doAction(_ kind: RoomAction.Kind) {
        status = ""
        action = RoomAction(kind)
    }
    var body: some View {
        VStack(spacing: 0) {
            stage.frame(height: wide ? nil : 402)
                .onGeometryChange(for: CGSize.self, of: { $0.size }) { floor = $0 }
            shelf
            if !wide { Spacer(minLength: 0) }
        }
        .background(shelfLook.page)
        .coordinateSpace(name: "playroom")
        .disabled(help)
        .overlay(alignment: .topLeading) {
            if let dragging {
                ShelfIcon(item: dragging.item, family: family, side: 49)
                    .shadow(color: .black.opacity(0.2), radius: 6, y: 5)
                    .position(dragging.point).allowsHitTesting(false)
            }
        }
        .overlay {
            if help { HowToPlay(cat: prefs.displayName, family: family, place: place) { help = false } }
        }
        .onAppear { records = PlayRecords(store: prefs.playStore) }
        .onChange(of: running) { _, live in
            if live { records = PlayRecords(store: prefs.playStore) }
        }
        .onChange(of: prefs.cat) { _, _ in
            notice += 1
            score = nil
            status = ""
            reset += 1
        }
        .task(id: notice) {
            guard !status.isEmpty else { return }
            try? await Task.sleep(for: .milliseconds(1350))
            if !Task.isCancelled { status = "" }
        }
    }
    private var stage: some View {
        ZStack(alignment: .bottom) {
            PlayScenery(scene: prefs.playScene, night: look.dark != switched).equatable()
            LiveCat(
                ground: Playground(
                    album: album, sounds: sounds, options: prefs.options, audible: prefs.sound,
                    running: running && !help, command: nil, reducedMotion: reduced,
                    pointerMode: pointerMode,
                    reaction: { _ in }, dotStyle: prefs.dotStyle, edges: prefs.edges, dreams: prefs.tricks,
                    room: PlayControls(
                        reset: reset, call: call, volume: volume, event: event,
                        toysChanged: { classic = $0 }, napAfter: prefs.activeNap, action: action,
                        autoplay: solo,
                        liveToys: { special = $0 }, progress: updateRound),
                    outline: true))
            if !status.isEmpty && score == nil {
                Text(status).font(.round(14, .bold)).lineLimit(1).foregroundStyle(shelfLook.ink)
                    .padding(.horizontal, 13).padding(.vertical, 7).background(shelfLook.card, in: Capsule())
                    .padding(.bottom, 10).allowsHitTesting(false)
            }
        }.clipped()
    }
    private var shelf: some View {
        VStack(spacing: wide ? 7 : 10) {
            if let score {
                progress(score)
            } else {
                tools
                if games { gameChoices } else { toyChoices }
            }
        }
        .frame(maxWidth: 966)
        .padding(.horizontal, wide ? 20 : 12)
        .frame(maxWidth: .infinity)
        .frame(height: wide ? 132 : 139)
        .background(shelfLook.card)
        .overlay(alignment: .top) {
            // A narrow wood lip keeps the rack visually separate from the
            // playfield. The size and drag coordinate space do not change.
            LinearGradient(colors: [Color(red: 0.97, green: 0.72, blue: 0.45),
                                    Color(red: 0.67, green: 0.38, blue: 0.27)],
                           startPoint: .top, endPoint: .bottom)
                .frame(height: 5).opacity(shelfLook.dark ? 0.7 : 1).allowsHitTesting(false)
        }
        .environment(\.look, shelfLook.onCard)
    }

    private var tools: some View {
        HStack(spacing: wide ? 8 : 4) {
            if soundOpen && !wide {
                sound
                Button("Done") { soundOpen = false }.press(.strong(32))
            } else {
                HStack(spacing: 2) {
                    tab("Toys", false)
                    tab("Games", true)
                }.padding(3).background(shelfLook.onCard.pale, in: RoundedRectangle(cornerRadius: 13, style: .continuous)).fixedSize()
                Spacer(minLength: 0)
                Button {
                    prefs.playScene = prefs.playScene.next
                    event(prefs.playScene.name)
                } label: {
                    HStack(spacing: 6) {
                        Image(systemName: prefs.playScene.icon)
                        if wide {
                            Text(prefs.playScene.name)
                            Image(systemName: "chevron.right").font(.system(size: 10, weight: .bold))
                        }
                    }
                }
                .press(Press(height: 33, side: wide ? 12 : 0, size: 14, circle: !wide))
                .accessibilityLabel("Change room").accessibilityValue(prefs.playScene.name)
                .help("Change room · " + prefs.playScene.name)
                tool(look.dark != switched ? "sun.max.fill" : "moon.stars.fill", "Switch backdrop") {
                    switched.toggle()
                }
                Button {
                    prefs.independentPlay.toggle()
                    event(prefs.independentPlay ? "Your pet can choose a toy" : "You choose the toys")
                } label: {
                    HStack(spacing: 5) {
                        Image(systemName: solo ? "pawprint.fill" : "pawprint")
                        if wide { Text("Solo play") }
                        if wide {
                            Image(systemName: "checkmark").font(.system(size: 12, weight: .bold))
                                .opacity(solo ? 1 : 0)
                        }
                    }
                }
                .press(Press(height: 33, side: wide ? 12 : 0, size: 14, circle: !wide, on: solo))
                .disabled(reduced)
                .help(
                    reduced
                        ? "Solo play pauses with Reduce Motion"
                        : "Let your pet choose toys during quiet moments"
                )
                .accessibilityLabel("Solo play").accessibilityValue(solo ? "On" : "Off")
                Spacer(minLength: 0)
                if wide {
                    sound.frame(maxWidth: 171)
                } else {
                    tool(prefs.sound ? "speaker.wave.2.fill" : "speaker.slash.fill", "Play sound") {
                        if !prefs.sound {
                            prefs.sound = true
                            call += 1
                        }
                        soundOpen = true
                    }
                }
                tool("arrow.counterclockwise", "Reset toys") {
                    reset += 1
                    event("Toys put away")
                }
                tool("questionmark", "What to try") { help = true }
            }
        }.frame(height: 38)
    }
    private func tab(_ name: String, _ selected: Bool) -> some View {
        Button(name) { games = selected }
            .press(
                Press(
                    kind: games == selected ? .strong : .bare, height: 31, side: wide ? 13 : 10,
                    size: wide ? 14 : 13)
            )
            .accessibilityAddTraits(games == selected ? .isSelected : [])
    }
    private func tool(_ symbol: String, _ label: String, action: @escaping () -> Void) -> some View {
        Button(action: action) { Image(systemName: symbol) }
            .press(Press(kind: .bare, height: 33, size: 15, circle: true))
            .help(label).accessibilityLabel(label)
    }
    private var sound: some View {
        HStack(spacing: 4) {
            tool(
                prefs.sound ? "speaker.wave.2.fill" : "speaker.slash.fill",
                (prefs.sound ? "Mute " : "Unmute ") + prefs.displayName
            ) {
                prefs.sound.toggle()
                if prefs.sound { call += 1 }
            }
            Slide(
                name: "Effects volume", said: "\(Int((volume*100).rounded()))%", value: $volume,
                range: 0...1, step: 0.01, stride: 5, quiet: !prefs.sound
            ) {}
        }.padding(.trailing, 8)
    }
    private var toyChoices: some View {
        HStack(spacing: wide ? 6 : 2) {
            ForEach(PlayItem.allCases) { item in
                let selected = special.contains(item) || item.classic.map { classic.contains($0) } == true
                Button {
                    doAction(.place(item, nil))
                } label: {
                    VStack(spacing: 2) {
                        ShelfIcon(item: item, family: family, side: wide ? 38 : 32)
                        if wide {
                            Text(item.title(family)).font(.round(12.5, .semibold)).minimumScaleFactor(0.84)
                        }
                    }
                    .frame(maxWidth: .infinity)
                    .overlay(alignment: .topTrailing) {
                        if selected {
                            Image(systemName: "checkmark.circle.fill")
                                .font(.system(size: wide ? 14 : 11, weight: .bold))
                                .foregroundStyle(shelfLook.strong)
                                .padding(.trailing, wide ? 6 : 2)
                                .offset(y: wide ? -1 : -7)
                        }
                    }
                }
                .press(
                    Press(
                        kind: .bare, height: wide ? 67 : 49, side: 0, wide: true, on: selected, corner: 14)
                )
                .overlay {
                    if selected {
                        RoundedRectangle(cornerRadius: 14, style: .continuous)
                            .strokeBorder(shelfLook.strong.opacity(0.79), lineWidth: 1.5).allowsHitTesting(false)
                    }
                }
                .simultaneousGesture(
                    DragGesture(minimumDistance: 6, coordinateSpace: .named("playroom"))
                        .updating($dragging) { value, state, _ in state = (item, value.location) }
                        .onEnded { value in
                            guard CGRect(origin: .zero, size: floor).contains(value.location) else {
                                return
                            }
                            doAction(
                                .place(
                                    item, CGPoint(x: value.location.x, y: floor.height - value.location.y)))
                        }
                )
                .help(item.hint(family))
                .accessibilityLabel(item == .food ? family.treat : item.classic?.name ?? item.title(family))
                .accessibilityHint(item.hint(family))
                .accessibilityAddTraits(selected ? .isSelected : [])
            }
        }
    }
    private var gameChoices: some View {
        let columns = wide ? 6 : 3
        let tight = floor.width < 840
        let spacing = wide ? 7.0 : 5.0
        let grid = [GridItem](repeating: .init(.flexible(minimum: 0), spacing: spacing), count: columns)
        return LazyVGrid(columns: grid, spacing: spacing) {
            ForEach(Array(RoomGame.allCases.enumerated()), id: \.element) { index, game in
                let best = records.best[game.rawValue].map { game.resultLabel($0) }
                let shortcut = KeyboardShortcut(KeyEquivalent(Character(String(index + 1))), modifiers: [])
                Button {
                    doAction(.start(game))
                } label: {
                    if wide {
                        HStack(spacing: tight ? 4 : 5) {
                            gameIcon(game, side: tight ? 24 : 30)
                            VStack(alignment: .leading, spacing: 3) {
                                Text(game.title).font(.round(tight ? 12 : 13.5, .bold)).minimumScaleFactor(0.85)
                                if let best {
                                    HStack(spacing: 3) {
                                        Image(systemName: "star.fill").font(.system(size: 10))
                                        Text(best).font(.round(tight ? 11 : 11.5)).minimumScaleFactor(0.8)
                                    }.foregroundStyle(shelfLook.soft)
                                }
                            }.frame(maxWidth: .infinity, alignment: .leading)
                        }.padding(.horizontal, tight ? 4 : 6)
                    } else {
                        HStack(spacing: 3) {
                            gameIcon(game, side: 22)
                            Text(game.title).font(.round(12, .bold)).minimumScaleFactor(0.86)
                        }
                    }
                }
                .press(Press(height: wide ? 60 : 34, side: 0, wide: true, corner: wide ? 15 : 11))
                .keyboardShortcut(running && !help ? shortcut : nil)
                .accessibilityLabel(game.title)
                .accessibilityValue(best.map { "Personal best " + $0 } ?? "")
                .accessibilityHint(game.prompt)
                .help(game.prompt + (best.map { " · Best " + $0 } ?? ""))
            }
        }
    }

    @ViewBuilder private func gameIcon(_ game: RoomGame, side: Double) -> some View {
        if let toy = game.symbol {
            ShelfIcon(item: toy, family: family, side: side)
                .scaleEffect(toy == .box ? 0.79 : 1)
        } else {
            let art = game == .bells ? GameArt.bells[0] : game == .stars ? GameArt.star : GameArt.mail
            Image(decorative: art.image, scale: ToyArt.density).resizable().scaledToFit()
                .frame(width: side, height: side).accessibilityHidden(true)
        }
    }

    private func updateRound(_ next: RoundProgress?) {
        if let next, next.finished, score?.finished != true {
            newBest = records.save(next, to: prefs.playStore)
        } else if next?.finished != true {
            newBest = false
        }
        score = next
    }

    @ViewBuilder private func challengeControls(_ result: RoundProgress, _ hint: GameHint) -> some View {
        let canAct = running && !help && !soundOpen && hint.ready
        if wide {
            Text(hint.words).font(.round(15, .semibold))
                .accessibilityAddTraits(.updatesFrequently)
            Spacer(minLength: 0)
        }
        if result.game == .post {
            ForEach(0..<4, id: \.self) { i in
                let name = ["Left", "Up", "Down", "Right"][i]
                let key: KeyEquivalent = [.leftArrow, .upArrow, .downArrow, .rightArrow][i]
                let available = canAct && hint.directions.contains(i)
                Button {
                    doAction(.assist(i))
                } label: {
                    Image(systemName: "arrow." + name.lowercased())
                }
                .press(Press(height: 40, side: 0, size: 17, wide: true,
                             on: hint.pressed == i, corner: 13))
                .frame(width: wide ? 63 : nil)
                .keyboardShortcut(available ? KeyboardShortcut(key, modifiers: []) : nil)
                .accessibilityLabel("Step " + name.lowercased()).help(name + " arrow")
                .disabled(!available)
            }
        } else {
            ForEach(0..<3, id: \.self) { i in
                let label = result.game == .bells ? BellSong.names[i] : ["Left", "Middle", "Right"][i]
                let key = KeyboardShortcut(KeyEquivalent(Character(String(i+1))), modifiers: [])
                Button {
                    doAction(.assist(i))
                } label: {
                    HStack(spacing: 4) {
                        if result.game == .bells {
                            Image(decorative: GameArt.bells[i].image, scale: ToyArt.density)
                                .resizable().scaledToFit().frame(width: 28, height: 28)
                        }
                        Text("\(i + 1)" + (wide || result.game != .bells ? " · " + label : ""))
                            .font(.round(wide ? 14 : 13, .bold))
                    }
                }
                .press(Press(kind: hint.pressed == i ? .strong : .pale, height: 40,
                             side: wide ? 14 : 0, wide: !wide, corner: 13))
                .keyboardShortcut(canAct ? key : nil)
                .accessibilityLabel("\(i + 1) · \(label)").accessibilityHint("Press \(i+1)")
                .accessibilityAddTraits(hint.pressed == i ? .isSelected : [])
                .disabled(!canAct)
            }
            if result.game == .bells {
                Button { doAction(.assist(3)) } label: { Image(systemName: "ear") }
                    .press(.disc(38)).keyboardShortcut(canAct ? KeyboardShortcut("r", modifiers: []) : nil)
                    .help("Hear the tune again · R").accessibilityLabel("Repeat tune").disabled(!canAct)
            }
        }
    }
    @ViewBuilder private func progress(_ result: RoundProgress) -> some View {
        let title = result.game.title
        let won = result.finished
        HStack(spacing: 10) {
            Button {
                doAction(.finish)
            } label: {
                Image(systemName: "chevron.left").fontWeight(.bold)
            }
            .press(.disc(32, size: 14)).help("Leave game").accessibilityLabel("Leave game")
            .keyboardShortcut(running ? .cancelAction : nil)
            Text(title).font(.round(17, .bold))
            if wide, let best = records.best[result.game.rawValue] {
                Text("Best · " + result.game.resultLabel(best))
                    .font(.round(13)).foregroundStyle(shelfLook.soft)
            }
            Spacer(minLength: 4)
            HStack(spacing: 5) {
                Image(systemName: won ? "star.fill" : "flag.fill")
                Text("\(result.score) / \(result.game.goal)").monospacedDigit()
            }.font(.round(15, .bold)).accessibilityElement(children: .combine)
        }.frame(height: 39)
        HStack(spacing: 8) {
            if won {
                VStack(alignment: .leading, spacing: 3) {
                    Text(newBest ? "New best!" : "You did it!").font(.round(16, .bold))
                    Text(result.game.resultLabel(result.result)).font(.round(13))
                        .foregroundStyle(shelfLook.soft)
                }
                Spacer()
                Button("Play again") { doAction(.start(result.game)) }.press(.strong(42))
                    .keyboardShortcut(running ? .defaultAction : nil)
            } else if let hint = result.hint {
                challengeControls(result, hint)
            } else if result.game == .find {
                if wide {
                    Text(findHint(result)).font(.round(15, .semibold))
                    Spacer(minLength: 0)
                }
                ForEach(0..<3, id: \.self) { i in
                    let label = ["Left", "Middle", "Right"][i]
                    let canGuess = running && result.picking && !help && !soundOpen
                    Button("\(i + 1) · \(label)") { doAction(.assist(i)) }
                        .press(.pale(40, wide: !wide))
                        .keyboardShortcut(canGuess ? KeyboardShortcut(
                            [KeyEquivalent("1"), "2", "3"][i], modifiers: []) : nil)
                        .accessibilityLabel(label + " box")
                        .accessibilityHint("Press \(i + 1) to choose")
                        .disabled(!result.picking)
                }
            } else {
                Text(
                    result.game == .toss && !family.canine
                        ? "Flick the yarn through the target" : result.game.prompt
                )
                .font(.round(wide ? 15 : 13, .semibold)).lineLimit(2).fixedSize(
                    horizontal: false, vertical: true)
                Spacer(minLength: 0)
                Button(result.game == .toss ? "Aim & toss" : "Pop one") { doAction(.assist(0)) }
                    .press(.strong(41))
            }
        }.frame(height: wide ? 60 : 50)
        if !wide, let hint = result.hint, !won {
            Text(hint.words).font(.round(13, .semibold)).lineLimit(1)
                .accessibilityAddTraits(.updatesFrequently)
        } else if !wide && result.game == .find && !won {
            Text(findHint(result)).font(.round(12, .semibold)).lineLimit(1)
        }
    }
    private func findHint(_ result: RoundProgress) -> String {
        if result.picking { return "Which box?" }
        if let hit = result.found { return hit ? "Found it!" : "Nearly! Watch again." }
        return "Watch where the mouse hides"
    }
}

/// A toy the way it lies in the room, as a picture for its button.
struct ToyThing: View {
    let toy: Toy
    var family: PetSpecies = .cat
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
            case .fish: part(ToyArt.snack(family, part: 0))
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
    let family: PetSpecies
    private var dog: Bool { family.canine }
    let place: AppPages.Place
    let close: () -> Void

    var body: some View {
        Card(title: "Playing with " + cat, place: place, width: 452, close: close) {
            VStack(alignment: .leading, spacing: 18) {
                idea(
                    "hand.draw.fill", "Toys",
                    "Click to drop a toy, or drag it where you like. Flick the ball or yarn and let \(cat) chase it."
                )
                idea(
                    "gamecontroller.fill", "Games",
                    "Steer the basket or echo the bells with 1–3. Use the arrow keys to deliver mail. Escape leaves a round."
                )
                idea(
                    "pawprint.fill", "Solo play",
                    "Your pet chooses a toy after a few quiet seconds. Tap the paw to turn this on or off.")
                idea(
                    "sun.max.fill", "Change the room",
                    "Tap the room name to cycle through five scenes, including Alpine and Pond. Tap the sun or moon to change the light."
                )
            }.padding(.vertical, 5)
        }
    }
    private func idea(_ icon: String, _ name: String, _ words: String) -> some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: icon).frame(width: 24, height: 22)
            VStack(alignment: .leading, spacing: 3) {
                Text(name).font(.round(16, .bold))
                Text(words).font(.round(14, .medium)).opacity(0.84).fixedSize(
                    horizontal: false, vertical: true)
            }
        }
    }
}
