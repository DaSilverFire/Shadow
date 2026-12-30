// Isolated checks of the production pet reader, library, cursor and editor.
// No desktop, tray, input injection, system audio or network request.
#include "Pages.hpp"
#include "NewPets.hpp"
#include "Pointer.hpp"
#include "Encode.hpp"
#include "StudioPresets.hpp"
#include "PriorBodies.hpp"
#include <cstdio>

namespace win {
extern bool preloadTestLibrary;
const updates::Path &testLibraryFolder();
}
using namespace win;
namespace {
namespace fs = std::filesystem;
int checked = 0;
void check(bool ok, const char *what) {
    if (!ok)
        throw std::runtime_error(what);
    ++checked;
}
void lookbookFiles(const fs::path &folder, const fs::path &out) {
    std::set<wstring> used;
    for (const auto &entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() != L".shadowpet")
            continue;
        const auto opened = exchange::read(entry.path().wstring(), SCSpeciesCat);
        const auto &p = opened.profile;
        const auto recipe = std::find_if(std::begin(studioOutfits), std::end(studioOutfits),
                                         [&](const auto &item) { return p.nickname == item.name; });
        check(recipe != std::end(studioOutfits) && opened.pet && !opened.mesh, "known Lookbook recipe");
        const auto body = PetSupply::shared().find(p.base);
        check(body && body->included && used.insert(p.base).second, "one example per starter");
        Prefs preferences;
        preferences.choose(p.base);
        const auto native = recipe->look(preferences);
        check(native.finish == p.finish && native.page == p.page && !p.finish.hasSet(),
              "studio recipe matches the imported appearance");
        const auto path = out / entry.path().filename();
        exchange::write(path.wstring(), p, {});
        const auto saved = exchange::read(path.wstring(), SCSpeciesCat);
        check(saved.profile == p, "reopen Lookbook export");
        std::printf("  %s · %s\n", narrow(p.nickname).c_str(), narrow(p.base).c_str());
    }
    check(used.size() == std::size(studioOutfits), "complete Lookbook");
    std::puts("PASS 12 Mac Lookbook imports, appearance comparisons and Windows round trips");
    std::fflush(stdout);
}
template <class F> void reject(const char *what, F f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception &) {
        failed = true;
    }
    check(failed, what);
}
struct Registry {
    const wstring name = L"Software\\ShadowGroveTests-" + Prefs::newId();
    HKEY box = nullptr;
    Registry() {
        DWORD state = 0;
        check(RegCreateKeyExW(HKEY_CURRENT_USER, name.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                              &box, &state) == ERROR_SUCCESS &&
                  state == REG_CREATED_NEW_KEY,
              "new isolated registry");
        check(RegOverridePredefKey(HKEY_CURRENT_USER, box) == ERROR_SUCCESS, "redirect registry");
    }
    ~Registry() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(box);
            RegDeleteTreeW(HKEY_CURRENT_USER, name.c_str());
        }
    }
};
wstring awaitPets(PetDownloads &task) {
    const auto deadline = now() + 120.;
    wstring selected;
    double prior = 0;
    while (task.busy() && now() < deadline) {
        const auto amount = task.fraction();
        if (amount < prior || amount > 1 || task.current().empty())
            throw std::runtime_error("invalid queue progress");
        prior = amount;
        selected = task.poll();
        if (task.busy())
            Sleep(5);
    }
    check(!task.busy(), "queue deadline");
    return selected;
}
// The fixture contains the 94 optional packed bodies extracted by name
// from the last release. Copy verified inputs to a private writable library.
void upgrades(const fs::path &prior, const fs::path &out) {
    Registry sandbox;
    auto &s = PetSupply::shared();
    const auto root = testLibraryFolder();
    check(!preloadTestLibrary && fs::create_directories(root), "empty isolated update library");
    check(!s.adjacent().empty(), "new pack required for offline update");
    int same = 0, incoming = 0;
    for (const auto &e : s.entries()) {
        if (e.included)
            continue;
        const auto path = prior / (e.name + L".cat");
        if (newIn051(e.name) || newIn070(e.name)) {
            check(!fs::exists(path) && !s.ready(e.name) && !s.updateAvailable(e.name), "new pet starts absent");
            ++incoming;
            continue;
        }
        const auto old = std::find_if(std::begin(previousBodies), std::end(previousBodies),
                                      [&](const auto &p) { return p.name == e.name; });
        const bool changed = old != std::end(previousBodies);
        const auto bytes = updates::readText(path, changed ? old->length : e.length);
        check(updates::bytesDigest(bytes) == (changed ? old->sha256 : e.hash), "prior catalog fixture");
        updates::writeText(root / path.filename(), bytes);
        check(s.ready(e.name) && s.updateAvailable(e.name) == changed, "only changed bodies offer Update");
        same += !changed;
    }
    check(same == 76 && incoming == (s.ready(L"Lotus") ? 3 : 12) && std::size(previousBodies) == 18, "upgrade counts");
    Prefs p;
    const auto id = Prefs::newId();
    Profile custom;
    custom.base = L"Noodle";
    custom.nickname = L"Fern";
    custom.made = 627;
    custom.finish.eyes = 0xff6e21;
    p.keep(id, custom);
    p.choose(id);
    p.favoritePets.insert(L"Noodle");
    check(p.lookbook.capture(p, L"Sunrise"), "look on a prior body");
    p.save();
    const auto previous = Prefs::load();
    check(previous.cat == id && previous.profile() == custom && previous.restoreID.empty(),
          "prior body still usable on first launch");
    PetDownloads queue;
    queue.selectMode(true);
    queue.mark({L"Leo", L"Noodle", L"Shadow", L"Jun"}, true);
    check(queue.selected() == std::set<wstring>{L"Leo", L"Noodle"},
          "available choices include updates and skip up-to-date bodies");
    queue.mark({L"Noodle"}, false);
    for (const auto &old : previousBodies) {
        const wstring name(old.name);
        const auto file = CatFile::named(name);
        const auto first = file->open();
        check(first && first->previousBody && file->matches(first), "use the previous model before consent");
        const auto dst = root / (name + L".cat");
        const auto priorBytes = updates::readText(dst, old.length);
        const auto current = s.slice(name, s.adjacent());
        updates::Work work;
        reject("old archive cannot be used as an update", [&] { s.install(name, priorBytes, work); });
        auto damaged = current;
        damaged.back() ^= 1;
        reject("corrupt incoming data", [&] { s.install(name, damaged, work); });
        work.cancel = true;
        reject("interrupted refresh", [&] { s.install(name, current, work); });
        check(s.updateAvailable(name) && updates::readText(dst, old.length) == priorBytes,
              "invalid or cancelled updates preserve prior bytes");
        const auto broken = out / (name + L".cat");
        auto altered = priorBytes;
        altered.back() ^= 1;
        updates::writeText(broken, altered);
        PetSupply wrong(out);
        check(!wrong.ready(name) && !wrong.updateAvailable(name) && !wrong.load(name),
              "an altered old file is never grandfathered");
        queue.start({name, name, L"Leo"}, false, true);
        check(queue.busy() && queue.count() == 1 && awaitPets(queue).empty() && queue.issue.empty() &&
                  queue.selected() == std::set<wstring>{L"Leo"}, "one update keeps unrelated picks and active pet");
        check(s.ready(name) && !s.updateAvailable(name) && !file->matches(first) &&
                  updates::readText(dst, current.size()) == current, "complete verified replacement");
        const auto second = file->open();
        check(second && second != first && !second->previousBody && file->matches(second),
              "cached pet refreshes without relaunch");
        queue.start({name}, false, true);
        check(!queue.busy(), "no duplicate updates");
    }
    const auto next = Prefs::load();
    check(next.cat == id && next.profile() == custom && next.favoritePets == previous.favoritePets &&
              next.lookbook.shelves == previous.lookbook.shelves, "design, look, name and favorite preserved");
    int files = 0;
    for (const auto &entry : fs::directory_iterator(root)) {
        check(entry.path().extension() == L".cat", "no unfinished files");
        ++files;
    }
    check(files == 94, "only the prior library and its replacements");
    // Simulate an old library restored while the test was still open.
    for (const wstring name : {L"Wisp", L"Toffee"}) {
        const auto leaf = name + L".cat";
        fs::copy_file(prior / leaf, root / leaf, fs::copy_options::overwrite_existing);
        bool old = false;
        auto *model = s.load(name, -1, false, &old);
        check(model && old && s.updateAvailable(name), "recognize restored old copy");
        sc_model_close(model);
        CatFile::invalidate(name);
    }
    queue.mark({L"Wisp", L"Toffee", L"Honey"}, true);
    check(queue.selected().size() == 3, "two updates and one new pet");
    queue.pack = out / L"missing.shadowpack";
    queue.getSelected();
    check(awaitPets(queue).empty() && !queue.issue.empty() && queue.selected().size() == 3 &&
              s.updateAvailable(L"Wisp") && !s.ready(L"Leo"), "failed batch keeps all unfinished choices");
    queue.choosePack(s.adjacent());
    queue.getSelected();
    check(awaitPets(queue).empty() && queue.issue.empty() && !queue.selecting() &&
              queue.notice == L"1 added, 2 updated" && s.ready(L"Leo") &&
              !s.updateAvailable(L"Wisp") && !s.updateAvailable(L"Toffee"),
          "mixed batch retries without activating any pet");
    check(Prefs::load().cat == id && Prefs::load().profile() == custom, "active design survives mixed update");
    std::printf("PASS %d upgrade checks, 18 verified refreshes, 76 unchanged, %d absent, cancellation, "
                "damaged data, hot reload, active design and look retained\n", checked, incoming);
}
void catalog(const fs::path &out) {
    auto &s = PetSupply::shared();
    const auto pack = s.adjacent();
    const auto &files = CatFile::all();
    check(s.entries().size() == 118 && files.size() == s.entries().size(), "catalog length");
    check(files.front().name == L"Shadow" &&
              std::is_sorted(files.begin() + 1, files.end(),
                             [](const auto &a, const auto &b) { return a.name < b.name; }),
          "Shadow first, then the full catalog in name order");
    const auto index = Resource::find(L"LIBRARY", L"PETLIST");
    const auto pages = Resource::find(L"LIBRARY", L"PAGECOLORS");
    const auto looks = Resource::find(L"LOOKS", L"FACE");
    check(index && pages && looks && pages.size == files.size() * sizeof(files.front().eye),
          "embedded catalog, page colors and look atlas");
    check(!pack.empty() && fs::file_size(pack) == s.size(), "adjacent pack");
    const bool preview = s.find(L"Lotus") && s.find(L"Lotus")->included;
    int included = 0, extra = 0, actors = 0, arrivals = 0;
    uint64_t next = 8, bytes = 0, bundled = index.size + pages.size + looks.size;
    for (const auto &e : s.entries()) {
        const auto *f = CatFile::named(e.name);
        check(f && f->name == e.name && f->family == e.family && f->face && f->available() == e.included,
              "stable catalog");
        check(e.name == L"Shadow" || *f->breed, "searchable breed for every named body");
        if (newIn070(e.name)) {
            ++arrivals;
            check(e.included == preview &&
                      ((e.name == L"Lotus" && e.family == SCSpeciesOtter && wstring(f->breed) == L"Axolotl") ||
                       (e.name == L"Kiwi" && e.family == SCSpeciesFerret && wstring(f->breed) == L"Gecko") ||
                       (e.name == L"Shelly" && e.family == SCSpeciesGuineaPig && wstring(f->breed) == L"Turtle") ||
                       (e.name == L"Oat" && e.family == SCSpeciesGuineaPig && wstring(f->breed) == L"Golden capybara") ||
                       (e.name == L"Clove" && e.family == SCSpeciesGuineaPig && wstring(f->breed) == L"Chestnut capybara") ||
                       (e.name == L"Nimbus" && e.family == SCSpeciesSquirrel && wstring(f->breed) == L"Silver chinchilla") ||
                       (e.name == L"Lilac" && e.family == SCSpeciesSquirrel && wstring(f->breed) == L"Violet chinchilla") ||
                       (e.name == L"Burr" && e.family == SCSpeciesHamster && wstring(f->breed) == L"Salt and pepper hedgehog") ||
                       (e.name == L"Posy" && e.family == SCSpeciesHamster && wstring(f->breed) == L"Apricot hedgehog")),
                  "habitat breed, guide and starter membership");
        }
        bundled += e.face.size + e.model.size + e.motion.size;
        if (e.motion) {
            check(!e.included && e.name == speciesInfo(e.family).favorite, "offline movement identity");
            ++actors;
        }
        std::string data;
        if (e.included) {
            ++included;
            bytes += e.length;
            check(e.family == SCSpeciesCat || e.family == SCSpeciesDog || (preview && newIn070(e.name)),
                  "only cats, dogs and preview arrivals ship in the base");
            data.assign(reinterpret_cast<const char *>(e.model.data), e.model.size);
        } else {
            check(e.offset == next && !e.model, "contiguous signed offsets");
            next += e.length;
            ++extra;
            data = s.slice(e.name, pack);
            const updates::PetRange r{e.offset, e.length, s.size()};
            const auto exact = L"bytes " + r.bytes() + L"/" + std::to_wstring(s.size());
            check(r.accepts(206, exact, e.length) && r.accepts(206, exact, {}) &&
                      !r.accepts(200, exact, e.length) && !r.accepts(206, exact, e.length - 1) &&
                      !r.accepts(206, exact + L"1", e.length) &&
                      !r.accepts(206, L"bytes 1-33/444", e.length),
                  "only exact HTTP 206 ranges, with final length checked by transport");
        }
        check(updates::bytesDigest(data) == e.hash && data.size() == e.length, "pack item hash");
        std::array<float, 3> page{1.f, .8235f, .3412f};
        sc_model_page_in(data.data(), data.size(), page.data());
        check(f->eye == page, "pack page color");
    }
    check(arrivals == 9 && included == (preview ? 21 : 12) && extra == (preview ? 97 : 106) &&
              actors == 12 && next == s.size() && bundled < 100000000,
          "small starter and complete pack");
    check(CatFile::kind(SCSpeciesCat).size() == 6 && CatFile::kind(SCSpeciesDog).size() == 6,
          "six per family");
    for (auto bad : {updates::PetRange{1, 140, 150}, updates::PetRange{8, UINT64_MAX, 300},
                     updates::PetRange{UINT64_MAX, 222, 333}})
        check(!bad.valid(), "invalid or overflowing range");
    s.validate(pack);
    const auto bad = out / L"wrong.shadowpack";
    updates::writeText(bad, "SHDWLIB1");
    reject("short archive", [&] { s.validate(bad); });
    reject("not a known pet", [&] { s.slice(L"../other", pack); });
    reject("no embedded pet download", [&] { s.slice(L"Shadow", pack); });
    reject("body in use", [&] { s.remove(L"Shadow"); });
    auto bytes1 = s.slice(L"Honey", pack);
    updates::Work work;
    reject("wrong template", [&] { s.install(L"Jun", bytes1, work); });
    bytes1.back() ^= 1;
    reject("modified body", [&] { s.install(L"Honey", bytes1, work); });
    bytes1.back() ^= 1;
    work.cancel = true;
    reject("cancel before installation", [&] { s.install(L"Honey", bytes1, work); });
    check(!s.ready(L"Honey") && !s.ready(L"Jun"), "failed installs leave no entry");
    const auto location = out / L"Private";
    const auto dest = location / L"Honey.cat";
    PetSupply trial(location);
    work.cancel = false;
    trial.install(L"Honey", bytes1, work);
    check(trial.ready(L"Honey") && PetSupply(location).ready(L"Honey"),
          "verified disk entry after relaunch");
    check(fs::remove(dest), "replace private fixture");
    bytes1.back() ^= 1;
    updates::writeText(dest, bytes1);
    reject("do not remove altered data", [&] { trial.remove(L"Honey"); });
    check(trial.load(L"Honey") == nullptr && !trial.ready(L"Honey") &&
              !PetSupply(location).ready(L"Honey") && fs::exists(dest),
          "a post-scan change cannot be decoded or marked as available");
    bytes1.back() ^= 1;
    trial.install(L"Honey", bytes1, work);
    trial.remove(L"Honey");
    check(fs::is_empty(location), "repair and removal leave no temporary entries");
    std::printf("PASS %zu catalog entries, %d included bodies (%llu bytes), %d actors, %llu bytes of "
                "embedded pet resources, %d ranges and all hashes\n",
                files.size(), included, static_cast<unsigned long long>(bytes), actors,
                static_cast<unsigned long long>(bundled), extra);
}
void motions() {
    int pairs = 0;
    for (const auto &e : PetSupply::shared().entries()) {
        if (!e.included)
            continue;
        const auto base = CatFile::named(e.name)->open();
        for (auto family : families) {
            Profile q;
            q.movement = family;
            auto dressed = customized(base, q, {});
            check(dressed->movement() == family && dressed->model == base->model &&
                      sc_tail_joints(dressed->motion()) == sc_tail_joints(base->model),
                  "offline motion-only guide");
            for (int clip = 0; clip < SCClipCount; ++clip) {
                SCPortrait p{};
                sc_model_portrait(dressed->motion(), clip, .46, -.7, 108, &p);
                const auto info = sc_model_clip(dressed->motion(), clip);
                check(p.boneCount == 48 && info.title && *info.title && std::isfinite(p.span) &&
                          !std::strcmp(info.key, sc_clip(clip).key),
                      "offline clip titles and 48 bones");
            }
            ++pairs;
        }
    }
    check(pairs == (PetSupply::shared().find(L"Lotus")->included ? 294 : 168), "all starter pairs");
    std::printf("PASS %d starter body x offline movement pairs, %d clips per pair\n", pairs,
                SCClipCount);
}
void animations(const fs::path &examples, const fs::path &clips, const fs::path &out) {
    auto mittens = exchange::read((examples / L"Mittens.shadowpet").wstring(), SCSpeciesCat);
    auto sample = mittens.profile.animations;
    check(sample && sample->size() == 1 && sample->front().clip == SCIdle && mittens.pet->authored,
          "Mittens timeline");
    check(sameActions(sample, decodeActions(encodeActions(sample))), "lossless action codec");
    const auto original = CatFile::named(L"Shadow")->open();
    check(sc_motion_key_count(original->model, SCIdle) == 0 &&
              sc_motion_key_count(mittens.pet->motion(), SCIdle) == int(sample->front().frames.size()),
          "immutable original");
    PoseBook book;
    book.append(*sample);
    for (int i = 0; i < 6; ++i) {
        book.example(i);
        check(book.selected() == 2 && book.index() == i + 1,
              "example selects a key, old take becomes spare");
    }
    const auto phase = book.phase;
    book.add();
    check(book.phase > phase && book.selected() == 3, "add in the next interval");
    book.removeKey();
    check(book.phase == phase && book.selected() == 2, "remove key");
    for (int lane = 0; lane < SCMotionChannelCount; ++lane) {
        book.edit([&](auto &k) { k.set(lane, .5); });
        check(book.sample().value[lane] == .5, "edit each lane");
    }
    book.use(0);
    book.takes.front().strength = .743;
    book.edit([](auto &k) {
        k.set(0, 0, true);
        k.curve = 2;
    });
    auto packed = checkedActions(book.takes);
    check(sameActions(decodeActions(encodeActions(packed)), packed),
          "strength, explicit zero, interpolation and spares");
    auto profile = mittens.profile;
    profile.animations = packed;
    profile.finish.wearMeme(costume(SCFlourishScholar));
    exchange::write((out / L"Takes.shadowpet").wstring(), profile, {});
    auto received = exchange::read((out / L"Takes.shadowpet").wstring(), SCSpeciesCat);
    check(profile == received.profile && received.pet->motion() != received.pet->model,
          "portable animated set");
    vector<PetKey> frames{{0}, {1}};
    frames[1].set(1, 1);
    for (auto [curve, x] : {std::pair{0, .15625}, {1, .25}, {2, 0.}}) {
        frames[0].curve = curve;
        check(std::abs(PetKey::sample(frames, .25).value[1] - x) < 1e-6, "curve interpolation");
    }
    ActionList all;
    for (int i = 0; i < SCClipCount; ++i)
        all.push_back({wide(sc_clip(i).title), i, frames});
    auto full = animate(original->motion(), checkedActions(all));
    for (int i = 0; i < SCClipCount; ++i)
        check(sc_motion_key_count(full.get(), i) == 2 && sc_motion_key_count(original->motion(), i) == 0,
              "all slots assignable");
    reject("duplicate slot", [&] {
        auto a = all;
        a.push_back(all.front());
        checkedActions(a);
    });
    reject("too many takes", [&] {
        ActionList a(65, {L"Spare", -1, frames});
        checkedActions(a);
    });
    reject("unknown slot", [&] {
        auto a = all;
        a[0].clip = SCClipCount;
        checkedActions(a);
    });
    reject("invalid action name", [&] {
        auto a = all;
        a[0].name = L"  ";
        checkedActions(a);
    });
    reject("invalid time", [&] {
        auto a = all;
        a[0].frames[0].at = .1;
        checkedActions(a);
    });
    reject("invalid strength", [&] {
        auto a = all;
        a[0].strength = 1.01;
        checkedActions(a);
    });
    reject("invalid normalized pose", [&] {
        auto a = all;
        a[0].frames[1].value[1] = -1.01;
        checkedActions(a);
    });
    reject("invalid curve", [&] {
        auto a = all;
        a[0].frames[1].curve = 3;
        checkedActions(a);
    });
    reject("keys too close", [&] {
        auto a = all;
        a[0].frames = {{0}, {.00001}, {1}};
        checkedActions(a);
    });
    reject("unknown lane", [] {
        decodeActions(
            R"([{"name":"Odd","frames":[{"at":0,"values":{"unknown":0}},{"at":1,"values":{}}]}])");
    });
    ActionList many;
    for (int i = 0; i < 64; ++i) {
        PetAction a{L"Take", -1, {}};
        for (int n = 0; n < 64; ++n)
            a.frames.push_back({n / 63.});
        many.push_back(std::move(a));
    }
    check(checkedActions(many)->size() == 64, "4,096 poses permitted");
    many[0].frames.insert(many[0].frames.begin() + 1, PetKey{.003});
    reject("4,097 poses refused", [&] { checkedActions(many); });
    const auto hello = exchange::readClips((clips / L"Hello.glb").wstring());
    check(hello && hello->size() == 1 && hello->front().clip == SCIdle, "clip-only GLB");
    const auto pair = exchange::readClips((clips / L"two.glb").wstring());
    check(pair && pair->size() == 2 && pair->front().clip == SCIdle && pair->back().clip < 0,
          "duplicate GLB take is spare");
    const auto combined = exchange::read((clips / L"AcornWave.glb").wstring(), SCSpeciesCat);
    check(combined.mesh && combined.profile.animations && combined.pet->authored,
          "geometry plus GLB motion");
    Prefs source;
    source.choose(L"Biscuit");
    Profile current;
    current.animations = sample;
    current.finish.wearMeme(costume(SCFlourishRanger));
    source.keep(source.cat, current);
    auto copy = exchange::importPet((clips / L"Hello.glb").wstring(), source);
    check(copy.profile.base == L"Biscuit" && copy.profile.finish == current.finish &&
              copy.profile.animations->size() == 2 && copy.profile.animations->back().clip == -1 &&
              source.profile() == current,
          "drop a clip-only file onto a copy of the current design");
    const auto shape = exchange::importPet((clips / L"AcornWave.glb").wstring(), source, true);
    check(shape.mesh && !shape.profile.animations && !shape.pet->authored &&
              shape.mesh->triangles == combined.mesh->triangles,
          "geometry-only import omits the tracks");
    reject("no body in geometry-only file",
           [&] { exchange::importPet((clips / L"Hello.glb").wstring(), source, true); });
    for (const auto *file :
         {L"nan.glb", L"sparse.glb", L"target.glb", L"unknown.glb", L"times.glb", L"access.glb"})
        reject("invalid GLB animation", [&] { exchange::readClips((clips / file).wstring()); });
    std::puts("PASS 59 authored slots, 26 lanes, six examples, bounded keys, GLB imports, spare takes "
              "and malformed clips");
}
void recovery(const fs::path &examples) {
    Registry registry;
    auto &s = PetSupply::shared();
    auto prefs = Prefs::load();
    check(prefs.effectsVolume == .84 && !prefs.sound, "default effects level");
    const auto created = Prefs::newId();
    Profile profile;
    profile.base = L"Jun";
    profile.made = 7836;
    profile.nickname = L"Juno";
    profile.movement = SCSpeciesBear;
    profile.finish.wearMeme(costume(SCFlourishWire));
    profile.face = {3, 2, 1};
    PoseBook pose;
    pose.example(2);
    profile.animations = checkedActions(pose.takes);
    prefs.keep(created, profile);
    prefs.cat = created; // legacy saved selection before the light install
    prefs.effectsVolume = .39;
    prefs.dot.decor = {TipShape::Paw, TipMotion::Orbit, TipTrail::Stars, TipClick::Hearts};
    prefs.favoritePets = {L"Honey", L"Shadow"};
    prefs.save();
    auto back = Prefs::load();
    check(back.profile(created) == profile && back.profile(created).face == profile.face,
          "restore design with future outfit and keyframes");
    check(back.effectsVolume == .39 && back.dot == prefs.dot && back.favoritePets == prefs.favoritePets,
          "restore sound, cursors, favorites");
    check(back.cat == L"Shadow" && back.restoreID == created && back.made().size() == 1 &&
              back.everyone(SCSpeciesRedPanda).empty(),
          "unavailable previous selection uses Shadow, design stays visible");
    back.save();
    back = Prefs::load();
    check(back.restoreID == created && back.libraryReason(L"Jun") == L"Saved design",
          "keep restoration after restart");
    PetDraft pending;
    try {
        exchange::read((examples / L"Acorn.shadowpet").wstring(), SCSpeciesCat);
    } catch (const MissingBody &e) {
        pending = e.draft;
    }
    check(pending.profile.base == L"Jun" && pending.mesh && !pending.pet,
          "missing body retains a validated draft");
    PetDownloads task;
    task.choosePack(s.adjacent());
    task.start({L"Jun"}, true);
    check(awaitPets(task) == L"Jun" && task.issue.empty() && s.ready(L"Jun"),
          "restore missing pet from chosen pack");
    const auto received = exchange::complete(std::move(pending));
    check(received.pet && received.pet->imported && received.profile.base == L"Jun",
          "resume original recipe");
    back.useInstalled(L"Jun");
    check(back.cat == created && back.restoreID.empty() && back.libraryReason(L"Jun") == L"In use" &&
              back.libraryReason(L"Honey") == L"Favorite" && back.protects(L"Biscuit"),
          "guard active, favorite and starter");
    back.save();
    check(Prefs::load().cat == created && back.profile() == profile, "restoration survives relaunch");
    task.start({L"Shadow", L"Jun", L"Honey", L"Stripe"}, false);
    check(awaitPets(task).empty() && s.ready(L"Stripe") && s.ready(L"Honey") && task.issue.empty(),
          "batch keeps selection");
    check(!back.protects(L"Stripe"), "unprotected optional pet");
    s.remove(L"Stripe");
    check(!s.ready(L"Stripe") && !CatFile::named(L"Stripe")->open(), "removed pet is unavailable");
    task.start({L"Timber", L"Boba"}, true);
    task.cancel();
    check(awaitPets(task).empty() && !s.ready(L"Boba"),
          "cancel does not change selection or start next pet");
    back.remove(created);
    back.favoritePets.insert(L"Orson");
    back.cat = L"Orson";
    back.save();
    back = Prefs::load();
    check(back.made().empty() && !back.profile(created).animations,
          "deleted profile cannot resurrect its actions");
    check(back.cat == L"Shadow" && back.restoreID == L"Orson" &&
              back.libraryReason(L"Orson") == L"Favorite" && !back.available(L"Orson"),
          "a missing new favorite keeps its identity and falls back to Shadow");
    task.start({L"Orson"}, true);
    check(awaitPets(task) == L"Orson" && task.issue.empty(), "restore a new favorite offline");
    back.useInstalled(L"Orson");
    back.save();
    back = Prefs::load();
    check(back.cat == L"Orson" && back.restoreID.empty() && back.favoritePets.contains(L"Orson") &&
              back.family() == SCSpeciesBear && back.label(back.cat) == L"Orson · Spectacled bear",
          "new favorite is selectable after recovery and relaunch");
    std::puts("PASS restored custom selection, validated pending import, favorites, protected bodies, "
              "cancellation and settings");
}
void pointers() {
    int frames = 0, variants = 0;
    for (int form = 0; form < 7; ++form)
        for (const auto &color : tipColors) {
            DotStyle s;
            s.apply(color);
            s.decor.shape = TipShape(form);
            auto ordinary = s;
            ordinary.decor = {};
            for (int n : {20, 32, 48, 64, 96}) {
                s.diameter = n == 20 ? 7 : n == 96 ? 18 : 11;
                ordinary.diameter = s.diameter;
                auto normal = Pointer::picture(n, s);
                const int hot = (n / 2 * n + n / 2) * 4;
                check(normal[hot + 3] > 160, "centered visible cursor");
                check(Pointer::picture(n, s, true) == Pointer::picture(n, ordinary, true),
                      "typing keeps clear dot");
                for (auto phase :
                     {TextMouse::Phase::Hover, TextMouse::Phase::Selecting, TextMouse::Phase::Hidden})
                    check(Pointer::picture(n, s, false, phase) ==
                              Pointer::picture(n, ordinary, false, phase),
                          "text role independent");
                for (DWORD role : {32649, 32644, 32645, 32646})
                    check(Pointer::forRole(role, n, s) == Pointer::forRole(role, n, ordinary),
                          "link and sizing roles independent");
                for (auto motion : {TipMotion::Spin, TipMotion::Pulse}) {
                    s.decor.motion = motion;
                    for (double time : {0., 1.24, 3.11}) {
                        auto image = tipPixels(s, n, n / 32., time);
                        check(image[hot + 3] > 125, "turning tip still centered");
                        for (int i = 0; i < n; i++) {
                            if (image[4 * i + 3] || image[4 * (n * (n - 1) + i) + 3] ||
                                image[4 * n * i + 3] || image[4 * (n * i + n - 1) + 3])
                                throw std::runtime_error("cursor tip clipped");
                        }
                        ++frames;
                    }
                }
            }
            for (int motion = 0; motion < 4; ++motion)
                for (int trail = 0; trail < 4; ++trail)
                    for (int click = 0; click < 4; ++click) {
                        s.decor = {TipShape(form), TipMotion(motion), TipTrail(trail), TipClick(click)};
                        CursorEffects fx;
                        for (int i = 0; i < 24; ++i)
                            fx.visit({i * 23., 60}, s, true, i * .04);
                        check((fx.clicks() > 0) == (click > 0) && fx.clicks() <= 9,
                              "bounded click marks");
                        check((fx.tracks() > 0) == (trail > 0) && fx.tracks() <= 12, "bounded tracks");
                        check(fx.visit({4000, 4000}, s, false, 2.5) == s.decor.orbit() && !fx.tracks() &&
                                  !fx.clicks(),
                              "expire without bridging screens");
                        fx.stop();
                        check(!fx.tracks() && !fx.clicks(), "clear on reduced motion");
                        ++variants;
                    }
        }
    std::printf(
        "PASS %d pointer combinations, %d rotating and pulsing cursor rasters, hover and text tools\n",
        variants, frames);
}
void audio() {
    const auto inspect = [](vector<int16_t> data, bool soft) {
        check(!data.empty(), "missing samples");
        balance(data, soft);
        int peak = 0;
        double energy = 0;
        for (double v : data) {
            peak = std::max(peak, int(std::abs(v)));
            energy += v * v;
        }
        check(peak > 0 && peak <= (soft ? 9200 : 12800) &&
                  std::sqrt(energy / data.size()) <= (soft ? 1960.51 : 2530.51),
              "peak and RMS limit");
    };
    for (int i = 1; i < int(Noise::Count); ++i) {
        auto n = Noise(i);
        inspect(Foley::made(n), n == Noise::Paw || n == Noise::Paws || n == Noise::Nibble);
    }
    for (auto a : {L"MEOW", L"PURR"}) {
        auto wav = Voice::wave(Resource::find(a, L"WAVE"));
        inspect(std::move(wav.samples), wstring(a) == L"PURR");
    }
    for (bool call : {false, true})
        inspect(Voice::puppy(call, L"Biscuit", 1).samples, false);
    const int voices[] = {SCVoiceYip,     SCVoiceChuckle, SCVoiceSniff,   SCVoiceThump,
                          SCVoiceTwitter, SCVoiceTrill,   SCVoiceChitter, SCVoicePatter,
                          SCVoiceWhistle, SCVoicePeep,    SCVoiceDook,    SCVoiceRustle,
                          SCVoiceHowl,    SCVoiceHuff,    SCVoiceGrunt,   SCVoiceHum};
    for (int cue : voices)
        for (double speed : {.5, 1., 2.})
            inspect(Voice::wild(cue, L"Honey", speed).samples, false);
    std::set<wstring> calls;
    for (auto f : families)
        check(calls.insert(Marks::call(f)).second, "one speech word per family");
    std::printf("PASS %d sound effects, two waves, two dog calls, sixteen wildlife calls at three "
                "tempos, fourteen bubble words\n",
                int(Noise::Count) - 1);
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    if (argc != 4)
        return 2;
    preloadTestLibrary = false;
    try {
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "initialize COM");
        const fs::path examples = argv[1], clips = argv[2], out = argv[3];
        check(fs::create_directory(out), "new test directory required");
        if (examples == L"--upgrade") {
            upgrades(clips, out);
            CoUninitialize();
            return 0;
        }
        if (examples == L"--lookbook") {
            lookbookFiles(clips, out);
            CoUninitialize();
            return 0;
        }
        catalog(out);
        lookbookFiles(examples / L"Lookbook", out);
        motions();
        animations(examples, clips, out);
        recovery(examples);
        pointers();
        audio();
        CoUninitialize();
        std::printf("PASS %d Grove checks\n", checked);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checked, e.what());
        return 1;
    }
}
