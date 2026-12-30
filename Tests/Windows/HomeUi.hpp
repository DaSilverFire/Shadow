#pragma once
// Route events through the same controls as the window. These checks never
// open a desktop window, change a system cursor, or save a user preference.
void roomControls(Studio &studio) {
    const auto initial = checks;
    const auto key = [](const char *group, int n) { return Ui::choiceKey(id(group), n); };
    const auto click = [](Scene &s, Id one) { s.click(s.center(one)); };
    const auto checked = [](const Scene &s, Id one) {
        for (const auto &c : s.pages.ui.controls)
            if (c.key == one)
                return c.checked;
        return false;
    };
    const auto visible = [](const Scene &s, Id one) {
        return std::any_of(s.pages.ui.controls.begin(), s.pages.ui.controls.end(),
                           [&](auto &c) { return c.key == one && c.enabled; });
    };
    const auto inside = [&](const Scene &s, Size size) {
        std::set<Id> seen;
        for (const auto &c : s.pages.ui.controls) {
            if (!c.enabled)
                continue;
            if (c.box.x < -.5 || c.box.y < -.5 || c.box.right() > size.wide + .6 ||
                c.box.bottom() > size.high + .6 || c.box.w <= 0 || c.box.h <= 0 || c.name.empty()) {
                std::fprintf(stderr, "Control '%s' at %.1f,%.1f %.1fx%.1f on %dx%d\n",
                             narrow(c.name).c_str(), c.box.x, c.box.y, c.box.w, c.box.h, size.wide,
                             size.high);
                throw std::runtime_error("out of bounds or unnamed control");
            }
            expect(seen.insert(c.key).second, "no duplicate control identities");
        }
    };
    // The last hat starts a seventh page. At 175% the half-page stop
    // rounds down, so check the arrows as well as clicking the tile itself.
    {
        static_assert(int(Hat::trail) == 35 && int(Hat::orange) == 36);
        constexpr Size small{762, 500};
        Scene s(studio, false, Where::Window, false, 1.75, Page::Cats, small);
        s.pages.ui.reduced = true;
        s.frame();
        s.pages.customize();
        s.frame();
        s.sheet(L"Outfit");
        click(s, key("rack", 3));
        const int rack = int(Pages::Rack::Hats);
        const Id list = id("piece", rack), next = id("sheet after", rack);
        const Id fruit = Ui::choiceKey(list, int(Hat::orange));
        for (int i = 0; i < 6; ++i)
            click(s, next);
        inside(s, small);
        expect(visible(s, fruit) && !visible(s, next), "Orange on final hat page");
        click(s, fruit);
        expect(checked(s, fruit) && s.pages.portable().profile.finish.hat == Hat::orange,
               "choose Orange on a stock pet");
        click(s, id("sheet before", rack));
        expect(visible(s, Ui::choiceKey(list, int(Hat::trail))) && !visible(s, fruit),
               "previous hat page stays one step away");
        click(s, next);
        s.pages.ui.focusKey(list);
        s.frame();
        s.key(VK_LEFT);
        expect(s.pages.portable().profile.finish.hat == Hat::trail, "Trail hat before Orange");
        s.key(VK_RIGHT);
        click(s, id("done tailoring"));
        expect(s.prefs.profile().finish.hat == Hat::orange, "save Orange with Done");
    }
    for (bool dark : {false, true})
        for (Size size : {Size{762, 500}, Size{862, 541}, Size{1152, 720}, Size{762, 940}}) {
            Scene s(studio, false, Where::Window, dark, size.wide == 862 ? 1.25 : 1., Page::Cats, size);
            auto &pages = s.pages;
            s.prefs.pets[L"Shadow"].nickname = L"Blueberry Pancakes";
            pages.ui.reduced = true;
            s.frame();
            inside(s, size);
            const auto count = pages.home.paintings();
            expect(count > 0, "the seat is present");
            for (int i = 0; i < 4; ++i)
                s.frame();
            expect(pages.home.paintings() == count, "pet motion reuses the scenery");
            click(s, id("pause"));
            expect(!s.prefs.enabled, "pause");
            click(s, id("pause"));
            expect(s.prefs.enabled && pages.home.paintings() == count, "resume leaves room cached");
            click(s, id("quick favorite"));
            expect(s.prefs.favoritePets.contains(L"Shadow"), "favorite shortcut");
            click(s, id("create"));
            expect(pages.isCustomizing() && s.createRequests == 1, "creator from the portrait row");
            inside(s, size);
            const auto name = pages.portable().profile.nickname;
            click(s, id("rename pet"));
            s.type(L"River");
            expect(pages.portable().profile.nickname == L"River", "rename in the preview heading");
            s.key(VK_ESCAPE);
            s.frame();
            expect(pages.isCustomizing() && pages.portable().profile.nickname == name,
                   "Escape cancels only the active field");
            click(s, id("rename pet"));
            s.type(L"Berry");
            s.key(VK_RETURN);
            s.frame();
            expect(pages.isCustomizing() && pages.portable().profile.nickname == L"Berry",
                   "Return accepts only the name");
            click(s, id("movement menu"));
            s.frame();
            expect(visible(s, key("move like", 0)), "movement chooser under the portrait");
            s.sheet(L"Looks");
            expect(visible(s, id("creator search", 0)) && !visible(s, key("move like", 0)),
                   "reselect current section to close movement");
            s.key(VK_DOWN);
            expect(checked(s, key("sheets", 1)), "arrow navigates to Shape");
            inside(s, size);
            expect(visible(s, key("build presets", 0)), "illustrated build controls");
            click(s, id("jump shape", 0));
            s.frame();
            inside(s, size);
            pages.ui.focusKey(id("tail"));
            s.frame();
            s.frame();
            click(s, key("tail", 3));
            s.key(VK_END);
            s.frame();
            click(s, key("ears", 2));
            expect(pages.portable().profile.finish.ears == Finish::Tall &&
                       pages.portable().profile.finish.tail == Finish::Brush,
                   "illustrated ear and tail choices");
            click(s, key("marks", 2));
            expect(visible(s, Ui::choiceKey(id("dye", 8), 1)), "custom marking colors available");
            s.sheet(L"Sets");
            click(s, key("full sets", 0));
            const auto entire = pages.portable().profile.finish;
            expect(entire.setAction() == SCFlourishGnarp, "complete outfit");
            s.sheet(L"Outfit");
            click(s, key("rack", 1));
            inside(s, size);
            int full = 0;
            for (const auto &c : pages.ui.controls)
                if (c.role == Ui::Role::Check && c.box.h >= 82 && c.box.w > 80)
                    ++full;
            expect(full >= 9, "three full rows with captions");
            const auto firstCard = id("set piece", SCFlourishGnarp * 8 + SCSetHead);
            const auto accessory = id("open creator", 2);
            const auto &ui = pages.ui;
            const auto box = [&](Id one) {
                for (const auto &c : ui.controls)
                    if (c.key == one && c.enabled) return c.box;
                throw std::runtime_error("missing outfit control " + std::to_string(one));
            };
            const auto button = box(accessory);
            expect(button.h >= 32 && button.w >= 90 && button.shared(box(id("start over"))).h <= 0 &&
                       button.shared(box(key("sheets", 6))).h <= 0, "accessory entry clear of Motion and Reset");
            const auto cardHeight = box(firstCard).h;
            vector<Id> catalog;
            for (const auto &set : costumes) {
                if (set.family != SCSpeciesCat) continue;
                for (int slot = SCSetHead; slot <= SCSetNeck; ++slot)
                    if (sc_set_piece_name(set.kind, slot))
                        catalog.push_back(id("set piece", set.kind * 8 + slot));
            }
            expect(catalog.size() > 12 && catalog.front() == firstCard, "scrollable cat outfit grid");
            const auto complete = [&](int minimum) {
                int count = 0;
                for (const auto &c : ui.controls) {
                    if (std::find(catalog.begin(), catalog.end(), c.key) == catalog.end()) continue;
                    expect(c.enabled && c.box.h >= cardHeight - 1 && c.box.w > 80 &&
                               c.name.find(L", ") != wstring::npos && c.name.find(L" · ") != wstring::npos,
                           "every visible piece retains both caption lines");
                    ++count;
                }
                expect(count >= minimum, "complete visible piece cards");
            };
            complete(9);
            const auto wheel = [&](double delta) {
                const auto at = s.center(catalog[4]);
                pages.ui.feed({Event::Move, at});
                Event e{Event::Wheel, at};
                e.wheel = delta;
                pages.ui.feed(e);
                s.frame();
                s.frame();
            };
            wheel(100);
            complete(9);
            expect(!visible(s, firstCard) && visible(s, catalog[9]), "one wheel notch moves one row");
            for (int step = 0; step < 4; ++step) wheel(-25);
            complete(9);
            expect(visible(s, firstCard), "fractional wheel events restore top row");
            click(s, firstCard);
            expect(!pages.portable().profile.finish.setAction(), "a missing piece removes the reaction");
            pages.ui.focusKey(firstCard);
            s.frame();
            s.key(VK_END);
            complete(6 + int((catalog.size() - 1) % 3) + 1);
            const auto lastCard = catalog.back();
            expect(ui.focus(lastCard) && !checked(s, lastCard), "End reaches the final piece");
            s.key(VK_RETURN);
            expect(checked(s, lastCard), "final piece can be equipped by keyboard");
            click(s, lastCard);
            expect(!checked(s, lastCard), "final piece can be removed by pointer");
            pages.ui.focusKey(lastCard);
            s.frame();
            s.key(VK_HOME);
            complete(9);
            expect(ui.focus(firstCard), "Home returns to the first piece");
            s.prefs.modelDirectory = folderOf(thisFile()) + L"Tests.local\\" + updates::freshId();
            click(s, accessory);
            expect(visible(s, id("work apply")), "open the accessory maker at this size");
            click(s, id("work apply"));
            expect(visible(s, accessory), "return to the outfit shelf");
            s.sheet(L"Shape");
            expect(pages.portable().profile.finish.ears == Finish::Tall,
                   "visiting another section keeps shape edits");
            click(s, id("start over"));
            expect(!pages.portable().profile.finish.hasSet() &&
                       pages.portable().profile.finish.ears == Finish::OwnEars,
                   "reset clears the draft outfit");
            s.key(VK_ESCAPE);
            s.frame();
            expect(!pages.isCustomizing() && s.prefs.called() == L"Blueberry Pancakes" &&
                       s.prefs.made().empty(),
                   "cancel keeps desktop pet");
            s.key('2', false, true);
            s.frame();
            expect(pages.page == Page::Play, "Ctrl+2 opens Play");
            click(s, id("toy", 1));
            const auto rounds = pages.rounds();
            expect(rounds && rounds->out(shelfItems[1]), "toy on the floor");
            click(s, id("play room"));
            click(s, id("light"));
            expect(rounds == pages.rounds() && rounds->out(shelfItems[1]) && s.prefs.playScene == 1 &&
                       s.prefs.playInverted,
                   "room and light preserve the active toys");
            click(s, key("play tabs", 1));
            click(s, id("start game", 0));
            expect(pages.rounds()->progress().game == RoomGame::Bubbles, "play Bubble Pop");
            s.key(VK_ESCAPE);
            s.frame();
            expect(!pages.rounds()->progress().active(), "Escape leaves the game");
            click(s, key("pages", 0));
            expect(s.prefs.playScene == 1 && pages.page == Page::Cats && pages.home.paintings() > count,
                   "room selection follows the pet home");
        }
    std::puts("PASS both themes at four window sizes, cache, name editing, Shape, Outfit, Sets, Play, "
              "keyboard, movement and cancellation");
    for (bool panel : {false, true})
        for (bool night : {false, true}) {
            const Size size = panel ? Size{380, 616} : Size{762, 500};
            Scene s(studio, false, panel ? Where::Panel : Where::Window, night, panel ? 1.5 : 1.,
                    Page::Settings, size);
            s.pages.turn(Page::Settings);
            s.frame();
            const auto section = [&](int n) { click(s, key("settings topics", n - (panel ? 0 : 1))); };
            expect(s.pages.topic == (panel ? 0 : 1), "motion stays beside the inspector on desktop");
            inside(s, size);
            const auto desk = s.pages.home.paintings();
            for (double v : {38., 84., 132.}) {
                s.prefs.size = v;
                s.frame();
            }
            expect(s.pages.home.paintings() == desk, "size slider does not repaint static backdrop");
            click(s, id("reset"));
            expect(s.prefs.size == Prefs{}.size, "reset size");
            if (panel)
                section(1);
            inside(s, size);
            for (int j = 0; j < 3; ++j) {
                click(s, key("pointer", j));
                expect(s.prefs.mode() == 2 - j, "three cursor modes");
            }
            const auto dot = s.prefs.dot;
            click(s, key("pointer", 3));
            expect(s.prefs.cursorChoice() == 3 && !visible(s, id("dot")) && visible(s, id("theme size")),
                   "cursor-only gallery replaces pet pointer controls");
            for (int j = 0; j < 6; ++j) {
                click(s, key("pointer themes", j));
                expect(s.prefs.pointerTheme.index == j && checked(s, key("pointer themes", j)) &&
                           s.prefs.desktopPointer().theme == j, "complete theme choice");
                inside(s, size);
            }
            s.key(VK_UP);
            expect(s.prefs.pointerTheme.index == 2, "arrow navigation in theme grid");
            s.pages.ui.focusKey(id("theme size"));
            s.key(VK_RIGHT);
            expect(s.prefs.pointerTheme.size == 11, "theme size by keyboard");
            click(s, key("pointer", 0));
            expect(!s.prefs.pointerTheme.enabled && s.prefs.desktopPointer() == dot, "restore previous pet dot");
            for (const auto *name : {"dot", "open edge", "open sight"}) {
                click(s, id(name));
                expect(s.pages.editing || s.pages.edging || s.pages.aiming, "open cursor tool");
                s.key(VK_ESCAPE);
                s.frame();
                expect(!s.pages.editing && !s.pages.edging && !s.pages.aiming && s.pages.topic == 1,
                       "Escape returns to cursor");
            }
            section(2);
            inside(s, size);
            for (const auto *name : {"typing", "music", "power", "tricks", "gestures"}) {
                const auto before = checked(s, id(name));
                click(s, id(name));
                expect(checked(s, id(name)) != before, "reaction toggle");
                click(s, id(name));
            }
            click(s, id("open effects"));
            expect(visible(s, id("effect audio")), "sound switch in effects popover");
            s.key(VK_ESCAPE);
            s.frame();
            section(3);
            inside(s, size);
            int tab = 0;
            for (const auto *name : {"games", "open free roam", "open following", "open game list"}) {
                click(s, id(name));
                expect(s.pages.aiming && s.pages.sightPage < 0 && s.pages.gamesTab == tab++,
                       "deep link to correct app page");
                s.key(VK_ESCAPE);
                s.frame();
                expect(!s.pages.aiming && s.pages.topic == 3, "return to Apps tab");
            }
            click(s, id("programs"));
            expect(s.pages.programs, "open exclusion list");
            s.key(VK_ESCAPE);
            s.frame();
            expect(!s.pages.programs && s.pages.topic == 3, "cancel exclusions");
        }
    std::printf("PASS %d At home checks including window and compact settings and all detail routes\n",
                checks - initial);
}
