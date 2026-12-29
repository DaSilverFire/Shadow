#pragma once
// Only the app's own offscreen canvases are exported. The two entry points
// use different disposable fixtures so the missing-body tests stay offline.
static void creatorGrids(Studio &studio, bool starter, const wstring &folder) {
    const int start = checks;
    const auto save = [&](Scene &s, const wstring &name) {
        if (!folder.empty()) {
            s.event(Event::Leave, {});
            s.frame();
            expect(s.save((updates::Path(folder) / (name + L".png")).wstring()), "save creator frame");
        }
    };
    const auto find = [](const Scene &s, Id key) {
        for (const auto &c : s.pages.ui.controls)
            if (c.key == key)
                return c;
        throw std::runtime_error("missing creator control " + std::to_string(key));
    };
    const auto body = [](const wstring &name) {
        const auto *file = CatFile::named(name);
        int i = 0;
        for (const auto &other : CatFile::all()) {
            if (&other == file)
                return Ui::choiceKey(id("base"), i);
            if (other.family == file->family)
                ++i;
        }
        throw std::runtime_error("missing body");
    };
    const auto search = id("creator search", 0);
    auto &supply = PetSupply::shared();
    if (starter) {
        expect(!supply.adjacent().empty() && !supply.ready(L"Yuzu"), "offline optional body");
        Scene s(studio, true, Where::Window, true, 1.25, Page::Cats, {762, 500});
        s.pages.ui.reduced = true;
        Profile draft;
        draft.nickname = L"Bo";
        draft.movement = SCSpeciesFerret;
        draft.finish.eyes = 0xf1a238;
        draft.finish.hat = Hat::crown;
        draft.finish.wearMeme(costume(SCFlourishSolo));
        s.pages.sketch(Pages::Sheet::Looks, draft, Pages::Rack::Neck, true);
        s.frame();
        const auto original = s.pages.portable().profile;
        const auto click = [&](Id key) { s.click(s.center(key)); };
        click(search);
        s.type(L"DaChShUnD");
        expect(find(s, search).name.ends_with(L"DaChShUnD"),
               "shorter name cannot reset a longer search caret");
        expect(find(s, body(L"Frankie")).enabled && find(s, body(L"Pretzel")).enabled &&
                   find(s, body(L"Schnitzel")).enabled,
               "three breeds together");
        save(s, L"Dachshunds");
        s.key(VK_ESCAPE);
        expect(s.pages.isCustomizing() && !s.downloads->busy(),
               "Escape clears a query without losing the draft");
        s.type(L"shiba");
        expect(find(s, id("coat", 9)).name.starts_with(L"Shiba coat") &&
                   find(s, body(L"Yuzu")).name.starts_with(L"Shiba Inu") &&
                   find(s, body(L"Yuzu")).name.ends_with(L"download required"),
               "distinct Shiba coat and native rig");
        save(s, L"Shiba");
        click(body(L"Yuzu"));
        expect(!s.downloads->busy() && !supply.ready(L"Yuzu") &&
                   find(s, id("get look")).name.ends_with(L" MB"),
               "size shown before starting a transfer");
        save(s, L"Look-Offer");
        s.key(VK_ESCAPE);
        expect(s.pages.isCustomizing() && s.pages.portable().profile == original &&
                   !supply.ready(L"Yuzu"),
               "cancel offer keeps active pet and draft");
        click(body(L"Yuzu"));
        click(id("get look"));
        const auto deadline = now() + 45;
        while (s.downloads->busy() && now() < deadline) {
            s.frame();
            Sleep(8);
        }
        s.frame();
        const auto after = s.pages.portable().profile;
        expect(!s.downloads->busy() && supply.ready(L"Yuzu") && after.base == L"Yuzu" &&
                   after.finish == original.finish && after.movement == original.movement &&
                   after.nickname == original.nickname && s.prefs.cat == L"Biscuit",
               "preview download changes only the draft body");
        click(id("coat", 9));
        expect(s.pages.portable().profile.base == L"Koda" &&
                   s.pages.portable().profile.finish.lookKey == L"shiba",
               "the alternative Shiba rig can still be selected");
        click(id("clear creator search", 0));
        s.type(L"Yuzu");
        s.key(VK_RETURN);
        expect(s.pages.isCustomizing() && s.pages.portable().profile.base == L"Yuzu" &&
                   s.pages.portable().profile.finish.lookKey.empty(),
               "Enter applies the one name match without saving");
        click(id("cancel"));
        expect(s.prefs.cat == L"Biscuit" && s.prefs.made().empty() && supply.ready(L"Yuzu"),
               "discarding the draft leaves the verified file available");
        std::printf("PASS %d starter creator checks including offer, cancellation, alternate Shiba, "
                    "draft and movement\n",
                    checks - start);
        return;
    }
    int bodies = 0, coats = 0, pieces = 0, sets = 0;
    for (auto family : families) {
        const bool small = family % 2 == 0;
        Scene s(studio, false, Where::Window, !small, small ? 1. : 1.25, Page::Cats,
                small ? Size{762, 500} : Size{862, 541});
        s.prefs.choose(speciesInfo(family).favorite);
        const auto original = s.prefs.cat;
        s.pages.customize(true);
        s.frame();
        const auto name = wstring(speciesInfo(family).title);
        save(s, name + L"-Looks");
        int count = 0;
        for (const auto &entry : supply.entries()) {
            if (entry.family != family)
                continue;
            const auto key = body(entry.name);
            s.gridClick(key);
            const auto p = s.pages.portable().profile;
            expect(p.base == entry.name && p.finish.lookKey.empty() && find(s, key).checked,
                   "every base in the family is a distinct selectable tile");
            ++bodies;
            ++count;
        }
        for (const auto &entry : PetDesign::all()) {
            if (CatFile::named(entry.base)->family != family)
                continue;
            const auto key = id("coat", entry.index);
            s.gridClick(key);
            const auto p = s.pages.portable().profile;
            expect(p.base == entry.base && p.finish.lookKey == entry.key && find(s, key).checked,
                   "every atlas coat retains its own key and base");
            ++coats;
            ++count;
        }
        expect(count >= 3 && s.prefs.cat == original, "within one family, draft only");
        s.pages.ui.reduced = true;
        s.key(VK_HOME);
        s.key(VK_END);
        s.key(VK_SPACE);
        expect(s.pages.isCustomizing(), "scroll and Space do not save");
        s.pages.ui.reduced = false;
        s.sheet(L"Outfit");
        s.click(s.center(Ui::choiceKey(id("rack"), 1)));
        save(s, name + L"-Pieces");
        for (const auto &style : costumes) {
            if (style.family != family)
                continue;
            const auto required = selection(sc_set_all(style.kind));
            for (int slot = SCSetHead; slot <= SCSetNeck; ++slot) {
                if (!required[slot])
                    continue;
                const auto key = id("set piece", style.kind * 8 + slot);
                previewSeen = 0;
                s.gridClick(key);
                const auto p = s.pages.portable().profile;
                expect(p.finish.pieces[slot] == style.kind && find(s, key).checked,
                       "wear one real piece");
                const bool complete = p.finish.pieces == required;
                expect(p.finish.setAction() == (complete ? style.kind : 0) &&
                           previewSeen == (complete ? style.kind : 0),
                       "only matching all required pieces previews a reaction");
                ++pieces;
            }
            s.click(s.center(id("worn pieces")));
            expect(find(s, id("worn pieces")).checked, "filter by worn items");
            if (style.kind == SCFlourishCheer || style.kind == SCFlourishSolo)
                save(s, name + L"-Worn");
            s.click(s.center(id("clear pieces")));
            expect(!s.pages.portable().profile.finish.hasSet() && !find(s, id("worn pieces")).checked,
                   "clearing the outfit exits the worn filter");
            ++sets;
        }
        s.sheet(L"Sets");
        save(s, name + L"-Sets");
        expect(!s.pages.ui.assist(id("worn pieces"), true) &&
                   !s.pages.ui.assist(id("creator search", 1), false),
               "Sets contains only whole outfits");
        s.key(VK_ESCAPE);
        expect(s.prefs.cat == original && s.prefs.made().empty(), "all preview changes are disposable");
        std::printf("PASS %s, %d combined looks\n", narrow(name).c_str(), count);
        std::fflush(stdout);
    }
    expect(bodies == 109 && coats == 32 && pieces == 130 && sets == 54, "complete creator inventory");
    std::printf("PASS %d checks on %d bodies, %d coats, %d pieces and %d complete sets\n",
                checks - start, bodies, coats, pieces, sets);
}
