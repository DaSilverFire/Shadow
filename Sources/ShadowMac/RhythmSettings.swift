import SwiftUI
import ShadowCore

struct RhythmSettings: View {
    @ObservedObject var prefs:Preferences
    let model:CatModel
    @Environment(\.look) private var look
    @Environment(\.dismiss) private var dismiss
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var suggestions=[FollowedApp]()
    @State private var taps=[Double]()
    private func add(_ app:FollowedApp) {
        var config=prefs.rhythm
        config.games[app.id]=app.name
        var overrides=config.detection ?? [:]
        overrides[app.id]=config.automatic
        config.detection=overrides
        prefs.rhythm=config
        prefs.music=true
    }
    @State private var preview=true
    @State private var testGame=false
    @State private var session=RhythmSession()
    @State private var beat=SCBeat()
    @State private var status=""

    @MainActor private func listen() async {
        defer { session.stop(); beat=SCBeat(); status="" }
        guard testGame && prefs.studio.roomPreview else { return }
        while !Task.isCancelled {
            let app=NSWorkspace.shared.frontmostApplication
            let id=app?.bundleIdentifier ?? ""
            let route=DesktopRoute.choose(prefs,sleeping:false,identifier:id,
                                         detectedGame:true,customPointer:false)
            let enabled=prefs.music && !reduced && prefs.enabled && prefs.pointerTheme==nil &&
                prefs.exclusions[id]==nil && prefs.rhythm.games[id] != nil &&
                !(route.reason == .game && prefs.gameSight.enabled)
            session.configure(enabled ? app?.processIdentifier:nil,prefs.rhythm.mode(for:id),wake:{})
            session.observe(now:ProcessInfo.processInfo.systemUptime)
            beat=session.reading
            if !enabled { status="Switch to a selected game. Leave this panel open." }
            else if session.waitingForPermission { status="Audio unavailable. Check system audio access or use My tempo." }
            else if !session.live { status="Waiting for music in "+(prefs.rhythm.games[id] ?? "the game") }
            else { status="Following "+(prefs.rhythm.games[id] ?? "the game")+" · "+String(Int(beat.bpm.rounded()))+" BPM" }
            try? await Task.sleep(nanoseconds:session.live ? 33_333_333:150_000_000)
        }
    }

    var body:some View {
        VStack(alignment:.leading,spacing:15) {
            HStack {
                Text("Rhythm games").font(.round(21,.heavy))
                Spacer()
                Button("Done") { dismiss() }.press(Press(kind:.strong,height:32,side:13,size:14))
                    .keyboardShortcut(.defaultAction)
            }
            HStack(spacing:15) {
                StudioPreview(model:model,clip:testGame && beat.strength==0 ? .idle : .groove,yaw:-0.33,
                    speed:prefs.rhythm.safeTempo*Clip.groove.seconds/120,play:preview && !reduced && !testGame,
                    sample:testGame ? (beat.phase+0.25).truncatingRemainder(dividingBy:1):nil)
                    .frame(width:105,height:105)
                    .background(look.pale,in:RoundedRectangle(cornerRadius:18))
                VStack(alignment:.leading,spacing:9) {
                    HStack {
                        Text("Try a beat").font(.round(16,.bold))
                        Spacer()
                        Text("\(Int(prefs.rhythm.safeTempo)) BPM").monospacedDigit()
                    }
                    Slider(value:$prefs.rhythm.tempo,in:60...240,step:1).accessibilityLabel("Tempo")
                    HStack {
                        Button("Tap tempo") {
                            if let bpm=prefs.rhythm.tap(ProcessInfo.processInfo.systemUptime,times:&taps) {
                                prefs.rhythm.tempo=bpm
                                prefs.rhythm.automatic=false
                            }
                        }.press(Press(height:30,side:10,size:13))
                        Button(preview ? "Pause" : "Preview") { preview.toggle() }
                            .press(Press(kind:.bare,height:30,side:10,size:13)).disabled(reduced || testGame)
                    }
                }
            }
            Divider()
            PetSegments(title:"Timing for new games",items:[true,false],selection:$prefs.rhythm.automatic,
                        label:{ $0 ? "Detect beats" : "My tempo" },height:28)
            Text(prefs.rhythm.automatic
                 ? "When a selected game is in front, Shadow can ask for system audio access to follow its beat. Audio stays in memory and is never saved."
                 : "Use your tempo while the selected game plays sound. This mode checks playback without listening to audio.")
                .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            HStack {
                Text("Selected games").font(.round(16,.bold))
                Spacer()
                Menu("Add game…") {
                    ForEach(suggestions.filter { prefs.rhythm.games[$0.id]==nil }) { app in
                        Button(GameRhythm.gameTitle(app.name) ?? app.name) { add(app) }
                    }
                    Divider()
                    Button("Browse applications…") {
                        FollowPicker.choose(message:"Select games for beat reactions.").forEach(add)
                    }
                }.fixedSize()
                .onAppear {
                    suggestions=FollowPicker.openApps().filter {
                        GameRhythm.gameTitle($0.name) != nil || GameRhythm.gameTitle($0.id) != nil
                    }
                }
            }
            ScrollView {
                if prefs.rhythm.games.isEmpty {
                    Text("Add osu!, Friday Night Funkin’, A Dance of Fire and Ice, Bits & Bops or another game.").font(.round(13,.medium)).fixedSize(horizontal:false,vertical:true).frame(maxWidth:.infinity,alignment:.leading).foregroundStyle(look.soft)
                }
                ForEach(prefs.rhythm.games.keys.sorted(),id:\.self) { id in
                    HStack {
                        Text(prefs.rhythm.games[id] ?? id).lineLimit(1)
                        Spacer()
                        let detect=prefs.rhythm.mode(for:id).automatic
                        Button(detect ? "Detect beats" : "My tempo") {
                            var values=prefs.rhythm.detection ?? [:]
                            values[id] = !detect
                            prefs.rhythm.detection=values
                        }.press(Press(kind:.bare,height:24,side:7,size:12))
                         .help("Switch between beat detection and your tempo")
                        Button { prefs.rhythm.games[id]=nil; prefs.rhythm.detection?[id]=nil } label:{ Image(systemName:"minus.circle") }
                            .accessibilityLabel("Remove "+(prefs.rhythm.games[id] ?? id)).buttonStyle(.plain)
                    }.frame(height:27)
                }
            }.frame(height:73)
            if prefs.studio.roomPreview {
                Toggle("Try a selected game in this panel",isOn:$testGame)
                    .toggleStyle(.switch).disabled(!testGame && (prefs.rhythm.games.isEmpty || reduced || !prefs.music))
            }
            Text(testGame ? status : "Music must be on. Your pet keeps its usual screen rules. A crosshair stays still.")
                .font(.round(12,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }.padding(22).frame(width:446).background(look.card).foregroundStyle(look.ink)
            .task(id:testGame) { await listen() }
    }
}
