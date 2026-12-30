import AppKit
import SwiftUI
import UniformTypeIdentifiers
import ShadowCore

struct RhythmSettings: View {
    @ObservedObject var prefs:Preferences
    let model:CatModel
    @Environment(\.look) private var look
    @Environment(\.dismiss) private var dismiss
    @Environment(\.accessibilityReduceMotion) private var reduced
    private enum Tab { case music, games }
    @State private var tab = Tab.music
    @State private var pendingPlayer: FollowedApp?
    @State private var newPlayerAutomatic = true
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
        guard tab == .games && testGame && prefs.studio.roomPreview else { return }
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

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("Beats").font(.round(21, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Button("Done") { dismiss() }
                    .press(Press(kind: .strong, height: 32, side: 13, size: 14))
                    .keyboardShortcut(.defaultAction)
            }
            PetSegments(title: "Beat source", items: [Tab.music, .games], selection: $tab,
                        label: { $0 == .music ? "Music" : "Games" },
                        icon: { $0 == .music ? "music.note" : "gamecontroller" }, height: 28)
            tempoControls
            Divider()
            if tab == .music { musicControls } else { gameControls }
        }
        .padding(20)
        .frame(width: 456)
        .background(look.card)
        .foregroundStyle(look.ink)
        .onChange(of: tab) { _, next in
            taps.removeAll()
            if next == .music { testGame = false }
        }
        .task(id: tab == .games && testGame) { await listen() }
        .alert("Detect beats in \(pendingPlayer?.name ?? "this app")?", isPresented: Binding(
            get: { pendingPlayer != nil },
            set: { if !$0 { pendingPlayer = nil } }
        ), presenting: pendingPlayer) { app in
            Button("Detect beats") { usePlayer(app, automatic: true) }
            Button("Use my tempo") { usePlayer(app, automatic: false) }
            Button("Cancel", role: .cancel) {}
        } message: { _ in
            Text("Shadow needs macOS system audio permission to follow this app, including audio from its other tabs while it’s in the background. It never uses the microphone or saves audio. My tempo checks only whether audio is playing. Either choice turns on Music.")
        }
    }

    private var tempoControls: some View {
        HStack(spacing: 15) {
            StudioPreview(model: model, clip: testGame && beat.strength == 0 ? .idle : .groove, yaw: -0.33,
                speed: prefs.rhythm.safeTempo * Clip.groove.seconds / 120, play: preview && !reduced && !testGame,
                sample: testGame ? (beat.phase + 0.25).truncatingRemainder(dividingBy: 1) : nil)
                .frame(width: 105, height: 105)
                .background(look.pale, in: RoundedRectangle(cornerRadius: 18))
                .accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 9) {
                HStack {
                    Text("Try a beat").font(.round(16, .bold))
                    Spacer()
                    Text("\(Int(prefs.rhythm.safeTempo)) BPM").monospacedDigit()
                }
                Slider(value: $prefs.rhythm.tempo, in: 60...240, step: 1)
                    .accessibilityLabel("Shared tempo")
                    .accessibilityValue("\(Int(prefs.rhythm.safeTempo)) beats per minute")
                    .help("Music and games set to My tempo use this speed")
                HStack {
                    Button("Tap tempo") {
                        if let bpm = prefs.rhythm.tap(ProcessInfo.processInfo.systemUptime, times: &taps) {
                            prefs.rhythm.tempo = bpm
                            if tab == .music { timing.wrappedValue = false }
                            else { prefs.rhythm.automatic = false }
                        }
                    }
                    .press(Press(height: 30, side: 10, size: 13))
                    .help("Tap at least twice in time with the music")
                    Button(preview ? "Pause" : "Preview") { preview.toggle() }
                        .press(Press(kind: .bare, height: 30, side: 10, size: 13))
                        .disabled(reduced || testGame)
                        .accessibilityLabel(preview ? "Pause pet preview" : "Play pet preview")
                }
            }
        }
    }

    // Choosing a new app never transfers automatic access silently. Keep
    // the current configuration intact until the named app is confirmed.
    private func usePlayer(_ app: FollowedApp, automatic: Bool) {
        var config = prefs.rhythm
        config.player = app
        config.playerAutomatic = automatic
        prefs.rhythm = config
        prefs.music = true
    }

    private var timing: Binding<Bool> {
        Binding(get: {
            prefs.rhythm.player == nil ? newPlayerAutomatic : (prefs.rhythm.playerAutomatic == true)
        }, set: { automatic in
            guard let app = prefs.rhythm.player else {
                newPlayerAutomatic = automatic
                return
            }
            if automatic {
                if !prefs.rhythm.detectsBeats(in: app) { pendingPlayer = app }
            } else {
                prefs.rhythm.playerAutomatic = false
            }
        })
    }

    private func choosePlayer(_ app: FollowedApp) {
        if timing.wrappedValue { pendingPlayer = app }
        else { usePlayer(app, automatic: false) }
    }

    @MainActor private func browsePlayer() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.applicationBundle]
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        panel.directoryURL = URL(fileURLWithPath: "/Applications")
        panel.message = "Choose one music player or browser."
        panel.prompt = "Choose"
        guard panel.runModal() == .OK, let url = panel.url, let app = FollowedApp(url: url) else { return }
        choosePlayer(app)
    }

    private var playerMenu: some View {
        Menu {
            let apps = FollowPicker.openApps()
            let players = apps.filter { MusicWatch.isPlayer($0.id) }
            let playerIDs = Set(players.map(\.id))
            let others = apps.filter { !playerIDs.contains($0.id) }
            ForEach(players) { app in
                Button(app.name) { choosePlayer(app) }
            }
            if !others.isEmpty {
                Menu("Other open apps") {
                    ForEach(others) { app in
                        Button(app.name) { choosePlayer(app) }
                    }
                }
            }
            if !apps.isEmpty { Divider() }
            Button("Browse applications…") { browsePlayer() }
        } label: {
            Text(prefs.rhythm.player == nil ? "Choose app…" : "Change…")
        }
        .fixedSize()
        .accessibilityLabel("Choose a music player or browser")
    }

    private var musicControls: some View {
        VStack(alignment: .leading, spacing: 11) {
            HStack(spacing: 8) {
                if let app = prefs.rhythm.player {
                    Text(app.name).font(.round(16, .bold)).lineLimit(1).help(app.name)
                    Spacer(minLength: 4)
                    playerMenu
                    Button("Remove") {
                        var config = prefs.rhythm
                        config.player = nil
                        config.playerAutomatic = nil
                        prefs.rhythm = config
                    }
                    .press(Press(kind: .bare, height: 28, side: 6, size: 13))
                    .fixedSize()
                    .accessibilityLabel("Remove \(app.name) from music beats")
                } else {
                    Text("Player or browser").font(.round(16, .bold))
                    Spacer()
                    playerMenu
                }
            }
            PetSegments(title: "Music timing", items: [true, false], selection: timing,
                        label: { $0 ? "Detect beats" : "My tempo" }, height: 28)
            Text(timing.wrappedValue
                 ? "Shadow follows audio from one app in the background, including its other tabs. Beat detection needs macOS system audio permission. Shadow never uses the microphone or saves audio."
                 : "Your pet keeps the tempo above while the selected app plays sound, even in the background. Shadow checks playback without listening to the audio.")
                .font(.round(13, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
            if let app = prefs.rhythm.player {
                HStack(spacing: 8) {
                    TimelineView(.periodic(from: .now, by: 1)) { _ in
                        Text(prefs.music ? (Desktop.current?.musicBeatStatus ?? "Waiting for \(app.name)") : "Music is off")
                            .font(.round(13, .bold))
                            .lineLimit(2).fixedSize(horizontal: false, vertical: true)
                    }
                    Spacer(minLength: 0)
                    if !prefs.music {
                        Button("Turn on Music") { prefs.music = true }
                            .press(Press(height: 28, side: 8, size: 13))
                    }
                }
            } else {
                Text("Choose an open app like Brave, Music or Spotify. Adding one turns on Music.")
                    .font(.round(13, .bold)).fixedSize(horizontal: false, vertical: true)
            }
            Text(timing.wrappedValue
                 ? "Try My tempo if the audio is protected or the beat goes quiet."
                 : "Tap along with the song or move the slider to change the tempo.")
                .font(.round(12, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private var gameControls: some View {
        VStack(alignment: .leading, spacing: 11) {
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
        }
    }
}
