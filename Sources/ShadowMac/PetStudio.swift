import AppKit
import ShadowCore
import SwiftUI

/// A single Tab stop. Arrow keys move between the labelled choices.
struct PetSegments<Value: Hashable>: View {
    let title: String
    let items: [Value]
    @Binding var selection: Value
    let label: (Value) -> String
    var spoken: ((Value) -> String)? = nil
    var icon: (Value) -> String? = { _ in nil }
    var height = 32.0
    var minWidth: (Value) -> CGFloat? = { _ in nil }
    @Environment(\.look) private var look

    var body: some View {
        Choice(name: title, items: items, chosen: $selection, gap: 2, words: spoken ?? label) {
            value, chosen, lit, focused in
            HStack(spacing: 6) {
                if let symbol = icon(value) { Image(systemName: symbol).font(.system(size: 13, weight: .bold)) }
                Text(label(value)).font(.round(14, .bold)).lineLimit(1).minimumScaleFactor(0.75)
            }
            .padding(.horizontal, items.count >= 5 ? 3:6)
            .frame(minWidth: minWidth(value), maxWidth: .infinity).frame(height: height)
            .foregroundStyle(chosen ? look.onStrong : look.ink)
            .background(chosen ? look.strong : lit ? look.paleLit : .clear,
                        in: RoundedRectangle(cornerRadius: 10, style: .continuous))
            .overlay(FocusRing(on: focused, corner: 10, gap: 1))
        }
        .padding(4).background(look.pale, in: RoundedRectangle(cornerRadius: 14, style: .continuous))
    }
}

/// One draft, one pet. Neither the desktop nor the stored profile changes before Done.
struct PetStudio: View {
    private typealias Page = StudioSection
    enum Rack: String, CaseIterable {
        case sets = "Presets", pieces = "Pieces", neck = "Neck", hats = "Hats", clothes = "Clothes", glasses = "Glasses", back = "Back"

        var yaw: Double {
            switch self {
            case .sets, .pieces: return -0.62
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
    @State private var rack: Rack = .sets
    @State private var beforeSet: PetFinish?
    @State private var reaction: Int32 = 0
    @State private var take = 0
    @State private var confirmingRemoval = false
    @State private var audition: Clip = .walk
    @State private var guideVisible = false
    @State private var choosingMovement = false
    @State private var editingPoses = false
    @State private var workshop: CreatorSession?
    @State private var appliedKey: String?
    @State private var requestedBody: (URL,PetLook?)?
    private var recoveryID:String { creating ? "new" : prefs.cat }
    private func enter(_ mode:CreatorTool) {
        workshop=CreatorSession(dressed,tool:mode,defaults:prefs.playStore,key:recoveryID)
    }
    private func leave(_ finish:PetFinish?,copy:Bool) {
        if let finish {
            var edited=draft
            edited.finish=finish
            do {
                let changed = try dressed.customized(edited)
                if copy { try prefs.duplicate(changed,edit:edited) }
                else {
                    draft=edited; dressed=changed; reaction=0; paws=false; turning = -0.24
                    appliedKey=workshop?.recoveryKey
                }
                workshop?.close()
            } catch { prefs.fileIssue=error.localizedDescription; return }
        }
        workshop=nil
    }
    @State private var typing = false
    private let creating: Bool
    private let customID: String?
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @Environment(\.stillCat) private var still

    init(prefs: Preferences, model: CatModel, running: Bool) {
        self.prefs = prefs
        creating = prefs.creating
        customID = !prefs.creating && prefs.profile.template != nil ? prefs.cat : nil
        let original = prefs.incoming?.model ?? prefs.starter ?? model
        let current = prefs.incoming?.profile ?? (prefs.creating ? PetProfile(nickname: prefs.newName()) : prefs.profile)
        // Creating from an imported companion starts with a fresh local template.
        let chosen = prefs.creating && prefs.incoming == nil
            ? ((try? original.customized(current)) ?? original) : original
        _model = State(initialValue: chosen)
        _editingPoses = State(initialValue:prefs.incoming?.origin == .clips)
        self.running = running
        _page = State(initialValue: current.fit != nil ? .model : prefs.incoming != nil ? .motion : prefs.creating ? .looks : .colors)
        _draft = State(initialValue: current)
        _dressed = State(initialValue: chosen.wearing(current.finish))
        if chosen.allowsCostumes && !current.finish.pieceKeys.isEmpty { _rack = State(initialValue: .pieces) }
    }
    private var name: String {
        let n = draft.clean(for: "").nickname
        return n.isEmpty ? model.name : n
    }
    private var color: SIMD3<Double> { draft.theme(Look.eye(of: model.url)) }
    private var theme: Look { Look(eye: color, dark: look.dark) }
    private var clip: Clip {
        if page == .outfit { return rack == .sets || rack == .pieces || rack == .clothes || rack == .back ? .idle : .sit }
        if page == .motion || page == .model || choosingMovement { return audition }
        if page == .looks { return .sit }
        return .idle
    }
    private func save() {
        do {
            let result = try dressed.customized(draft)
            if prefs.save(draft,on:result) { appliedKey=nil; prefs.customizing = false }
        } catch { prefs.fileIssue = error.localizedDescription }
    }
    private func reset() {
        appliedKey=nil
        beforeSet = nil
        if let initial = prefs.incoming {
            model = initial.model
            draft = initial.profile
            dressed = initial.model
        } else {
            var fresh = PetProfile(nickname: creating ? prefs.newName() : customID.map(prefs.name(for:)) ?? "")
            if let raw = model.imported {
                fresh.fit = ModelFit(mode:raw.source.inBindSpace ? .named : .auto)
            }
            draft = fresh
            dressed = (try? model.customized(fresh)) ?? model
        }
        audition = .walk
        if !pages.contains(page) { page = pages.first ?? .colors }
        choosingMovement = false
        reaction = 0
        turning = -0.42
        paws = false
    }
    private var pages: [Page] {
        if draft.fit != nil { return [.model,.motion] }
        return Page.allCases.filter { $0 != .model && ($0 != .looks || creating || customID != nil)
            && ($0 != .sets || dressed.allowsCostumes) }
    }
    private func useTemplate(_ url: URL, look: PetLook? = nil) {
        guard let next = model.url == url ? model : CatModel(url:url), next.family == model.family else { return }
        var finish = draft.finish
        if !finish.workshop.fits(next) {
            requestedBody=(url,look)
            return
        }
        finish.selectLook(look)
        model = next
        draft.finish = finish
        dressed = (try? next.customized(draft)) ?? next.wearing(finish)
        turning = -0.34
        paws = false
        reaction = 0
    }

    var body: some View {
        GeometryReader { g in
            let compact = g.size.width < 815
            let w = min(g.size.width - (compact ? 26 : 36), 1120)
            let h = min(g.size.height - 76, 600)
            let form = max(compact ? 478 : 502, min(624, w * 0.63))
            let gap = compact ? 12.0 : 18.0
            let side = max(1, min(w - form - gap, h - ((creating || customID != nil) ? 140 : 106)))
            ZStack {
                theme.page
                if let workshop {
                    CreatorWorkshop(doc:workshop,name:name,scene:prefs.playScene,running:running,pointerSize:prefs.size) {
                        value,copy in leave(value,copy:copy)
                    }
                } else if editingPoses {
                    PoseStudio(
                        model: dressed, profile: draft, name: name, running: running, scene: prefs.playScene
                    ) { result in
                        if let result {
                            do {
                                var edited = draft
                                edited.animations = try PetAction.checked(result.actions)
                                dressed = try dressed.customized(edited)
                                draft = edited
                                audition = result.slot
                                page = .motion
                                choosingMovement = false
                                reaction = 0
                            } catch {
                                prefs.fileIssue = error.localizedDescription
                                return
                            }
                        }
                        editingPoses = false
                    }
                } else {
                    VStack(spacing: 0) {
                        header(compact: compact).frame(height: 56)
                        Spacer(minLength: 0)
                        HStack(spacing: gap) {
                            preview(side).frame(width: w - form - gap)
                            HStack(spacing: 0) {
                                StudioSections(
                                    pages: pages, page: $page, choosingMovement: $choosingMovement,
                                    compact: compact, reset: reset)
                                theme.onCard.ink.opacity(0.10).frame(width: 1)
                                tools(height: h)
                                    .frame(
                                        maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                            }
                            .frame(width: form, height: h)
                            .background(theme.card)
                            .clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
                            .environment(\.look, theme.onCard)
                        }
                        Spacer(minLength: 0)
                    }
                    .frame(width: g.size.width).padding(.bottom, 16)
                }
            }
        }
        .environment(\.look, theme)
        .foregroundStyle(theme.ink)
        .onAppear { paused = reduced }
        .onDisappear {
            // Apply only transfers a finish to this draft. If navigation
            // interrupts before Done, offer that finish on the original body.
            if workshop == nil, let key=appliedKey, key.hasSuffix("."+dressed.name),
               let data=try? JSONEncoder().encode(draft.finish) {
                prefs.playStore.set(data,forKey:key)
            }
        }
        .onPreferenceChange(StudioTyping.self) { typing = $0 }
        .onChange(of: draft.finish) { old, new in
            let active = dressed.allowsCostumes ? new.meme(for: model.family) : nil
            if let playing = PetMeme.byKind[reaction], playing != active {
                reaction = 0
            }
            if active != nil {
                if page == .colors && (new.coat != old.coat || new.eyes != old.eyes || new.otherEye != old.otherEye
                    || new.furColors != old.furColors) {
                    draft.finish.keepMemeCoat = true
                }
            }
            if page == .outfit, rack == .neck || rack == .sets, old.neckChoice != new.neckChoice,
               let yaw = OutfitShelf.midnightYaw(for: model, wearing: new) {
                turning = yaw
            }
            dressed = dressed.wearing(draft.finish)
        }
        .onChange(of: page) { _, _ in
            paws = false
            reaction = 0
            if page == .outfit {
                if !dressed.allowsCostumes && rack == .pieces { rack = .sets }
                if dressed.allowsCostumes && !draft.finish.pieceKeys.isEmpty { rack = .pieces }
            }
            turning = page == .motion ? -1.16 : page == .outfit ? rack.yaw : page == .features ? -0.88 : -0.38
        }
        .onChange(of: rack) { _, new in turning = new.yaw }
        .onChange(of: reduced) { _, yes in if yes { paused = true } }
        .alert("Change to a different body?",isPresented:Binding(get:{requestedBody != nil},set:{_ in})) {
            Button("Keep editing",role:.cancel){requestedBody=nil}
            Button("Clear paint and change",role:.destructive) {
                if let (url,look)=requestedBody {
                    draft.finish.workshop.clearPaint()
                    requestedBody=nil
                    useTemplate(url,look:look)
                }
            }
        } message:{ Text("The painted markings fit this body. Changing templates will remove them from this draft. The saved pet stays unchanged until you save.") }
        .sheet(isPresented:$guideVisible) { PetGuide() }
        .alert("Remove \(prefs.displayName) from Pets?", isPresented: $confirmingRemoval) {
            Button("Cancel", role: .cancel) {}
            Button("Remove " + model.family.rawValue, role: .destructive) {
                if let id = customID { prefs.removePet(id) }
            }
        } message: { Text("The original pet and your other designs will stay in Pets.") }
    }

    private func header(compact: Bool) -> some View {
        HStack(spacing: compact ? 6:8) {
            Text(prefs.incoming?.origin == .file ? "Import pet" : prefs.incoming != nil ? "New copy" : creating ? prefs.makeTitle : "Customize")
                .font(.round(19, .heavy)).lineLimit(1).minimumScaleFactor(0.7).accessibilityAddTraits(.isHeader)
            Spacer()
            if dressed.imported == nil {
                Button {enter(.paint)} label: {
                    if compact || customID != nil { Image(systemName:"paintpalette.fill") }
                    else {Label("Workshop",systemImage:"paintpalette.fill")}
                }.press(Press(height:34,side:10,size:13)).help("Paint markings, shape a face or build an accessory")
                    .accessibilityLabel("Workshop").accessibilityIdentifier("pet.workshop")
            }
            Button { editingPoses = true } label: {
                if compact { Text("Animate") }
                else { Label("Animate",systemImage:"timeline.selection") }
            }.press(Press(kind: .bare, height: 36, side: 10, size: 14))
                .help("Add poses or bring in an animation from a GLB or another pet")
                .accessibilityIdentifier("pet.animate")
            Button {
                PetExchange.save(dressed, name:name, profile:draft, prefs:prefs)
            } label: {
                if compact { Image(systemName: "square.and.arrow.up") }
                else { Label("Export", systemImage: "square.and.arrow.up") }
            }.press(compact ? .disc(36, size: 15) : Press(kind: .bare, height: 36, side: 10, size: 14))
                .accessibilityLabel("Export pet").help("Save this design as a Shadow pet")
                .keyboardShortcut("s",modifiers:[.command,.shift])
            if !creating {
                Button {
                    do { try prefs.duplicate(dressed, edit:draft) }
                    catch { prefs.fileIssue = error.localizedDescription }
                } label: { Image(systemName:"plus.square.on.square") }
                    .press(.disc(36,size:15)).accessibilityLabel("Make a copy")
                    .help("Start a new pet with this appearance, movement and poses")
            }
            if customID != nil {
                Button { confirmingRemoval = true } label: { Image(systemName: "trash") }
                    .press(.disc(36, size: 14)).accessibilityLabel("Remove " + model.family.rawValue)
                    .help("Remove this custom pet")
            }
            Button { guideVisible = true } label: { Image(systemName: "questionmark.circle") }
                .press(Press(kind: .bare, height: 36, size: 17, circle: true))
                .accessibilityLabel("Pet creator guide").help("Making models and instructions for AI")
            theme.groove.frame(width: 1, height: 21).padding(.horizontal, compact ? 2 : 8)
            Button("Cancel") { appliedKey=nil; prefs.customizing = false }
                .press(Press(height: 36, side: compact ? 13 : 17, size: 15)).keyboardShortcut(typing ? nil : .cancelAction)
            Button(creating ? "Create" : "Done", action: save)
                .press(Press(kind: .strong, height: 36, side: compact ? 15 : 20, size: 15))
                .keyboardShortcut(typing ? nil : .defaultAction)
        }.padding(.leading, 98).padding(.trailing, compact ? 13 : 18)
    }

    private func preview(_ side: Double) -> some View {
        let speed = draft.motion?.speed ?? prefs.speed
        return VStack(spacing: 9) {
            StudioName(name: name, placeholder: model.name, nickname: $draft.nickname)
            ZStack {
                PetRoom(space: .fitting, look: theme, scene: prefs.playScene,
                        center: CGPoint(x: side / 2, y: side * 0.85), scale: side / 468)
                    .equatable().clipShape(RoundedRectangle(cornerRadius: side * 0.18, style: .continuous))
                if still != nil && !paws {
                    StudioPreview.still(dressed, clip: clip, yaw: turning, side: side)
                } else {
                    StudioPreview(model: dressed, clip: clip, yaw: turning, speed: speed,
                                  play: !paused && running, reaction: paws ? 0 : reaction, take:take,
                                  audible: prefs.sound && !reduced, level: prefs.effectVolume, soundPetID: prefs.cat, showPads: paws)
                }
            }
            .frame(width: side, height: side).contentShape(Rectangle())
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
                if page == .motion || page == .model {
                    Menu {
                        ForEach([Clip.idle,.walk,.run,.purr,.meow,.sit,.sleep,.roll],id:\.rawValue) { clip in
                            Button(dressed.label(clip)) { audition = clip; paused = false; reaction = 0 }
                        }
                    } label: {
                        Text(dressed.label(audition)).font(.round(13,.bold)).lineLimit(1).minimumScaleFactor(0.7)
                    }.menuStyle(.borderlessButton).fixedSize(horizontal:false,vertical:true)
                        .frame(maxWidth:113).accessibilityLabel("Preview action")
                }
            }
            if creating || customID != nil {
                MovementMenu(selected: dressed.movement, choosing: $choosingMovement)
            }
        }
    }

    private var workspaceTool: CreatorTool? {
        guard dressed.imported == nil else {return nil}
        switch page { case .features:return .face; case .colors:return .paint; case .outfit:return .wear; default:return nil }
    }
    private func tools(height: Double) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            if choosingMovement {
                MovementGrid(selected: dressed.movement, pick: moveLike)
            } else {
                if let tool=workspaceTool {
                    Button { enter(tool) } label: {
                        HStack {
                            Label(tool.action,systemImage:tool.symbol)
                            Spacer()
                            Image(systemName:"arrow.up.left.and.arrow.down.right").font(.system(size:11,weight:.bold))
                        }
                    }.press(Press(height:34,side:13,size:14,wide:true))
                        .accessibilityIdentifier("pet.workshop."+tool.rawValue)
                }
                Group {
                    switch page {
                    case .model:
                        if let mesh = dressed.imported {
                            ModelShelf(
                                mesh: mesh, model: dressed, compact: height < 458, apply: fitModel,
                                audition: audition,
                                play: {
                                    audition = $0; paused = reduced; reaction = 0
                                })
                        }
                    case .looks:
                        LookShelf(
                            shelf: prefs.downloads, prefs: prefs, model: model,
                            selected: draft.finish.look, choose: useTemplate)
                    case .features: features
                    case .colors: colors
                    case .details: details(compact: height < 458)
                    case .outfit: outfit
                    case .sets:
                        SetShelf(model: dressed, finish: $draft.finish, play: previewMeme)
                    case .motion: personality
                    }
                }.frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            }
        }
        .padding(.horizontal, 15).padding(.vertical, 15)
    }

    private func moveLike(_ family: PetSpecies) {
        choosingMovement = false
        guard family != dressed.movement else { return }
        var next = draft
        next.movement = family == model.family ? nil : family
        do {
            dressed = try dressed.customized(next)
            draft = next
            if page != .model { page = .motion }
            turning = -0.84
            reaction = 0
            paused = reduced
        } catch { prefs.fileIssue = error.localizedDescription }
    }

    private func fitModel(_ fit: ModelFit) {
        var next = draft
        next.fit = fit
        do {
            dressed = try dressed.customized(next)
            draft = next
            reaction = 0
        } catch { prefs.fileIssue = error.localizedDescription }
    }

    private var features: some View {
        ShapeShelf(model: model, finish: $draft.finish, turning: $turning)
        .onChange(of: draft.finish.wardrobe.ears) { _, _ in turning = -0.16 }
        .onChange(of: draft.finish.wardrobe.tail) { _, _ in turning = -1.08 }
        .onChange(of: draft.finish.wardrobe.face) { _, _ in turning = -0.14 }
        .onChange(of: draft.finish.wardrobe.mark) { _, _ in turning = -0.5 }
    }

    private func details(compact: Bool) -> some View {
        VStack(alignment:.leading,spacing:compact ? 7 : 10) {
            Text("Finishing touches").font(.round(19, .heavy)).accessibilityAddTraits(.isHeader)
            HStack(spacing:7) {
                Text("Eyes").font(.round(14,.bold)).frame(width:42,alignment:.leading)
                PetSegments(title:"Eye highlights",items:PetFinish.Glint.allCases,
                            selection:$draft.finish.glint,label:\.rawValue,height:27)
            }
            DyeRow(name:"Glint",family:.pointer,tint:$draft.finish.glintColor,picked:{
                if draft.finish.glint == .natural && draft.finish.glintColor != nil { draft.finish.glint = .sparkle }
                turning = -0.05
                reaction = 0
            },original:0xfff8de).frame(height:32)
            HStack(spacing:7) {
                Text("Tail").font(.round(14,.bold)).frame(width:42,alignment:.leading)
                PetSegments(title:"Tail paint",items:PetFinish.TailInk.allCases,
                            selection:$draft.finish.tip,label:\.rawValue,height:27)
            }
            DyeRow(name:"Tip",family:.coat,tint:$draft.finish.tipColor,picked:{
                if draft.finish.tip == .natural && draft.finish.tipColor != nil { draft.finish.tip = .tip }
                turning = -1.12
                reaction = 0
            },original:0xfff2d2).frame(height:32)
            Divider()
            HStack {
                Text("Double-click in Pets").font(.round(14,.bold))
                Spacer()
                Button { previewReaction(draft.welcome) } label: {
                    Label("Try it",systemImage:"play.fill").font(.round(13,.bold))
                }.buttonStyle(.plain).disabled(reduced)
                    .accessibilityLabel("Try the double-click reaction")
                    .help("Play the chosen reaction here")
            }.frame(height:compact ? 22:27)
            if let worn = dressed.meme {
                Toggle(worn.action, isOn:Binding(
                    get:{ draft.finish.useRegularReaction != true },
                    set:{ use in
                        draft.finish.useRegularReaction = use ? nil : true
                        if use { previewMeme(worn) } else { previewReaction(draft.welcome) }
                    })).toggleStyle(.switch).controlSize(.small).font(.round(14,.bold))
                    .accessibilityLabel("Use " + worn.title + " on double-click")
            }
            if dressed.meme == nil || draft.finish.useRegularReaction == true {
                greetings(compact:compact)
            }
        }
        .onChange(of:draft.finish.glint) { _,_ in turning = -0.05; reaction = 0 }
        .onChange(of:draft.finish.tip) { _,_ in turning = -1.12; reaction = 0 }
        .onChange(of:draft.welcome) { _,value in previewReaction(value) }
    }

    @ViewBuilder private func greetings(compact: Bool) -> some View {
        Choice(name:"Double-click reaction",items:Greeting.allCases.filter { $0 != .run },
               chosen:$draft.welcome, gap:4, columns:3, words: { $0.label(for: dressed.movement) }) {
                item, on, lit, focused in
                let palette = theme.onCard
                Text(item.label(for: dressed.movement)).font(.round(13.5,.bold))
                    .lineLimit(1).minimumScaleFactor(0.83).frame(maxWidth:.infinity)
                    .frame(height:compact ? 25:29)
                    .foregroundStyle(on ? palette.onStrong : palette.ink)
                    .background(Capsule().fill(on ? palette.strong : lit ? palette.paleLit : palette.pale))
                    .overlay(FocusRing(on:focused,gap:1))
            }
        if !compact && dressed.meme == nil {
            Text("Tap a paw to high five, the nose to sneeze or the tail to play.")
                .font(.round(13,.medium)).lineLimit(1).minimumScaleFactor(0.85)
        }
    }

    private func previewMeme(_ style: PetMeme?) {
        turning = style?.heading ?? -0.38
        reaction = reduced ? 0 : style?.kind ?? 0
        if !reduced, style != nil { paused = false }
        take += 1
    }

    private func previewReaction(_ item: Greeting) {
        guard !reduced else { return }
        if let mood = dressed.meme, draft.finish.useRegularReaction != true {
            previewMeme(mood)
            return
        }
        let kind = item.kind(take)
        turning = kind == Int32(SCFlourishShow.rawValue) && !dressed.movement.canine ? -0.57 :
            kind == Int32(SCFlourishPlay.rawValue) ? -0.55 : -0.17
        paused = false
        reaction = kind
        take += 1
    }

    private var colors: some View {
        MakerPalette(draft: $draft, turning: $turning, paws: $paws)
    }

    private var outfit: some View {
        let racks = Rack.allCases.filter { $0 != .pieces || dressed.allowsCostumes }
        return VStack(alignment: .leading, spacing: 10) {
            Choice(name: "Outfit category", items: racks, chosen: $rack, gap: 1, words: \.rawValue) {
                item, selected, lit, focus in
                let colors = theme.onCard
                Text(item.rawValue)
                    .font(.round(13, selected ? .heavy : .semibold))
                    .minimumScaleFactor(0.86).lineLimit(1)
                    .padding(.horizontal, 2).frame(maxWidth: .infinity).frame(height: 32)
                    .frame(width: item == .neck || item == .back || item == .hats ? 39 : nil)
                    .foregroundStyle(selected ? colors.strong : colors.soft)
                    .background(lit ? colors.pale : .clear, in: RoundedRectangle(cornerRadius: 7))
                    .overlay(alignment: .bottom) {
                        if selected { Capsule().fill(colors.strong).frame(height: 2.5).padding(.horizontal, 5) }
                    }
                    .overlay(FocusRing(on: focus, corner: 7, gap: 0))
            }
            .background(alignment: .bottom) { theme.onCard.ink.opacity(0.11).frame(height: 1) }
            if rack == .sets {
                OutfitShelf(model: model, finish: $draft.finish, previous: $beforeSet)
            } else if rack == .pieces && dressed.allowsCostumes {
                PieceShelf(model: dressed, finish: $draft.finish) { set, angle in
                    previewMeme(set)
                    if let angle { turning = angle }
                }
            } else if rack == .neck {
                NeckwearShelf(draft: rackDraft, dressed: dressed)
            } else {
                WardrobeShelf(model: dressed, finish: rackDraft.finish, rack: rack)
                    .id(rack)
            }
        }
    }
    // Read the visible outfit. Write only the changed rack into the base
    // wardrobe so that changing the jacket leaves a set bow in place.
    private var rackDraft: Binding<PetProfile> {
        let editedRack = rack
        return Binding(get: {
            var current = draft
            if dressed.allowsCostumes { current.finish = draft.finish.appearance(for: model.family) }
            return current
        }, set: { item in
            if dressed.allowsCostumes { draft.finish.replace(editedRack, with: item.finish) }
            else { draft.finish = item.finish }
        })
    }

    private struct NeckwearShelf: View {
        @Binding var draft: PetProfile
        let dressed: CatModel
        var body: some View {
            VStack(alignment: .leading, spacing: 6) {
                PetSegments(title: "Neckwear", items: PetFinish.NeckChoice.all,
                            selection: $draft.finish.neckChoice, label: \.label,
                            minWidth: { $0 == .midnight || $0 == .standard(.bandana) ? 58 : nil })
                if draft.finish.wear != .none {
                    DyeRow(name: "Fabric", family: .fabric, tint: Binding(
                        get: { draft.finish.fabric }, set: { draft.finish.fabric = $0 ?? PetFinish().fabric }),
                        picked: {})
                    PetSegments(title: "Pattern", items: PetFinish.Pattern.allCases,
                                selection: $draft.finish.pattern,
                                label: { ["Solid", "Trim", "Dots", "Plaid", "Zigzag"][Int($0.rawValue)] })
                    if draft.finish.wear == .collar {
                        Text("Tag").font(.round(15, .bold))
                        PetSegments(title: "Tag", items: PetFinish.Charm.allCases,
                                    selection: $draft.finish.charm,
                                    label: { $0 == .clock ? "Midnight" : String(describing: $0).capitalized },
                                    minWidth: { $0 == .clock ? 58 : nil })
                    }
                } else {
                    Spacer()
                    HStack(spacing: 22) {
                        ForEach([PetFinish.Wear.collar, .bandana, .bow], id: \.self) { style in
                            Button { draft.finish.neckChoice = .standard(style) } label: {
                                OutfitSample(model: dressed, style: style).frame(maxWidth: .infinity)
                            }
                            .buttonStyle(.plain).accessibilityLabel("Try " + String(describing: style))
                        }
                    }
                    Spacer()
                }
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
        return VStack(alignment: .leading, spacing: 11) {
            Text("Personality").font(.round(19, .heavy)).accessibilityAddTraits(.isHeader)
            PetSegments(title: "Personality", items: Mood.allCases.map(Optional.some),
                        selection: Binding(get: { selected }, set: { draft.motion = $0?.motion }),
                        label: { $0?.rawValue ?? "" })
            Text(selected == .shared ? "Uses the motion in Settings."
                 : (selected == nil ? "Custom motion for " : "Motion for ") + name + ".")
                .font(.round(13)).lineLimit(1).minimumScaleFactor(0.75).foregroundStyle(theme.soft)
            Divider()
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
