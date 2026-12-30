// Link the real launcher engine and read the final Setup resource without
// invoking the UI. A QA-only test binary refuses to run on real Windows.
#include "../../Windows/Setup/Install.hpp"
#include <cstdio>
using namespace shadowSetup;
int wmain(int argc, wchar_t **argv) {
    if (argc != 3 || !GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") ||
        !plain(L"C:\\ShadowSetupDisposable.118", false) || FAILED(OleInitialize(nullptr)))
        return 2;
    HMODULE source = LoadLibraryExW(argv[2], nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!source) return 3;
    try {
        const Embedded payload(source);
        Installation install;
        wstring mode = argv[1];
        const bool refuse = mode == L"--reject";
        bool rejected = false;
        try {
            install.preflight();
        } catch (const Problem &e) {
            if (!refuse) throw;
            rejected = true;
        }
        if (refuse) {
            require(rejected, L"unsafe change allowed");
            std::puts("PASS conflicting install or downgrade refused before writing");
        } else {
            const bool upgrade = mode == L"--upgrade", repair = mode == L"--repair";
            const bool initial = mode == L"--first" || mode == L"--opt-in";
            require((initial || upgrade || repair) && install.registered == !initial &&
                    install.sameBuild == repair, L"incorrect upgrade detection");
            require(install.login == (repair || upgrade), L"incorrect prior login choice");
            const bool enable = upgrade || mode == L"--opt-in";
            require(install.install(payload, enable, false) == Installation::Result::Installed,
                    L"install or login failed");
            install.preflight();
            require(install.exact() && install.registered && install.sameBuild &&
                    install.login == enable, L"verification after install");
            std::printf("PASS exact Windows package, %zu files, %s, per-user Start shortcut, login %s\n",
                        std::size(files), repair ? "repair" : upgrade ? "upgrade" : "new",
                        install.login ? "on" : "off");
        }
    } catch (const Problem &error) {
        char buf[1024]{};
        WideCharToMultiByte(CP_UTF8, 0, error.text, -1, buf, 1024, nullptr, nullptr);
        std::printf("FAIL %s (OS error %lu)\n", buf, (unsigned long)GetLastError());
        return 1;
    }
    FreeLibrary(source);
    OleUninitialize();
    return 0;
}
