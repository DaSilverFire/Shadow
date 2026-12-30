#pragma once
// The Windows Living test program redirects HKCU to a volatile scratch key.
// These checks verify that redirect before using Prefs, render only to
// private canvases and never use the tray, clipboard, network or system input.
#include "CreatorRoom.hpp"
#include "PetJson.hpp"
#include "FaceSequence.hpp"
#include <filesystem>
#include <set>
#include <stdexcept>

namespace win::living_creator {
namespace fs = std::filesystem;
using exchange::Json;

struct Checks {
    fs::path folder;
    int count = 0, accepted = 0, rejected = 0, frames = 0;
    void test(bool ok, const std::string &text) {
        if (!ok)
            throw std::runtime_error("Living Creator " + text);
        ++count;
    }
    template <class T> void reject(T fn, const std::string &label) {
        bool failed = false;
        try {
            fn();
        } catch (const std::exception &) {
            failed = true;
        }
        test(failed, "accepted invalid " + label);
        ++rejected;
    }
};

inline CreatorDesign example() {
    CreatorDesign d;
    d.face[FacePlan::Height] = 15;
    d.expressions.style[FaceArt::Eyes] = 2;
    d.expressions.frames[FaceArt::Eyes].push_back(FaceArt::starter(FaceArt::Eyes, true));
    d.expressions.tints[FaceArt::Iris] = 0x6abcfa;
    d.expressions.tints[FaceArt::OtherIris] = 0xbbecca;
    d.parts.push_back(CreatorBook::newPart(SCWearHat, SCWearBase));
    d.detail = {4,
                5,
                3,
                4,
                3,
                0,
                1,
                3,
                -100,
                100,
                80,
                -25,
                55,
                14,
                80,
                3,
                4,
                0xfbd2fc,
                0xffa842,
                75,
                {{SCWearHat, 1, -50, 10, 40, 0},
                 {SCWearGlasses, 3, -30, -25, 80, 0xffa861},
                 {SCWearHat, 2, 25, 25, 110, 0x112233}}};
    return d;
}

inline void files(Checks &c) {
    const auto output = (c.folder / L"Roundtrip.shadowpet").wstring();
    const auto source = (c.folder / L"Input.shadowpet").wstring();
    auto read = [&](const Json &input) {
        const auto text = input.dump();
        exchange::saveBytes(source, text.data(), text.size(), true);
        return exchange::read(source, SCSpeciesCat);
    };
    Profile pet;
    pet.base = L"Shadow";
    pet.nickname = L"Comet";
    pet.movement = SCSpeciesFox;
    const auto run = [&](const CreatorDesign &d, int version) {
        pet.finish.creator = CreatorRef(d);
        exchange::write(output, pet, {}, true);
        const auto bytes = exchange::readBytes(output);
        const auto file = exchange::parse(bytes);
        c.test(file.at("version") == version, "wrong automatic recipe version");
        const auto back = read(file);
        c.test(back.profile == pet && back.pet && back.pet->family == SCSpeciesCat &&
                   back.pet->movement() == SCSpeciesFox,
               "identity, movement or drawing changed");
        exchange::write(output, back.profile, {}, true);
        c.test(exchange::parse(exchange::readBytes(output)) == file, "nested round trip");
        c.test(bytes.find("palette") == std::string::npos && bytes.find("swatches") == std::string::npos,
               "private palette data in export");
        if (!d.empty())
            c.test(exchange::decodeCreator(exchange::encodeCreator(d)).get() == d, "preferences codec");
        ++c.accepted;
        return file;
    };
    run({}, 1);
    auto d = example();
    d.detail = {};
    const auto eyes = d.expressions;
    d.expressions = {};
    run(d, 2);
    d.expressions = eyes;
    const auto legacy = run(d, 3);
    const auto full = run(example(), 4);
    c.test(full["finish"]["creator"]["detail"].size() == 21, "all 20 detail fields and marks");
    const auto probe = [&](Json detail, bool accept = false) {
        auto j = full;
        j["finish"]["creator"]["detail"] = std::move(detail);
        if (accept) {
            const auto back = read(j);
            c.test(back.profile.finish.creator->recipeVersion() == 4, "nominal detail version");
            ++c.accepted;
        } else {
            c.reject([&] { read(j); }, "detail");
            c.test(exchange::readBytes(source) == j.dump(), "changed rejected input");
        }
    };
    probe(Json::object());
    probe(nullptr);
    probe(Json::array());
    probe({{"eyeL", 0}, {"tiltR", 0}, {"decals", Json::array()}});
    probe({{"eyeL", 0}, {"tiltR", 0}});
    probe({{"hair", 1}, {"decals", Json::array()}});
    probe({{"hair", 3}, {"unexpected", 2}});
    for (const auto *key : {"browColor", "furColor", "hairColor"}) {
        probe({{key, 0}}, true);
        probe({{key, -1}});
        probe({{key, 0x1000000}});
    }
    for (const auto &[key, top] : std::map<std::string, int>{{"eyeL", 5},
                                                             {"eyeR", 5},
                                                             {"pupil", 4},
                                                             {"lash", 3},
                                                             {"brow", 4},
                                                             {"earL", 4},
                                                             {"earR", 4},
                                                             {"fur", 100},
                                                             {"earTufts", 100},
                                                             {"cheekTufts", 100},
                                                             {"mane", 3},
                                                             {"hair", 4},
                                                             {"bounce", 100}}) {
        probe({{key, top}}, true);
        for (const auto &v : Json::array({-1, top + 1, .1, true, "1"}))
            probe({{key, v}});
    }
    for (const auto *key : {"lengthL", "lengthR", "tiltL", "tiltR"}) {
        for (const auto v : {-100, 100})
            probe({{key, v}}, true);
        for (const auto v : {-101., 101., -.5})
            probe({{key, v}});
    }
    const Json stamp{{"mount", 4}, {"shape", 0}, {"x", -100}, {"y", 100}, {"color", 0}, {"size", 160}};
    probe({{"decals", Json(SCDecalLimit, stamp)}}, true);
    probe({{"decals", Json(SCDecalLimit + 1, stamp)}});
    for (const auto &[key, limits] :
         std::map<std::string, std::pair<int, int>>{{"mount", {1, 4}},
                                                    {"shape", {0, 3}},
                                                    {"x", {-100, 100}},
                                                    {"y", {-100, 100}},
                                                    {"size", {20, 160}},
                                                    {"color", {0, 0xffffff}}}) {
        auto mark = stamp;
        mark.erase(key);
        probe({{"decals", Json::array({mark})}});
        for (const auto &value : Json::array({limits.first - 1, limits.second + 1, .5, false})) {
            mark[key] = value;
            probe({{"decals", Json::array({mark})}});
        }
    }
    auto extra = stamp;
    extra["unknown"] = 1;
    probe({{"decals", Json::array({extra})}});
    for (const int wrong : {1, 2, 3, 5}) {
        auto j = full;
        j["version"] = wrong;
        c.reject([&] { read(j); }, "version mismatch");
    }
    auto old = legacy;
    old["version"] = 4;
    c.reject([&] { read(old); }, "v4 without detail");
    for (const auto *wrong : {"mesh", "fit", "anthro", "mascot"}) {
        auto j = full;
        if (std::string(wrong) == "mesh" || std::string(wrong) == "fit")
            j[wrong] = Json::object();
        else
            j["finish"][wrong] = Json::object();
        c.reject([&] { read(j); }, wrong);
    }
    auto canonical = full;
    canonical["finish"]["creator"]["detail"] = {{"hairColor", 0}, {"pupil", 0}, {"lengthL", 0}};
    const auto normalized = read(canonical);
    exchange::write(output, normalized.profile, {}, true);
    const auto saved = exchange::parse(exchange::readBytes(output));
    c.test(saved["finish"]["creator"]["detail"] == Json{{"hairColor", 0}}, "omit only neutral fields");
    CreatorDesign decals;
    decals.detail.decals = example().detail.decals;
    run(decals, 4);
    CreatorDesign quiet;
    quiet.detail.eyeL = 4;
    run(quiet, 4);
    quiet.expressions = eyes;
    quiet.expressions.style[FaceArt::Eyes] = -1;
    run(quiet, 4);
    const auto finalFile = run(example(), 4);
    c.test(finalFile == full, "editing other versions did not affect the source fixture");
}

inline void history(Checks &c) {
    CreatorBook book(Finish{});
    const auto original = example();
    book.change(original);
    book.chooseMount(SCWearHat);
    c.test(book.finish().coversHair() && book.design().detail.hair == 4,
           "hat preserves the covered hairstyle");
    const auto hat = book.enamel();
    c.test(hat.size() == 2 && book.decal() && book.selectedDecal() == 2, "mount selection");
    book.begin();
    for (int i = 0; i <= 20; ++i) {
        auto next = *book.decal();
        next.x = i;
        c.test(book.replaceDecal(next), "drag");
    }
    book.end();
    const auto dragged = book.design();
    book.undo();
    c.test(book.design() == original, "one undo per drag");
    book.undo(true);
    c.test(book.design() == dragged, "replay drag");
    book.moveDecal(-1);
    c.test(book.selectedDecal() == 0 && book.design().detail.decals[1] == original.detail.decals[1],
           "mount ordering independent of glasses");
    book.undo();
    book.deletePart(true);
    c.test(!book.finish().coversHair() && book.design().detail.hair == 4,
           "removing a hat shows the same hair");
    c.test(book.design().parts.empty() &&
               book.enamel() == vector<EnamelMark>{hat[0], dragged.detail.decals[2]},
           "unequipped marks are dormant");
    book.undo();
    book.deleteDecal(true);
    c.test(book.design().detail.decals == vector<EnamelMark>{original.detail.decals[1]},
           "clear selected slot");
    book.undo();
    book.undo();
    c.test(book.design() == original, "undo across categories");
    FaceSequence seq(book, true);
    c.test(seq.choose(-1) && seq.choose(0) && seq.art().frames[0] == original.expressions.frames[0] &&
               book.design().detail == original.detail,
           "draw and original preserve 3D details");
    c.test(seq.choose(2) && book.design() == original, "reactivate saved choices");
    const auto path = (c.folder / "Recovery").wstring();
    CreatorStore store(path, L"isolated", L"Shadow");
    const vector<DrawerItem> legacy{{L"Plain", original.parts}};
    store.keep(legacy);
    c.test(store.drawer() == legacy, "version 1 accessory drawer");
    const vector<DrawerItem> mixed{{L"Painted", original.parts, hat}, legacy.front()};
    store.keep(mixed);
    c.test(store.drawer() == mixed, "painted accessory drawer");
    auto wrong = mixed;
    wrong.front().decals.push_back(original.detail.decals[1]);
    c.reject([&] { store.keep(wrong); }, "paint in unrelated slot");
    c.test(store.drawer() == mixed, "invalid item cannot replace the drawer");
    book.deleteDecal(true);
    const auto before = book.finish();
    c.test(book.add(original.parts, true, true, hat) == CreatorBook::Fit::Ready && book.enamel() == hat,
           "drawer restores parts and enamel together");
    book.undo();
    c.test(book.finish() == before, "drawer restore is one undo");
    Profile draft;
    draft.base = L"Shadow";
    draft.nickname = L"Dusk";
    draft.finish.creator = CreatorRef(original);
    store.save(draft);
    c.test(store.hasDraft() && store.read().profile == draft, "interrupted v4 draft restored");
    store.discard();
    c.test(!store.hasDraft() && store.drawer() == mixed, "discarding a draft keeps saved accessories");
}

inline void preferences(Checks &c, HKEY isolatedRoot) {
    // Never write to the default profile if this suite is moved to another
    // driver without the existing Living.exe registry isolation in place.
    c.test(isolatedRoot && isolatedRoot != HKEY_CURRENT_USER, "missing settings isolation");
    const auto marker = Prefs::newId();
    const DWORD sentinel = 0x94a6;
    DWORD readback = 0, n = sizeof readback;
    c.test(RegSetKeyValueW(isolatedRoot, L"CreatorFixture", marker.c_str(), REG_DWORD, &sentinel,
                           sizeof sentinel) == ERROR_SUCCESS &&
               RegGetValueW(HKEY_CURRENT_USER, L"CreatorFixture", marker.c_str(), RRF_RT_REG_DWORD,
                            nullptr, &readback, &n) == ERROR_SUCCESS &&
               readback == sentinel,
           "test settings path is not redirected");
    auto prefs = Prefs::load();
    auto all = example();
    // Crossing a registry block boundary should not lose hidden drawings.
    InkLine dense;
    dense.points.resize(FaceFrame::pointLimit, {.25, .625});
    all.expressions.frames[FaceArt::Eyes].front().replace({dense});
    c.test(exchange::encodeCreator(all).size() > 128 * 1024, "drawing block boundary");
    auto custom = Profile{};
    custom.base = L"Shadow";
    custom.nickname = L"Lilac";
    custom.made = 951;
    custom.movement = SCSpeciesFerret;
    custom.page = 0xa3d415;
    custom.finish.creator = CreatorRef(all);
    const auto key = Prefs::newId();
    prefs.keep(key, custom);
    prefs.choose(key);
    c.test(prefs.lookbook.capture(prefs, L"Evening"), "save detailed custom look");
    CreatorDesign paint;
    paint.parts = all.parts;
    paint.detail.bounce = 27;
    paint.detail.decals = all.detail.decals;
    auto stock = Profile{};
    stock.finish.creator = CreatorRef(paint);
    prefs.keep(L"Shadow", stock);
    prefs.choose(L"Shadow");
    c.test(prefs.lookbook.capture(prefs, L"Cap"), "save accessory-only look");
    prefs.choose(key);
    prefs.save();
    auto reopened = Prefs::load();
    c.test(reopened.cat == key && reopened.profile() == custom && reopened.profile(L"Shadow") == stock &&
               reopened.lookbook.shelves == prefs.lookbook.shelves,
           "stock, custom, multi-block drawing and Lookbook survive reload");
    const auto shelf = reopened.lookbook.forPet(key);
    c.test(shelf.size() == 1 && shelf.front().matches(reopened), "restored look fits its owner");
    auto changed = custom;
    changed.nickname = L"Morning";
    changed.movement = SCSpeciesRabbit;
    changed.finish.creator = stock.finish.creator;
    reopened.keep(key, changed);
    reopened.save();
    reopened = Prefs::load();
    c.test(reopened.profile() == changed, "a short accessory record replaces the entire old timeline");
    auto applied = shelf.front().dressed(reopened.profile());
    c.test(applied.finish == custom.finish && applied.nickname == changed.nickname &&
               applied.movement == changed.movement && applied.made == custom.made,
           "reapply only the look to a renamed pet with a new movement");
    auto other = all;
    other.detail = {};
    for (int version : {3, 2, 1}) {
        if (version == 2)
            other.expressions = {};
        if (version == 1)
            other = {};
        changed.finish.creator = CreatorRef(other);
        reopened.keep(key, changed);
        reopened.save();
        reopened = Prefs::load();
        c.test(reopened.profile() == changed &&
                   reopened.profile().finish.creator->recipeVersion() == version &&
                   reopened.lookbook.forPet(key) == shelf,
               "no stale v4 data after resetting a feature");
    }
    reopened.remove(key);
    reopened.save();
    const auto after = Prefs::load();
    c.test(!after.pets.contains(key) && after.lookbook.forPet(key).empty() &&
               after.profile(L"Shadow") == stock && after.lookbook.forPet(L"Shadow").size() == 1,
           "delete custom recipe without changing its template or Lookbook");
}

struct Workshop {
    Checks &checks;
    Studio &studio;
    const int width, height;
    const bool dark;
    const double scale;
    const fs::path path;
    House house;
    Ui ui;
    SavedPalette palette;
    CatRef stock;
    CreatorRoom room;
    std::shared_ptr<Studio::Canvas> target;
    double time = 1;
    vector<Box> top;

    Workshop(Checks &test, Studio &s, int w, int h, double k, bool night)
        : checks(test), studio(s), width(w), height(h), dark(night), scale(k),
          path(test.folder / ((night ? L"Dark-" : L"Light-") + std::to_wstring(int(k * 100)))), ui(s),
          stock(CatFile::named(L"Shadow")->open()),
          room(stock, Profile{}, L"Test", path.wstring(), CreatorRoom::Face, L"Moon", &palette),
          target(s.canvas({int(std::lround(w * k)), int(std::lround(h * k))})) {
        checks.test(target && stock, "private UI fixtures");
        fs::create_directories(path);
        house.preview = true;
        house.issue = [](const wstring &text) { throw std::runtime_error(narrow(text)); };
        ui.reduced = true;
        checks.test(palette.create(L"Private", 0x59cec6), "test swatch");
        frame();
    }
    const CreatorDesign &design() const { return room.finish().creator.get(); }
    void frame() {
        const Box area{0, 0, double(width), double(height)};
        ui.begin(*target, scale, time += .025, {{1., .82, .34}, dark});
        ui.fill(area, ui.look.page());
        const auto result = room.draw(ui, house, area, top, 64.);
        checks.test(ui.end() && result == CreatorRoom::Editing, "editor was closed or failed to draw");
        std::set<Id> keys;
        for (const auto &control : ui.controls) {
            if (!control.enabled)
                continue;
            const auto &b = control.box;
            if (control.name.empty() || !keys.insert(control.key).second || b.x < -.5 || b.y < -.5 ||
                b.w <= 0 || b.h <= 0 || b.right() > width + .5 || b.bottom() > height + .5)
                throw std::runtime_error("Living Creator invalid visible control " +
                                         narrow(control.name));
        }
        ++checks.frames;
    }
    void press(UINT key, bool control = false) {
        Event e{Event::Key};
        e.key = key;
        e.control = control;
        ui.feed(e);
        frame();
    }
    const Ui::Control *find(Id key) const {
        for (const auto &item : ui.controls)
            if (item.key == key && item.enabled)
                return &item;
        return nullptr;
    }
    void tap(const char *name, int index = 0, bool group = false) {
        const Id key = group ? Ui::choiceKey(id(name), index) : id(name, index);
        if (!find(key)) {
            ui.focusKey(group ? id(name) : key);
            frame();
            frame();
        }
        checks.test(ui.assist(key, true), std::string("missing ") + name + " " + std::to_string(index));
        frame();
        frame();
    }
    void pick(const char *name, int index) { tap(name, index, true); }
    void adjust(const char *name, int delta) {
        ui.focusKey(id(name));
        frame();
        frame();
        checks.test(find(id(name)) != nullptr, std::string("unreachable slider ") + name);
        press(delta < 0 ? VK_LEFT : VK_RIGHT);
    }
    void save(const wchar_t *name) {
        const auto wh = target->size;
        vector<uint8_t> raw(size_t(wh.wide) * wh.high * 4);
        checks.test(studio.read(*target, wh, raw.data(), wh.wide * 4), "offscreen pixels");
        const auto png = encode(raw.data(), wh.wide, wh.high);
        checks.test(!png.empty(), "encode page");
        exchange::saveBytes((path / (wstring(name) + L".png")).wstring(), png.data(), png.size(), false);
    }
    void paintOnHat() {
        // With the inset closed and a neutral camera, reconstruct the lens
        // independently from the toolbar and footer bounds. Use the real
        // three-dimensional hat to obtain the start and end of the gesture.
        const auto toolbar = find(id("work camera", 1)), feet = find(id("work view", 0));
        const auto motion = find(id("work motion"));
        checks.test(toolbar && feet && motion && design().detail.decals.size() == 1,
                    "hat camera controls");
        const double top = toolbar->box.bottom() + 6, bottom = feet->box.y - 32;
        const double x = (toolbar->box.x + motion->box.right()) * .5;
        const double side = (bottom - top) * .985;
        const Spot root{x, (top + bottom) * .5 + .288 * side};
        const auto pet = dressed(stock, room.finish());
        SCPortrait pose{};
        sc_model_portrait(pet->motion(), SCIdle, .085, 0, side, &pose);
        sc_model_portrait(pet->motion(), SCIdle, .085, 0, side * (.238 * side / pose.span), &pose);
        Studio::Contact hit;
        checks.test(studio.contact(*pet, pose, false, hit, true) && hit.decals[0].has_value(),
                    "project paint mark on the actual hat");
        const auto center = *hit.decals[0];
        SCPoint ink{};
        std::optional<Spot> end;
        for (int y : {0, -2, 2, -4, 4}) {
            for (int dx : {4, -4, 2, -2, 1, -1}) {
                const SCPoint p{center.x + dx, center.y + y};
                if (hit.pickDecal(SCWearHat, p, ink) && std::hypot(ink.x, ink.y) > 1.) {
                    end = root + Spot{p.x, p.y};
                    break;
                }
            }
            if (end)
                break;
        }
        checks.test(bool(end), "hat is reachable");
        const auto before = design();
        const auto start = root + Spot{center.x, center.y};
        SCPoint grab{};
        if (!hit.pickDecal(SCWearHat, center, grab))
            grab = {};
        ui.feed({Event::Down, *end, SCPrimary});
        frame();
        ui.feed({Event::Up, *end, SCPrimary});
        frame();
        checks.test(design() == before, "selecting an existing handle must not move the paint");
        ui.feed({Event::Down, start, SCPrimary});
        frame();
        ui.feed({Event::Move, *end});
        frame();
        ui.feed({Event::Up, *end, SCPrimary});
        frame();
        const auto after = design();
        checks.test(
            after != before && after.detail.decals.size() == 1 &&
                std::abs(after.detail.decals.front().x - std::clamp(ink.x - grab.x, -100., 100.)) <= 2 &&
                std::abs(after.detail.decals.front().y - std::clamp(ink.y - grab.y, -100., 100.)) <= 2,
            "paint follows the real accessory at the active DPI");
        press('Z', true);
        checks.test(design() == before, "single undo for decal drag");
        press('Y', true);
        checks.test(design() == after, "single redo for decal drag");
    }
    void exercise(bool full) {
        pick("face workspace", 2);
        tap("detail enable eyes");
        checks.test(design().recipeVersion() == 3, "plain pair keeps v3");
        pick("detail side", 1);
        pick("detail eye shape", 4);
        pick("work colors", 3);
        pick("detail side", 2);
        pick("detail eye shape", 5);
        pick("work colors", 6);
        pick("detail pupil", 3);
        checks.test(design().detail.eyeL == 4 && design().detail.eyeR == 5 &&
                        design().detail.pupil == 3 && design().expressions.tints[0] == 0xf78551 &&
                        design().expressions.tints[1] == 0x4bb39c,
                    "independent painted eyes");
        save(L"Eyes");
        if (full) {
            const auto before = design();
            pick("face workspace", 1);
            tap("art mode", 2);
            checks.test(design().expressions.kind(0) == -1 && design().detail == before.detail,
                        "temporary drawing keeps pair settings");
            press('Z', true);
            checks.test(design() == before, "undo drawing and restore eyes");
            pick("face workspace", 2);
        }
        pick("detail tabs", 1);
        pick("detail brow", 3);
        pick("detail lash", 2);
        tap("work color well");
        pick("saved swatches", 0);
        tap("palette done");
        checks.test(design().detail.browColor == 0x59cec6 && design().detail.brow == 3 &&
                        design().detail.lash == 2,
                    "shared palette and brows");
        pick("detail tabs", 2);
        pick("detail side", 1);
        pick("detail ear shape", 3);
        adjust("detail tilt", -1);
        pick("detail side", 2);
        pick("detail ear shape", 4);
        adjust("detail length", 1);
        const auto before = design();
        pick("detail side", 0);
        checks.test(design() == before && before.detail.earL == 3 && before.detail.earR == 4 &&
                        before.detail.tiltL == -1 && before.detail.lengthR == 1,
                    "separate ear controls");
        save(L"Ears");
        tap("work reset");
        checks.test(!design().detail.ears() && design().detail.eyeR == 5, "reset only ear details");
        press('Z', true);
        checks.test(design() == before, "reset undo");
        pick("detail tabs", 3);
        pick("detail mane", 3);
        adjust("detail fur", 1);
        adjust("detail ear tufts", 1);
        adjust("detail cheek tufts", 1);
        pick("work colors", 1);
        pick("detail tabs", 4);
        pick("detail hair", 4);
        pick("work colors", 5);
        const auto &detail = design().detail;
        checks.test(detail.fur == 1 && detail.earTufts == 1 && detail.cheekTufts == 1 &&
                        detail.mane == 3 && detail.hair == 4 && detail.furColor == 0xffe9ba &&
                        detail.hairColor == 0xb698eb,
                    "mane, tufts and independent hair");
        save(L"Hair");
        pick("work pages", 2);
        tap("work inset");
        pick("work mount", 0);
        tap("work shape", SCWearBase);
        pick("accessory tabs", 1);
        pick("enamel shape", 2);
        pick("work colors", 6);
        tap("enamel center");
        checks.test(design().detail.decals.size() == 1 &&
                        design().detail.decals.front() == EnamelMark{SCWearHat, 2, 0, 0, 100, 0x4bb39c},
                    "enamel shape and color");
        if (full)
            paintOnHat();
        save(L"Paint");
        tap("enamel new");
        pick("enamel shape", 1);
        tap("enamel center");
        adjust("enamel across", 1);
        tap("enamel lower");
        checks.test(design().detail.decals.size() == 2 && design().detail.decals[0].shape == 1 &&
                        design().detail.decals[0].x == 1,
                    "independent decal z-order and placement");
        pick("accessory tabs", 2);
        tap("bounce preset", 2);
        adjust("bounce amount", 1);
        const auto final = design();
        checks.test(final.detail.bounce == 66 && final.recipeVersion() == 4,
                    "adjustable spring strength");
        save(L"Motion");
        tap("bounce preview", 1);
        tap("work edit");
        checks.test(design() == final && stock->finish.plain(),
                    "motion preview never edits the recipe or source");
    }
};
} // namespace win::living_creator

namespace win {
inline void livingCreatorChecks(Studio &studio, const wstring &folder, HKEY isolatedRoot) {
    using namespace living_creator;
    const auto root =
        folder.empty() ? fs::path(folderOf(thisFile())) / L"Tests.local" : fs::path(folder);
    Checks c{root / L"Creator"};
    if (fs::exists(c.folder))
        c.folder = root / (L"Creator-" + Prefs::newId());
    c.test(fs::create_directories(c.folder), "new test folder");
    files(c);
    history(c);
    preferences(c, isolatedRoot);
    const double scales[]{1, 1.25, 1.5, 2};
    for (int i = 0; i < 4; ++i) {
        const bool minimum = i == 0 || i == 3;
        Workshop trial(c, studio, minimum ? 762 : 962, minimum ? 500 : 626, scales[i], i % 2 == 1);
        trial.exercise(minimum);
    }
    std::printf(
        "PASS Living Creator %d checks, %d valid recipes, %d rejected cases, %d private UI frames, "
        "100/125/150/200%% DPI, both themes\n",
        c.count, c.accepted, c.rejected, c.frames);
}
} // namespace win
