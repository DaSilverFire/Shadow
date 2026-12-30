// Installer integration tests are deliberately restricted to a fresh
// Wine prefix containing the fixture marker. Never run on the real PC.
#include "../../Windows/Setup/UserLinks.hpp"
#include <msi.h>
#include <cstdio>
#include <stdexcept>
using namespace shadowSetup;
int wmain(int argc, wchar_t **argv) {
    if (argc != 4 || !GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") ||
        !plain(L"C:\\ShadowSetupDisposable.118", false) || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 2;
    try {
        const auto check = [](bool ok, const char *why) { if (!ok) throw std::runtime_error(why); };
        auto item = UserLinks::current(L"Shadow", L"Shadow.exe");
        check(local(item.program) && local(item.start) && local(item.login), "non-local shell path");
        const std::wstring op = argv[1];
        const bool installed = op != L"--removed";
        check((MsiQueryProductStateW(argv[2]) == INSTALLSTATE_DEFAULT) == installed, "product detection");
        check(plain(item.program, false) == installed && plain(item.start, false) == installed, "app and menu registration");
        if (installed) {
            wchar_t v[64] = {};
            DWORD size = 64;
            check(MsiGetProductInfoW(argv[2], INSTALLPROPERTY_VERSIONSTRING, v, &size) == ERROR_SUCCESS &&
                  std::wstring(v) == argv[3], "registered version");
            check(Link{}.matches(item.start, item.program, L""), "Start link target and arguments");
            if (op == L"--login-on") {
                check(item.status() == UserLinks::Status::Owned, "preserve sign-in");
            } else {
                check(op == L"--check" && item.status() == UserLinks::Status::Missing, "default login off");
                check(item.setLogin(true) && item.status() == UserLinks::Status::Owned, "opt in");
                check(item.setLogin(true) && item.setLogin(false) && item.status() == UserLinks::Status::Missing, "opt out");
                check(Link{}.write(item.login, item.program, L"--different", L"Foreign shortcut"), "foreign fixture");
                check(!item.setLogin(true) && !item.setLogin(false) && Link{}.matches(item.login, item.program, L"--different"),
                      "preserve conflicting login shortcut");
                check(DeleteFileW(item.login.c_str()) && item.setLogin(true), "prepare uninstall test");
            }
        } else check(item.status() == UserLinks::Status::Missing, "login removed");
        std::puts("PASS per-user package registration, start shortcut, opt-in tray login and ownership");
    } catch (const std::exception &e) {
        std::printf("FAIL %s (OS %lu)\n", e.what(), (unsigned long)GetLastError());
        return 1;
    }
    CoUninitialize();
    return 0;
}
