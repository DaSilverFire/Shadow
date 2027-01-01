// Compile this same driver with 0.4.2 build 56 and the candidate. The only
// cross-process state is a newly created, redirected HKCU test subkey.
#include "Prefs.hpp"
#include "../Version.h"
#include <cstdio>
#include <stdexcept>

#if SHADOW_BUILD > 56
#include "PetSupply.hpp"
namespace win {
extern bool preloadTestLibrary;
}
#endif

using namespace win;
namespace {
constexpr wchar_t prefix[] = L"Software\\ShadowTests-Grove-";
constexpr wchar_t design[] = L"custom-10000000-0000-4000-8000-000000000001";
constexpr wchar_t optional[] = L"custom-10000000-0000-4000-8000-000000000002";
constexpr wchar_t recent[] = L"custom-10000000-0000-4000-8000-000000000003";
void need(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
struct Library {
    HKEY base = nullptr;
    wstring path;
    bool owner = false;
    explicit Library(const wstring &id, bool fresh) {
        need(id.starts_with(L"custom-") && id.size() == 43 &&
                 id.find_first_not_of(L"0123456789ABCDEFabcdef-", 7) == wstring::npos,
             "expected temporary library");
        path = prefix + id;
        if (fresh) {
            DWORD newKey = 0;
            need(RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                                 &base, &newKey) == ERROR_SUCCESS &&
                     newKey == REG_CREATED_NEW_KEY,
                 "new registry");
            owner = true;
        } else
            need(RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_ALL_ACCESS, &base) ==
                     ERROR_SUCCESS,
                 "existing registry");
        need(RegOverridePredefKey(HKEY_CURRENT_USER, base) == ERROR_SUCCESS, "isolated registry");
    }
    ~Library() {
        if (base && RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(base);
            if (owner)
                RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
        }
    }
};
#if SHADOW_BUILD >= 142
#include "GalaCompat.hpp"
#endif
#if SHADOW_BUILD == 56
void older(const wstring &id, const wstring &operation) {
    Library registry(id, false);
    auto prefs = Prefs::load();
    need(CatFile::all().size() == 56, "expected 0.4.2 resource set");
    if (operation == L"seed") {
        need(prefs.pets.empty(), "new test library");
        Profile old;
        old.base = L"Ember";
        old.nickname = L"Tangerine";
        old.made = 325;
        old.finish.equip(SCSetHead, costume(L"leaves"));
        old.finish.equip(SCSetClothes, costume(L"phone"));
        prefs.keep(optional, old);
        prefs.choose(optional);
    } else if (operation == L"edit") {
        auto owned = prefs.profile(design);
        need(owned.nickname == L"Peanut" && owned.base == L"Shadow" && !owned.movement &&
                 !owned.finish.hasSet() && owned.finish.hat == Hat::crown,
             "compatible view of 0.4.3 layers");
        owned.nickname = L"Peanut II";
        owned.motion = mellow;
        prefs.keep(design, owned);
        auto other = prefs.profile(L"Biscuit");
        other.nickname = L"Biscuits";
        other.finish.wearMeme(costume(SCFlourishWow));
        prefs.keep(L"Biscuit", other);
        prefs.choose(design);
    } else if (operation == L"remove") {
        prefs.remove(design);
    } else
        throw std::runtime_error("unknown test");
    prefs.save();
}
#else
void newer() {
    const auto id = Prefs::newId();
    Library registry(id, true);
    auto old = [&](const wchar_t *action) {
        const auto file = folderOf(thisFile()) + L"Reader56.exe";
        auto command = L"\"" + file + L"\" " + id + L" " + action;
        STARTUPINFOW info{sizeof info};
        PROCESS_INFORMATION proc{};
        need(CreateProcessW(file.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                            nullptr, nullptr, &info, &proc),
             "launch private build 56 reader");
        CloseHandle(proc.hThread);
        DWORD code = 1;
        const auto done = WaitForSingleObject(proc.hProcess, 180000) == WAIT_OBJECT_0 &&
                          GetExitCodeProcess(proc.hProcess, &code);
        CloseHandle(proc.hProcess);
        need(done && code == 0, "build 56 reader");
    };
    old(L"seed");
    auto prefs = Prefs::load();
    need(prefs.cat == L"Shadow" && prefs.restoreID == optional &&
             prefs.profile(optional).finish.pieces[SCSetHead] == SCFlourishLeaves &&
             prefs.profile(optional).finish.pieces[SCSetClothes] == SCFlourishPhone,
         "old optional selection and mix");
    auto &s = PetSupply::shared();
    updates::Work work;
    s.install(L"Ember", s.slice(L"Ember", s.adjacent()), work);
    prefs.useInstalled(L"Ember");
    need(prefs.cat == optional && prefs.called() == L"Tangerine" && prefs.restoreID.empty(),
         "restore the original choice");
    Profile made;
    made.base = L"Shadow";
    made.nickname = L"Peanut";
    made.made = 700;
    made.movement = SCSpeciesSquirrel;
    made.finish.hat = Hat::crown;
    made.finish.equip(SCSetHead, costume(L"scholar"));
    made.finish.equip(SCSetClothes, costume(L"cheer"));
    made.face = {1, 3, 5, 7};
    PoseBook book;
    book.example(0);
    book.example(3);
    made.animations = checkedActions(book.takes);
    prefs.keep(design, made);
    auto bear = made;
    bear.base = L"Honey";
    bear.movement.reset();
    bear.finish.wearMeme(costume(L"snug"));
    prefs.keep(recent, bear);
    auto biscuit = made;
    biscuit.base.clear();
    biscuit.made = 0;
    biscuit.movement.reset();
    biscuit.finish.wearMeme(costume(L"ranger"));
    prefs.keep(L"Biscuit", biscuit);
    prefs.favoritePets = {L"Honey", L"Ember"};
    prefs.dot.decor = {TipShape::Bloom, TipMotion::Orbit, TipTrail::Comet, TipClick::Hearts};
    prefs.effectsVolume = .36;
    prefs.choose(design);
    prefs.save();
    old(L"edit");
    auto edited = Prefs::load();
    made.nickname = L"Peanut II";
    made.motion = mellow;
    need(edited.profile() == made && edited.profile().face == made.face,
         "name and speed edited in 56 retain movement, set pieces and both takes");
    need(edited.profile(recent) == bear && edited.profile(recent).face == bear.face,
         "unrelated new species untouched");
    need(edited.profile(L"Biscuit").finish.meme == SCFlourishWow &&
             edited.called(L"Biscuit") == L"Biscuits" &&
             sameActions(edited.profile(L"Biscuit").animations, made.animations),
         "explicit old clothing change wins while preserving takes");
    need(edited.favoritePets == prefs.favoritePets && edited.dot == prefs.dot &&
             edited.effectsVolume == .36,
         "favorite, cursor and sound settings");
    old(L"remove");
    auto final = Prefs::load();
    need(!final.pets.contains(design) && final.profile(recent) == bear, "removed pet stays removed");
    Profile reuse;
    reuse.base = L"Shadow";
    reuse.nickname = L"Replacement";
    reuse.made = 710;
    final.keep(design, reuse);
    final.save();
    need(Prefs::load().profile(design) == reuse, "new design never inherits the retired animation");
    std::puts("PASS 56 -> 0.4.3 -> 56 -> 0.4.3 -> 56 -> 0.4.3, optional recovery, two animations, new "
              "species, edits and delete");
}
#endif
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
#if SHADOW_BUILD == 56
        need(argc == 3, "reader arguments");
        older(argv[1], argv[2]);
#else
#if SHADOW_BUILD >= 142
        if (argc >= 2 && wstring(argv[1]) == L"--gala") {
            preloadTestLibrary = false;
#ifdef SHADOW_GALA_READER
            need(argc == 3, "Gala reader arguments");
            oldGala(argv[2]);
#else
            need(argc == 2, "Gala driver arguments");
            galaBridge();
#endif
            return 0;
        }
#endif
        (void)argv;
        need(argc == 1, "driver arguments");
        preloadTestLibrary = false;
        newer();
#endif
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED in %d: %s\n", SHADOW_BUILD, e.what());
        return 1;
    }
}
