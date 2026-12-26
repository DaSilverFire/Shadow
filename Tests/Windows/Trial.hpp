#pragma once
// What Trial.cpp needs on somebody's own computer: a hand that lets go as soon as a real one
// moves, windows to try things on, and eyes that only look at those and at Shadow.
#include "../../Windows/App/Base.hpp"
#include "Encode.hpp"
#include <cstdarg>
#include <dwmapi.h>
#include <pdh.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <uiautomation.h>

namespace trial {
using namespace win;

// ---- Writing it down ---------------------------------------------------------------------------
inline FILE *report = nullptr;
inline bool noPictures = false, externalWatch = false;
inline wstring folder;
inline int right = 0, wrong = 0;
inline void line(const char *kind, const char *format, va_list list) {
    static const double began = now();
    char text[1500];
    std::vsnprintf(text, sizeof text, format, list);
    for (FILE *f : {report, stdout})
        if (f)
            std::fprintf(f, "%7.2f %-5s %s\n", now() - began, kind, text), std::fflush(f);
}
inline void say(const char *format, ...) {
    va_list list;
    va_start(list, format);
    line("", format, list);
    va_end(list);
}
inline bool expect(bool ok, const char *format, ...) {
    va_list list;
    va_start(list, format);
    line(ok ? "ok" : "WRONG", format, list);
    va_end(list);
    ok ? right++ : wrong++;
    return ok;
}

// ---- Is anybody there? ----------------------------------------------------------------------------
struct Stopped {
    const char *why;
};
inline std::atomic<bool> somebody{false}, watchingInput{false};
inline double limit = 1e9;
inline double idle() {
    LASTINPUTINFO i{sizeof i, 0};
    return GetLastInputInfo(&i) ? (GetTickCount() - i.dwTime) / 1000. : 0;
}
/// A real mouse or keyboard has a device. What a program like this one sends has none.
inline DWORD WINAPI watch(void *ready) {
    WNDCLASSW c{};
    c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == WM_INPUT) {
            RAWINPUT r{};
            UINT n = sizeof r;
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(b), RID_INPUT, &r, &n, sizeof r.header) != UINT(-1) && r.header.hDevice) {
                const bool mouse = r.header.dwType == RIM_TYPEMOUSE &&
                                   (r.data.mouse.lLastX || r.data.mouse.lLastY || r.data.mouse.usButtonFlags);
                if (r.header.dwType == RIM_TYPEKEYBOARD || mouse)
                    somebody = true;
            }
        }
        return DefWindowProcW(w, m, a, b);
    };
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"TrialWatch";
    RegisterClassW(&c);
    const HWND w = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    const RAWINPUTDEVICE d[] = {{1, 2, RIDEV_INPUTSINK, w}, {1, 6, RIDEV_INPUTSINK, w}};
    watchingInput = w && RegisterRawInputDevices(d, 2, sizeof *d);
    SetEvent(HANDLE(ready));
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        DispatchMessageW(&m);
    return 0;
}
/// Every wait goes through here, so this is where it stops.
inline void rest(double seconds) {
    for (const double end = now() + seconds;;) {
        if (externalWatch && GetFileAttributesW((folder + L"stop.now").c_str()) != INVALID_FILE_ATTRIBUTES)
            somebody = true;
        if (somebody)
            throw Stopped{"somebody is back"};
        if (now() > limit)
            throw Stopped{"it takes too long"};
        const double left = end - now();
        if (left <= 0)
            return;
        Sleep(DWORD(std::clamp(left * 1000, 1., 5.)));
    }
}
template <class F> bool until(double seconds, F &&ready) {
    for (const double end = now() + seconds; now() < end; rest(.008))
        if (ready())
            return true;
    return ready();
}

// ---- The hand ----------------------------------------------------------------------------------------
inline vector<WORD> pressedKeys;
inline DWORD pressedButtons = 0;
inline void point(double x, double y) {
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN), top = GetSystemMetrics(SM_YVIRTUALSCREEN), w = GetSystemMetrics(SM_CXVIRTUALSCREEN),
              h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    i.mi.dx = LONG(((std::llround(x) - left) * 65536 + w - 1) / w), i.mi.dy = LONG(((std::llround(y) - top) * 65536 + h - 1) / h);
    SendInput(1, &i, sizeof i);
}
inline void button(uint32_t which, bool down) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = which == SCPrimary ? down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP : down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    SendInput(1, &i, sizeof i);
    pressedButtons = down ? pressedButtons | which : pressedButtons & ~which;
}
inline void click(uint32_t which = SCPrimary) {
    button(which, true);
    rest(.06);
    button(which, false);
}
inline void wheel(int notches) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = MOUSEEVENTF_WHEEL, i.mi.mouseData = DWORD(notches * WHEEL_DELTA);
    SendInput(1, &i, sizeof i);
}
inline void key(WORD k, bool down) {
    INPUT i{};
    i.type = INPUT_KEYBOARD;
    const bool more = k == VK_LWIN || (k >= VK_PRIOR && k <= VK_DOWN);
    i.ki.wVk = k, i.ki.wScan = WORD(MapVirtualKeyW(k, MAPVK_VK_TO_VSC)), i.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | (more ? KEYEVENTF_EXTENDEDKEY : 0);
    SendInput(1, &i, sizeof i);
    pressedKeys.erase(std::remove(pressedKeys.begin(), pressedKeys.end(), k), pressedKeys.end());
    if (down)
        pressedKeys.push_back(k);
}
inline void tap(WORD k, WORD with = 0) {
    if (with)
        key(with, true);
    key(k, true);
    rest(.03);
    key(k, false);
    if (with)
        key(with, false);
}
inline void letGo() {
    for (const uint32_t b : {uint32_t(SCPrimary), uint32_t(SCSecondary)})
        if (pressedButtons & b)
            button(b, false);
    while (!pressedKeys.empty())
        key(pressedKeys.back(), false);
}
/// Along a path that is given for 0 to 1, as often as a good mouse would tell.
template <class F> void along(double seconds, F &&path) {
    const double t = now();
    for (double u = 0; u < 1;) {
        u = std::min(1., (now() - t) / seconds);
        const auto p = path(u);
        point(p.x, p.y);
        rest(.001);
    }
}
inline void glide(double x, double y, double seconds) {
    POINT p{};
    GetCursorPos(&p);
    along(seconds, [&](double u) {
        const double e = u * u * (3 - 2 * u);
        return SCPoint{mix(p.x, x, e), mix(p.y, y, e)};
    });
}
/// Pressed here, and let go over there.
inline void haul(POINT from, POINT to, double seconds) {
    glide(from.x, from.y, .35);
    rest(.25);
    button(SCPrimary, true);
    rest(.15);
    glide(to.x, to.y, seconds);
    rest(.35);
    button(SCPrimary, false);
    rest(.25);
}

// ---- Shadow, from outside -------------------------------------------------------------------------------
inline wstring program;
/// Only affect processes from the test folder. A similarly named app is never a trial process.
inline bool matchingFile(HANDLE process) {
    wchar_t path[32768];
    DWORD length = DWORD(std::size(path));
    return QueryFullProcessImageNameW(process, 0, path, &length) && !_wcsicmp(path, program.c_str());
}
inline bool fromTrial(DWORD id) {
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!h)
        return false;
    const bool ours = matchingFile(h);
    CloseHandle(h);
    return ours;
}
inline bool endTrialCopy(DWORD id) {
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, id);
    if (!h)
        return false;
    const bool stopped = matchingFile(h) && TerminateProcess(h, 9);
    CloseHandle(h);
    return stopped;
}
inline vector<DWORD> shadows(bool anyPath = false) {
    vector<DWORD> all;
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e))
        if (!_wcsicmp(e.szExeFile, L"Shadow.exe") && (anyPath || fromTrial(e.th32ProcessID)))
            all.push_back(e.th32ProcessID);
    CloseHandle(s);
    return all;
}
/// Everything that was started by one of these, and by those again, as far as Windows knows.
inline vector<DWORD> family(DWORD root) {
    vector<DWORD> all{root};
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (size_t before = 0; before != all.size();) {
        before = all.size();
        PROCESSENTRY32W e{};
        e.dwSize = sizeof e;
        for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e))
            if (std::find(all.begin(), all.end(), e.th32ParentProcessID) != all.end() && std::find(all.begin(), all.end(), e.th32ProcessID) == all.end() &&
                !_wcsicmp(e.szExeFile, L"Shadow.exe"))
                all.push_back(e.th32ProcessID);
    }
    CloseHandle(s);
    return all;
}
inline HWND app() { return FindWindowW(L"ShadowApp", nullptr); }
inline HWND window() { return FindWindowW(L"ShadowWindow", nullptr); }
inline HWND panel() { return FindWindowW(L"ShadowPanel", nullptr); }
inline HWND cat() { return FindWindowW(L"ShadowOnDesktop", nullptr); }
inline bool isSeen(HWND w) {
    DWORD cloaked = 0;
    return w && IsWindowVisible(w) && !IsIconic(w) && !(SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked);
}
inline RECT box(HWND w) {
    RECT r{};
    GetWindowRect(w, &r);
    return r;
}
inline bool run(const wchar_t *words) {
    wstring command = L"\"" + program + L"\" " + words;
    STARTUPINFOW s{};
    s.cb = sizeof s;
    PROCESS_INFORMATION p{};
    if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, folderOf(program).c_str(), &s, &p)) {
        expect(false, "Shadow can't be started: error %lu", GetLastError());
        return false;
    }
    CloseHandle(p.hThread);
    CloseHandle(p.hProcess);
    return true;
}
/// What he has written down since the last time.
inline std::string notes() {
    static long read = 0;
    std::string all;
    FILE *f = _wfopen((folderOf(program) + L"Shadow.log").c_str(), L"rb");
    if (!f)
        return all;
    std::fseek(f, 0, SEEK_END);
    if (std::ftell(f) < read)
        read = 0;
    std::fseek(f, read, SEEK_SET);
    char text[1300];
    while (std::fgets(text, sizeof text, f)) {
        text[std::strcspn(text, "\r\n")] = 0;
        say("    | %s", text);
        all += text, all += '\n';
    }
    read = std::ftell(f);
    std::fclose(f);
    return all;
}
/// His settings, put back the way they were. If there were none, none are left.
class Kept {
    static constexpr auto home = L"Software\\ShadowCat", backup = L"Companion (before the trial)";
    static inline bool active = false, original = false, createdHome = false;
    static LSTATUS exists(HKEY parent, const wchar_t *name) {
        HKEY k{};
        const auto found = RegOpenKeyExW(parent, name, 0, KEY_READ, &k);
        if (k)
            RegCloseKey(k);
        return found;
    }

  public:
    bool good = false;
    // Rename the original intact. Only the temporary trial profile may be deleted.
    static bool restore() {
        if (!active)
            return true;
        HKEY parent{};
        if (RegOpenKeyExW(HKEY_CURRENT_USER, home, 0, KEY_READ | KEY_WRITE | DELETE, &parent) != ERROR_SUCCESS)
            return false;
        if (original && exists(parent, backup) != ERROR_SUCCESS) {
            RegCloseKey(parent);
            return false;
        }
        const auto removed = RegDeleteTreeW(parent, L"Companion");
        const bool ok = (removed == ERROR_SUCCESS || removed == ERROR_FILE_NOT_FOUND)
                     && (!original || RegRenameKey(parent, backup, L"Companion") == ERROR_SUCCESS);
        RegCloseKey(parent);
        if (ok && createdHome)
            RegDeleteKeyW(HKEY_CURRENT_USER, home);
        if (ok)
            active = false;
        return ok;
    }
    Kept() {
        HKEY parent{};
        DWORD created = 0;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, home, 0, nullptr, 0, KEY_READ | KEY_WRITE | DELETE, nullptr, &parent, &created) != ERROR_SUCCESS)
            return;
        createdHome = created == REG_CREATED_NEW_KEY;
        const auto saved = exists(parent, backup), current = exists(parent, L"Companion");
        original = current == ERROR_SUCCESS;
        if (saved == ERROR_FILE_NOT_FOUND && (current == ERROR_FILE_NOT_FOUND ||
                (original && RegRenameKey(parent, L"Companion", backup) == ERROR_SUCCESS)))
            good = active = true;
        RegCloseKey(parent);
    }
    ~Kept() {
        if (good)
            expect(restore(), "the original Shadow settings are back");
    }
};

// ---- The pointer ------------------------------------------------------------------------------------------
struct Look {
    int wide = 0, high = 0, hotX = 0, hotY = 0, seen = 0, gold = 0, dark = 0;
    uint64_t print = 0;
    int top = INT_MAX, bottom = -1;
    wstring from; // the library it is out of, if that is known
    bool isDot() const { return gold > 4 && gold * 8 > seen; }
    /// Shadow himself, with the dot.
    bool isHim() const { return gold > 4 && dark > 500; }
};
inline Look lookOf(HCURSOR c) {
    Look l;
    ICONINFOEXW i{};
    i.cbSize = sizeof i;
    if (!c || !GetIconInfoExW(c, &i))
        return l;
    l.hotX = int(i.xHotspot), l.hotY = int(i.yHotspot), l.from = i.szModName;
    BITMAP b{};
    GetObjectW(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b);
    l.wide = b.bmWidth, l.high = i.hbmColor ? b.bmHeight : b.bmHeight / 2;
    vector<uint8_t> px(size_t(b.bmWidth) * std::abs(b.bmHeight) * 4);
    BITMAPINFO h{};
    h.bmiHeader.biSize = sizeof h.bmiHeader, h.bmiHeader.biWidth = b.bmWidth, h.bmiHeader.biHeight = -b.bmHeight, h.bmiHeader.biPlanes = 1, h.bmiHeader.biBitCount = 32;
    const HDC dc = GetDC(nullptr);
    GetDIBits(dc, i.hbmColor ? i.hbmColor : i.hbmMask, 0, UINT(b.bmHeight), px.data(), &h, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    l.print = 1469598103934665603u;
    for (size_t k = 0; k + 3 < px.size(); k += 4) {
        for (int n = 0; n < 4; n++)
            l.print = (l.print ^ px[k + size_t(n)]) * 1099511628211u;
        if (i.hbmColor && px[k + 3] > 128) {
            l.seen++;
            const int row = int(k / 4 / size_t(l.wide));
            l.top = std::min(l.top, row);
            l.bottom = std::max(l.bottom, row);
            l.gold += px[k + 2] > 220 && px[k + 1] > 150 && px[k + 1] < 215 && px[k] < 120;
            l.dark += px[k + 3] > 200 && px[k] <= 22 && px[k + 1] <= 22 && px[k + 2] <= 22;
        }
    }
    DeleteObject(i.hbmMask);
    if (i.hbmColor)
        DeleteObject(i.hbmColor);
    return l;
}
/// Windows' arrow, as every program gets it when it asks for one.
inline Look arrow() { return lookOf(LoadCursorW(nullptr, IDC_ARROW)); }
/// What is at the pointer right now. `flags` is 1 if it is shown.
inline Look pointer(DWORD *flags = nullptr) {
    CURSORINFO c{};
    c.cbSize = sizeof c;
    GetCursorInfo(&c);
    if (flags)
        *flags = c.flags;
    return lookOf(c.hCursor);
}
inline std::string words(const Look &l) {
    char s[200];
    std::snprintf(s, sizeof s, "%dx%d, hot at %d,%d, %d pixels, %d gold, %d black%s%s", l.wide, l.high, l.hotX, l.hotY, l.seen, l.gold, l.dark, l.from.empty() ? "" : ", from ",
                  narrow(l.from.substr(l.from.find_last_of(L'\\') + 1)).c_str());
    return s;
}

/// His head next to the clock, or among the hidden ones. Windows is only asked for the one with
/// his name, and doesn't tell of any other.
inline bool findHead(HWND in, RECT &r) {
    static const CLSID service{0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}};
    static const IID wanted{0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
    IUIAutomation *ui = nullptr;
    IUIAutomationElement *root = nullptr, *found = nullptr;
    IUIAutomationCondition *his = nullptr;
    if (!in || FAILED(CoCreateInstance(service, nullptr, CLSCTX_INPROC_SERVER, wanted, reinterpret_cast<void **>(&ui))))
        return false;
    VARIANT name{};
    name.vt = VT_BSTR;
    name.bstrVal = SysAllocString(L"Shadow \u00b7");
    bool ok = SUCCEEDED(ui->ElementFromHandle(in, &root)) && root &&
              SUCCEEDED(ui->CreatePropertyConditionEx(UIA_NamePropertyId, name, PropertyConditionFlags(2) /* anywhere in it */, &his)) &&
              SUCCEEDED(root->FindFirst(TreeScope_Descendants, his, &found)) && found && SUCCEEDED(found->get_CurrentBoundingRectangle(&r)) && r.right > r.left;
    VariantClear(&name);
    if (found) found->Release();
    if (his) his->Release();
    if (root) root->Release();
    ui->Release();
    return ok;
}

// ---- Our own windows ------------------------------------------------------------------------------------------
// They live in a thread of their own, as Windows doesn't return from a menu or a drag before it is over.
inline HWND stagehand = nullptr;
inline std::map<HWND, std::function<bool(UINT, WPARAM, LPARAM, LRESULT &)>> props;
inline void there(const std::function<void()> &f) { SendMessageW(stagehand, WM_APP, 0, reinterpret_cast<LPARAM>(&f)); }
inline LRESULT CALLBACK perform(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (w == stagehand && m == WM_APP) {
        (*reinterpret_cast<const std::function<void()> *>(b))();
        return 0;
    }
    LRESULT r = 0;
    if (const auto p = props.find(w); p != props.end() && p->second && p->second(m, a, b, r))
        return r;
    return DefWindowProcW(w, m, a, b);
}
inline DWORD WINAPI backstage(void *ready) {
    OleInitialize(nullptr);
    WNDCLASSW c{};
    c.lpfnWndProc = perform;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"TrialProp";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.style = CS_DBLCLKS;
    RegisterClassW(&c);
    stagehand = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    SetEvent(HANDLE(ready));
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    OleUninitialize();
    return 0;
}
/// Only from inside of there().
inline HWND make(DWORD more, DWORD style, const RECT &r, const wchar_t *title, std::function<bool(UINT, WPARAM, LPARAM, LRESULT &)> f = {}) {
    const HWND w = CreateWindowExW(more, L"TrialProp", title, style & ~DWORD(WS_VISIBLE), r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    props[w] = std::move(f);
    if (style & WS_VISIBLE)
        ShowWindow(w, SW_SHOWNA);
    return w;
}
inline void strike(HWND &w) {
    if (!w)
        return;
    there([&] {
        DestroyWindow(w);
        props.erase(w);
    });
    w = nullptr;
}

struct Screen {
    RECT r{};
    bool first = false;
    int hertz = 0;
    HWND cloth = nullptr;
    POINT middle() const { return {(r.left + r.right) / 2, (r.top + r.bottom) / 2}; }
};
inline vector<Screen> screens;
inline void findScreens() {
    screens.clear();
    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR m, HDC, LPRECT, LPARAM) -> BOOL {
            MONITORINFOEXW i{};
            i.cbSize = sizeof i;
            GetMonitorInfoW(m, &i);
            DEVMODEW d{};
            d.dmSize = sizeof d;
            EnumDisplaySettingsW(i.szDevice, ENUM_CURRENT_SETTINGS, &d);
            const Screen s{i.rcMonitor, (i.dwFlags & MONITORINFOF_PRIMARY) != 0, int(d.dmDisplayFrequency)};
            screens.insert(s.first ? screens.begin() : screens.end(), s);
            return TRUE;
        },
        0);
}
/// A plain cloth over every display, light on the left and dark on the right, with something on it
/// for whoever comes by. A little smaller than the display, so nobody takes it for a game.
inline void spread() {
    there([] {
        for (auto &s : screens) {
            const RECT r{s.r.left + 3, s.r.top + 3, s.r.right - 3, s.r.bottom - 3};
            s.cloth = make(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, WS_POPUP | WS_VISIBLE, r, L"Trial", [](UINT m, WPARAM a, LPARAM, LRESULT &answer) {
                if (m == WM_ERASEBKGND) {
                    RECT c{};
                    GetClipBox(HDC(a), &c);
                    const HWND self = WindowFromDC(HDC(a));
                    RECT all{};
                    GetClientRect(self, &all);
                    RECT half{0, 0, all.right / 2, all.bottom}, other{all.right / 2, 0, all.right, all.bottom};
                    const HBRUSH light = CreateSolidBrush(RGB(236, 233, 226)), dark = CreateSolidBrush(RGB(30, 31, 36));
                    FillRect(HDC(a), &half, light);
                    FillRect(HDC(a), &other, dark);
                    DeleteObject(light);
                    DeleteObject(dark);
                    const HFONT font = CreateFontW(-28, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
                    const HGDIOBJ was = SelectObject(HDC(a), font);
                    SetBkMode(HDC(a), TRANSPARENT);
                    SetTextColor(HDC(a), RGB(120, 118, 112));
                    TextOutW(HDC(a), 40, 36, L"Shadow is being tried.", 22);
                    TextOutW(HDC(a), 40, 76, L"Move the mouse to stop.", 23);
                    SelectObject(HDC(a), was);
                    DeleteObject(font);
                    answer = 1;
                    return true;
                }
                return false;
            });
        }
    });
}
/// The cloths over everything, or only just behind a window.
inline void lay(HWND behind = nullptr) {
    there([&] {
        for (const auto &s : screens)
            if (s.cloth) {
                if (behind)
                    SetWindowPos(s.cloth, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                SetWindowPos(s.cloth, behind ? behind : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
    });
}
inline void fold() {
    for (auto &s : screens)
        strike(s.cloth);
}

// ---- Who is above whom ----
/// Windows keeps its own menus in a layer above every program's. 1 is where those are.
inline DWORD bandOf(HWND w) {
    using Ask = BOOL(WINAPI *)(HWND, DWORD *);
    static const auto ask = reinterpret_cast<Ask>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetWindowBand")));
    DWORD b = 0;
    return ask && ask(w, &b) ? b : 0;
}
/// How much black there is in a place on the screen. That is all that is kept of it, and enough
/// to know whether Shadow can be seen there.
inline int black(const RECT &r) {
    if (noPictures)
        throw Stopped{"this chapter needs screen pixels"};
    const int w = r.right - r.left, h = r.bottom - r.top;
    BITMAPINFO b{};
    b.bmiHeader.biSize = sizeof b.bmiHeader, b.bmiHeader.biWidth = w, b.bmiHeader.biHeight = -h, b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    const HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    const HBITMAP map = CreateDIBSection(memory, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    const HGDIOBJ was = SelectObject(memory, map);
    BitBlt(memory, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT);
    GdiFlush();
    int n = 0;
    const auto *p = static_cast<const uint8_t *>(bits);
    for (int i = 0; i < w * h; i++, p += 4)
        n += p[0] <= 16 && p[1] <= 16 && p[2] <= 16;
    SelectObject(memory, was);
    DeleteObject(map);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    return n;
}

// ---- Eyes ----------------------------------------------------------------------------------------------------------
inline std::string nameOf(HWND w) {
    if (noPictures)
        return "window (name omitted)";
    DWORD p = 0;
    GetWindowThreadProcessId(w, &p);
    std::string exe = "?";
    if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p)) {
        wchar_t path[2048];
        DWORD n = 2048;
        if (QueryFullProcessImageNameW(h, 0, path, &n))
            exe = narrow(wstring(path, n).substr(wstring(path, n).find_last_of(L'\\') + 1));
        CloseHandle(h);
    }
    wchar_t kind[80] = {};
    GetClassNameW(w, kind, 80);
    return exe + " (" + narrow(kind) + ")";
}
/// Programs whose windows over everything are empty glass. Named on the command line, after a look.
inline vector<std::string> glass;
/// Nothing but Shadow and our own windows is to be seen there. Windows has two lists: the usual one
/// leaves out messages that pop up and the Start menu, and the other one has them, too. If one of
/// them breaks off because a window has just gone, the answer is no.
inline bool isOurs(const RECT &area, bool whole, std::string *who) {
    const auto all = shadows();
    for (HWND w = whole ? FindWindowExW(nullptr, nullptr, nullptr, nullptr) : GetTopWindow(nullptr); w;
         w = whole ? FindWindowExW(nullptr, w, nullptr, nullptr) : GetWindow(w, GW_HWNDNEXT)) {
        const RECT r = box(w);
        RECT both{};
        if (!isSeen(w) || !IntersectRect(&both, &r, &area))
            continue;
        for (const auto &s : screens)
            if (w == s.cloth) {
                if (EqualRect(&both, &area))
                    return true;
                if (who)
                    *who = "the edge of the cloth";
                return false;
            }
        DWORD p = 0;
        GetWindowThreadProcessId(w, &p);
        if (p == GetCurrentProcessId() || std::find(all.begin(), all.end(), p) != all.end())
            continue;
        const auto name = nameOf(w);
        if (std::any_of(glass.begin(), glass.end(), [&](const auto &g) { return name.find(g) != std::string::npos; }))
            continue;
        if (who)
            *who = name;
        return false;
    }
    if (who)
        *who = "no cloth";
    return false;
}
inline bool isOurs(const RECT &area, std::string *who = nullptr) { return isOurs(area, false, who) && isOurs(area, true, who); }
struct Picture {
    Size size;
    vector<uint8_t> px;
    explicit operator bool() const { return !px.empty(); }
};
/// The screen there, with the pointer on it. Empty if it would show anything of anybody else.
inline Picture grab(const RECT &area, std::string *who = nullptr) {
    Picture p;
    if (noPictures)
        return p;
    if (!isOurs(area, who))
        return p;
    const int w = area.right - area.left, h = area.bottom - area.top;
    BITMAPINFO b{};
    b.bmiHeader.biSize = sizeof b.bmiHeader, b.bmiHeader.biWidth = w, b.bmiHeader.biHeight = -h, b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    const HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    const HBITMAP map = CreateDIBSection(memory, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    const HGDIOBJ was = SelectObject(memory, map);
    CURSORINFO c{};
    c.cbSize = sizeof c;
    GetCursorInfo(&c);
    BitBlt(memory, 0, 0, w, h, screen, area.left, area.top, SRCCOPY | CAPTUREBLT);
    if (c.flags == CURSOR_SHOWING) {
        ICONINFO i{};
        if (GetIconInfo(c.hCursor, &i)) {
            DrawIconEx(memory, c.ptScreenPos.x - area.left - int(i.xHotspot), c.ptScreenPos.y - area.top - int(i.yHotspot), c.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
            DeleteObject(i.hbmMask);
            if (i.hbmColor)
                DeleteObject(i.hbmColor);
        }
    }
    GdiFlush();
    // Something may have come up in between.
    if (isOurs(area, who)) {
        p.size = {w, h};
        p.px.assign(static_cast<uint8_t *>(bits), static_cast<uint8_t *>(bits) + size_t(w) * h * 4);
        for (size_t i = 3; i < p.px.size(); i += 4)
            p.px[i] = 255;
    }
    SelectObject(memory, was);
    DeleteObject(map);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    return p;
}
inline void look(const wstring &name, RECT area, int shrink = 1) {
    if (noPictures)
        return;
    std::string who;
    auto p = grab(area, &who);
    if (!p) {
        say("no picture of %s: there is %s", narrow(name).c_str(), who.c_str());
        return;
    }
    if (shrink > 1) {
        Picture s;
        s.size = {p.size.wide / shrink, p.size.high / shrink};
        s.px.resize(size_t(s.size.wide) * s.size.high * 4);
        for (int y = 0; y < s.size.high; y++)
            for (int x = 0; x < s.size.wide; x++)
                for (int k = 0; k < 4; k++) {
                    int sum = 0;
                    for (int j = 0; j < shrink * shrink; j++)
                        sum += p.px[(size_t(y * shrink + j / shrink) * p.size.wide + size_t(x * shrink + j % shrink)) * 4 + size_t(k)];
                    s.px[size_t(y * s.size.wide + x) * 4 + size_t(k)] = uint8_t(sum / (shrink * shrink));
                }
        p = std::move(s);
    }
    encode(folder + name + L".png", p.px.data(), p.size.wide, p.size.high) ? say("picture: %s", narrow(name).c_str()) : void(expect(false, "%s can't be saved", narrow(name).c_str()));
}
/// Only the picture of the pointer, over and over, on a plain ground. Nothing of the screen is in it.
class Portraits {
    wstring name;
    double every;
    vector<uint8_t> page;
    int count = 0, different = 0;
    std::atomic<bool> quit{false};
    HANDLE thread = nullptr;
    static constexpr int side = 230, columns = 10, rows = 4;
    static DWORD WINAPI roll(void *raw) {
        auto &f = *static_cast<Portraits *>(raw);
        BITMAPINFO b{};
        b.bmiHeader.biSize = sizeof b.bmiHeader, b.bmiHeader.biWidth = side, b.bmiHeader.biHeight = -side, b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32;
        void *bits = nullptr;
        const HDC memory = CreateCompatibleDC(nullptr);
        const HBITMAP map = CreateDIBSection(memory, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
        const HGDIOBJ was = SelectObject(memory, map);
        uint64_t last = 0;
        const double began = now();
        while (!f.quit && f.count < columns * rows) {
            while (!f.quit && now() < began + f.count * f.every)
                Sleep(1);
            RECT all{0, 0, side, side}, half{side / 2, 0, side, side};
            const HBRUSH light = CreateSolidBrush(RGB(236, 233, 226)), dark = CreateSolidBrush(RGB(44, 46, 52));
            FillRect(memory, &all, light);
            FillRect(memory, &half, dark);
            DeleteObject(light);
            DeleteObject(dark);
            CURSORINFO c{};
            c.cbSize = sizeof c;
            ICONINFO i{};
            if (GetCursorInfo(&c) && c.flags == CURSOR_SHOWING && GetIconInfo(c.hCursor, &i)) {
                DrawIconEx(memory, side / 2 - int(i.xHotspot), side * 2 / 3 - int(i.yHotspot), c.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
                DeleteObject(i.hbmMask);
                if (i.hbmColor)
                    DeleteObject(i.hbmColor);
            }
            GdiFlush();
            uint64_t print = 1469598103934665603u;
            const auto *p = static_cast<const uint8_t *>(bits);
            for (int y = 0; y < side; y++) {
                for (int x = 0; x < side * 4; x++)
                    print = (print ^ p[y * side * 4 + x]) * 1099511628211u;
                std::memcpy(&f.page[size_t((f.count / columns * side + y) * columns * side + f.count % columns * side) * 4], p + y * side * 4, size_t(side - 1) * 4);
            }
            f.different += print != last;
            last = print;
            f.count++;
        }
        SelectObject(memory, was);
        DeleteObject(map);
        DeleteDC(memory);
        return 0;
    }

  public:
    Portraits(const wstring &n, double seconds) : name(n), every(seconds) {
        if (!noPictures) {
            page.assign(size_t(columns * side) * rows * side * 4, 255);
            thread = CreateThread(nullptr, 0, roll, this, 0, nullptr);
        }
    }
    ~Portraits() {
        if (!thread)
            return;
        quit = true;
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
        for (size_t i = 3; i < page.size(); i += 4)
            page[i] = 255;
        encode(folder + name + L".png", page.data(), columns * side, std::max(1, (count + columns - 1) / columns) * side);
        say("pictures of the pointer: %s, %d of them, %d different ones", narrow(name).c_str(), count, different);
    }
    Portraits(const Portraits &) = delete;
};
/// The square around the pointer, over and over, laid side by side.
class Film {
    wstring name;
    double every;
    int side;
    vector<Picture> shots;
    std::string who;
    std::atomic<bool> quit{false};
    HANDLE thread = nullptr;
    HWND follow = nullptr;
    static DWORD WINAPI roll(void *raw) {
        auto &f = *static_cast<Film *>(raw);
        const double began = now();
        for (int n = 0; !f.quit && n < 60; n++) {
            while (!f.quit && now() < began + n * f.every)
                Sleep(1);
            POINT p{};
            GetCursorPos(&p);
            if (f.follow) {
                const RECT r = box(f.follow);
                p = {(r.left + r.right) / 2, (r.top + r.bottom) / 2 + f.side / 8};
            }
            const RECT area{p.x - f.side / 2, p.y - f.side * 5 / 8, p.x - f.side / 2 + f.side, p.y - f.side * 5 / 8 + f.side};
            f.shots.push_back(grab(area, &f.who));
        }
        return 0;
    }

  public:
    Film(const wstring &n, double seconds, int s = 230, HWND on = nullptr) : name(n), every(seconds), side(s), follow(on) { if (!noPictures) thread = CreateThread(nullptr, 0, roll, this, 0, nullptr); }
    void stop() {
        quit = true;
        if (!thread)
            return;
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
        thread = nullptr;
    }
    /// How much black there is in every shot. On our cloth that is Shadow, and nothing else.
    vector<int> black() {
        stop();
        vector<int> all;
        for (const auto &p : shots) {
            int n = 0;
            for (size_t i = 0; i + 3 < p.px.size(); i += 4)
                n += std::max({p.px[i], p.px[i + 1], p.px[i + 2]}) < 64;
            if (p)
                all.push_back(n);
        }
        return all;
    }
    ~Film() {
        if (noPictures)
            return;
        stop();
        const int columns = std::max(1, std::min(10, int(shots.size()))), rows = std::max(1, (int(shots.size()) + columns - 1) / columns);
        Picture all;
        all.size = {columns * side, rows * side};
        all.px.assign(size_t(all.size.wide) * all.size.high * 4, 255);
        int good = 0;
        for (size_t n = 0; n < shots.size(); n++) {
            good += bool(shots[n]);
            for (int y = 0; shots[n] && y < side - 1; y++)
                std::memcpy(&all.px[(size_t(int(n) / columns * side + y) * all.size.wide + size_t(int(n) % columns * side)) * 4], &shots[n].px[size_t(y) * side * 4], size_t(side - 1) * 4);
        }
        if (good < int(shots.size()))
            say("%d of %zu shots of %s couldn't be taken, because of %s", int(shots.size()) - good, shots.size(), narrow(name).c_str(), who.c_str());
        if (good && encode(folder + name + L".png", all.px.data(), all.size.wide, all.size.high))
            say("film: %s, %d shots, one every %.0f ms", narrow(name).c_str(), good, every * 1000);
    }
    Film(const Film &) = delete;
};
/// How evenly new pictures of him reach the display. Windows tells of every change on it, and which
/// part of it has changed. On our cloth only he is as large as that. The pictures themselves are
/// not looked at.
class Pace {
    POINT at;
    std::string name, trouble;
    vector<double> times;
    std::atomic<bool> quit{false};
    HANDLE thread = nullptr;
    int hertz = 0, shapes = 0, sideOfShape = 0;
    vector<double> dressedAt; // when the pointer got another picture
    static DWORD WINAPI count(void *raw) {
        auto &p = *static_cast<Pace *>(raw);
        Ref<IDXGIFactory1> factory;
        CreateDXGIFactory1(__uuidof(IDXGIFactory1), factory.any());
        Ref<IDXGIOutputDuplication> copy;
        Ref<ID3D11Device> device;
        for (UINT a = 0; factory && !copy; a++) {
            Ref<IDXGIAdapter1> adapter;
            if (FAILED(factory->EnumAdapters1(a, adapter.put())))
                break;
            for (UINT o = 0; !copy; o++) {
                Ref<IDXGIOutput> output;
                if (FAILED(adapter->EnumOutputs(o, output.put())))
                    break;
                DXGI_OUTPUT_DESC d{};
                output->GetDesc(&d);
                if (!PtInRect(&d.DesktopCoordinates, p.at))
                    continue;
                Ref<ID3D11DeviceContext> context;
                HRESULT r = D3D11CreateDevice(adapter.get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.put(), nullptr, context.put());
                if (SUCCEEDED(r))
                    r = output.as<IDXGIOutput1>()->DuplicateOutput(device.get(), copy.put());
                if (FAILED(r)) {
                    char s[60];
                    std::snprintf(s, sizeof s, "the display can't be watched: %08lx", r);
                    p.trouble = s;
                    return 1;
                }
            }
        }
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        while (copy && !p.quit) {
            DXGI_OUTDUPL_FRAME_INFO i{};
            Ref<IDXGIResource> frame;
            const HRESULT r = copy->AcquireNextFrame(40, &i, frame.put());
            if (r == DXGI_ERROR_WAIT_TIMEOUT)
                continue;
            if (FAILED(r)) {
                p.trouble = "the display could no longer be watched";
                break;
            }
            bool his = false;
            if (i.LastPresentTime.QuadPart && i.TotalMetadataBufferSize) {
                vector<RECT> parts(i.TotalMetadataBufferSize / sizeof(RECT) + 1);
                UINT used = 0;
                if (SUCCEEDED(copy->GetFrameDirtyRects(UINT(parts.size() * sizeof(RECT)), parts.data(), &used)))
                    for (UINT n = 0; n < used / sizeof(RECT); n++)
                        his |= parts[n].right - parts[n].left > 70 && parts[n].bottom - parts[n].top > 70;
            }
            if (his)
                p.times.push_back(double(i.LastPresentTime.QuadPart) / double(f.QuadPart));
            if (i.PointerShapeBufferSize) {
                vector<BYTE> room(i.PointerShapeBufferSize);
                UINT used = 0;
                DXGI_OUTDUPL_POINTER_SHAPE_INFO about{};
                if (SUCCEEDED(copy->GetFramePointerShape(UINT(room.size()), room.data(), &used, &about)))
                    p.shapes++, p.sideOfShape = int(about.Width), p.dressedAt.push_back(now());
            }
            copy->ReleaseFrame();
        }
        return 0;
    }

  public:
    double perSecond = 0, usual = 0, late = 0, worst = 0; // the last three in milliseconds
    Pace(const std::string &n, POINT where) : at(where), name(n) {
        for (const auto &s : screens)
            if (PtInRect(&s.r, where))
                hertz = s.hertz;
        thread = CreateThread(nullptr, 0, count, this, 0, nullptr);
        SetThreadPriority(thread, THREAD_PRIORITY_HIGHEST);
    }
    /// How many pictures the pointer has had so far, as the display got them.
    int pointers() const { return shapes; }
    int pointerSide() const { return sideOfShape; }
    /// How evenly they came, once it has stopped.
    void tellPointers() {
        stop();
        vector<double> gaps;
        for (size_t i = 3; i < dressedAt.size(); i++)
            gaps.push_back((dressedAt[i] - dressedAt[i - 1]) * 1000);
        if (gaps.empty())
            return;
        std::sort(gaps.begin(), gaps.end());
        const auto part = [&](double f) { return gaps[std::min(gaps.size() - 1, size_t(double(gaps.size()) * f))]; };
        say("%zu pictures of the pointer reached the display. Usually %.1f ms apart, 1 in 20 over %.1f, 1 in 100 over %.1f, at most %.1f", dressedAt.size(), part(.5), part(.95), part(.99), gaps.back());
    }
    void stop() {
        if (!thread)
            return;
        quit = true;
        WaitForSingleObject(thread, 3000);
        CloseHandle(std::exchange(thread, nullptr));
        if (!trouble.empty())
            say("pace of %s: %s", name.c_str(), trouble.c_str());
        if (times.size() < 10) {
            say("pace of %s: only %zu pictures", name.c_str(), times.size());
            return;
        }
        vector<double> gaps;
        for (size_t i = 3; i < times.size(); i++) // the first ones may be from before
            gaps.push_back((times[i] - times[i - 1]) * 1000);
        perSecond = double(gaps.size()) / (times.back() - times[2]);
        std::sort(gaps.begin(), gaps.end());
        const auto part = [&](double f) { return gaps[std::min(gaps.size() - 1, size_t(double(gaps.size()) * f))]; };
        usual = part(.5), late = part(.99), worst = gaps.back();
        say("pace of %s: %.0f new pictures a second on a display with %d Hz. Usually %.1f ms apart, 1 in 20 over %.1f, 1 in 100 over %.1f, at most %.1f", name.c_str(), perSecond,
            hertz, usual, part(.95), late, worst);
    }
    ~Pace() { stop(); }
};
/// How many things of Windows' a process holds on to. It must not become more and more.
inline std::string holdings(const vector<DWORD> &who) {
    std::string s;
    for (const DWORD p : who)
        if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p)) {
            char one[80];
            std::snprintf(one, sizeof one, "%s%lu drawing and %lu window objects", s.empty() ? "" : ", ", GetGuiResources(h, GR_GDIOBJECTS), GetGuiResources(h, GR_USEROBJECTS));
            s += one;
            CloseHandle(h);
        }
    return s;
}
/// What a process has asked for itself, in MB, and with `used` how much of that is really in the
/// computer's memory. The Task Manager shows the second.
inline double memoryOf(const vector<DWORD> &who, double *used = nullptr) {
    double sum = 0, set = 0;
    for (const DWORD p : who)
        if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, p)) {
            struct { DWORD cb, faults; SIZE_T peak, now, a, b, c, d, page, pagePeak, own, ownSet; ULONG64 shared; } m{};
            m.cb = sizeof m;
            using Ask = BOOL(WINAPI *)(HANDLE, void *, DWORD);
            static const auto ask = reinterpret_cast<Ask>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo")));
            if (ask && ask(h, &m, sizeof m))
                sum += double(m.own) / 1048576, set += double(m.ownSet) / 1048576;
            CloseHandle(h);
        }
    if (used)
        *used = set;
    return sum;
}
/// Its largest pieces, as "2 x 64 MB".
inline std::string piecesOf(DWORD who) {
    std::map<size_t, int, std::greater<size_t>> all;
    if (const HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, who)) {
        MEMORY_BASIC_INFORMATION m{};
        for (const BYTE *at = nullptr; VirtualQueryEx(h, at, &m, sizeof m) == sizeof m; at = static_cast<const BYTE *>(m.BaseAddress) + m.RegionSize)
            if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && m.RegionSize >= 3u << 20)
                all[m.RegionSize >> 20]++;
        CloseHandle(h);
    }
    std::string s;
    for (const auto &[size, n] : all)
        s += (s.empty() ? "" : ", ") + std::to_string(n) + " x " + std::to_string(size);
    return s + " MB";
}
/// Watches somebody's memory thirty times a second, and says when it jumps and during what.
class Watcher {
    vector<DWORD> who;
    std::atomic<bool> quit{false};
    HANDLE thread = nullptr;
    static DWORD WINAPI look(void *raw) {
        auto &w = *static_cast<Watcher *>(raw);
        double last = memoryOf(w.who);
        for (; !w.quit; Sleep(33)) {
            double used = 0;
            const double here = memoryOf(w.who, &used);
            w.most = std::max(w.most, here), w.mostUsed = std::max(w.mostUsed, used);
            if (std::abs(here - last) < 12)
                continue;
            say("memory from %.0f to %.0f MB, %.0f of it in use, while he is %s: %s", last, here, used, w.during.load(), here > last ? piecesOf(w.who[0]).c_str() : "given back");
            last = here;
        }
        return 0;
    }

  public:
    std::atomic<const char *> during{"beginning"};
    double most = 0, mostUsed = 0;
    explicit Watcher(vector<DWORD> w) : who(std::move(w)) { thread = CreateThread(nullptr, 0, look, this, 0, nullptr); }
    ~Watcher() {
        quit = true;
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
    Watcher(const Watcher &) = delete;
};
/// Processor time of a few processes in percent of one core, and the graphics chip's by what it does.
class Load {
    vector<DWORD> who;
    double cpu = 0, began = 0;
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
    double spent() const {
        double sum = 0;
        for (const DWORD p : who)
            if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p)) {
                FILETIME a, b, k, u;
                if (GetProcessTimes(h, &a, &b, &k, &u))
                    sum += (double(k.dwHighDateTime) + u.dwHighDateTime) * 429.4967296 + (double(k.dwLowDateTime) + u.dwLowDateTime) * 1e-7;
                CloseHandle(h);
            }
        return sum;
    }

  public:
    explicit Load(vector<DWORD> w) : who(std::move(w)) {
        if (PdhOpenQueryW(nullptr, 0, &query) == ERROR_SUCCESS) {
            PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter);
            PdhCollectQueryData(query);
        }
        cpu = spent(), began = now();
    }
    void tell(const char *when) {
        const double used = (spent() - cpu) / (now() - began) * 100;
        std::string chip;
        double all = 0;
        if (query && PdhCollectQueryData(query) == ERROR_SUCCESS) {
            DWORD size = 0, n = 0;
            PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &n, nullptr);
            vector<BYTE> room(size + 64);
            auto *items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(room.data());
            std::map<wstring, double> kinds;
            if (size && PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &n, items) == ERROR_SUCCESS)
                for (DWORD i = 0; i < n; i++) {
                    const wstring name = items[i].szName;
                    if (items[i].FmtValue.CStatus != ERROR_SUCCESS)
                        continue;
                    all += items[i].FmtValue.doubleValue;
                    for (const DWORD p : who)
                        if (name.find(L"pid_" + std::to_wstring(p) + L"_") == 0)
                            kinds[name.substr(name.find(L"engtype_") + 8)] += items[i].FmtValue.doubleValue;
                }
            for (const auto &k : kinds)
                if (k.second > .005) {
                    char s[80];
                    std::snprintf(s, sizeof s, " %s %.1f%%", narrow(k.first).c_str(), k.second);
                    chip += s;
                }
        }
        const double memory = memoryOf(who);
        say("load %s: processor %.1f%% of one core, graphics%s, memory %.0f MB (everybody's graphics: %.1f%%)", when, used, chip.empty() ? " nothing" : chip.c_str(), memory, all);
    }
    ~Load() {
        if (query)
            PdhCloseQuery(query);
    }
};
} // namespace trial
