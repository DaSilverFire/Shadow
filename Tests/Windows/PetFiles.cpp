// Local-only creator checks. All files stay under a new test directory.
// Nothing is selected on the desktop and the user profile is never loaded.
#include "Encode.hpp"
#include "RenderComparison.hpp"
#include "PetFiles.hpp"
#include "PetFraming.hpp"
#include "Voice.hpp"
#include "Pages.hpp"
#include <filesystem>

using namespace win;
namespace {
namespace fs = std::filesystem;
int checks = 0;
void test(bool ok, const char *condition) {
    if (!ok)
        throw std::runtime_error(condition);
    ++checks;
}
template <class F> void rejects(F f, const char *condition) {
    bool caught = false;
    try { f(); } catch (const std::exception &) { caught = true; }
    test(caught, condition);
}
constexpr int side = 192;
vector<uint8_t> pose(Studio &studio, const Cat &pet, int clip, double angle, double phase) {
    auto target = studio.canvas({side, side});
    test(bool(target), "canvas allocation");
    SCPortrait p{};
    sc_model_portrait(pet.motion(), clip, phase, angle, 118, &p);
    studio.clear(*target);
    test(p.boneCount == 48 && studio.draw(pet, p, *target, 91, 151), "pose failed");
    vector<uint8_t> bytes(side * side * 4);
    test(studio.read(*target, target->size, bytes.data(), side * 4), "readback");
    int solid = 0;
    for (size_t i = 3; i < bytes.size(); i += 4)
        solid += bytes[i] > 144;
    test(solid > 150, "invisible pose");
    return bytes;
}
// Require exact storage and pose data on both drivers. Measure the GPU
// against a repeat of its own input before comparing two independent buffers.
// Use the same MSAA controls as Features and require every byte on WARP.
void roundTrip(Studio &studio, bool warp, const char *stage, const Cat &a, const Cat &b, int clip, double yaw, double t) {
    test(a.imported && b.imported && a.movement() == b.movement(), "imported movement changed");
    const auto &first = *a.imported, &second = *b.imported;
    test(first.fit == second.fit && first.tail == second.tail &&
         exchange::encodeMesh(*first.source) == exchange::encodeMesh(*second.source), "serialized model changed");
    test(first.vertices.size() == second.vertices.size() &&
         !std::memcmp(first.vertices.data(), second.vertices.data(), first.vertices.size() * sizeof(SCVertex)), "fitted vertices changed");
    SCPortrait p{}, q{};
    sc_model_portrait(a.motion(), clip, t, yaw, 118, &p);
    sc_model_portrait(b.motion(), clip, t, yaw, 118, &q);
    test(p.boneCount == 48 && q.boneCount == 48 && !std::memcmp(p.skin, q.skin, sizeof p.skin) &&
         !std::memcmp(p.pools, q.pools, sizeof p.pools), "pose or shadows changed");
    std::printf("%s: serialized mesh, fitted vertices, 48 joints and shadows match exactly\n", stage);
    const auto sample = [&](const Cat &pet, const char *label) {
        CoatDraws draws;
        int peak = 0, total = 0, changed = 0, alpha = 0;
        for (size_t i = 0; i < draws.size(); ++i) {
            draws[i] = pose(studio, pet, clip, yaw, t);
            if (!i)
                continue;
            const ThumbnailDifference d(draws.front(), draws[i], side);
            changed += d.total != 0 || d.alpha != 0;
            peak = std::max(peak, d.peak);
            total = std::max(total, d.total);
            alpha = std::max(alpha, d.alpha);
        }
        std::printf("%s %s: %d/6 repeated frames differ, max alpha %d, peak %d, total %d\n", stage, label, changed, alpha, peak, total);
        test(!warp || !changed, "software rendering varied on identical input");
        auto pixels = steadyCoat(draws, side);
        test(!pixels.empty(), "unstable coverage or widespread changes on identical input");
        return pixels;
    };
    auto before = sample(a, "before");
    auto after = sample(b, "after");
    const ThumbnailDifference d(before, after, side);
    std::printf("%s median: alpha %d, peak %d, total %d, over one %d\n", stage, d.alpha, d.peak, d.total, d.aboveOne);
    test(d.matches(warp), "visible pet changed across round trip");
}
// Share the editor and recipe camera. Only faint contact shadows may reach
// the three-pixel border. Exercise the cached view with glasses on and off.
void margins(Studio &studio, const fs::path &out) {
    const auto dogs = CatFile::kind(SCSpeciesDog);
    test(CatFile::all().size() == 109 && dogs.size() == 21, "complete catalog for dog camera checks");
    constexpr int width = 312;
    constexpr struct Shot { int clip; double phase, yaw; } shots[] = {
        {SCIdle, .08, -.67}, {SCIdle, .10, 1.57}, {SCIdle, .31, 2.67}, {SCWalk, .21, -1.14},
        {SCRun, .52, 1.20}, {SCWalk, .038, 1.178097}};
    constexpr int across = width * int(std::size(shots));
    auto page = studio.canvas({width, width});
    test(bool(page), "camera target");
    vector<uint8_t> pixels(width * width * 4), sheet;
    int count = 0;
    for (int pass = 0; pass < 3; ++pass) {
        // The microphone sits beyond the tip of the muzzle on the longer
        // dogs. In particular, keep Flynn visible on the last walking shot.
        const bool singing = pass == 2;
        const int rows = singing ? int(dogs.size()) : 16;
        sheet.resize(across * width * rows * 4);
        int row = 0;
        const auto inspect = [&](const CatRef &base, const wstring &name, const Finish &f, const Finish &other) {
            test(base && row < rows, "valid dog and camera sheet row");
            const auto pet = dressed(base, f);
            for (int j = 0; j < int(std::size(shots)); ++j) {
                const auto &shot = shots[j];
                Framing frame;
                frame.look(*dressed(base, other), shot.clip, shot.yaw);
                frame.look(*pet, shot.clip, shot.yaw);
                Framing clean;
                clean.look(*pet, shot.clip, shot.yaw);
                test(frame.scale == clean.scale && frame.middle.x == clean.middle.x && frame.middle.y == clean.middle.y,
                     "the camera notices a change of glasses or microphone");
                SCPortrait p{};
                sc_model_portrait(pet->motion(), shot.clip, shot.phase, shot.yaw, width * frame.scale, &p);
                studio.clear(*page);
                test(studio.draw(*pet, p, *page, width * frame.middle.x, width * frame.middle.y, !pet->paleLine) &&
                     studio.read(*page, page->size, pixels.data(), width * 4), "read a full turn");
                const auto alpha = [&](int x, int y) { return pixels[(y * width + x) * 4 + 3]; };
                int painted = 0, edge = 0;
                for (int y = 0; y < width; ++y) {
                    for (int x = 0; x < width; ++x) {
                        if (alpha(x, y) <= 80)
                            continue;
                        ++painted;
                        if (std::min({x, y, width - 1 - x, width - 1 - y}) < 3)
                            ++edge;
                    }
                    std::memcpy(sheet.data() + ((row * width + y) * across + j * width) * 4,
                                pixels.data() + y * width * 4, width * 4);
                }
                if (edge)
                    std::fprintf(stderr, "%s yaw %.2f outfit %d, %d clipped pixels\n", narrow(name).c_str(), shot.yaw, pass, edge);
                test(!edge && painted > 1500, "clear muzzle, ear and accessory edges");
                ++count;
            }
            ++row;
        };
        if (singing) {
            Finish solo, previous;
            solo.wearMeme(costume(SCFlourishSolo));
            previous.wearMeme(costume(SCFlourishBonk));
            for (const auto *file : dogs)
                inspect(file->open(), file->name, solo, previous);
        } else {
            for (const auto &d : PetDesign::all()) {
                if (!d.info.dog)
                    continue;
                Finish f;
                f.selectLook(&d);
                const auto set = freshSets[(d.index - 1) % std::size(freshSets)].outfit();
                if (pass)
                    f = f.in(set);
                auto other = f;
                other.glasses = pass ? Eyewear::none : set.glasses;
                inspect(CatFile::named(d.base)->open(), d.key, f, other);
            }
        }
        test(row == rows, "all original dogs and catalogue coats");
        const auto file = singing ? L"LeadSingers.png" : pass ? L"DogOutfits.png" : L"DogTurns.png";
        test(encode((out / file).wstring(), sheet.data(), across, rows * width), "save profile checks");
    }
    std::printf("PASS %d poses with clear edges across dog designs, glasses and microphones\n", count);
}

void movement(Studio &studio, const fs::path &out) {
    constexpr int call[] = {SCVoiceMeow, SCVoiceBark, SCVoiceYip, SCVoiceSniff, SCVoiceTwitter, SCVoiceChitter, SCVoiceWhistle, SCVoiceDook,
                            SCVoiceChitter, SCVoiceSniff, SCVoiceTwitter, SCVoiceWhistle, SCVoiceHowl, SCVoiceGrunt};
    static_assert(std::size(call) == SCSpeciesCount);
    constexpr auto width = std::size(families) * side;
    vector<uint8_t> sheet(width * width * 4);
    int pairs = 0;
    for (const auto body : families) {
        const auto base = CatFile::named(speciesInfo(body).favorite)->open();
        test(base && base->family == body, "unknown template");
        for (const auto action : families) {
            Profile p;
            p.nickname = L"Amber";
            p.base = base->name;
            p.motion = mellow;
            p.movement = action;
            auto pet = customized(base, p, {});
            test(pet->family == body && pet->movement() == action && pet->model == base->model, "template and movement are independent");
            test(sc_tail_joints(pet->motion()) == sc_tail_joints(base->model), "tail joints preserved");
            test(customized(pet, p, {}) == pet, "movement cache reused");
            test(pet->costumesAllowed() == (body == action), "costume restrictions");
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(154), sc_destroy);
            sc_use_model(engine.get(), pet->motion());
            SCInput in{};
            in.now = .25;
            in.pointer = {110, 200};
            in.scale = 1;
            in.screen = {0, 0, 942, 629};
            for (int k = 0; k < 45; ++k) {
                in.now += 1. / 60;
                sc_step(engine.get(), sc_defaults(), in);
            }
            sc_request(engine.get(), SCMeow);
            in.now += 1. / 60;
            test(sc_step(engine.get(), sc_defaults(), in).cue == call[action], "selected movement makes its own call");
            const auto pixels = pose(studio, *pet, SCWalk, -.84, .23);
            for (int y = 0; y < side; ++y)
                std::memcpy(sheet.data() + ((int(body) * side + y) * width + int(action) * side) * 4,
                            pixels.data() + y * side * 4, side * 4);
            const auto path = (out / (L"Combo-" + std::to_wstring(pairs) + L".shadowpet")).wstring();
            exchange::write(path, p, {});
            const auto read = exchange::read(path, SCSpeciesDog);
            test(read.profile == p.clean({}) && read.pet->movement() == action, "recipe movement round trip");
            ++pairs;
        }
    }
    test(pairs == 196 && encode((out / "Movement.png").wstring(), sheet.data(), width, width), "save all 196 combinations");
    std::puts("All 196 movement combinations, body and tail, voice and recipe checks passed");
}
#include "SetFiles.hpp"

void wardrobe(const fs::path &out) {
    int i = 0;
    for (const auto &look : costumes) {
        Profile p;
        p.nickname = L"Maple \u2605";
        p.base = speciesInfo(look.family).favorite;
        auto &f = p.finish;
        f.wearMeme(&look);
        f.ownMemeCoat = true;
        f.regularReaction = true;
        f.wear = Wear::bandana;
        f.pattern = Pattern::chevron;
        f.charm = Charm::heart;
        f.coat = 0xe98644; f.eyes = 0x44cc99; f.otherEye = 0x9966aa; f.beans = 0xff8899;
        f.hat = Hat::wizard; f.hatDye = 0x882255;
        f.glasses = Eyewear::love; f.glassDye = 0x776655;
        f.clothes = Clothes::knit; f.clothDye = 0x22bb99;
        f.back = Back::angel; f.backDye = 0x998811;
        f.ears = Finish::Tilted; f.face = Finish::Round; f.marks = Finish::Blaze; f.markDye = 0x66eeff;
        f.tail = Finish::Plume; f.glint = Finish::Heart; f.tip = Finish::Rings; f.tipColor = 0x22bbcc; f.glintColor = 0xccbb22;
        p.favorite = Greeting::Catch;
        p.motion = playful;
        p.page = 0x123456;
        const auto path = (out / (L"Style-" + std::to_wstring(i++) + L".shadowpet")).wstring();
        exchange::write(path, p, {});
        test(exchange::read(path, SCSpeciesCat).profile == p, "wardrobe or greeting lost on export");
    }
    std::puts("All 54 costume recipes, clothing, colors, saved motion and greetings passed");
    int designs = 0;
    for (const auto &design : PetDesign::all()) {
        Profile p;
        p.nickname = design.title;
        p.base = design.base;
        p.finish.selectLook(&design);
        p.finish.tail = Finish::Plume;
        p.finish.marks = Finish::Socks;
        p.finish.ears = Finish::Tilted;
        p.finish.coat = 0x87c4de;
        p.finish.eyes = 0xc37020;
        const int index = designs++ % 6;
        for (int mode = 0; mode < 3; ++mode) {
            const Finish clothing = mode == 2 ? Finish::christmas(ChristmasLook(index)) : freshSets[index].outfit();
            auto &f = p.finish;
            f = f.in(clothing);
            if (mode == 1) {
                f.hatDye = 0xa93fe1; f.clothDye = 0x30cc90;
                f.glassDye = 0x031bc3; f.backDye = 0xe32090;
                p.movement = SCSpeciesRabbit;
            }
            const auto path = (out / (L"Coat-" + std::to_wstring(design.index) + L"-" + std::to_wstring(mode) + L".shadowpet")).wstring();
            exchange::write(path, p, {});
            const auto imported = exchange::read(path, SCSpeciesCat).profile;
            test(imported == p && imported.finish.design(imported.base) == &design,
                 "portable design key, gear and personal colours");
        }
    }
    test(designs == 32, "all new and classic designs available");
    std::puts("32 coat keys, all 24 new pieces, custom dyes and original Christmas sets round-tripped");
}
void editor(Studio &studio, const fs::path &source, const fs::path &out, Size size = {862, 541},
            double scale = 1, bool dark = false) {
    Prefs prefs;
    const auto library = out / "Editor";
    prefs.modelDirectory = library.wstring();
    auto page = studio.canvas(size);
    test(bool(page), "import editor canvas");
    vector<uint8_t> pixels(size_t(size.wide) * size.high * 4);
    int writes = 0, exports = 0, auditions = 0;
    wstring issue;
    House house;
    house.changed = [&] { ++writes; };
    house.petFile = [&](bool save) { if (save) ++exports; };
    house.issue = [&](const auto &s) { issue = s; };
    house.audition = [&](const auto &names) {
        test(names.size() == SCClipCount, "all animation samples available");
        ++auditions;
        return int(SCSleep);
    };
    Pages view(studio, prefs, house);
    double t = 100;
    auto draw = [&] {
        view.draw(*page, scale, t += 1. / 60, Where::Window, dark);
        test(view.isFine() && studio.read(*page, page->size, pixels.data(), size.wide * 4),
             "import editor frame");
        if (!issue.empty())
            throw std::runtime_error(narrow(issue));
    };
    const auto control = [&](const char *name, int item = -1) {
        const Id key = item < 0 ? id(name) : Ui::choiceKey(id(name), item);
        for (const auto &c : view.ui.controls)
            if (c.key == key && c.enabled && !c.name.empty())
                return c;
        throw std::runtime_error(std::string("missing import control: ") + name);
    };
    auto click = [&](const char *name, int item = -1) {
        const auto box = control(name, item).box;
        test(box.x >= 0 && box.y >= 0 && box.w > 0 && box.h > 0 &&
                 box.right() * scale <= size.wide + .5 && box.bottom() * scale <= size.high + .5,
             "import editor control inside the window");
        const auto center = box.middle();
        for (auto kind : {Event::Move, Event::Down, Event::Up}) {
            Event e;
            e.kind = kind;
            e.at = center;
            e.button = SCPrimary;
            e.clicks = 1;
            view.ui.anywhere = e.at;
            view.ui.feed(e);
            draw();
        }
        draw();
    };
    auto incoming = [&](const char *name) {
        view.imported(exchange::read((source / name).wstring(), SCSpeciesCat));
        draw();
        test(view.isCustomizing(), "import opens a draft");
    };
    incoming("Fig.shadowpet");
    click("movement menu");
    click("move like", SCSpeciesRaccoon);
    test(view.portable().profile.movement == SCSpeciesRaccoon, "alternate movement chosen without changing the template");
    click("export pet");
    test(exports == 1 && !writes, "export leaves the draft and desktop unchanged");
    click("cancel");
    test(!view.isCustomizing() && !writes && prefs.cat == L"Shadow" && prefs.pets.empty() && !fs::exists(library),
         "cancel leaves the desktop and library alone");
    incoming("Acorn.shadowpet");
    click("fit mode", 0);
    test(view.portable().profile.fit->mode == SCBindAuto, "choose auto fit");
    click("rotate model");
    test(view.portable().profile.fit->turns == 1, "rotate a model");
    click("fit mode", 2);
    test(view.portable().profile.fit->mode == SCBindSolid && !view.portable().profile.fit->turns, "choose solid and reset rotation");
    click("fit mode", 1);
    test(view.portable().profile.fit->mode == SCBindNamed, "return to authored rig");
    click("model pose", 1);
    test(control("model pose", 1).checked, "preview a run");
    click("audition");
    test(auditions == 1 && control("model pose", 3).checked, "preview a nap from the clip list");
    click("movement menu");
    click("move like", SCSpeciesRaccoon);
    test(view.portable().profile.movement == SCSpeciesRaccoon && !writes, "model can audition another family");
    click("done tailoring");
    const auto first = prefs.cat;
    test(!view.isCustomizing() && prefs.profile().fit && prefs.profile().base == L"Jun" && prefs.family() == SCSpeciesRedPanda &&
         prefs.movement() == SCSpeciesRaccoon && prefs.called() == L"Acorn" && !prefs.profile().face.empty(), "save imported profile");
    test(fs::exists(library) && view.portable().mesh && view.portable().mesh->named, "reopen from the private library");
    auto selected = forProfile(CatFile::named(L"Jun")->open(), prefs.profile(), first, prefs.modelDirectory);
    test(selected->imported && selected->movement() == SCSpeciesRaccoon && selected->modelId == first, "desktop loads the saved rig");
    test(selected == forProfile(selected, prefs.profile(), first, prefs.modelDirectory), "no repeated fitting on desktop");
    view.customize();
    draw();
    test(view.portable().profile.movement == SCSpeciesRaccoon, "saved movement survives reopening");
    click("done tailoring");
    test(!view.isCustomizing() && prefs.cat == first && prefs.profile().fit,
         "editing a saved model preserves its ID");
    incoming("Acorn.shadowpet");
    click("done tailoring");
    const auto second = prefs.cat;
    test(first != second && prefs.pets.size() == 2, "importing twice creates independent copies");
    view.customize();
    draw();
    click("remove");
    click("stay");
    test(prefs.pets.size() == 2 && view.isCustomizing(), "cancel removal keeps both designs");
    click("remove");
    click("go");
    test(!prefs.pets.count(second) && prefs.pets.count(first), "confirmed removal affects only the selected copy");
    rejects([&] { exchange::stored(second, prefs.modelDirectory); }, "removed model still present");
    test(bool(exchange::stored(first, prefs.modelDirectory)), "original saved model must survive");
    exchange::forget(first, prefs.modelDirectory);
    std::puts("Editor import, movement preview, cancel, export, fitting, saving twice, reopening and removal passed");
}

void models(Studio &studio, const fs::path &source, const fs::path &out, bool warp) {
    const PetDraft fig = exchange::read((source / "Fig.shadowpet").wstring(), SCSpeciesCat);
    test(fig.pet->family == SCSpeciesRabbit && fig.pet->movement() == SCSpeciesFox && fig.profile.finish.coat == 0xc78449 &&
         fig.profile.motion == curious, "Fig short recipe");
    auto a = exchange::read((source / "Acorn.glb").wstring(), SCSpeciesRedPanda);
    const auto b = exchange::read((source / "Acorn.shadowpet").wstring(), SCSpeciesDog);
    for (const auto *name : {L"Frankie", L"Pretzel", L"Schnitzel"}) {
        auto profile = a.profile;
        profile.base = name;
        const auto imported = customized(CatFile::named(name)->open(), profile, a.mesh);
        test(imported && imported->imported && !imported->dachshund() &&
             imported->waitStyle(SCWaitChase, false) == SCWaitChase && imported->waitStyle(SCWaitSpinner, false) == SCWaitSpinner,
             "an imported body keeps its own shape during both waits");
    }
    test(a.mesh && b.mesh && a.mesh->named && b.mesh->named && a.profile.fit == b.profile.fit &&
         b.pet->movement() == SCSpeciesRedPanda, "Acorn named guide");
    test(a.mesh->vertices.size() == b.mesh->vertices.size() && a.mesh->triangles == b.mesh->triangles, "geometry count or order");
    test(a.mesh->vertices.size() == 26216 && a.mesh->triangles.size() == 3 * 52176, "Acorn GLB counts");
    double worst = 0;
    for (size_t i = 0; i < a.mesh->vertices.size(); i++) {
        const auto &v = a.mesh->vertices[i], &w = b.mesh->vertices[i];
        test(std::memcmp(v.bones, w.bones, 8) == 0, "GLB weights or joints changed");
        for (int k = 0; k < 3; ++k)
            worst = std::max({worst, double(std::abs(v.position[k] - w.position[k])), double(std::abs(v.normal[k] - w.normal[k]))});
    }
    test(worst < .00002, "GLB diverges from the Mac bind space");
    std::printf("Acorn GLB worst point or normal error %.9f\n", worst);
    const auto library = (out / "Models").wstring(), id = Prefs::newId(), second = Prefs::newId();
    exchange::store(id, a.mesh, library);
    exchange::store(second, a.mesh, library);
    rejects([&] { exchange::store(id, a.mesh, library); }, "model collision must not replace files");
    const auto raw = exchange::stored(id, library);
    test(raw && raw->triangles == a.mesh->triangles, "model readback");
    const auto restored = customized(CatFile::named(a.profile.base)->open(), a.profile, raw);
    roundTrip(studio, warp, "library", *a.pet, *restored, SCPurr, -.53, .46);
    a.profile.made = 1001;
    a.profile.motion = playful;
    a.profile.favorite = Greeting::Catch;
    a.profile.face = studio.face(*a.pet, .5);
    test(!a.profile.face.empty(), "custom model thumbnail");
    auto target = (out / "Gift.shadowpet").wstring();
    exchange::write(target, a.profile, a.mesh);
    const auto text = exchange::readBytes(target);
    test(text.find(narrow(id)) == std::string::npos && text.find("Users") == std::string::npos &&
         text.find("created") == std::string::npos && text.find("made") == std::string::npos &&
         text.find("nickname") == std::string::npos, "local metadata escaped");
    rejects([&] { exchange::write(target, fig.profile, {}); }, "existing file requires confirmation");
    test(text == exchange::readBytes(target), "failed save damaged original");
    const auto reopened = exchange::read(target, SCSpeciesFox);
    test(reopened.profile.motion == playful && reopened.profile.favorite == Greeting::Catch, "exchange changed gift");
    roundTrip(studio, warp, "export", *a.pet, *reopened.pet, SCWalk, -.39, .19);
    exchange::forget(id, library);
    rejects([&] { exchange::stored(id, library); }, "removed file still open");
    test(bool(exchange::stored(second, library)), "removing first pet lost second one");
    exchange::forget(second, library);
    rejects([&] { exchange::store(L"../bad", a.mesh, library); }, "model storage path must be generated");
    const auto obj = exchange::readObj("v -1 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 1\nv 0 0 1 0 0 1\nf -4 -3 -2\nf -3 -4 -1\n");
    test(!obj->named && obj->triangles.size() == 6, "standalone OBJ signed indices");
    for (auto mode : {SCBindAuto, SCBindSolid})
        for (int turn = 0; turn < 4; turn++) {
            auto bound = BoundMesh(obj, ModelFit{mode, turn}, a.pet->model);
            for (const auto &v : bound.vertices) {
                const auto *w = v.weights;
                test(w[0] + w[1] + w[2] + w[3] == 255 && v.bones[0] < 43 && std::isfinite(v.position[2]), "OBJ fit");
            }
        }
    rejects([&] { BoundMesh m(obj, ModelFit{SCBindNamed}, a.pet->model); }, "empty joint names must not qualify as rigged");
    rejects([] { exchange::readObj("v 0 0 0\nf -1 -7 993\n"); }, "bad OBJ");
    rejects([] { exchange::readGlb(std::string(100, 0)); }, "bad GLB");
    const auto bad = (out / L"Invalid.shadowpet").wstring();
    for (const char *json : {R"({"format":"shadow.pet","version":1,"name":"Uno","template":"../Shadow"})",
                             R"({"format":"shadow.pet","version":1,"name":"Two","template":"Shadow","eyes":"BLUE"})",
                             R"({"format":"shadow.pet","version":1,"name":"Kit","template":"Clover","movement":"penguin"})",
                             R"({"format":"shadow.pet","version":1,"name":"Kit","template":"Shadow","mesh":{"vertices":"AA=="}})",
                             R"({"format":"shadow.pet","version":2,"name":"Kit","template":"Shadow"})"}) {
        exchange::saveBytes(bad, json, std::strlen(json), true);
        rejects([&] { exchange::read(bad, SCSpeciesCat); }, "malformed file accepted");
    }
    fs::remove(bad);
    std::puts("Imported, checked, exported, reopened and removed independent models. Invalid files rejected.");
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    const bool warp = argc == 4 && !std::wcscmp(argv[1], L"--warp");
    const bool imports = argc == 4 && !std::wcscmp(argv[1], L"--imports");
    if (argc != 3 && !warp && !imports)
        return 2;
    try {
        test(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "initialize COM");
        {
            auto studio = Studio::open(warp);
            test(bool(studio), "graphics");
            const fs::path source = argv[argc - 2], out = fs::path(argv[argc - 1]) / "Exchange";
            test(fs::create_directory(out), "use a new output directory");
            if (imports) {
                editor(*studio, source, out / "Small", {762, 500}, 1, true);
                editor(*studio, source, out / "Large", {1400, 900}, 1.25);
            } else {
                setFiles(*studio, out);
                margins(*studio, out);
                editor(*studio, source, out);
                models(*studio, source, out, warp);
                wardrobe(out);
                movement(*studio, out);
            }
        }
        CoUninitialize();
        std::printf("PASS %d portable pet checks\n", checks);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, e.what());
        return 1;
    }
}
