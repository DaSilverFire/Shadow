// Build the same driver with each archived reader, then place Reader43.exe,
// Reader52.exe and Reader54.exe beside this test. It uses only its own
// redirected HKCU subkey. No installed pet, window, sound or pointer.
#include "Prefs.hpp"
#include "../Version.h"
#include <cstdio>
#include <stdexcept>

using namespace win;
namespace {
void need(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}
constexpr wchar_t root[] = L"Software\\ShadowTests-Outfits-";
constexpr wchar_t custom[] = L"custom-00000000-0000-4000-8000-000000000001";
struct Library {
    HKEY key = nullptr;
    wstring path;
    bool owner = false;
    void open(const wstring &id, bool create) {
        need(id.size() == 43 && id.starts_with(L"custom-") &&
             id.find_first_not_of(L"0123456789abcdefABCDEF-", 7) == wstring::npos, "bad test ID");
        path = root + id;
        if (create) {
            DWORD result = 0;
            need(RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key,
                                 &result) == ERROR_SUCCESS && result == REG_CREATED_NEW_KEY, "disposable key collision");
            owner = true;
        } else {
            need(RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_ALL_ACCESS, &key) == ERROR_SUCCESS, "missing test library");
        }
        need(RegOverridePredefKey(HKEY_CURRENT_USER, key) == ERROR_SUCCESS, "isolate test registry");
    }
    ~Library() {
        if (key && RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(key);
            if (owner) RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
        }
    }
};
struct Mix { const wchar_t *pet, *head, *jacket; };
constexpr Mix looks[] = {{L"Shadow", L"cheer", L"bongo"}, {L"Biscuit", L"fetch", L"fine"},
                         {L"Ember", L"dive", L"sing"}, {L"Clover", L"moon", L"tax"},
                         {L"Jun", L"fierce", L"lantern"}, {L"Bandit", L"suds", L"heist"},
                         {L"Brook", L"spa", L"diver"}, {L"Noodle", L"twist", L"disco"}};
#if SHADOW_BUILD >= 54
Profile example(const Mix &look) {
    Profile p;
    p.nickname = L"Sample";
    p.finish.hat = Hat::crown;
    p.finish.clothes = Clothes::knit;
    p.finish.clothDye = 0x237971;
    p.face = {5, 4, 3, 2};
    need(p.finish.equip(SCSetHead, costume(look.head)) && p.finish.equip(SCSetClothes, costume(look.jacket)),
         "bad test outfit");
    p.finish.ownMemeCoat = p.finish.regularReaction = true;
    return p;
}
#endif
#if SHADOW_BUILD <= 54
void legacy(const wstring &op) {
    auto p = Prefs::load();
#if SHADOW_BUILD == 54
    if (op == L"seed") {
        need(p.pets.empty(), "nonempty test library");
        for (const auto &mix : looks) p.keep(mix.pet, example(mix));
        auto made = example(looks[0]);
        made.base = L"Shadow";
        made.made = 947;
        made.finish.equip(SCSetClothes, costume(L"cheer"));
        p.keep(custom, made);
        Profile plain;
        plain.finish.equip(SCSetHead, costume(L"cheer"));
        plain.face = {9, 8, 7};
        p.keep(L"Latte", plain);
        p.choose(L"Shadow");
    } else if (op == L"edit") {
        for (const auto &mix : looks) {
            auto current = p.profile(mix.pet);
            need(current.finish == example(mix).finish, "54 could not read repaired inline pieces");
        }
        auto changed = p.profile(L"Shadow");
        changed.finish.equip(SCSetClothes, nullptr);
        p.keep(L"Shadow", changed);
        auto clear = p.profile(L"Ember");
        clear.finish.wearMeme(nullptr);
        p.keep(L"Ember", clear);
        p.remove(custom);
    } else throw std::runtime_error("bad build 54 operation");
#else
    need(op == L"rename" || op == L"replace", "bad old operation");
    if (op == L"rename") {
        const size_t count = SHADOW_BUILD == 43 ? 6 : 8;
        for (size_t i = 0; i < count; ++i) {
            auto current = p.profile(looks[i].pet);
            need(current.finish.clothes == Clothes::knit && !current.finish.meme, "legacy regular clothes");
            current.nickname = L"Renamed " + std::to_wstring(SHADOW_BUILD);
            p.keep(looks[i].pet, current);
        }
        auto named = p.profile(L"Latte");
        named.nickname = L"Plain " + std::to_wstring(SHADOW_BUILD);
        p.keep(L"Latte", named);
        auto made = p.profile(custom);
        made.motion = SHADOW_BUILD == 43 ? mellow : playful;
        p.keep(custom, made);
    } else {
        auto cat = p.profile(L"Shadow");
        cat.nickname = L"Latest";
        p.keep(L"Shadow", cat);
        auto dog = p.profile(L"Biscuit");
        dog.nickname = L"New jacket";
        dog.finish.clothes = Clothes::stars;
        p.keep(L"Biscuit", dog);
        auto rabbit = p.profile(L"Clover");
        rabbit.finish.wearMeme(costume(L"magic"));
        p.keep(L"Clover", rabbit);
    }
#endif
    p.save();
}
#else
void compare() {
    Library lib;
    const auto id = Prefs::newId();
    lib.open(id, true);
    const auto run = [&](int build, const wchar_t *op) {
        const auto reader = folderOf(thisFile()) + L"Reader" + std::to_wstring(build) + L".exe";
        auto args = L"\"" + reader + L"\" " + id + L" " + op;
        STARTUPINFOW start{};
        start.cb = sizeof start;
        PROCESS_INFORMATION child{};
        need(CreateProcessW(reader.c_str(), args.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                            &start, &child), "start isolated reader");
        CloseHandle(child.hThread);
        DWORD code = 1;
        const auto done = WaitForSingleObject(child.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess, &code);
        CloseHandle(child.hProcess);
        need(done && code == 0, "old reader failed");
    };
    run(54, L"seed");
    const auto first = Prefs::load(); // initial protection without saving
    need(first.pets.size() == 10 && first.profile().finish == example(looks[0]).finish, "54 migration");
    for (int build : {43, 52}) {
        run(build, L"rename");
        const auto next = Prefs::load();
        const size_t count = build == 43 ? 6 : 8;
        for (size_t i = 0; i < std::size(looks); ++i) {
            auto wanted = example(looks[i]);
            if (i < count) wanted.nickname = L"Renamed " + std::to_wstring(build);
            auto &actual = next.profile(looks[i].pet);
            need(actual == wanted && actual.face == wanted.face, "changed name lost a mix, flags or face");
        }
        const auto &made = next.profile(custom);
        need(made.finish == first.profile(custom).finish && made.motion == (build == 43 ? mellow : playful) &&
                 made.finish.setAction() == SCFlourishCheer, "custom motion edit lost a complete set");
        const auto &plain = next.profile(L"Latte");
        need(plain.finish == first.profile(L"Latte").finish && plain.face == first.profile(L"Latte").face,
             "empty ordinary wardrobe lost its mixed pieces");
        need(next.mode() == first.mode() && next.dot == first.dot && next.sight.roam == first.sight.roam, "unrelated settings");
        std::printf("PASS %d edited %d original pets and one custom pet. Names, motion, mixed pieces, flags and faces survived.\n",
                    build, int(count + 1));
    }
    run(54, L"edit");
    auto edit = Prefs::load();
    need(!edit.pets.count(custom) && !edit.profile(L"Ember").finish.hasSet(), "legacy removal or deletion ignored");
    auto latest = edit.profile(L"Shadow").finish;
    need(latest.pieces[SCSetHead] == SCFlourishCheer && !latest.pieces[SCSetClothes], "partial slot removal");
    run(52, L"replace");
    const auto final = Prefs::load();
    need(final.profile(L"Shadow").finish == latest && final.called(L"Shadow") == L"Latest", "stale older snapshot");
    const auto &dog = final.profile(L"Biscuit");
    need(!dog.finish.hasSet() && dog.finish.clothes == Clothes::stars, "new regular clothing lost");
    need(final.profile(L"Clover").finish.meme == SCFlourishMagic, "new preset lost");
    need(!final.profile(L"Ember").finish.hasSet() && !final.pets.count(custom), "deleted outfit or pet returned");
    std::printf("PASS 54 -> %d -> 43 -> %d -> 52 -> %d -> 54 -> %d -> 52 -> %d. Clear, removal, replacement, deletion and repeat recovery passed.\n",
                SHADOW_BUILD, SHADOW_BUILD, SHADOW_BUILD, SHADOW_BUILD, SHADOW_BUILD);
}
#endif
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
#if SHADOW_BUILD <= 54
        if (argc != 3) return 2;
        Library lib;
        lib.open(argv[1], false);
        legacy(argv[2]);
#else
        if (argc != 1) return 2;
        (void)argv;
        compare();
#endif
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %d %s\n", SHADOW_BUILD, e.what());
        return 1;
    }
}
