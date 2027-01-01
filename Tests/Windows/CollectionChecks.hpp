// Direct clicks on all four real creator shelves. No external window or profile.
void collectionChecks(Studio &studio, const wstring &proofs = L"") {
    const int begin = checks;
    expect(outfitPage({}, 12, 25) == 0 && outfitPage({}, 12, 26) == 3 &&
           outfitPage({}, 1, 7) == 3 && outfitPage({}, 1, 8) == 0, "New Year shelf calendar");
    expect(outfitPage(freshSets[0].outfit(), 1, 1) == 0 && outfitPage(Finish::christmas(ChristmasLook::snow), 12, 31) == 1,
           "worn collections win over the festive suggestion");
    if (!proofs.empty())
        expect(CreateDirectoryW(proofs.c_str(), nullptr) != FALSE, "fresh private outfit proof folder");
    const auto checkItem = [&](const NewYearLook &item, int page) {
        const auto finish = item.outfit();
        expect(outfitPage(finish, 5, 6) == page, "saved New Year outfits work after January");
        if (!proofs.empty()) {
            Profile p;
            p.nickname = item.pieces.name;
            p.base = L"Shadow";
            p.movement = SCSpeciesCat;
            p.finish = finish;
            const auto file = proofs + L"\\" + p.nickname + L".shadowpet";
            exchange::write(file, p, {});
            expect(exchange::read(file, SCSpeciesDog).profile.finish == finish, "New Year file round trip");
        }
    };
    for (const auto &item : newYearLooks) checkItem(item, 2);
    for (const auto &item : galaLooks) checkItem(item, 3);

    // Change only the cape phase on an otherwise stationary pose. Other
    // trim, face ink, body and every non-cape vertex must stay unchanged.
    auto subject = CatFile::named(L"Shadow")->open();
    expect(bool(subject), "cape subject");
    for (int index : {1, 2, 3, 4}) {
        const auto model = dressed(subject, galaLooks[index].outfit());
        const bool cape = model->finish.back == Back::confetti;
        const auto tile = studio.canvas({448, 448});
        expect(tile && tile->page, "cape target");
        SCPortrait pose{};
        sc_model_portrait(model->motion(), SCIdle, .18, -2.09, 244., &pose);
        const auto frame = [&](double phase) {
            pose.expressionPhase = phase;
            vector<uint8_t> data(448 * 448 * 4);
            studio.clear(*tile);
            expect(studio.draw(*model, pose, *tile, 224., 448 * sc_pivot_y(), false) &&
                   studio.read(*tile, tile->size, data.data(), 448 * 4), "capture fixed cape pose");
            return data;
        };
        const auto first = frame(0.), last = frame(.5), again = frame(0.);
        int moving = 0, control = 0;
        for (size_t i = 0; i < first.size(); ++i) {
            moving += std::abs(int(first[i]) - last[i]) > 24;
            control += std::abs(int(first[i]) - again[i]) > 24;
        }
        expect(cape ? moving > control + 60 : moving <= control + 30, "only the confetti cape moves");
        if (!proofs.empty()) {
            const auto prefix = proofs + L"\\" + galaLooks[index].pieces.name;
            expect(encode(prefix + L"-0.png", first.data(), 448, 448) &&
                   encode(prefix + L"-1.png", last.data(), 448, 448), "write comparison");
        }
    }
    expect(sc_look_count() == 32 && PetDesign::all().size() == 32 && CatFile::all().size() == 118,
           "all looks are available without growing the built-in list");
    int atlasW = 0, atlasH = 0;
    const auto atlas = decode(Resource::find(L"LOOKS", L"FACE"), atlasW, atlasH);
    expect(atlasW == 576 && atlasH == 1152 && !atlas.empty(), "complete look atlas");
    for (int n = 0; n < 32; ++n) {
        int used = 0;
        for (int y = 0; y < 144; ++y)
            for (int x = 0; x < 144; ++x)
                used += atlas[4 * ((n / 4 * 144 + y) * atlasW + n % 4 * 144 + x) + 3] > 120;
        expect(used > 4000, "thumbnail pixels present");
    }
    // These paints also have a dedicated body of the same breed. Their
    // display names differ, while the old coat keys and rigs stay intact.
    const std::map<wstring, wstring> alternateNames{
        {L"van", L"Turkish Van coat"}, {L"flame", L"Flame point coat"},
        {L"beagle", L"Beagle coat"}, {L"collie", L"Border collie coat"}, {L"shiba", L"Shiba coat"}};
    size_t distinguished = 0;
    for (bool dog : {false, true}) {
        const auto family = dog ? SCSpeciesDog : SCSpeciesCat;
        Scene s(studio, dog, Where::Window, dog, dog ? 1.5 : 1.);
        const auto count = s.prefs.everyone(family).size();
        s.pages.customize(true);
        s.frame();
        for (const auto &design : PetDesign::all()) {
            if (bool(design.info.dog) != dog)
                continue;
            const auto key = id("coat", design.index);
            s.gridClick(key);
            const auto draft = s.pages.portable().profile;
            expect(draft.finish.lookKey == design.key && draft.base == design.base,
                   "every coat in one grid retains its key and rig");
            if (const auto it = alternateNames.find(design.key); it != alternateNames.end()) {
                const auto &controls = s.pages.ui.controls;
                expect(std::any_of(controls.begin(), controls.end(), [&](const auto &item) {
                           return item.key == key && item.checked && item.name.starts_with(it->second + L", ");
                       }),
                       "alternate coat is clearly distinguished from the body of the same breed");
                ++distinguished;
            }
            expect(s.prefs.everyone(family).size() == count, "browsing never creates a pet");
        }
        s.gridClick(id("coat", 17 + 8 * int(dog)));
        s.key(VK_RIGHT);
        s.key(VK_LEFT);
        s.key(VK_SPACE);
        const auto look = s.pages.portable().profile.finish.lookKey;
        expect(look == PetDesign::all()[16 + 8 * int(dog)].key, "keyboard selects a focused coat");
        s.click(s.center(id("done tailoring")));
        expect(s.prefs.profile().finish.lookKey == look && s.prefs.everyone(family).size() == count + 1,
               "create a single new coat");
        s.pages.customize();
        s.frame();
        s.sheet(L"Looks");
        expect(s.pages.portable().profile.finish.lookKey == look, "reopen on the saved coat");
        s.gridClick(id("coat", dog ? 10 : 2));
        s.key(VK_ESCAPE);
        expect(s.prefs.profile().finish.lookKey == look, "cancel preserves the new coat");
        s.pages.customize();
        s.frame();
        s.sheet(L"Outfit");
        const auto original = s.pages.portable().profile.finish;
        for (int page = 0; page <= 3; ++page) {
            s.click(s.center(Ui::choiceKey(id("outfit collection"), page)));
            for (int n = 0; n < 6; ++n) {
                s.click(s.center(Ui::choiceKey(id("outfit set", page), n)));
                const auto expected = page == 3 ? galaLooks[n].outfit()
                                     : page == 2 ? newYearLooks[n].outfit()
                                     : page == 1 ? Finish::christmas(ChristmasLook(n)) : freshSets[n].outfit();
                const auto f = s.pages.portable().profile.finish;
                expect(f == original.in(expected) && f.lookKey == look, "apply one matching set and keep the coat");
                if (page == 3 && n == 0 && !proofs.empty()) {
                    s.settle();
                    expect(s.save(proofs + (dog ? L"\\GalaDog.png" : L"\\GalaCat.png")),
                           "write Gala shelf");
                }
                if (page == 2 && n == 0 && !proofs.empty()) {
                    s.settle();
                    expect(s.save(proofs + (dog ? L"\\NewYearDog.png" : L"\\NewYearCat.png")),
                           "write the actual New Year shelf");
                }
            }
        }
        s.click(s.center(id("undo set")));
        expect(s.pages.portable().profile.finish == original, "Undo set crosses collections");
        s.click(s.center(Ui::choiceKey(id("outfit collection"), 0)));
        s.click(s.center(Ui::choiceKey(id("outfit set", 0), 4)));
        const auto star = original.in(freshSets[4].outfit());
        expect(s.pages.portable().profile.finish == star, "stargazer set");
        s.click(s.center(id("take off")));
        expect(s.pages.portable().profile.finish == original.in({}), "remove the outfit, keep the model");
        s.click(s.center(id("undo set")));
        expect(s.pages.portable().profile.finish == original, "undo returns to the pre-set outfit");
        const auto select = [&](const char *group, int item) {
            s.click(s.center(Ui::choiceKey(id(group), item)));
        };
        select("rack", 2);
        select("wear", 5);
        auto f = s.pages.portable().profile.finish;
        expect(f.wear == Wear::collar && f.charm == Charm::clock && f.fabric == original.fabric,
               "the Midnight shortcut preserves the neck color");
        if (!proofs.empty())
            expect(s.save(proofs + (dog ? L"\\ClockDog.png" : L"\\ClockCat.png")), "save Midnight choice");
        select("wear", 1);
        expect(s.pages.portable().profile.finish.charm == Charm::disc, "plain Collar removes the clock");
        select("tag", 5);
        expect(s.pages.portable().profile.finish.charm == Charm::clock, "Midnight is also a tag");
        for (int rack = 2; rack <= 5; ++rack) {
            select("rack", rack + 1);
            s.click(s.center(id("gala page", rack)));
            // Moving across seven pages uses the editor's 55 ms easing.
            // Reach the last row before asking for its clickable rectangle.
            for (int i = 0; i < 6; ++i) s.frame(.1);
            const int start = rack == 2 ? 37 : 24;
            for (int j = 0; j < (rack == 2 || rack == 5 ? 2 : 1); ++j) {
                const int index = start + j;
                s.click(s.center(Ui::choiceKey(id("piece", rack), index)));
                const auto selected = s.pages.portable().profile.finish;
                const int value = rack == 2 ? int(selected.hat) : rack == 3 ? int(selected.clothes)
                                : rack == 4 ? int(selected.glasses) : int(selected.back);
                expect(value == index, "choose the new Gala item from its own section");
            }
            if (!proofs.empty() && !dog) {
                for (int i = 0; i < 4; ++i) s.frame();
                expect(s.save(proofs + L"\\Rack" + std::to_wstring(rack) + L".png"), "write individual rack");
            }
        }
        s.key(VK_ESCAPE);
    }
    expect(distinguished == alternateNames.size(), "all five shared breed names");
    std::puts("32 coat tiles in the unified grid and all four outfit preset pages, keyboard selection, cancel, save, reopen and undo passed");
    for (auto family : families) {
        const bool panel = int(family) % 2;
        Scene s(studio, false, panel ? Where::Panel : Where::Window, panel, panel ? 2 : 1.25, Page::Settings);
        s.prefs.choose(speciesInfo(family).favorite);
        s.pages.page = Page::Settings;
        s.pages.gamesPage(1);
        s.frame();
        vector<int> options;
        for (int i = 1; i <= sc_roam_meme_count(); ++i)
            if (sc_roam_meme_species(i) == int(family))
                options.push_back(i);
        for (size_t n = 0; n < options.size(); ++n) {
            s.selectedAct = int(n);
            s.context({panel ? 325. : 462., panel ? 300. : 401.});
            expect(s.acts.size() == options.size() && s.acts[n].starts_with(wide(sc_roam_meme_name(options[n]))) &&
                       s.pages.previewAct() == options[n], "family and menu playback at scaled DPI");
        }
        s.prefs.enabled = false;
        s.frame();
        expect(!s.pages.previewAct(), "pausing interrupts the preview");
    }
    std::printf("PASS %d Creator and movement menu checks at 100, 125, 150 and 200 percent\n", checks - begin);
}

void galaClockChecks(Studio &studio, const wstring &folder) {
    expect(CreateDirectoryW(folder.c_str(), nullptr) != FALSE, "fresh Gala UI proof directory");
    Scene s(studio, false, Where::Window, true, 1.25, Page::Cats, {762, 500});
    s.pages.ui.reduced = true;
    s.prefs.choose(L"Lotus");
    expect(s.prefs.cat == L"Lotus", "Lotus in the offline fixture");
    s.frame();
    s.pages.customize();
    s.frame();
    s.sheet(L"Outfit");
    const auto choose = [&](const char *name, int item) {
        s.click(s.center(Ui::choiceKey(id(name), item)));
    };
    const auto proof = [&](const wchar_t *name) {
        for (int i = 0; i < 5; ++i) s.frame();
        expect(s.save(folder + L"\\" + name + L".png"), "Gala proof");
    };
    choose("outfit collection", 3);
    s.click(s.center(Ui::choiceKey(id("outfit set", 3), 3)));
    expect(s.pages.portable().profile.finish.charm == Charm::clock, "Last chime chooses the clock");
    proof(L"Last chime");
    choose("rack", 2);
    choose("wear", 1);
    choose("wear", 5);
    expect(s.pages.portable().profile.finish.charm == Charm::clock, "Midnight on Lotus");
    proof(L"Midnight");
    choose("rack", 3);
    s.click(s.center(id("gala page", int(Pages::Rack::Hats))));
    for (int i = 0; i < 5; ++i) s.frame();
    s.click(s.center(Ui::choiceKey(id("piece", int(Pages::Rack::Hats)), int(Hat::fireworks))));
    expect(s.pages.portable().profile.finish.hat == Hat::fireworks, "Fireworks crown on narrow panel");
    proof(L"Fireworks");
    std::puts("PASS Lotus clock, direct neck choice, Gala and Fireworks crown at 762 x 500");
}
