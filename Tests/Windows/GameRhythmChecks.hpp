#pragma once
// A simulated player and generated impulses. No audio devices, audio
// sessions, foreground windows, user input or real program identities.
void gameRhythm() {
    expect(Dance::activity(true, true, {.4, .8, 135}, false) == 2, "selected beat stays live");
    expect(Dance::activity(true, true, {}, true) == 0, "no false beat on unrelated audio");
    expect(Dance::activity(true, false, {}, true) == 1, "legacy presence");
    expect(Dance::activity(false, true, {.4, .8, 135}, true) == 0, "music off");
    expect(Desktop::Route{}.allowsPlayer(), "ordinary app permits music");
    for (auto reason : {Desktop::Crosshair, Desktop::Snipping, Desktop::Game, Desktop::Video,
                        Desktop::Disabled, Desktop::Excluded, Desktop::FullScreen, Desktop::Screen})
        expect(!Desktop::Route{reason}.allowsPlayer(), "suspended music source");
    for (bool automatic : {true, false}) {
        const MusicPlayer sample{Program::fileId(L"C:\\Music\\Player.exe"),
                                 {L"Player | sample", 162, automatic}};
        expect(MusicPlayer::parse(sample.record()) == sample, "player consent roundtrip");
        expect(!MusicPlayer::parse(sample.record() + L"\tM|120|bad"), "ambiguous player");
        expect(!MusicPlayer::parse(L"file:player.exe\tA|140|Player"), "no basename only");
    }
    scope = "rhythm";
    const auto key = Program::fileId(L"C:\\Test\\osu!.exe");
    RhythmGames settings;
    Program game;
    game.window = reinterpret_cast<HWND>(1);
    game.process = GetCurrentProcessId() + 1;
    game.path = key.substr(5);
    game.exe = L"osu!.exe";
    expect(!settings.find(game), "named example is not permission");
    expect(RhythmGames::suggestion(key, L"Player") == 0, "osu! file name");
    expect(!settings.add(L"osu!.exe", L"Game") && !settings.add(L"file:*", L"Test"), "no wildcard or process name");
    expect(settings.add(key, L"Example") && !settings.find(game)->automatic, "new rule starts manual");
    expect(!settings.add(key, L"Other"), "no silent replacement");
    settings.rules.at(key).automatic = true;
    expect(settings.find(game) && settings.find(game)->automatic, "exact selected process");
    auto other = game;
    other.path = L"d:\\elsewhere\\osu!.exe";
    expect(!settings.find(other), "different installation");
    other = game;
    other.process = GetCurrentProcessId();
    expect(!settings.find(other), "no self");
    other = game;
    other.window = nullptr;
    expect(!settings.find(other), "no hidden match");
    other = game;
    other.appId = L"test!game";
    expect(!settings.find(other), "identity change ends consent");
    for (const auto &[name, rank] : std::map<wstring, int>{
             {L"osu!", 0}, {L"osu!lazer", 0}, {L"Friday Night Funkin'", 1}, {L"Funkin.exe", 1},
             {L"A Dance of Fire and Ice", 2}, {L"ADOFAI.exe", 2}, {L"Bits & Bops", 3}, {L"Library", 4}})
        expect(RhythmGames::suggestion(L"", name) == rank, "example ordering");
    settings.rules.erase(key);
    expect(!settings.find(game), "removal");
    for (int bpm = 60; bpm <= 240; ++bpm) {
        for (bool automatic : {false, true}) {
            const auto rule = GameTempo{L"Game | 1", bpm, automatic};
            expect(GameTempo::parse(rule.record()) == rule, "tempo serialization");
        }
        TempoTaps taps;
        double t = 50.;
        expect(!taps.tap(t), "tap sequence begins");
        for (int i = 0; i < 8; ++i)
            expect(taps.tap(t += 60. / bpm) == bpm, "manual BPM");
        expect(!taps.tap(t + .1) && !taps.tap(t + 2.), "ignore accidental double and restart after pause");
        for (int i = 0; i < 64; ++i) {
            const auto b = Dance::manual(bpm, i * 60. / bpm);
            expect(b.strength == 1 && b.bpm == bpm &&
                   std::abs(std::remainder(b.phase - (i % 2) * .5, 1.)) < 1e-9, "two beats per step");
        }
    }
    for (auto value : {L"", L"A", L"A|0|x", L"M|59|x", L"A|241|x", L"A|120|", L"A|0120|x",
                       L"A|120|\nx", L"Y|120|x", L"MA120|x", L"M|1a0|x"})
        expect(!GameTempo::parse(value), "reject malformed opt-in");
    for (auto reason : {Desktop::Disabled, Desktop::Screen, Desktop::Crosshair,
                        Desktop::Excluded, Desktop::Snipping, Desktop::Video}) {
        Desktop::Route route{reason};
        expect(!route.allowsDance(true) && !route.allowsDance(false), "protected route");
    }
    for (auto reason : {Desktop::Game, Desktop::FullScreen, Desktop::OwnCursor}) {
        Desktop::Route route{reason};
        expect(!route.allowsDance(false) && route.allowsDance(true), "secondary screen needed");
    }
    Desktop::Route active{};
    expect(active.allowsDance(false), "active pet");
    active.drawing = true;
    expect(!active.allowsDance(false), "drawing protection");
    int songs = 0;
    for (const int rate : {44100, 48000})
        for (const int bpm : {80, 120, 144, 180})
            for (const int channels : {1, 2, 6, 8}) {
                std::unique_ptr<SCRhythm, decltype(&sc_rhythm_free)> detector(sc_rhythm_new(), sc_rhythm_free);
                expect(bool(detector), "detector");
                constexpr int block = 457;
                vector<float> buf(block * channels);
                const double period = 60. / bpm;
                const int length = int(rate * (.28 + period * 13));
                for (int first = 0; first < length; first += block) {
                    const int n = std::min(block, length - first);
                    for (int i = 0; i < n; ++i) {
                        const auto at = (first + i) / double(rate) - .2;
                        const auto t = std::fmod(at, period);
                        const float pulse = at < 0 ? 0.f : float(.8 * std::sin(2 * pi * 90 * t) * std::exp(-t * 78));
                        for (int j = 0; j < channels; ++j)
                            buf[i * channels + j] = j % 2 ? -pulse : pulse;
                    }
                    sc_rhythm_audio(detector.get(), buf.data(), n, channels, rate, (first + n) / double(rate));
                }
                const double stop = length / double(rate);
                const auto beat = sc_rhythm_beat(detector.get(), stop);
                if (beat.strength <= 0 || std::abs(beat.bpm - bpm) > 3)
                    std::printf("Detected %.2f at %d Hz %d channels, expected %d\n", beat.bpm, rate, channels, bpm);
                expect(beat.strength > .1 && std::abs(beat.bpm - bpm) < 3., "automatic timing");
                expect(sc_rhythm_beat(detector.get(), stop + 3).strength == 0, "silence ages out");
                ++songs;
            }
    int rigs = 0;
    std::set<int> movement;
    for (const auto &file : CatFile::all()) {
        const auto pet = file.open();
        expect(bool(pet), "test actor");
        SCPortrait standing{};
        sc_model_portrait(pet->motion(), SCIdle, .3, -.2, 120, &standing);
        SCOutput f{};
        f.clip = SCIdle;
        f.breath = 1;
        f.beat = .03;
        f.nextTick = .9;
        const auto initial = standing;
        Dance dance;
        const auto beat = Dance::manual(120, .25);
        for (int i = 0; i < 90; ++i) {
            standing = initial;
            dance.pose(pet->motion(), beat, standing, f, 1./60, false);
        }
        expect(dance.mix > .99 && f.breath == 0 && f.beat == 0 && f.nextTick <= 1./60 &&
               std::memcmp(standing.skin, initial.skin, sizeof standing.skin) && standing.span == initial.span &&
               standing.anchor.x == initial.anchor.x && standing.anchor.y == initial.anchor.y,
               "pose only, with live timing");
        f.clip = SCWalk;
        for (int i = 0; i < 60; ++i) {
            standing = initial;
            dance.pose(pet->motion(), beat, standing, f, 1./60, false);
        }
        expect(std::abs(dance.mix - .22) < .001, "soft walking blend");
        for (int i = 0; i < 45; ++i)
            dance.pose(pet->motion(), beat, standing, f, 1./60, true);
        expect(dance.mix == 0, "interaction fades dance");
        for (auto clip : {SCSleep, SCLoading, SCSpin}) {
            f.clip = clip;
            standing = initial;
            dance.pose(pet->motion(), beat, standing, f, .1, false);
            expect(!std::memcmp(&standing, &initial, sizeof standing), "incompatible action protected");
        }
        f.clip = SCIdle;
        f.holding = 1;
        standing = initial;
        dance.pose(pet->motion(), beat, standing, f, .1, false);
        expect(!std::memcmp(&standing, &initial, sizeof standing), "held prop protected");
        movement.insert(pet->movement());
        ++rigs;
    }
    expect(rigs == 118 && movement.size() == 14, "all animals and movement guides");
    std::printf("PASS %d synthetic rhythms, 181 manual tempos, %d animals across 14 rigs, protected routes, explicit identities, "
                "opt-in and removal. No live input or audio.\n", songs, rigs);
}
