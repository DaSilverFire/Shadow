#include "World.hpp"
#include "Taskbar.hpp"
#include "ScreenSurvey.hpp"
#include "Pointer.hpp"
#include <audiopolicy.h>
#include <appmodel.h>
#include <dwmapi.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <shobjidl.h>
#include <tuple>

namespace win {
// ---- Displays ---------------------------------------------------------------------------
vector<Display> Display::all() {
    vector<Display> found;
    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR m, HDC, LPRECT, LPARAM to) -> BOOL {
            MONITORINFO i{};
            i.cbSize = sizeof i;
            if (!GetMonitorInfoW(m, &i))
                return TRUE;
            const auto box = [](const RECT &r) { return SCDisplay{double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)}; };
            UINT x = 96, y = 96;
            GetDpiForMonitor(m, MDT_EFFECTIVE_DPI, &x, &y);
            Display d;
            d.limits = box(i.rcMonitor), d.open = box(i.rcWork), d.scale = std::clamp(x / 96., .5, 5.);
            d.autoHide = autoHideEdges(m, i.rcMonitor);
            auto &all = *reinterpret_cast<vector<Display> *>(to);
            // The main one first.
            all.insert(i.dwFlags & MONITORINFOF_PRIMARY ? all.begin() : all.end(), d);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found;
}
int Display::at(const vector<Display> &all, SCPoint p) {
    vector<SCDisplay> limits;
    for (const auto &d : all)
        limits.push_back(d.limits);
    return limits.empty() ? -1 : sc_display_at(p, limits.data(), int32_t(limits.size()));
}

// ---- Other programs ------------------------------------------------------------------------
Program Program::inFront() {
    return from(GetForegroundWindow());
}
Program Program::from(HWND root) {
    Program p;
    p.window = root;
    if (!p.window || !GetWindowThreadProcessId(p.window, &p.process) || !p.process)
        return p;
    // Hosted Store apps have a shell frame. Use the actual application's
    // CoreWindow process, never a rule for ApplicationFrameHost itself.
    wchar_t kind[64]{};
    if (GetClassNameW(root, kind, 64) && !std::wcscmp(kind, L"ApplicationFrameWindow")) {
        if (const HWND core = FindWindowExW(root, nullptr, L"Windows.UI.Core.CoreWindow", nullptr)) {
            DWORD owner{};
            GetWindowThreadProcessId(core, &owner);
            if (owner)
                p.process = owner;
        }
    }
    const auto window = p.window;
    p = processInfo(p.process);
    p.window = window;
    return p;
}
Program Program::processInfo(DWORD pid) {
    Program p;
    p.process = pid;
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.process);
    if (!h)
        return p;
    wchar_t path[2048];
    DWORD n = 2048;
    if (QueryFullProcessImageNameW(h, 0, path, &n)) {
        CharLowerBuffW(path, n);
        p.path.assign(path, n);
        p.exe = p.path.substr(p.path.find_last_of(L'\\') + 1);
    }
    WCHAR package[256]{};
    UINT32 length = std::size(package);
    if (GetApplicationUserModelId(h, &length, package) == ERROR_SUCCESS && length > 1) {
        CharLowerBuffW(package, length - 1);
        p.appId = package;
    }
    CloseHandle(h);
    return p;
}
bool Program::validId(const wstring &s) {
    if (s.empty() || s.size() > 4096 || s.find_first_of(L"*?\r\n\t") != wstring::npos ||
        s.find(L'\0') != wstring::npos)
        return false;
    if (s.starts_with(L"app:"))
        return s.size() > 6 && s.find(L'!') != wstring::npos && s.find_first_of(L"\\/") == wstring::npos;
    return s.starts_with(L"file:") && s.size() > 10 && s.ends_with(L".exe") &&
           (s.substr(6, 2) == L":\\" || s.substr(5, 2) == L"\\\\") && s.find(L"\\..\\") == wstring::npos;
}
wstring Program::fileId(wstring path) {
    if (path.empty())
        return {};
    std::replace(path.begin(), path.end(), L'/', L'\\');
    CharLowerBuffW(path.data(), DWORD(path.size()));
    wstring key = L"file:" + path;
    return validId(key) ? key : wstring{};
}
wstring Program::identity() const {
    if (exe == L"applicationframehost.exe" || process == GetCurrentProcessId())
        return {};
    if (!appId.empty() && validId(L"app:" + appId))
        return L"app:" + appId;
    return fileId(path);
}
bool Program::fills(const vector<Display> &displays) const {
    if (!window || !IsWindowVisible(window) || IsIconic(window) || window == GetShellWindow() ||
        window == GetDesktopWindow() || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TRANSPARENT))
        return false;
    wchar_t kind[64]{};
    GetClassNameW(window, kind, 64);
    if (!std::wcscmp(kind, L"WorkerW") || !std::wcscmp(kind, L"Progman") ||
        !std::wcscmp(kind, L"Shell_TrayWnd") || !std::wcscmp(kind, L"Shell_SecondaryTrayWnd"))
        return false;
    RECT box{};
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &box, sizeof box)) &&
        !GetWindowRect(window, &box))
        return false;
    const bool zoomed = IsZoomed(window);
    return fills(displays, box, zoomed, zoomed ? GetWindowLongPtrW(window, GWL_STYLE) : 0);
}
bool Program::fills(const vector<Display> &displays, RECT box, bool maximized, LONG_PTR style) const {
    // With an auto-hidden taskbar a maximized browser can be within two
    // pixels of every edge while still having its ordinary window frame.
    if (maximized && (style & (WS_THICKFRAME | WS_CAPTION)) && ScreenMap::browser(exe))
        return false;
    for (auto &d : displays) {
        const auto &b = d.limits;
        if (ScreenMap::covers(box, b))
            return true;
    }
    return false;
}
/// Held inside a window, as many games do with the pointer.
bool pointerConfined() {
    RECT r{};
    if (!GetClipCursor(&r))
        return false;
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    return r.left > x + 1 || r.top > y + 1 || r.right < x + GetSystemMetrics(SM_CXVIRTUALSCREEN) - 1 ||
           r.bottom < y + GetSystemMetrics(SM_CYVIRTUALSCREEN) - 1;
}
namespace {
bool among(const wstring &one, std::initializer_list<const wchar_t *> all) {
    return std::any_of(all.begin(), all.end(), [&](const wchar_t *a) { return one == a; });
}
bool coversDisplay(HWND w) {
    RECT r{};
    MONITORINFO i{};
    i.cbSize = sizeof i;
    return GetWindowRect(w, &r) && GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &i) && r.left <= i.rcMonitor.left &&
           r.top <= i.rcMonitor.top && r.right >= i.rcMonitor.right && r.bottom >= i.rcMonitor.bottom;
}
/// They have shapes of their own for dragging a map or a column, and are no games.
bool isEveryday(const wstring &exe) {
    if (ScreenMap::browser(exe))
        return true;
    return among(exe, {L"msedgewebview2.exe",
                       L"explorer.exe",
                       L"searchhost.exe",
                       L"startmenuexperiencehost.exe",
                       L"shellexperiencehost.exe",
                       L"applicationframehost.exe",
                       L"excel.exe",
                       L"winword.exe",
                       L"powerpnt.exe",
                       L"outlook.exe",
                       L"olk.exe",
                       L"onenote.exe",
                       L"msaccess.exe",
                       L"visio.exe",
                       L"ms-teams.exe",
                       L"teams.exe",
                       L"t3 code.exe",
                       L"t3 code (beta).exe",
                       L"t3-code.exe",
                       L"t3code.exe",
                       L"code.exe",
                       L"cursor.exe",
                       L"devenv.exe",
                       L"notepad.exe",
                       L"notepad++.exe",
                       L"windowsterminal.exe",
                       L"discord.exe",
                       L"slack.exe",
                       L"spotify.exe",
                       L"steam.exe",
                       L"steamwebhelper.exe",
                       L"whatsapp.exe",
                       L"telegram.exe",
                       L"claude.exe",
                       L"chatgpt.exe",
                       L"obsidian.exe",
                       L"notion.exe",
                       L"figma.exe",
                       L"soffice.bin",
                       L"acrobat.exe",
                       L"acrord32.exe",
                       L"photos.exe",
                       L"microsoft.photos.exe",
                       L"photoviewer.exe",
                       L"mspaint.exe",
                       L"paintdotnet.exe",
                       L"i_view64.exe",
                       L"i_view32.exe",
                       L"taskmgr.exe",
                       L"systemsettings.exe",
                       L"mstsc.exe"});
}
} // namespace

bool desktopTools(const wstring &exe) {
    return isEveryday(exe);
}

bool isGame(const Program &p) {
    if (p.process == GetCurrentProcessId())
        return false;
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    if (p.path.empty() || isEveryday(p.exe))
        return false;
    // The shell hint applies to the whole desktop. It cannot turn an
    // unrelated, windowed foreground program into the game on another screen.
    if (coversDisplay(p.window) && SUCCEEDED(SHQueryUserNotificationState(&state)) &&
        state == QUNS_RUNNING_D3D_FULL_SCREEN)
        return true;
    for (const auto *place : {L"\\steamapps\\common\\", L"\\epic games\\", L"\\gog galaxy\\games\\", L"\\gog games\\", L"\\xboxgames\\",
                              L"\\riot games\\", L"\\ea games\\", L"\\origin games\\", L"\\ubisoft game launcher\\games\\"})
        if (p.path.find(place) != wstring::npos && p.path.find(L"launcher\\") == wstring::npos && p.path.find(L"\\riot client\\") == wstring::npos)
            return true;
    if (p.exe.find(L"-win64-shipping.exe") != wstring::npos ||
        among(p.exe, {L"robloxplayerbeta.exe", L"minecraft.windows.exe", L"league of legends.exe", L"valorant.exe", L"fortniteclient-win64-shipping.exe",
                      L"wow.exe", L"cs2.exe", L"csgo.exe", L"dota2.exe", L"overwatch.exe", L"gta5.exe", L"gta5_enhanced.exe", L"rdr2.exe", L"osu!.exe",
                      L"genshinimpact.exe", L"starrail.exe", L"zenlesszonezero.exe", L"terraria.exe", L"stardew valley.exe", L"hollow_knight.exe",
                      L"rocketleague.exe", L"eldenring.exe", L"factorio.exe", L"balatro.exe", L"geometrydash.exe"}))
        return true;
    wchar_t kind[120] = {};
    GetClassNameW(p.window, kind, 120);
    // Minecraft is only a Java program, but one with a window made for games.
    if (among(p.exe, {L"javaw.exe", L"java.exe"}) && !std::wcsncmp(kind, L"GLFW", 4))
        return true;
    // Anything else that has a display to itself and doesn't let the pointer off it.
    return coversDisplay(p.window) && pointerConfined();
}
Shape shapeOf(const Program &p) {
    CURSORINFO c{};
    c.cbSize = sizeof c;
    if (!GetCursorInfo(&c))
        return Shape::Ordinary;
    if (c.flags == 0)
        return Shape::None;
    if (c.flags != CURSOR_SHOWING || !c.hCursor || isEveryday(p.exe))
        return Shape::Ordinary; // hidden because of a pen or a finger
    static HCURSOR last = nullptr;
    static Shape said = Shape::Ordinary;
    static ULONGLONG until = 0;
    const auto now = GetTickCount64();
    if (c.hCursor == last && now < until)
        return said;
    last = c.hCursor;
    until = now + 1250;
    if (Pointer::isOrdinary(c.hCursor) || clientCursor(c.hCursor).shape != Arrow::None)
        return said = Shape::Ordinary;
    // Out of one of Windows' own libraries it is as good as one with a name: for dragging, or in a
    // text field.
    ICONINFOEXW i{};
    i.cbSize = sizeof i;
    if (GetIconInfoExW(c.hCursor, &i)) {
        for (const HBITMAP b : {i.hbmMask, i.hbmColor})
            if (b)
                DeleteObject(b);
        wchar_t windows[MAX_PATH] = {};
        const UINT n = GetWindowsDirectoryW(windows, MAX_PATH);
        if (n && !_wcsnicmp(i.szModName, windows, n))
            return said = Shape::Ordinary;
    }
    return said = Shape::Own;
}

double Manners::patience() const {
    const auto t = times.find(program);
    return std::min(45., 2.6 * std::pow(2, double(std::max(0, (t == times.end() ? 0 : t->second) - 1))));
}
void Manners::enter(const Program &p, bool confined) {
    const auto &name = p.path.empty() ? p.exe : p.path;
    // Players hide the cursor, and switching tabs needn't change the HWND.
    // A browser game can still take over while it confines the pointer.
    const bool watch = confined || !ScreenMap::browser(p.exe);
    if (name == program && observing == watch)
        return;
    observing = watch;
    program = name;
    forget();
}
void Manners::forget() {
    makingWay = false;
    signs = ordinary = 0;
    stuck = 0;
}
bool Manners::look(Shape shape, bool moved, int reports, bool atEdge, bool pressed, double elapsed) {
    if (!observing)
        return false;
    // Dragging a knob holds the pointer, and so does pushing against the edge.
    stuck = moved || atEdge || pressed ? 0 : stuck + std::max(0, reports);
    const bool caught = stuck >= 14;
    if (pressed || !(moved || (caught && reports > 0)))
        return false;
    if (shape != Shape::Ordinary || caught) {
        signs += elapsed;
        ordinary = 0;
    } else {
        signs = std::max(0., signs - 1.5 * elapsed);
        ordinary += elapsed;
    }
    if (!makingWay && signs >= (times[program] > 1 ? .35 : .9)) {
        makingWay = true;
        ordinary = 0;
        times[program]++;
        return true;
    }
    if (makingWay && ordinary >= patience()) {
        makingWay = false;
        signs = 0;
        return true;
    }
    return false;
}

bool Retreat::operator==(const Retreat &o) const {
    return seat == o.seat && std::hypot(at.x - o.at.x, at.y - o.at.y) < 2 && std::hypot(look.x - o.look.x, look.y - o.look.y) < 2;
}
Retreat Retreat::plan(SCPoint here, double size, int game, const vector<Display> &displays,
                      const std::set<int> &occupied) {
    if (game < 0 || game >= int(displays.size()))
        return {-1, {here.x - 4000, here.y}, here};
    const auto show = displays[size_t(game)].limits;
    const SCPoint look{show.left + show.width / 2, show.top + show.height / 2};
    // Adjacent displays all have a gap of zero. Measure from where the pet
    // leaves, projected onto the game if the window moved to another screen.
    const double x0 = std::clamp(here.x, show.left, show.left + show.width);
    const double y0 = std::clamp(here.y, show.top, show.top + show.height);
    const auto rank = [&](const SCDisplay &a) {
        const double dx = x0 - std::clamp(x0, a.left, a.left + a.width);
        const double dy = y0 - std::clamp(y0, a.top, a.top + a.height);
        const double x = std::min(a.left + a.width, show.left + show.width) - std::max(a.left, show.left);
        const double y = std::min(a.top + a.height, show.top + show.height) - std::max(a.top, show.top);
        // Only break equal distances by the shared edge and physical layout.
        return std::tuple(dx * dx + dy * dy, -std::max(x, y), a.left, a.top);
    };
    int seat = -1;
    for (int i = 0; i < int(displays.size()); i++) {
        const auto &d = displays[size_t(i)].limits;
        if (i == game || occupied.count(i) || d.width <= 0 || d.height <= 0 ||
            (d.left == show.left && d.top == show.top && d.width == show.width &&
             d.height == show.height))
            continue;
        if (seat < 0 || rank(d) < rank(displays[size_t(seat)].limits))
            seat = i;
    }
    if (seat < 0) {
        // Off by the nearer side, and far enough that nothing of him is left to see.
        const double beyond = 2.6 * size;
        return {-1, {here.x - show.left < show.width / 2 ? show.left - beyond : show.left + show.width + beyond, here.y}, look};
    }
    const auto room = displays[size_t(seat)].open;
    size *= displays[size_t(seat)].scale / displays[size_t(game)].scale;
    const double margin = std::min(.62 * size, room.width / 2), left = room.left + margin, right = room.left + room.width - margin;
    const double middle = room.left + room.width / 2;
    const double beside = std::abs(look.x - middle) / (show.width + room.width);
    const double above = std::abs(look.y - room.top - room.height / 2) / (show.height + room.height);
    const double x = beside >= above ? (look.x > middle ? right : left) : std::clamp(look.x, left, right);
    return {seat, {x, room.top + room.height - .36 * size}, look};
}
SCPoint Retreat::outside(SCPoint p, const SCDisplay &d, double size) {
    const double beyond = 1.7 * size;
    return {p.x - d.left < d.width / 2 ? d.left - beyond : d.left + d.width + beyond, p.y};
}
int displayOf(HWND w, const vector<Display> &displays) {
    RECT r{};
    if (!w || !GetWindowRect(w, &r))
        return -1;
    int best = -1;
    double most = 0;
    for (int i = 0; i < int(displays.size()); i++) {
        const auto &d = displays[size_t(i)].limits;
        const double x = std::min(double(r.right), d.left + d.width) - std::max(double(r.left), d.left);
        const double y = std::min(double(r.bottom), d.top + d.height) - std::max(double(r.top), d.top);
        if (x > 0 && y > 0 && x * y > most)
            most = x * y, best = i;
    }
    return best;
}

bool isUnderWindows(const RECT &place, POINT mouse) {
    // Every window has a layer, and 1 is the one for programs. Microsoft doesn't write about the
    // function that tells, but it has been there since Windows 8.
    using Ask = BOOL(WINAPI *)(HWND, DWORD *);
    static const auto ask = reinterpret_cast<Ask>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetWindowBand")));
    if (!ask)
        return false;
    HWND last = nullptr;
    const auto above = [&](POINT p) {
        const HWND w = WindowFromPoint(p); // he lets everything through himself
        if (!w || w == last)
            return false;
        last = w;
        DWORD layer = 0;
        return ask(GetAncestor(w, GA_ROOT), &layer) && layer > 1;
    };
    if (above(mouse))
        return true;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 3; x++)
            if (above({LONG(mix(place.left, place.right, (x + .5) / 3)), LONG(mix(place.top, place.bottom, (y + .5) / 4))}))
                return true;
    return false;
}

// ---- Menus ------------------------------------------------------------------------------------
namespace {
struct Raised {
    HWND window;
    RECT box;
    bool menu; // one that Windows itself made
};
vector<Raised> raisedWindows() {
    vector<Raised> all;
    EnumWindows(
        [](HWND w, LPARAM to) -> BOOL {
            if (!IsWindowVisible(w))
                return TRUE;
            wchar_t kind[64] = {};
            GetClassNameW(w, kind, 64);
            const bool menu = !std::wcscmp(kind, L"#32768");
            const LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE), more = GetWindowLongPtrW(w, GWL_EXSTYLE);
            if (!menu) {
                DWORD process = 0;
                GetWindowThreadProcessId(w, &process);
                // It has no title, floats, and can be clicked.
                if (process == GetCurrentProcessId() || (style & WS_CAPTION) == WS_CAPTION || (more & WS_EX_TRANSPARENT) ||
                    !((more & (WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) || GetWindow(w, GW_OWNER)))
                    return TRUE;
                DWORD cloaked = 0;
                if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked)
                    return TRUE;
            }
            RECT r{};
            if (GetWindowRect(w, &r) && r.right - r.left > 24 && r.bottom - r.top > 12)
                reinterpret_cast<vector<Raised> *>(to)->push_back({w, r, menu});
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&all));
    return all;
}
} // namespace
void Menus::update(double t, double pressed) {
    if (pressed > last) {
        last = pressed;
        before.clear();
        for (const auto &w : raisedWindows())
            if (!w.menu && !open.count(w.window))
                before.push_back(w.window);
        asked = t - 1;
    }
    if (!(expecting(t) ? t - asked > .04 : isOpen() && t - asked > .12))
        return;
    asked = t;
    std::map<HWND, RECT> found;
    for (const auto &w : raisedWindows()) {
        const bool fresh = expecting(t) && std::find(before.begin(), before.end(), w.window) == before.end() && w.box.right - w.box.left < 1400;
        if (w.menu || open.count(w.window) || fresh)
            found[w.window] = w.box;
    }
    open = found;
}
/// On a menu, or so close that he would cover its first lines.
bool Menus::holds(POINT p, double scale) const {
    const int room = int(8 * scale);
    return std::any_of(open.begin(), open.end(), [&](const auto &w) {
        RECT r = w.second;
        InflateRect(&r, room, room);
        return PtInRect(&r, p);
    });
}

// ---- Sound --------------------------------------------------------------------------------------
/// IAudioMeterInformation, which the headers of MinGW only mention. It must not go into the
/// nameless part below: nobody else could have made one then, so the compiler would replace every
/// call to it with a call to nothing. script/windows.sh looks for such calls.
struct Meter : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32, float *) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD *) = 0;
};
namespace {
const IID volumeCallbackID = __uuidof(IAudioEndpointVolumeCallback);
constexpr IID meterID{0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64}};
struct VolumeListener final : IAudioEndpointVolumeCallback {
    std::atomic<ULONG> count{1};
    std::atomic<float> &pending;
    const HANDLE stir;
    float level = -1;
    BOOL muted = FALSE;
    VolumeListener(std::atomic<float> &v, HANDLE s) : pending(v), stir(s) {}
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --count;
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (id != IID_IUnknown && id != volumeCallbackID) {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        *out = static_cast<IAudioEndpointVolumeCallback *>(this);
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA d) override {
        if (d && std::isfinite(d->fMasterVolume) && (d->fMasterVolume != level || d->bMuted != muted)) {
            const bool first = level < 0;
            level = d->fMasterVolume, muted = d->bMuted;
            if (!first) {
                pending = muted ? 0.f : std::clamp(level, 0.f, 1.f);
                SetEvent(stir);
            }
        }
        return S_OK;
    }
    virtual ~VolumeListener() = default;
};
bool isPlayer(DWORD process) {
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
    if (!h)
        return false;
    wchar_t path[2048];
    DWORD n = 2048;
    const bool ok = QueryFullProcessImageNameW(h, 0, path, &n);
    CloseHandle(h);
    if (!ok)
        return false;
    CharLowerBuffW(path, n);
    const wstring exe = wstring(path, n).substr(wstring(path, n).find_last_of(L'\\') + 1);
    return among(exe, {L"spotify.exe", L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"vivaldi.exe", L"arc.exe",
                       L"zen.exe", L"applemusic.exe", L"itunes.exe", L"amplibraryagent.exe", L"vlc.exe", L"wmplayer.exe",
                       L"microsoft.media.player.exe", L"video.ui.exe", L"music.ui.exe", L"foobar2000.exe", L"winamp.exe", L"musicbee.exe",
                       L"aimp.exe", L"tidal.exe", L"tidalplayer.exe", L"deezer.exe", L"amazon music.exe", L"plex.exe", L"plexamp.exe",
                       L"mpc-hc64.exe", L"mpc-be64.exe", L"mpv.exe", L"potplayermini64.exe", L"cider.exe", L"soundcloud.exe",
                       L"youtube music.exe", L"youtube music desktop app.exe"});
}
bool sounding(IMMDevice *device, DWORD target = 0) {
    Ref<IAudioSessionManager2> manager;
    Ref<IAudioSessionEnumerator> all;
    int n = 0;
    if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.any())) ||
        FAILED(manager->GetSessionEnumerator(all.put())) || FAILED(all->GetCount(&n)))
        return false;
    for (int i = 0; i < n; i++) {
        Ref<IAudioSessionControl> one;
        AudioSessionState state = AudioSessionStateInactive;
        if (FAILED(all->GetSession(i, one.put())) || FAILED(one->GetState(&state)) || state != AudioSessionStateActive)
            continue;
        const auto more = one.as<IAudioSessionControl2>();
        Ref<Meter> meter;
        one->QueryInterface(meterID, meter.any());
        DWORD process = 0;
        float peak = 0;
        if (!more || !meter) continue;
        const auto ownership = more->GetProcessId(&process);
        // Shared sessions cannot prove that the selected game is audible.
        if (FAILED(ownership) || (target && (ownership != S_OK || target != process))) continue;
        if (SUCCEEDED(meter->GetPeakValue(&peak)) && peak > .0004f &&
            (target || isPlayer(process)))
            return true;
    }
    return false;
}
} // namespace
bool gamePlaying(DWORD process) {
    if (!process || process == GetCurrentProcessId()) return false;
    Ref<IMMDeviceEnumerator> devices;
    Ref<IMMDeviceCollection> outputs;
    UINT count = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), devices.any())) ||
        FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, outputs.put())) ||
        FAILED(outputs->GetCount(&count)))
        return false;
    for (UINT i = 0; i < count; ++i) {
        Ref<IMMDevice> output;
        if (SUCCEEDED(outputs->Item(i, output.put())) && sounding(output.get(), process))
            return true;
    }
    return false;
}
PlayerOutput musicOutput(const wstring &identity, const vector<wstring> &excluded, DWORD prefer) {
    if (!Program::validId(identity))
        return {};
    Ref<IMMDeviceEnumerator> devices;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), devices.any())))
        return {};
    // Browsers normally play through a different PID than the one owning
    // the visible window. Only accept an exact package ID or full image
    // path, and never a shared session, title, substring or friendly name.
    PlayerOutput result{};
    for (auto flow : {eRender, eCapture}) {
        if (flow == eCapture && !result.pid)
            break;
        Ref<IMMDeviceCollection> endpoints;
        UINT count = 0;
        if (FAILED(devices->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, endpoints.put())) ||
            FAILED(endpoints->GetCount(&count)))
            return {};
        for (UINT i = 0; i < count; ++i) {
            Ref<IMMDevice> device;
            Ref<IAudioSessionManager2> manager;
            Ref<IAudioSessionEnumerator> all;
            int n = 0;
            if (FAILED(endpoints->Item(i, device.put())) ||
                FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                        manager.any())) ||
                FAILED(manager->GetSessionEnumerator(all.put())) || FAILED(all->GetCount(&n))) {
                if (flow == eCapture)
                    return {};
                continue;
            }
            for (int j = 0; j < n; ++j) {
                Ref<IAudioSessionControl> session;
                AudioSessionState state{};
                if (FAILED(all->GetSession(j, session.put())) || FAILED(session->GetState(&state)) ||
                    state != AudioSessionStateActive)
                    continue;
                const auto info = session.as<IAudioSessionControl2>();
                DWORD pid = 0;
                if (!info || info->GetProcessId(&pid) != S_OK || !pid || pid == GetCurrentProcessId())
                    continue;
                const auto p = Program::processInfo(pid);
                if (p.identity() != identity || p.exe.empty())
                    continue;
                // Avoid dancing to a call. Only the session state is checked
                // on input endpoints. Never open an input stream or meter.
                if (flow == eCapture ||
                    std::find(excluded.begin(), excluded.end(), p.exe) != excluded.end())
                    return {};
                Ref<Meter> level;
                float peak = 0;
                session->QueryInterface(meterID, level.any());
                const bool on = level && SUCCEEDED(level->GetPeakValue(&peak)) && peak > .0004f;
                if ((on && (!result.audible || pid == prefer)) || (!result.pid && pid == prefer))
                    result = {pid, on};
            }
        }
    }
    return result;
}
Ears::Ears(HANDLE s) : quit(CreateEventW(nullptr, TRUE, FALSE, nullptr)), stir(s) { thread = CreateThread(nullptr, 0, run, this, 0, nullptr); }
Ears::~Ears() {
    SetEvent(quit);
    if (thread) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    CloseHandle(quit);
}
DWORD WINAPI Ears::run(void *raw) {
    auto *self = static_cast<Ears *>(raw);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        return 1;
    {
        Ref<IMMDeviceEnumerator> devices;
        CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), devices.any());
        Ref<IMMDevice> device;
        Ref<IAudioEndpointVolume> volume;
        VolumeListener *listener = nullptr;
        wstring name;
        const auto leave = [&] {
            if (volume && listener)
                volume->UnregisterControlChangeNotify(listener);
            if (listener)
                listener->Release();
            listener = nullptr;
            volume = nullptr;
        };
        int score = 0;
        while (devices && WaitForSingleObject(self->quit, 2000) == WAIT_TIMEOUT) {
            // Headphones may have been put in since.
            Ref<IMMDevice> current;
            LPWSTR id = nullptr;
            if (FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, current.put())) || FAILED(current->GetId(&id))) {
                self->playing = false;
                continue;
            }
            const wstring here = id;
            CoTaskMemFree(id);
            if (here != name) {
                leave();
                name = here;
                device = current;
                if (SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, volume.any()))) {
                    listener = new VolumeListener(self->volume, self->stir);
                    volume->GetMasterVolumeLevelScalar(&listener->level);
                    volume->GetMute(&listener->muted);
                    volume->RegisterControlChangeNotify(listener);
                }
            }
            // A chime or the gap between two songs is not worth sitting up for.
            score = self->wanted && sounding(device.get()) ? std::min(3, score + 1) : std::max(0, score - 1);
            const bool on = self->wanted && (self->playing ? score > 0 : score > 1);
            if (on != self->playing) {
                note(on ? "there is music" : "the music is over");
                self->playing = on;
                SetEvent(self->stir);
            }
        }
        leave();
    }
    CoUninitialize();
    return 0;
}

Battery::Event Battery::look() {
    SYSTEM_POWER_STATUS s{};
    if (!GetSystemPowerStatus(&s))
        return Nothing;
    saving = s.SystemStatusFlag == 1;
    if (s.BatteryFlag & 128 || s.BatteryLifePercent > 100) { // there is none
        tired = false;
        return Nothing;
    }
    const bool plugged = s.ACLineStatus == 1, low = !plugged && s.BatteryLifePercent <= (tired ? 22 : 20);
    Event e = Nothing;
    if (low != tired) {
        tired = low;
        if (known || low)
            e = low ? Low : Fine;
    }
    if (known && plugged && !charger)
        e = PluggedIn;
    charger = plugged;
    known = true;
    return e;
}
} // namespace win
