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
            s.click({(panel ? 62. : 86.) + (panel ? 85. : 96.) * (i % 4),
                     (panel ? 372. : 375.) + (panel ? 30. : 33.) * (i / 4)});
            expect(s.prefs.family() == family && s.prefs.cat == speciesInfo(family).favorite,
                   "all eight family selectors have distinct targets");
        }
        s.key(VK_UP);
        expect(s.prefs.family() == SCSpeciesRabbit, "up one row from ferrets");
        s.key(VK_LEFT);
        s.key(VK_LEFT);
        expect(s.prefs.family() == SCSpeciesDog, "keyboard returns to dogs");
        const auto dogs = s.prefs.everyone(SCSpeciesDog);
        expect(dogs.size() == 17, "all dog targets present");
        for (int j = 0; j < 17; ++j) {
            const double step = panel ? 34.8 : 43.;
            s.click({(panel ? 33.5 : 54.) + step * (j % 9 + (j >= 9 ? .5 : 0.)),
                     (panel ? 474. : 479.) + (j >= 9 ? .5 : -.5) * step});
            expect(s.prefs.cat == dogs[size_t(j)], "distinct dog portrait and no scrolling");
        }
        s.key(VK_UP);
        expect(s.prefs.cat == dogs[7], "keyboard moves to corresponding top-row dog");
        s.key(VK_DOWN);
        expect(s.prefs.cat == dogs[16], "keyboard reaches last dog");
        s.click({panel ? 346. : 442., panel ? 474. : 479.});
        // The tray asks Front to open a separate window. A panel frame
        // cannot host the draft itself.
        expect(s.createRequests == 1 && (panel || s.pages.isCustomizing()), "plus stays fixed beside two rows");
    }
    {
        Scene s(studio, true, Where::Window, true, 1.25);
        s.pages.customize(true);
        s.frame();
        const auto dogs = s.prefs.everyone(SCSpeciesDog);
        for (int i = 0; i < 17; ++i) {
            s.click({482. + (i % 9) * 36 + (i >= 9 ? 18. : 0.), i >= 9 ? 476. : 440.});
            expect(s.pages.portable().profile.base == dogs[size_t(i)], "every original dog in Creator");
        }
        s.key(VK_UP);
        expect(s.pages.portable().profile.base == dogs[7], "Creator navigates two rows of dogs");
        s.click({537, 104}, 2);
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
        s.click({770, 106});
        s.click({674, 407});
        expect(s.pages.portable().profile.movement == SCSpeciesOtter, "otter movement selection");
        s.click({770, 106});
        s.click({777, 409});
        expect(s.pages.portable().profile.movement == SCSpeciesFerret, "ferret movement selection");
        s.click({665, 30});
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
