// Direct clicks on the two real creator shelves. No external window or profile.
void collectionChecks(Studio &studio) {
    const int begin = checks;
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
        for (int page = 0; page <= 1; ++page) {
            if (page)
                s.click(s.center(Ui::choiceKey(id("outfit collection"), 1)));
            for (int n = 0; n < 6; ++n) {
                s.click(s.center(Ui::choiceKey(id("outfit set", page), n)));
                const auto expected = page ? Finish::christmas(ChristmasLook(n)) : freshSets[n].outfit();
                const auto f = s.pages.portable().profile.finish;
                expect(f == original.in(expected) && f.lookKey == look, "apply one matching set and keep the coat");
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
        s.key(VK_ESCAPE);
    }
    expect(distinguished == alternateNames.size(), "all five shared breed names");
    std::puts("32 coat tiles in the unified grid and both outfit preset pages, keyboard selection, cancel, save, reopen and undo passed");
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
