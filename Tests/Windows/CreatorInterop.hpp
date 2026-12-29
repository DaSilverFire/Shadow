#pragma once
// Included by CreatorTools.cpp. Keep all mutations inside a new output.
struct LocalRegistry {
    HKEY key = nullptr;
    wstring name = L"Software\\CreatorTests-" + Prefs::newId();
    LocalRegistry() {
        DWORD status = 0;
        expect(RegCreateKeyExW(HKEY_CURRENT_USER, name.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                              &key, &status) == ERROR_SUCCESS && status == REG_CREATED_NEW_KEY,
               "private settings root");
        expect(RegOverridePredefKey(HKEY_CURRENT_USER, key) == ERROR_SUCCESS, "redirect test profile");
    }
    ~LocalRegistry() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(key);
            RegDeleteTreeW(HKEY_CURRENT_USER, name.c_str());
        }
    }
};
void interop(Studio &s, const fs::path &root, const fs::path &out) {
    scope = "Creator files";
    const auto original = workshop(root, L"Eclipse");
    const auto v2 = exchange::parse(exchange::readBytes(original.wstring()));
    const auto path = (out / L"Fixture.shadowpet").wstring();
    const auto dest = (out / L"Rebuilt.shadowpet").wstring();
    int accepted = 0, rejected = 0;
    const auto test = [&](const Json &input, bool valid) {
        const auto text = input.dump();
        exchange::saveBytes(path, text.data(), text.size(), true);
        const auto unchanged = fs::exists(dest) ? exchange::readBytes(dest) : std::string();
        PetDraft imported;
        bool read = false;
        try {
            imported = exchange::read(path, SCSpeciesCat);
            read = true;
        } catch (const std::exception &e) {
            if (valid) throw std::runtime_error(scope + " rejected valid case: " + e.what());
        }
        expect(read == valid, "unexpected file accepted");
        expect(exchange::readBytes(path) == text, "input unchanged");
        if (valid) {
            ++accepted;
            exchange::write(dest, imported.profile, imported.mesh, true);
            const auto result = exchange::parse(exchange::readBytes(dest));
            expect(result == input, "lossless numeric and nested field round trip");
        } else {
            ++rejected;
            expect(exchange::readBytes(dest) == unchanged, "failed import preserves previous output");
        }
    };
    for (const auto *n : {L"Eclipse", L"Valentine", L"Stardust"})
        test(exchange::parse(exchange::readBytes(workshop(root, n).wstring())), true);
    const auto originalPet = exchange::read(original.wstring(), SCSpeciesCat);
    const auto &base = originalPet.profile;
    const auto &f = base.finish;
    const auto &style = f.creator.get();
    expect(!style.empty() && style.valid() && style.matches(originalPet.pet->model), "sample topology");
    expect(exchange::decodeCreator(exchange::encodeCreator(style)) == f.creator, "registry codec");

    Json ordinary = v2;
    ordinary["version"] = 1;
    ordinary["finish"].erase("creator");
    ordinary["finish"]["fabric"] = 0x123456;
    test(ordinary, true);
    Json rich = v2;
    rich["name"] = "Orbit 🐾";
    rich["movement"] = "fox";
    rich["motion"] = {{"speed", 1.25}, {"sensitivity", 1.25}, {"delay", 14}, {"napAfter", 60}};
    rich["accent"] = 0x579abe;
    rich["greeting"] = "Hop";
    rich["finish"]["regions"] = {{"head", 0}, {"belly", 0x113452}};
    rich["finish"]["proportions"] = {{"head", 59}, {"ears", -25}};
    rich["finish"]["groom"] = {{"fluff", 67}, {"pattern", 2}, {"head", 3}};
    rich["finish"]["creator"]["dabs"][0]["u"] = .123456789123;
    rich["finish"]["creator"]["dabs"][0]["angle"] = -BrushMark::pi;
    test(rich, true);
    const auto example = exchange::parse(exchange::readBytes((root / L"Mittens.shadowpet").wstring()));
    if (example.contains("animations")) {
        auto withClips = rich;
        withClips["animations"] = example.at("animations");
        test(withClips, true);
    }
    auto only = v2;
    only["finish"]["creator"].erase("dabs");
    only["finish"]["creator"].erase("topology");
    test(only, true);
    auto faceOnly = only;
    faceOnly["finish"]["creator"].erase("parts");
    test(faceOnly, true);
    only["finish"]["creator"].erase("face");
    test(only, true);
    auto invalid = [&](const char *why, auto change) {
        auto input = v2;
        scope = why;
        auto &creator = input["finish"]["creator"];
        change(input, creator);
        test(input, false);
    };
    invalid("v1 with creator", [](auto &p, auto &) { p["version"] = 1; });
    invalid("v2 without creator", [](auto &p, auto &) { p["finish"].erase("creator"); });
    invalid("v2 empty creator", [](auto &, auto &c) { c = Json::object(); });
    invalid("v2 null creator", [](auto &, auto &c) { c = nullptr; });
    invalid("v2 with fit", [](auto &p, auto &) { p["fit"] = Json::object(); });
    invalid("v2 with mesh", [](auto &p, auto &) { p["mesh"] = Json::object(); });
    invalid("template changed", [](auto &p, auto &) { p["template"] = "Biscuit"; });
    invalid("absent template", [](auto &p, auto &) { p["template"] = "No such cat"; });
    invalid("absent topology", [](auto &, auto &c) { c.erase("topology"); });
    invalid("wrong topology", [](auto &, auto &c) { c["topology"] = "aaaaaaaaaaaaaaaa"; });
    invalid("bad topology", [](auto &, auto &c) { c["topology"] = "1387BDD16C59D77C"; });
    invalid("unpaired topology", [](auto &, auto &c) { c["dabs"] = Json::array(); });
    invalid("bad triangle", [](auto &, auto &c) { c["dabs"][0]["triangle"] = 21000000; });
    invalid("protected eye", [&](auto &, auto &c) {
        const auto m = sc_model_mesh(originalPet.pet->model);
        int iris = -1;
        if (iris < 0) {
            for (int i = 3; i < m.partCount; ++i)
                if (m.parts[i].count && m.vertices[m.indices[m.parts[i].first]].bones[0] == 8)
                    iris = m.parts[i].first / 3;
        }
        expect(iris >= 0, "iris in base model");
        c["dabs"][0]["triangle"] = iris;
    });
    invalid("too many marks", [](auto &, auto &c) { const auto dab = c["dabs"][0]; c["dabs"] = Json(4097, dab); });
    invalid("too many parts", [](auto &, auto &c) { const auto part = c["parts"][1]; c["parts"] = Json(25, part); });
    invalid("duplicate base", [](auto &, auto &c) { const auto part = c["parts"][0]; c["parts"].push_back(part); });
    for (const auto *key : FacePlan::keys) {
        invalid(key, [&](auto &, auto &c) { c["face"].erase(key); });
        for (const double bad : {-101., 101., .5})
            invalid(key, [&](auto &, auto &c) { c["face"][key] = bad; });
    }
    const auto fields = [&](const char *part, const std::map<std::string, Json> &bounds) {
        for (const auto &[field, bad] : bounds) {
            invalid(field.c_str(), [&](auto &, auto &c) { c[part][0].erase(field); });
            for (const auto &v : bad)
                invalid(field.c_str(), [&](auto &, auto &c) { c[part][0][field] = v; });
        }
    };
    invalid("outside triangle", [](auto &, auto &c) { c["dabs"][0]["u"] = .50; c["dabs"][0]["v"] = .51; });
    fields("dabs", {{"triangle", {-1, .4}}, {"u", {-.001, 1.001}}, {"v", {-.001, 1.001}},
        {"radius", {.0079, .45001}}, {"opacity", {-.01, 1.01}}, {"softness", {-.01, 1.01}},
        {"angle", {-3.142, 3.142}}, {"layer", {-1, .4, 4}}, {"color", {-1, 0x1000000, false}},
        {"shape", {-1, .4, 4}}, {"mirror", {0, 1, "true"}}, {"erase", {0, 1, "false"}}});
    fields("parts", {{"mount", {0, 5, 1.2}}, {"shape", {-1, 8, .3}}, {"size", {49, 161, 73.1}},
        {"color", {-1, 0x1000000, "ffffff"}}, {"x", {-101, 101, .2}}, {"y", {-101, 101, .3}},
        {"depth", {-101, 101, .2}}, {"tilt", {-181, 181, 91.1}}});
    scope = "limit and preferences";
    CreatorDesign full = style;
    full.dabs.resize(CreatorDesign::markLimit, style.dabs.front());
    full.parts.resize(SCWearLimit, style.parts.back());
    for (int i = 0; i < int(full.dabs.size()); ++i) {
        auto &mark = full.dabs[i];
        mark.radius = i % 2 ? .008 : .45;
        mark.softness = .123456123456;
        mark.layer = i % 4;
        mark.angle = i % 2 ? -BrushMark::pi : BrushMark::pi;
    }
    expect(full.valid() && exchange::decodeCreator(exchange::encodeCreator(full)).get() == full, "4096 marks, 24 parts");
    Profile atLimit = base;
    atLimit.finish.creator = CreatorRef(full);
    exchange::write(dest, atLimit, {}, true);
    expect(exchange::read(dest, SCSpeciesCat).profile == atLimit, "maximum size recipe");
    const auto old = exchange::readBytes(dest);
    bool refused = false;
    try { exchange::write(dest, base, {}, false); }
    catch (const std::exception &) { refused = true; }
    expect(refused && exchange::readBytes(dest) == old, "existing file preserved when overwrite is not allowed");

    CreatorBook book(f);
    for (int i = 0; i < 100; ++i) {
        auto value = book.design();
        value.face[0] = i;
        book.change(std::move(value));
    }
    for (int i = 0; i < 100; ++i) book.undo();
    expect(book.design().face[0] == 35 && !book.canUndo(), "bounded history");
    for (int i = 0; i < 100; ++i) book.undo(true);
    expect(book.design().face[0] == 99 && !book.canRedo(), "full redo");
    for (const auto &set : costumes) {
        auto clothed = f;
        clothed.wearMeme(&set);
        const auto slots = clothed.wearing();
        const auto action = clothed.setAction();
        expect(action == set.kind, "start with whole set");
        for (int m = 1; m <= 4; ++m) {
            CreatorBook wearer(clothed);
            const bool clash = clothed.coversMount(m);
            const auto shape = CreatorBook::newPart(m, SCWearHeart);
            const auto result = wearer.add({shape}, false, false);
            if (clash) {
                expect(result == CreatorBook::Fit::Conflict && wearer.finish() == clothed, "conflict waits for approval");
                expect(wearer.add({shape}, false, true) == CreatorBook::Fit::Ready, "approved replacement");
                expect(wearer.finish().setAction() != action, "accessory cannot complete a Set");
                expect(wearer.finish().wearing()[SCSetClothes] == slots[SCSetClothes], "retain compatible pieces");
            } else expect(result == CreatorBook::Fit::Ready && wearer.finish().setAction() == action, "no slot conflict");
            wearer.undo();
            expect(wearer.finish() == clothed, "one undo restores original full set");
        }
    }
    {
        LocalRegistry local;
        Prefs prefs = Prefs::load();
        auto a = base, b = atLimit;
        a.made = 230;
        b.made = 231;
        b.nickname = L"Second";
        const auto first = Prefs::newId(), second = Prefs::newId();
        prefs.keep(first, a);
        prefs.keep(second, b);
        prefs.choose(first);
        expect(prefs.lookbook.capture(prefs, L"One"), "capture look");
        prefs.choose(second);
        expect(prefs.lookbook.capture(prefs, L"Two"), "capture other look");
        prefs.save();
        const auto read = Prefs::load();
        expect(read.profile(first) == a && read.profile(second) == b, "independent designs sharing a template");
        expect(read.lookbook.shelves == prefs.lookbook.shelves, "appearance keys and lookbook persist");
        expect(read.lookbook.forPet(first).front().dressed(b).finish == a.finish, "reapply saved visual edits");
    }
    // Local profiles keep the source dabs when their body has changed.
    auto changed = style;
    changed.topology ^= 1;
    auto hidden = f;
    hidden.creator = CreatorRef(changed);
    changed.dabs.clear();
    auto unpainted = f;
    unpainted.creator = CreatorRef(changed);
    const auto canvas = s.canvas({224, 224});
    auto draw = [&](const Finish &finish) {
        auto pet = dressed(originalPet.pet, finish);
        SCPortrait pose{};
        sc_model_portrait(pet->motion(), SCIdle, .085, 0, 150, &pose);
        s.clear(*canvas);
        expect(s.draw(*pet, pose, *canvas, 112, 166), "hidden layer render");
        return pixels(s, *canvas);
    };
    const auto plain = draw(unpainted);
    expect(ThumbnailDifference(plain, draw(hidden), 224).matches() && !hidden.creator->dabs.empty(),
           "hide paint only, retain face and wearable");
    expect(ThumbnailDifference(plain, draw(f), 224).distinct > 40, "matching topology displays paint");
    std::printf("PASS %d exact file exchanges, %d malformed cases rejected, 4096 marks, 24 parts, two profiles, 54 outfit conflicts and model change\n", accepted, rejected);
}
