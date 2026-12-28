// Build this same test against 0.4.0 (43) and the new client. Put the 43
// build beside Profiles.exe as LegacyProfiles.exe. Only an isolated test
// key is shared, with no window, tray, mouse, model directory or live profile.
#include "Prefs.hpp"
#include "../Version.h"
#include <cstdio>
#include <stdexcept>

using namespace win;
namespace {
void require(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
constexpr wchar_t prefix[] = L"Software\\ShadowTests-Profile-";
constexpr wchar_t mixed[] = L"custom-00000000-0000-4000-8000-000000000001";
constexpr wchar_t added[] = L"custom-00000000-0000-4000-8000-000000000002";

struct Library {
    HKEY key = nullptr;
    wstring path;
    bool created = false;
    void redirect() {
        require(RegOverridePredefKey(HKEY_CURRENT_USER, key) == ERROR_SUCCESS, "cannot isolate library");
    }
    ~Library() {
        if (key && RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(key);
            if (created)
                RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
        }
    }
};

#if SHADOW_BUILD == 43
void edit(Library &lib, const wstring &id) {
    require(id.size() == 43 && id.starts_with(L"custom-") &&
            id.find_first_not_of(L"0123456789abcdefABCDEF-", 7) == wstring::npos, "invalid test ID");
    lib.path = prefix + id;
    require(RegOpenKeyExW(HKEY_CURRENT_USER, lib.path.c_str(), 0, KEY_ALL_ACCESS, &lib.key) == ERROR_SUCCESS, "missing test key");
    lib.redirect();
    auto legacy = Prefs::load();
    require(CatFile::all().size() == 44 && legacy.profile(mixed).base == L"Shadow" && !legacy.profile(mixed).movement,
            "legacy family fallback");
    require(legacy.called(L"Miso") == L"Original", "ordinary profile missing in 43");
    auto favorite = legacy.profile(L"Miso");
    favorite.nickname = L"Edited in 43";
    favorite.finish.eyes = 0x49a28c;
    legacy.keep(L"Miso", favorite);
    legacy.choose(L"Miso");
    legacy.save();
    require(Prefs::load().called() == favorite.nickname, "legacy change not saved");
}
#else
void roundTrip(Library &lib) {
    const auto id = Prefs::newId();
    lib.path = prefix + id;
    DWORD created = 0;
    require(RegCreateKeyExW(HKEY_CURRENT_USER, lib.path.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS,
                            nullptr, &lib.key, &created) == ERROR_SUCCESS && created == REG_CREATED_NEW_KEY, "test key collision");
    lib.created = true;
    lib.redirect();
    auto prefs = Prefs::load();
    require(prefs.pets.empty(), "test library was not empty");
    Profile cat, otter, classic;
    cat.nickname = L"Tide";
    cat.base = L"Shadow";
    cat.movement = SCSpeciesOtter;
    cat.made = 43;
    cat.finish.coat = 0x203456;
    cat.motion = mellow;
    otter.base = L"Kelp";
    otter.made = 44;
    for (int n = 0; n < 18; ++n)
        otter.nickname += L"\U0001f469\U0001f3fd\u200d\U0001f680";
    otter.finish.wearMeme(costume(L"spa"));
    classic.nickname = L"Original";
    prefs.keep(mixed, cat);
    prefs.keep(added, otter);
    prefs.keep(L"Miso", classic);
    prefs.choose(added);
    prefs.choose(mixed);
    prefs.save();
    const auto before = Prefs::load();
    require(before.profile(mixed) == cat && before.profile(added) == otter, "new profiles failed initial read");
    const auto old = folderOf(thisFile()) + L"LegacyProfiles.exe";
    auto command = L"\"" + old + L"\" " + id;
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    require(CreateProcessW(old.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &process),
            "cannot launch old test client");
    CloseHandle(process.hThread);
    DWORD status = 1;
    const bool done = WaitForSingleObject(process.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &status);
    CloseHandle(process.hProcess);
    require(done && status == 0, "legacy edit failed");
    auto after = Prefs::load();
    require(after.profile(mixed) == cat && after.profile(added) == otter && after.lastPet[SCSpeciesOtter] == added,
            "profile lost when old client edited its favorite");
    require(after.called() == L"Edited in 43" && after.profile().finish.eyes == 0x49a28c, "new client missed older edit");
    after.choose(mixed);
    require(after.family() == SCSpeciesCat && after.movement() == SCSpeciesOtter, "lost otter motion");
    after.chooseKind(SCSpeciesOtter);
    require(after.cat == added && after.called() == otter.nickname, "lost long name or last otter");
    after.save();
    require(Prefs::load().profile(mixed) == cat, "mixed design lost on subsequent save");
}
#endif
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        Library lib;
#if SHADOW_BUILD == 43
        if (argc != 2) return 2;
        edit(lib, argv[1]);
#else
        if (argc != 1) return 2;
        (void)argv;
        roundTrip(lib);
        std::printf("PASS %d -> 43 -> %d. Cat with otter motion, 18 joined emoji, new otter, costume and legacy favorite edit survived.\n",
                    SHADOW_BUILD, SHADOW_BUILD);
#endif
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL %s\n", error.what());
        return 1;
    }
    return 0;
}
