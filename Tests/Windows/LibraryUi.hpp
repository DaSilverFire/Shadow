#pragma once
// Use only a disposable copy of the 0.5.0 model payloads.
void refreshUI(Studio &studio, const updates::Path &seed, const updates::Path &out) {
    namespace fs = std::filesystem;
    const auto root = testLibraryFolder();
    expect(!preloadTestLibrary && fs::create_directories(root) && fs::create_directories(out),
           "new upgrade test folders");
    for (const auto *name : {L"Noodle.cat", L"Wisp.cat", L"Toffee.cat", L"Honey.cat"})
        fs::copy_file(seed / name, root / name);
    auto &supply = PetSupply::shared();
    expect(supply.updateAvailable(L"Noodle") && !supply.updateAvailable(L"Honey"),
           "both old and current payloads");
    for (bool panel : {true, false}) {
        Scene s(studio, false, panel ? Where::Panel : Where::Window, panel, 1., Page::Cats, {762, 500});
        auto &pages = s.pages;
        auto &q = *s.downloads;
        pages.ui.reduced = true;
        const auto stem = wstring(panel ? L"Panel-" : L"Window-");
        const auto save = [&](const wchar_t *name) {
            s.frame();
            expect(s.save((out / (stem + name + L".png")).wstring()), "save private test view");
        };
        const auto control = [&](Id key) {
            for (const auto &c : pages.ui.controls)
                if (c.key == key && c.enabled)
                    return c;
            throw std::runtime_error("missing upgrade control " + std::to_string(key));
        };
        const auto invoke = [&](Id key) {
            (void)control(key);
            expect(pages.ui.assist(key, true), "invoke library control");
            s.frame();
            s.frame();
        };
        const auto finish = [&] {
            const auto deadline = now() + 90;
            while (q.busy() && now() < deadline) {
                s.frame();
                Sleep(5);
            }
            s.frame();
            expect(!q.busy() && q.issue.empty() && s.prefs.cat == L"Noodle",
                   "refresh without switching pets");
        };
        s.prefs.choose(L"Noodle");
        s.frame();
        pages.browse();
        s.frame();
        const auto card = id("refresh body") ^ std::hash<wstring>{}(L"Noodle");
        const auto one = control(card);
        const auto heart = control(id("heart") ^ std::hash<wstring>{}(L"Noodle"));
        expect(one.box.x > heart.box.right() && one.name.starts_with(L"Update Noodle"),
               "current pet offers an update away from its favorite control");
        const auto get = control(id("add shown")), update = control(id("update shown"));
        expect(get.box.x > update.box.right(), "updates are separate from missing pets");
        save(L"Updates");
        invoke(id("update shown"));
        expect(control(id("confirm library")).name.starts_with(L"Update "), "confirm only the refits");
        invoke(id("cancel library"));
        expect(supply.updateAvailable(L"Noodle") && !q.busy(), "cancel leaves old data usable");
        invoke(id("select pets"));
        q.mark({L"Noodle", L"Wisp", L"Honey"}, true);
        s.frame();
        expect(q.selected().size() == 2 && control(id("get selected")).name.starts_with(L"Update selected"),
               "update-only batch skips current pets");
        q.mark({L"Sola"}, true);
        s.frame();
        expect(control(id("get selected")).name.starts_with(L"Get and update"), "mixed label");
        invoke(Ui::choiceKey(id("library tabs"), 3));
        save(L"Review");
        invoke(id("select pets"));
        if (!panel) {
            invoke(card);
            finish();
            expect(!supply.updateAvailable(L"Noodle") && supply.updateAvailable(L"Wisp"),
                   "individual update");
            invoke(id("update shown"));
            invoke(id("confirm library"));
            finish();
            expect(!supply.updateAvailable(L"Wisp") && !supply.updateAvailable(L"Toffee") &&
                       !supply.ready(L"Sola"), "only remaining refits were updated");
        }
        pages.browsing = false;
        pages.turn(Page::Settings);
        s.frame();
        if (panel)
            invoke(Ui::choiceKey(id("settings topics"), 1));
        invoke(Ui::choiceKey(id("pointer"), 3));
        invoke(Ui::choiceKey(id("pointer themes"), 2));
        save(L"Themes");
    }
    std::printf("PASS %d refresh and theme controls, compact and window, filtered actions and confirmation\n", checks);
}

// Exercise both real Direct2D surfaces. The fixture uses a private starter
// library, an adjacent offline pack and synthetic events delivered to Ui.
void libraryUI(Studio &studio, const wstring &folder) {
    const int start = checks;
    auto &supply = PetSupply::shared();
    expect(!supply.adjacent().empty() && !supply.ready(L"Honey"), "private offline pack");
    const std::set<wstring> arrivals{L"Kiwi", L"Lotus", L"Shelly", L"Burr", L"Posy",
                                     L"Nimbus", L"Lilac", L"Clove", L"Oat"};
    const bool preview = supply.ready(L"Lotus");
    const size_t available = preview ? 97 : 106;
    uint64_t arrivalBytes = 0;
    for (const auto &name : arrivals) {
        const auto *entry = supply.find(name);
        expect(entry && entry->included == preview, "all nine new pets share the intended delivery mode");
        arrivalBytes += entry->length;
    }
    const auto family = [](int i) { return id("family tile", i); };
    const auto tab = [](int i) { return Ui::choiceKey(id("library tabs"), i); };
    const auto item = [](const wstring &pet) { return id("library pet") ^ std::hash<wstring>{}(pet); };
    const auto mark = [](const wstring &pet) { return id("check pet") ^ std::hash<wstring>{}(pet); };
    const auto control = [](const Scene &s, Id key) {
        for (const auto &c : s.pages.ui.controls)
            if (c.key == key)
                return c;
        throw std::runtime_error("missing library control " + std::to_string(key));
    };
    const auto invoke = [](Scene &s, Id key) {
        expect(s.pages.ui.assist(key, true), "accessible library control");
        s.frame();
        s.frame();
    };
    const auto save = [&](Scene &s, const wstring &name) {
        if (folder.empty())
            return;
        s.event(Event::Leave, {});
        s.frame();
        expect(s.save((updates::Path(folder) / (name + L".png")).wstring()), "write offscreen frame");
    };
    const auto wait = [](Scene &s) {
        const double limit = now() + 120;
        while (s.downloads->busy() && now() < limit) {
            s.frame();
            Sleep(8);
        }
        s.frame();
        expect(!s.downloads->busy(), "library transfer deadline");
    };
    for (bool tray : {false, true}) {
        for (bool dark : {false, true}) {
            const int cols = tray ? 3 : 5;
            const Size bounds = tray ? Size{380, 598} : Size{762, 500};
            const double dpi = tray ? (dark ? 1. : 1.5) : (dark ? 1.25 : 1.);
            const wstring prefix =
                wstring(tray ? L"Panel-" : L"Window-") + (dark ? L"Dark-" : L"Light-");
            Scene s(studio, false, tray ? Where::Panel : Where::Window, dark, dpi, Page::Cats, bounds);
            auto &ui = s.pages.ui;
            auto &queue = *s.downloads;
            ui.reduced = true;
            s.prefs.choose(L"Frankie");
            s.prefs.choose(L"Shadow");
            s.prefs.favoritePets.insert(L"Jun");
            s.frame();
            const auto click = [&](Id key) { s.click(s.center(key)); };
            const auto grid = [&](int selected, bool filter) {
                expect(s.pages.choosingFamily() && ui.controls.size() == 16 && s.acts.empty(),
                       "only the bounded picker receives input");
                const auto first = control(s, family(0)).box;
                const double dx = control(s, family(1)).box.x - first.x;
                const double dy = control(s, family(cols)).box.y - first.y;
                expect(dx > first.w && dy > first.h, "non-overlapping family grid");
                for (int i = 0; i <= SCSpeciesCount; ++i) {
                    const auto c = control(s, family(i));
                    const auto b = c.box;
                    const auto title = i == SCSpeciesCount ? (filter ? L"All families" : L"All pets")
                                                           : speciesInfo(families[i]).title;
                    expect(c.enabled && c.checked == (i == selected) && c.role == Ui::Role::Option &&
                               c.name.starts_with(title),
                           "named and selected family in original order");
                    const bool habitat = i == SCSpeciesOtter || i == SCSpeciesFerret || i == SCSpeciesGuineaPig ||
                                         i == SCSpeciesSquirrel || i == SCSpeciesHamster;
                    const bool missing = i > 1 && i < SCSpeciesCount && !(habitat && preview);
                    expect(c.name.ends_with(L"available to download") == missing,
                           "uninstalled families announce download availability");
                    expect(b.x > 0 && b.y > 0 && b.right() < bounds.wide && b.bottom() < bounds.high &&
                               std::abs(b.x - first.x - i % cols * dx) < .01 &&
                               std::abs(b.y - first.y - i / cols * dy) < .01,
                           "bounded family tile");
                    // A real portrait has diverse interior pixels, even on an uninstalled family.
                    if (i < SCSpeciesCount) {
                        std::set<unsigned> tones;
                        const double side = std::min(54., b.h - 26);
                        for (int y = -12; y <= 12; ++y)
                            for (int x = -12; x <= 12; ++x) {
                                const int at = int((b.middle().x + x * side / 36) * dpi);
                                const int row = int((b.middle().y - 9 + y * side / 36) * dpi);
                                const auto *p = s.pixels().data() + 4 * (row * s.width() + at);
                                tones.insert(p[0] + 256 * p[1] + 65536 * p[2]);
                            }
                        expect(tones.size() > 24, "illustrated family without model download");
                    }
                }
            };
            click(id("kinds"));
            grid(0, false);
            save(s, prefix + L"Families");
            const auto face = control(s, family(SCSpeciesFox)).box;
            const auto prior = s.pixels();
            s.event(Event::Move, face.middle());
            const auto at = 4 * (int((face.y + 12) * dpi) * s.width() + int((face.x + 12) * dpi));
            expect(std::memcmp(&prior[at], &s.pixels()[at], 3) != 0, "tile responds to hover");
            s.key(VK_RIGHT);
            expect(ui.focus(family(1)) && s.prefs.cat == L"Shadow",
                   "arrows explore without changing pets");
            s.key(VK_DOWN);
            expect(ui.focus(family(1 + cols)), "vertical movement respects the number of columns");
            s.key(VK_ESCAPE);
            expect(!s.pages.choosingFamily() && ui.focus(id("kinds")) && s.prefs.cat == L"Shadow",
                   "Escape restores opener focus and leaves the pet unchanged");
            s.key(VK_RETURN);
            s.key(VK_RIGHT);
            s.key(VK_SPACE);
            expect(s.prefs.cat == L"Frankie" && !s.pages.browsing,
                   "installed family remembers the last pet");
            click(id("kinds"));
            s.click({double(bounds.wide - 11), 48});
            expect(!s.pages.choosingFamily() && s.pages.page == Page::Cats && s.prefs.cat == L"Frankie",
                   "outside press is consumed without reaching settings");
            click(id("kinds"));
            click(id("close families"));
            expect(!s.pages.choosingFamily() && !s.pages.browsing,
                   "close button leaves the home rail intact");
            click(id("kinds"));
            s.key(VK_END);
            s.key(VK_RETURN);
            expect(s.pages.browsing && s.prefs.cat == L"Frankie",
                   "All pets opens library in the same surface");
            click(tab(5));
            expect(control(s, tab(5)).checked && control(s, tab(5)).name == L"New" &&
                       control(s, item(L"Burr")).enabled && !queue.busy(),
                   "New opens the gallery of arrivals without starting a transfer");
            save(s, prefix + L"New");
            for (const auto &[query, id_] : std::map<wstring, wstring>{
                     {L"axolotl", L"Lotus"}, {L"gecko", L"Kiwi"}, {L"turtle", L"Shelly"},
                     {L"golden capybara", L"Oat"}, {L"chestnut capybara", L"Clove"},
                     {L"silver chinchilla", L"Nimbus"}, {L"violet chinchilla", L"Lilac"},
                     {L"salt and pepper hedgehog", L"Burr"}, {L"apricot hedgehog", L"Posy"}}) {
                click(id("find pet"));
                s.type(query);
                expect(control(s, item(id_)).enabled && !queue.busy(), "visible species search");
                for (const auto &other : arrivals)
                    if (other != id_)
                        expect(std::none_of(ui.controls.begin(), ui.controls.end(),
                                            [&](const auto &c) { return c.key == item(other); }),
                               "breed search displays only that Habitat animal");
                click(id("clear search"));
            }
            if (!preview) {
                click(id("add shown"));
                expect(control(s, id("confirm library")).name ==
                           L"Get " + number(std::ceil(arrivalBytes / 100000.) / 10.) + L" MB",
                       "New offers exactly the nine new animals");
                click(id("cancel library"));
            }
            click(id("select pets"));
            expect(control(s, tab(2)).checked && control(s, tab(2)).name == L"New",
                   "Select preserves the New filter");
            if (preview)
                expect(!control(s, id("select shown")).enabled && queue.selected().empty(),
                       "preview starters never enter a download");
            else {
                click(id("select shown"));
                expect(queue.selected() == arrivals, "exact new identities across five movement families");
            }
            click(tab(1));
            click(mark(L"Jun"));
            click(tab(2));
            if (!preview)
                click(id("select shown"));
            expect(queue.selected() == std::set<wstring>{L"Jun"},
                   "clearing New keeps choices made in Favorites");
            if (preview)
                click(tab(0));
            click(id("library family"));
            click(family(preview ? SCSpeciesCat : SCSpeciesOtter));
            click(id("find pet"));
            s.type(preview ? L"snow leopard" : L"axolotl");
            click(id("select shown"));
            const wstring second = preview ? L"Lumi" : L"Lotus";
            expect(queue.selected() == std::set<wstring>{L"Jun", second},
                   "combined family and visible species search");
            click(tab(3));
            expect(control(s, mark(L"Jun")).checked && control(s, mark(second)).checked,
                   "Selected shows picks outside New and the active search");
            click(id("select pets"));
            expect(!queue.busy() && queue.selected().empty() && control(s, tab(5)).checked &&
                       s.prefs.cat == L"Frankie",
                   "cancel returns to New without switching pets");
            click(id("back from library"));
            click(id("kinds"));
            invoke(s, family(SCSpeciesBear));
            expect(s.pages.browsing && control(s, item(L"Honey")).enabled && !queue.busy() &&
                       !supply.ready(L"Honey") && s.prefs.cat == L"Frankie",
                   "absent family only opens its filter");
            save(s, prefix + L"Library");
            click(id("library family"));
            grid(SCSpeciesBear, true);
            save(s, prefix + L"Filter");
            s.key(VK_ESCAPE);
            expect(s.pages.browsing && !s.pages.choosingFamily() && ui.focus(id("library family")),
                   "Escape from filter stays in the library");
            click(id("select pets"));
            expect(queue.selecting() && queue.selected().empty() &&
                       !control(s, id("get selected")).enabled,
                   "empty selection cannot transfer");
            s.key(VK_TAB);
            s.key(VK_TAB);
            expect(ui.focus(mark(L"Berry")), "Tab enters card grid");
            s.key(VK_SPACE);
            expect(control(s, mark(L"Berry")).checked && queue.selected().size() == 1,
                   "keyboard checks one card");
            s.key(VK_RIGHT);
            s.key(VK_RETURN);
            expect(queue.selected() == std::set<wstring>{L"Berry", L"Bjorn"}, "second card by Enter");
            save(s, prefix + L"Checked");
            click(id("library family"));
            click(family(SCSpeciesRedPanda));
            click(id("find pet"));
            s.type(L"juN");
            click(mark(L"Jun"));
            expect(queue.selected().size() == 3 && queue.selected().contains(L"Jun"),
                   "mixed selection across a search and another family");
            click(id("find pet"));
            s.key(VK_ESCAPE);
            expect(control(s, id("find pet")).name == L"Search pets" && ui.selected(id("find pet")) &&
                       queue.selecting() && queue.selected().size() == 3,
                   "Escape clears the library query without discarding choices");
            s.key(VK_ESCAPE);
            expect(!ui.selected(id("find pet")) && queue.selecting() && queue.selected().size() == 3,
                   "Escape leaves an empty search field without cancelling selection");
            click(id("select shown"));
            expect(queue.selected().size() == 8 && queue.selected().contains(L"Chili"),
                   "add only the six visible red pandas without duplicates");
            click(id("select shown"));
            expect(queue.selected() == std::set<wstring>{L"Berry", L"Bjorn"},
                   "clear shown keeps the two bears");
            click(id("library family"));
            s.key(VK_END);
            s.key(VK_SPACE);
            expect(control(s, id("library family")).name.ends_with(L"All families"),
                   "all families resets filter");
            click(tab(1));
            click(mark(L"Jun"));
            click(tab(0));
            click(id("find pet"));
            s.type(L"fox");
            click(tab(3));
            expect(queue.selected().size() == 3 && control(s, mark(L"Berry")).checked &&
                       control(s, mark(L"Jun")).checked && control(s, id("get selected")).enabled,
                   "review shows even hidden choices");
            uint64_t size = 0;
            for (const auto &name : queue.selected())
                size += supply.find(name)->length;
            const wstring summary =
                L"3 selected  ·  " + number(std::ceil(size / 100000.) / 10.) + L" MB";
            expect(control(s, id("get selected")).name.find(summary) != wstring::npos,
                   "total size and count cover the exact selection");
            save(s, prefix + L"Review");
            click(mark(L"Berry"));
            click(id("add more"));
            expect(control(s, id("find pet")).name.ends_with(L"fox") && queue.selected().size() == 2,
                   "review retains search and supports deselecting");
            click(id("clear search"));
            click(id("clear picks"));
            expect(queue.selected().empty(), "explicit clear all");
            s.pages.ui.focusKey(id("library tabs"));
            s.key('A', false, true);
            expect(queue.selected().size() == available && !queue.selected().contains(L"Shadow") &&
                       !queue.selected().contains(L"Frankie"),
                   "select all skips starters");
            s.key(VK_TAB);
            s.key(VK_END);
            s.skip(1);
            s.frame();
            expect(ui.focus(mark(L"Yuzu")) && control(s, mark(L"Yuzu")).box.h >= 130,
                   "keyboard reveals the last available card");
            s.key(VK_HOME);
            s.key(VK_ESCAPE);
            expect(!queue.selecting() && queue.selected().empty() && s.pages.browsing &&
                       s.prefs.cat == L"Frankie" && s.prefs.favoritePets == std::set<wstring>{L"Jun"},
                   "cancel selection preserves pet, favorites and library");
            s.key(VK_ESCAPE);
            expect(!s.pages.browsing && !queue.busy(), "second Escape closes library");
        }
    }
    std::puts("PASS family picker and mixed selection on both surfaces, both themes, 100/125/150% DPI");
    std::fflush(stdout);
    Scene s(studio, false, Where::Panel, true);
    auto &queue = *s.downloads;
    s.pages.ui.reduced = true;
    s.frame();
    invoke(s, id("pet library"));
    invoke(s, id("select pets"));
    queue.mark({L"Shadow", L"NotAPet", L"Jun", L"Honey", L"Jun", L"Timber", preview ? L"Leo" : L"Lotus"}, true);
    s.frame();
    expect(queue.selected().size() == 4, "skip installed, invalid and duplicate picks");
    invoke(s, id("get selected"));
    wait(s);
    expect(s.prefs.cat == L"Shadow" && queue.issue.empty() && queue.selected().empty() &&
               !queue.selecting() && queue.notice == L"4 pets added" && supply.ready(L"Jun") &&
               supply.ready(L"Honey") && supply.ready(L"Timber") && supply.ready(preview ? L"Leo" : L"Lotus") &&
               !supply.ready(L"Berry"),
           "only four selected pets installed with no active change");
    save(s, L"Panel-Complete");
    invoke(s, tab(5));
    expect(control(s, item(preview ? L"Burr" : L"Lotus")).name == (preview ? L"Use Burr" : L"Use Lotus"),
           "New still shows the installed newcomer first");
    invoke(s, id("select pets"));
    if (!preview) {
        invoke(s, id("select shown"));
        auto remaining = arrivals;
        remaining.erase(L"Lotus");
        expect(queue.selected() == remaining, "New selects only the eight remaining newcomers");
    } else
        expect(!control(s, id("select shown")).enabled, "all new bodies already installed");
    invoke(s, tab(0));
    invoke(s, id("select shown"));
    expect(queue.selected().size() == available - 4, "skip four newly installed pets");
    const auto requested = queue.selected();
    invoke(s, id("get selected"));
    expect(queue.busy() && control(s, id("cancel pets")).enabled && queue.count() == requested.size(),
           "batch shows cancellation");
    const auto deadline = now() + 40;
    while (queue.busy() && !queue.completed() && now() < deadline)
        s.frame();
    save(s, L"Panel-Progress");
    invoke(s, id("cancel pets"));
    wait(s);
    const auto rest = queue.selected();
    expect(queue.selecting() && !rest.empty() && rest.size() < requested.size() && queue.issue.empty(),
           "cancelled selection keeps partial success");
    for (const auto &pet : requested)
        expect(rest.contains(pet) != supply.ready(pet), "keep exactly the unfinished pets");
    expect(control(s, tab(3)).checked && s.prefs.cat == L"Shadow",
           "review unfinished choices automatically");
    save(s, L"Panel-Retry");
    invoke(s, id("get selected"));
    wait(s);
    expect(!queue.selecting() && queue.issue.empty() && s.prefs.cat == L"Shadow" &&
               !control(s, id("select pets")).enabled,
           "retry finishes without switching pets");
    for (const auto &pet : supply.entries())
        expect(supply.ready(pet.name), "complete offline collection");
    std::printf(
        "PASS %d library checks including group install, partial cancellation, retry and all %zu pets\n",
        checks - start, supply.entries().size());
}
