import AppKit
import Combine
import ShadowCore
import SwiftUI
import UniformTypeIdentifiers

enum LivingTab: Int, CaseIterable, Identifiable {
    case company, decor, tricks, cursor
    var id: Self { self }
    var title: String {
        switch self {
        case .company: return "Company"
        case .decor: return "Decor"
        case .tricks: return "Tricks"
        case .cursor: return "Cursor"
        }
    }
}

private struct RoomMember: Identifiable {
    let slot: Int
    let id: String
    let name: String
    let family: PetSpecies
    let template: String
    let seat: LivingSeat?
    let available: Bool
}

/// The window and the menu share the actual seats. Keep browsing state and
/// the inspected seat local so one window never steals the other's selection.
struct LivingControls: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var book: LivingBook
    let tab: LivingTab
    let compact: Bool
    @Binding var selected: UUID?
    let perform: (SCLivingEvent, Int, UInt) -> Void

    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var focus: String?
    @State private var choosing = false
    @State private var query = ""
    @State private var designs = false
    @State private var screens = NSScreen.screens.map(\.localizedName)
    private var gap: CGFloat {
        switch tab {
        case .company: return compact ? 8 : 9
        case .decor: return compact ? 6 : 11
        case .cursor: return compact ? 4 : 11
        case .tricks: return compact ? 8 : 11
        }
    }
    private var height: Double { compact ? 29 : 33 }
    private var canInvite: Bool { book.layout.occupants.count < 2 }
    private var room: [RoomMember] {
        var members = [
            RoomMember(slot: 0, id: prefs.cat, name: prefs.displayName, family: prefs.movement,
                       template: prefs.base, seat: nil, available: true)
        ]
        for (index, seat) in book.layout.occupants.enumerated() {
            let guest = book.guests[seat.id]
            let id = seat.identity
            let profile = prefs.profile(for: id)
            let template = guest.map { CatModel.name($0.url) } ?? profile.template ?? id
            let moves = guest?.movement ?? profile.movement ?? CatModel.family(named: template)
            let installed = seat.guest ? guest != nil : prefs.downloads.supply.file(template) != nil
            let here = book.active.contains(seat.id) && seat.member != prefs.cat && installed
            let name = seat.member == nil || id.hasPrefix("custom-") && profile.template == nil
                ? seat.name : prefs.name(for: id)
            members.append(RoomMember(slot: index + 1, id: id, name: name, family: moves,
                                      template: template, seat: seat, available: here))
        }
        return members
    }

    var body: some View {
        Group {
            if choosing && canInvite && (tab == .company || tab == .tricks) {
                chooser
            } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: gap) {
                        switch tab {
                        case .company: company
                        case .decor: decor
                        case .tricks: tricks
                        case .cursor: effects
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 6).padding(.vertical, 4)
                }
                .id(tab)
            }
        }
        .foregroundStyle(look.ink)
        .font(.round(13, .semibold))
        .onChange(of: tab) { _, _ in choosing = false }
        .onChange(of: book.layout.occupants.count) { _, _ in
            if !canInvite { choosing = false }
        }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didChangeScreenParametersNotification)) { _ in
            screens = NSScreen.screens.map(\.localizedName)
        }
    }

    private func title(_ text: String) -> some View {
        Text(text).font(.round(compact ? 14 : 15, .heavy)).accessibilityAddTraits(.isHeader)
    }

    private func note(_ text: String) -> some View {
        Text(text).font(.round(12, .medium)).foregroundStyle(look.soft)
            .fixedSize(horizontal: false, vertical: true).frame(maxWidth: .infinity, alignment: .leading)
    }

    private var rule: some View { Rectangle().fill(look.groove).frame(height: 0.75) }

    private func option(_ name: String, icon: String, value: Binding<Bool>) -> some View {
        Toggle(isOn: value) {
            HStack(spacing: 8) {
                Image(systemName: icon).frame(width: 18).foregroundStyle(look.soft)
                Text(name)
                Spacer(minLength: 2)
            }
        }
        .toggleStyle(.switch).controlSize(.small).tint(look.strong)
        .frame(minHeight: compact ? 24 : 27)
    }

    private func choosePet() {
        query = ""
        designs = false
        choosing = true
    }

    // MARK: Company

    @ViewBuilder private var company: some View {
        let members = room
        let current = members.first { ($0.seat?.id.uuidString ?? $0.id) == focus } ?? members[0]
        HStack {
            title("Roommates")
            Spacer()
            Button { invite() } label: { Label("Invite guest", systemImage: "square.and.arrow.down") }
                .press(Press(kind: .bare, height: 27, side: 5, size: 12))
                .disabled(!canInvite)
                .help("Invite a guest from a .shadowpet file").accessibilityIdentifier("living.invite")
        }
        HStack(spacing: 6) {
            ForEach(members, id: \.slot) { member in
                let picked = member.slot == current.slot
                Button { focus = member.seat?.id.uuidString ?? member.id } label: {
                    VStack(spacing: 3) {
                        AlbumPortrait(family: member.family, face: avatar(member), side: compact ? 32 : 40)
                            .opacity(member.available ? 1 : 0.5)
                            .overlay(alignment: .bottomTrailing) {
                                if !member.available {
                                    Image(systemName: "clock.fill").symbolRenderingMode(.palette)
                                        .foregroundStyle(look.ink, look.card).offset(x: 4)
                                }
                            }
                        Text(member.name).minimumScaleFactor(0.82).lineLimit(1)
                    }
                }
                .press(Press(kind: picked ? .strong : .pale, height: compact ? 62 : 72,
                             side: 6, size: 12, wide: true))
                .accessibilityLabel(member.name + (member.slot == 0 ? ", pointer pet" : ""))
                .accessibilityAddTraits(picked ? .isSelected : [])
                .accessibilityIdentifier("living.seat.\(member.slot)")
            }
            if canInvite {
                Button { choosePet() } label: {
                    VStack(spacing: 5) {
                        Image(systemName: "plus.circle").font(.system(size: compact ? 20 : 23))
                        Text("Add pet")
                    }
                }
                .press(Press(height: compact ? 62 : 72, side: 5, size: 12, wide: true))
                .accessibilityIdentifier("living.addPet")
            }
        }
        details(current)
        rule
        title("Around the desktop")
        VStack(spacing: 3) {
            option("Perch on windows", icon: "macwindow", value: $book.layout.windows)
                .accessibilityIdentifier("living.windows")
            option("Spontaneous tricks", icon: "sparkles", value: $book.layout.surprises)
                .accessibilityIdentifier("living.surprises")
            option("Play with the pointer", icon: "cursorarrow.motionlines", value: $book.layout.pointerGames)
                .accessibilityIdentifier("living.pointerGames")
            if book.layout.pointerGames {
                note("Wiggle sideways for a pounce or draw a circle for an orbit. Use the pointer without pressing a button. Reduce Motion pauses these gestures.")
            }
        }
        HStack(spacing: 8) {
            Image(systemName: "hand.raised").frame(width: 18).foregroundStyle(look.soft)
            Text("Pet, carry and toss")
            Spacer(minLength: 2)
            Picker("Carry button", selection: $book.layout.pickup) {
                ForEach(CarryButton.allCases) { Text($0.title).tag($0) }
            }.labelsHidden().pickerStyle(.menu).frame(width: 115, alignment: .trailing)
                .accessibilityIdentifier("living.carry")
        }
        note(book.layout.pickup == .off
             ? "In the room, click to pet or hold and drag to carry."
             : "Tap the chosen button to pet. Hold to carry and release while moving to toss. Apps still receive the button.")
    }

    private func avatar(_ member: RoomMember) -> NSImage? {
        prefs.thumbnail(for: member.id) ?? prefs.downloads.supply.face(member.template)
    }

    @ViewBuilder private func details(_ member: RoomMember) -> some View {
        let nature = book.layout.nature[member.id] ?? .natural
        HStack(spacing: 6) {
            Text("Personality")
            Spacer()
            Picker("Personality", selection: Binding(get: { nature }, set: { next in
                if next == .natural { book.layout.nature.removeValue(forKey: member.id) }
                else { book.layout.nature[member.id] = next }
            })) {
                ForEach(PetNature.allCases) { Text($0.title).tag($0) }
            }
            .labelsHidden().pickerStyle(.menu).frame(width: 145)
            .accessibilityIdentifier("living.nature")
        }
        note(nature.note)
        habits(member)
        if let seat = member.seat {
            rule
            HStack(spacing: 6) {
                title(seat.guest ? "Guest visit" : "Stay for")
                Spacer()
                Button(seat.guest ? "End visit" : "Remove") {
                    book.remove(seat.id)
                    focus = nil
                }
                .press(Press(kind: .bare, height: 26, side: 6, size: 12))
                .help(seat.guest ? "Remove this guest copy. Your original file stays on disk." : "Keep in Pets and leave this room")
                .accessibilityIdentifier("living.removeSeat")
            }
            PetSegments(title: "Visit length", items: [0, 5, 15, 30, 60],
                        selection: Binding(get: { seat.duration }, set: {
                            book.schedule(seat.id, minutes: $0, repeatVisits: seat.repeatVisits)
                        }), label: { $0 == 0 ? "Always" : "\($0)m" },
                        spoken: { $0 == 0 ? "Always" : "\($0) minutes" }, height: 26)
            if seat.duration > 0 {
                option("Return after 15 min away", icon: "repeat", value: Binding(get: { seat.repeatVisits }, set: { flag in
                    guard let index = book.layout.occupants.firstIndex(where: { $0.id == seat.id }) else { return }
                    book.layout.occupants[index].repeatVisits = flag
                }))
                visitStatus(seat)
            }
            if seat.member == prefs.cat {
                note("This pet is already at your pointer. Choose another pointer pet to bring this seat back.")
            } else if book.active.contains(seat.id) && !member.available {
                note("This pet couldn’t load. Check its template in Pet library.")
            }
        }
    }

    // MARK: Routines

    private func changeHabit(_ member: RoomMember, _ change: (inout LivingHabit) -> Void) {
        // Another window can change roommates while a menu is open.
        guard room.contains(where: { $0.id == member.id && $0.seat?.id == member.seat?.id }) else { return }
        var habit = book.layout.habit(for: member.id)
        let previous = habit
        change(&habit)
        if previous != habit { book.layout.setHabit(habit, for: member.id) }
    }

    @ViewBuilder private func habits(_ member: RoomMember) -> some View {
        let habit = book.layout.habit(for: member.id)
        let favorite = book.layout.objects.first { $0.id == habit.favorite }
        HStack(spacing: 6) {
            Text("Favorite spot")
            Spacer(minLength: 2)
            if book.layout.objects.isEmpty {
                Button { book.tab = .decor } label: { Label("Add furniture", systemImage: "plus") }
                    .press(Press(height: 26, side: 9, size: 12))
                    .accessibilityIdentifier("living.addSpot")
            } else {
                if let favorite { itemIcon(favorite.kind, size: 26).accessibilityHidden(true) }
                Picker("Favorite spot", selection: Binding<UUID?>(get: { favorite?.id }, set: { choice in
                    changeHabit(member) { $0.favorite = choice }
                })) {
                    Text("No favorite").tag(nil as UUID?)
                    ForEach(book.layout.objects) { item in
                        Text(itemName(item)).tag(Optional(item.id))
                    }
                }
                .labelsHidden().pickerStyle(.menu).frame(width: 122)
                .accessibilityLabel("Favorite spot for " + member.name)
                .accessibilityIdentifier("living.favorite")
                Button("Try") {
                    guard let piece = book.layout.objects.first(where: { $0.id == favorite?.id }),
                          let present = room.first(where: { $0.id == member.id && $0.available }) else { return }
                    selected = piece.id
                    perform(piece.kind.move, present.slot, piece.key)
                }
                .press(Press(kind: .pale, height: 26, side: 10, size: 12))
                .disabled(favorite == nil || !member.available)
                .accessibilityLabel("Try favorite spot with " + member.name)
                .accessibilityIdentifier("living.tryFavorite")
            }
        }
        HStack(spacing: 6) {
            Text("Routine")
            Spacer()
            Picker("Routine", selection: Binding(get: { habit.routine }, set: { next in
                changeHabit(member) { $0.routine = next }
            })) {
                ForEach(LivingRoutine.allCases) { Text($0.title).tag($0) }
            }
            .labelsHidden().pickerStyle(.menu).frame(width: 145)
            .accessibilityLabel("Routine for " + member.name)
            .accessibilityIdentifier("living.routine")
        }
        switch habit.routine {
        case .adaptive:
            TimelineView(.periodic(from: .now, by: 60)) { time in
                if let period = LivingPeriod(hour: Calendar.current.component(.hour, from: time.date)) {
                    schedule(habit, now: period)
                }
            }
        case .playful: note("More time for toys, exploring and quick games.")
        case .cozy: note("A quiet day with more naps and snack breaks.")
        case .social: note("More time playing and resting with a roommate.")
        case .classic: note("Keep the original mix of surprises all day.")
        }
        if habit.hasPractice {
            Button("Forget learned routines") {
                changeHabit(member) { $0.forget() }
            }
            .press(Press(kind: .bare, height: 24, side: 4, size: 12))
            .help("Clear all four times of day for " + member.name + ". Keep the favorite spot and routine choice.")
            .accessibilityIdentifier("living.forgetRoutine")
        }
        if !book.layout.surprises {
            note("Turn on Spontaneous tricks below to let your pet follow this routine.")
        }
    }

    private func schedule(_ habit: LivingHabit, now: LivingPeriod) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 3) {
                ForEach(LivingPeriod.allCases) { period in
                    let current = period == now
                    let learned = habit.learned(period)
                    let style = (learned ?? period.usual).title
                    VStack(spacing: 2) {
                        Image(systemName: period.icon).font(.system(size: 12)).frame(height: 15)
                        Text(period.title).font(.round(11, .medium))
                        Text(style).font(.round(12, .bold))
                    }
                    .lineLimit(1).minimumScaleFactor(0.85)
                    .frame(maxWidth: .infinity).padding(.vertical, 5)
                    .overlay(alignment: .topTrailing) {
                        if learned != nil {
                            Image(systemName: "checkmark.circle.fill").font(.system(size: 10)).padding(5)
                        }
                    }
                    .foregroundStyle(current ? look.onStrong : look.ink)
                    .background(current ? look.strong : look.pale, in: RoundedRectangle(cornerRadius: 11))
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel(period.title + (current ? ", now" : ""))
                    .accessibilityValue(style + (learned == nil ? ", automatic" : ", learned"))
                }
            }
            if let pending = habit.pending(now) {
                note("Try one more " + pending.title.lowercased() + " trick to remember it at this time of day.")
            } else if habit.hasLearned {
                note("A checkmark means your pet learned that routine. Try two tricks of another style to change it.")
            } else {
                note("Practice two tricks of the same style to teach a routine for this time of day.")
            }
        }
    }

    private func visitStatus(_ seat: LivingSeat) -> some View {
        TimelineView(.periodic(from: Date(), by: 30)) { context in
            let phase = seat.phase(context.date)
            HStack(spacing: 4) {
                if let time = phase.remaining {
                    let mins = max(1, Int(ceil(time / 60)))
                    note((phase.active ? "Leaves in " : "Returns in ") + "\(mins) min")
                } else { note("Visit ended") }
                if !phase.active {
                    Button("Invite back") {
                        book.schedule(seat.id, minutes: seat.duration, repeatVisits: seat.repeatVisits)
                    }.press(Press(height: 27, side: 8, size: 12))
                }
            }
        }
    }

    private func invite() {
        guard canInvite else { return }
        let panel = NSOpenPanel()
        panel.title = "Invite a guest"
        panel.message = "Choose a .shadowpet file. A guest stays for 15 minutes and returns after a break. You can change this in Company."
        panel.canChooseDirectories = false
        panel.allowsMultipleSelection = false
        panel.allowedContentTypes = [UTType(filenameExtension: PetFile.type) ?? .data]
        panel.prompt = "Invite"
        PetExchange.present(panel) { url in
            guard canInvite else { book.warning = "Remove a roommate before inviting another."; return }
            let scoped = url.startAccessingSecurityScopedResource()
            defer { if scoped { url.stopAccessingSecurityScopedResource() } }
            do {
                try book.invite(url, prefs: prefs)
                focus = book.layout.occupants.last?.id.uuidString
                choosing = false
            } catch PetFileError.missing {
                let body = (try? PetFile.decode(PetFile.data(from: url)))?.template
                if let body, prefs.downloads.supply.entries.contains(where: { $0.name == body }) {
                    book.warning = "Get " + body + " from Pet library, then invite this guest again."
                } else {
                    book.warning = "This guest needs a missing template. Check the file and your Pet library."
                }
            } catch PetFileError.format {
                book.warning = "Choose a valid .shadowpet file exported from Shadow."
            } catch { book.warning = error.localizedDescription }
        }
    }

    private var chooser: some View {
        let matches = prefs.livingChoices().filter { id in
            let base = prefs.profile(for: id).template ?? id
            let words = prefs.label(for: id) + " " + base + " " + CatModel.family(named: base).title
            return (!designs || id.hasPrefix("custom-")) && (query.isEmpty || words.localizedCaseInsensitiveContains(query))
        }
        return VStack(alignment: .leading, spacing: gap) {
            HStack {
                Button { choosing = false } label: { Label("Back", systemImage: "chevron.left") }
                    .press(Press(kind: .bare, height: 27, side: 4, size: 13))
                Spacer()
                Button { invite() } label: { Label("Invite guest", systemImage: "square.and.arrow.down") }
                    .press(Press(height: 28, side: 9, size: 12))
            }
            HStack(spacing: 6) {
                TextField("Search pets or breeds", text: $query)
                    .textFieldStyle(.roundedBorder)
                    .accessibilityIdentifier("living.search")
                Button { designs.toggle() } label: {
                    Label("Designs", systemImage: designs ? "checkmark.circle.fill" : "paintpalette")
                }.press(Press(kind: designs ? .strong : .pale, height: 27, side: 7, size: 12))
                .accessibilityAddTraits(designs ? .isSelected : [])
            }
            if matches.isEmpty {
                note(designs ? "No matching designs. Turn off Designs to see every installed pet." :
                     "No matching installed pets. Check Pet library for more.")
                Spacer(minLength: 0)
            } else {
                ScrollView {
                    LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 6), count: 3), spacing: 6) {
                        ForEach(matches, id: \.self) { choice($0) }
                    }.padding(.vertical, 3).padding(.horizontal, 3)
                }.id(designs)
            }
        }.padding(.horizontal, 6)
    }

    private func choice(_ id: String) -> some View {
        let p = prefs.profile(for: id)
        let stem = p.template ?? id
        let family = p.movement ?? CatModel.family(named: stem)
        let label = prefs.label(for: id)
        return Button {
            book.add(id, prefs: prefs)
            focus = book.layout.occupants.first(where: { $0.member == id })?.id.uuidString
            choosing = false
        } label: {
            VStack(spacing: 2) {
                AlbumPortrait(family: family, face: prefs.thumbnail(for: id) ?? prefs.downloads.supply.face(stem),
                              side: compact ? 40 : 48)
                Text(prefs.name(for: id)).minimumScaleFactor(0.8)
                Text(p.template == nil ? family.rawValue.capitalized : "Custom")
                    .font(.round(11, .medium)).foregroundStyle(look.soft)
            }
        }
        .press(Press(height: compact ? 82 : 94, side: 5, size: 12, wide: true))
        .help(label).accessibilityLabel("Add " + label)
    }

    // MARK: Decor

    private func itemIcon(_ kind: RoomItem, size: CGFloat) -> some View {
        ZStack {
            ForEach(["back", "front"], id: \.self) { side in
                if let art = LivingLayers.image(kind.rawValue, side) {
                    Image(decorative: art, scale: 1).resizable().interpolation(.high).scaledToFit()
                }
            }
        }.frame(width: size, height: size).accessibilityHidden(true)
    }

    private var selectedItem: PlacedItem? {
        book.layout.objects.first { $0.id == selected } ?? book.layout.objects.last
    }

    private var full: Bool { book.layout.objects.count >= 12 }

    @discardableResult
    private func place(_ kind: RoomItem, ledge: Bool = false) -> PlacedItem? {
        guard !full else { return nil }
        let screen = selectedItem.map { screens.indices.contains($0.screen) ? $0.screen : 0 } ?? 0
        let present = book.layout.objects.filter { $0.screen == screen }
        let positions = [0.21, 0.79, 0.50, 0.34, 0.66]
        let rows = ledge ? [0.42] : [0.87, 0.69, 0.55]
        // Prefer the empty corners. As items move, reuse the gaps instead
        // of stacking two decorations when a middle item was removed.
        var point = (x: 0.21, y: 0.87, space: -1.0)
        for y in rows {
            for x in positions {
                let space = present.map { hypot($0.x - x, $0.y - y) }.min() ?? 1
                let score = space - (ledge ? 0 : (0.87-y)*0.52)
                if score > point.space { point = (x, y, score) }
            }
        }
        let item = PlacedItem(kind: kind, screen: screen, x: point.x, y: point.y,
                              size: kind.initial, ledge: ledge)
        book.layout.objects.append(item)
        selected = item.id
        return item
    }

    private func edit<T>(_ item: PlacedItem, _ key: WritableKeyPath<PlacedItem, T>) -> Binding<T> {
        Binding(get: { (book.layout.objects.first { $0.id == item.id } ?? item)[keyPath: key] }, set: { new in
            // Either window may have removed or reordered a decoration since
            // the slider was drawn. Never keep an array subscript across edits.
            guard let i = book.layout.objects.firstIndex(where: { $0.id == item.id }) else { return }
            var current = book.layout.objects[i]
            current[keyPath: key] = new
            if current.valid { book.layout.objects[i] = current }
        })
    }

    private func itemName(_ item: PlacedItem) -> String {
        let group = book.layout.objects.filter { $0.kind == item.kind }
        guard group.count > 1, let i = group.firstIndex(where: { $0.id == item.id }) else { return item.kind.title }
        return item.kind.title + " \(i + 1)"
    }

    @ViewBuilder private var decor: some View {
        HStack {
            title("Add to the room")
            Spacer()
            Text("\(book.layout.objects.count) of 12").foregroundStyle(look.soft).monospacedDigit()
        }
        LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 5), count: 3), spacing: 5) {
            ForEach(RoomItem.allCases) { kind in
                Button { place(kind) } label: {
                    HStack(spacing: 2) {
                        itemIcon(kind, size: compact ? 35 : 44)
                        Text(kind.title).minimumScaleFactor(0.82)
                    }
                }
                .press(Press(height: compact ? 38 : 48, side: 3, size: 12, wide: true))
                .disabled(full)
                .accessibilityLabel("Add " + kind.full)
                .accessibilityIdentifier("living.addItem.\(kind.rawValue)")
            }
        }
        if full { note("The room is full. Remove an item before adding another.") }
        if let item = selectedItem {
            rule
            editor(item)
                .onAppear { selected = item.id }
                .onChange(of: item.id) { _, newID in selected = newID }
        } else {
            note("Choose an item above, then drag it into place in the room.")
        }
    }

    @ViewBuilder private func editor(_ item: PlacedItem) -> some View {
        HStack(spacing: 6) {
            itemIcon(item.kind, size: compact ? 28 : 32)
            Picker("Selected item", selection: Binding(get: { item.id }, set: { selected = $0 })) {
                ForEach(book.layout.objects) { Text(itemName($0)).tag($0.id) }
            }
            .labelsHidden().pickerStyle(.menu).frame(maxWidth: .infinity)
            .accessibilityIdentifier("living.placed")
            Button { perform(item.kind.move, 0, item.key) } label: { Label("Try", systemImage: "play.fill") }
                .press(Press(kind: .strong, height: 28, side: 9, size: 12))
                .accessibilityLabel("Try " + itemName(item))
            Button {
                book.layout.removeSpot(item.id)
                selected = book.layout.objects.last?.id
            } label: { Image(systemName: "trash") }
            .press(.disc(28, size: 12))
            .help("Remove " + itemName(item)).accessibilityLabel("Remove " + itemName(item))
            .accessibilityIdentifier("living.removeItem")
        }
        slider(name: "Size", text: item.size < 0.83 ? "Small" : item.size > 1.18 ? "Large" : "Medium",
               value: edit(item, \.size), range: 0.5...1.6)
        if screens.count > 1 || screens.indices.contains(item.screen) == false {
            HStack {
                Text("Display")
                Spacer()
                Picker("Display", selection: edit(item, \.screen)) {
                    if !screens.indices.contains(item.screen) {
                        Text("Disconnected").tag(item.screen)
                    }
                    ForEach(0..<min(8, screens.count), id: \.self) { index in
                        Text("\(index + 1) · " + screens[index]).tag(index)
                    }
                }.labelsHidden().pickerStyle(.menu).frame(maxWidth: 198)
            }
        }
        option("Rest on a window", icon: "macwindow", value: Binding(get: {
            item.ledge && book.layout.windows
        }, set: { enabled in
            if enabled { book.layout.windows = true }
            edit(item, \.ledge).wrappedValue = enabled
        }))
        note(item.ledge && book.layout.windows
             ? "This item follows a window beneath it when a ledge is available."
             : "Drag the item in the room or use the position controls below.")
        DisclosureGroup("Position") {
            slider(name: "Across", text: "\(Int((100 * item.x).rounded()))%",
                   value: edit(item, \.x), range: 0...1)
            slider(name: "Down", text: "\(Int((100 * item.y).rounded()))%",
                   value: edit(item, \.y), range: 0...1)
        }.id(item.id)
    }

    private func slider(name: String, text: String, value: Binding<Double>, range: ClosedRange<Double>) -> some View {
        HStack(spacing: 8) {
            Text(name).frame(width: 63, alignment: .leading)
            Slide(name: name, said: text, value: value, range: range, step: 0.05)
                .frame(minWidth: 65, minHeight: 28)
            Text(text).font(.round(12)).monospacedDigit().lineLimit(1).minimumScaleFactor(0.85)
                .foregroundStyle(look.soft).frame(width: 62, alignment: .trailing)
        }
    }

    // MARK: Tricks

    private struct Trick: Identifiable {
        let event: SCLivingEvent
        let label: String
        let icon: String
        var id: UInt32 { event.rawValue }
        init(_ event: SCLivingEvent, _ label: String, _ icon: String) {
            self.event = event
            self.label = label
            self.icon = icon
        }
        var needsRail: Bool {
            event == SCLiveJump || event == SCLiveKnock || event == SCLiveLedgePeek || event == SCLiveBalance || event == SCLiveClimb || event == SCLiveSlide
        }
        var family: PetSpecies? {
            if event == SCLiveDizzy { return .dog }
            if event == SCLiveKnock { return .cat }
            return nil
        }
        var item: RoomItem? {
            RoomItem.allCases.first { $0.move == event }
        }
    }

    private static let newFriends = [
        Trick(SCLiveBoop, "Nose boop", "heart.fill"),
        Trick(SCLiveDuet, "Dance duet", "music.note.list"),
        Trick(SCLiveHighFive, "High five", "hands.clap.fill"),
        Trick(SCLiveLeapfrog, "Leapfrog", "arrowshape.turn.up.right.fill")
    ]
    private static let walls = [
        Trick(SCLiveClimb, "Climb up", "arrow.up.right.square"),
        Trick(SCLiveSlide, "Slide down", "arrow.down.left.square")
    ]
    private static let newTricks = [
        Trick(SCLiveLedgePeek, "Ledge peek", "eyes"),
        Trick(SCLiveBalance, "Tightrope", "figure.walk"),
        Trick(SCLivePounce, "Pounce", "scope"),
        Trick(SCLiveOrbit, "Orbit", "arrow.triangle.2.circlepath")
    ]
    private static let together = [
        Trick(SCLiveTag, "Tag", "arrow.left.arrow.right"),
        Trick(SCLiveChase, "Chase", "figure.run"),
        Trick(SCLiveWrestle, "Wrestle", "pawprint.fill"),
        Trick(SCLiveCuddle, "Cuddle", "heart.fill"),
        Trick(SCLiveGroom, "Groom", "sparkles"),
        Trick(SCLiveSteal, "Steal a toy", "tennisball.fill"),
        Trick(SCLiveSleepTogether, "Nap together", "moon.stars.fill"),
        Trick(SCLiveCompete, "Paw race", "flag.checkered")
    ]
    private static let solo = [
        Trick(SCLivePet, "Pet", "hand.raised.fill"), Trick(SCLiveLift, "Pick up", "arrow.up"),
        Trick(SCLiveToss, "Toss", "arrow.up.forward"), Trick(SCLiveJump, "Jump up", "macwindow"),
        Trick(SCLiveFall, "Drop down", "arrow.down"), Trick(SCLiveStartle, "Startle", "bolt.fill"),
        Trick(SCLiveMimic, "Mimic pointer", "cursorarrow"), Trick(SCLiveZoomies, "Zoomies", "wind")
    ]
    private static let rare = [
        Trick(SCLiveKnock, "Knock it off", "cat.fill"),
        Trick(SCLiveDizzy, "Tail spin", "dog.fill")
    ]
    private static let play = [
        Trick(SCLiveBed, "Cushion nap", "bed.double.fill"), Trick(SCLiveScratch, "Scratch", "pawprint.fill"),
        Trick(SCLiveEat, "Snack", "fork.knife"), Trick(SCLiveTunnel, "Through tunnel", "circle.dashed"),
        Trick(SCLiveToy, "Toy time", "tennisball.fill"), Trick(SCLiveBoxNap, "Box nap", "shippingbox.fill")
    ]

    @ViewBuilder private var tricks: some View {
        let present = room.filter(\.available)
        let actor = present.first { ($0.seat?.id.uuidString ?? $0.id) == focus } ?? present[0]
        HStack(spacing: 7) {
            AlbumPortrait(family: actor.family, face: avatar(actor), side: compact ? 28 : 33)
            title("Performing")
            Spacer()
            Picker("Performer", selection: Binding(get: { actor.slot }, set: { slot in
                if let next = present.first(where: { $0.slot == slot }) {
                    focus = next.seat?.id.uuidString ?? next.id
                }
            })) {
                ForEach(present, id: \.slot) { Text($0.name).tag($0.slot) }
            }.labelsHidden().pickerStyle(.menu).frame(maxWidth: 150)
                .accessibilityIdentifier("living.performer")
        }
        let habit = book.layout.habit(for: actor.id)
        if habit.routine == .adaptive {
            TimelineView(.periodic(from: .now, by: 60)) { time in
                if let period = LivingPeriod(hour: Calendar.current.component(.hour, from: time.date)) {
                    if let pending = habit.pending(period) {
                        note(period.title + " · One more " + pending.title.lowercased() + " trick to learn it.")
                    } else if let learned = habit.learned(period) {
                        note(period.title + " · " + actor.name + " learned a " + learned.title.lowercased() + " routine.")
                    } else {
                        note(present.count > 1 ? "Try two games together to teach a social routine."
                             : "Try two naps or snacks to teach a cozy routine.")
                    }
                }
            }
        }
        title("New in Playroom")
        if !book.layout.windows {
            option("Allow jumps and ledge tricks", icon: "macwindow", value: $book.layout.windows)
        }
        grid(Self.walls, actor, present)
        if present.count > 1 { grid(Self.newFriends, actor, present) }
        grid(Self.newTricks, actor, present)
        note("Drag the little window during a climb. Steer Pounce and Orbit by moving the pointer in the room.")
        HStack {
            title("Together")
            Spacer()
            if present.count < 2 && canInvite {
                Button { choosePet() } label: { Label("Add a friend", systemImage: "plus") }
                    .press(Press(kind: .strong, height: 26, side: 9, size: 12))
            }
        }
        if present.count > 1 {
            grid(Self.together, actor, present)
        } else {
            note(canInvite ? "Invite a second pet for Nose boop, Dance duet, High five and Leapfrog."
                 : "Invite a roommate back in Company to play together.")
        }
        title("Solo")
        grid(Self.solo, actor, present)
        title("Special moves")
        grid(Self.rare, actor, present)
        note("A cat can knock an item off a ledge. A dog can chase its tail. Invite one in Company to try its move.")
        title("Furniture")
        grid(Self.play, actor, present)
        note("A plus adds the missing item to your room. You can move it in Decor.")
    }

    private func grid(_ choices: [Trick], _ actor: RoomMember, _ present: [RoomMember]) -> some View {
        LazyVGrid(columns: [GridItem(.flexible(), spacing: 6), GridItem(.flexible())], spacing: 5) {
            ForEach(choices) { move in
                let matching = move.family == nil || move.family == actor.family
                    ? actor : present.first { $0.family == move.family }
                let target = prop(for: move)
                let add = target == nil && (move.item != nil || move.event == SCLiveKnock)
                let needsLedge = move.needsRail
                let playable = matching != nil && !(add && full) && (!needsLedge || book.layout.windows)
                Button {
                    guard let performer = matching else { return }
                    let placed = add ? place(move.item ?? .toys, ledge: move.event == SCLiveKnock) : target
                    if add && placed == nil { return }
                    if let placed { selected = placed.id }
                    perform(move.event, performer.slot, placed?.key ?? 0)
                    let hour = Calendar.current.component(.hour, from: Date())
                    changeHabit(performer) { $0.practice(move.event, at: hour) }
                } label: {
                    HStack(spacing: 6) {
                        Image(systemName: move.icon).font(.system(size: 12)).frame(width: 16)
                        Text(move.label).minimumScaleFactor(0.84)
                        Spacer(minLength: 0)
                        if add { Image(systemName: "plus").font(.system(size: 10, weight: .heavy)) }
                    }
                }
                .press(Press(height: height, side: 8, size: 12.5, wide: true))
                .disabled(!playable)
                .help(hint(move, member: matching, add: add))
                .accessibilityLabel(hint(move, member: matching, add: add))
                .accessibilityIdentifier("living.trick.\(move.id)")
            }
        }
    }

    private func prop(for move: Trick) -> PlacedItem? {
        let matches: (PlacedItem) -> Bool = { item in
            if move.event == SCLiveKnock { return item.ledge }
            return item.kind == move.item
        }
        if let item = selectedItem, matches(item) { return item }
        return book.layout.objects.first(where: matches)
    }

    private func hint(_ move: Trick, member: RoomMember?, add: Bool) -> String {
        guard let member else { return "Invite a " + (move.family?.rawValue ?? "pet") + " for " + move.label }
        if add && full { return "Remove an item in Decor to make room for this trick." }
        var text = move.label + " with " + member.name
        if book.layout.habit(for: member.id).routine == .adaptive, let style = LivingRoutine.style(of: move.event) {
            text += " · " + style.title
        }
        if add { text += " · Add " + (move.item ?? .toys).full.lowercased() }
        if !book.layout.windows && move.needsRail {
            text += " · Enable window perches"
        }
        return text
    }

    // MARK: Cursor

    // Keep all six titles legible in the narrowest controls column.
    private func trailIcon(_ kind: TrailKind) -> (symbol: String?, width: CGFloat) {
        switch kind {
        case .off: return ("circle.slash", 21)
        case .glow: return ("sun.max.fill", 25)
        case .dust: return ("sparkles", 41)
        case .paws: return ("pawprint.fill", 51)
        case .ribbon: return ("scribble", 35)
        case .shootingStar: return (nil, 64)
        }
    }

    private func clickIcon(_ kind: ClickKind) -> String {
        switch kind {
        case .off: return "circle.slash"
        case .ripple: return "dot.radiowaves.left.and.right"
        case .stars: return "star.fill"
        case .hearts: return "heart.fill"
        case .paw: return "pawprint.fill"
        }
    }

    private func options<T: Identifiable & Hashable & RawRepresentable>(
        _ label: String, values: [T], selection: Binding<T>,
        icon: @escaping (T) -> (symbol: String?, width: CGFloat)
    ) -> some View where T.RawValue == String {
        HStack(spacing: 4) {
            ForEach(values) { item in
                let picked = selection.wrappedValue == item
                let (symbol, width) = icon(item)
                Button { selection.wrappedValue = item } label: {
                    VStack(spacing: compact ? 3 : 5) {
                        if let symbol {
                            Image(systemName: symbol).font(.system(size: compact ? 14 : 17, weight: .semibold))
                        } else {
                            ShootingStarSymbol().frame(width: compact ? 23 : 28, height: compact ? 14 : 17)
                        }
                        Text(item.rawValue).minimumScaleFactor(0.77)
                            .frame(minWidth: width)
                    }
                }
                .press(Press(kind: picked ? .strong : .pale, height: compact ? 40 : 52,
                             side: width > 0 ? 3 : 4, size: width > 0 ? 11 : 11.5, wide: true))
                .accessibilityLabel(label + " · " + item.rawValue)
                .accessibilityAddTraits(picked ? .isSelected : [])
                .accessibilityIdentifier("living.\(label).\(item.rawValue)")
            }
        }
    }

    @ViewBuilder private var effects: some View {
        let original = CursorFinish()
        HStack {
            title("Pointer trail")
            Spacer()
            Button("Reset") { book.layout.cursor = original }
                .press(Press(kind: .bare, height: 24, side: 5, size: 12))
                .disabled(book.layout.cursor == original)
                .help("Reset trail, clicks and color")
        }
        options("Trail", values: TrailKind.allCases, selection: $book.layout.cursor.trail, icon: trailIcon)
        title("On click")
        options("Click", values: ClickKind.allCases, selection: $book.layout.cursor.click, icon: { (clickIcon($0), 0) })
        if !compact { rule }
        DyeRow(name: "Color", family: .pointer, tint: Binding(get: {
            book.layout.cursor.tint == original.tint ? nil : book.layout.cursor.tint
        }, set: { book.layout.cursor.tint = $0 ?? original.tint }), picked: {}, original: original.tint)
        slider(name: "Intensity", text: "\(Int((book.layout.cursor.intensity * 100).rounded()))%",
               value: $book.layout.cursor.intensity, range: 0.25...1)
        if reduceMotion { note("Pointer effects pause while Reduce Motion is on.") }
        else if !book.layout.cursor.active { note("Choose a trail or click effect, then try it in the room.") }
    }
}

private struct ShootingStarSymbol: Shape {
    func path(in rect: CGRect) -> Path {
        let h = rect.height
        var transform = CGAffineTransform(translationX: rect.maxX - h * 0.49, y: rect.midY)
            .scaledBy(x: 1, y: -1)
        let head = ShootingStarTrail.points(5, radius: h * 0.49)
        var path = Path(head.copy(using: &transform) ?? head)
        for i in 0..<2 {
            let y = rect.midY + (i == 0 ? -0.07 : 0.22) * h
            let x = rect.minX + (i == 0 ? 0 : 0.16 * h)
            path.move(to: CGPoint(x: x, y: y + 0.17 * h))
            path.addQuadCurve(to: CGPoint(x: rect.midX, y: y), control: CGPoint(x: rect.midX * 0.6, y: y - 0.2 * h))
            path.addQuadCurve(to: CGPoint(x: x, y: y + 0.17 * h), control: CGPoint(x: rect.midX * 0.6, y: y + 0.14 * h))
            path.closeSubpath()
        }
        return path
    }
}
