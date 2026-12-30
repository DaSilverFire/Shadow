#include "Install.hpp"
#include <commctrl.h>
#include <shellapi.h>

namespace {
using namespace shadowSetup;
bool confirm(HINSTANCE instance, const Installation &target, bool &signIn) {
    const auto action = target.sameBuild ? L"Repair" : target.registered ? L"Update" : L"Install";
    const auto heading = wstring(action) + L" " + title + L"?";
    const auto body = wstring(L"Version ") + version + L"  ·  Windows x64\n\n"
        L"Find Shadow in Start after setup. Only your Windows account will use this copy. "
        L"Your pets, sounds and settings stay in their own folder.\n\n" +
        (preview ? L"This private preview leaves the regular Shadow app in place. Desktop mode starts off.\n\n" : L"") +
        target.links.program.parent_path().wstring();
    const TASKDIALOG_BUTTON buttons[]{{IDOK, action}, {IDCANCEL, L"Cancel"}};
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof config;
    config.hInstance = instance;
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    if (target.login) config.dwFlags |= TDF_VERIFICATION_FLAG_CHECKED;
    config.pszMainIcon = MAKEINTRESOURCEW(1);
    config.pszWindowTitle = L"Shadow Setup";
    config.pszMainInstruction = heading.c_str();
    config.pszContent = body.c_str();
    config.pszVerificationText = L"Open quietly in the tray when I sign in";
    config.cButtons = 2;
    config.pButtons = buttons;
    config.nDefaultButton = IDOK;
    BOOL checked = target.login;
    int actionId = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&config, &actionId, nullptr, &checked)))
        throw Problem{L"Couldn’t display the Setup window."};
    signIn = checked != FALSE;
    return actionId == IDOK;
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int) {
    using namespace shadowSetup;
    const bool checkOnly = !std::wcscmp(command, L"--verify-only");
    const bool dry = !preview && !std::wcscmp(command, L"--check-target");
    const bool quiet = !preview && !std::wcscmp(command, L"--install-quiet");
    const bool interactive = !*command;
    if (!checkOnly && !dry && !quiet && !interactive) return 2;
    if (FAILED(OleInitialize(nullptr))) return 1;
    int code = 0;
    try {
        if (checkOnly) {
            Embedded verify(instance);
        } else if (dry || quiet) {
            // Explicit unattended deployment keeps the user's existing
            // login choice. Never launch the app or prompt for a restart.
            Embedded payload(instance);
            Installation target;
            target.preflight();
            if (quiet && target.install(payload, target.login, false) != Installation::Result::Installed)
                code = 1;
        } else {
            Installation target;
            target.preflight();
            bool login = false;
            if (confirm(instance, target, login)) {
                const auto result = target.install(Embedded(instance), login, true);
                if (result == Installation::Result::Installed) {
                    const auto msg = wstring(title) + L" is installed.\n\nOpen Start and search for “" +
                                     title + L"”. You can change sign-in later in Settings → Apps.";
                    MessageBoxW(nullptr, msg.c_str(), L"Shadow Setup", MB_OK | MB_ICONINFORMATION);
                } else if (result == Installation::Result::LoginIssue) {
                    MessageBoxW(nullptr, L"Shadow was installed, but the sign-in shortcut couldn’t be changed. "
                                        L"Check Settings → Apps after opening Shadow.", L"Shadow Setup", MB_OK | MB_ICONWARNING);
                }
            }
        }
    } catch (const Problem &error) {
        code = 1;
        if (interactive) MessageBoxW(nullptr, error.text, L"Shadow Setup", MB_OK | MB_ICONERROR);
    } catch (...) {
        code = 1;
        if (interactive) MessageBoxW(nullptr, L"Windows couldn’t complete Setup.", L"Shadow Setup", MB_OK | MB_ICONERROR);
    }
    OleUninitialize();
    return code;
}
