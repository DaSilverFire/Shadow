#pragma once
// Direct events go to the same controls as the foreground app. The tests do
// not call SendInput, touch the clipboard or start a tray session.
void riversideUI(Studio &studio) {
    const int before = checks;
    for (bool panel : {false, true}) {
        Scene s(studio, false, panel ? Where::Panel : Where::Window, panel, panel ? 1.5 : 1.);
        s.frame();
        for (int i = 0; i < SCSpeciesCount; ++i) {
            const auto family = SCSpecies(i);
            s.click(s.center(id("kinds")));
            s.click(s.center(id("family tile", i)));
            expect(s.acts.empty() && s.prefs.family() == family && s.prefs.cat == speciesInfo(family).favorite,
                   "all fourteen family choices have distinct targets");
        }
        s.pages.ui.focusKey(id("kinds"));
        s.key(VK_RETURN);
        s.key(VK_HOME);
        s.key(VK_RIGHT);
        s.key(VK_RETURN);
        expect(s.prefs.family() == SCSpeciesDog, "keyboard returns to dogs");
        const auto dogs = s.prefs.everyone(SCSpeciesDog);
        expect(dogs.size() == 21, "all dog targets present");
        for (int j = 0; j < int(dogs.size()); ++j) {
            const auto at = s.center(Ui::choiceKey(id("cats"), j));
            expect(at.x > 18 && at.x < (panel ? 334. : 460.), "full roster fits beside the create button");
            s.click(at);
            expect(s.prefs.cat == dogs[size_t(j)], "distinct dog portrait");
        }
        s.key(VK_UP);
        expect(s.prefs.cat == dogs[9], "keyboard moves to corresponding top-row dog");
        s.key(VK_DOWN);
        expect(s.prefs.cat == dogs.back(), "keyboard reaches last dog");
        s.click(s.center(id("create")));
        // The tray asks Front to open a separate window. A panel frame
        // cannot host the draft itself.
        expect(s.createRequests == 1 && (panel || s.pages.isCustomizing()), "plus stays fixed beside two rows");
    }
    {
        Scene s(studio, true, Where::Window, true, 1.25);
        s.pages.customize(true);
        s.frame();
        const auto dogs = s.prefs.everyone(SCSpeciesDog);
        for (int i = 0; i < int(dogs.size()); ++i) {
            s.gridClick(Ui::choiceKey(id("base"), i));
            expect(s.pages.portable().profile.base == dogs[size_t(i)], "every original dog in Creator");
        }
        s.key(VK_UP);
        expect(s.pages.portable().profile.base == dogs.back(), "exploring looks does not change a draft");
        s.key(VK_DOWN);
        s.key(VK_RETURN);
        expect(s.pages.portable().profile.base == dogs.back(), "select the focused breed");
        s.click(s.center(id("rename pet")));
        s.key('A', false, true);
        const wstring who = L"abcdefghijklmnopq", cat = L"\U0001f408\u200d\u2b1b";
        s.type(who + cat + L"!");
        if (s.pages.portable().profile.nickname != who + cat)
            std::fprintf(stderr, "Typed test name became %s\n", narrow(s.pages.portable().profile.nickname).c_str());
        expect(s.pages.portable().profile.nickname == who + cat, "typed joiners and surrogate pairs survive at 18");
        s.key(VK_LEFT);
        s.key(VK_DELETE);
        expect(s.pages.portable().profile.nickname == who, "Delete removes a joined emoji");
        s.type(L"e\u0301");
        expect(s.pages.portable().profile.nickname == who + L"e\u0301", "combining accent at the limit");
        s.key(VK_BACK);
        expect(s.pages.portable().profile.nickname == who, "Backspace removes a complete accent");
        s.type(cat);
        s.click(s.center(id("movement menu")));
        s.click(s.center(Ui::choiceKey(id("move like"), int(SCSpeciesOtter))));
        expect(s.pages.portable().profile.movement == SCSpeciesOtter, "otter movement selection");
        s.click(s.center(id("movement menu")));
        s.click(s.center(Ui::choiceKey(id("move like"), int(SCSpeciesFerret))));
        expect(s.pages.portable().profile.movement == SCSpeciesFerret, "ferret movement selection");
        s.click(s.center(id("done tailoring")));
        expect(s.prefs.movement() == SCSpeciesFerret && s.prefs.family() == SCSpeciesDog && s.prefs.called() == who + cat,
               "custom name, body and chosen movement saved together");
    }
    for (bool panel : {false, true}) {
        Scene s(studio, false, panel ? Where::Panel : Where::Window, panel, panel ? 2 : 1., Page::Settings);
        s.prefs.choose(panel ? L"Noodle" : L"Brook");
        s.pages.page = Page::Settings;
        s.pages.gamesPage(1);
        s.frame();
        const auto prior = s.prefs.sight.roam;
        const auto toy = Spot{panel ? 119. : 172., panel ? 301. : 401.};
        std::set<int> rotation;
        for (size_t n = 0; n < shelfItems.size(); ++n) {
            s.selectedAct = int(n);
            s.context(toy);
            expect(s.acts.size() == shelfItems.size() && s.acts[n] == PlayRounds::name(shelfItems[n], s.prefs.movement()),
                   "shelf labels follow movement");
            expect(s.pages.previewToy() == shelfItems[n], "context menu gives the selected toy");
            s.click(toy);
            expect(s.pages.previewToy() != SCRoamNone && rotation.insert(s.pages.previewToy()).second,
                   "specific previews do not advance the random bag");
        }
        for (int i = 0; i < 40 && !s.pages.ui.focus(id("roam demo", 1)); ++i)
            s.key(VK_TAB);
        expect(s.pages.ui.focus(id("roam demo", 1)), "keyboard reaches Toy");
        s.selectedAct = 5;
        s.key(VK_F10, true);
        expect(s.pages.previewToy() == SCRoamLaser, "Shift+F10 chooses a toy");
        s.selectedAct = 7;
        s.key(VK_APPS);
        expect(s.pages.previewToy() == SCRoamBox && s.prefs.sight.roam == prior, "menu key and independent preview");
        s.selectedAct = 0;
        s.pages.ui.reduced = true;
        s.context(toy);
        expect(!s.pages.previewToy(), "reduce motion disables the toy preview");
    }
    std::printf("PASS %d family, name, motion and specific toy control checks\n", checks - before);
}
