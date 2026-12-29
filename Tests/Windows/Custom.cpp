// Custom Studio checks. Private files and textures only. No dialogs,
// cursor replacement, live profile, desktop connection or clipboard.
#include "Pages.hpp"
#include "PetFiles.hpp"
#include "PetJson.hpp"
#include "StudioPresets.hpp"
#include "Encode.hpp"
#include "RenderComparison.hpp"
#include "Desktop.hpp"
#include <filesystem>
#include <set>
#include <stdexcept>

using namespace win;
namespace {
namespace fs = std::filesystem;
using exchange::Json;
using Bytes = vector<uint8_t>;
int checks = 0;
std::string scope;
void expect(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(scope + " " + message);
}
const wchar_t *samples[]{L"Tea Cake", L"Sea Glass", L"Night Sky", L"Honey Bun"};
fs::path recipe(const fs::path &creator, const wchar_t *name) {
    return creator / L"CustomStudio" / (wstring(name) + L".shadowpet");
}
Json json(const fs::path &file) {
    return exchange::parse(exchange::readBytes(file.wstring()));
}
void files(const fs::path &creator, const fs::path &out) {
    scope = "files";
    for (const auto *name : {L"Sprout", L"Campfire", L"Orbit"}) {
        const auto src = creator / L"WildStudio" / (wstring(name) + L".shadowpet");
        const auto original = json(src);
        const auto pet = exchange::read(src.wstring(), SCSpeciesCat);
        const auto &f = pet.profile.finish;
        expect(pet.pet && !pet.mesh && f.groom.fluff > 0 &&
                   f.groom.pigment.has_value() && f.groom.pattern && f.groom.head && f.groom.tail,
               "starter grooming fields");
        const auto to = out / src.filename();
        exchange::write(to.wstring(), pet.profile, {});
        expect(original == json(to) && json(src) == original, "preserve every grooming field");
        expect(pet.profile == exchange::read(to.wstring(), SCSpeciesDog).profile, "reopen groomed pet");
        std::printf("PASS %s unchanged in Windows v1 export\n", narrow(name).c_str());
    }
    for (const auto *name : samples) {
        const auto src = recipe(creator, name);
        auto before = json(src);
        auto p = exchange::read(src.wstring(), SCSpeciesCat);
        expect(p.pet && !p.mesh && !p.profile.finish.regions.empty() &&
                   !p.profile.finish.proportions.empty(),
               "open example");
        const auto to = out / src.filename();
        exchange::write(to.wstring(), p.profile, {});
        expect(before == json(to) && json(src) == before, "preserve each example field");
        const auto opened = exchange::read(to.wstring(), SCSpeciesDog);
        expect(p.profile == opened.profile, "profile reopening");
        std::printf("PASS %s unchanged in Windows v1 export\n", narrow(name).c_str());
    }
    auto data = json(recipe(creator, samples[0]));
    auto finish = data.at("finish");
    finish.erase("regions");
    finish.erase("proportions");
    data["finish"] = finish;
    const auto test = out / L"Edit.shadowpet", result = out / L"Result.shadowpet";
    int accepted = 0, rejected = 0;
    const auto probe = [&](const Json &source, bool allowed) {
        const auto bytes = source.dump();
        exchange::saveBytes(test.wstring(), bytes.data(), bytes.size(), true);
        PetDraft draft;
        try {
            draft = exchange::read(test.wstring(), SCSpeciesCat);
        } catch (const std::exception &error) {
            if (scope == "unsupported preview")
                expect(std::string_view(error.what()).find("does not support this preview design") != std::string_view::npos,
                       "explain why this preview file cannot be imported");
            expect(!allowed, "rejected valid custom option");
            ++rejected;
            return Json();
        }
        expect(allowed, "accepted invalid custom option");
        ++accepted;
        exchange::write(result.wstring(), draft.profile, draft.mesh, true);
        return json(result);
    };
    expect(probe(data, true) == data, "preexisting v1 recipe unchanged");
    auto empty = data;
    empty["finish"]["regions"] = Json::object();
    empty["finish"]["proportions"] = {{"chest", 0}, {"head", 0}};
    empty["finish"]["groom"] = {{"head", 0}, {"tail", 0}, {"pattern", 0}, {"fluff", 0}};
    expect(probe(empty, true) == data, "empty and neutral groups omitted");
    for (auto field : {"regions", "proportions", "groom"})
        for (const auto &bad : {Json(1), Json(true), Json::array(), Json("paint")}) {
            auto j = data;
            j["finish"][field] = bad;
            probe(j, false);
        }
    auto all = data;
    for (const auto &[key, max] : std::map<std::string, int>{
             {"head", 4}, {"tail", 4}, {"pattern", 6}, {"fluff", 100}, {"pigment", 0xffffff}}) {
        scope = std::string("groom ") + key;
        const bool dye = key == "pigment";
        all["finish"]["groom"][key] = dye ? 0 : max;
        for (int value = dye ? 0 : 1; value <= max; value += dye ? 0xffffff : 1) {
            auto j = data;
            j["finish"]["groom"][key] = value;
            expect(probe(j, true) == j, "sparse grooming");
        }
        for (const auto &bad : {Json(-1), Json(max + 1), Json(1.2), Json(true), Json("1"), Json::array()}) {
            auto j = data;
            j["finish"]["groom"][key] = bad;
            probe(j, false);
        }
    }
    // Preview-only files must never turn into a different saved pet.
    scope = "unsupported preview";
    for (const auto *key : {"mascot", "anthro"}) {
        auto j = data;
        j["finish"][key] = nullptr;
        expect(probe(j, true) == data, "null preview key is absent");
        for (const auto &unsupported : {Json(1), Json(0), Json(false), Json(""), Json::array(),
                                         Json{{"species", 0}}}) {
            j["finish"][key] = unsupported;
            const auto before = json(result);
            probe(j, false);
            expect(json(result) == before && json(test) == j, "failed import preserves both files");
        }
    }
    for (const auto *key : FurColors::keys) {
        scope = std::string("region ") + key;
        all["finish"]["regions"][key] = 0x5119c0;
        for (int rgb : {0, 1, 0x551bcd, 0xffffff}) {
            auto j = data;
            j["finish"]["regions"][key] = rgb;
            expect(probe(j, true) == j, "sparse dye including zero");
        }
        for (auto v :
             {Json(-1), Json(0x1000000), Json(1.01), Json(true), Json("F371A9"), Json::array()}) {
            auto j = data;
            j["finish"]["regions"][key] = v;
            probe(j, false);
        }
    }
    for (const auto *key : BodyShape::keys) {
        scope = std::string("shape ") + key;
        all["finish"]["proportions"][key] = -57;
        for (int v : {-100, -99, -1, 1, 99, 100}) {
            auto j = data;
            j["finish"]["proportions"][key] = v;
            expect(probe(j, true) == j, "signed shape round trip");
        }
        for (auto v :
             {Json(-101), Json(101), Json(-1.5), Json(true), Json("90"), Json(nullptr), Json::array()}) {
            auto j = data;
            j["finish"]["proportions"][key] = v;
            probe(j, false);
        }
    }
    scope = "combined";
    expect(probe(all, true) == all, "every region and adjustment together");
    const auto model = exchange::read((creator / L"Acorn.glb").wstring(), SCSpeciesCat);
    const auto asset = out / L"Model.shadowpet";
    expect(bool(model.mesh), "imported geometry");
    exchange::write(asset.wstring(), model.profile, model.mesh);
    for (auto field : {"regions", "proportions", "groom"}) {
        auto j = json(asset);
        j["finish"] = {
            {"wear", 0}, {"pattern", int(Pattern::edge)}, {"charm", 0}, {"fabric", Finish::red}};
        j["finish"][field] = all.at("finish").at(field);
        probe(j, false);
    }
    auto custom = exchange::read(recipe(creator, samples[0]).wstring(), SCSpeciesCat).profile;
    custom.finish.groom = {3, 2, 5, 92, 0};
    const auto original = custom.finish;
    for (const int kind : {SCFlourishGnarp, SCFlourishGeeble}) {
        auto f = original;
        f.wearMeme(costume(kind));
        const auto family = kind == SCFlourishGnarp ? SCSpeciesCat : SCSpeciesDog;
        const auto base = family == SCSpeciesCat ? L"Shadow" : L"Biscuit";
        expect(!f.appearance(family).bodyFit(base).recolor(), "alien set suppresses pigments");
        expect(f.regions == original.regions && f.groom == original.groom &&
                   f.appearance(family).bodyFit(base).groom.pattern == 0,
               "saved colors survive temporary override");
        f.ownMemeCoat = true;
        expect(f.appearance(family).bodyFit(base).recolor(), "own coat restores pigments");
    }
    Prefs prefs;
    prefs.keep(L"Shadow", custom);
    expect(prefs.lookbook.capture(prefs, L"First"), "capture custom look");
    const auto snapshot = prefs.lookbook.forPet(L"Shadow").front();
    for (const auto &outfit : studioOutfits) {
        const auto next = outfit.look(prefs).dressed(custom);
        expect(next.finish.regions == original.regions &&
                   next.finish.proportions == original.proportions &&
                   next.finish.groom == original.groom,
               "outfit preserves custom body and dyes");
    }
    auto plain = custom;
    plain.finish = {};
    plain.nickname = L"New name";
    plain.motion = playful;
    const auto again = snapshot.dressed(plain);
    expect(again.finish == original && again.nickname == plain.nickname && again.motion == plain.motion,
           "saved look restores visuals and preserves identity");
    std::printf("PASS %d valid file edits, %d rejected edits, 15 regions, 9 adjustments, sparse v1, "
                "imports, 12 presets and Lookbook\n",
                accepted, rejected);
}
Bytes pixels(Studio &studio, Studio::Canvas &c) {
    Bytes data(size_t(c.size.wide) * c.size.high * 4);
    expect(studio.read(c, c.size, data.data(), c.size.wide * 4), "read pixels");
    return data;
}
void shot(Studio &studio, Studio::Canvas &page, const fs::path &out, const wstring &name) {
    const auto file = out / (name + L".png");
    expect(!fs::exists(file), "fresh screenshot path");
    const auto data = pixels(studio, page);
    expect(encode(file.wstring(), data.data(), page.size.wide, page.size.high), "save private frame");
}

#include "CustomControls.hpp"
#include "CustomRender.hpp"
#include "GameRhythmChecks.hpp"
#include "RhythmControls.hpp"
} // namespace

int wmain(int argc, wchar_t **argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        if (argc != 4)
            throw std::runtime_error(
                "use --files, --ui, --wild, --rhythm, --rhythm-ui, --render or --render-warp with Creator and a new output directory");
        const wstring mode = argv[1];
        const fs::path creator(argv[2]), out(argv[3]);
        expect(fs::is_directory(creator) && fs::create_directories(out), "fresh test folder");
        if (mode == L"--files")
            files(creator, out);
        else if (mode == L"--rhythm")
            gameRhythm();
        else if (mode == L"--ui" || mode == L"--rhythm-ui" || mode == L"--wild" || mode == L"--render" || mode == L"--render-warp") {
            const bool warp = mode == L"--render-warp";
            const auto studio = Studio::open(warp);
            expect(bool(studio), "open Direct3D");
            if (mode == L"--ui")
                controls(*studio, creator, out);
            else if (mode == L"--rhythm-ui")
                rhythmControls(*studio, out);
            else if (mode == L"--wild")
                wildRenders(*studio, creator, out);
            else
                renders(*studio, creator, out, warp);
        } else
            throw std::runtime_error("unknown check");
        std::printf("PASS %d Custom Studio assertions\n", checks);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL %s\n", error.what());
        return 1;
    }
    return 0;
}
