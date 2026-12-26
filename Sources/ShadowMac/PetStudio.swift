import AppKit
import ShadowCore
import SwiftUI

/// A single Tab stop. Arrow keys move between the labelled choices.
struct PetSegments<Value: Hashable>: View {
    let title: String
    let items: [Value]
    @Binding var selection: Value
    let label: (Value) -> String
    var icon: (Value) -> String? = { _ in nil }
    var height = 32.0
    @Environment(\.look) private var look

    var body: some View {
        Choice(name: title, items: items, chosen: $selection, gap: 2, words: label) {
            value, chosen, lit, focused in
            HStack(spacing: 6) {
                if let symbol = icon(value) { Image(systemName: symbol).font(.system(size: 13, weight: .bold)) }
                Text(label(value)).font(.round(14, .bold)).lineLimit(1).minimumScaleFactor(0.75)
            }
            .padding(.horizontal, items.count >= 5 ? 3:6).frame(maxWidth: .infinity).frame(height: height)
            .foregroundStyle(chosen ? look.onStrong : look.ink)
            .background(Capsule().fill(chosen ? look.strong : lit ? look.paleLit : .clear))
            .overlay(FocusRing(on: focused, gap: 1))
        }
        .padding(4).background(Capsule().fill(look.pale))
    }
}

/// One draft, one pet. Neither the desktop nor the stored profile changes before Done.
struct PetStudio: View {
    private enum Page: String, CaseIterable {
        case features = "Features", colors = "Colors", details = "Details", outfit = "Outfit", motion = "Personality"
    }
    enum Rack: String, CaseIterable {
        case christmas = "Christmas", neck = "Neck", hats = "Hats", clothes = "Clothes", glasses = "Glasses", back = "Back"

        var yaw: Double {
            switch self {
            case .christmas: return -0.56
            case .neck, .hats: return -0.38
            case .clothes: return -0.82
            case .glasses: return -0.10
            case .back: return -2.10
            }
        }
    }
    @ObservedObject var prefs: Preferences
    @State private var model: CatModel
    let running: Bool
    @State private var draft: PetProfile
    @State private var dressed: CatModel
    @State private var page = Page.colors
    @State private var turning = -0.42
    @State private var atDrag: Double?
    @State private var paused = false
    @State private var paws = false
    @State private var rack: Rack = Calendar.current.component(.month, from: Date()) == 12 ? .christmas : .neck
    @State private var beforeSet: PetFinish?
    @State private var reaction: Int32 = 0
    @State private var confirmingRemoval = false
    private let creating: Bool
    private let customID: String?
    private static let templates = CatModel.files()
    private var templates: [URL] {
        Self.templates.filter { CatModel.isDog(named:CatModel.name($0)) == model.isDog }
    }
    private static let faces = Dictionary(uniqueKeysWithValues: templates.map { ($0, CatModel.face($0)) })
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @Environment(\.stillCat) private var still

    init(prefs: Preferences, model: CatModel, running: Bool) {
        self.prefs = prefs
        creating = prefs.creating
        customID = !prefs.creating && prefs.profile.template != nil ? prefs.cat : nil
        _model = State(initialValue: model)
        self.running = running
        let current = prefs.creating ? PetProfile(nickname: prefs.newName()) : prefs.profile
        _page = State(initialValue: prefs.creating ? .features : .colors)
        _draft = State(initialValue: current)
        _dressed = State(initialValue: model.wearing(current.finish))
    }
    private var name: String {
        let n = draft.clean(for: "").nickname
        return n.isEmpty ? model.name : n
    }
    private var color: SIMD3<Double> { draft.theme(Look.eye(of: model.url)) }
    private var theme: Look { Look(eye: color, dark: look.dark) }
    private var clip: Clip {
        if page == .outfit { return rack == .christmas || rack == .clothes || rack == .back ? .idle : .sit }
        if page == .motion { return .walk }
        return paws ? (model.isDog ? .both : .duck) : .idle
    }
    private func save() {
        prefs.save(draft, on: model)
        prefs.customizing = false
    }
    private func reset() {
        beforeSet = nil
        draft = PetProfile(nickname: creating ? prefs.newName() : customID.map(prefs.name(for:)) ?? "")
        turning = -0.42
        paws = false
    }
    private func useTemplate(_ url: URL) {
        guard model.url != url, let next = CatModel(url:url), next.isDog == model.isDog else { return }
        model = next
        dressed = next.wearing(draft.finish)
        turning = -0.47
    }

    var body: some View {
        GeometryReader { g in
            let w = min(g.size.width - 48, 1060)
            let h = min(g.size.height - 88, 558)
            let form = min(498, max(392, w * 0.52))
            let side = min(w - form - 22, h - 114)
            ZStack {
                theme.page
                VStack(spacing: 0) {
                    header.frame(height: 60)
                    Spacer(minLength: 0)
                    HStack(spacing: 22) {
                        preview(side).frame(width: w - form - 22)
                        tools(height: h).frame(width: form, height: h)
                            .background(RoundedRectangle(cornerRadius: 28, style: .continuous).fill(theme.card))
                            .environment(\.look, theme.onCard)
                    }
                    Spacer(minLength: 0)
                }
                .frame(width: g.size.width).padding(.bottom, 22)
            }
        }
        .environment(\.look, theme)
        .foregroundStyle(theme.ink)
        .onAppear { paused = reduced }
        .onChange(of: draft.finish) { _, new in dressed = dressed.wearing(new) }
        .onChange(of: page) { _, _ in
            paws = false
            reaction = 0
            turning = page == .motion ? -1.16 : page == .outfit ? rack.yaw : -0.38
        }
        .onChange(of: rack) { _, new in turning = new.yaw }
        .onChange(of: reduced) { _, yes in if yes { paused = true } }
        .alert("Remove \(prefs.displayName) from Pets?", isPresented: $confirmingRemoval) {
            Button("Cancel", role: .cancel) {}
            Button(model.isDog ? "Remove dog":"Remove cat", role: .destructive) {
                if let id = customID { prefs.removePet(id) }
            }
        } message: { Text("The original pet and your other designs will stay in Pets.") }
    }

    private var header: some View {
        HStack(spacing: 8) {
            Text(creating ? prefs.makeTitle : "Customize").font(.round(19, .heavy)).accessibilityAddTraits(.isHeader)
            Spacer()
            if customID != nil {
                Button { confirmingRemoval = true } label: { Image(systemName: "trash") }
                    .press(.disc(36, size: 14)).accessibilityLabel(model.isDog ? "Remove dog":"Remove cat")
                    .help("Remove this custom pet")
            }
            Button("Reset", action: reset).press(Press(kind: .bare, height: 38, side: 14, size: 15))
                .help("Restore the original name, appearance and shared motion")
            Button("Cancel") { prefs.customizing = false }
                .press(.pale(38)).keyboardShortcut(.cancelAction)
            Button(creating ? "Create" : "Done", action: save).press(.strong(38)).keyboardShortcut(.defaultAction)
        }.padding(.leading, 98).padding(.trailing, 24)
    }

    private func preview(_ side: Double) -> some View {
        let speed = draft.motion?.speed ?? prefs.speed
        return VStack(spacing: 10) {
            Text.tight(name, by: 0.85).font(.round(31, .heavy)).lineLimit(1).minimumScaleFactor(0.55)
                .foregroundStyle(theme.dark ? theme.strong : theme.ink)
            ZStack {
                Circle().fill(theme.moon)
                if still != nil {
                    StudioPreview.still(dressed, clip: clip, yaw: turning, side: side)
                } else {
                    StudioPreview(model: dressed, clip: clip, yaw: turning, speed: speed,
                                  play: !paused && running && !paws, reaction:reaction)
                }
            }
            .frame(width: side, height: side).contentShape(Circle())
            .gesture(DragGesture(minimumDistance: 1)
                .onChanged { drag in
                    if atDrag == nil { atDrag = turning }
                    turning = (atDrag ?? 0) + 2 * .pi * drag.translation.width / side
                }.onEnded { _ in atDrag = nil })
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("Preview of " + name)
            .accessibilityAdjustableAction { direction in
                turning += direction == .increment ? .pi / 6 : -.pi / 6
            }
            .help("Drag to turn " + name)
            HStack(spacing: 12) {
                Button { turning -= .pi / 6 } label: { Image(systemName: "arrow.counterclockwise") }
                    .press(.disc(40, size: 15)).accessibilityLabel("Turn left").help("Turn left")
                Button {
                    if paws { paws = false } else { paused.toggle() }
                } label: { Image(systemName: paused || paws ? "play.fill" : "pause.fill") }
                .press(.disc(40, size: 14))
                .accessibilityLabel(paused || paws ? "Play preview" : "Pause preview")
                .help(paused || paws ? "Play preview" : "Pause preview")
                Button { turning += .pi / 6 } label: { Image(systemName: "arrow.clockwise") }
                    .press(.disc(40, size: 15)).accessibilityLabel("Turn right").help("Turn right")
            }
        }
    }

    private func tools(height: Double) -> some View {
        VStack(alignment: .leading, spacing: 15) {
            HStack(spacing: 12) {
                Text("Name").font(.round(15, .bold))
                TextField(model.name, text: $draft.nickname)
                    .font(.round(16, .bold)).textFieldStyle(.plain)
                    .padding(.horizontal, 14).frame(height: 38)
                    .background(Capsule().fill(theme.onCard.pale))
                    .accessibilityLabel("Pet name")
                    .onSubmit(save)
                    .onChange(of: draft.nickname) { _, value in
                        if value.count > PetProfile.nameLimit { draft.nickname = String(value.prefix(PetProfile.nameLimit)) }
                    }
            }
            PetSegments(title: "Customization", items: Page.allCases, selection: $page, label: \.rawValue)
            Group {
                switch page {
                case .features: features
                case .colors: colors
                case .details: details
                case .outfit: outfit
                case .motion: personality
                }
            }.frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        }
        .padding(.horizontal, 22).padding(.vertical, height < 435 ? 19 : 24)
    }

    private var features: some View {
        VStack(spacing: 7) {
            if creating || customID != nil {
                HStack(spacing: 8) {
                    Text("Base").font(.round(14, .bold)).frame(width: 47, alignment: .leading)
                    GeometryReader { g in
                        let diameter = min(34, (g.size.width + 3) / Double(max(1, templates.count)) - 3)
                        let title: (URL) -> String = { "Base · " + CatModel.name($0) }
                        Choice(name: model.isDog ? "Base dog":"Base cat", items: templates,
                               chosen: Binding(get: { model.url }, set: useTemplate),
                               gap: 3, words: title, help: title) { url, chosen, lit, focused in
                            let c = Look.eye(of: url)
                            let image = Self.faces[url] ?? nil
                            ZStack {
                                Circle().fill(Look.tone(c))
                                if let image {
                                    Image(nsImage: image).resizable().scaledToFit().padding(2)
                                }
                                Circle().strokeBorder(chosen ? theme.onCard.strong : lit ? theme.soft : Color.clear,
                                                      lineWidth: chosen ? 2.5 : 1.5)
                            }.frame(width: diameter, height: diameter).clipShape(Circle())
                                .overlay(FocusRing(on: focused, gap: 0.5))
                        }
                        .frame(height: g.size.height)
                    }.frame(height: 34)
                }
            }
            feature("Face", $draft.finish.wardrobe.face)
            feature("Ears", $draft.finish.wardrobe.ears)
            feature("Tail", $draft.finish.wardrobe.tail)
            feature("Marks", $draft.finish.wardrobe.mark)
            if draft.finish.wardrobe.mark != .natural {
                DyeRow(name: "Markings", family: .coat, tint: $draft.finish.wardrobe.markTint,
                       picked: {}, original: 0xffefcf).frame(height: 35)
            }
        }
        .onChange(of: draft.finish.wardrobe.ears) { _, _ in turning = -0.16 }
        .onChange(of: draft.finish.wardrobe.tail) { _, _ in turning = -1.08 }
        .onChange(of: draft.finish.wardrobe.face) { _, _ in turning = -0.14 }
        .onChange(of: draft.finish.wardrobe.mark) { _, _ in turning = -0.5 }
    }

    private func feature<T>(_ title: String, _ selection: Binding<T>) -> some View
    where T: CaseIterable & RawRepresentable & Hashable, T.RawValue == String {
        HStack(spacing: 8) {
            Text(title).font(.round(14, .bold)).frame(width: 47, alignment: .leading)
            PetSegments(title: title, items: Array(T.allCases), selection: selection, label: \.rawValue, height: 29)
        }
    }

    private var details: some View {
        VStack(alignment:.leading,spacing:7) {
            HStack(spacing:7) {
                Text("Eyes").font(.round(14,.bold)).frame(width:42,alignment:.leading)
                PetSegments(title:"Eye highlights",items:PetFinish.Glint.allCases,
                            selection:$draft.finish.glint,label:\.rawValue,height:27)
            }
            DyeRow(name:"Glint",family:.pointer,tint:$draft.finish.glintColor,picked:{
                if draft.finish.glint == .natural { draft.finish.glint = .sparkle }
                turning = -0.05
                reaction = 0
            },original:0xfff8de).frame(height:32)
            HStack(spacing:7) {
                Text("Tail").font(.round(14,.bold)).frame(width:42,alignment:.leading)
                PetSegments(title:"Tail paint",items:PetFinish.TailInk.allCases,
                            selection:$draft.finish.tip,label:\.rawValue,height:27)
            }
            DyeRow(name:"Tip",family:.coat,tint:$draft.finish.tipColor,picked:{
                if draft.finish.tip == .natural { draft.finish.tip = .tip }
                turning = -1.12
                reaction = 0
            },original:0xfff2d2).frame(height:32)
            Text("Double-click in Pets").font(.round(14,.bold)).padding(.top,4)
            PetSegments(title:"Double-click reaction",items:Greeting.allCases.filter { $0 != .run },
                        selection:$draft.welcome,label:{ $0.label(dog:model.isDog) },height:27)
            Text("Tap a front paw for a high five or the tail to play.")
                .font(.round(13,.medium)).lineLimit(1).minimumScaleFactor(0.85)
        }
        .onChange(of:draft.finish.glint) { _,_ in turning = -0.05; reaction = 0 }
        .onChange(of:draft.finish.tip) { _,_ in turning = -1.12; reaction = 0 }
        .onChange(of:draft.welcome) { _,value in
            turning = value == .play ? -0.55:-0.17
            reaction = value.kind(0)
        }
    }

    private var colors: some View {
        VStack(alignment: .leading, spacing: 0) {
            row("Coat", .coat, $draft.finish.coat)
            Divider().opacity(0.45)
            row(draft.finish.otherEye == nil ? "Eyes" : "Left eye", .eyes, $draft.finish.eyes)
            if draft.finish.otherEye != nil {
                row("Right eye", .eyes, $draft.finish.otherEye)
            }
            Toggle("Different eye colors", isOn: Binding(get: {
                draft.finish.otherEye != nil
            }, set: { split in
                paws = false
                turning = 0
                draft.finish.otherEye = split ? (draft.finish.eyes == 0x62c9ff ? 0xffb741 : 0x62c9ff) : nil
            }))
            .font(.round(13.5)).toggleStyle(.switch).controlSize(.small)
            .accessibilityLabel("Different eye colors")
            .tint(theme.dark ? Color.accentColor : theme.ink)
            .padding(.bottom, 9)
            Divider().opacity(0.45)
            row("Toe beans", .beans, $draft.finish.beans)
            Divider().opacity(0.45)
            row("Page", .page, $draft.accent)
        }
    }
    private func row(_ name: String, _ family: Dye, _ tint: Binding<UInt32?>) -> some View {
        DyeRow(name: name, family: family, tint: tint) {
            paws = family == .beans
            if paws || family == .eyes { turning = 0 }
        }
    }

    private var outfit: some View {
        VStack(alignment: .leading, spacing: 10) {
            Choice(name: "Outfit category", items: Rack.allCases, chosen: $rack, gap: 1, words: \.rawValue) {
                item, selected, lit, focus in
                let colors = theme.onCard
                Text(item.rawValue)
                    .font(.round(13, .bold)).minimumScaleFactor(0.83).lineLimit(1)
                    .padding(.horizontal, 4).frame(maxWidth: .infinity).frame(height: 29)
                    .frame(width: item == .christmas ? 78 : item == .neck || item == .back ? 45 : nil)
                    .foregroundStyle(selected ? colors.onStrong : colors.ink)
                    .background(Capsule().fill(selected ? colors.strong : lit ? colors.paleLit : .clear))
                    .overlay(FocusRing(on: focus, gap: 1))
            }
            .padding(4).background(Capsule().fill(theme.onCard.pale))
            if rack == .christmas {
                ChristmasShelf(model: model, finish: $draft.finish, previous: $beforeSet)
            } else if rack == .neck {
                neckwear
            } else {
                WardrobeShelf(model: model, finish: $draft.finish, rack: rack)
                    .id(rack)
            }
        }
    }
    private var neckwear: some View {
        VStack(alignment: .leading, spacing: 6) {
            PetSegments(title: "Neckwear", items: PetFinish.Wear.allCases,
                        selection: $draft.finish.wear, label: { String(describing: $0).capitalized })
            if draft.finish.wear != .none {
                row("Fabric", .fabric, Binding(get: { draft.finish.fabric },
                                              set: { draft.finish.fabric = $0 ?? PetFinish().fabric }))
                PetSegments(title: "Pattern", items: PetFinish.Pattern.allCases,
                            selection: $draft.finish.pattern,
                            label: { ["Solid", "Trim", "Dots", "Plaid", "Zigzag"][Int($0.rawValue)] })
                if draft.finish.wear == .collar {
                    Text("Tag").font(.round(15, .bold))
                    PetSegments(title: "Tag", items: PetFinish.Charm.allCases,
                                selection: $draft.finish.charm, label: { String(describing: $0).capitalized })
                }
            } else {
                Spacer()
                HStack(spacing: 22) {
                    ForEach([PetFinish.Wear.collar, .bandana, .bow], id: \.self) { style in
                        Button { draft.finish.wear = style } label: {
                            OutfitSample(model: dressed, style: style).frame(maxWidth: .infinity)
                        }
                        .buttonStyle(.plain).accessibilityLabel("Try " + String(describing: style))
                    }
                }
                Spacer()
            }
        }
    }

    private enum Mood: String, CaseIterable {
        case shared = "Shared", mellow = "Mellow", curious = "Curious", playful = "Playful"
        var motion: PetMotion? {
            switch self {
            case .shared: return nil
            case .mellow: return .mellow
            case .curious: return .curious
            case .playful: return .playful
            }
        }
    }
    private var personality: some View {
        let selected = Mood.allCases.first { $0.motion == draft.motion }
        return VStack(alignment: .leading, spacing: 5) {
            PetSegments(title: "Personality", items: Mood.allCases.map(Optional.some),
                        selection: Binding(get: { selected }, set: { draft.motion = $0?.motion }),
                        label: { $0?.rawValue ?? "" })
            Text(selected == .shared ? "Uses the motion in Settings."
                 : (selected == nil ? "Custom motion for " : "Motion for ") + name + ".")
                .font(.round(13)).lineLimit(1).minimumScaleFactor(0.75).foregroundStyle(theme.soft)
            tuning("Animation speed", \.speed, range: 0.5...2, step: 0.05) { CompanionSettings.rate($0) }
            tuning("Mouse sensitivity", \.sensitivity, range: 0.45...2.25, step: 0.05) {
                "\(Int(($0 * 100).rounded()))%"
            }
            tuning("Sit after", \.delay, range: 1...60, step: 1) { "\(Int($0)) sec" }
            tuning("Sleep after", \.napAfter, range: PetMotion.naps(after: draft.motion?.delay ?? prefs.delay),
                   step: 5, format: CompanionSettings.wait)
                .help("Total quiet time, including the time spent standing")
        }
    }
    private func tuning(_ label: String, _ path: WritableKeyPath<PetMotion, Double>,
                        range: ClosedRange<Double>, step: Double, format: (Double) -> String) -> some View {
        let binding = Binding<Double>(
            get: { (draft.motion ?? prefs.sharedMotion)[keyPath: path] },
            set: { value in
                var motion = draft.motion ?? prefs.sharedMotion
                motion[keyPath: path] = value
                draft.motion = motion.safe
            })
        return VStack(spacing: 2) {
            HStack {
                Text(label)
                Spacer()
                Text(format(binding.wrappedValue)).monospacedDigit()
            }.font(.round(14, .bold))
            Slide(name: label, said: format(binding.wrappedValue), value: binding, range: range, step: step)
        }
    }
}
