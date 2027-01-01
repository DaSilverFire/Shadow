import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// The only state shared with Pets is the selected subject. Nothing here
/// changes the pet's outfit, selected action or position on the desktop.
@MainActor struct PhotoStudio: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var album: CatAlbum
    let compact: Bool
    let running: Bool
    let close: () -> Void

    @State private var draftID = UUID()
    @State private var shot: PhotoShot
    @State private var playing = false
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var lens = PhotoLens()
    @State private var image: CGImage?
    @State private var status: String?
    @State private var issue: String?
    @State private var dragStart: (x: Double, yaw: Double)?
    @State private var tab = Tab.scene
    @Environment(\.look) private var look
    @FocusState private var editing: Bool

    private enum Tab: String, CaseIterable {
        case scene = "Scene"
        case pose = "Pose"
        case caption = "Caption"
    }

    init(prefs: Preferences, album: CatAlbum, compact: Bool, running: Bool = true, close: @escaping () -> Void) {
        self.prefs = prefs
        self.album = album
        self.compact = compact
        self.running = running
        self.close = close
        _shot = State(initialValue: PhotoShot(caption: prefs.displayName))
    }

    var body: some View {
        GeometryReader { geo in
            let short = geo.size.height < 510
            VStack(spacing: 0) {
                header.frame(height: compact ? 52 : 60)
                if compact {
                    compactStudio(height: geo.size.height)
                } else {
                    let width = min(410, max(335, geo.size.width * 0.42))
                    HStack(spacing: 20) {
                        preview
                        VStack(spacing: short ? 8 : 12) {
                            scenes
                            pose
                            caption
                        }
                        .padding(.horizontal, short ? 16 : 20)
                        .padding(.vertical, short ? 10 : 15)
                        .environment(\.look, look.onCard)
                        .background(look.card, in: RoundedRectangle(cornerRadius: 26, style: .continuous))
                        .frame(width: width)
                    }
                    .padding(.horizontal, 22).padding(.bottom, 6)
                }
                exportRow.frame(height: compact ? 62 : 68)
            }
            .foregroundStyle(look.ink)
            .frame(width: geo.size.width, height: geo.size.height)
            .background(look.page)
        }
        .onAppear { prefs.studio.beginPhoto(draftID) }
        .onDisappear { playing = false; prefs.studio.endPhoto(draftID) }
        .task(id: playing && running && !reduced && shot.scene == .newYear) {
            guard playing && running && !reduced && shot.scene == .newYear else { return }
            let start = ProcessInfo.processInfo.systemUptime - shot.newYear.time
            while !Task.isCancelled && playing && running && !reduced && shot.scene == .newYear {
                let elapsed = ProcessInfo.processInfo.systemUptime - start
                shot.newYear.seek(elapsed)
                if elapsed >= NewYearCard.duration { playing = false; return }
                do { try await Task.sleep(for: .milliseconds(33)) } catch { return }
            }
        }
        .onChange(of: running) { _, active in if !active { playing = false } }
        .onChange(of: reduced) { _, reduce in if reduce { playing = false } }
        .onChange(of: shot, initial: true) { _, _ in render() }
        .onChange(of: ObjectIdentifier(album.model)) { _, _ in render() }
        .onChange(of: prefs.cat) { _, _ in reset() }
        .onChange(of: shot.scene) { _, scene in
            playing = false
            if scene.transparent { editing = false }
        }
        .onExitCommand { if editing { editing = false } else { close() } }
        .task(id: status) {
            guard status != nil else { return }
            do { try await Task.sleep(for: .seconds(2)) } catch { return }
            status = nil
        }
        .alert(
            "Photo could not be exported",
            isPresented: Binding(
                get: { issue != nil }, set: { if !$0 { issue = nil } }
            )
        ) {
            Button("OK") {}
        } message: {
            Text(issue ?? "")
        }
    }

    private var header: some View {
        HStack(spacing: 12) {
            Button(action: close) {
                Image(systemName: compact ? "xmark" : "chevron.left")
            }
            .press(.disc(34, size: 14)).accessibilityLabel("Close Photo studio")
            Text("Photo studio").font(.round(compact ? 19 : 22, .heavy))
            Spacer(minLength: 4)
            if shot.scene == .newYear { fireworksButton }
            Button("Reset", action: reset).press(.pill(side: 14))
        }
        .padding(.leading, compact ? 15 : 94).padding(.trailing, compact ? 15 : 22)
    }

    private var fireworksButton: some View {
        let action = reduced ? "Next sky" : playing ? "Pause" : shot.newYear.time > 0 ? "Resume" : "Play"
        let icon = reduced ? "sparkles" : playing ? "pause.fill" : "play.fill"
        let title = reduced ? action : action + " fireworks"
        return Button {
            if reduced {
                shot.newYear.seek(shot.newYear.time + 1.5)
            } else {
                playing.toggle()
            }
        } label: {
            Label(compact ? action : title, systemImage: icon).lineLimit(1).minimumScaleFactor(0.78)
        }
        .press(Press(kind: .strong, height: 32, side: compact ? 9 : 14, size: compact ? 13 : 14))
        .disabled(!running)
        .accessibilityLabel(title)
        .help(reduced ? "Choose a different still of the fireworks" : "Pause to save the sky at this moment")
    }

    @ViewBuilder private func compactStudio(height: Double) -> some View {
        let tabs: [Tab] = shot.scene.transparent ? [.scene, .pose] : Tab.allCases
        let contents = VStack(spacing: 10) {
            preview.frame(height: max(128, height - 338))
            Choice(name: "Photo controls", items: tabs, chosen: $tab, gap: 3, words: { $0.rawValue }) {
                item, selected, lit, focus in
                Text(item.rawValue).font(.round(14, .bold))
                    .frame(maxWidth: .infinity).frame(height: 30)
                    .foregroundStyle(selected ? look.onStrong : look.ink)
                    .background(selected ? look.strong : lit ? look.paleLit : Color.clear, in: Capsule())
                    .overlay(FocusRing(on: focus, gap: 0))
            }
            .padding(3).background(look.pale, in: Capsule())
            Group {
                switch tab {
                case .scene: scenes
                case .pose: pose
                case .caption: caption
                }
            }
            .frame(height: 158)
        }
        .padding(.horizontal, 16)
        if height < 456 {
            ScrollView { contents }
        } else {
            contents.frame(maxHeight: .infinity)
        }
    }

    private var preview: some View {
        GeometryReader { geometry in
            let width = min(geometry.size.width, geometry.size.height * shot.aspect)
            let height = width / shot.aspect
            VStack(spacing: 0) {
                if let image {
                    Image(decorative: image, scale: 1)
                        .resizable().interpolation(.high)
                        .frame(width: width, height: height)
                        .background { if shot.scene.transparent { PhotoCheckers() } }
                        .clipShape(RoundedRectangle(cornerRadius: 6))
                        .shadow(color: .black.opacity(0.18), radius: 7, y: 4)
                        .overlay {
                            LocalDragSurface { point, size, down in
                                if dragStart == nil && down { dragStart = (point.x, shot.degrees) }
                                if let dragStart {
                                    let angle =
                                        dragStart.yaw + (point.x - dragStart.x) * 300 / max(1, size.width)
                                    let wrapped = (angle + 180).truncatingRemainder(dividingBy: 360)
                                    shot.degrees = (wrapped < 0 ? wrapped + 180 : wrapped - 180).rounded()
                                }
                                if !down { dragStart = nil }
                            }
                        }
                        .help("Drag left or right to turn your pet")
                        .accessibilityElement()
                        .accessibilityLabel(
                            "\(prefs.displayName), \(shot.pose.title(for: album.model)), \(shot.scene.rawValue)"
                        )
                        .accessibilityHint("Drag to turn, or use the Angle slider")
                        .accessibilityValue("\(Int(shot.degrees)) degrees")
                        .accessibilityAdjustableAction { way in
                            shot.degrees = min(180, max(-180, shot.degrees + (way == .increment ? 5 : -5)))
                        }
                } else {
                    ContentUnavailableView {
                        Label("Preview unavailable", systemImage: "photo")
                    } actions: {
                        Button("Try again", action: render)
                    }
                }
            }
            .frame(width: geometry.size.width, height: geometry.size.height)
        }
    }

    private var framing: some View {
        Choice(name: "Photo framing", items: [false, true], chosen: $shot.portrait,
               gap: 2, words: { $0 ? "Portrait" : "Full body" }) { close, selected, lit, focus in
            Text(close ? "Portrait" : "Full body").font(.round(14, .bold))
                .frame(maxWidth: .infinity).frame(height: 28)
                .foregroundStyle(selected ? look.onStrong : look.ink)
                .background(selected ? look.strong : lit ? look.paleLit : Color.clear, in: Capsule())
                .overlay(FocusRing(on: focus, gap: 0))
        }
        .padding(3).background(look.pale, in: Capsule())
    }

    private var scenes: some View {
        VStack(alignment: .leading, spacing: 7) {
            if !compact { Text("Backdrop").font(.round(15, .bold)) }
            Choice(
                name: "Backdrop", items: PhotoScene.allCases, chosen: $shot.scene, gap: 6,
                words: { $0.rawValue }
            ) {
                scene, selected, lit, focus in
                VStack(spacing: 5) {
                    ZStack {
                        if scene.transparent {
                            PhotoCheckers()
                            Image(systemName: "pawprint.fill").font(.system(size: 22)).foregroundStyle(
                                .white
                            )
                            .shadow(color: .black.opacity(0.25), radius: 2, y: 1)
                        } else {
                            Canvas { c, size in
                                c.withCGContext {
                                    PhotoArt.background(
                                        scene, $0, bounds: CGRect(origin: .zero, size: size))
                                }
                            }
                        }
                    }
                    .frame(maxWidth: .infinity).frame(height: compact ? 46 : 42)
                    .clipShape(RoundedRectangle(cornerRadius: 10))
                    .overlay {
                        RoundedRectangle(cornerRadius: 10)
                            .strokeBorder(
                                look.strong.opacity(selected ? 1 : lit ? 0.7 : 0.16),
                                lineWidth: selected ? 2.5 : 1)
                    }
                    .overlay(alignment: .topTrailing) {
                        if selected {
                            Image(systemName: "checkmark").font(.system(size: 10, weight: .heavy))
                                .foregroundStyle(look.onStrong).frame(width: 18, height: 18)
                                .background(look.strong, in: Circle()).padding(3)
                        }
                    }
                    .overlay(FocusRing(on: focus, corner: 10, gap: 0))
                    Text(scene.rawValue).font(.round(12, selected ? .bold : .medium))
                        .lineLimit(1).minimumScaleFactor(0.8)
                        .foregroundStyle(selected ? look.ink : look.soft)
                }.frame(maxWidth: .infinity)
            }
            if shot.scene.transparent {
                Label("Transparent PNG", systemImage: "square.dashed")
                    .font(.round(14, .bold)).foregroundStyle(look.soft)
                    .frame(maxWidth: .infinity, minHeight: 34)
            } else {
                framing
            }
            if compact { sizeSlider }
        }
    }

    private var pose: some View {
        VStack(spacing: 8) {
            HStack(spacing: 7) {
                Button {
                    shot.step(-1)
                } label: {
                    Image(systemName: "chevron.left")
                }
                .press(.disc(34, size: 14)).accessibilityLabel("Previous pose")
                Menu {
                    options(PhotoPose.favorites)
                    Menu("Tricks") { options(PhotoPose.tricks) }
                    ForEach(Clip.shelf.indices, id: \.self) { index in
                        let clips = Clip.shelf[index].1.map(PhotoPose.clip).filter {
                            !PhotoPose.favorites.contains($0)
                        }
                        if !clips.isEmpty { Menu(Clip.shelf[index].0) { options(clips) } }
                    }
                } label: {
                    Text(shot.pose.title(for: album.model)).font(.round(15, .bold))
                        .lineLimit(1).minimumScaleFactor(0.72)
                }
                .menuStyle(.borderlessButton).fixedSize(horizontal: false, vertical: true)
                .padding(.horizontal, 12).frame(maxWidth: .infinity).frame(height: 34)
                .background(look.pale, in: Capsule())
                .accessibilityLabel("Choose pose").accessibilityValue(shot.pose.title(for: album.model))
                Button {
                    shot.step(1)
                } label: {
                    Image(systemName: "chevron.right")
                }
                .press(.disc(34, size: 14)).accessibilityLabel("Next pose")
            }
            slider(
                "Moment", value: $shot.phase, bounds: 0...0.998, step: 0.002, stride: 10,
                label: "\(Int((shot.phase * 100).rounded()))%")
            slider(
                "Angle", value: $shot.degrees, bounds: -180...180, step: 1, stride: 5,
                label: "\(Int(shot.degrees))°")
            sizeSlider
        }
    }

    private var sizeSlider: some View {
        slider(
            "Size", value: $shot.size, bounds: 0.55...1, step: 0.01, stride: 2,
            label: "\(Int((shot.size * 100).rounded()))%")
    }
    private func options(_ poses: [PhotoPose]) -> some View {
        ForEach(poses, id: \.self) { pose in
            Button {
                shot.choose(pose)
            } label: {
                if pose == shot.pose {
                    Label(pose.title(for: album.model), systemImage: "checkmark")
                } else {
                    Text(pose.title(for: album.model))
                }
            }
        }
    }
    private func slider(
        _ name: String, value: Binding<Double>, bounds: ClosedRange<Double>, step: Double,
        stride: Double, label: String
    ) -> some View {
        HStack(spacing: 8) {
            Text(name).font(.round(14)).frame(width: 63, alignment: .leading)
            Slide(name: name, said: label, value: value, range: bounds, step: step, stride: stride)
            Text(label).font(.round(13, .bold)).monospacedDigit()
                .frame(width: 46, alignment: .trailing).foregroundStyle(look.soft)
        }
    }

    private var caption: some View {
        VStack(alignment: .leading, spacing: 7) {
            if shot.scene.transparent {
                Text("The white border is part of the sticker.").font(.round(14, .medium))
                    .foregroundStyle(look.soft).frame(maxWidth: .infinity, minHeight: 60)
            } else {
                Text("Caption").font(.round(15, .bold))
                HStack(spacing: 4) {
                    TextField(
                        "Add a caption",
                        text: Binding(get: { shot.caption }, set: { shot.caption = PhotoShot.caption($0) })
                    )
                    .font(.round(15)).textFieldStyle(.plain).focused($editing)
                    .onSubmit { editing = false }
                    if !shot.caption.isEmpty {
                        Button {
                            shot.caption = ""
                        } label: {
                            Image(systemName: "xmark.circle.fill")
                        }
                        .buttonStyle(.plain).foregroundStyle(look.soft).accessibilityLabel("Remove caption")
                    }
                }
                .padding(.horizontal, 12).frame(height: 36)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 12))
                .overlay(FocusRing(on: editing, corner: 12, gap: 0))
            }
        }
    }

    private var exportRow: some View {
        HStack(spacing: 10) {
            if let status {
                Label(status, systemImage: "checkmark.circle.fill").font(.round(14)).lineLimit(1)
            } else if !compact {
                Label("Drag to turn", systemImage: "arrow.left.and.right").font(.round(14))
                    .foregroundStyle(look.soft)
            }
            if !compact || status != nil { Spacer(minLength: 4) }
            Button(action: copy) { Label("Copy", systemImage: "doc.on.doc") }
                .press(Press(height: 40, side: 14, size: 15, wide: compact && status == nil))
                .help("Copy the full-size PNG")
            Button(action: save) { Label("Save PNG", systemImage: "square.and.arrow.down") }
                .press(Press(kind: .strong, height: 40, side: 15, size: 15, wide: compact && status == nil))
                .keyboardShortcut("s", modifiers: .command)
        }
        .padding(.horizontal, compact ? 16 : 22)
        .disabled(image == nil)
    }

    private func render() {
        status = nil
        image = lens.image(album.model, shot: shot)
    }
    private func reset() {
        playing = false
        editing = false
        tab = .scene
        shot = PhotoShot(caption: prefs.displayName)
        dragStart = nil
        render()
    }
    private func copy() {
        playing = false
        guard let data = lens.png(album.model, shot: shot) else {
            issue = "The image could not be rendered. Try a different pose."
            return
        }
        guard PhotoLens.copy(data, to: .general) else {
            issue = "Copy failed. Try saving the image instead."
            return
        }
        status = "Copied"
    }
    private func save() {
        playing = false
        let draft = shot
        let subject = album.model
        let panel = NSSavePanel()
        panel.title = draft.scene.transparent ? "Save sticker" : "Save postcard"
        panel.allowedContentTypes = [.png]
        panel.canCreateDirectories = true
        panel.nameFieldStringValue = draft.filename(for: prefs.displayName)
        PetExchange.present(panel) { url in
            guard let data = lens.png(subject, shot: draft) else {
                issue = "The image could not be rendered. Try a different pose."
                return
            }
            do {
                try data.write(to: url, options: .atomic)
                status = "Saved"
            } catch { issue = error.localizedDescription }
        }
    }
}

private struct PhotoCheckers: View {
    var body: some View {
        Canvas { c, size in
            let side = max(7, size.width / 18)
            for row in 0...Int(size.height / side) {
                for col in 0...Int(size.width / side) {
                    let tile = CGRect(
                        x: Double(col) * side, y: Double(row) * side, width: side, height: side)
                    c.fill(
                        Path(tile),
                        with: .color(
                            (row + col).isMultiple(of: 2)
                                ? Color(white: 0.74) : Color(white: 0.61)))
                }
            }
        }
        .accessibilityHidden(true)
    }
}
