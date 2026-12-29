import SwiftUI
import ShadowCore

/// Built from mixable wardrobe pieces. A palette never supplies a costume reaction.
struct HearthOutfit: Identifiable {
    let id, symbol: String
    let hat: PetFinish.Hat
    let clothing: PetFinish.Clothes
    let prop: PetFinish.Back
    let hatDye, jacket, trim: UInt32

    init(_ title: String, _ symbol: String, _ hat: PetFinish.Hat, _ clothing: PetFinish.Clothes,
         _ prop: PetFinish.Back, _ hatDye: UInt32, _ jacket: UInt32, _ trim: UInt32) {
        id = title
        self.symbol = symbol
        self.hat = hat
        self.clothing = clothing
        self.prop = prop
        self.hatDye = hatDye
        self.jacket = jacket
        self.trim = trim
    }

    static let all = [
        Self("Jam jar","leaf.fill",.berry,.check,.none,0xd93a4c,0xcb4752,0xffdfad),
        Self("Cloud nine","cloud.fill",.halo,.knit,.angel,0xf7b740,0x7caad4,0xb7e9ff),
        Self("Moss trail","mountain.2.fill",.trail,.explorer,.pack,0x956443,0x377760,0xbdefae),
        Self("Moonbeam","moon.stars.fill",.wizard,.stars,.bear,0x6654b9,0x352f80,0xe1ccff),
        Self("Duck pond","drop.fill",.duck,.rain,.none,0xffc742,0x308b98,0xffd96b),
        Self("Good sport","baseball.fill",.cap,.varsity,.none,0x267287,0xc24e39,0x8ee6ea),
        Self("Honeycomb","sun.max.fill",.daisy,.bee,.bee,0xfff6d3,0xffb635,0xffdc76),
        Self("Rose café","cup.and.saucer.fill",.beret,.cafe,.bouquet,0xbf536a,0x672a41,0xf3adbe),
        Self("Deep space","sparkles",.planet,.comet,.rocket,0x76d4ef,0x214d98,0x7edbff),
        Self("Bookshop","book.fill",.sprout,.argyle,.none,0xa7d460,0x9c6343,0xd4f597),
        Self("Captain","sailboat.fill",.sailor,.sailor,.none,0xf3efd9,0x365794,0xffc477),
        Self("First snow","snowflake",.beanie,.quilt,.snow,0xbe4241,0x457bab,0xa3dffa)
    ]
    func look(for prefs: Preferences) -> SavedLook {
        var f = prefs.profile.finish
        f.wearMeme(nil)
        f.wear = .none
        var w = f.wardrobe
        w.hat = hat
        w.hatTint = hatDye
        w.clothes = clothing
        w.clothTint = jacket
        w.back = prop
        w.glasses = id == "Bookshop" ? .scholar : .none
        w.backTint = nil
        w.eyeTint = nil
        f.wardrobe = w
        return SavedLook(pet:prefs.cat,base:prefs.base,name:id,finish:f,accent:trim)
    }
}

struct StudioLooks: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var album: CatAlbum
    @ObservedObject var life: StudioLife
    let compact: Bool
    @Environment(\.look) private var look
    @State private var draft = ""
    @State private var prior: SavedLook?
    @State private var issue: String?
    @FocusState private var naming: Bool
    private var items: [SavedLook] { life.looks(prefs.cat,prefs.base) }
    private func wear(_ new: SavedLook) {
        let previous = SavedLook(pet:prefs.cat,base:prefs.base,name:"Previous",
                                finish:prefs.profile.finish,accent:prefs.profile.accent)
        guard new.finish != previous.finish || new.accent != previous.accent else { return }
        if prefs.wearLook(new,model:album.model) {
            prior = previous
            issue = nil
        } else { issue = "This look needs its original pet." }
    }
    private func save() {
        guard !PetProfile.cleanName(draft).isEmpty else { return }
        guard life.save(draft, for:prefs) else { issue = "Remove a saved look to make room."; return }
        issue = nil
        draft = ""
        naming = false
    }
    var body: some View {
        HStack {
            Text("Lookbook").font(.round(compact ? 20:24,.heavy))
            Spacer()
            if let prior {
                Button("Undo look") {
                    wear(prior)
                    if issue == nil { self.prior = nil }
                }.press(.pill(size:13))
            }
        }
        Text("Save \(prefs.displayName)’s colors and outfit together.")
            .font(.round(14,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        HStack {
            TextField("Name this look",text:$draft).textFieldStyle(.plain)
                .padding(.horizontal,12).frame(height:37)
                .font(.round(14,.semibold)).focused($naming)
                .background(look.pale,in:RoundedRectangle(cornerRadius:11))
                .overlay(FocusRing(on:naming,corner:11,gap:0))
                .onChange(of:draft) {_,v in draft = PetProfile.limited(v)}
                .onSubmit { save() }
            Button("Save") { save() }.press(Press(kind:.strong,height:37,side:14,size:14))
                .disabled(life.locked || PetProfile.cleanName(draft).isEmpty || items.count >= StudioLife.limit)
        }
        if let issue { Text(issue).font(.round(13,.medium)) }
        if life.locked || items.count >= StudioLife.limit {
            Text(life.locked ? "Saved looks could not be read. The originals are safe." : "18 of 18 looks saved. Remove one to make room.")
                .font(.round(13,.medium)).foregroundStyle(look.soft)
        }
        if let deleted = life.deleted, deleted.pet == prefs.cat, deleted.base == prefs.base {
            Button { life.undo() } label: { Label("Restore “\(deleted.name)”",systemImage:"arrow.uturn.backward") }
                .press(.pill(size:13)).disabled(items.count >= StudioLife.limit)
        }
        ForEach(items) { item in
            HStack {
                Button {
                    wear(item)
                } label: {
                    HStack(spacing:8) {
                        Circle().fill(item.dye).frame(width:17,height:17)
                        Text(item.name).lineLimit(1)
                        Spacer()
                        if item.finish==prefs.profile.finish && item.accent==prefs.profile.accent {
                            Image(systemName:"checkmark")
                        }
                    }
                }.press(Press(height:36,side:12,size:14,wide:true))
                Button { life.remove(item) } label: { Image(systemName:"trash") }
                    .press(.disc(34,size:13)).accessibilityLabel("Remove "+item.name)
            }
        }
        Text("Try a collection").font(.round(17,.bold))
        LazyVGrid(columns:[GridItem(.flexible()),GridItem(.flexible())],spacing:7) {
            ForEach(HearthOutfit.all) { recipe in
                let item = recipe.look(for:prefs)
                Button { wear(item) } label: {
                    HStack(spacing:6) {
                        Image(systemName:recipe.symbol).font(.system(size:13,weight:.bold))
                            .foregroundStyle(.white).shadow(color:.black.opacity(0.4),radius:1)
                            .frame(width:29,height:29)
                            .background(LinearGradient(colors:[Look.tone(SIMD3<Double>(PetFinish.rgb(recipe.hatDye))),
                                    Look.tone(SIMD3<Double>(PetFinish.rgb(recipe.jacket)))],
                                    startPoint:.topLeading,endPoint:.bottomTrailing),in:Circle())
                        Text(recipe.id).minimumScaleFactor(0.73)
                        Spacer(minLength:0)
                    }
                }.press(Press(kind:item.finish==prefs.profile.finish && item.accent==prefs.profile.accent ? .strong:.pale,
                              height:42,side:7,size:13.5,wide:true))
                    .help(recipe.hat.rawValue+" · "+recipe.clothing.rawValue)
            }
        }
        Button { prefs.customize() } label: { Label("Edit in Customize",systemImage:"slider.horizontal.3") }
            .press(.pale(38,wide:true))
    }
}

struct DeskInk: Identifiable {
    let id: String
    let shape: CursorShape
    let inner, outline, outer: UInt32
    let effect: CursorDetails.Click
    static let all = [
        Self(id:"Toffee", shape:.paw,inner:0xffbb60,outline:0x492137,outer:0xfff6d6,effect:.wave),
        Self(id:"Moonstone",shape:.star,inner:0xb49dff,outline:0x231a52,outer:0xd7f6ff,effect:.star),
        Self(id:"Berry",shape:.heart,inner:0xff5583,outline:0x591536,outer:0xffe5eb,effect:.heart),
        Self(id:"Clover",shape:.petal,inner:0x80e6a1,outline:0x173822,outer:0xfffedd,effect:.wave),
        Self(id:"Glacier",shape:.lozenge,inner:0x7ed8ff,outline:0x182846,outer:0xf7fcff,effect:.star),
        Self(id:"Coffee",shape:.circle,inner:0xffefcd,outline:0x3b2020,outer:0xe69055,effect:.off)
    ]
    func apply(_ source: DotStyle) -> DotStyle {
        var d = source
        d.inner=inner
        d.outline=outline
        d.outer=outer
        d.details.shape=shape
        d.details.click=effect
        return d
    }
}

struct StudioDesk: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var life: StudioLife
    @Environment(\.look) private var look
    @State private var prior: DotStyle?
    @Environment(\.accessibilityReduceMotion) private var reduced
    var body: some View {
        if life.roomPreview {
            Label("Preview only. Your desktop pet and pointer stay as they are.",systemImage:"house.fill")
                .font(.round(13,.semibold)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }
        HStack {
            Text("Cursor colors").font(.round(19,.bold))
            Spacer()
            if let prior {
                Button("Undo") { prefs.dotStyle = prior; self.prior = nil }.press(.pill(size:13))
            }
        }
        LazyVGrid(columns:Array(repeating:GridItem(.flexible(),spacing:6), count:3),spacing:6) {
            ForEach(DeskInk.all) { ink in
                let style = ink.apply(prefs.dotStyle)
                Button { if style != prefs.dotStyle { prior = prefs.dotStyle; prefs.dotStyle = style } } label: {
                    HStack(spacing:5) {
                        if let thumb = ink.shape.image(style,pixels:64) {
                            Image(decorative:thumb,scale:3).resizable().frame(width:21,height:21)
                        }
                        Text(ink.id).minimumScaleFactor(0.69)
                    }
                }.press(Press(kind:style==prefs.dotStyle ? .strong:.pale,height:39,side:4,size:13,wide:true))
                .accessibilityLabel(ink.id + " cursor")
            }
        }
        Toggle("Occasional "+StudioTrick(id:life.favorite).name.lowercased(),isOn:$life.occasional)
            .toggleStyle(.switch).font(.round(15,.bold))
            .disabled(reduced || !prefs.tricks)
        Text(reduced ? "Automatic tricks and visits pause with Reduce Motion." :
             !prefs.tricks ? "Enable idle tricks in Settings first." :
             "When the pointer rests, your pet can perform a favorite trick. Paused during games, typing and focus time.")
            .foregroundStyle(look.soft).font(.round(13,.medium)).fixedSize(horizontal:false,vertical:true)
        HStack {
            Text("Visits from favorites").font(.round(17,.bold))
            Spacer()
            Text("\(prefs.visitingPets.count) ready").font(.round(13,.bold)).foregroundStyle(look.soft)
        }
        Text(life.roomPreview ? "Heart two installed pets. They’ll take turns in the room while the window is in the background." :
             "Take turns on the desktop. Heart at least two installed pets in the library.")
            .foregroundStyle(look.soft).font(.round(13,.medium)).fixedSize(horizontal:false,vertical:true)
        HStack(spacing:5) {
            ForEach(StudioLife.intervals,id:\.self) { n in
                Button(n == 0 ? "Off":"\(n)m") { life.rotation = n }
                    .press(Press(kind:n==life.rotation ? .strong:.pale,height:33,side:4,size:13,wide:true))
                    .disabled(n != 0 && (reduced || prefs.visitingPets.count < 2))
                    .accessibilityLabel(n==0 ? "Stop visits":"Switch every \(n) minutes")
            }
        }
        HStack {
            Button("Pet library") { prefs.browse() }.press(Press(height:36,side:8,size:14,wide:true))
            Button("Next favorite") { _ = prefs.visitNext() }.press(Press(height:36,side:8,size:14,wide:true))
                .disabled(prefs.visitingPets.count<2)
        }
    }
}
