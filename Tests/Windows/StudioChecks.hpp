#pragma once
// Real pages, sanitized settings and deterministic clocks. No desktop service,
// screen capture, operating-system events, timers, shared files or clipboard.
void lifeChecks() {
    Routines r;
    expect(!r.every && !r.idleTricks && r.minutes == 25 && r.favorite == SCTrickHighFive,
           "Studio defaults are quiet");
    for (int minutes = 1; minutes <= 120; ++minutes) {
        r.minutes = minutes;
        r.sanitize();
        FocusClock f;
        f.start(703.25, r);
        expect(f.running() && f.phase == FocusClock::Focus && f.duration == 60 * minutes,
               "adjustable focus length");
        f.pause(730.25);
        const auto left = f.left(730.25);
        expect(f.paused && !f.advance(400000) && f.left(400000) == left, "pause ignores elapsed time");
        f.pause(400000);
        expect(!f.paused && f.end == 400000 + left && f.remaining(f.end - .01, minutes) == L"00:01",
               "resume retains subsecond deadline");
        expect(!f.advance(f.end - .01) && f.advance(f.end) && !f.advance(f.end + 1) &&
                   f.phase == FocusClock::Done && f.fraction(f.end) == 1,
               "single completion");
        f.start(f.end + 5, r, true);
        expect(f.duration == 300 && f.rest && f.phase == FocusClock::Break && f.advance(f.end + 999) &&
                   !f.advance(f.end + 1200),
               "one optional five-minute break");
        f.reset();
        expect(!f.running() && !f.advance(1.e9), "cancel clears the deadline");
    }
    r = {true, -1, 42, 444};
    r.sanitize();
    expect(r.minutes == 25 && !r.every && r.favorite == SCTrickHighFive, "invalid options recover");
    r.favorite = SCTrickHeartPaws;
    for (int sit = 1; sit <= 60; ++sit) {
        DeskTricks tricks;
        double time = 4600;
        const auto ask = [&](double idle, bool safe = true, bool input = false, bool allowed = true) {
            return tricks.decide(time, idle, L"Shadow", r, sit, safe, input, allowed);
        };
        const auto at = DeskTricks::threshold(sit);
        expect(!ask(at - .01) && !ask(at, false) && !ask(at, true, true) && !ask(at, true, false, false),
               "defer through protection, input, games and focus");
        expect(at < sit && ask(at) == r.favorite && ask(at + .01) == r.favorite,
               "short sit and engine retry before acknowledged");
        tricks.started(r.favorite, time);
        expect(!ask(at) && !ask(.01), "one trick per quiet stretch");
        time += 89;
        expect(!ask(at), "quiet cooldown");
        time += 1;
        expect(ask(at) == r.favorite && !ask(sit), "new quiet interval");
        tricks.pending = {L"Shadow", SCTrickWiggle, time + 5};
        expect(!ask(.05) && !ask(.19, false) && ask(.19) == SCTrickWiggle,
               "manual choice survives closing menu");
        tricks.started(SCTrickWiggle, time);
        expect(!tricks.pending.kind, "consume only when started");
        tricks.pending = {L"Shadow", SCTrickStarJump, time + 5, true};
        expect(!ask(.19, false) && ask(.19) == SCTrickStarJump && tricks.pending.sparkles,
               "the manual New Year action waits for a clear desktop");
        tricks.started(SCTrickStarJump, time);
        expect(!tricks.pending.sparkles && !tricks.pending.kind, "sparkles are single use");
        tricks.pending = {L"Shadow", SCTrickStarJump, time + 5, true};
        expect(!ask(.25, true, true) && !tricks.pending.sparkles, "interruption cancels the whole request");
        tricks.pending = {L"Shadow", SCTrickStarJump, time + 5};
        expect(ask(.22) == SCTrickStarJump && !tricks.pending.sparkles, "ordinary jumps stay undecorated");
        tricks.started(SCTrickStarJump, time);
        for (const auto pet : {L"Shadow", L"Biscuit"}) {
            tricks.pending = {pet, SCTrickStarJump, time + 3};
            expect(!ask(.4, true, wstring(pet) == L"Shadow") && !tricks.pending.kind,
                   "new activity and pet switches discard stale actions");
        }
        tricks.pending = {L"Shadow", SCTrickTiptoe, time};
        expect(!ask(1) && !tricks.pending.kind, "no late surprises");
    }
    for (const auto &palette : studioPalettes) {
        DotStyle original;
        original.diameter = 17;
        original.innerPercent = 63;
        original.decor.motion = TipMotion::Pulse;
        original.decor.trail = TipTrail::Tracks;
        const auto styled = palette.sample(original);
        expect(styled.diameter == original.diameter && styled.innerPercent == original.innerPercent &&
                   styled.text == original.text && styled.arrows == original.arrows &&
                   styled.decor.trail == TipTrail::Tracks && styled.decor.motion == TipMotion::Pulse &&
                   styled.inner == palette.inside && styled.decor.shape == palette.shape &&
                   styled.decor.click == palette.click,
               "palette only changes appearance and click");
    }
    const wstring group = L"👨‍👩‍👧‍👦";
    wstring text;
    for (int n = 0; n < 33; ++n)
        text += group;
    photo::Shot shot;
    shot.caption = text;
    expect(shot.inscription() == text.substr(0, group.size() * 32), "32 whole joined emoji");
    Prefs p;
    Profile design;
    design.base = L"Shadow";
    design.nickname = L"Star";
    design.made = 47234;
    design.movement = SCSpeciesFox;
    design.motion = playful;
    design.favorite = Greeting::Show;
    design.page = 0xdababa;
    design.finish.eyes = 0x012345;
    design.finish.ears = Finish::Tilted;
    PetKey start, end;
    start.set(0, .45);
    end.set(0, .1);
    end.at = 1;
    design.animations = checkedActions({{L"Hello", SCPerk, {start, end}, .74}});
    const auto id = Prefs::newId();
    p.keep(id, design);
    p.choose(id);
    auto &book = p.lookbook;
    expect(!book.capture(p, L"    "), "empty look rejected");
    for (size_t i = 0; i < Lookbook::limit; ++i) {
        const auto item = studioOutfits[i % std::size(studioOutfits)].look(p);
        p.keep(id, item.dressed(p.profile()));
        expect(book.capture(p, L"Look " + std::to_wstring(i / 2)), "capture separate versions of a named look");
        expect(item.matches(p) && p.profile().base == design.base &&
                   p.profile().nickname == design.nickname && p.profile().motion == playful &&
                   p.profile().movement == SCSpeciesFox && p.profile().favorite == design.favorite &&
                   p.profile().animations == design.animations && p.profile().made == design.made &&
                   p.profile().finish.eyes == design.finish.eyes &&
                   p.profile().finish.ears == design.finish.ears && !p.profile().finish.setAction(),
               "wear a preset without replacing identity, pose book, motion or coat");
    }
    expect(!book.capture(p, L"Overflow") && book.forPet(id).size() == 18, "bounded shelf");
    const auto original = book.forPet(id);
    const auto removed = book.remove(id, 7);
    expect(removed && book.forPet(id).size() == 17 && book.restore(*removed) &&
               original == book.forPet(id) && !book.restore(*removed),
           "delete and restore original position once");
    p.choose(L"Biscuit");
    expect(!original.front().fits(p) && book.forPet(p.cat).empty() && book.capture(p, L"Look 1"),
           "separate looks by pet");
    p.remove(id);
    expect(book.forPet(id).empty() && book.forPet(p.cat).size() == 1,
           "deleting one design leaves others alone");
    p.routines.every = 5;
    Rotation rotation;
    p.favoritePets = {L"Shadow"};
    expect(!Rotation::next(p), "insufficient favorites");
    p.favoritePets.insert(L"Biscuit");
    p.favoritePets.insert(L"Missing from catalog");
    expect(Rotation::installed(p).size() == 2, "ignore unavailable favorites");
    rotation.reset(p, 300);
    expect(!rotation.advance(p, 599.9, true) && !rotation.advance(p, 600, false) &&
               !rotation.advance(p, 629, true) && rotation.advance(p, 630, true) && p.cat == L"Shadow",
           "defer busy visit for 30 seconds");
    p.restoreID = L"Jun";
    expect(!rotation.advance(p, 930, true) && p.restoreID == L"Jun", "do not interrupt recovery");
    p.restoreID.clear();
    p.enabled = false;
    expect(!rotation.advance(p, 960, true), "pause defers visits");
    p.enabled = true;
    expect(rotation.advance(p, 990, true) && p.cat == L"Biscuit" && !rotation.advance(p, 990, true),
           "one visit per interval");
    p.routines.every = 0;
    expect(!rotation.advance(p, 2000, true) && !rotation.due, "rotation off");
    std::printf("PASS %d Studio logic checks, 120 session durations, 60 sit delays, 18 saved looks, "
                "12 collections, 6 cursor presets and safe visits\n",
                checks);
    std::fflush(stdout);
}

void actorChecks() {
    expect(sc_trick_count() == 8 && CatFile::all().size() == 118, "complete Studio cast");
    int actors = 0, poses = 0, plays = 0;
    for (const auto &file : CatFile::all()) {
        const auto pet = file.open();
        expect(pet && pet->name == file.name, "open Studio body");
        ++actors;
        for (int kind = 1; kind <= sc_trick_count(); ++kind) {
            for (double side : {-1., 1.}) {
                for (double phase : {0., sc_trick_peak(kind), 1.}) {
                    SCPortrait p{};
                    sc_model_trick(pet->motion(), kind, phase, side, .085, side * pi / 4, 120, &p);
                    expect(p.boneCount > 0 && p.poolCount >= 7 &&
                               std::isfinite(p.span + p.head.x + p.head.y) && p.span > 0,
                           "finite trick geometry on both paws");
                    ++poses;
                }
            }
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> live(sc_create(918), &sc_destroy);
            auto *c = live.get();
            sc_use_model(c, pet->motion());
            sc_cursor_mode(c, 2);
            SCInput input{};
            input.screen = {-1920, 0, 1920, 1080};
            input.pointer = {-555, 386};
            input.scale = 1.25;
            auto options = sc_defaults();
            options.idleDelay = 15;
            // A high cumulative key count is not fresh activity on every frame.
            sc_tell(c, {0, 0, 0, 0xfffffe10u});
            const auto step = [&] {
                input.now += 1. / 60;
                return sc_step(c, options, input);
            };
            for (int i = 0; i < 60; ++i)
                step();
            sc_trick(c, kind, 1);
            for (int i = 0; i < 21; ++i)
                step();
            expect(sc_trick_active(c) == kind && !sc_flourish_active(c),
                   "live trick independent of costume");
            ++plays;
            if (kind % 2)
                input.pressed = SCPrimary;
            else
                input.pointer.x += 31;
            const auto result = step();
            expect(!sc_trick_active(c) && result.hotspot.x == input.pointer.x &&
                       result.hotspot.y == input.pointer.y,
                   "real input interrupts, pointer stays exact");
        }
    }
    std::printf("PASS %d pets, %d sampled poses, %d live tricks and input interrupts\n", actors, poses,
                plays);
    std::fflush(stdout);
}

void studioChecks(Studio &studio, const wstring &folder) {
    lifeChecks();
    actorChecks();
    const int initial = checks;
    for (const auto compact : {false, true})
        for (const auto dark : {false, true}) {
            const auto where = compact ? Where::Panel : Where::Window;
            const Size size = compact ? Size{380, 636} : dark ? Size{762, 500} : Size{862, 541};
            Scene s(studio, dark, where, dark, compact ? 1.5 : 1.25, Page::Studio, size);
            const wstring label = wstring(compact ? L"Panel" : L"Window") + (dark ? L"Dark" : L"Light");
            auto &p = s.prefs;
            auto &pages = s.pages;
            const auto frame = [&](const wchar_t *name) {
                if (!folder.empty())
                    expect(s.save(folder + L"\\" + label + L"-" + name + L".png"), "save Studio sheet");
            };
            const auto click = [&](Id key) { s.click(s.center(key)); };
            const auto assist = [&](Id key) {
                if (!pages.ui.assist(key, true))
                    throw std::runtime_error("Studio missing action " + std::to_string(key));
                s.frame();
                s.frame();
            };
            const auto tool = [&](int i) { click(Ui::choiceKey(id("studio tools"), i)); };
            const auto inside = [&] {
                std::set<Id> found;
                for (const auto &item : pages.ui.controls) {
                    expect(item.key && !item.name.empty() && found.insert(item.key).second,
                           "every Studio control named once");
                    expect(item.box.x >= -.5 && item.box.right() <= size.wide + .5 &&
                               item.box.y >= -.5 && item.box.bottom() <= size.high + .5 &&
                               item.box.h > 0 && item.box.w > 0,
                           "Studio controls fit surface");
                }
            };
            p.playScene = dark ? 3 : 4;
            pages.turn(Page::Studio);
            s.frame();
            inside();
            s.key('3', false, true);
            expect(pages.page == Page::Settings, "Ctrl+3 still opens Settings");
            s.key('4', false, true);
            expect(pages.page == Page::Studio, "Ctrl+4 opens Studio");
            for (int i = 1; i <= sc_trick_count(); ++i) {
                const auto sign = s.life->side;
                click(id("studio trick", i));
                expect(s.life->trick == i && s.life->side != sign, "manual trick alternates paws");
                expect(pages.activeTrick() == i, "selected trick active on live Studio stage");
            }
            const int sign = s.life->side;
            click(id("studio trick", SCTrickHeartPaws));
            expect(s.life->side != sign && pages.activeTrick() == SCTrickHeartPaws,
                   "repeat on other paw");
            click(id("favorite trick"));
            expect(p.routines.favorite == SCTrickHeartPaws,
                   "favourite trick is independent of greeting");
            for (int i = 0; i < 15; ++i)
                s.frame(.065);
            frame(L"Tricks");
            click(id("random trick"));
            expect(s.life->trick != SCTrickHeartPaws, "surprise doesn't immediately repeat");
            pages.ui.reduced = true;
            tool(1);
            click(id("name look"));
            s.type(L"Morning");
            s.key(VK_RETURN);
            expect(p.lookbook.forPet(p.cat).size() == 1, "save look via Enter");
            const auto untouched = p.profile();
            for (int i = 0; i < 12; ++i) {
                const auto item = studioOutfits[i].look(p);
                assist(id("starter look", i));
                expect(item.matches(p) && !p.profile().face.empty() && !p.profile().finish.setAction(),
                       "wear every collection with new preview portrait");
            }
            assist(id("undo look"));
            expect(studioOutfits[10].look(p).matches(p), "undo a preset");
            assist(id("wear saved", 0));
            expect(p.profile() == untouched, "reapply original finish and page");
            assist(id("remove look", 0));
            expect(p.lookbook.forPet(p.cat).empty(), "remove through UI");
            assist(id("restore look"));
            expect(p.lookbook.forPet(p.cat).front().title == L"Morning", "undo deletion");
            assist(id("starter look", dark ? 2 : 0));
            pages.ui.jump(id("lookbook list"), 0);
            pages.ui.focusKey(0, false);
            s.frame();
            frame(L"Looks");
            tool(2);
            inside();
            click(id("focus preset", 0));
            click(id("focus shorter"));
            expect(p.routines.minutes == 4, "minus one minute");
            click(id("focus longer"));
            click(id("start focus"));
            auto &f = s.life->focus;
            expect(f.running() && f.duration == 300, "start 5 minutes");
            s.skip(81.42);
            s.frame();
            frame(L"Focus");
            click(id("pause focus"));
            expect(f.paused && f.held > 215 && f.held <= 219, "paused time");
            s.skip(550);
            click(id("pause focus"));
            expect(!f.paused && f.running(), "resume from pause");
            click(id("end focus"));
            expect(!f.running(), "end timer");
            tool(3);
            inside();
            for (const auto &v : pages.ui.controls)
                if (v.key == id("visit library") || v.key == id("next favorite"))
                    expect(v.box.bottom() < size.high - (compact ? Pages::foot + 10 : 12),
                           "Desk actions are visible without scrolling");
            const auto style = p.dot;
            for (int i = 0; i < 6; ++i) {
                click(id("studio ink", i));
                expect(p.dot == studioPalettes[i].sample(style), "cursor preset");
                click(id("undo ink"));
                expect(p.dot == style, "undo cursor preset");
            }
            click(id("occasional trick"));
            expect(p.routines.idleTricks, "opt in to occasional trick");
            expect(!pages.ui.assist(id("visit interval", 1), true), "do not rotate with no favorites");
            p.favoritePets = {L"Shadow", L"Biscuit"};
            s.frame();
            click(id("visit interval", 1));
            expect(p.routines.every == 5, "select visit interval");
            frame(L"Desk");
            const auto who = p.cat;
            click(id("next favorite"));
            expect(p.cat != who && p.available(p.cat), "next installed favorite");
            tool(0);
            s.key('P', true, true);
            expect(pages.inPhoto() && !pages.visitSafe(1e9), "photo keyboard shortcut blocks rotation");
            frame(L"Photo");
            if (!compact && !dark) {
                s.key('S', false, true);
                expect(s.photo && !s.photo->copy && !s.photo->png.empty() &&
                           s.photo->name.ends_with(L".png"),
                       "deliver Save PNG outside of drawing");
                s.key('C', false, true);
                expect(s.photo && s.photo->copy && !s.photo->png.empty(),
                       "deliver Copy outside of drawing");
            }
            s.key(VK_ESCAPE);
            expect(!pages.inPhoto() && pages.page == Page::Studio, "escape returns to Studio");
            click(id("open photo"));
            expect(pages.inPhoto(), "camera button");
            click(id("photo close"));
            expect(!pages.inPhoto(), "close photo via button");
            std::printf("PASS %s Studio, interactive stage, Looks, Focus, Desk, camera and keyboard\n",
                        narrow(label).c_str());
            std::fflush(stdout);
        }
    std::printf("PASS %d Studio controls, two scales, two layouts, two themes\n", checks - initial);
}
