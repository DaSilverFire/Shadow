#pragma once
// Feed the app's offscreen controls and wait only for its private worker.
// Never send global input. This process starts with just 12 installed pets.
void groveUI(Studio &studio) {
    const int before = checks;
    auto &library = PetSupply::shared();
    expect(!library.adjacent().empty() && !library.ready(L"Honey"),
           "private starter fixtures with the offline pack");
    Scene s(studio, false);
    s.frame();
    auto live = [&](Id key) {
        const auto &controls = s.pages.ui.controls;
        return std::any_of(controls.begin(), controls.end(),
                           [&](const auto &c) { return c.key == key && c.enabled; });
    };
    auto press = [&](Id key) {
        if (!s.pages.ui.assist(key, true))
            throw std::runtime_error("missing Grove control " + std::to_string(key));
        s.frame();
        s.frame();
    };
    auto wait = [&](auto done) {
        const auto deadline = now() + 120;
        do {
            s.frame();
            if (done())
                return;
            Sleep(15);
        } while (now() < deadline);
        throw std::runtime_error("UI worker failed to complete");
    };
    const wstring honey = L"Honey";
    const auto code = std::hash<wstring>{}(honey);
    const Id love = id("heart") ^ code, use = id("library pet") ^ code,
             remove = id("library extra") ^ code;
    press(id("pet library"));
    expect(s.pages.browsing && live(id("add shown")), "open catalog");
    s.click({425, 80});
    s.type(honey);
    expect(live(use) && live(love) && !live(remove), "filter finds optional pet");
    press(love);
    expect(s.prefs.favoritePets.contains(honey), "mark favorite");
    press(use);
    wait([&] { return !s.pages.browsing; });
    expect(s.prefs.cat == honey && s.prefs.available(honey), "get and activate");
    press(id("pet library"));
    s.pages.libraryTab = 2;
    s.frame();
    expect(live(use) && !live(remove), "no remove control for current pet");
    s.prefs.choose(L"Shadow");
    s.frame();
    expect(!live(remove), "no remove control for a favorite");
    press(love);
    s.pages.libraryTab = 0;
    s.frame();
    s.click({426, 79});
    s.type(honey);
    expect(live(remove), "other downloaded pets are removable");
    press(remove);
    s.key(VK_ESCAPE);
    expect(library.ready(honey), "Escape cancels removal");
    press(remove);
    s.click({562, 331});
    expect(!library.ready(honey), "confirmed removal");
    press(id("add shown"));
    s.click({562, 331});
    wait([&] { return library.ready(honey) && live(id("offline pack")); });
    expect(s.prefs.cat == L"Shadow" && !library.ready(L"Berry"),
           "batch honors filters without changing selection");
    press(id("back from library"));
    press(id("kinds"));
    press(id("family tile", SCSpeciesWolf));
    expect(s.pages.browsing && live(id("library pet") ^ std::hash<wstring>{}(L"Timber")),
           "uninstalled family opens its filter");
    press(id("back from library"));
    for (const auto *body : {L"Hazel", L"Briar"}) {
        PetDraft pending;
        pending.profile.base = body;
        pending.profile.nickname = L"Pat";
        s.pages.browse(SCSpeciesSquirrel, pending);
        s.frame();
        press(id("restore pet"));
        wait([&] { return s.pages.isCustomizing(); });
        expect(library.ready(body) && s.prefs.cat == L"Shadow" &&
                   s.pages.portable().profile == pending.profile,
               "resume draft in place without applying it");
        s.key(VK_ESCAPE);
        expect(s.prefs.cat == L"Shadow" && !s.pages.isCustomizing(), "cancel import");
    }
    std::puts(
        "PASS UI search, favorite, get, removal, filtered batch, missing family, resume and cancel");
    std::fflush(stdout);

    Profile pet;
    pet.nickname = L"Night";
    pet.finish.wearMeme(costume(SCFlourishScholar));
    pet.finish.ownMemeCoat = true;
    pet.finish.coat = 0x6a608e;
    s.prefs.keep(L"Shadow", pet);
    s.frame();
    press(id("copy pet"));
    expect(s.pages.isCustomizing() && s.pages.portable().profile.finish == pet.finish,
           "copy current outfit");
    press(id("animate pet"));
    expect(s.pages.animating(), "open pose editor");
    s.selectedAct = 1;
    press(id("try a move"));
    const auto wave = s.pages.portable().profile.animations;
    expect(wave && wave->size() == 1 && wave->front().name == L"Little wave" &&
               wave->front().clip == SCIdle,
           "start an example");
    press(id("add pose"));
    const auto added = s.pages.portable().profile.animations;
    expect(added->front().frames.size() == wave->front().frames.size() + 1, "insert key on timeline");
    press(id("undo pose"));
    expect(sameActions(s.pages.portable().profile.animations, wave), "undo");
    press(id("redo pose"));
    expect(sameActions(s.pages.portable().profile.animations, added), "redo");
    press(id("remove pose"));
    expect(sameActions(s.pages.portable().profile.animations, wave), "remove the interior key");
    s.selectedAct = SCWalk;
    press(id("pose action"));
    expect(s.acts.size() == SCClipCount, "all canonical action slots");
    s.selectedAct = 2;
    press(id("try a move"));
    auto both = s.pages.portable().profile.animations;
    expect(both && both->size() == 2 && both->back().clip == SCWalk, "independent second slot");
    press(id("compare pose"));
    press(id("play pose"));
    s.skip(.2);
    s.frame();
    press(id("play pose"));
    expect(sameActions(both, s.pages.portable().profile.animations), "playback does not edit");
    press(id("apply poses"));
    expect(!s.pages.animating() && !s.prefs.profile().animations &&
               sameActions(s.pages.portable().profile.animations, both),
           "apply to draft only");
    press(id("animate pet"));
    s.selectedAct = 3;
    press(id("try a move"));
    press(id("cancel poses"));
    expect(sameActions(both, s.pages.portable().profile.animations), "cancel nested animation edit");
    for (auto family : families) {
        s.click(s.center(id("movement menu")));
        if (s.pages.portable().profile.movement.value_or(SCSpeciesCat) != family)
            press(Ui::choiceKey(id("move like"), family));
        else
            s.click(s.center(id("movement menu")));
        expect(s.pages.portable().profile.movement.value_or(SCSpeciesCat) == family,
               "all movement guide choices");
    }
    s.click(s.center(id("movement menu")));
    press(Ui::choiceKey(id("move like"), SCSpeciesCat));
    s.click(s.center(id("done tailoring")));
    expect(s.prefs.profile().isMade() && s.prefs.profile().finish == pet.finish &&
               sameActions(s.prefs.profile().animations, both) && s.prefs.profile(L"Shadow") == pet,
           "save copy without changing source");
    const auto original = s.prefs.cat;
    s.pages.customize();
    s.frame();
    press(id("duplicate draft"));
    expect(sameActions(s.pages.portable().profile.animations, both),
           "copy preserves spare and assigned takes");
    s.click(s.center(id("done tailoring")));
    expect(s.prefs.cat != original && s.prefs.made().size() == 2 &&
               sameActions(s.prefs.profile().animations, both) &&
               s.prefs.called() != s.prefs.called(original),
           "two independently named copies");
    std::puts("PASS nested pose editor transactions, 59 slots, undo, redo, timeline, compare, both "
              "saves, all 14 guide choices");
    std::fflush(stdout);
    s.pages.turn(Page::Settings);
    s.frame();
    press(Ui::choiceKey(id("settings topics"), 1));
    press(id("open effects"));
    s.click({414, 280}); // slider in the centered Effects volume card
    s.key(VK_ESCAPE);
    expect(!s.prefs.sound && s.prefs.effectsVolume < .84, "effects volume independent of mute");
    for (bool tray : {false, true}) {
        Scene t(studio, false, tray ? Where::Panel : Where::Window, tray, tray ? 1.25 : 1.,
                Page::Settings);
        t.pages.turn(Page::Settings);
        t.pages.stylesTab();
        t.frame();
        for (const char *name : {"tip shape", "tip palette", "tip motion", "tip trail", "tip click"}) {
            t.pages.ui.focusKey(id(name));
            t.key(VK_RIGHT);
        }
        const auto style = t.prefs.dot;
        expect(style.decor == CursorDecor{TipShape::Diamond, TipMotion::Pulse, TipTrail::Comet,
                                          TipClick::Ripple} &&
                   style.inner == tipColors[1].core,
               "independent keyboard effect and color controls");
        t.click(t.center(id("cursor demo")));
        t.pages.ui.reduced = true;
        t.frame();
        expect(t.prefs.dot == style, "reduced motion preserves controls");
        t.key(VK_ESCAPE);
        expect(!t.pages.editing, "return to settings");
    }
    std::printf(
        "PASS %d Grove UI checks including separate sound level, cursor effects and reduced motion\n",
        checks - before);
}
