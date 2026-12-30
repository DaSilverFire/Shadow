#include "Pages.hpp"
#include "PetFraming.hpp"

namespace win {
void Pages::openRhythm() {
    if (draft || browsing || booth) return;
    turn(Page::Settings);
    topic = 2;
    rhythmOpen = true;
    musicTab = true;
    rhythmApp = prefs.rhythm.rules.empty() ? wstring{} : prefs.rhythm.rules.begin()->first;
    demoRunning = !ui.reduced;
    demoStart = demoRunning ? now : 0;
    stopRhythmDemo();
    ui.forget();
    ui.again();
}

void Pages::rhythmSettings() {
    const bool panel = where == Where::Panel;
    const auto outer = ui.look;
    const auto width = std::min(912., all.w - (panel ? 36. : 56.));
    const Box bar{(all.w - width) * .5, head + (panel ? 5. : 10.), width, 36};
    ui.enabled = !confirmAudio;
    ui.words(L"Beats", {bar.x, bar.y, width - 86, 36}, {panel ? 21. : 25., 850}, ui.look.ink());
    const Box done{bar.right() - 80, bar.y, 80, 36};
    ui.describe(id("rhythm done"), done, L"Done");
    if (ui.press(id("rhythm done"), done, Press::strong(36), L"Done") ||
        (!confirmAudio && ui.take(VK_ESCAPE))) {
        stopRhythmDemo();
        rhythmOpen = false;
        rhythmTaps = {};
        ui.forget();
        ui.focusKey(id("rhythm games"));
        ui.again();
        return;
    }
    const double y = bar.bottom() + (panel ? 8. : 14.);
    const double h = std::min(490., all.h - y - (panel ? foot + 9 : 20));
    const Box card{panel ? bar.x : bar.right() - 359, y, panel ? width : 359., h};
    ui.fill(card, outer.card(), 22);
    ui.look = outer.onCard();
    auto area = card.in(panel ? 13 : 17);
    const int source = ui.segments(id("beat source"), {area.x, area.y, area.w, 33}, {L"Music", L"Games"},
                                   musicTab ? 0 : 1);
    if (source >= 0 && (source == 0) != musicTab && !confirmAudio) {
        stopRhythmDemo();
        musicTab = source == 0;
        rhythmTaps = {};
        demoStart = demoRunning ? now : 0;
        ui.again();
    }
    area.y += 43;
    area.h -= 43;
    auto &rules = prefs.rhythm.rules;
    auto &player = prefs.rhythm.player;
    auto it = rules.find(rhythmApp);
    GameTempo *selected = musicTab            ? (player ? &player->timing : nullptr)
                          : it != rules.end() ? &it->second
                                              : nullptr;
    const bool automatic = selected && selected->automatic;
    int &bpm = selected ? selected->bpm : demoBpm;
    const bool tight = area.h < 366;
    const double step = tight ? 40. : 46.;
    const auto title =
        selected ? selected->name : wstring(musicTab ? L"Choose a player or browser" : L"Add a game");
    const Box app{area.x, area.y, area.w - (selected ? 45 : 0), 36};
    ui.describe(id("rhythm apps"), app, title);
    if (ui.press(id("rhythm apps"), app, Press::pill(8, 14), title, selected ? Icon::Down : Icon::Plus)) {
        stopRhythmDemo();
        vector<wstring> list = musicTab
                                   ? vector<wstring>{L"Choose an open app…", L"Choose an installed app…"}
                                   : vector<wstring>{L"Add an open game…", L"Add an installed game…"};
        if (!musicTab && !rules.empty())
            list.emplace_back();
        if (!musicTab)
            for (const auto &[key, rule] : rules) {
                const auto duplicate = std::count_if(rules.begin(), rules.end(), [&](const auto &v) {
                                           return v.second.name == rule.name;
                                       }) > 1;
                list.push_back(duplicate ? rule.name + L" · " + key.substr(key.find(L':') + 1)
                                         : rule.name);
            }
        const int choice = house.audition(list);
        if (choice == 0 || choice == 1) {
            pickingInstalled = choice == 1;
            choosing = true;
        } else if (!musicTab && choice >= 3 && size_t(choice - 3) < rules.size()) {
            rhythmApp = std::next(rules.begin(), choice - 3)->first;
            rhythmTaps = {};
            demoStart = demoRunning ? now : 0;
            ui.again();
        }
    }
    if (selected) {
        const Box remove{area.right() - 36, app.y, 36, 36};
        ui.describe(id("remove rhythm"), remove, L"Remove " + title);
        if (ui.press(id("remove rhythm"), remove, Press::disc(36), L"", Icon::Bin,
                     musicTab ? L"Stop following this player" : L"Remove this game")) {
            stopRhythmDemo();
            if (musicTab)
                player.reset();
            else {
                rules.erase(it);
                rhythmApp = rules.empty() ? wstring{} : rules.begin()->first;
            }
            rhythmTaps = {};
            changed();
            ui.look = outer;
            return;
        }
    }
    const Box modes{area.x, app.y + step, area.w, 36};
    if (selected) {
        const int choice =
            ui.segments(id("rhythm mode"), modes, {L"My tempo", L"Detect beats"}, automatic);
        if (choice >= 0 && choice != int(automatic))
            stopRhythmDemo();
        if (choice == 1 && !automatic)
            confirmAudio = true;
        else if (choice == 0 && automatic) {
            selected->automatic = false;
            rhythmTaps = {};
            changed();
        }
    } else {
        const auto hint =
            musicTab ? L"Choose an app like Brave or Spotify to follow it in the background."
                     : L"Try osu!, Friday Night Funkin’, A Dance of Fire and Ice or Bits & Bops.";
        ui.paragraph(hint, modes, {13, 650}, ui.look.soft());
    }
    const int liveTempo =
        musicTab && selected && prefs.music && !ui.reduced && !prefs.pointerTheme.enabled
            ? house.musicBpm()
            : 0;
    const auto label = std::to_wstring(bpm) + L" BPM";
    const Box value{area.x, modes.y + step + 2, area.w, 32};
    if (!automatic) {
        const Box tap{area.right() - 117, value.y, 117, 32};
        ui.describe(id("tap tempo"), tap, L"Tap tempo");
        if (ui.press(id("tap tempo"), tap, Press::pill(7, 13), L"Tap tempo", Icon::Hand)) {
            if (int tempo = rhythmTaps.tap(now)) {
                bpm = tempo;
                if (selected) changed();
            }
            demoStart = demoRunning ? now : 0;
            ui.again();
        }
        ui.words(label, {value.x, value.y, value.w - 120, value.h}, {21, 850}, ui.look.ink());
        const Box slider{area.x, value.y + 34, area.w, 30};
        double speed = bpm;
        ui.describe(id("rhythm bpm"), slider, L"Tempo, " + label, Ui::Role::Slider);
        const auto change = ui.slide(id("rhythm bpm"), slider, speed, 60, 240, 1);
        if (change.changed) {
            bpm = int(std::lround(speed));
            rhythmTaps = {};
            demoStart = demoRunning ? now : 0;
            ui.again();
        }
        if (change.ended && selected) changed();
    } else {
        ui.words(liveTempo  ? std::to_wstring(liveTempo) + L" BPM"
                 : musicTab ? L"Waiting for a beat"
                            : L"Follow the beat",
                 value, {18, 850}, ui.look.ink());
        ui.paragraph(
            musicTab
                ? L"Follows just this app, even in the background. My tempo turns off audio analysis."
                : L"Follows this game while it’s in front. My tempo turns off audio analysis.",
            {value.x, value.bottom(), value.w, 51}, {13, 600}, ui.look.soft());
    }
    const double note = value.y + (automatic ? 88 : 72);
    const Box hint{area.x, note, area.w, 54};
    const bool liveAllowed = house.preview && !musicTab && !panel && selected && !confirmAudio &&
                             prefs.enabled && prefs.music && !ui.reduced && !prefs.pointerTheme.enabled;
    if (!liveAllowed && liveDemo) stopRhythmDemo();
    const auto message =
        !prefs.music                 ? L"Turn Music on in Reactions to dance."
        : ui.reduced                 ? L"Dancing is paused while Reduce Motion is on."
        : prefs.pointerTheme.enabled ? L"Choose a pointer with a pet to dance."
        : musicTab && !selected ? L"Try the tempo here. Choosing a player turns Music on. You decide "
                                  L"whether to detect beats."
        : musicTab && house.preview
            ? L"This preview is silent. The desktop app follows your selected player."
        : musicTab && automatic
            ? L"Play a song in the chosen app. If the beat stays quiet, try My tempo."
        : musicTab
            ? L"Your pet dances at this speed when the player is audible. Only the volume meter is used."
        : house.preview && panel
            ? L"Open the main window to try a selected game. The demo here is silent."
        : house.preview && !liveDemo && !selected
            ? L"The demo is silent. Tap along with a song, then add a game to save its tempo."
        : house.preview && !liveDemo && automatic
            ? L"Try the game below, then switch to it. If no beat appears, use My tempo."
        : house.preview && !liveDemo
            ? L"Try the game below, then switch to it. My tempo checks only the volume meter."
        : house.preview
            ? L"Keep this page open and switch to the selected game. Leaving the page stops the test."
        : automatic ? L"If Windows can’t isolate the game audio, choose My tempo."
                    : L"The dance starts when this game is in front and playing sound. My tempo uses "
                      L"the volume meter.";
    ui.paragraph(message, hint, {13, 550}, ui.look.soft());

    // The ordinary demonstration is silent. Even a saved Automatic rule
    // cannot start a test without a separate, session-only action here.
    if (!musicTab && house.preview && !panel && selected) {
        const Box test{area.x, area.bottom() - 36, area.w, 36};
        const bool enabled = ui.enabled;
        ui.enabled &= liveAllowed;
        const auto caption = liveDemo ? L"Stop game test" : L"Try the selected game";
        ui.describe(id("rhythm game test"), test, caption, Ui::Role::Check, bool(liveDemo));
        if (ui.press(id("rhythm game test"), test, Press::pill(9, 14), caption, Icon::Gamepad)) {
            if (liveDemo) stopRhythmDemo();
            else {
                liveDemo = std::make_unique<GameAudio>();
                demoCheck = 0;
            }
            ui.again();
        }
        ui.enabled = enabled;
    }
    const Box stage = panel ? Box{area.x, hint.bottom() + 3, area.w, area.bottom() - hint.bottom() - 3}
                            : Box{bar.x, y, card.x - bar.x - 16, h};
    ui.look = outer;
    if (!panel) {
        ui.fill(stage, outer.card(), 22);
        ui.look = outer.onCard();
    }
    const bool demo = demoRunning && !ui.reduced && prefs.enabled && !confirmAudio;
    // While paused demoStart stores elapsed seconds. Preserve the exact
    // step when pausing and returning, including the foot on the ground.
    const double elapsed = demoRunning ? std::max(0., now - demoStart) : demoStart;
    SCBeat beat = Dance::manual(liveTempo && automatic ? std::clamp(liveTempo, 60, 240) : bpm,
                                ui.reduced ? 0. : elapsed);
    if (musicTab && selected && !house.preview)
        ui.again(.40);
    if (liveDemo && selected) {
        const auto front = GetForegroundWindow();
        if (demoWindow != front || now >= demoCheck) {
            demoGame = Program::from(front);
            demoWindow = front;
            demoCheck = now + .4;
        }
        const bool match = front && demoGame.identity() == rhythmApp &&
                           prefs.rhythm.find(demoGame) == selected && !prefs.excluded.contains(demoGame.exe);
        liveDemo->follow(demoGame, match ? selected : nullptr, true);
        beat = liveDemo->read(win::now());
        ui.again(beat.strength > 0 ? 1. / 60 : .08);
    }
    const bool plays = liveDemo ? beat.strength > 0 : demo;
    if (!panel) {
        const wstring status = liveTempo   ? L"Music · " + std::to_wstring(liveTempo) + L" BPM"
                               : !liveDemo ? L"Try the beat"
                               : plays     ? std::to_wstring(std::lround(beat.bpm)) + L" BPM"
                               : !liveDemo->tracking() ? L"Switch to your game"
                               : automatic             ? L"Finding the beat…"
                                                       : L"Waiting for playback…";
        ui.words(status, {stage.x + 17, stage.y + 13, stage.w - 34, 29}, {18, 820}, ui.look.ink());
    }
    const double side = std::max(0., std::min(stage.w - 20., stage.h - (panel ? 4. : 102.)));
    const Spot center = panel ? Spot{stage.x + side / 2, stage.middle().y}
                              : Spot{stage.middle().x, stage.middle().y - 5.};
    if (current && side > 35) {
        const Box plate = Box::around(center, side, side);
        const double scale = .75;
        const double root = .77;
        SCPortrait pose{};
        sc_model_portrait(current->motion(), SCIdle, .085, -.26, side * scale * k, &pose);
        sc_rhythm_pose(current->motion(), beat, 1., &pose);
        const RECT clip{LONG(stage.x * k), LONG(stage.y * k), LONG(stage.right() * k), LONG(stage.bottom() * k)};
        ui.lift();
        studio.draw(*current, pose, *ui.page, center.x * k, (plate.y + side * root) * k,
                    !current->paleLine, true, &clip);
        ui.lower();
    }
    const double centerX = panel ? stage.x + (stage.w + side) * .5 : center.x;
    const double line = panel ? center.y : stage.bottom() - 33;
    if (stage.h >= 35) {
        const Box pause{centerX - 56, line - 17, 34, 34};
        const auto enabled = ui.enabled;
        ui.enabled &= !liveDemo && !ui.reduced && prefs.enabled;
        ui.describe(id("rhythm play"), pause, plays ? L"Pause the dance" : L"Play the dance");
        if (ui.press(id("rhythm play"), pause, Press::disc(34), L"", plays ? Icon::Pause : Icon::Play)) {
            demoStart = demoRunning ? elapsed : now - elapsed;
            demoRunning = !demoRunning;
        }
        ui.enabled = enabled;
        for (int i = 0; i < 2; ++i) {
            const double age = std::fmod(beat.phase * 2 + 2 - i, 2.);
            const double pulse = plays ? std::exp(-age * 5.) : 0.;
            ui.icon(Icon::Paw, {centerX + 7 + i * 32, line - pulse * 2},
                    16 + pulse * 6, mix(ui.look.ink(.26), ui.look.strong(), pulse));
        }
    }
    if (plays) ui.again(1. / 30.);
    ui.look = outer;
    ui.enabled = true;
    if (confirmAudio && selected) {
        const Box room{12, head, all.w - 24, all.h - head - (panel ? foot + 8 : 14)};
        auto in = ui.card(L"Detect beats?", room, 432, 303, confirmAudio, false);
        ui.words(title, {in.x, in.y, in.w, 24}, ui.fitted(title, {16, 800}, in.w, .7), ui.look.ink());
        const auto caption =
            musicTab ? L"Shadow can analyze this app’s playback and its child processes, even in the "
                       L"background. This may include other tabs. Audio stays in memory and is never "
                       L"saved or sent. My tempo uses only volume levels."
            : house.preview ? L"The game test uses audio from this game and its child processes while "
                              L"the game is in front. Nothing is recorded or sent."
                            : L"Shadow analyzes audio from this game and its child processes while the "
                              L"game is in front. Audio stays in memory and is never saved or sent. My "
                              L"tempo uses only volume levels.";
        ui.paragraph(caption, {in.x, in.y + 30, in.w, in.h - 78}, {14, 600}, ui.look.ink());
        const double w = (in.w - 10) / 2;
        const Box cancel{in.x, in.bottom() - 39, w, 39}, allow{in.right() - w, in.bottom() - 39, w, 39};
        ui.describe(id("rhythm decline"), cancel, L"My tempo");
        ui.describe(id("rhythm allow"), allow, L"Detect beats");
        if (ui.press(id("rhythm decline"), cancel, Press::pale(39), L"My tempo"))
            confirmAudio = false;
        if (ui.press(id("rhythm allow"), allow, Press::strong(39), L"Detect beats") && confirmAudio) {
            selected->automatic = true;
            confirmAudio = false;
            changed();
        }
        ui.level = 0;
        ui.look = outer;
    }
}
} // namespace win
