// Run only in a disposable Windows profile. The caller must name an empty
// preview root below LocalAppData. The regular Shadow data is never opened.
#include "Front.hpp"
#include "ProfileRoot.hpp"
#include <shlobj.h>
#ifndef SHADOW_ROOM_PREVIEW
#error Preview profile test requires isolated objects
#endif
using namespace win;
namespace {
using updates::Path;
using updates::require;

struct ScratchKey {
    wstring test = L"Software\\RoomTest-" + updates::freshId();
    HKEY root = nullptr;
    ScratchKey() {
        DWORD created = 0;
        require(RegCreateKeyExW(HKEY_CURRENT_USER, test.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                                &root, &created) == ERROR_SUCCESS &&
                    created == REG_CREATED_NEW_KEY,
                "create test registry");
        require(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS,
                "test registry redirect");
    }
    ~ScratchKey() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(root);
            RegDeleteTreeW(HKEY_CURRENT_USER, test.c_str());
        }
    }
};

void run(const Path &root, const Path &sample) {
    ScratchKey key;
    constexpr auto sentinel = L"Software\\ShadowCat\\Companion";
    constexpr auto preview = L"Software\\ShadowCat\\RoomPreview044";
    PWSTR app = nullptr;
    require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &app)), "local profile");
    const auto expected = Path(app) / L"Shadow Room Preview 0.4.4";
    CoTaskMemFree(app);
    require(root == expected && !updates::fs::exists(root), "use a fresh preview profile");
    const DWORD previousSize = 58;
    require(RegSetKeyValueW(HKEY_CURRENT_USER, sentinel, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS,
            "seed regular settings");
    Prefs p = Prefs::load();
    require(p.size != previousSize && p.cat == L"Shadow" && !p.sound,
            "preview starts with independent defaults");
    p.size = 84;
    p.playScene = 2;
    p.favoritePets.insert(L"Honey");
    p.choose(L"Biscuit");
    Profile custom;
    custom.nickname = L"Cinnamon";
    custom.base = L"Biscuit";
    custom.made = 300;
    const auto pet = Prefs::newId();
    p.keep(pet, custom);
    p.choose(pet);
    p.save();
    const auto readSize = [](const wchar_t *name) {
        DWORD value = 0, n = sizeof value;
        require(RegGetValueW(HKEY_CURRENT_USER, name, L"Size", RRF_RT_REG_DWORD, nullptr, &value, &n) ==
                    ERROR_SUCCESS,
                "read saved size");
        return value;
    };
    require(readSize(preview) == 84 && readSize(sentinel) == previousSize, "separate size");
    HKEY normal = nullptr;
    require(RegOpenKeyExW(HKEY_CURRENT_USER, sentinel, 0, KEY_READ, &normal) == ERROR_SUCCESS);
    DWORD children = 0, values = 0;
    const auto info = RegQueryInfoKeyW(normal, nullptr, nullptr, nullptr, &children, nullptr, nullptr,
                                       &values, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(normal);
    require(info == ERROR_SUCCESS && children == 0 && values == 1, "the regular hive is unchanged");
    const auto again = Prefs::load();
    require(again.size == 84 && again.playScene == 2 && again.cat == pet &&
                again.called() == L"Cinnamon" && again.favoritePets.contains(L"Honey"),
            "reopen preview settings");
    auto &supply = PetSupply::shared();
    const auto file = supply.adjacent();
    require(!file.empty() && !supply.ready(L"Jun"), "starter and local pack");
    supply.install(L"Jun", supply.slice(L"Jun", file), updates::Work{});
    require(supply.ready(L"Jun") && updates::isPlain(root / L"Companions" / L"Jun.cat", false),
            "preview library location");
    const auto model = exchange::read(sample.wstring(), SCSpeciesCat);
    require(bool(model.mesh), "imported sample");
    const auto id = Prefs::newId();
    exchange::store(id, model.mesh);
    require(updates::isPlain(root / L"Models" / (id.substr(7) + L".mesh"), false) &&
                bool(exchange::stored(id)),
            "preview model location");
    std::puts("PASS independent registry and LocalAppData folders, regular hive unchanged, saved "
              "design, favorite and scene reopened, verified Jun and Acorn in the preview only.");
}
} // namespace

namespace win {
// Exercise the window procedure and swap chains without showing or activating
// either surface. All input is sent directly to these private, hidden windows.
struct PreviewWindowTests {
    static void run() {
        ScratchKey isolate;
        Prefs prefs;
        int changed = 0;
        Front f(prefs, {[&] { ++changed; }, [] {}, [] {}, nullptr});
        require(f.wake(), "preview studio");
        f.makeWindow();
        f.makePanel();
        require(f.window.handle && f.panel.handle && !f.desktop && !f.program.updates,
                "independent preview surfaces");
        f.pages->ui.reduced = true;
        const auto paint = [&](Front::Pane &p) {
            require(!IsWindowVisible(p.handle), "hidden test surface");
            const auto before = f.pictures;
            f.paint(p, true);
            require(bool(p.chain), "create window swap chain");
            require(bool(p.canvas), "wrap window surface");
            require(f.pictures == before + 1 && f.pages && f.pages->isFine(), "draw inside a window");
            if (f.setAccess->window != p.handle || f.setAccess->items.empty()) {
                std::fprintf(stderr, "Frame %llu, page %d, draft %d, controls %zu, access %zu\n",
                             static_cast<unsigned long long>(f.pictures), int(f.pages->page),
                             f.pages->isCustomizing(), f.pages->ui.controls.size(),
                             f.setAccess->items.size());
                throw std::runtime_error("accessibility tree");
            }
        };
        const auto press = [&](Front::Pane &p, Id control) {
            require(f.pages->ui.assist(control, true), "accessible command");
            paint(p);
            paint(p);
        };
        auto &window = f.window;
        auto &panel = f.panel;
        paint(window);
        press(window, id("pause"));
        require(!prefs.enabled && changed, "pause the preview");
        press(window, id("pause"));
        require(prefs.enabled, "resume the preview");
        f.pages->customize(true);
        paint(window);
        press(window, id("rename pet"));
        for (const wchar_t c : wstring(L"River")) {
            SendMessageW(window.handle, WM_CHAR, c, 0);
            paint(window);
        }
        SendMessageW(window.handle, WM_KEYDOWN, VK_RETURN, 0);
        paint(window);
        require(f.pages->isCustomizing() && f.pages->portable().profile.nickname == L"River",
                "typed a draft through the window");
        SendMessageW(window.handle, WM_SIZE, SIZE_MINIMIZED, 0);
        f.closedAt = now() - 120;
        const auto still = f.pictures;
        for (int i = 0; i < 20; ++i)
            require(f.tick() > 1000, "no minimized draw deadline");
        require(f.pictures == still && f.pages && f.pages->isCustomizing() &&
                    f.pages->portable().profile.nickname == L"River",
                "suspended window retains its draft past the idle threshold");
        SendMessageW(window.handle, WM_SIZE, SIZE_RESTORED, 0);
        paint(window);
        SendMessageW(window.handle, WM_KEYDOWN, VK_ESCAPE, 0);
        // Closing an editor invalidates its controls and requests the Pets page immediately.
        f.paint(window, true);
        require(f.pages && !f.pages->isCustomizing() && f.pages->ui.wait == 0 &&
                    !f.pages->ui.assist(id("rename pet"), false),
                "discarded controls are no longer actionable");
        paint(window);
        require(!f.pages->isCustomizing() && prefs.called() == L"Shadow", "cancel restored draft");
        for (const auto destination : {Page::Cats, Page::Settings, Page::Play}) {
            f.pages->turn(destination);
            f.page = destination;
            f.hang();
            paint(panel);
            paint(window);
        }
        f.shown(window, false);
        DestroyWindow(std::exchange(window.handle, nullptr));
        f.closedAt = now() - 61;
        f.tick();
        require(!f.pages && !f.studio, "closed window releases the render device");
        std::printf("PASS %llu hidden paints, two swap chains, accessibility, Pause and Resume, "
                    "window input, retained draft, no hidden draws and release after close.\n",
                    static_cast<unsigned long long>(f.pictures));
    }
};
} // namespace win

int wmain(int n, wchar_t **args) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        if (n == 2 && wstring(args[1]) == L"--windows")
            PreviewWindowTests::run();
        else if (n == 3)
            run(args[1], args[2]);
        else
            return 2;
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED %s\n", e.what());
        return 1;
    }
}
