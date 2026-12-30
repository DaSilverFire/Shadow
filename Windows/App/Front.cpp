#include "ProfileRoot.hpp"
#include "Front.hpp"
#include <dwmapi.h>
#include <imm.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <knownfolders.h>

namespace win {
namespace {
// The UI preview links only window-local input. These references disappear
// at compile time so no cursor guard, raw input or updater can run in it.
#ifdef SHADOW_ROOM_PREVIEW
constexpr bool desktopLinked = false;
#else
constexpr bool desktopLinked = true;
#endif
constexpr wchar_t className[] = SHADOW_WINDOW_CLASS;
constexpr UINT petDialog = WM_APP + 40, petIssue = WM_APP + 41, photoDialog = WM_APP + 43;
constexpr double usualWide = 862, usualHigh = 541, leastWide = 762, leastHigh = 500, margin = 12;
constexpr auto home = SHADOW_SETTINGS;

bool isDark() {
    DWORD light = 1, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}
bool movesLess() {
    BOOL moves = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    return !moves;
}
// Flip-model chains need not report DXGI_STATUS_OCCLUDED. Only a
// foreground client covering the whole page can justify slowing it down.
// A second monitor, a partly visible window and unknown bounds stay live.
bool behindForeground(HWND page) {
    const HWND other = GetForegroundWindow();
    if (!other || other == page || !IsWindowVisible(other) || IsIconic(other) ||
        (GetWindowLongPtrW(page, GWL_EXSTYLE) & WS_EX_TOPMOST) ||
        (GetWindowLongPtrW(other, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)))
        return false;
    const auto bounds = [](HWND w, RECT &r) {
        POINT origin{};
        return GetClientRect(w, &r) && ClientToScreen(w, &origin) && OffsetRect(&r, origin.x, origin.y);
    };
    RECT view{}, above{};
    if (!bounds(page, view) || !bounds(other, above) || !PageTiming::covered(view, above))
        return false;
    DWORD hidden = 0;
    return !(SUCCEEDED(DwmGetWindowAttribute(other, DWMWA_CLOAKED, &hidden, sizeof hidden)) && hidden);
}
/// What a program calls itself, or its file.
wstring nameOf(const wstring &path) {
    wstring name = path.substr(path.find_last_of(L'\\') + 1);
    DWORD none = 0;
    if (const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &none)) {
        vector<BYTE> about(size);
        struct Language {
            WORD language, page;
        } *languages = nullptr;
        UINT n = 0;
        if (GetFileVersionInfoW(path.c_str(), 0, size, about.data()) &&
            VerQueryValueW(about.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void **>(&languages), &n) && n >= sizeof(Language)) {
            wchar_t key[80];
            std::swprintf(key, 80, L"\\StringFileInfo\\%04x%04x\\FileDescription", languages[0].language, languages[0].page);
            wchar_t *text = nullptr;
            if (VerQueryValueW(about.data(), key, reinterpret_cast<void **>(&text), &n) && n > 1 && text && *text)
                return text;
        }
    }
    if (name.size() > 4 && !_wcsicmp(name.c_str() + name.size() - 4, L".exe"))
        name.resize(name.size() - 4);
    return name;
}
wstring small(wstring s) {
    CharLowerBuffW(s.data(), DWORD(s.size()));
    return s;
}
/// A taskbar that hides at an edge of a display until it is needed. The main one says itself where
/// it would be, and for the others there is only the window.
struct Hiding {
    UINT edge = 0;
    LONG deep = 0; // 0 without one
};
Hiding hiding(HMONITOR display, const RECT &all) {
    APPBARDATA bar{};
    bar.cbSize = sizeof bar;
    if (!(SHAppBarMessage(ABM_GETSTATE, &bar) & ABS_AUTOHIDE))
        return {};
    RECT r{};
    bool found = SHAppBarMessage(ABM_GETTASKBARPOS, &bar) && MonitorFromRect(&bar.rc, MONITOR_DEFAULTTONEAREST) == display;
    if (found)
        r = bar.rc;
    for (HWND w = nullptr; !found && (w = FindWindowExW(nullptr, w, L"Shell_SecondaryTrayWnd", nullptr));)
        found = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) == display && GetWindowRect(w, &r);
    const LONG w = r.right - r.left, h = r.bottom - r.top, deep = std::min(w, h);
    if (!found || deep < 4 || deep > 200)
        return {};
    if (w > h)
        return {UINT(r.top + r.bottom > all.top + all.bottom ? ABE_BOTTOM : ABE_TOP), deep};
    return {UINT(r.left + r.right > all.left + all.right ? ABE_RIGHT : ABE_LEFT), deep};
}
void cut(RECT &r, UINT edge, LONG by) {
    switch (edge) {
    case ABE_BOTTOM: r.bottom -= by; break;
    case ABE_TOP: r.top += by; break;
    case ABE_LEFT: r.left += by; break;
    default: r.right -= by;
    }
}
uint32_t buttonOf(UINT m) {
    switch (m) {
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: return SCPrimary;
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: return SCSecondary;
    default: return SCMiddle;
    }
}
} // namespace

Front::Front(Prefs &p, Desktop &d, Program q) : Front(p, std::move(q)) {
    desktop = &d;
}
Front::Front(Prefs &p, Program q) : prefs(p), program(std::move(q)) {
    timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /* high resolution */, TIMER_ALL_ACCESS);
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    window.where = Where::Window;
    panel.where = Where::Panel;
    dark = isDark();
}
Front::~Front() {
    if (isWindowOpen())
        remember();
    for (Pane *p : {&window, &panel})
        if (p->handle)
            DestroyWindow(std::exchange(p->handle, nullptr));
    sleep();
    if (dot)
        DestroyCursor(dot);
    if (timer)
        CloseHandle(timer);
}

// ---- Drawing ----------------------------------------------------------------------------------------
bool Front::wake() {
    if (pages)
        return true;
    if (!studio)
        studio = Studio::open();
    if (!studio)
        return false;
    House h;
    h.preview = !desktop;
    h.live = program.live;
    if (desktopLinked && desktop)
        h.musicBpm = [this] { return desktop->playerTempo(); };
    h.livingDisplays = [] { return int(Display::all().size()); };
    if (desktopLinked && desktop && program.updates) {
        h.updateView = [this] { return program.updates->view(); };
        h.update = [this](updates::Action action) { pendingUpdate = action; };
    }
    h.changed = program.changed;
    h.life = life;
    h.downloads = downloads;
    const auto post = [this](UINT message, WPARAM action) {
        const HWND owner = isWindowOpen() ? window.handle : panel.handle;
        if (owner)
            PostMessageW(owner, message, action, 0);
    };
    h.copy = [this] { copyPet = true; };
    h.photo = [this, post](PhotoOutput output) {
        if (!photo) {
            photo = std::move(output);
            post(photoDialog, 0);
        }
    };
    h.geometryOnly = [post] { post(petDialog, 4); };
    h.resume = [this](PetDraft pending) { resumePet(std::move(pending)); };
    h.pick = [post](bool clips) { post(petDialog, clips ? 3 : 2); };
    h.soundFile = [this]() -> wstring {
        Ref<IFileOpenDialog> dialog;
        if (busy || FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_IFileOpenDialog, dialog.any())))
            throw std::runtime_error("Couldn’t open the audio picker.");
        const COMDLG_FILTERSPEC kinds[] = {
            {L"Audio files", L"*.wav;*.wave;*.mp3;*.m4a;*.flac;*.aif;*.aiff;*.aifc;*.caf"}};
        FILEOPENDIALOGOPTIONS options{};
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_FILEMUSTEXIST |
                           FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT | FOS_NODEREFERENCELINKS);
        dialog->SetTitle(L"Choose a local sound · Up to 30 seconds and 64 MiB");
        dialog->SetOkButtonLabel(L"Use sound");
        dialog->SetFileTypes(1, kinds);
        const HWND owner = isWindowOpen() ? window.handle : panel.handle;
        busy = true;
        const auto result = dialog->Show(owner);
        busy = false;
        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
        Ref<IShellItem> item;
        PWSTR path = nullptr;
        if (FAILED(result) || FAILED(dialog->GetResult(item.put())) ||
            FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path)
            throw std::runtime_error("Choose a local audio file.");
        wstring file(path);
        CoTaskMemFree(path);
        return file;
    };
    h.quit = program.quit;
#ifndef SHADOW_ROOM_PREVIEW
    if (desktop)
        h.status = [this] { return desktop->state().words(); };
    h.cursorAvailable = [this] { return !desktop || desktop->state().cursorAvailable; };
    h.touch = [this] { return desktop && prefs.gestures ? desktop->gesture() : SCGesture{}; };
#endif
    h.petFile = [post](bool save) { post(petDialog, save); };
    h.inviteGuest = [post](int slot, int minutes) {
        post(petDialog, WPARAM(0x10000u | (UINT(slot) << 8) | UINT(minutes)));
    };
    h.issue = [this, post](const wstring &message) {
        issue = message;
        post(petIssue, 0);
    };
    h.audition = [this](const auto &rows) { return choose(rows, false); };
    h.programs = [this] { return choosePrograms(); };
    h.customize = [this](bool fresh) { customize(fresh); };
    pages = std::make_unique<Pages>(*studio, prefs, h);
    pages->page = page;
    pages->ui.reduced = movesLess();
    if (program.live && !openedLiving) {
        openedLiving = true;
        pages->openTool(Pages::Tool::Living);
        page = Page::Studio;
    }
    return true;
}
/// Nobody has looked at it for a while, so all of it can go.
void Front::sleep() {
    drop(window);
    drop(panel);
    pages.reset();
    studio.reset();
}
void Front::drop(Pane &p) {
    if (setAccess->window == p.handle)
        setAccess->update(nullptr, 1, {});
    p.canvas.reset();
    p.size = {};
    if (!p.chain)
        return;
    p.chain = nullptr;
    // It is only gone once the chip has heard of it, and a window can't have two of them.
    studio->immediate()->ClearState();
    studio->immediate()->Flush();
}
/// Somewhere to draw, as large as the window is now.
bool Front::prepare(Pane &p) {
    RECT r{};
    GetClientRect(p.handle, &r);
    const Size want{int(r.right), int(r.bottom)};
    if (want.wide < 1 || want.high < 1)
        return false;
    if (!p.chain) {
        Ref<IDXGIAdapter> adapter;
        Ref<IDXGIFactory2> factory;
        const auto dxgi = Ref<ID3D11Device>(studio->device()).as<IDXGIDevice>();
        if (!dxgi || FAILED(dxgi->GetAdapter(adapter.put())) || FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), factory.any())))
            return false;
        DXGI_SWAP_CHAIN_DESC1 d{};
        d.Width = UINT(want.wide), d.Height = UINT(want.high);
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount = 2;
        d.Scaling = DXGI_SCALING_NONE;
        d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        HRESULT ok = E_FAIL;
        for (const auto how : {DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL, DXGI_SWAP_EFFECT_DISCARD}) {
            d.SwapEffect = how;
            if (how == DXGI_SWAP_EFFECT_DISCARD)
                d.Scaling = DXGI_SCALING_STRETCH, d.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
            if (SUCCEEDED(ok = factory->CreateSwapChainForHwnd(studio->device(), p.handle, &d, nullptr, nullptr, p.chain.put())))
                break;
        }
        if (FAILED(ok)) {
            note("no way to draw in the window: %08lx", ok);
            return false;
        }
        factory->MakeWindowAssociation(p.handle, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
        p.size = want;
    } else if (p.size != want) {
        p.canvas.reset();
        studio->immediate()->ClearState();
        studio->immediate()->Flush();
        if (FAILED(p.chain->ResizeBuffers(0, UINT(want.wide), UINT(want.high), DXGI_FORMAT_UNKNOWN, 0)))
            return false;
        p.size = want;
    }
    if (!p.canvas) {
        Ref<IDXGISurface> surface;
        if (FAILED(p.chain->GetBuffer(0, __uuidof(IDXGISurface), surface.any())))
            return false;
        p.canvas = studio->wrap(surface.get(), 96);
    }
    return p.canvas != nullptr;
}
void Front::paint(Pane &p, bool hidden) {
    if (painting ||
        (!desktop && p.where == Where::Window && panel.handle && IsWindowVisible(panel.handle)) ||
        !wake())
        return;
    const double t = now();
    p.due = t + .25;
    if (!prepare(p)) {
        if (studio && studio->lost())
            sleep();
        return;
    }
    painting = true;
    auto &ui = pages->ui;
    POINT mouse{};
    if ((desktop || ui.in.inside) && GetCursorPos(&mouse)) {
        // Every place the mouse has been, or a quick shake would be missed.
        ui.trail.clear();
        MOUSEMOVEPOINT from{mouse.x & 0xffff, mouse.y & 0xffff, 0, 0}, points[64];
        const int n = lastTrail > 0 && ui.in.inside ? GetMouseMovePointsEx(sizeof from, &from, points, 64, GMMP_USE_DISPLAY_POINTS) : 0;
        const DWORD tick = GetTickCount();
        POINT corner{};
        ClientToScreen(p.handle, &corner);
        for (int i = n - 1; i >= 0; i--) {
            const double at = t - (tick - points[i].time) / 1000.;
            if (at <= lastTrail || at > t || ui.trail.size() >= SCTrailCount)
                continue;
            // Displays to the left or above come as very large numbers.
            const int x = points[i].x > 32767 ? points[i].x - 65536 : points[i].x, y = points[i].y > 32767 ? points[i].y - 65536 : points[i].y;
            ui.trail.push_back({at, {double(x - corner.x), double(y - corner.y)}});
        }
        ScreenToClient(p.handle, &mouse);
        ui.anywhere = {mouse.x / p.k, mouse.y / p.k};
    }
    if (!desktop && !ui.in.inside) {
        ui.trail.clear();
        ui.anywhere = {p.size.wide / p.k * .69, p.size.high / p.k * .66};
    }
    lastTrail = t;
    pages->buttons.large = p.handle == window.handle && IsZoomed(p.handle);
    const uint64_t number = ++pictures;
    const double wait = pages->draw(*p.canvas, p.k, t, p.where, dark);
    painting = false;
    p.due = 0;
    // It may have been closed meanwhile, or a menu was open and others have been shown since.
    if (!p.handle || !(hidden || IsWindowVisible(p.handle)) || !p.chain || number != pictures)
        return;
    setAccess->update(p.handle, p.k, ui.controls);
    // Seen at the edge for a moment while the window is made larger.
    const Tone g = pages->ground(dark);
    const DXGI_RGBA behind{float(g.r), float(g.g), float(g.b), 1};
    p.chain->SetBackgroundColor(&behind);
    const HRESULT shown_ = p.chain->Present(hidden ? 0 : 1, 0);
    if (!pages->isFine() || shown_ == DXGI_ERROR_DEVICE_REMOVED || shown_ == DXGI_ERROR_DEVICE_RESET) {
        note("the window has to be drawn anew: %08lx", shown_);
        sleep();
        p.due = t + .3;
        return;
    }
    DWORD cloak = 0;
    const bool cloaked = SUCCEEDED(DwmGetWindowAttribute(p.handle, DWMWA_CLOAKED, &cloak, sizeof cloak)) && cloak;
    const auto state = desktopLinked && desktop ? desktop->state() : Desktop::State{};
    const auto reason = state.reason;
    bool covered = false;
    // Check geometry at most four times a second while visible. A covered
    // page is rechecked on its next paint, including input and activation.
    if (p.where == Where::Window && !hidden && !cloaked && t >= p.checkCoverAt &&
        (state.inGame || state.follower != GameMode::Away || reason == Desktop::Game ||
         reason == Desktop::OwnCursor || reason == Desktop::Excluded || reason == Desktop::FullScreen ||
         reason == Desktop::Video || reason == Desktop::Crosshair)) {
        covered = behindForeground(p.handle);
        p.checkCoverAt = covered ? 0 : t + .25;
    }
    p.due = t + PageTiming::delay(wait, reason, shown_, cloaked, covered);
    if (page != pages->page) {
        page = pages->page;
        if (p.where == Where::Panel)
            hang();
    }
    // Whatever nobody wanted.
    if (ui.in.key == VK_ESCAPE && p.where == Where::Panel)
        dismiss();
    else if (ui.in.key == 'W' && ui.in.control)
        PostMessageW(p.handle, WM_CLOSE, 0, 0);
}
double Front::tick() {
    if (!painting && !busy && std::exchange(copyPet, false)) {
        if (open() && !pages->isCustomizing()) {
            page = Page::Cats;
            pages->customize(true, true);
            window.due = 0;
        }
    }
    if (desktopLinked && desktop && program.updates && !busy && !painting)
        updateTick();
    if (!painting && !busy && importing.valid() && importing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        finishImport();
    const double t = now();
    if (prefs.living.expire(t)) {
        if (program.live) program.live->changed(prefs);
        window.due = panel.due = 0;
    }
    const double nextStudio = std::min(studioTick(t), prefs.living.nextExpiry(t));
    for (Pane *p : {&window, &panel}) {
        if (!desktop && p->where == Where::Window && panel.handle && IsWindowVisible(panel.handle))
            continue; // Compact preview owns input and rendering while it is open.
        if (!p->handle || !IsWindowVisible(p->handle) || IsIconic(p->handle))
            continue;
        if (t >= p->due || (pages && pages->ui.hasNews()))
            paint(*p);
        const double wait = std::clamp(p->due - now(), 0., std::min(nextStudio, importing.valid() ? .04 : 3600.));
        LARGE_INTEGER l;
        l.QuadPart = -LONGLONG(wait * 1e7) - 1;
        SetWaitableTimer(timer, &l, 0, nullptr, nullptr, FALSE);
        return wait;
    }
    if (importing.valid())
        return .08;
    // A minimized creator can hold unsaved work. Suspend draws until restore,
    // and release the pages only after the actual window is closed.
    if (window.handle)
        return nextStudio;
    if (studio && t - closedAt > 60 && !busy)
        sleep();
    return studio ? std::min(15., nextStudio) : nextStudio;
}
void Front::refresh() {
    dark = isDark();
    if (pages)
        pages->ui.reduced = movesLess();
    for (Pane *p : {&window, &panel}) {
        p->due = p->checkCoverAt = 0;
        if (p->handle)
            light(p->handle);
    }
}
void Front::light(HWND w) {
    const BOOL on = dark;
    DwmSetWindowAttribute(w, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &on, sizeof on);
}

// ---- The window -----------------------------------------------------------------------------------------
double Front::frame(const Pane &p) const {
    const UINT dpi = UINT(std::lround(p.k * 96));
    return GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}
void Front::makeWindow() {
    const HINSTANCE self = GetModuleHandleW(nullptr);
    static const ATOM known_ = [&] {
        WNDCLASSEXW c{};
        c.cbSize = sizeof c;
        c.lpfnWndProc = procedure<Where::Window>;
        c.hInstance = self;
        c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        c.lpszClassName = className;
        const auto icon = [&](int side) { return static_cast<HICON>(LoadImageW(self, MAKEINTRESOURCEW(1), IMAGE_ICON, side, side, 0)); };
        c.hIcon = icon(GetSystemMetrics(SM_CXICON)), c.hIconSm = icon(GetSystemMetrics(SM_CXSMICON));
        return RegisterClassExW(&c);
    }();
    if (!known_)
        return;
    // Where it was the last time, or in the middle of the display with the pointer.
    WINDOWPLACEMENT was{};
    DWORD size = sizeof was;
    POINT mouse{};
    GetCursorPos(&mouse);
    HMONITOR display = MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY);
    const bool known = RegGetValueW(HKEY_CURRENT_USER, home, L"Window", RRF_RT_REG_BINARY, nullptr, &was, &size) == ERROR_SUCCESS && size == sizeof was &&
                       was.length == sizeof was && MonitorFromRect(&was.rcNormalPosition, MONITOR_DEFAULTTONULL);
    if (known)
        display = MonitorFromRect(&was.rcNormalPosition, MONITOR_DEFAULTTONEAREST);
    MONITORINFO about{};
    about.cbSize = sizeof about;
    GetMonitorInfoW(display, &about);
    window.k = 1;
    const DWORD style = WS_OVERLAPPEDWINDOW;
    // Made on that display first, as only then does it know how fine that is.
    window.handle = CreateWindowExW(0, className, SHADOW_WINDOW_TITLE, style, about.rcWork.left + 40,
                                    about.rcWork.top + 40, 400, 300, nullptr, nullptr, self, this);
    if (!window.handle)
        return;
    DragAcceptFiles(window.handle, TRUE);
    window.k = GetDpiForWindow(window.handle) / 96.;
    light(window.handle);
    const double f = frame(window);
    const RECT &work = about.rcWork;
    if (known) {
        large = was.showCmd == SW_SHOWMAXIMIZED;
        was.showCmd = SW_HIDE;
        SetWindowPlacement(window.handle, &was);
    } else {
        const int w = std::min<int>(int(std::lround(usualWide * window.k + 2 * f)), work.right - work.left),
                  h = std::min<int>(int(std::lround(usualHigh * window.k + f)), work.bottom - work.top);
        SetWindowPos(window.handle, nullptr, work.left + (work.right - work.left - w) / 2, work.top + (work.bottom - work.top - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    SetWindowPos(window.handle, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
bool Front::open() {
    dismiss();
    if (!wake())
        return false;
    if (!window.handle)
        makeWindow();
    if (!window.handle)
        return false;
    if (IsIconic(window.handle))
        ShowWindow(window.handle, SW_RESTORE);
    else if (!IsWindowVisible(window.handle)) {
        pages->page = page;
        shown(window, true);
        paint(window, true); // so that it doesn't come up empty
        ShowWindow(window.handle, std::exchange(large, false) ? SW_SHOWMAXIMIZED : SW_SHOW);
        window.due = 0;
    }
    SetForegroundWindow(window.handle);
    return true;
}
void Front::customize(bool fresh) {
    if (!open())
        return;
    page = Page::Cats;
    pages->customize(fresh);
    window.due = 0;
}
void Front::remember() {
    WINDOWPLACEMENT p{};
    p.length = sizeof p;
    if (window.handle && GetWindowPlacement(window.handle, &p))
        RegSetKeyValueW(HKEY_CURRENT_USER, home, L"Window", REG_BINARY, &p, sizeof p);
}
/// He is on the page himself there, so the one on the desktop keeps away.
void Front::shown(Pane &p, bool there) {
    if (desktopLinked && desktop)
        desktop->home(p.handle, there);
    p.due = p.checkCoverAt = 0;
    if (there)
        return;
    if (pages)
        pages->leave();
    if (setAccess->window == p.handle)
        setAccess->update(nullptr, 1, {});
    if (p.where == Where::Window)
        drop(p); // the window itself goes next. The panel stays for the next time
    closedAt = now();
}
void Front::close() {
    if (!isWindowOpen())
        return;
    remember();
    ShowWindow(window.handle, SW_HIDE);
    shown(window, false);
    DestroyWindow(std::exchange(window.handle, nullptr));
    program.closed();
}

// ---- The panel ---------------------------------------------------------------------------------------------
void Front::makePanel() {
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.lpfnWndProc = procedure<Where::Panel>;
    c.hInstance = GetModuleHandleW(nullptr);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = SHADOW_PANEL_CLASS;
    c.style = CS_DROPSHADOW; // where Windows has no other one for it
    RegisterClassExW(&c); // once, as there is one panel for as long as the program runs
    panel.handle =
        CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, c.lpszClassName, SHADOW_WINDOW_TITLE, WS_POPUP,
                        head.left, head.top, 10, 10, nullptr, nullptr, c.hInstance, this);
    if (!panel.handle)
        return;
    const int rounded = 2;
    DwmSetWindowAttribute(panel.handle, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &rounded, sizeof rounded);
    light(panel.handle);
}
/// By his head, and always inside of the display. The edge next to the taskbar stays where it is
/// while the panel gets higher or lower.
void Front::hang() {
    MONITORINFO m{};
    m.cbSize = sizeof m;
    const HMONITOR display = MonitorFromRect(&head, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(display, &m);
    RECT work = m.rcWork;
    if (const Hiding bar = hiding(display, m.rcMonitor); bar.deep) // it is out right now, or he couldn't have been clicked
        cut(work, bar.edge, bar.deep);
    UINT dpi = 96, same = 96;
    GetDpiForMonitor(display, MDT_EFFECTIVE_DPI, &dpi, &same);
    const double k = dpi / 96., gap = margin * k;
    double most = 0;
    for (const Page p : {Page::Cats, Page::Play, Page::Studio, Page::Settings})
        most = std::max(most, Pages::height(p));
    // Smaller if the display is so low that it would not fit.
    panel.k = std::min(k, (work.bottom - work.top - 2 * gap) / most);
    const int w = int(std::lround(Pages::panelWide * panel.k)), h = int(std::lround(Pages::height(page) * panel.k));
    const int middle = (head.left + head.right) / 2, high = (head.top + head.bottom) / 2;
    const int x = std::clamp<int>(middle - w / 2, int(work.left + gap), std::max<int>(int(work.left + gap), int(work.right - gap) - w));
    const bool above = high > (work.top + work.bottom) / 2;
    const int y = above ? int(work.bottom - gap) - h : int(work.top + gap);
    SetWindowPos(panel.handle, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    panel.due = 0;
}
bool Front::fromTray(const RECT &r) {
    if (!desktop && (busy || painting || importing.valid()))
        return false;
    if (window.handle && (IsWindowVisible(window.handle) || IsIconic(window.handle)) &&
        (desktop || (pages && (pages->isCustomizing() || pages->browsing || pages->choosingFamily() ||
                               pages->inPhoto() || pages->inDrawing() || pages->inRhythm() ||
                               pages->inSounds() || pages->keyPage || pages->inMoves()))))
        return open();
    if (panel.handle && IsWindowVisible(panel.handle)) {
        dismiss();
        return true;
    }
    // It closes as soon as the click lands outside of it, and his head is outside.
    if (now() - dismissedAt < .3)
        return true;
    head = r;
    if (!wake())
        return false;
    if (!panel.handle)
        makePanel();
    if (!panel.handle)
        return false;
    if (!desktop)
        pages->leave();
    hang();
    pages->page = page;
    shown(panel, true);
    paint(panel, true);
    ShowWindow(panel.handle, SW_SHOWNA);
    panel.due = 0;
    SetForegroundWindow(panel.handle);
    SetFocus(panel.handle);
    return true;
}
void Front::dismiss() {
    if (!panel.handle || !IsWindowVisible(panel.handle))
        return;
    ShowWindow(panel.handle, SW_HIDE);
    shown(panel, false);
    if (!desktop)
        window.due = 0;
    dismissedAt = now();
}

// ---- What Windows has to say ---------------------------------------------------------------------------------
template <Where target> LRESULT CALLBACK Front::procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_NCCREATE)
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(b)->lpCreateParams));
    auto *self = reinterpret_cast<Front *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (!self)
        return DefWindowProcW(w, m, a, b);
    // Bind the destination at class registration. A long class name must
    // never make the main window overwrite the tray panel's handle.
    Pane &p = target == Where::Window ? self->window : self->panel;
    if (m == WM_NCCREATE)
        p.handle = w;
    // On its way out it means nothing to anybody any more.
    return p.handle == w ? self->event(p, m, a, b) : DefWindowProcW(w, m, a, b);
}
/// The pages reach up to the top edge. Its free part moves the window, as in any other.
LRESULT Front::touch(Pane &p, LPARAM screen) {
    POINT at{GET_X_LPARAM(screen), GET_Y_LPARAM(screen)};
    ScreenToClient(p.handle, &at);
    RECT r{};
    GetClientRect(p.handle, &r);
    const double x = at.x / p.k, y = at.y / p.k, wide = r.right / p.k;
    if (y < Pages::buttonHigh && x >= wide - 3 * Pages::buttonWide && x < wide && y >= (IsZoomed(p.handle) ? 0 : 1))
        return x < wide - 2 * Pages::buttonWide ? HTMINBUTTON : x < wide - Pages::buttonWide ? HTMAXBUTTON : HTCLOSE;
    if (!IsZoomed(p.handle) && at.y < frame(p) * .7) {
        const double corner = 2 * frame(p);
        return at.x < corner ? HTTOPLEFT : at.x > r.right - corner ? HTTOPRIGHT : HTTOP;
    }
    return y < Pages::head && pages && pages->isFree({x, y}) ? HTCAPTION : HTCLIENT;
}
void Front::feedMouse(Pane &p, Event::Kind kind, LPARAM b, uint32_t button) {
    if (!pages)
        return;
    Event e;
    e.kind = kind;
    e.at = {GET_X_LPARAM(b) / p.k, GET_Y_LPARAM(b) / p.k};
    e.button = button;
    e.clicks = clicks;
    // Message times count milliseconds and wrap. Take the unsigned difference
    // before converting to the frame clock so a busy renderer can't stretch a flick.
    const DWORD sent = static_cast<DWORD>(GetMessageTime());
    e.time = now() - (GetTickCount() - sent) * .001;
    e.shift = GetKeyState(VK_SHIFT) < 0;
    e.control = GetKeyState(VK_CONTROL) < 0;
    e.space = GetKeyState(VK_SPACE) < 0;
    pages->ui.feed(e);
    p.due = std::min(p.due, now());
}
bool Front::pointTool(Pane &p, Spot cursor, bool held) {
    if (!pages)
        return false;
    const Arrow shape = pages->toolAt(cursor, held);
    if (shape == Arrow::None ||
        (desktopLinked && desktop && desktop->state().reason == Desktop::Snipping))
        return false;
    const UINT dpi = UINT(std::lround(p.k * 96));
    const DWORD role = 0x10000u + static_cast<DWORD>(shape);
    if (!dot || dotRole != role || dotFor != dpi || dotLike != prefs.dot) {
        const auto next = Pointer::tool(dpi, shape, prefs.dot);
        if (!next)
            return false;
        SetCursor(next);
        if (dot)
            DestroyCursor(dot);
        dot = next;
        dotRole = role;
        dotFor = dpi;
        dotLike = prefs.dot;
    } else
        SetCursor(dot);
    return true;
}
LRESULT Front::event(Pane &p, UINT m, WPARAM a, LPARAM b) {
    const HWND w = p.handle;
    const bool isWindow = p.where == Where::Window;
    switch (m) {
    case WM_GETOBJECT:
        if (setAccess->window == w && LONG(b) == LONG(OBJID_CLIENT) && !setAccess->items.empty())
            return setAccess->object(a);
        break;
    case SetAccess::request:
        if (setAccess->window == w && pages && IsWindowVisible(w) && pages->ui.assist(Id(a), b != 0))
            p.due = 0;
        return 0;
    case WM_NCCALCSIZE:
        if (isWindow && a) {
            // The usual frame at the sides and below, but nothing above.
            auto &r = reinterpret_cast<NCCALCSIZE_PARAMS *>(b)->rgrc[0];
            const LONG top = r.top;
            DefWindowProcW(w, m, a, b);
            r.top = top;
            if (IsZoomed(w)) {
                r.top += LONG(frame(p));
                // A taskbar that hides needs a line to come out of.
                MONITORINFO i{};
                i.cbSize = sizeof i;
                GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &i);
                if (const Hiding bar = hiding(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), i.rcMonitor); bar.deep)
                    cut(r, bar.edge, 2);
            }
            return 0;
        }
        break;
    case WM_NCHITTEST:
        if (isWindow) {
            const LRESULT r = DefWindowProcW(w, m, a, b);
            return r == HTCLIENT || r == HTCAPTION || r == HTSYSMENU || r == HTMINBUTTON || r == HTMAXBUTTON || r == HTCLOSE || r == HTTOP ? touch(p, b) : r;
        }
        return HTCLIENT;
    case WM_NCMOUSEMOVE:
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONUP: {
        if (!isWindow || !pages)
            break;
        const int over = a == HTMINBUTTON ? 0 : a == HTMAXBUTTON ? 1 : a == HTCLOSE ? 2 : -1;
        auto &s = pages->buttons;
        if (s.lit != over)
            p.due = 0;
        s.lit = over;
        TRACKMOUSEEVENT track{sizeof track, TME_LEAVE | TME_NONCLIENT, w, 0};
        TrackMouseEvent(&track);
        if (m == WM_NCMOUSEMOVE) {
            // He follows the pointer up here as well.
            POINT at{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
            ScreenToClient(w, &at);
            feedMouse(p, over < 0 ? Event::Move : Event::Leave, MAKELPARAM(at.x, at.y));
            break; // Windows 11 has to hear of it, too. It shows places for the window over the middle one
        }
        if (over < 0)
            break;
        p.due = 0;
        if (m == WM_NCLBUTTONDOWN) {
            s.down = over;
            return 0;
        }
        if (std::exchange(s.down, -1) == over)
            PostMessageW(w, WM_SYSCOMMAND, over == 0 ? SC_MINIMIZE : over == 1 ? IsZoomed(w) ? SC_RESTORE : SC_MAXIMIZE : SC_CLOSE, b);
        return 0;
    }
    case WM_NCMOUSELEAVE:
        if (pages) {
            pages->buttons.lit = -1;
            pages->ui.feed({Event::Leave});
            p.due = 0;
        }
        break;
    case WM_GETMINMAXINFO:
        if (isWindow) {
            auto *i = reinterpret_cast<MINMAXINFO *>(b);
            i->ptMinTrackSize = {LONG(leastWide * p.k + 2 * frame(p)), LONG(leastHigh * p.k + frame(p))};
            return 0;
        }
        break;
    case WM_DPICHANGED:
        if (isWindow) {
            p.k = LOWORD(a) / 96.;
            const auto *r = reinterpret_cast<const RECT *>(b);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_SIZE:
        p.due = p.checkCoverAt = 0;
        if (a == SIZE_MINIMIZED) {
            if (pages) {
                pages->stopRhythmDemo();
                pages->stopSounds();
                pages->stopMoves();
                pages->ui.forget();
            }
        } else if (p.chain) // at once, or the page would lag behind its frame
            paint(p);
        return 0;
    case WM_ENTERSIZEMOVE:
    case WM_ENTERMENULOOP: // Windows has a loop of its own now, and he goes on moving in it
        SetTimer(w, 1, 10, nullptr);
        break;
    case WM_EXITSIZEMOVE:
        remember();
        [[fallthrough]];
    case WM_EXITMENULOOP: KillTimer(w, 1); break;
    case WM_TIMER: tick(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT s;
        BeginPaint(w, &s);
        EndPaint(w, &s);
        p.due = 0;
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(b) == HTCLIENT) {
            // In his room he is the pointer, also while the rest of Windows has its arrow.
            HCURSOR c = LoadCursorW(nullptr, pages && pages->ui.overWords() ? IDC_IBEAM : IDC_ARROW);
            POINT point{};
            const bool located = pages && GetCursorPos(&point) && ScreenToClient(w, &point);
            const Spot cursor{point.x / p.k, point.y / p.k};
            if (located && pointTool(p, cursor, (GetKeyState(VK_LBUTTON) & 0x8000) != 0))
                return TRUE;
            if (located && pages->onDivider(cursor))
                c = LoadCursorW(nullptr, IDC_SIZEWE);
            else if (located && prefs.enabled && prefs.pointerTheme.enabled &&
                     (pages->page != Page::Play || (desktopLinked && desktop))) {
                const DWORD role = pages->themeRole(cursor);
                if (!desktopLinked || !desktop) {
                    // An isolated preview changes only its own client cursor.
                    const UINT dpi = UINT(std::lround(p.k * 96));
                    const auto style = prefs.pointerTheme.style();
                    if (!dot || dotFor != dpi || dotRole != role || dotLike != style) {
                        if (dot)
                            DestroyCursor(dot);
                        dot = Pointer::themed(dotFor = dpi, dotRole = role, dotLike = style);
                    }
                    if (dot)
                        c = dot;
                } else if (const auto native = LoadCursorW(nullptr, MAKEINTRESOURCEW(role)))
                    c = native;
            }
            else if (pages && pages->wantsDot() &&
                     (!desktopLinked || !desktop ||
                      (!desktop->hasDot() && desktop->state().reason != Desktop::Snipping))) {
                const UINT dpi = UINT(std::lround(p.k * 96));
                if (!dot || dotFor != dpi || dotRole || !(dotLike == prefs.dot)) {
                    if (dot)
                        DestroyCursor(dot);
                    dotRole = 0;
                    dot = Pointer::make(dotFor = dpi, dotLike = prefs.dot);
                }
                c = dot ? dot : c;
            }
            SetCursor(c);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: {
        if (pages && pages->buttons.lit >= 0)
            pages->buttons.lit = -1;
        TRACKMOUSEEVENT track{sizeof track, TME_LEAVE, w, 0};
        TrackMouseEvent(&track);
        feedMouse(p, Event::Move, b);
        return 0;
    }
    case WM_MOUSELEAVE:
        feedMouse(p, Event::Leave, 0);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN: {
        const uint32_t button = buttonOf(m);
        const POINT at{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
        const bool again = button == pressedButton && now() - pressedAt < GetDoubleClickTime() / 1000. &&
                           std::abs(at.x - pressedWhere.x) <= GetSystemMetrics(SM_CXDOUBLECLK) && std::abs(at.y - pressedWhere.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
        clicks = again ? clicks + 1 : 1;
        pressedAt = now(), pressedWhere = at, pressedButton = button;
        SetCapture(w);
        feedMouse(p, Event::Down, b, button);
        // Captured drags do not receive another WM_SETCURSOR until the
        // mouse moves. Curl immediately, including a press without motion.
        if (button == SCPrimary)
            pointTool(p, {at.x / p.k, at.y / p.k}, true);
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
        feedMouse(p, Event::Up, b, buttonOf(m));
        if (!(a & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)))
            ReleaseCapture();
        if (m == WM_LBUTTONUP && dotRole >= 0x10000 && GetCursor() == dot &&
            !pointTool(p, {GET_X_LPARAM(b) / p.k, GET_Y_LPARAM(b) / p.k}, false))
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        return 0;
    case WM_CANCELMODE:
        if (pages && pages->inMoves())
            pages->stopMoves();
        break;
    case WM_CAPTURECHANGED: // a click elsewhere, or a menu, took over
        if (b && reinterpret_cast<HWND>(b) != w && pages && pages->inMoves() &&
            pages->ui.isDown(id("move pad")))
            pages->stopMoves();
        if (pages && reinterpret_cast<HWND>(b) != w && (pages->ui.in.held & 7u) && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
            for (const uint32_t one : {uint32_t(SCPrimary), uint32_t(SCSecondary), uint32_t(SCMiddle)})
                if (pages->ui.in.held & one)
                    pages->ui.feed({Event::Up, pages->ui.in.at, one});
        return 0;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
        if (pages) {
            POINT at{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
            ScreenToClient(w, &at);
            Event e;
            e.kind = Event::Wheel;
            e.at = {at.x / p.k, at.y / p.k};
            const double by = GET_WHEEL_DELTA_WPARAM(a) / double(WHEEL_DELTA) * 100;
            (m == WM_MOUSEWHEEL ? e.wheel : e.across) = m == WM_MOUSEWHEEL ? -by : by;
            pages->ui.feed(e);
            p.due = 0;
        }
        return 0;
    case petDialog:
        if (isWindow || IsWindowVisible(w)) {
            if ((a & 0x10000) && pages && pages->inLiving())
                petFile(false, {}, false, int(a >> 8) & 0xff, int(a & 255));
            else if (a == 4) petFile(false, {}, true);
            else if (a >= 2) moreFiles(a == 3);
            else petFile(a != 0);
        }
        return 0;
    case photoDialog:
        if (photo && !busy && !painting && pages && pages->inPhoto() && IsWindowVisible(w))
            finishPhoto(w);
        else
            photo.reset();
        p.due = 0;
        return 0;
    case petIssue:
        if ((isWindow || IsWindowVisible(w)) && !issue.empty()) {
            const auto message = std::exchange(issue, {});
            const bool was = std::exchange(busy, true);
            MessageBoxW(w, message.c_str(), L"Shadow", MB_OK | MB_ICONINFORMATION);
            busy = was;
        }
        return 0;
    case WM_DROPFILES: {
        const HDROP drop = reinterpret_cast<HDROP>(a);
        const UINT count = DragQueryFileW(drop, 0xffffffff, nullptr, 0);
        const UINT n = count == 1 ? DragQueryFileW(drop, 0, nullptr, 0) : 0;
        wstring path;
        if (n && n < 32768) {
            path.resize(n + 1);
            path.resize(DragQueryFileW(drop, 0, path.data(), n + 1));
        }
        DragFinish(drop);
        if (isWindow && !path.empty() && small(std::filesystem::path(path).extension().wstring()) == L".shadowpack") {
            try {
                downloads->choosePack(path);
                if (!pages->isCustomizing() && !pages->browsing) pages->browse();
            } catch (const std::exception &e) {
                MessageBoxW(w, wide(e.what()).c_str(), L"Choose a pet pack", MB_OK | MB_ICONINFORMATION);
            }
            p.due = 0;
        } else if (isWindow && !path.empty())
            petFile(false, path);
        else if (isWindow)
            MessageBoxW(w, L"Drop one .shadowpet, .glb, .obj or .shadowpack file at a time.", L"Import a pet", MB_OK);
        return 0;
    }
    case WM_KEYDOWN:
        if (pages && pages->inPhoto() && GetKeyState(VK_CONTROL) < 0 &&
            (a == 'O' || ((a == 'S' || a == 'C') && (b & (1LL << 30)))))
            return 0;
        if (isWindow && !(pages && pages->inPhoto()) && (a == 'O' || a == 'S') &&
            GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
            if (pages && pages->choosingFamily())
                return 0;
            if (!(b & (1LL << 30)))
                PostMessageW(w, petDialog, a == 'S', 0);
            return 0;
        }
        if (pages) {
            Event e;
            e.kind = Event::Key;
            e.at = pages->ui.in.at;
            e.key = UINT(a);
            e.shift = GetKeyState(VK_SHIFT) < 0;
            e.control = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0; // or it is AltGr
            pages->ui.feed(e);
            p.due = 0;
        }
        return 0;
    case WM_CHAR:
        if (pages && letters::typed(wchar_t(a))) {
            Event e;
            e.kind = Event::Letter;
            e.at = pages->ui.in.at;
            e.key = UINT(a);
            pages->ui.feed(e);
            p.due = 0;
        }
        return 0;
    case WM_IME_STARTCOMPOSITION: // where its letters are put together
        if (const auto at = pages ? pages->ui.caret() : std::nullopt)
            if (const HIMC c = ImmGetContext(w)) {
                COMPOSITIONFORM f{};
                f.dwStyle = CFS_POINT;
                f.ptCurrentPos = {LONG(at->x * p.k), LONG(at->y * p.k)};
                ImmSetCompositionWindow(c, &f);
                ImmReleaseContext(w, c);
            }
        break;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_ACTIVATE:
        p.due = p.checkCoverAt = 0;
        if (pages && LOWORD(a) == WA_INACTIVE) pages->stopMoves();
        if (isWindow) {
            if (pages)
                pages->buttons.active = LOWORD(a) != WA_INACTIVE;
        } else if (LOWORD(a) == WA_INACTIVE && !busy)
            dismiss(); // it goes away as soon as you turn to something else
        break;
    case WM_CLOSE:
        isWindow ? close() : dismiss();
        return 0;
    case WM_NCACTIVATE:
        if (isWindow) // or some versions of Windows draw a title bar over the page
            return DefWindowProcW(w, m, a, -1);
        break;
    }
    return DefWindowProcW(w, m, a, b);
}

// ---- Choosing ---------------------------------------------------------------------------------------------------
int Front::choose(const vector<wstring> &rows, bool redraw, HWND tray) {
    const HWND owner = tray ? tray : panel.handle && IsWindowVisible(panel.handle) ? panel.handle : window.handle;
    const HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < rows.size(); i++)
        rows[i].empty() ? AppendMenuW(m, MF_SEPARATOR, 0, nullptr) : AppendMenuW(m, MF_STRING, UINT(i + 1), inMenu(rows[i]).c_str());
    POINT p{};
    GetCursorPos(&p);
    // He goes on moving behind it.
    busy = true;
    const bool was = std::exchange(painting, !redraw);
    const int chosen = int(TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, owner, nullptr));
    painting = was;
    busy = false;
    DestroyMenu(m);
    return chosen - 1;
}
void Front::showGames(int tab) {
    if (busy || importing.valid() || (pages && pages->isCustomizing()) || !open())
        return;
    pages->leave();
    pages->page = page = Page::Settings;
    pages->gamesPage(tab);
    window.due = 0;
}

namespace {
using AppMap = std::map<wstring, wstring>;
AppMap runningPrograms(bool follow) {
    struct Scan {
        bool follow;
        AppMap apps;
    } found{follow};
    EnumWindows(
        [](HWND w, LPARAM data) -> BOOL {
            auto &scan = *reinterpret_cast<Scan *>(data);
            DWORD cloaked = 0;
            if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER) ||
                (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) ||
                (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) &&
                 cloaked))
                return TRUE;
            auto p = win::Program::from(w);
            if (p.exe.empty() || p.process == GetCurrentProcessId() || p.exe == L"explorer.exe" ||
                p.exe == L"applicationframehost.exe" || p.exe == L"textinputhost.exe")
                return TRUE;
            const auto key = scan.follow ? p.identity() : p.exe;
            if (!key.empty() && !scan.apps.contains(key))
                scan.apps[key] = nameOf(p.path);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return std::move(found.apps);
}
// The Start menu's installed application list includes Store and classic
// programs. Only read an application's own name and launch identity, and
// only when the user has opened this picker.
AppMap installedPrograms() {
    AppMap result;
    Ref<IShellItem> folder;
    Ref<IEnumShellItems> list;
    if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_IShellItem,
                                    folder.any())) ||
        FAILED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_IEnumShellItems, list.any())))
        return result;
    const PROPERTYKEY target{
        {0xb9b4b3fc, 0x2b51, 0x4a42, {0xb5, 0xd8, 0x32, 0x41, 0x46, 0xaf, 0xcf, 0x25}}, 2};
    const PROPERTYKEY aumid{
        {0x9f4c2855, 0x9f79, 0x4b39, {0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3}}, 5};
    for (;;) {
        Ref<IShellItem> item;
        ULONG count = 0;
        if (list->Next(1, item.put(), &count) != S_OK || !count || !item)
            break;
        auto object = item.as<IShellItem2>();
        if (!object)
            continue;
        auto property = [&](const PROPERTYKEY &key) {
            wchar_t *p = nullptr;
            wstring value;
            if (SUCCEEDED(object->GetString(key, &p)) && p)
                value = small(p);
            CoTaskMemFree(p);
            return value;
        };
        auto app = property(aumid);
        wstring id;
        if (!app.empty() && win::Program::validId(L"app:" + app))
            id = L"app:" + app;
        else
            id = win::Program::fileId(property(target));
        if (id.empty())
            continue;
        wchar_t *name = nullptr;
        if (SUCCEEDED(object->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) && name && *name)
            result[id] = name;
        CoTaskMemFree(name);
    }
    return result;
}
} // namespace
bool Front::followFromTray(HWND owner, bool installed) {
    if (busy || importing.valid())
        return false;
    const auto before = prefs.followed.size();
    for (const auto &[identity, name] : choosePrograms(owner, installed))
        prefs.follow(identity, name);
    return before != prefs.followed.size();
}
vector<std::pair<wstring, wstring>> Front::choosePrograms(HWND tray, bool fromInstalled) {
    const bool art = !tray && pages && pages->inDrawing();
    const bool rhythm = !tray && pages && pages->inRhythm();
    const bool player = rhythm && pages->pickingPlayer();
    const bool follow = tray || art || rhythm || (pages && pages->pickingFollow());
    const bool installed = tray ? fromInstalled : follow && pages->pickingInstalled;
    auto programs = installed ? installedPrograms() : runningPrograms(follow);
    const auto self = win::Program::fileId(thisFile());
    vector<std::pair<wstring, wstring>> all;
    for (const auto &[key, name] : programs) {
        if (rhythm
                ? key == self || (player ? (prefs.rhythm.player && prefs.rhythm.player->identity == key)
                                         : prefs.rhythm.rules.contains(key))
            : art    ? key == self || prefs.drawing.extra.contains(key) ||
                           DrawingTools::fallback(key.substr(key.find_last_of(L'\\') + 1), key)
            : follow ? key == self || prefs.followed.contains(key)
                     : prefs.excluded.contains(key) ||
                           (pages && pages->aiming && prefs.sight.games.contains(key)))
            continue;
        all.emplace_back(key, name);
    }
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) {
        return CompareStringOrdinal(a.second.c_str(), -1, b.second.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
    if (rhythm)
        std::stable_sort(all.begin(), all.end(), [player](const auto &a, const auto &b) {
            if (player)
                return MusicPlayer::suggested(a.first) > MusicPlayer::suggested(b.first);
            return RhythmGames::suggestion(a.first, a.second) < RhythmGames::suggestion(b.first, b.second);
        });
    vector<wstring> rows;
    // Disambiguate two installations with identical file descriptions.
    for (size_t i = 0; i < all.size(); ++i) {
        const auto &[key, name] = all[i];
        const bool same =
            (i > 0 && all[i - 1].second == name) || (i + 1 < all.size() && all[i + 1].second == name);
        rows.push_back(same ? name + L" · " + key.substr(follow ? key.find(L':') + 1 : 0) : name);
    }
    if (!rows.empty())
        rows.push_back({});
    rows.push_back(L"Choose an .exe file…");
    int chosen = 0;
    if (rows.size() > 29) {
        vector<wstring> groups;
        for (size_t i = 0; i < all.size(); i += 22) {
            const auto last = std::min(i + 21, all.size() - 1);
            groups.push_back(all[i].second.substr(0, 18) + L"  –  " + all[last].second.substr(0, 18));
        }
        const auto file = groups.size();
        groups.push_back(rows.back());
        const int group = choose(groups, true, tray);
        if (group < 0)
            return {};
        if (size_t(group) == file)
            chosen = int(rows.size() - 1);
        else {
            const auto begin = rows.begin() + 22 * group;
            const int i =
                choose(vector<wstring>(begin, begin + std::min<size_t>(22, all.size() - 22 * group)), true, tray);
            if (i < 0)
                return {};
            chosen = 22 * group + i;
        }
    } else if (rows.size() > 1)
        chosen = choose(rows, true, tray);
    if (chosen < 0)
        return {};
    if (chosen < int(all.size()))
        return {all[size_t(chosen)]};
    Ref<IFileOpenDialog> dialog;
    Ref<IShellItem> item;
    wchar_t *path = nullptr;
    vector<std::pair<wstring, wstring>> out;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileOpenDialog, dialog.any())))
        return out;
    const COMDLG_FILTERSPEC kinds[] = {{L"Programs", L"*.exe"}};
    dialog->SetFileTypes(1, kinds);
    dialog->SetTitle(player                   ? L"Choose a music player or browser"
                     : rhythm                 ? L"Add a rhythm game"
                     : art                    ? L"Add a drawing app"
                     : follow                 ? L"Follow this app"
                     : pages && pages->aiming ? L"Add a game"
                                              : L"Make way in this app");
    dialog->SetOkButtonLabel(L"Add");
    const HWND owner = tray ? tray : panel.handle && IsWindowVisible(panel.handle) ? panel.handle : window.handle;
    busy = true;
    const bool was = std::exchange(painting, false);
    if (SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(item.put())) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
        const wstring file = path;
        const auto id = win::Program::fileId(file);
        if (!id.empty() && id != self)
            out.emplace_back(follow ? id : small(file.substr(file.find_last_of(L'\\') + 1)),
                             nameOf(file));
        CoTaskMemFree(path);
    }
    painting = was;
    busy = false;
    if (owner)
        SetForegroundWindow(owner);
    return out;
}
} // namespace win
