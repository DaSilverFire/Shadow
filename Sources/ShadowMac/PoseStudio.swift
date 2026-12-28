import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// The preview renderer owns the clock. Only the small ruler observes each
/// tick, so a playing clip doesn't lay out any of the sliders or menus.
private final class PoseClock: ObservableObject {
    @Published var phase = 0.0
}

private struct PoseRuler: View {
    @ObservedObject var clock: PoseClock
    var book: PoseBook
    let playing: Bool
    let seek: (Double) -> Void
    @Environment(\.look) private var look
    private var position: Double { playing ? clock.phase : book.phase }
    var body: some View {
        HStack(spacing: 14) {
            GeometryReader { g in
                let width = max(1, g.size.width)
                let keys = book.frames
                ZStack(alignment: .leading) {
                    Capsule().fill(look.groove).frame(height: 3).padding(.horizontal, 7)
                    Capsule().fill(look.strong).frame(width: max(0, width - 14) * position, height: 3)
                        .padding(.leading, 7)
                    Canvas { context, size in
                        for key in keys {
                            let x = 7 + key.at * (size.width - 14)
                            let y = size.height / 2
                            let radius: Double =
                                abs(position - key.at) < 0.0002 ? 8 : keys.count < 17 ? 5.5 : 2.5
                            var mark = Path()
                            mark.move(to: CGPoint(x: x, y: y - radius))
                            mark.addLine(to: CGPoint(x: x + radius, y: y))
                            mark.addLine(to: CGPoint(x: x, y: y + radius))
                            mark.addLine(to: CGPoint(x: x - radius, y: y))
                            mark.closeSubpath()
                            context.fill(mark, with: .color(look.strong))
                        }
                    }
                    Circle().fill(look.onStrong).frame(width: 10, height: 10)
                        .overlay(Circle().stroke(look.strong, lineWidth: 2))
                        .offset(x: 2 + (width - 14) * position)
                }.frame(maxHeight: .infinity).contentShape(Rectangle())
                    .gesture(
                        DragGesture(minimumDistance: 0).onChanged { drag in
                            let t = min(1, max(0, (drag.location.x - 7) / max(1, width - 14)))
                            if let nearest = keys.min(by: { abs($0.at - t) < abs($1.at - t) }),
                                abs(t - nearest.at) * width <= 6
                            {
                                seek(nearest.at)
                            } else {
                                seek(t)
                            }
                        }
                    )
                    .accessibilityElement()
                    .accessibilityLabel("Animation position")
                    .accessibilityValue("\(Int(position*100)) percent")
                    .accessibilityAdjustableAction { direction in
                        seek(
                            max(
                                0,
                                min(
                                    1,
                                    position + (direction == .increment ? 1 : -1) / Double(book.slot.count))
                            ))
                    }
            }.padding(.horizontal, 5)
            Text(String(format: "%.2fs", position * book.slot.seconds))
                .font(.round(13, .bold)).monospacedDigit().frame(width: 50, alignment: .trailing)
        }.frame(height: 30)
    }
}

struct PoseStudio: View {
    let model: CatModel
    let profile: PetProfile
    let name: String
    let running: Bool
    let scene: PlayScene
    let close: (PoseBook?) -> Void

    @Environment(\.look) private var look
    @Environment(\.stillCat) private var still
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var book: PoseBook
    @State private var dressed: CatModel
    @State private var playing = false
    @State private var clock = PoseClock()
    @State private var yaw = -0.32
    @State private var origin: Double?
    @State private var speed = 1.0
    @State private var zone = Zone.head
    @State private var compare = false
    @State private var unedited: CatModel?
    @State private var before: [PoseBook] = []
    @State private var after: [PoseBook] = []
    @State private var inDrag = false
    @State private var reading = false
    @State private var dropReady = false
    @State private var issue: String?
    @State private var imported = 0
    @State private var rename = false
    @State private var proposed = ""

    init(
        model: CatModel, profile: PetProfile, name: String, running: Bool, scene: PlayScene = .sunroom,
        close: @escaping (PoseBook?) -> Void
    ) {
        self.model = model
        self.profile = profile
        self.name = name
        self.running = running
        self.scene = scene
        self.close = close
        let actions = profile.animations ?? []
        _book = State(
            initialValue: PoseBook(actions: actions, slot: actions.compactMap(\.clip).first ?? .idle))
        _dressed = State(initialValue: model)
    }

    private enum Zone: String, CaseIterable {
        case head = "Head"
        case face = "Face"
        case paws = "Paws"
        case tail = "Tail"
        case body = "Body"
        case turn = "Turn"
        var lanes: [PoseLane] {
            switch self {
            case .head: return [.tilt, .nod, .look, .earL, .earR]
            case .face: return [.blink, .jaw, .gazeX, .gazeY]
            case .paws: return [.pawL, .pawR, .reachL, .reachR, .footL, .footR]
            case .tail: return [.tail, .raise, .curl]
            case .body: return [.sway, .bow, .rise, .hop, .squash]
            case .turn: return [.twist, .roll, .pitch]
            }
        }
    }
    private var card: Look { look.onCard }
    private var isPlaying: Bool { playing && running && still == nil }
    private var current: CatModel { compare ? (unedited ?? dressed) : dressed }
    private var active: Int { book.actions.count - book.free.count }
    private var first: Double { book.frames.first?.at ?? 0 }

    private func seek(_ t: Double) {
        playing = false
        book.phase = min(1, max(0, t))
        clock.phase = book.phase
    }
    private func update(_ next: PoseBook) throws {
        var trial = profile
        trial.animations = try PetAction.checked(next.actions)
        // Only the selected action is sampled on screen. Keep an existing
        // actor when the playhead or the selected body part changes.
        if next.actions != book.actions { dressed = try dressed.customized(trial) }
        book = next
        compare = false
        seek(next.phase)
    }
    private func edit(_ apply: (inout PoseBook) -> Void) {
        if isPlaying { seek(clock.phase) }
        let previous = book
        var next = book
        apply(&next)
        guard next != previous else { return }
        do {
            try update(next)
            if !inDrag {
                if before.count >= 40 { before.removeFirst() }
                before.append(previous)
            }
            after = []
        } catch { issue = error.localizedDescription }
    }
    private func history(undo: Bool) {
        let old = book
        guard let next = undo ? before.last : after.last else { return }
        do {
            try update(next)
            if undo {
                before.removeLast()
                after.append(old)
            } else {
                after.removeLast()
                before.append(old)
            }
        } catch { issue = error.localizedDescription }
    }
    private func adjust(_ started: Bool) {
        if started {
            if isPlaying { seek(clock.phase) }
            if !inDrag {
                if before.count >= 40 { before.removeFirst() }
                before.append(book)
            }
        } else if before.last == book {
            _ = before.popLast()
        }
        inDrag = started
    }
    private func importFile(_ url: URL) {
        guard !reading else { return }
        reading = true
        Task {
            defer { reading = false }
            do {
                let list = try await Task.detached(priority: .userInitiated) {
                    let scope = url.startAccessingSecurityScopedResource()
                    defer { if scope { url.stopAccessingSecurityScopedResource() } }
                    return try PetAction.readClips(url)
                }.value
                edit { $0.append(list) }
                if issue == nil { imported = list.count }
            } catch { issue = error.localizedDescription }
        }
    }
    private func choose() {
        let open = NSOpenPanel()
        open.title = "Import animations"
        open.message =
            "Bring in clips from a local GLB or Shadow pet. Your model and existing actions stay in place."
        open.allowedContentTypes = ["glb", PetFile.type].compactMap { UTType(filenameExtension: $0) }
        open.prompt = "Read clips"
        open.canChooseDirectories = false
        PetExchange.present(open) { url in importFile(url) }
    }
    var body: some View {
        GeometryReader { space in
            let width = min(1050, space.size.width - 42)
            let height = min(578, space.size.height - 88)
            let form = max(366, min(468, width * 0.5))
            VStack(spacing: 0) {
                header.frame(height: 60)
                Spacer(minLength: 4)
                HStack(spacing: 18) {
                    stage.frame(width: width - form - 18, height: height)
                    controls.frame(width: form, height: height)
                        .background(RoundedRectangle(cornerRadius: 26, style: .continuous).fill(look.card))
                        .environment(\.look, card)
                }.frame(width: width, height: height)
                Spacer(minLength: 18)
            }.frame(width: space.size.width, height: space.size.height)
        }
        .font(.round(14, .semibold))
        .foregroundStyle(look.ink)
        .background(look.page)
        .onAppear {
            var clean = profile
            clean.animations = nil
            unedited = try? model.customized(clean)
        }
        .onChange(of: running) { _, value in if !value { playing = false } }
        .onChange(of: reduced) { _, value in if value { playing = false } }
        .overlay {
            if dropReady {
                RoundedRectangle(cornerRadius: 24).stroke(
                    look.strong, style: StrokeStyle(lineWidth: 3, dash: [6, 5])
                ).padding(10).allowsHitTesting(false)
            }
        }
        .onDrop(of: [UTType.fileURL], isTargeted: $dropReady) { items in
            guard items.count == 1, let source = items.first, !reading else { return false }
            source.loadDataRepresentation(forTypeIdentifier: UTType.fileURL.identifier) { data, _ in
                let url = data.flatMap { URL(dataRepresentation: $0, relativeTo: nil) }
                DispatchQueue.main.async {
                    if let url, url.isFileURL {
                        importFile(url)
                    } else {
                        issue = PetFileError.format.localizedDescription
                    }
                }
            }
            return true
        }
        .alert("Name this take", isPresented: $rename) {
            TextField("Take name", text: $proposed)
            Button("Cancel", role: .cancel) {}
            Button("Rename") {
                let title = String(
                    proposed.trimmingCharacters(in: .whitespacesAndNewlines).unicodeScalars.prefix(46))
                edit { state in if let i = state.index { state.actions[i].name = title } }
            }.disabled(proposed.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
        }
        .alert(
            "Couldn’t apply animation",
            isPresented: Binding(get: { issue != nil }, set: { if !$0 { issue = nil } })
        ) {
            Button("OK") { issue = nil }
        } message: {
            Text(issue ?? "")
        }
    }
    private var header: some View {
        HStack(spacing: 8) {
            Text("Animate").font(.round(20, .heavy)).accessibilityAddTraits(.isHeader)
            Text(name).foregroundStyle(look.soft).lineLimit(1).truncationMode(.tail)
            Spacer()
            Button {
                history(undo: true)
            } label: {
                Image(systemName: "arrow.uturn.backward")
            }
            .press(.disc(34, size: 14)).keyboardShortcut("z", modifiers: .command)
            .disabled(before.isEmpty).accessibilityLabel("Undo pose edit")
            Button {
                history(undo: false)
            } label: {
                Image(systemName: "arrow.uturn.forward")
            }
            .press(.disc(34, size: 14)).keyboardShortcut("z", modifiers: [.command, .shift])
            .disabled(after.isEmpty).accessibilityLabel("Redo pose edit")
            Button {
                choose()
            } label: {
                Label(reading ? "Reading…" : "Import clips", systemImage: "square.and.arrow.down")
                    .lineLimit(1)
            }.press(Press(kind: .pale, height: 36, side: 13, size: 14)).disabled(reading)
                .help("You can also drop a .glb or .shadowpet anywhere in this editor.")
            Button("Cancel") { close(nil) }.press(.pale(36)).keyboardShortcut(.cancelAction)
            Button("Apply") { close(book) }.press(.strong(36)).keyboardShortcut(.defaultAction)
                .disabled(reading).help("Return to Customize to save this pet")
        }.padding(.leading, 98).padding(.trailing, 22)
    }

    private var stage: some View {
        VStack(spacing: 8) {
            HStack(spacing: 8) {
                actionPicker
                Spacer(minLength: 0)
                Button {
                    compare.toggle()
                } label: {
                    Label(compare ? "Original" : "Compare", systemImage: "rectangle.split.2x1")
                }.press(Press(kind: .pale, height: 31, side: 11, size: 13, on: compare))
                    .help("Toggle the family animation without your edits")
                    .disabled(book.current == nil)
            }
            GeometryReader { space in
                let side = min(space.size.width, space.size.height)
                ZStack {
                    PetRoom(space: .fitting, look: look, scene: scene,
                            center: CGPoint(x: space.size.width / 2, y: space.size.height / 2 + side * 0.35),
                            scale: side / 468)
                        .equatable().clipShape(RoundedRectangle(cornerRadius: 25, style: .continuous))
                    if still != nil {
                        StudioPreview.still(current, clip: book.slot, yaw: yaw, side: side, phase: book.phase)
                    } else {
                        StudioPreview(
                            model: current, clip: book.slot, yaw: yaw, speed: speed, play: isPlaying,
                            sample: book.phase, progress: { clock.phase = $0 }
                        ).frame(width: side, height: side)
                    }
                }
                .frame(width: space.size.width, height: space.size.height)
                .contentShape(Rectangle())
                .gesture(
                    DragGesture().onChanged { drag in
                        if origin == nil { origin = yaw }
                        yaw = (origin ?? yaw) + drag.translation.width * 0.018
                    }.onEnded { _ in origin = nil }
                )
                .accessibilityElement().accessibilityLabel("Rotate the pet")
                .accessibilityAdjustableAction { step in yaw += step == .increment ? 0.45 : -0.45 }
                .help("Drag to turn \(name)")
            }
            HStack(spacing: 8) {
                Button {
                    if isPlaying {
                        seek(clock.phase)
                    } else {
                        if book.phase >= 0.9999 { seek(0) }
                        clock.phase = book.phase
                        playing = true
                    }
                } label: {
                    Image(systemName: isPlaying ? "pause.fill" : "play.fill")
                }
                .press(.disc(35, size: 14)).accessibilityLabel(isPlaying ? "Pause" : "Play")
                .keyboardShortcut(.space, modifiers: [])
                PoseRuler(clock: clock, book: book, playing: isPlaying, seek: seek)
                Menu {
                    ForEach([0.25, 0.5, 1, 1.5, 2], id: \.self) { value in
                        Button(value.formatted() + "×") { speed = value }
                    }
                } label: {
                    Text(speed.formatted() + "×").font(.round(13, .bold))
                }
                .menuStyle(.borderlessButton).fixedSize().accessibilityLabel("Preview speed")
            }
            HStack(spacing: 7) {
                Button {
                    seek(book.frames.last(where: { $0.at < book.phase - 0.0001 })?.at ?? 0)
                } label: {
                    Image(systemName: "backward.end.fill")
                }
                .press(.disc(32, size: 12)).accessibilityLabel("Previous pose")
                Button {
                    seek(book.frames.first(where: { $0.at > book.phase + 0.0001 })?.at ?? 1)
                } label: {
                    Image(systemName: "forward.end.fill")
                }
                .press(.disc(32, size: 12)).accessibilityLabel("Next pose")
                Spacer(minLength: 1)
                Button {
                    edit { $0.add() }
                } label: {
                    Label("Add pose", systemImage: "plus.diamond")
                }
                .press(Press(height: 34, side: 11, size: 13)).disabled(book.frames.count >= 181)
                Button {
                    edit { $0.removeKey() }
                } label: {
                    Image(systemName: "minus.diamond")
                }
                .press(.disc(32, size: 14)).accessibilityLabel("Remove pose")
                .disabled(book.selected == nil || book.phase == first || book.phase >= 1)
            }
            Text(
                book.current == nil
                    ? "Move a slider to add your first pose."
                    : "Drag the timeline or select a diamond to edit a pose."
            )
            .font(.round(12, .medium)).foregroundStyle(look.soft).lineLimit(1).minimumScaleFactor(0.8)
        }.padding(.vertical, 9)
    }

    private var actionPicker: some View {
        Menu {
            let used = Set(Clip.shelf.flatMap(\.1))
            let groups = Clip.shelf + [("Other movements", Clip.allCases.filter { !used.contains($0) })]
            ForEach(groups.indices, id: \.self) { i in
                Menu(groups[i].0) {
                    ForEach(groups[i].1) { clip in
                        Button {
                            book.slot = clip
                            compare = false
                            seek(0.42)
                        } label: {
                            let title = model.label(clip)
                            if book.actions.contains(where: { $0.clip == clip }) {
                                Label(title, systemImage: "diamond.fill")
                            } else {
                                Text(title)
                            }
                        }
                    }
                }
            }
        } label: {
            Text(model.label(book.slot)).font(.round(16, .heavy)).lineLimit(1)
        }.menuStyle(.borderlessButton).padding(.horizontal, 12)
            .frame(height: 34).background(look.pale, in: Capsule())
            .accessibilityLabel("Action to animate").accessibilityValue(model.label(book.slot))
    }
    private var takes: some View {
        HStack(spacing: 9) {
            Menu {
                Button("Rename take…") {
                    proposed = book.current?.name ?? ""
                    rename = true
                }.disabled(book.index == nil)
                Button("Use family animation") { edit { $0.use(nil) } }
                    .disabled(book.index == nil)
                if !book.free.isEmpty {
                    Section("Saved takes") {
                        ForEach(book.free, id: \.self) { i in
                            Button(book.actions[i].name) { edit { $0.use(i) } }
                        }
                    }
                    Menu("Delete a saved take") {
                        ForEach(book.free, id: \.self) { i in
                            Button(book.actions[i].name, role: .destructive) {
                                edit { state in
                                    if state.actions.indices.contains(i) { state.actions.remove(at: i) }
                                }
                            }
                        }
                    }
                }
                if let idx = book.index {
                    Divider()
                    Button("Delete this take", role: .destructive) { edit { $0.actions.remove(at: idx) } }
                }
            } label: {
                Text(book.current?.name ?? "Family animation").font(.round(13, .bold)).lineLimit(1)
            }.menuStyle(.borderlessButton).padding(.horizontal, 10)
                .frame(maxWidth: .infinity).frame(height: 32).background(card.pale, in: Capsule())
                .accessibilityLabel("Saved takes").accessibilityValue(
                    book.current?.name ?? "Family animation")
            Menu {
                ForEach(PoseBook.Example.allCases, id: \.self) { sample in
                    Button(sample.rawValue) { edit { $0.example(sample) } }
                }
            } label: {
                Text("Try a move").font(.round(13, .bold))
            }.menuStyle(.borderlessButton).fixedSize().padding(.horizontal, 12)
                .frame(height: 32).background(card.full, in: Capsule())
        }
    }
    private var controls: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("Pose editor").font(.round(19, .heavy))
                Spacer()
                Text("\(active) custom • \(book.free.count) spare").font(.round(12, .bold)).foregroundStyle(
                    card.soft)
            }
            takes
            if imported > 0 {
                HStack {
                    Text("Imported \(imported). Choose spare clips from Saved takes.").font(.round(12))
                    Spacer()
                    Button {
                        imported = 0
                    } label: {
                        Image(systemName: "xmark")
                    }.buttonStyle(.plain)
                        .accessibilityLabel("Dismiss import notice")
                }
            }
            PetSegments(
                title: "Pose controls", items: Zone.allCases, selection: $zone, label: { $0.rawValue },
                height: 28)
            GeometryReader { space in
                let lanes = zone.lanes
                let height = max(21, min(42, (space.size.height - 1) / Double(max(4, lanes.count)) - 2))
                let rows = VStack(spacing: 2) {
                    ForEach(lanes, id: \.self) { lane in control(lane).frame(height: height) }
                }
                if CGFloat(lanes.count) * (height + 2) > space.size.height + 0.5 {
                    ScrollView { rows.padding(.trailing, 5) }
                } else {
                    rows
                }
            }
            timing
            Divider().overlay(card.groove)
            HStack(spacing: 9) {
                Text("Strength").font(.round(13, .bold))
                Slider(
                    value: Binding(
                        get: { book.current?.strength ?? 1 },
                        set: { value in
                            edit { state in if let i = state.index { state.actions[i].strength = value } }
                        }), in: 0...1, onEditingChanged: adjust
                ).accessibilityLabel("Animation strength")
                    .controlSize(.small).tint(card.strong).disabled(book.current == nil)
                Text("\(Int(((book.current?.strength ?? 1)*100).rounded()))%").monospacedDigit().font(
                    .round(13, .bold)
                )
                .frame(width: 42, alignment: .trailing)
            }
            Text("Unedited actions use \(model.movement.rawValue) movement.")
                .font(.round(12, .medium)).foregroundStyle(card.soft)
        }.padding(.horizontal, 19).padding(.vertical, 16)
    }
    private func control(_ lane: PoseLane) -> some View {
        let x = book.values[lane]
        let range: ClosedRange<Double> = lane == .hop ? 0...1 : -1...1
        return HStack(spacing: 8) {
            Text(lane.label).frame(width: 86, alignment: .leading).lineLimit(1).minimumScaleFactor(0.78)
            Slider(
                value: Binding(
                    get: { x },
                    set: { v in
                        edit { state in
                            state.edit { $0[lane] = abs(v) < 0.035 ? 0 : (v * 100).rounded() / 100 }
                        }
                    }), in: range, onEditingChanged: adjust
            )
            .accessibilityLabel(lane.label).tint(card.strong).controlSize(.small)
            Button {
                edit { state in state.edit { $0[lane] = 0 } }
            } label: {
                Text(x == 0 ? "–" : String(format: "%+.0f", x * 100)).monospacedDigit().font(
                    .round(12, .bold)
                )
                .foregroundStyle(x == 0 ? card.soft : card.strong)
                .frame(width: 42, height: 24).background(Capsule().fill(card.pale))
            }.buttonStyle(.plain).disabled(x == 0).accessibilityLabel("Reset " + lane.label)
                .help("Restore the family pose for this control")
        }
    }
    private var timing: some View {
        VStack(spacing: 7) {
            if let i = book.selected, i > 0, i < book.frames.count - 1,
                book.frames[i + 1].at - book.frames[i - 1].at > 0.0004
            {
                let bounds = (book.frames[i - 1].at + 0.00016)...(book.frames[i + 1].at - 0.00016)
                HStack {
                    Text("Pose time").font(.round(13, .bold))
                    Slider(
                        value: Binding(
                            get: { book.phase },
                            set: { t in
                                edit { state in
                                    guard let a = state.index, state.actions[a].frames.indices.contains(i)
                                    else { return }
                                    state.actions[a].frames[i].at = t
                                    state.phase = t
                                }
                            }), in: bounds, onEditingChanged: adjust
                    ).controlSize(.small).tint(card.strong)
                        .accessibilityLabel("Move pose")
                    Text("\(Int((book.phase*100).rounded()))%").monospacedDigit().font(.round(12, .bold))
                }
            }
            HStack(spacing: 8) {
                Text("Easing").font(.round(13, .bold))
                PetSegments(
                    title: "Interpolation to next pose", items: PoseCurve.allCases,
                    selection: Binding(
                        get: { book.values.curve ?? .smooth },
                        set: { curve in edit { state in state.edit { $0.curve = curve } } }
                    ), label: { $0.rawValue.capitalized }, height: 25
                ).disabled(book.phase == 1)
            }
        }
    }
}
