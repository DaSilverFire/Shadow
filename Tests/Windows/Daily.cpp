// Wall-clock test of the production scheduler. Network calls are replaced at
// link time with a private catalogue and the registry points at a fresh key.
#include "UpdatePackage.hpp"
#include <ctime>

namespace win::updates {
std::atomic<int> requests = 0, probes = 0;
std::atomic<bool> permitted = true, simulateOffline = false;
bool unmetered() {
    ++probes;
    return permitted;
}
void get(const string &url, uint64_t, const Work &job, const Sink &write) {
    ++requests;
    require(url == releaseIndex);
    job.check();
    if (simulateOffline)
        throw std::runtime_error("offline fixture");
    constexpr char listing[] =
        R"([{"draft":false,"prerelease":false,"tag_name":"v0.6.0","assets":[{"name":"Shadow-0.6.0-Windows-x64.zip","state":"uploaded"},{"name":"Shadow-Windows.json","state":"uploaded"}]}])";
    write(reinterpret_cast<const uint8_t *>(listing), sizeof listing - 1);
}

namespace {
class Fixture {
    wstring key = L"Software\\ShadowScheduler-" + freshId();
    HKEY root = nullptr;

  public:
    Fixture() {
        DWORD created = 0;
        require(RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                                KEY_ALL_ACCESS, nullptr, &root, &created) == ERROR_SUCCESS &&
                    created == REG_CREATED_NEW_KEY,
                "create test registry");
        require(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS, "isolate test registry");
    }
    ~Fixture() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(root);
            RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        }
    }
};

void exercise() {
    Fixture isolated;
    bool quit = false;
    constexpr auto root = L"Software\\ShadowCat\\Companion\\Updates";
    // RegSetKeyValue creates ordinary subkeys. Windows refuses them under a volatile parent.
    const DWORD value = 0;
    const auto stored =
        RegSetKeyValueW(HKEY_CURRENT_USER, root, L"Test", REG_DWORD, &value, sizeof value);
    require(stored == ERROR_SUCCESS, "fixture must support normal update preference writes");
    const auto begin = now();
    Manager running, busy, metered, disconnected;
    require(running.view().daily && running.view().checked == L"Never" && running.wait() > 40 &&
                running.wait() <= 45,
            "daily initial delay");
    const auto poll = [&](Manager &m, bool safe) {
        m.tick(safe, false, quit);
        require(!quit && m.view().phase != Phase::Downloading && m.view().phase != Phase::Ready &&
                    m.view().phase != Phase::Preparing,
                "a timer cannot download or install");
    };
    const auto drain = [&](Manager &m) {
        const auto until = now() + 8;
        do {
            poll(m, true);
            Sleep(5);
        } while (m.view().busy() && now() < until);
        require(!m.view().busy(), "automatic check deadline");
    };
    while (now() - begin < 44.96) {
        poll(running, true);
        require(!requests && !probes && !running.view().busy(), "early check");
        Sleep(10);
    }
    while (now() - begin < 45.10)
        Sleep(5);
    poll(busy, false);
    require(!busy.view().busy() && !probes && !requests && busy.wait() > 500, "unsafe session deferral");
    permitted = false;
    drain(metered);
    require(!requests && probes == 1 && metered.view().checked == L"Never" && metered.wait() > 500,
            "metered deferral");
    permitted = true;
    simulateOffline = true;
    drain(disconnected);
    require(requests == 1 && probes == 2 && disconnected.view().checked == L"Never" &&
                disconnected.view().phase == Phase::Idle && disconnected.view().message.empty() &&
                disconnected.wait() > 500,
            "offline is quiet and defers without a last-success timestamp");
    simulateOffline = false;
    drain(running);
    const auto elapsed = now() - begin;
    require(requests == 2 && probes == 3 && running.view().phase == Phase::Current &&
                running.view().checked != L"Never",
            "single delayed lookup");
    for (int i = 0; i < 120; ++i)
        poll(running, true);
    require(requests == 2 && running.wait() > 500, "no repeat on subsequent frames");
    uint64_t last = 0;
    DWORD size = sizeof last;
    const auto status =
        RegGetValueW(HKEY_CURRENT_USER, root, L"Last", RRF_RT_REG_QWORD, nullptr, &last, &size);
    require(status == ERROR_SUCCESS && last > 0, "last check registry write");
    Manager reopened;
    require(reopened.wait() > 500 && reopened.view().checked != L"Never",
            "last check survives reopening");
    reopened.perform(Action::Daily);
    require(!reopened.view().daily && reopened.wait() > 1000 && !Manager{}.view().daily, "off persists");
    reopened.perform(Action::Daily);
    require(Manager{}.view().daily && reopened.wait() > 500, "on persists without checking again");
    const DWORD bad = 5;
    require(RegSetKeyValueW(HKEY_CURRENT_USER, root, L"Daily", REG_DWORD, &bad, sizeof bad) ==
            ERROR_SUCCESS);
    require(!Manager{}.view().daily, "invalid preference is not a missing preference");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, root, L"Daily", REG_SZ, L"0", 4) == ERROR_SUCCESS);
    require(!Manager{}.view().daily, "wrongly typed choice stays off");
    std::printf("PASS one successful catalog lookup after %.2f s, no transfer or restart. Offline, busy "
                "and metered "
                "sessions deferred. Saved off, on, last-check time and malformed preferences passed.\n",
                elapsed);
}
} // namespace
} // namespace win::updates

int wmain() {
    try {
        win::updates::exercise();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
