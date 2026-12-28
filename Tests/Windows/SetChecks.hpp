#pragma once

// The provider is queried directly against app-drawn controls. No window,
// accessibility client, global input, application profile or desktop needed.
void setChecks(Studio &studio) {
    const int start = checks;
    const auto key = [](int kind, int slot) { return id("set piece", kind * 8 + slot); };
    const auto pieces = Ui::choiceKey(id("rack"), 1);
    const auto choice = [](int value) { return Ui::choiceKey(id("full sets"), value); };
    for (int layout = 0; layout < 4; ++layout) {
        const double scales[] = {1, 1.25, 1.5, 2};
        Scene s(studio, false, Where::Window, layout % 2 != 0, scales[layout]);
        s.prefs.mode(1);
        s.prefs.sight.roam.windows = false;
        const auto roam = s.prefs.sight.roam;
        Profile original;
        original.nickname = L"Pep";
        original.favorite = Greeting::Hop;
        original.finish.hat = Hat::crown;
        original.finish.clothes = Clothes::knit;
        original.finish.clothDye = 0x2e7061;
        s.prefs.keep(L"Shadow", original);
        s.pages.sketch(Pages::Sheet::Memes, original);
        s.frame();
        s.frame();
        auto &ui = s.pages.ui;
        auto items = std::make_shared<SetAccess>();
        const auto provider = std::shared_ptr<IAccessible>(items->reader(), [](IAccessible *v) { v->Release(); });
        const auto position = [&](Id target) {
            auto pos = std::find_if(ui.controls.begin(), ui.controls.end(), [&](const Ui::Control &c) { return c.key == target; });
            if (pos == ui.controls.end()) throw std::runtime_error("missing set control " + std::to_string(target));
            return *pos;
        };
        const auto status = [&](Id target, const wchar_t *title, LONG role, bool selected) {
            items->update(nullptr, scales[layout], ui.controls);
            LONG count = 0;
            expect(provider->get_accChildCount(&count) == S_OK && count == LONG(ui.controls.size()), "accessible child count");
            const auto it = std::find_if(ui.controls.begin(), ui.controls.end(), [&](const Ui::Control &c) { return c.key == target; });
            expect(it != ui.controls.end(), "accessible set item");
            VARIANT child{}, value{}, state{};
            child.vt = VT_I4;
            child.lVal = LONG(it - ui.controls.begin()) + 1;
            BSTR titleText = nullptr;
            expect(provider->get_accName(child, &titleText) == S_OK && titleText, "accessible name");
            wstring name(titleText);
            SysFreeString(titleText);
            expect(name.find(title) != wstring::npos, "spoken item label");
            expect(provider->get_accRole(child, &value) == S_OK && value.vt == VT_I4 && value.lVal == role, "accessible role");
            expect(provider->get_accState(child, &state) == S_OK && state.vt == VT_I4 &&
                   bool(state.lVal & (role == ROLE_SYSTEM_PAGETAB ? STATE_SYSTEM_SELECTED : STATE_SYSTEM_CHECKED)) == selected, "checked state");
        };
        const auto activate = [&](Id target) {
            expect(ui.assist(target, true), "accessible action captured");
            s.frame();
            s.frame();
        };
        const auto wearing = [&] { return s.pages.portable().profile.finish; };
        const auto canReplay = [&] {
            return std::any_of(ui.controls.begin(), ui.controls.end(), [](auto &c) { return c.key == id("replay costume") && c.enabled; });
        };
        const Id bow = key(SCFlourishCheer, SCSetHead), red = key(SCFlourishCheer, SCSetClothes);
        expect(!ui.assist(Ui::choiceKey(id("set mode"), 1), true) && !ui.assist(bow, true),
               "Sets has neither a Pieces toggle nor loose items");
        previewSeen = 0;
        activate(choice(6));
        expect(wearing().meme == SCFlourishCheer && previewSeen == SCFlourishCheer && canReplay(),
               "one click equips and previews");
        s.sheet(L"Outfit");
        activate(pieces);
        status(pieces, L"Pieces", ROLE_SYSTEM_PAGETAB, true);
        expect(!ui.assist(choice(6), true), "Pieces never invokes a complete set card");
        const auto search = [&](const wstring &text) {
            s.click(position(id("creator search", 1)).box.middle(), 2);
            s.type(text);
            s.frame();
        };
        search(L"clap");
        status(bow, L"Ribbon bow", ROLE_SYSTEM_CHECKBUTTON, true);
        status(red, L"Red varsity", ROLE_SYSTEM_CHECKBUTTON, true);
        expect(position(bow).name.find(L"2/2") != wstring::npos, "all parts counted");
        s.click(position(red).box.middle());
        status(red, L"Red varsity", ROLE_SYSTEM_CHECKBUTTON, false);
        expect(!wearing().setAction() && !canReplay() && !ui.assist(id("replay costume"), true),
               "partial set stops replay");
        expect(wearing().appearance(SCSpeciesCat).clothes == Clothes::knit, "underlying knit revealed");
        const Finish justBow = wearing();
        search(L"bongo");
        expect(wearing() == justBow && position(key(SCFlourishBongo, SCSetHead)).name.find(L"Bongo Beat") != wstring::npos,
               "search by source set does not equip it");
        const Id teal = key(SCFlourishBongo, SCSetClothes);
        expect(ui.assist(key(SCFlourishBongo, SCSetHead), false), "focus headphones");
        s.key(VK_RIGHT);
        expect(ui.focus(teal), "arrow focuses without toggling");
        s.key(VK_SPACE);
        expect(wearing().pieces[SCSetHead] == SCFlourishCheer && wearing().pieces[SCSetClothes] == SCFlourishBongo &&
               !wearing().setAction() && !canReplay(), "bow and jacket are independent");
        const auto mixed = wearing();
        const auto shown = mixed.appearance(SCSpeciesCat);
        expect(shown.clothes == Clothes::varsity && shown.clothDye == 0x1a9994 && shown.hat == Hat::none &&
               mixed.hat == Hat::crown && mixed.clothDye == 0x2e7061, "visible pieces preserve original wardrobe");
        status(teal, L"Teal varsity", ROLE_SYSTEM_CHECKBUTTON, true);
        search(L"varsity");
        expect(wearing() == mixed && position(red).name.find(L"1/2") != wstring::npos,
               "search across sets keeps the progress count");
        previewSeen = 0;
        activate(red);
        expect(wearing().setAction() == SCFlourishCheer && previewSeen == SCFlourishCheer,
               "matching jacket restores claps");
        s.sheet(L"Sets");
        expect(canReplay(), "a set completed through Outfit can replay");
        s.sheet(L"Outfit");
        activate(red);
        expect(!canReplay() && !wearing().setAction(), "remove stops claps");
        activate(teal);
        expect(wearing() == mixed && s.prefs.profile() == original, "draft only");
        s.click(s.center(id("done tailoring")));
        expect(!s.pages.isCustomizing() && s.prefs.profile().finish == mixed && s.prefs.called() == L"Pep", "save mixed design");
        expect(s.prefs.mode() == 1 && s.prefs.sight.roam == roam && s.prefs.file()->name == L"Shadow", "body and unrelated settings unchanged");
        s.settle();
        reactionSeen = 0;
        s.click(s.center(win::id("pat")), 2);
        expect(reactionSeen == SCFlourishHop, "ordinary greeting while incomplete");
        s.pages.customize();
        s.frame();
        s.sheet(L"Outfit");
        status(pieces, L"Pieces", ROLE_SYSTEM_PAGETAB, true);
        expect(position(id("remove set pieces")).name.find(L"Clap Club") != wstring::npos,
               "open on the saved head piece");
        activate(id("remove set pieces"));
        expect(!wearing().pieces[SCSetHead] && wearing().pieces[SCSetClothes] == SCFlourishBongo,
               "remove only this set");
        s.sheet(L"Sets");
        activate(choice(6));
        expect(wearing().setAction() == SCFlourishCheer && canReplay(),
               "full set restores every matching piece");
        activate(id("remove costume"));
        expect(wearing() == original.finish && !canReplay(), "take off reveals original wardrobe");
        s.key(VK_ESCAPE);
        expect(s.prefs.profile().finish == mixed, "cancel preserves saved pieces");
        expect(!ui.assist(teal, true), "stale control ignored after exit");
        s.pages.sketch(Pages::Sheet::Outfit, s.prefs.profile(), Pages::Rack::Clothes);
        s.frame();
        s.click({585, 285});
        const auto ordinary = wearing();
        expect(ordinary.pieces[SCSetHead] == SCFlourishCheer && !ordinary.pieces[SCSetClothes] &&
                   ordinary.clothes == Clothes::knit && ordinary.clothDye == original.finish.clothDye,
               "choosing a regular jacket keeps the set bow and underlying dye");
        s.key(VK_ESCAPE);
        expect(s.prefs.profile().finish == mixed, "cancel regular layer");
    }
    {
        Scene s(studio, false);
        s.prefs.chooseKind(SCSpeciesFox);
        Profile fox;
        fox.finish.pieces = {SCFlourishLeaves, 0, SCFlourishPhone, SCFlourishPhone, SCFlourishLeaves};
        s.pages.sketch(Pages::Sheet::Memes, fox);
        s.frame();
        const auto invoke = [&](Id target) {
            expect(s.pages.ui.assist(target, true), "fox set action available");
            s.frame();
            s.frame();
        };
        expect(s.pages.portable().profile.finish.setAction() == SCFlourishLeaves, "head determines the fox greeting");
        expect(s.pages.portable().profile.finish == fox.finish, "browse full sets without changing either complete set");
        previewSeen = 0;
        invoke(choice(2));
        expect(s.pages.portable().profile.finish.setAction() == SCFlourishPhone && previewSeen == SCFlourishPhone,
               "the full Phone Thief card can prefer the fox camera bag");
        s.pages.ui.reduced = true;
        s.frame();
        expect(!s.pages.ui.assist(id("replay costume"), true), "reduced motion disables accessible replay");
    }
    std::printf("PASS %d set picker, keyboard, MSAA, save, cancel and greeting checks at four display scales\n", checks - start);
}
