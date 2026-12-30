import SwiftUI
import ShadowCore

struct LivingStudio:View {
    @ObservedObject var prefs:Preferences
    @ObservedObject var album:CatAlbum
    @ObservedObject var book:LivingBook
    let sounds:Soundboard
    let compact:Bool
    let running:Bool
    let openCamera:()->Void
    var body:some View {
        if book.roomOpen {
            LivingRoom(prefs:prefs,album:album,book:book,compact:compact,running:running)
        } else {
            HearthStudio(prefs:prefs,album:album,life:prefs.studio,sounds:sounds,
                         compact:compact,running:running,openCamera:openCamera)
        }
    }
}

struct LivingRoom:View {
    @ObservedObject var prefs:Preferences
    @ObservedObject var album:CatAlbum
    @ObservedObject var book:LivingBook
    let compact:Bool
    let running:Bool
    @Environment(\.look) private var look
    @State private var item:UUID?
    @State private var cue:LivingCue?
    @State private var ledge=true
    private var enabled:Bool {book.activeDesktop && prefs.enabled && (LivingBuild.preview || prefs.pointerTheme == nil)}
    var body:some View {
        GeometryReader { g in
            VStack(spacing:compact ? 7:13) {
                HStack(spacing:compact ? 6:10) {
                    Button {book.roomOpen=false} label:{
                        Image(systemName:"chevron.left").font(.system(size:14,weight:.heavy))
                    }.press(Press(height:34,circle:true)).accessibilityLabel("Back to Studio")
                    Text("Living Desktop").font(.round(compact ? 18:23,.heavy))
                        .lineLimit(1).minimumScaleFactor(0.78)
                    Spacer(minLength:2)
                    Button(action:toggle) {
                        Label(enabled ? "Stop" : compact ? "Try on Mac":"Try on desktop",
                              systemImage:enabled ? "pause.fill":"display")
                    }.press(Press(kind:enabled ? .strong:.pale,height:34,side:compact ? 11:16,size:13))
                    .accessibilityValue(enabled ? "On":"Off")
                }
                if compact {
                    room.frame(height:max(104,min(181,g.size.height-454)))
                    controls
                } else {
                    HStack(spacing:14) {
                        VStack(spacing:10) {
                            room
                            Label(hint,systemImage:"hand.draw.fill")
                                .font(.round(13,.semibold)).foregroundStyle(look.soft).lineLimit(2)
                                .frame(maxWidth:.infinity,minHeight:32,alignment:.leading).padding(.horizontal,5)
                        }
                        controls.frame(width:min(440,max(348,g.size.width*0.455)))
                    }
                }
            }
            .padding(.horizontal,compact ? 12:18)
            .padding(.top,compact ? 56:64).padding(.bottom,compact ? 69:16)
        }
        .foregroundStyle(look.ink).background(look.page)
        .alert("Living Desktop",isPresented:Binding(get:{book.warning != nil},set:{if !$0 {book.warning=nil}})) {
            Button("OK") {book.warning=nil}
        } message:{Text(book.warning ?? "")}
    }
    private var hint:String {
        switch book.tab {
        case .decor:return "Drag an item in the room. Drop it on the window to ride along."
        case .tricks:return book.layout.pointerGames ? "Wiggle your pointer sideways or draw a circle inside the room." : "Try a trick here. Close the little window to watch a pet hop down."
        case .cursor:return "Move and click here to try your effects."
        case .company:return "Tap a pet or drag and release to give it a gentle toss."
        }
    }
    private var room:some View {
        ZStack(alignment:.topLeading) {
            PlayScenery(scene:prefs.playScene,night:look.dark != prefs.playInverted).equatable()
            LivingCanvas(prefs:prefs,album:album,book:book,running:running,editing:book.tab == .decor,
                         effects:book.tab == .cursor,cue:cue,selection:$item,shelf:$ledge)
            HStack {
                Label(enabled ? "Live on Mac":"Practice room",systemImage:enabled ? "dot.radiowaves.left.and.right":"house.fill")
                    .font(.round(12,.bold)).padding(.horizontal,11).padding(.vertical,6)
                    .background(look.page.opacity(0.94),in:Capsule()).allowsHitTesting(false)
                Spacer()
                if book.layout.windows && !ledge {
                    Button("Add window") {ledge=true}.press(Press(kind:.strong,height:28,side:10,size:12))
                }
            }.padding(9)
        }
        .clipShape(RoundedRectangle(cornerRadius:20,style:.continuous))
        .overlay(RoundedRectangle(cornerRadius:20,style:.continuous).strokeBorder(look.ink.opacity(0.12),lineWidth:1))
    }
    private var controls:some View {
        VStack(spacing:compact ? 7:12) {
            PetSegments(title:"Living Desktop tools",items:LivingTab.allCases,selection:$book.tab,label:\.title,height:30)
            LivingControls(prefs:prefs,book:book,tab:book.tab,compact:compact,selected:$item) { move,actor,key in
                if move==SCLiveJump || move==SCLiveKnock || move==SCLiveLedgePeek || move==SCLiveBalance || move==SCLiveClimb || move==SCLiveSlide {ledge=true}
                cue=LivingCue(move:move,actor:actor,item:key)
            }
        }
        .padding(compact ? 8:13).environment(\.look,look.onCard)
        .frame(maxHeight:.infinity,alignment:.top)
        .background(look.card,in:RoundedRectangle(cornerRadius:21,style:.continuous))
    }
    private func toggle() {
        if !enabled {
            if LivingBuild.preview && LivingBuild.regularRunning {
                book.warning="Shadow is already running. Keep playing here, or quit your regular copy first. This preview leaves the Mac pointer in place and stops sharing the desktop when you quit."
                return
            }
            // The desktop follower is suspended by a cursor-only theme.
            // Keep its saved choice for the next switch back to cursors.
            if !LivingBuild.preview, prefs.pointerTheme != nil {prefs.pointerTheme = nil}
            if !prefs.enabled {prefs.enabled=true}
            book.layout.enabled=true
            if LivingBuild.preview {book.desktopSession=true}
        } else {
            if LivingBuild.preview {book.desktopSession=false}
            book.layout.enabled=false
        }
    }
}
