import ShadowCore
import SwiftUI

/// Whether anyone can see the pages. Nothing in them moves otherwise.
final class WindowActivity: ObservableObject {
    @Published var visible = false
    /// The menu panel can be shorter than its host on a small display.
    @Published var panelHeight = Double.infinity
}

extension WindowPage {
    var icon: String {
        switch self {
        case .cats: return "pawprint"
        case .play: return "tennisball"
        case .studio: return "camera.aperture"
        case .settings: return "gearshape"
        #if DEBUG || SHADOW_AUDIT
        case .sheet: return "square.grid.3x3"
        #endif
        }
    }

    var title: String {
        switch self {
        case .cats: return "Pets"
        case .play: return "Play"
        case .studio: return "Studio"
        case .settings: return "Settings"
        #if DEBUG || SHADOW_AUDIT
            case .sheet: return "Sprites"
        #endif
        }
    }
}

/// The whole app. The window shows it, and so does the panel that drops down from the menu
/// bar, with the same pages arranged for their size.
struct AppPages: View {
    enum Place { case window, panel }
    let place: Place
    @ObservedObject var album: CatAlbum
    let sounds: Soundboard
    @ObservedObject var prefs: Preferences
    @ObservedObject var activity: WindowActivity
    let transport: Transport
    var quit: () -> Void = { NSApp.terminate(nil) }
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduced
    /// The pointer is on the names of the pages, or beside them.
    @State private var atHead = false
    @State private var familyPicker: FamilyDestination?
    @State private var takingPhoto = false

    private func present(_ target: FamilyDestination?) {
        withAnimation(reduced ? nil : .easeOut(duration: 0.14)) { familyPicker = target }
    }

    /// Kept free at the top for the names of the pages, and in the panel at the bottom for
    /// Pause and Quit.
    static let head = 56.0, foot = 64.0
    static let panelWidth = 380.0
    /// The panel is as high as its page.
    static func height(_ page: WindowPage) -> Double {
        switch page {
        case .cats: return 598
        case .play: return 620
        case .studio: return 620
        case .settings: return 616
        #if DEBUG || SHADOW_AUDIT
            case .sheet: return 578
        #endif
        }
    }
    private var running: Bool {
        guard activity.visible else { return false }
        switch prefs.suspension {
        case .active, .disabled: return true
        case .game, .excluded, .ownCursor, .fullscreen, .video, .screen: return false
        }
    }
    var body: some View {
        Painted(eye: prefs.profile.theme(Look.eye(of: album.model.url)), dark: scheme == .dark) {
            Group {
                switch place {
                case .window:
                    Group {
                        if prefs.collectionOpen {
                            PetCollection(prefs: prefs, shelf: prefs.downloads, compact: false) { present(.library) }
                        } else if prefs.customizing {
                            PetStudio(prefs: prefs, model: album.model, running: running)
                                .id(prefs.incoming?.id.uuidString ?? prefs.cat + (prefs.creating ? "/new":"/edit"))
                        } else {
                            window
                        }
                    }
                    .modifier(FileDropArea(prefs:prefs))
                case .panel:
                    if prefs.collectionOpen {
                        PetCollection(prefs: prefs, shelf: prefs.downloads, compact: true) { present(.library) }
                            .frame(width: Self.panelWidth, height: min(activity.panelHeight, Self.height(.cats)))
                    } else { panel }
                }
            }
            .opacity(takingPhoto ? 0 : 1)
            .disabled(takingPhoto)
            .allowsHitTesting(!takingPhoto)
            .accessibilityHidden(takingPhoto)
            .overlay {
                if takingPhoto {
                    PhotoStudio(prefs:prefs,album:album,compact:place == .panel,running:running) { takingPhoto = false }
                }
            }
            .disabled(familyPicker != nil)
            .accessibilityHidden(familyPicker != nil)
            .allowsHitTesting(familyPicker == nil)
            .overlayPreferenceValue(FamilyAnchor.self) { anchor in
                if let anchor, let familyPicker {
                    GeometryReader { g in
                        let visible = CGSize(width: g.size.width, height: min(g.size.height, activity.panelHeight))
                        let layout = FamilyLayout(size: visible, button: g[anchor], destination: familyPicker)
                        FamilyPicker(destination: familyPicker, layout: layout, prefs: prefs,
                                     shelf: prefs.downloads) { present(nil) }
                    }
                    .transition(.opacity)
                }
            }
            .onChange(of: activity.visible) { _, visible in if !visible { familyPicker = nil; if place == .panel { takingPhoto = false } } }
            .onChange(of: prefs.page) { _, _ in familyPicker = nil; takingPhoto = false }
            .onChange(of: prefs.customizing) { _, _ in familyPicker = nil }
            .onChange(of: prefs.collectionOpen) { _, _ in familyPicker = nil }
            .onContinuousHover { at in
                var there = false
                if case .active(let p) = at { there = p.y < Self.head }
                if there != atHead { atHead = there }
            }
            // Only the colours take their time. Names and places are new at once.
            .transaction(value: album.model.url) { $0.animation = nil }
        }
        .animation(reduced ? nil : .easeInOut(duration: 0.3), value: album.model.url)
    }
    @ViewBuilder private var page: some View {
        switch prefs.page {
        case .cats:
            CatsPage(place: place, prefs: prefs, album: album, sounds: sounds,
                     running: running && familyPicker == nil) { present(.pets) }
        case .play:
            PlayField(
                place: place, prefs: prefs, album: album, sounds: sounds, running: running,
                atHead: atHead, switched: $prefs.playInverted, volume: $prefs.effectVolume)
        case .studio:
            LivingStudio(prefs:prefs,album:album,book:prefs.living,sounds:sounds,
                         compact:place == .panel,running:running && !takingPhoto) { takingPhoto = true }
        case .settings:
            CompanionSettings(place: place, prefs: prefs, album: album, sounds: sounds, running: running)
        #if DEBUG || SHADOW_AUDIT
            case .sheet: Inspector(place: place, album: album, player: transport, running: running)
        #endif
        }
    }
    private var window: some View {
        ZStack(alignment: .top) {
            page
            HStack(spacing: 0) {
                // The other pages have their own Pause control.
                if prefs.page == .play { PauseButton(prefs: prefs, height: 38) }
                Spacer(minLength: 12)
                PageNames(page: $prefs.page)
            }
            .padding(.leading, 98).padding(.trailing, 20).frame(height: Self.head)
            .accessibilitySortPriority(3)
            .lightSwitched(prefs.playInverted && prefs.page == .play)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
    private var panel: some View {
        ZStack {
            page
            VStack(spacing: 0) {
                PageNames(page: $prefs.page, wide: true).padding(.horizontal, 12).padding(.top, 14)
                    .accessibilitySortPriority(3)
                    .lightSwitched(prefs.playInverted && prefs.page == .play)
                Spacer(minLength: 0)
                HStack(spacing: 10) {
                    PauseButton(prefs: prefs, height: 46, wide: true)
                    Button("Quit", action: quit).press(.pale(46, wide: true)).accessibilityLabel(
                        "Quit Shadow")
                }.padding(.horizontal, 18).padding(.bottom, 18)
            }
        }
        .frame(width: Self.panelWidth, height: prefs.page == .studio ? min(activity.panelHeight, Self.height(.studio)) : Self.height(prefs.page))
    }
}

private struct PageNames: View {
    @ObservedObject private var updates = ShadowUpdates.shared
    @Binding var page: WindowPage
    var wide = false
    @Environment(\.look) private var look
    var body: some View {
        let ready = updates.available != nil
        Choice(name: "Pages", items: WindowPage.allCases, chosen: $page, gap: 3, words: {
            $0 == .settings && ready ? "Settings, update available" : $0.title
        }) { item, chosen, lit, focused in
            HStack(spacing: wide ? 4:6) {
                Image(systemName: item == .settings && ready ? "arrow.down.circle.fill" : item.icon)
                    .symbolVariant(chosen ? .fill : .none)
                    .font(.system(size: wide ? 12:14, weight: .semibold))
                Text(item.title).font(.round(wide ? 13.5:15, .bold)).lineLimit(1).minimumScaleFactor(0.84)
            }
            .foregroundStyle(chosen ? look.onStrong : look.ink)
            .padding(.horizontal, wide ? 0 : 13)
            .frame(maxWidth: wide ? .infinity : nil).frame(height: 34)
            .background(chosen ? look.strong : lit ? look.paleLit : .clear,
                        in: RoundedRectangle(cornerRadius: 12, style: .continuous))
            .overlay(FocusRing(on: focused, corner: 12, gap: 0))
        }
        .padding(4)
        .background(look.card, in: RoundedRectangle(cornerRadius: 16, style: .continuous))
        .overlay {
            RoundedRectangle(cornerRadius: 16, style: .continuous)
                .strokeBorder(look.ink.opacity(0.09), lineWidth: 0.75)
                .allowsHitTesting(false)
        }
    }
}

struct PauseButton: View {
    @ObservedObject var prefs: Preferences
    var quiet = false
    var height = 52.0
    var wide = false
    var body: some View {
        Button {
            prefs.enabled.toggle()
        } label: {
            HStack(spacing: 9) {
                Image(systemName: prefs.enabled ? "pause.fill" : "play.fill").font(
                    .system(size: 15, weight: .bold))
                Text(prefs.enabled ? "Pause" : "Resume")
            }
        }
        .press(quiet && prefs.enabled ? Press(height: height, side: 16, size: 16, wide: wide) : .strong(height, wide: wide))
        .help(prefs.enabled ? "Gives you the normal arrow back" : "\(prefs.displayName) comes back to the desktop")
        .accessibilityLabel((prefs.enabled ? "Pause " : "Resume ") + prefs.displayName)
    }
}

// ---- The cat on a page -----------------------------------------------------------------------

private struct StillCatKey: EnvironmentKey {
    static let defaultValue: ((Playground) -> AnyView)? = nil
}
extension EnvironmentValues {
    /// The graphics chip draws the live view, and a picture taken of a page leaves it out. Who
    /// takes one can put something still in its place.
    var stillCat: ((Playground) -> AnyView)? {
        get { self[StillCatKey.self] }
        set { self[StillCatKey.self] = newValue }
    }
}
struct LiveCat: View {
    let ground: Playground
    @Environment(\.stillCat) private var still
    var body: some View { if let still { still(ground) } else { ground } }
}
/// How he stands on show, measured from his forepaws in parts of his size.
enum Stance {
    /// The middle of him, tail and all, lies this far to the right.
    static let middle = 0.33
}

// ---- Who is on the desktop, large, and everyone else -------------------------------------------

struct CatsPage: View {
    let place: AppPages.Place
    @ObservedObject var prefs: Preferences
    let album: CatAlbum
    let sounds: Soundboard
    let running: Bool
    let showFamilies: () -> Void
    @State private var beingPetted = false
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced

    /// Where everything goes, for a page of this size.
    struct Plan {
        let size: CGSize
        /// Stable region shared by the window seat, pet, and gesture tests.
        var moon: CGRect
        var cat: Double
        var paws: CGPoint
        /// The name: how large, where it begins, and how much room there is.
        var type: Double
        var left: Double
        var words: Double
        /// The rest only grows with a very large window.
        var grown = 1.0
        var stacked = false
        init(window size: CGSize) {
            self.size = size
            if size.height >= 736 && size.height >= size.width * 0.94 {
                // A narrow desktop split has room below the name. Center the
                // stage there and keep the portraits above the bottom edge.
                stacked = true
                let k = min(2.45, (size.height - 335) / 490, size.width / 548)
                let r = 216 * k
                let middle = CGPoint(x: size.width / 2, y: size.height / 2 - 22)
                moon = CGRect(x: middle.x - r, y: middle.y - r, width: 2 * r, height: 2 * r)
                cat = 278 * k
                paws = CGPoint(x: middle.x - 10 * k - Stance.middle * cat, y: middle.y + 158 * k)
                type = min(76, size.width * 0.072)
                left = 36
                words = size.width - 2 * left
                return
            }
            let k = min(3, max(0.8, min(size.width / 862, size.height / 541)))
            grown = max(1, k / 1.25)
            let r = 216 * k
            let middle = CGPoint(x: size.width - 211 * k, y: size.height / 2 + 25 * k)
            moon = CGRect(x: middle.x - r, y: middle.y - r, width: 2 * r, height: 2 * r)
            cat = 278 * k
            // A little to the left, as his tail takes up less room than his head.
            paws = CGPoint(x: middle.x - 12 * k - Stance.middle * cat, y: middle.y + 158 * k)
            type = 88 * k
            left = 36
            words = moon.minX - left - 6
        }
        init(panel size: CGSize, twoRows: Bool = false) {
            self.size = size
            // Keep the family chooser still when switching between a short
            // list of pets and a long one with two rows of portraits.
            let diameter = 192.0
            moon = CGRect(x: 190 - diameter / 2, y: 148, width: diameter, height: diameter)
            cat = 147
            paws = CGPoint(x: moon.midX - Stance.middle * cat, y: moon.maxY - 14)
            type = 43
            left = 22
            words = size.width - 2 * left
        }
        func framing(_ id: String, outfit: PetFinish.Wardrobe, meme: PetMeme? = nil) -> Self {
            // Some tails wag out behind the pet. Leave space for the whole arc.
            var plan = self
            var room: Double
            switch id {
            case "Imported": room = 0.72
            case "Hazel", "Pecan", "Soot", "Stripe", "Petal", "Mallow": room = 0.80
            case "Timber", "Tundra", "Nova", "Reed", "Ripple", "Marsh", "Dusk", "Taffy", "Smudge",
                 "Sorrel", "Russet", "Copper", "Brie", "Comet", "Auburn", "Velvet", "Olive": room = 0.89
            case "Frankie", "Pretzel", "Schnitzel": room = 0.82
            case "Brook", "Kelp", "Skipper", "Flynn", "Onyx", "Kodiak": room = 0.84
            case "Noodle", "Pearl", "Churro": room = 0.79
            case "Biscuit", "Skye": room = 0.91
            case "Sunny", "Ranger", "Dash", "Fifi": room = 0.825
            case "Ember", "Frost", "Cinder", "Sage", "Birch", "Rowan", "Cloud", "Clover", "Button",
                 "Freckles", "Truffle", "Thistle", "Bandit", "Nutmeg", "Ash": room = 0.85
            case "Dune", "Radar", "Jun", "Cedar", "Saffron": room = 0.805
            case "Pip": room = 0.92
            case "Yuzu", "Maple": room = 0.94
            case "Pepper", "Miso", "Dumpling", "Pebble": room = 0.87
            case "Mochi", "Bruno", "Chai", "Mango", "Poppy", "Atlas": room = 0.91
            default: room = 1
            }
            if outfit.tail == .plume || outfit.tail == .brush {
                room = min(room, 0.86)
                // Shift a wide tail inward when the stage reaches the edge,
                // leaving its tip visible through the whole wag.
                if moon.maxX > size.width { plan.paws.x -= cat * 0.064 }
            }
            if outfit.hat != .none || outfit.ears == .tall { room = min(room, 0.96) }
            if let meme {
                switch meme {
                case .gnarp, .geeble, .huh, .bonk, .magic, .pancake, .sushi, .fierce, .lantern, .sleuth: room = min(room, 0.78)
                default: room = min(room, 0.857)
                }
            }
            plan.cat *= room
            plan.paws.y -= (cat - plan.cat) * 0.18
            plan.paws.x += (cat - plan.cat) * 0.145
            // Bounds from the complete wag and reaction cycle, measured from
            // the forepaws. Fit once, so the page stays still through a wag.
            let reach: Double
            switch id {
            case "Jun", "Cedar", "Saffron": reach = 1.16
            case "Bandit", "Nutmeg", "Ash", "Sage", "Birch", "Radar", "Rowan": reach = 1.065
            case "Sunny", "Dash", "Fifi", "Ranger", "Cinder", "Frost", "Ember", "Dune": reach = 1.04
            case "Miso", "Pepper", "Dumpling", "Pebble": reach = 0.988
            case "Bruno", "Atlas", "Mango", "Chai", "Poppy", "Mochi": reach = 0.956
            case "Frankie", "Pretzel", "Schnitzel": reach = 0.935
            case "Biscuit", "Skye": reach = 0.84
            case "Brook", "Kelp", "Skipper", "Flynn", "Onyx", "Kodiak": reach = 1.02
            case "Noodle", "Pearl", "Churro": reach = 1.11
            case "Hazel", "Pecan", "Soot", "Stripe", "Petal", "Mallow": reach = 1.10
            default: reach = CatModel.grove[id] != nil ? 1.09 : 0.88
            }
            let extra = outfit.tail == .plume || outfit.tail == .brush ? 0.041 : 0
            plan.paws.x = min(plan.paws.x, size.width - 10 * grown - (reach + extra) * plan.cat)
            return plan
        }
    }
    var body: some View {
        GeometryReader { g in
            let size = CGSize(width: max(1, g.size.width), height: max(1, g.size.height))
            let plan = (place == .window ? Plan(window: size) : Plan(panel: size, twoRows: twoRows))
                .framing(album.model.imported == nil ? prefs.base : "Imported", outfit: album.model.appearance.wardrobe,
                         meme: album.model.setSilhouette)
            ZStack(alignment: .topLeading) {
                let zoom = place == .window ? plan.moon.width / 432 : 0.50
                let base = place == .window ? plan.moon.midY + 158 * zoom : 326
                PetRoom(space: place == .window && !plan.stacked ? .home : .panel, look: look, scene: prefs.playScene,
                        center: CGPoint(x: plan.moon.midX, y: base), scale: zoom).equatable()
                title(plan, texts: true)
                LiveCat(
                    ground: Playground(
                        album: album, sounds: sounds, options: prefs.options, audible: prefs.sound,
                        running: running,
                        command: nil, reducedMotion: reduced, pointerMode: prefs.pointerMode,
                        reaction: { action in beingPetted = action == .purr },
                        portrait: CatPortrait(
                            size: plan.cat,
                            paws: UnitPoint(x: plan.paws.x / size.width, y: plan.paws.y / size.height),
                            asleep: !prefs.enabled, canPet: true, favorite:prefs.profile.welcome),
                        outline: false))
                title(plan, texts: false)
                if place == .panel {
                    customize(icon: true).position(x: plan.size.width - 43, y: 99)
                }
                faces(plan)
            }
        }
        .clipped()
        .onChange(of: prefs.cat) { _, _ in beingPetted = false }
        .onChange(of: running) { _, on in if !on { beingPetted = false } }
    }
    /// The words lie under the cat, and what can be pressed over him. Both keep their places.
    @ViewBuilder private func title(_ plan: Plan, texts: Bool) -> some View {
        let window = place == .window
        let layout = plan.stacked ? AnyLayout(HStackLayout(spacing: 14))
                                  : AnyLayout(VStackLayout(alignment: .leading, spacing: 0))
        layout {
            VStack(alignment: .leading, spacing: 0) {
                Text.tight(prefs.displayName, by: 0.028 * plan.type).font(.round(plan.type, .heavy))
                    .foregroundStyle(look.dark ? look.strong : look.ink)
                    .lineLimit(1).minimumScaleFactor(0.22).accessibilityAddTraits(.isHeader)
                    .padding(.trailing, window ? 0 : 53)
                Text(status).font(.round(window ? 18 * plan.grown : 15)).foregroundStyle(look.ink)
                    .lineLimit(1).minimumScaleFactor(0.7).padding(.leading, window ? 6 : 3)
                    .padding(.trailing, window ? 0 : 48)
            }.opacity(texts ? 1 : 0).accessibilityHidden(!texts)
            if plan.stacked { Spacer(minLength: 2) }
            if window {
                HStack(spacing: plan.words < 385 ? 7 : 10) {
                    customize(icon: false, compact: plan.words < 385)
                    PauseButton(prefs: prefs, quiet: true, height: 44)
                    Button { PetExchange.choose(prefs) } label: {
                        Image(systemName:"tray.and.arrow.down")
                    }
                    .press(.disc(44,size:17)).accessibilityLabel("Import pet")
                    .keyboardShortcut("o",modifiers:.command)
                    .help("Import a Shadow pet, GLB or OBJ")
                }.fixedSize().padding(.top, plan.stacked ? 0 : 24 * plan.grown).padding(.leading, 4)
                    .opacity(texts ? 0 : 1).disabled(texts).accessibilityHidden(texts)
            }
        }
        .frame(width: plan.words, alignment: .leading)
        .frame(height: plan.stacked ? 108 : window ? plan.size.height * 0.788 : 84)
        .padding(.leading, plan.left - 2).padding(.top, !window || plan.stacked ? 53 : 0)
        .allowsHitTesting(!texts)
    }
    private var status: String {
        if beingPetted && prefs.enabled { return prefs.movement.affection }
        if let design = prefs.profile.finish.look { return design.title + "  ·  " + prefs.status }
        if prefs.profile.fit != nil { return "Moves like " + prefs.movement.withArticle + "  ·  " + prefs.status }
        if prefs.profile.template != nil { return "Custom " + prefs.family.rawValue + "  ·  " + prefs.status }
        if let breed = CatModel.breeds[prefs.cat] { return breed + "  ·  " + prefs.status }
        return prefs.status
    }
    private var petCount: Int { Faces.count(in: prefs.family) + prefs.designs(in: prefs.family).count }
    private var twoRows: Bool { petCount > (place == .panel ? 6 : 11) }
    private func customize(icon: Bool, compact: Bool = false) -> some View {
        Button { prefs.customize() } label: {
            HStack(spacing: 8) {
                if !compact || icon { Image(systemName: "slider.horizontal.3") }
                if !icon { Text("Customize") }
            }
        }
        .press(icon ? .disc(42) : Press(kind: prefs.enabled ? .strong : .pale, height: 44, side: compact ? 16 : 18, size: 16))
        .accessibilityLabel("Customize").help("Customize " + prefs.displayName)
    }
    /// Keep the portraits out of the illustrated stage, even with a large family.
    private func room(_ plan: Plan) -> Double {
        guard place == .window else { return plan.size.width - 2 * 18 }
        return plan.stacked ? min(740, plan.words) : min(554 * plan.grown, plan.words + 8)
    }
    @ViewBuilder private func faces(_ plan: Plan) -> some View {
        let window = place == .window
        let centered = !window || plan.stacked
        let y = window ? plan.size.height - (plan.stacked && twoRows ? 76 : 62 * plan.grown) : 474
        let shortRow = Faces.count(in: prefs.family) < 6
        let gap = window ? (shortRow ? 9 : plan.size.width < 818 ? 4.0 : 5.5) * plan.grown : (petCount > 16 ? 3 : petCount > 12 ? 4 : 7)
        // The add button stays fixed when the faces need to scroll.
        let sides: ClosedRange<Double> = window
            ? 28...((twoRows ? (plan.stacked ? 51 : 39) : 58) * plan.grown)
            : twoRows ? 28...43 : 43...58
        let room = room(plan)
        let width = min(window ? min(399.0, max(plan.words, 300)) : 344.0, room)
        HStack(spacing:7) {
            FamilyButton(family: prefs.family, supply: prefs.downloads.supply, action: showFamilies)
            Button {prefs.browse()} label:{
                Label(prefs.restoreID == nil ? "Pet library" : "Restore pet",systemImage:"square.grid.2x2.fill")
                    .lineLimit(1).minimumScaleFactor(0.8)
            }.press(Press(height:40,side:12,size:15,weight:.bold,wide:true))
             .help("Browse pets, install new companions and manage favorites")
        }.frame(width:width)
            .position(x: centered ? plan.size.width / 2 : plan.left + width / 2,
                      y: window ? y - (twoRows ? (plan.stacked ? 96 : 82) : 72) * plan.grown : 389)
        Faces(
            prefs: prefs, sides: sides, gap: gap, room: room, twoRows: twoRows
        )
        .frame(width: room, alignment: centered ? .center : .leading)
        .position(x: centered ? plan.size.width / 2 : plan.left + room / 2, y: y)
    }
}

/// Everyone there is. With more of them than there is room for, the row scrolls. With only
/// one there is no choice.
struct Faces: View {
    @ObservedObject var prefs: Preferences
    /// How large one may be. They get smaller before the row starts to scroll.
    let sides: ClosedRange<Double>
    let gap: Double
    let room: Double
    let twoRows: Bool
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    private struct Cat {
        let name: String
        let face: NSImage?
        let eye: SIMD3<Double>
    }
    private static var catalog: [Cat] {
        let models = CatModel.files()
        if cachedFiles != models {
            cachedFiles = models
            cachedCatalog = models.map { Cat(name:CatModel.name($0),face:CatModel.face($0),eye:Look.eye(of:$0)) }
        }
        return cachedCatalog
    }
    private static var cachedFiles: [URL] = []
    private static var cachedCatalog: [Cat] = []
    static var families: [PetSpecies] { PetSpecies.allCases.filter { count(in: $0) > 0 } }
    static func example(_ family: PetSpecies) -> NSImage? {
        catalog.first { $0.name == family.favorite }?.face ?? PetSupply.shared.face(family.favorite)
    }
    static func count(in family: PetSpecies) -> Int {
        catalog.filter { CatModel.family(named: $0.name) == family }.count
    }
    /// Around them, for the ring of the chosen one.
    private static let edge = 6.0
    /// How large each of so many is. If they can't all be seen, the last one is cut in half, so
    /// that it is plain there are more.
    static func side(of n: Int, room: Double, gap: Double, sides: ClosedRange<Double>) -> Double {
        let all = (room + gap) / Double(n) - gap
        if all >= sides.lowerBound { return min(all, sides.upperBound) }
        return (room + gap) / (((room + gap) / (sides.lowerBound + gap)).rounded(.down) - 0.5) - gap
    }
    private var pets: [Cat] {
        let originals = Self.catalog.filter { CatModel.family(named: $0.name) == prefs.family }
        return originals + prefs.designs(in: prefs.family).compactMap { id in
            let base = prefs.profile(for: id).template
            guard let pet = Self.catalog.first(where: { $0.name == base }) else { return nil }
            return Cat(name: id, face: pet.face, eye: pet.eye)
        }
    }
    var body: some View {
        let group = pets
        if !group.isEmpty {
            let count = twoRows ? (group.count + 1) / 2 : group.count
            let side = Self.side(of: count + 1, room: room, gap: gap, sides: sides)
            HStack(spacing: gap) {
                selector(group, count: count, side: side)
                Button(action: prefs.createPet) {
                    Image(systemName: "plus")
                        .font(.system(size: side * 0.45, weight: .bold, design: .rounded))
                        .foregroundStyle(look.ink).frame(width: side, height: side)
                        .background(Circle().fill(look.pale))
                        .overlay(Circle().strokeBorder(look.ink.opacity(0.42), style: StrokeStyle(lineWidth: 1.5, dash: [4, 3])))
                        .contentShape(Circle())
                }
                .buttonStyle(.plain).help(prefs.makeTitle).accessibilityLabel(prefs.makeTitle)
            }
        }
    }
    private func selector(_ group: [Cat], count: Int, side: Double) -> some View {
        let wide = Double(count) * (side + gap) - gap + 2 * Self.edge
        return
            ScrollViewReader { reader in
                ScrollView(.horizontal, showsIndicators: false) {
                    Choice(
                        name: prefs.family.title, items: group.map(\.name), chosen: $prefs.cat,
                        gap: gap, columns: twoRows ? count : nil, words: { prefs.label(for: $0) },
                        help: { prefs.label(for: $0) }
                    ) {
                        name, chosen, lit, focused in
                        if let pet = group.first(where: { $0.name == name }) {
                            face(pet, side, chosen, lit, focused).id(name)
                        }
                    }.padding(Self.edge)
                }
                .scrollBounceBehavior(.basedOnSize, axes: .horizontal)
                .frame(maxWidth: wide).frame(height: (twoRows ? 2 * side + gap : side) + 2 * Self.edge)
                .onAppear { reader.scrollTo(prefs.cat, anchor: .center) }
                .onChange(of: prefs.cat) { _, now in
                    withAnimation(reduced ? nil : .easeOut(duration: 0.2)) {
                        reader.scrollTo(now, anchor: .center)
                    }
                }
            }
            .padding(.horizontal, -Self.edge)
    }
    private func face(_ one: Cat, _ side: Double, _ chosen: Bool, _ lit: Bool, _ focused: Bool) -> some View
    {
        Group {
            if let face = prefs.thumbnail(for: one.name) ?? one.face {
                Image(nsImage: face).resizable().interpolation(.high).offset(y: side * 0.08)
            } else {
                Image(systemName: "pawprint.fill").font(.system(size: side * 0.4)).foregroundStyle(
                    Look.tone(Look.soot))
            }
        }
        .frame(width: side * 0.84, height: side * 0.84).frame(width: side, height: side)
        .background(chosen ? look.pale : Look.tone(prefs.profile(for: one.name).theme(one.eye))).clipShape(Circle())
        .overlay(
            Circle().strokeBorder(
                chosen ? look.strong : look.ink.opacity(lit ? 0.75 : look.dark ? 0 : 0.10),
                lineWidth: chosen ? 3.5 : lit ? 2.5 : 1)
        )
        .overlay(FocusRing(on: focused, gap: 0.5))
    }
}
