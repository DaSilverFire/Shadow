#pragma once

// Cross-check every compatible combination against the required-slot table.
// A busy gesture and a latent saved action must not leak into a mixed outfit.
static void setRules() {
    int combinations = 0, single = 0, ready = 0, dual = 0, same = 0;
    for (const auto family : families) {
        std::array<vector<int>, SCSetNeck + 1> slots;
        for (auto &row : slots)
            row.push_back(0);
        for (const auto &style : costumes) {
            if (style.family != family) continue;
            const auto required = selection(sc_set_all(style.kind));
            check(required[SCSetHead] || required[SCSetBack], "every set has a primary object");
            for (int i = 0; i <= SCSetNeck; ++i)
                if (required[i]) {
                    ++single;
                    slots[i].push_back(style.kind);
                    Finish f;
                    f.wearMeme(&style);
                    f.ownMemeCoat = f.regularReaction = true;
                    check(f.equip(i, nullptr) && !f.setAction(), "missing piece must silence the set");
                    check(f.hasSet() == f.ownMemeCoat && f.hasSet() == f.regularReaction, "preserve flags until the last piece");
                    check(f.equip(i, &style) && f.setAction() == style.kind, "restore the last piece");
                    const auto shown = f.appearance(family);
                    if (i == SCSetClothes)
                        check(shown.clothes != Clothes::none && shown.clothDye.has_value(), "cloth and tint restored");
                }
        }
        for (int head : slots[0]) for (int detail : slots[1]) for (int back : slots[2])
            for (int clothes : slots[3]) for (int neck : slots[4]) {
                Finish f;
                f.hat = Hat::crown;
                f.glasses = Eyewear::round;
                f.back = Back::pack;
                f.coat = 0x839ab1;
                f.wear = Wear::scarf;
                f.clothes = Clothes::stars;
                f.pieces = {head, detail, back, clothes, neck};
                const auto full = [&](int kind) {
                    if (!kind) return false;
                    const auto required = selection(sc_set_all(kind));
                    for (int i = 0; i <= SCSetNeck; ++i)
                        if (required[i] && f.pieces[i] != required[i]) return false;
                    return true;
                };
                const int want = full(head) ? head : full(back) ? back : 0;
                if (head != back && full(head) && full(back)) {
                    ++dual;
                    check(family == SCSpeciesFox && head == SCFlourishLeaves && neck == SCFlourishLeaves &&
                              back == SCFlourishPhone && clothes == SCFlourishPhone && !detail &&
                              f.setAction() == SCFlourishLeaves, "Leaf Mode wins over Phone Thief");
                    Finish phone = f;
                    phone.equip(SCSetHead, nullptr);
                    check(phone.setAction() == SCFlourishPhone, "removing the leaf reveals Phone Thief");
                }
                same += head == back && full(head);
                ready += want != 0;
                ++combinations;
                check(f.validSet(family) && f.setAction() == want, "derived greeting uses the head set first");
                const auto painted = f.appearance(family);
                check(painted.hat == (head || detail ? Hat::none : Hat::crown), "hat visibility");
                check(painted.glasses == (head == SCFlourishToast ? Eyewear::none : Eyewear::round), "glasses visibility");
                check(painted.back == (back ? Back::none : Back::pack), "pack visibility");
                if (!want)
                    check(painted.coat == f.coat, "no palette until complete");
                if (!neck)
                    check(painted.wear == f.wear, "keep ordinary scarf");
                if (!clothes)
                    check(painted.clothes == f.clothes, "keep ordinary shirt");
                f.ownMemeCoat = true;
                check(f.appearance(family).coat == f.coat && f.setAction() == want, "colors do not unlock or lock reactions");
                if (want) {
                    CostumeRequest pending{L"pet", want, 9};
                    f.equip(want == head ? SCSetHead : SCSetBack, nullptr);
                    check(!pending.ready(L"pet", f.setAction(), SCInput{}, true, 1) && !pending.kind, "stale tray request cancelled");
                }
            }
    }
    check(single == 130 && combinations == 2704 && ready == 365 && dual == 1 && same == 25, "full combinatorial coverage");
    std::printf("PASS all %d slot combinations across fourteen families with %d active combinations, %d distinct double match and %d unique pieces\n",
                combinations, ready, dual, single);
}

// Called inside the existing redirected HKCU test. Query the stable wire keys
// so the test catches a reader and writer that would agree on the wrong field.
static void setStorage(Prefs &p, const wstring &id, const wstring &legacy) {
    const DotStyle dot = p.dot;
    const auto mode = p.mode();
    const auto roam = p.sight.roam;
    int saved = 0;
    for (const auto &style : costumes) {
        const auto path = style.kind >= SCFlourishScholar ? legacy.substr(0, legacy.rfind(L"\\Pets\\")) + L"\\Grove.v1\\" + id : legacy;
        Profile pet;
        pet.base = speciesInfo(style.family).favorite;
        pet.nickname = L"Pep";
        pet.made = 5100;
        pet.favorite = Greeting::Hop;
        pet.finish.hat = Hat::crown;
        pet.finish.wear = Wear::collar;
        pet.finish.clothDye = 0x123456;
        pet.face = {21, 34, 55};
        for (int i = SCSetHead; i <= SCSetNeck; ++i) {
            if (!sc_set_piece_name(style.kind, i)) continue;
            pet.finish.equip(i, &style);
            pet.finish.ownMemeCoat = pet.finish.regularReaction = true;
            p.pets.clear();
            p.keep(id, pet);
            p.choose(id);
            p.save();
            auto loaded = Prefs::load();
            check(loaded.profile() == pet && loaded.profile().face == pet.face && loaded.cat == id, "stored set pieces");
            check(loaded.mode() == mode && loaded.dot == dot && loaded.sight.roam == roam && loaded.called() == L"Pep", "independent preferences");
            wchar_t text[48]{};
            DWORD length = sizeof text;
            check(RegGetValueW(HKEY_CURRENT_USER, path.c_str(), pieceSlots[i].preference, RRF_RT_REG_SZ, nullptr, text, &length) ==
                      ERROR_SUCCESS && wstring(text) == style.key, "stable per-slot registry key");
            length = sizeof text;
            check(RegGetValueW(HKEY_CURRENT_USER, path.c_str(), L"Meme", RRF_RT_REG_SZ, nullptr, text, &length) == ERROR_FILE_NOT_FOUND,
                  "no second stored action ID");
            ++saved;
        }
        const wchar_t bad[] = L"missing-style";
        check(RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), L"SetHead", REG_SZ, bad, sizeof bad) == ERROR_SUCCESS, "stage unavailable piece");
        const auto original = Prefs::load().profile();
        check(!original.finish.hasSet() && original.finish.hat == Hat::crown && original.face.empty() && original.nickname == pet.nickname,
              "discard invalid pieces and cached thumbnail only");
    }
    check(saved == 130, "all individual registry keys revisited");
    std::printf("PASS %d mixed wardrobe saves, original settings, nickname, thumbnail and invalid-piece fallback\n", saved);
}

// Exercise the same transitions without installing another client. The
// enclosing settings test has already redirected HKCU to a disposable key.
static void outfitRecovery(Prefs &p, const wstring &id, const wstring &path) {
    const int initial = checked;
    Profile pet;
    pet.base = L"Shadow";
    pet.made = 1898;
    pet.nickname = L"Pep";
    pet.face = {3, 1, 4, 1, 5};
    pet.finish.hat = Hat::crown;
    pet.finish.clothes = Clothes::knit;
    pet.finish.clothDye = 0x337788;
    pet.finish.equip(SCSetHead, costume(L"cheer"));
    pet.finish.equip(SCSetClothes, costume(L"bongo"));
    pet.finish.regularReaction = pet.finish.ownMemeCoat = true;
    const auto replace = [&] {
        p = Prefs::load();
        p.keep(id, pet);
        p.choose(id);
        p.save();
    };
    const auto erase = [&](const wchar_t *key) {
        check(RegDeleteKeyValueW(HKEY_CURRENT_USER, path.c_str(), key) == ERROR_SUCCESS, "remove test profile value");
    };
    const auto text = [&](const wchar_t *key, const wstring &s) {
        check(RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), key, REG_SZ, s.c_str(), DWORD((s.size() + 1) * 2)) ==
              ERROR_SUCCESS, "write legacy text");
    };
    const auto strip = [&] {
        for (auto field : {L"SetHead", L"SetClothes", L"MyColors", L"RegularReaction"})
            erase(field);
    };
    replace();
    strip();
    erase(L"Face");
    text(L"Name", L"Pip");
    auto old = Prefs::load();
    const auto restored = old.profile(id);
    check(restored.nickname == L"Pip" && restored.finish == pet.finish && restored.face == pet.face,
          "restore both pieces, both preferences and the matching thumbnail after a rename");
    check(Prefs::load().profile(id) == restored, "recovery persisted without another edit");
    strip();
    check(!Prefs::load().profile(id).finish.hasSet(), "taking off the mix alone wins");
    text(L"Name", L"Fresh");
    check(!Prefs::load().profile(id).finish.hasSet(), "cleared backup cannot reappear after another rename");
    const auto number = [&](const wstring &key, const wchar_t *name, DWORD value) {
        check(RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_DWORD, &value, sizeof value) == ERROR_SUCCESS,
              "stage profile data");
    };
    const wstring copy = L"Software\\ShadowCat\\Companion\\MixedOutfits.v1\\" + id;
    for (const auto *field : {L"DoubleClick", L"Page", L"Movement"}) {
        replace();
        strip();
        number(path, field, 1);
        const auto updated = Prefs::load().profile(id);
        check(updated.finish == pet.finish && updated != pet, "preserve independent change along with the mix");
        check(Prefs::load().profile(id) == updated, "restored layer written back for next launch");
    }
    replace();
    strip();
    number(path, L"ClothesColor", 0x776655);
    text(L"Name", L"New dye");
    check(!Prefs::load().profile(id).finish.hasSet(), "a different underlying dye supersedes the mix");
    replace();
    strip();
    number(copy, L"Complete", 1u << SCSetHead);
    text(L"Name", L"Damaged");
    check(!Prefs::load().profile(id).finish.hasSet(), "partial backup cannot replace live data");
    replace();
    strip();
    text(L"Name", L"After a crash");
    check(RegDeleteKeyValueW(HKEY_CURRENT_USER, copy.c_str(), L"Complete") == ERROR_SUCCESS, "simulate interrupted write");
    check(!Prefs::load().profile(id).finish.hasSet(), "ignore a snapshot without a final marker");
    pet.motion = Motion{1.234, 1.456, 20, 60};
    replace();
    strip();
    text(L"Name", L"Rounded");
    const auto rounded = Prefs::load().profile(id);
    check(rounded.finish == pet.finish && rounded.motion && rounded.motion->speed == 1.23,
          "protect a pace with extra precision before first reopen");
    pet.motion.reset();
    replace();
    strip();
    text(L"Name", L"Changed");
    text(L"Hat", racks::hats[size_t(Hat::none)].name);
    check(!Prefs::load().profile(id).finish.hasSet(), "deliberate change to the regular wardrobe");
    replace();
    strip();
    text(L"Name", L"New pet");
    DWORD stamp = 1900;
    check(RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), L"Made", REG_DWORD, &stamp, sizeof stamp) == ERROR_SUCCESS,
          "replace saved identity");
    check(!Prefs::load().profile(id).finish.hasSet(), "new creation time prevents replay");
    replace();
    strip();
    text(L"Name", L"Same family");
    text(L"Base", L"Miso");
    check(!Prefs::load().profile(id).finish.hasSet(), "new template prevents replay");
    replace();
    strip();
    text(L"Name", L"Whole");
    text(L"Meme", L"toast");
    check(Prefs::load().profile(id).finish.meme == SCFlourishToast, "an older whole outfit wins");
    replace();
    strip();
    text(L"Name", L"Unsupported");
    text(L"SetHead", L"missing");
    check(!Prefs::load().profile(id).finish.hasSet(), "malformed slots cannot revive an old mix");
    replace();
    auto changed = pet;
    changed.nickname = L"Explicit";
    changed.finish.wearMeme(nullptr);
    p.keep(id, changed);
    p.save();
    check(Prefs::load().profile(id) == changed, "current client can rename and take off in one operation");
    replace();
    check(RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str()) == ERROR_SUCCESS, "legacy deletion");
    auto gone = Prefs::load();
    check(!gone.pets.count(id), "never recreate a deleted profile");
    DWORD bytes = 0;
    check(RegGetValueW(HKEY_CURRENT_USER, copy.c_str(), L"Complete", RRF_RT_REG_DWORD, nullptr, nullptr, &bytes) ==
              ERROR_FILE_NOT_FOUND, "discard orphaned protection");
    gone.keep(id, changed);
    gone.save();
    check(Prefs::load().profile(id) == changed, "no backup survives deletion");
    std::printf("PASS %d outfit recovery, deliberate edit, replacement and deletion checks\n", checked - initial);
}
