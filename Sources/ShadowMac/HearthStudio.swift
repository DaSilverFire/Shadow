import AppKit
import ShadowCore
import SwiftUI

enum StudioPane: String, CaseIterable {
    case tricks = "Tricks", looks = "Looks", focus = "Focus", desk = "Desk"
}

/// Studio's window and menu share the same pet, clock and saved looks. Presentation state is local.
struct HearthStudio: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var album: CatAlbum
    @ObservedObject var life: StudioLife
    let sounds: Soundboard
    let compact: Bool
    let running: Bool
    var openCamera: () -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var pane: StudioPane = .tricks
    @State private var command: PreviewCommand?
    @State private var left = false

    var body: some View {
        GeometryReader { g in
            if compact {
                VStack(spacing: 0) {
                    stage.frame(height: min(183,max(88,g.size.height-415)))
                    controls
                }
                .padding(.top, 57).padding(.bottom, 69)
            } else {
                let width = min(510, max(362, g.size.width * 0.48))
                HStack(spacing: 0) {
                    stage
                    controls.frame(width: width).padding(.trailing,18)
                }
                .padding(.top,62).padding(.bottom,18)
            }
        }
        .background(look.page)
        .onChange(of: prefs.cat) { _,_ in command = nil }
        .onChange(of: life.previewCue) { _,cue in if running { command = cue } }
    }

    private var stage: some View {
        GeometryReader { g in
            let w = g.size.width, h = g.size.height
            let k = compact ? min(0.55,h/330) : min(w / 438, h / 486)
            let s = k * (album.model.longEars ? 199 : 229)
            let y = compact ? h - 46*k : h/2 + k*123
            let x = compact ? w * 0.38 : w * 0.5
            ZStack(alignment:.topLeading) {
                PetRoom(space:.fitting, look:look, scene:prefs.playScene,
                        center:CGPoint(x:x,y:y),scale:k).equatable()
                LiveCat(ground: Playground(
                    album:album, sounds:sounds, options:prefs.options, audible:prefs.sound,
                    running:running, command:command, reducedMotion:reduced, pointerMode:prefs.pointerMode,
                    reaction:{ _ in }, portrait: CatPortrait(size:s,
                        paws:UnitPoint(x:(x - s*0.17) / max(1,w), y:y / max(1,h)),
                        canPet:true, favorite:prefs.profile.welcome), outline:false))
                if !compact {
                    Text(prefs.displayName).font(.round(25,.heavy)).lineLimit(1)
                        .minimumScaleFactor(0.6).foregroundStyle(look.ink)
                        .padding(.horizontal,15).padding(.vertical,4)
                        .background(look.page.opacity(0.91),in:Capsule())
                        .frame(maxWidth:.infinity).padding(.horizontal,24).padding(.top,3)
                        .allowsHitTesting(false)
                }
                VStack {
                    Spacer()
                    HStack {
                        Spacer()
                        Button {
                            prefs.living.roomOpen=true
                        } label: {
                            Label(compact ? "Desk":"Living Desktop",systemImage:"display")
                        }.press(Press(height:compact ? 38:44,side:compact ? 11:14,size:compact ? 14:15))
                        .accessibilityLabel("Living Desktop")
                        Button(action:openCamera) {
                            Label(compact ? "Photo" : "Photo studio",systemImage:"camera.fill")
                        }
                        .press(Press(kind:.strong,height:compact ? 38:44,side:compact ? 13:20,size:compact ? 14:16))
                        .keyboardShortcut("p", modifiers:[.command,.shift])
                        .accessibilityLabel("Photo studio")
                        if !compact { Spacer() }
                    }
                }.padding(.bottom,compact ? 14 : 7).padding(.trailing,compact ? 18:0)
            }
        }.clipped()
    }

    private var controls: some View {
        VStack(spacing:compact ? 9:17) {
            Choice(name:"Studio tools",items:StudioPane.allCases,chosen:$pane,gap:2,words:{ $0.rawValue }) { tool,chosen,lit,focused in
                HStack(spacing:4) {
                    if tool == .focus, life.session != nil {
                        Image(systemName:life.session?.done == true ? "checkmark.circle.fill":"timer").font(.system(size:11))
                    }
                    Text(tool.rawValue).font(.round(14,.bold)).lineLimit(1)
                }
                .frame(maxWidth:.infinity).frame(height:32)
                .foregroundStyle(chosen ? look.onStrong : look.ink)
                .background(chosen ? look.strong : lit ? look.paleLit:.clear,in:RoundedRectangle(cornerRadius:10))
                .overlay(FocusRing(on:focused,corner:10,gap:0))
            }
            .padding(4).background(look.onCard.groove.opacity(0.5),in:RoundedRectangle(cornerRadius:13))
            ScrollView {
                VStack(alignment:.leading,spacing:compact ? 9:11) {
                    switch pane {
                    case .tricks: tricks
                    case .looks:
                        if album.model.imported != nil || prefs.profile.fit != nil {
                            Label("Custom 3D model",systemImage:"cube").font(.round(19,.bold))
                            Text("This pet uses its own materials. Choose a library pet to try outfits. Your model can still pose for a photo or perform tricks.")
                                .font(.round(15,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
                        } else {
                            StudioLooks(prefs:prefs,album:album,life:life,compact:compact)
                                .id(prefs.cat + "/" + prefs.base)
                        }
                    case .focus: StudioFocus(life:life,compact:compact,visible:running)
                    case .desk: StudioDesk(prefs:prefs,life:life)
                    }
                }
                .frame(maxWidth:.infinity,alignment:.leading).padding(.horizontal,4).padding(.vertical,3)
                .environment(\.look,look.onCard)
            }
            .id(pane)
            .scrollBounceBehavior(.basedOnSize)
        }
        .foregroundStyle(look.ink).padding(.horizontal,compact ? 11:17)
        .padding(.top,compact ? 11:17).padding(.bottom,9)
        .background(look.card,in:RoundedRectangle(cornerRadius:compact ? 21:26,style:.continuous))
        .padding(.horizontal,compact ? 12:0)
    }

    @ViewBuilder private var tricks: some View {
        if !compact {
            VStack(alignment:.leading,spacing:4) {
                Text("Tricks").font(.round(29,.heavy))
                Text("Choose a trick to perform. Tap again to switch paws.")
                    .font(.round(14,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            }
        }
        LazyVGrid(columns:Array(repeating:GridItem(.flexible(),spacing:8),count:2),spacing:compact ? 6:9) {
            ForEach(StudioTrick.all) { item in
                Button {
                    left.toggle()
                    command = PreviewCommand(clip:.idle,trick:item.id,side:left ? -1:1)
                } label: {
                    HStack(spacing:7) {
                        TrickButtonArt(trick:item, pet:album.model, compact:compact)
                        Text(item.name).minimumScaleFactor(0.78)
                        Spacer(minLength:0)
                        if item.id == life.favorite { Image(systemName:"star.circle.fill").font(.system(size:14)) }
                    }
                }.press(Press(kind:command?.trick == item.id ? .strong:.pale,
                              height:compact ? 39:46,side:compact ? 6:8,size:compact ? 13:14.5,wide:true))
                    .accessibilityLabel(item.name)
                    .accessibilityValue(life.favorite == item.id ? "Favorite":"")
                    .help("Play \(item.name.lowercased())")
            }
        }
        let picked = command?.trick ?? life.favorite
        HStack(spacing:8) {
            Button {
                life.favorite = picked
            } label: {
                Label(life.favorite == picked ? "Favorite" : "Make favorite",
                      systemImage:life.favorite == picked ? "star.fill" : "star")
            }.press(Press(height:36,side:9,size:13,wide:true))
                .disabled(life.favorite == picked)
            Button {
                let next = StudioTrick.all.filter { $0.id != picked }.randomElement()!
                command = PreviewCommand(clip:.idle,trick:next.id,side:Bool.random() ? -1:1)
            } label: {
                Label("Surprise me",systemImage:"shuffle")
            }.press(Press(height:36,side:9,size:13,wide:true))
        }
        if !compact {
            Text(life.roomPreview ? "The house in the menu bar opens the compact Studio." :
                 "Right-click the menu-bar pet for desktop tricks.")
                .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }
    }
}

struct StudioFocus: View {
    @ObservedObject var life: StudioLife
    let compact: Bool
    let visible: Bool
    @Environment(\.look) var look
    var body: some View {
        VStack(spacing:compact ? 9:16) {
            if let session = life.session {
                TimelineView(.animation(minimumInterval:1,paused:session.paused || session.done || !visible)) { tick in
                    let fraction = session.seconds(tick.date) / session.duration
                    ZStack {
                        Circle().stroke(look.groove,lineWidth:9)
                        Circle().trim(from:0,to:1-fraction).stroke(look.strong,
                            style:StrokeStyle(lineWidth:9,lineCap:.round)).rotationEffect(.degrees(-90))
                        VStack(spacing:2) {
                            Text(session.done ? (session.mode == .focus ? "Time to rest":"All done") :
                                    (session.paused ? "Paused" : session.mode.rawValue))
                                .font(.round(compact ? 14:17,.bold))
                            if !session.done {
                                Text(session.label(tick.date)).font(.round(compact ? 23:34,.heavy)).monospacedDigit()
                            } else { Image(systemName:"checkmark").font(.title.bold()) }
                        }
                    }.frame(width:compact ? 118:188,height:compact ? 118:188).padding(6)
                }
                HStack(spacing:8) {
                    if session.done {
                        Button(session.mode == .focus ? "5 min break":"Focus again") {
                            life.start(session.mode == .focus ? .rest:.focus)
                        }.press(.strong(42,wide:true))
                    } else {
                        Button(session.paused ? "Resume":"Pause timer") { life.toggle() }
                            .press(.strong(42,wide:true))
                    }
                    Button(session.done ? "Close":"End") { life.stop() }.press(.pale(42))
                }
            } else {
                Text("Focus together").font(.round(compact ? 22:29,.heavy))
                HStack(spacing:18) {
                    Button { life.minutes = max(1,life.minutes-1) } label: {Image(systemName:"minus")}
                        .press(.disc(38)).disabled(life.minutes==1).accessibilityLabel("One minute less")
                    Text("\(life.minutes) min").font(.round(compact ? 28:36,.heavy)).monospacedDigit()
                    Button { life.minutes = min(120, life.minutes+1) } label: {Image(systemName:"plus")}
                        .press(.disc(38)).disabled(life.minutes==120).accessibilityLabel("One minute more")
                }
                HStack(spacing:5) {
                    ForEach([5,15,25,45,60],id:\.self) { number in
                        Button("\(number)") { life.minutes = number }
                            .press(Press(kind:life.minutes == number ? .strong:.pale,height:32,side:5,size:14,wide:true))
                            .accessibilityLabel("\(number) minutes")
                    }
                }
                Button { life.start(.focus) } label: { Label("Start focus",systemImage:"timer") }
                    .press(.strong(42,wide:true))
            }
            Text("Your pet keeps time in the menu bar. A checkmark means it’s time for a break.")
                .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }.frame(maxWidth:.infinity).multilineTextAlignment(.center).padding(.top,compact ? 1:16)
    }
}

/// Keep one tiny static pose per visible button. The live pet is the only animated view.
private struct TrickButtonArt: View {
    let trick: StudioTrick
    let pet: CatModel
    let compact: Bool
    @State private var image: CGImage?
    private var ink: Color {
        let shades:[UInt32] = [0xf8ccb1,0xb3e5dc,0xc1d2fd,0xffdf9d,0xffda89,0xf4c4db,0xd4efac,0xd7c7fa]
        return Look.tone(SIMD3<Double>(PetFinish.rgb(shades[(Int(trick.id)-1)%shades.count])))
    }
    var body: some View {
        ZStack {
            Circle().fill(ink)
            if let image {
                Image(decorative:image,scale:2).resizable().scaledToFit().padding(2)
            } else {
                Image(systemName:trick.icon).foregroundStyle(.black.opacity(0.58))
            }
        }
        .frame(width:compact ? 29:35,height:compact ? 29:35)
        .accessibilityHidden(true)
        .task(id:ObjectIdentifier(pet)) {
            await Task.yield()
            guard !Task.isCancelled else { return }
            image = PhotoLens().badge(pet,trick:trick.id)
        }
    }
}
