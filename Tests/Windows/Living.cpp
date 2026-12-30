// Explicit isolated test entry points. Never start the overlay, change any
// cursor or consume system-wide input. Only supplied assets and test roots.
#include "Pages.hpp"
#include "LivingScene.hpp"
#include "LivingRenderChecks.hpp"
#include "LivingCursorChecks.hpp"
#include "LivingCreatorChecks.hpp"
#include "LivingRoomChecks.hpp"
#include "LivingSimulation.hpp"
#include "LivingLayerChecks.hpp"
#include "LivingGuestStoreChecks.hpp"
#include <filesystem>
#include <cstdio>

using namespace win;
namespace {
struct LocalPreferences {
    wstring key = L"Software\\ShadowTest-" + updates::freshId();
    HKEY root = nullptr;
    LocalPreferences() {
        DWORD created = 0;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                            KEY_ALL_ACCESS, nullptr, &root, &created) != ERROR_SUCCESS ||
            created != REG_CREATED_NEW_KEY ||
            RegOverridePredefKey(HKEY_CURRENT_USER, root) != ERROR_SUCCESS)
            throw std::runtime_error("Cannot isolate temporary preferences.");
    }
    ~LocalPreferences() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(root);
            RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        }
    }
};
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        if (argc < 3 || argc > 4 || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
            throw std::runtime_error("Supply a test mode and a new empty folder.");
        LocalPreferences prefs;
        const wstring mode = argv[1], folder = argv[2];
        if (!std::filesystem::create_directories(folder))
            throw std::runtime_error("Supply a new test output directory.");
        auto studio = Studio::open();
        if (!studio)
            throw std::runtime_error("Cannot start Direct3D.");
        if (mode == L"--render")
            livingRenderChecks(*studio, folder);
        else if (mode == L"--room")
            living_tests::ui(*studio, folder, argc == 4 ? argv[3] : L"Art/Creator");
        else if (mode == L"--scene")
            living_tests::simulate();
        else if (mode == L"--bench")
            living_tests::layers(*studio, folder);
        else if (mode == L"--boxes")
            living_tests::boxChecks(*studio, folder);
        else if (mode == L"--roster" && argc == 4) {
            living_tests::roster(folder, argv[3], prefs.root);
            livingGuestStoreChecks(folder, argv[3]);
        }
        else if (mode == L"--cursor")
            livingCursorChecks(*studio, folder);
        else if (mode == L"--creator")
            livingCreatorChecks(*studio, folder, prefs.root);
        else
            throw std::runtime_error("Unknown Living test.");
        studio.reset();
        CoUninitialize();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
