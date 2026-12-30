#pragma once
// In-memory input to the editor only. The file picker, foreground program
// and game audio source are never opened by these tests.
void rhythmControls(Studio &studio, const fs::path &out) {
    for (int pass = 0; pass < 3; ++pass) {
        const bool compact = pass == 0;
        const Size size = compact ? Size{762, 500} : pass == 1 ? Size{1040, 660} : Size{862, 541};
        const double scale = pass == 2 ? 1.5 : 1.;
        const Size physical{int(std::lround(size.wide * scale)), int(std::lround(size.high * scale))};
        auto canvas = studio.canvas(physical);
        expect(bool(canvas), "surface");
        scope = "rhythm controls " + std::to_string(pass);
        const auto label = L"Trial-" + std::to_wstring(pass);
        House house;
        house.preview = false;
        house.issue = [](const wstring &text) { throw std::runtime_error(narrow(text)); };
        const auto game = Program::fileId(L"C:\\Sample\\Game.exe");
        bool musicPicker = true;
        house.programs = [&] {
            return vector<std::pair<wstring, wstring>>{{game, musicPicker ? L"Brave" : L"Bits & Bops"}};
        };
        house.audition = [](const vector<wstring> &) { return 0; };
        Prefs prefs;
        prefs.music = true;
        Pages pages(studio, prefs, house);
        auto &ui = pages.ui;
        double t = 7.;
        Where where = Where::Window;
        const auto frame = [&] {
            pages.draw(*canvas, scale, t += .04, where, pass == 1);
            expect(pages.isFine(), "frame");
            std::set<Id> controls;
            const double w = canvas->size.wide / scale, h = canvas->size.high / scale;
            for (const auto &control : ui.controls) {
                if (!control.enabled) continue;
                const auto box = control.box;
                if (box.w <= 0 || box.h <= 0 || box.x < -.6 || box.y < -.6 ||
                    box.right() > w + .6 || box.bottom() > h + .6 || control.name.empty() ||
                    !controls.insert(control.key).second)
                    throw std::runtime_error(scope + " bad control " + narrow(control.name));
            }
        };
        const auto find = [&](Id key) {
            for (const auto &c : ui.controls) if (c.key == key && c.enabled) return c;
            throw std::runtime_error(scope + " missing " + std::to_string(key));
        };
        const auto use = [&](Id key) {
            const auto c = find(key);
            expect(ui.assist(c.key, true), "assist");
            frame();
            frame();
        };
        const auto click = [&](Id key) {
            const auto p = find(key).box.middle();
            ui.feed({Event::Move, p});
            ui.feed({Event::Down, p, SCPrimary});
            ui.feed({Event::Up, p, SCPrimary});
            frame();
            frame();
            frame();
        };
        const auto image = [&](const wchar_t *step) {
            frame();
            shot(studio, *canvas, out, label + L"-" + step);
        };
        if (pass == 2) {
            const auto side = int(std::lround(Pages::panelWide * scale));
            canvas = studio.canvas({side, int(std::lround(Pages::height(Page::Settings) * scale))});
            where = Where::Panel;
        }
        pages.turn(Page::Settings);
        pages.topic = 2;
        ui.reduced = false;
        frame();
        image(L"reactions");
        use(id("rhythm games"));
        expect(pages.inRhythm() && prefs.rhythm.rules.empty(), "no default listeners");
        expect(pages.pickingPlayer() && !prefs.rhythm.player, "music starts without an app");
        image(L"music");
        prefs.music = false;
        click(id("rhythm apps"));
        expect(prefs.music && prefs.rhythm.player && !prefs.rhythm.player->timing.automatic &&
                   prefs.rhythm.player->identity == game && prefs.rhythm.rules.empty(),
               "manual before consent");
        image(L"player-permission");
        use(id("rhythm decline"));
        expect(!prefs.rhythm.player->timing.automatic, "no analysis after decline");
        use(Ui::choiceKey(id("rhythm mode"), 1));
        use(id("rhythm allow"));
        expect(prefs.rhythm.player->timing.automatic, "player analysis separately approved");
        image(L"player-automatic");
        use(Ui::choiceKey(id("beat source"), 1));
        musicPicker = false;
        expect(!pages.pickingPlayer() && prefs.rhythm.rules.empty(), "separate game list");
        image(L"demo");
        click(id("rhythm apps"));
        expect(!prefs.rhythm.rules.at(game).automatic, "manual before approval");
        image(L"permission");
        use(id("rhythm decline"));
        expect(!prefs.rhythm.rules.at(game).automatic, "declined");
        use(Ui::choiceKey(id("rhythm mode"), 1));
        expect(!prefs.rhythm.rules.at(game).automatic, "automatic needs a second confirmation");
        use(id("rhythm allow"));
        expect(prefs.rhythm.rules.at(game).automatic, "consent for this test rule");
        image(L"automatic");
        use(Ui::choiceKey(id("rhythm mode"), 0));
        use(id("tap tempo"));
        t += .32;
        use(id("tap tempo"));
        expect(prefs.rhythm.rules.at(game).bpm == 150 && !prefs.rhythm.rules.at(game).automatic,
               "150 BPM applied to game");
        image(L"tempo");
        if (pass == 0) {
            // Two steps at 150 BPM. Record the real 25 Hz drawing path,
            // with pause and resume delivered through the button itself.
            for (int i = 0; i < 20; ++i) {
                frame();
                shot(studio, *canvas, out, L"Pulse-" + std::to_wstring(100 + i));
            }
            use(id("rhythm play"));
            const auto paused = pixels(studio, *canvas);
            for (int i = 0; i < 8; ++i) frame();
            const auto still = pixels(studio, *canvas);
            const auto changes = [&](const Bytes &a, const Bytes &b) {
                int count = 0;
                for (int y = 150; y < 420; ++y)
                    for (int x = 40; x < 340; ++x) {
                        const auto offset = 4 * (y * size.wide + x);
                        if (std::abs(int(a[offset]) - b[offset]) > 12) ++count;
                    }
                return count;
            };
            expect(changes(paused, still) < 16, "pause freezes the pose");
            use(id("rhythm play"));
            for (int i = 0; i < 5; ++i) frame();
            expect(changes(paused, pixels(studio, *canvas)) > 200, "preview dance resumes");
        }
        use(id("remove rhythm"));
        expect(prefs.rhythm.rules.empty(), "remove rule and consent");
        use(Ui::choiceKey(id("beat source"), 0));
        expect(pages.pickingPlayer() && prefs.rhythm.player && prefs.rhythm.player->timing.automatic,
               "game changes leave music alone");
        use(Ui::choiceKey(id("rhythm mode"), 0));
        expect(!prefs.rhythm.player->timing.automatic, "disable detection");
        use(id("tap tempo"));
        t += .32;
        use(id("tap tempo"));
        expect(prefs.rhythm.player->timing.bpm == 150, "player tempo from taps");
        image(L"player-manual");
        use(id("remove rhythm"));
        expect(!prefs.rhythm.player, "remove player and consent");
        use(id("rhythm done"));
        expect(!pages.inRhythm(), "close game timing");
        const auto finalPage = pixels(studio, *canvas);
        expect(!finalPage.empty(), "read final settings frame");
        pages.arrowsTab();
        frame();
        use(Ui::choiceKey(id("cursor type"), 4));
        image(L"cursor-tools");
        for (int i = 0; i < 15; ++i) {
            const auto cell = find(id("cursor tool", i)).box;
            const auto cursor = pages.toolAt(cell.middle(), false);
            expect(cursor != Arrow::None, "tool preview accepts the pointer");
            if (i == 2) {
                expect(cursor == Arrow::Grab && pages.toolAt(cell.middle(), true) == Arrow::Grabbing,
                       "curl on press, even without pointer motion");
                ui.feed({Event::Down, cell.middle(), SCPrimary});
                frame();
                image(L"held");
                ui.feed({Event::Up, cell.middle(), SCPrimary});
                frame();
                expect(pages.toolAt(cell.middle(), false) == Arrow::Grab,
                       "release restores the open paw");
            }
        }
        const auto last = find(id("cursor tool", 14)).box.middle();
        expect(pages.toolAt(last, false) == Arrow::Remove, "last tool remains reachable");
        use(id("dot done"));
        expect(pages.toolAt(last, false) == Arrow::None, "closing releases the samples");
        std::printf("PASS %s, silent demo, permission, tap tempo, manual and removal\n", scope.c_str());
    }
}
