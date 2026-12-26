// Tries the real Shadow.exe from the outside: Drive.exe <step> ...
//   wait:ms  move:x,y,ms  click  right  wheel:n  key  arrow  windows  cover:ms  kill  quit  run:<Shadow.exe>
//   in:x,y,ms   moves to a place in the app's window or panel, in points     press:<virtual key>[,1]   with Control
//   down  up    the left button      tray    as if his head next to the clock had been clicked
//   hit:x,y     what the window says is there: 1 a page, 2 its free top, 8 9 20 the three buttons
//   haul:1      takes a window of its own by the mouse and moves it. With 0 only the mouse goes, as when marking text
//   button:9    presses one of those three. Wine leaves the top of a window to the Mac, so not by mouse
// `arrow` says what Windows' arrow looks like at the moment, `windows` what Shadow has on the
// screen, and `cover` how soon he is on top again when something comes up over him. The steps from
// move to key use SendInput, so only take those where nobody else is working.
#include "../../Windows/App/Base.hpp"
#include <tlhelp32.h>
using namespace win;

static void arrow() {
    ICONINFO i{};
    const HCURSOR c = LoadCursorW(nullptr, IDC_ARROW);
    if (!GetIconInfo(c, &i)) {
        std::printf("arrow: can't be read (%lu)\n", GetLastError());
        return;
    }
    BITMAP b{};
    GetObjectW(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b);
    vector<uint8_t> px(size_t(b.bmWidth) * std::abs(b.bmHeight) * 4);
    BITMAPINFO h{};
    h.bmiHeader.biSize = sizeof h.bmiHeader, h.bmiHeader.biWidth = b.bmWidth, h.bmiHeader.biHeight = -b.bmHeight, h.bmiHeader.biPlanes = 1, h.bmiHeader.biBitCount = 32;
    const HDC dc = GetDC(nullptr);
    if (i.hbmColor)
        GetDIBits(dc, i.hbmColor, 0, UINT(b.bmHeight), px.data(), &h, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    int seen = 0, gold = 0;
    for (size_t k = 0; k + 3 < px.size(); k += 4)
        if (px[k + 3] > 128) {
            seen++;
            gold += px[k + 2] > 220 && px[k + 1] > 150 && px[k + 1] < 210 && px[k] < 110;
        }
    std::printf("arrow: %ldx%ld, hot at %lu,%lu, %d pixels to be seen, %d of them gold\n", b.bmWidth, b.bmHeight, i.xHotspot, i.yHotspot, seen, gold);
    DeleteObject(i.hbmMask);
    if (i.hbmColor)
        DeleteObject(i.hbmColor);
}
static vector<DWORD> shadows() {
    vector<DWORD> all;
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e))
        if (!_wcsicmp(e.szExeFile, L"Shadow.exe"))
            all.push_back(e.th32ProcessID);
    CloseHandle(s);
    return all;
}
static void windows() {
    const auto all = shadows();
    std::printf("%zu processes\n", all.size());
    int place = 0;
    for (HWND w = GetTopWindow(nullptr); w; w = GetWindow(w, GW_HWNDNEXT)) {
        place++;
        DWORD p = 0;
        GetWindowThreadProcessId(w, &p);
        if (std::find(all.begin(), all.end(), p) == all.end() || (!IsWindowVisible(w) && GetWindowLongW(w, GWL_EXSTYLE) == 0))
            continue;
        wchar_t kind[64] = {};
        GetClassNameW(w, kind, 64);
        RECT r{};
        GetWindowRect(w, &r);
        const LONG more = GetWindowLongW(w, GWL_EXSTYLE);
        std::printf("  %s %s at %ld,%ld size %ldx%ld, number %d from the top%s%s%s\n", narrow(kind).c_str(), IsWindowVisible(w) ? "shown" : "hidden", r.left, r.top,
                    r.right - r.left, r.bottom - r.top, place, more & WS_EX_TOPMOST ? ", topmost" : "", more & WS_EX_TRANSPARENT ? ", lets clicks through" : "",
                    more & WS_EX_NOACTIVATE ? ", never takes the focus" : "");
    }
}
/// A window like a tooltip or a menu, right where he is.
static void cover(DWORD ms) {
    const HWND cat = FindWindowW(L"ShadowOnDesktop", nullptr);
    RECT r{};
    if (!cat || !IsWindowVisible(cat) || !GetWindowRect(cat, &r)) {
        std::printf("cover: he can't be seen\n");
        return;
    }
    const HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT, L"STATIC", L"", WS_POPUP | SS_WHITERECT, r.left + 40, r.top + 40,
                                   r.right - r.left - 80, r.bottom - r.top - 80, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    const auto first = [&] {
        for (HWND x = GetTopWindow(nullptr); x; x = GetWindow(x, GW_HWNDNEXT))
            if (x == cat || x == w)
                return x;
        return HWND(nullptr);
    };
    const double t = now();
    const bool under = first() == w;
    double back = -1;
    while (now() - t < ms / 1000.) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        if (back < 0 && first() == cat)
            back = now() - t;
        Sleep(2);
    }
    std::printf("cover: he was %s, and %s\n", under ? "under it at first" : "on top all the time",
                back < 0 ? "never came back up" : ("on top after " + std::to_string(int(back * 1000)) + " ms").c_str());
    DestroyWindow(w);
}
static void press(DWORD down, DWORD up, DWORD data = 0) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = down, i.mi.mouseData = data;
    SendInput(1, &i, sizeof i);
    if (up) {
        Sleep(60);
        i.mi.dwFlags = up;
        SendInput(1, &i, sizeof i);
    }
}
/// A window, pressed and pulled across the screen, as somebody would by its title.
static void haul(bool along) {
    const HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP | WS_VISIBLE | SS_GRAYRECT | SS_NOTIFY, 420, 300, 260, 160,
                                   nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    const auto turn = [](int ms) {
        for (const double t = now(); (now() - t) * 1000 < ms; Sleep(4)) {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                DispatchMessageW(&m);
        }
    };
    SetCursorPos(520, 330);
    turn(500);
    press(MOUSEEVENTF_LEFTDOWN, 0);
    turn(150);
    for (int i = 1; i <= 90; i++) {
        SetCursorPos(520 + i * 5, 330 + i);
        if (along)
            SetWindowPos(w, nullptr, 420 + i * 5, 300 + i, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        turn(16);
    }
    turn(300);
    press(MOUSEEVENTF_LEFTUP, 0);
    turn(300);
    DestroyWindow(w);
}
int wmain(int argc, wchar_t **argv) {
    // Nobody may be there to read it, as in a Wine desktop.
    if (!_wfreopen((folderOf(thisFile()) + L"drive.txt").c_str(), L"w", stdout))
        return 1;
    for (int n = 1; n < argc; n++) {
        const wstring step = argv[n], what = step.substr(0, step.find(L':')), rest = step.size() > what.size() ? step.substr(what.size() + 1) : L"";
        if (what == L"wait")
            Sleep(DWORD(_wtoi(rest.c_str())));
        else if (what == L"move") {
            int x = 0, y = 0, ms = 300;
            swscanf(rest.c_str(), L"%d,%d,%d", &x, &y, &ms);
            POINT p{};
            GetCursorPos(&p);
            const double t = now();
            for (double u = 0; u < 1;) {
                u = std::min(1., (now() - t) * 1000 / std::max(1, ms));
                const double e = u * u * (3 - 2 * u);
                SetCursorPos(int(mix(p.x, x, e)), int(mix(p.y, y, e)));
                Sleep(8);
            }
        } else if (what == L"in" || what == L"hit") {
            int x = 0, y = 0, ms = 250;
            swscanf(rest.c_str(), L"%d,%d,%d", &x, &y, &ms);
            HWND w = FindWindowW(L"ShadowPanel", nullptr);
            if (!w || !IsWindowVisible(w))
                w = FindWindowW(L"ShadowWindow", nullptr);
            POINT to{x, y}, p{};
            if (!w || !ClientToScreen(w, &to)) {
                std::printf("there is no window\n");
                continue;
            }
            if (what == L"hit") {
                std::printf("at %d,%d: %d\n", x, y, int(SendMessageW(w, WM_NCHITTEST, 0, MAKELPARAM(to.x, to.y))));
                continue;
            }
            GetCursorPos(&p);
            for (int i = 1, n = std::max(1, ms / 8); i <= n; i++, Sleep(8)) {
                const double u = double(i) / n, e = u * u * (3 - 2 * u);
                SetCursorPos(int(std::lround(mix(p.x, to.x, e))), int(std::lround(mix(p.y, to.y, e))));
            }
        } else if (what == L"button") {
            if (const HWND w = FindWindowW(L"ShadowWindow", nullptr)) {
                const WPARAM which = WPARAM(_wtoi(rest.c_str()));
                RECT r{};
                GetWindowRect(w, &r);
                const LPARAM at = MAKELPARAM(r.right - 20, r.top + 12);
                PostMessageW(w, WM_NCMOUSEMOVE, which, at);
                Sleep(200);
                PostMessageW(w, WM_NCLBUTTONDOWN, which, at);
                Sleep(60);
                PostMessageW(w, WM_NCLBUTTONUP, which, at);
            }
        } else if (what == L"down")
            press(MOUSEEVENTF_LEFTDOWN, 0);
        else if (what == L"up")
            press(MOUSEEVENTF_LEFTUP, 0);
        else if (what == L"tray") {
            if (const HWND w = FindWindowW(L"ShadowApp", nullptr))
                PostMessageW(w, WM_APP + 1, 1, WM_LBUTTONUP);
        } else if (what == L"press") {
            int key = 0, control = 0;
            swscanf(rest.c_str(), L"%d,%d", &key, &control);
            INPUT i[4]{};
            for (auto &one : i)
                one.type = INPUT_KEYBOARD;
            i[0].ki.wVk = i[3].ki.wVk = VK_CONTROL;
            i[1].ki.wVk = i[2].ki.wVk = WORD(key);
            i[2].ki.dwFlags = i[3].ki.dwFlags = KEYEVENTF_KEYUP;
            control ? SendInput(4, i, sizeof *i) : SendInput(2, i + 1, sizeof *i);
        } else if (what == L"click")
            press(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
        else if (what == L"right")
            press(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
        else if (what == L"wheel")
            press(MOUSEEVENTF_WHEEL, 0, DWORD(_wtoi(rest.c_str()) * WHEEL_DELTA));
        else if (what == L"key") {
            INPUT i{};
            i.type = INPUT_KEYBOARD;
            i.ki.wVk = VK_F15;
            SendInput(1, &i, sizeof i);
            i.ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(1, &i, sizeof i);
        } else if (what == L"arrow")
            arrow();
        else if (what == L"windows")
            windows();
        else if (what == L"haul")
            haul(rest != L"0");
        else if (what == L"cover")
            cover(DWORD(_wtoi(rest.c_str())));
        else if (what == L"kill") {
            // The main one is the one with windows. The other only waits for it.
            if (const HWND w = FindWindowW(L"ShadowApp", nullptr)) {
                DWORD p = 0;
                GetWindowThreadProcessId(w, &p);
                const HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, p);
                std::printf("ended the hard way: %d\n", TerminateProcess(h, 9));
                CloseHandle(h);
            }
        } else if (what == L"quit") {
            if (const HWND w = FindWindowW(L"ShadowApp", nullptr))
                PostMessageW(w, WM_CLOSE, 0, 0);
        } else if (what == L"run") {
            wstring command = rest;
            STARTUPINFOW s{};
            s.cb = sizeof s;
            PROCESS_INFORMATION p{};
            std::printf("started: %d\n", CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p));
        } else
            std::printf("what is %s?\n", narrow(step).c_str());
        std::fflush(stdout);
    }
    return 0;
}
