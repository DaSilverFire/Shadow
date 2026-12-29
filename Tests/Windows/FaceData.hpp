#pragma once
// Verify both file and profile paths with the same designs used by the editor.
void faceData(const fs::path &root, const fs::path &out) {
    int accepted = 0, rejected = 0;
    const auto path = (out / L"Read.shadowpet").wstring();
    const auto dest = (out / L"Return.shadowpet").wstring();
    const auto trial = [&](const Json &j, bool good) {
        const auto bytes = j.dump();
        exchange::saveBytes(path, bytes.data(), bytes.size(), true);
        PetDraft read;
        bool ok = false;
        try {
            read = exchange::read(path, SCSpeciesCat);
            ok = true;
        } catch (const std::exception &e) {
            if (good) throw std::runtime_error(scope + " denied valid pet " + e.what());
        }
        expect(ok == good && exchange::readBytes(path) == bytes, "import and preserve original file");
        if (ok) {
            exchange::write(dest, read.profile, {}, true);
            expect(exchange::parse(exchange::readBytes(dest)) == j, "every nested key, number and frame");
            ++accepted;
        } else ++rejected;
    };
    const auto input = [&](const wchar_t *name) {
        return exchange::parse(exchange::readBytes((root / L"Faces" / (wstring(name) + L".shadowpet")).wstring()));
    };
    for (const auto *name : {L"Solstice", L"Sorbet", L"Truffle"}) {
        scope = narrow(name);
        trial(input(name), true);
    }
    auto design = input(L"Truffle");
    auto &creator = design["finish"]["creator"];
    creator = Json::object();
    auto &art = creator["expressions"];
    const Json stroke = {{"width", .051234567891234}, {"opacity", .8234567890123}, {"color", 0xffffff},
                         {"erase", false}, {"points", Json::array({{{"x", .281123456789123}, {"y", .5}}})}};
    const Json frame = {{"track", -1}, {"ticks", 10}, {"strokes", Json::array({stroke})}};
    const Json blank = {{"track", -1}, {"ticks", 1}, {"strokes", Json::array()}};
    const Json sample = {{"eyes", -1}, {"eyeFrames", Json::array({frame})}, {"mouth", 0},
                         {"nose", 3}, {"iris", 0}, {"otherIris", 0xffffff}, {"mouthTint", 15}};
    art = sample;
    scope = "minimum drawing";
    trial(design, true);
    for (int ver : {0, 1, 2, 4}) {
        auto j = design;
        j["version"] = ver;
        trial(j, false);
    }
    auto noFrames = input(L"Truffle");
    noFrames["finish"]["creator"].erase("expressions");
    trial(noFrames, false);
    noFrames["version"] = 2;
    trial(noFrames, true);
    noFrames["version"] = 1;
    // A v1 pet with only default equipment omits finish altogether.
    noFrames.erase("finish");
    trial(noFrames, true);
    for (const char *key : {"fit", "mesh"}) {
        auto j = design;
        j[key] = Json::object();
        trial(j, false);
    }
    const auto test = [&](const char *label, Json x, bool good = false) {
        scope = label;
        art = std::move(x);
        trial(design, good);
    };
    test("empty", Json::object());
    test("null", nullptr);
    test("unknown only", {{"placeholder", true}});
    test("tints", {{"noseTint", 0}, {"mouthTint", 0x123456}}, true);
    for (int i = 0; i < 3; ++i) {
        const auto k = FaceArt::styles[i], f = FaceArt::timelines[i];
        test("drawn without frames", {{k, -1}});
        test("empty array", {{k, 2}, {f, Json::array()}});
        test("no neutral", {{k, 0}, {f, Json::array({{{"track", -2}, {"ticks", 1}, {"strokes", Json::array()}}})}});
        test("dormant frames", {{k, 2}, {f, Json::array({blank, frame})}}, true);
        test("blank", {{k, -1}, {f, Json::array({blank})}}, true);
        test("48 frames", {{k, -1}, {f, Json(48, blank)}}, true);
        test("49 frames", {{k, -1}, {f, Json(49, blank)}});
        for (double n : {-2., 4., 1.5}) test(k, {{k, n}});
    }
    for (const auto *key : FaceArt::colors)
        for (const Json &bad : Json::array({-1, 16777216, .1, true, "color"})) test(key, {{key, bad}});
    const auto checkField = [&](const char *key, int depth, Json invalid) {
        invalid.push_back(nullptr); // missing key
        for (const auto &bad : invalid) {
            auto d = sample;
            auto &f = d["eyeFrames"][0], &line = f["strokes"][0];
            auto &object = depth == 0 ? f : (depth == 1 ? line : line["points"][0]);
            if (bad.is_null()) object.erase(key);
            else object[key] = bad;
            test(key, d);
        }
    };
    checkField("track", 0, {-6, 59, .1, true});
    checkField("ticks", 0, {0, 101, 1.25, false});
    checkField("strokes", 0, {12, "line"});
    checkField("width", 1, {.00499, .5001, false});
    checkField("opacity", 1, {-.001, 1.0001, false});
    checkField("erase", 1, {"false", 1, 0});
    checkField("color", 1, {-1, 16777216, .2, true});
    checkField("points", 1, {Json::array(), 0});
    for (auto key : {"x", "y"}) checkField(key, 2, {-.01, 1.01, "1"});
    auto lineCount = sample;
    lineCount["eyeFrames"][0]["strokes"] = Json(256, stroke);
    test("256 strokes", lineCount, true);
    lineCount["eyeFrames"][0]["strokes"].push_back(stroke);
    test("257 strokes", lineCount);
    auto full = sample;
    auto &timeline = full["eyeFrames"];
    for (int track = -5; track <= 58; ++track) {
        auto key = frame;
        key["track"] = track;
        key["ticks"] = 100;
        auto &l = key["strokes"][0];
        l["width"] = track & 1 ? .005 : .5;
        l["opacity"] = track & 1 ? 1. : 0.;
        l["erase"] = (track & 1) != 0;
        l["points"] = Json::array({{{"x", 0.}, {"y", 1.}}, {{"x", 1.}, {"y", 0.}}});
        timeline.push_back(key);
        if (timeline.size() == 48 || track == 58) {
            test("explicit clips and signed actions", full, true);
            timeline = sample.at("eyeFrames");
        }
    }
    // Split 240,000 points over all three channels to catch per-track
    // accounting mistakes. Use the real storage code under a private key.
    scope = "maximum drawing";
    art = sample;
    auto &line = art["eyeFrames"][0]["strokes"][0];
    const Json point = line["points"][0];
    line["points"] = Json(8193, point);
    trial(design, false);
    line["points"].erase(8192);
    trial(design, true);
    const auto big = art["eyeFrames"][0];
    for (auto f : FaceArt::timelines) art[f] = Json(10, big);
    auto &points = art["mouthFrames"][9]["strokes"][0]["points"];
    points = Json(FaceArt::totalLimit - 29 * 8192 + 1, point);
    trial(design, false);
    points.erase(points.size() - 1);
    trial(design, true);
    auto profile = exchange::read(dest, SCSpeciesCat).profile;
    expect(profile.finish.creator->expressions.points() == FaceArt::totalLimit, "full aggregate point count");
    const auto size = fs::file_size(dest);
    expect(size > (2u << 20) && size < (24u << 20), "compact, multi-block file");
    {
        LocalRegistry local;
        Prefs p = Prefs::load();
        const auto key = Prefs::newId();
        profile.made = 521;
        p.keep(key, profile);
        p.choose(key);
        p.save();
        const auto loaded = Prefs::load();
        expect(loaded.profile(key) == profile, "all drawing blocks persist");
        const auto small = exchange::read((root / L"Faces/Truffle.shadowpet").wstring(), SCSpeciesCat);
        auto replacement = small.profile;
        replacement.made = 521;
        p.keep(key, replacement);
        p.save();
        expect(Prefs::load().profile(key) == replacement, "shorter timeline drops old blocks");
        replacement.finish.creator = {};
        p.keep(key, replacement);
        p.save();
        expect(Prefs::load().profile(key) == replacement, "no stale version 3 after reset");
    }
    std::printf("PASS %d exact v1/v2/v3 exchanges, %d invalid cases rejected, 240000 points in %llu bytes and multi-block profile replacement\n",
                accepted, rejected, static_cast<unsigned long long>(size));
}
