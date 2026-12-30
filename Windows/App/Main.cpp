// The program: one copy of it, his head in the notification area, and what belongs to the whole
// session. A second copy only waits for this one to end. See Pointer.hpp.
#include "Front.hpp"
#include "Visibility.hpp"
#include "FollowMenu.hpp"
#include "PetFiles.hpp"
#include <shellapi.h>
#include <wtsapi32.h>

namespace win {
namespace {
constexpr UINT trayMessage = WM_APP + 1, stateMessage = WM_APP + 2, openMessage = WM_APP + 3;
constexpr wchar_t className[] = L"ShadowApp";
enum Command : UINT {
    Toggle = 100,
    UseCursor,
    CursorOnly,
    Pin,
    Window,
    Customize,
    SoundOn,
    Quit,
    Edges,
    PlayCostume,
    ImportPet,
    ExportPet,
    Updates,
    GameFrom = 200,
    DotFrom = 220,
    CatFrom = 2000,
    SizeFrom = 3000,
    SpeedFrom = 3100,
    SenseFrom = 3200,
    SitFrom = 3300,
    SleepFrom = 3400
};
constexpr double speeds[] = {.5, .75, 1, 1.25, 1.5, 2}, senses[] = {.5, .75, 1, 1.25, 1.5, 2},
                 sits[] = {1, 2, 5, 10, 15, 30, 60}, sleeps[] = {15, 30, 45, 60, 90, 120, 180, 240, 300};
/// What a second copy can ask of the first.
enum Wish : WPARAM { Show, Go, Pop };

/// What Windows really is. Its usual answer depends on what a program says about itself.
OSVERSIONINFOW version() {
    using Ask = LONG(WINAPI *)(OSVERSIONINFOW *);
    OSVERSIONINFOW v{};
    v.dwOSVersionInfoSize = sizeof v;
    if (const auto ask = reinterpret_cast<Ask>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"))))
        ask(&v);
    return v;
}
/// His menu is as light or dark as those of the Explorer. There is no official way to ask for that.
/// But every Windows since 1903 has had this one, and that is how other programs do it.
void darkMenus(bool again) {
    if (version().dwBuildNumber < 18362)
        return;
    static const HMODULE theme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!theme)
        return;
    if (!again)
        if (const auto prefer = reinterpret_cast<int(WINAPI *)(int)>(reinterpret_cast<void *>(GetProcAddress(theme, MAKEINTRESOURCEA(135)))))
            prefer(1); // whatever is chosen for apps
    if (const auto forget = reinterpret_cast<void(WINAPI *)()>(reinterpret_cast<void *>(GetProcAddress(theme, MAKEINTRESOURCEA(136)))))
        forget();
}

class App {
    HWND window = nullptr;
    Prefs prefs = Prefs::load();
    updates::Manager updater;
    std::unique_ptr<Desktop> desktop;
    std::unique_ptr<Front> front;
    NOTIFYICONDATAW tray{};
    HICON head = nullptr;
    const UINT taskbarMade = RegisterWindowMessageW(L"TaskbarCreated");
    bool inTray = false;
    SCSpecies trayFamily = SCSpeciesCat;
    vector<wstring> listed; // everybody in the menu, in this order

  public:
    int run(bool quiet, int argc, wchar_t **argv) {
        WNDCLASSW c{};
        c.lpfnWndProc = procedure;
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = className;
        RegisterClassW(&c);
        window = CreateWindowExW(WS_EX_TOOLWINDOW, className, L"Shadow", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, this);
        if (!window)
            return 1;
        if (const auto *who = prefs.file(); who && who->name != prefs.base(prefs.cat))
            prefs.cat = who->name; // it was one that is no longer there
        WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION);
        RegisterPowerSettingNotification(window, &consoleDisplay, DEVICE_NOTIFY_WINDOW_HANDLE);
        desktop = std::make_unique<Desktop>(prefs, [w = window] { PostMessageW(w, stateMessage, 0, 0); });
        front = std::make_unique<Front>(prefs, *desktop, Front::Program{[this] { changed(); }, [this] { stillHere(); }, [w = window] { PostMessageW(w, WM_CLOSE, 0, 0); }, &updater, [this] { label(); }});
        moveIn();
        keys::attach(window);
        keys::bindings().sync(true);
        const bool restored = argc == 2 && !std::wcscmp(argv[1], L"--shadow-update-restored");
        const bool updated = argc == 3 && !std::wcscmp(argv[1], L"--updated-shadow");
        if (updated || restored) {
            updater.relaunched(restored);
            if (!front->open()) {
                DestroyWindow(window);
                return 1;
            }
            front->showUpdates(false);
            updates::signalReady(argc, argv);
        } else if (!quiet)
            front->open();
        for (MSG m{};;) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) {
                    keys::detach();
                    front.reset();
                    desktop.reset(); // the arrow goes back first
                    return int(m.wParam);
                }
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            // The pages are drawn in between, and the clock says when the next picture is due.
            const HANDLE clock = front->clock();
            const double nextFrame = front->tick();
            const double wait = std::min(nextFrame, updater.wait());
            MsgWaitForMultipleObjectsEx(1, &clock, wait > 1000 ? INFINITE : DWORD(std::ceil(wait * 1000)) + 1, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }

  private:
    static constexpr GUID consoleDisplay{0x6fe69556, 0x704a, 0x47a0, {0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}};
    static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
        if (m == WM_NCCREATE)
            SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(b)->lpCreateParams));
        auto *app = reinterpret_cast<App *>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (app && !app->window)
            app->window = w;
        return app ? app->event(m, a, b) : DefWindowProcW(w, m, a, b);
    }
    LRESULT event(UINT m, WPARAM a, LPARAM b) {
        if (m == taskbarMade) { // Explorer was started again, and has forgotten everybody
            inTray = false;
            if (desktop) desktop->displaysChanged();
            moveIn();
            return 0;
        }
        switch (m) {
        case WM_HOTKEY:
        case keys::macro:
            if (desktop && front && keys::handle(m, a, b, prefs.enabled)) changed();
            return 0;
        case trayMessage:
            if (LOWORD(b) == WM_LBUTTONUP && front) {
                if (!front->fromTray(whereHeIs()))
                    menu();
            } else if (LOWORD(b) == WM_RBUTTONUP || LOWORD(b) == WM_CONTEXTMENU)
                menu();
            return 0;
        case stateMessage:
            label();
            if (front)
                front->refresh();
            return 0;
        case openMessage:
            if (a == Go)
                DestroyWindow(window);
            else if (a == Pop)
                desktop ? desktop->pop() : void();
            else if (front && !front->open())
                menu();
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            desktop ? desktop->displaysChanged() : void();
            return 0;
        case WM_SETTINGCHANGE:
            if (desktop) {
                if (a == SPI_SETCURSORS)
                    desktop->pointersReloaded();
                else if (a == SPI_SETCLIENTAREAANIMATION)
                    desktop->use(prefs);
                else if (a == SPI_SETWORKAREA)
                    desktop->displaysChanged();
            }
            if (b && !std::wcscmp(reinterpret_cast<const wchar_t *>(b), L"ImmersiveColorSet")) {
                darkMenus(true);
                moveIn();
            }
            if (front)
                front->refresh();
            return 0;
        case WM_POWERBROADCAST:
            if (!desktop)
                return TRUE;
            if (a == PBT_APMPOWERSTATUSCHANGE)
                desktop->powerChanged();
            else if (a == PBT_APMRESUMEAUTOMATIC || a == PBT_APMRESUMESUSPEND)
                desktop->away(false);
            else if (a == PBT_APMSUSPEND)
                desktop->away(true);
            else if (a == PBT_POWERSETTINGCHANGE) {
                const auto *s = reinterpret_cast<const POWERBROADCAST_SETTING *>(b);
                if (s && IsEqualGUID(s->PowerSetting, consoleDisplay))
                    desktop->away(s->Data[0] == 0);
            }
            return TRUE;
        case WM_WTSSESSION_CHANGE:
            if (a == WTS_SESSION_LOCK || a == WTS_CONSOLE_DISCONNECT || a == WTS_REMOTE_DISCONNECT)
                keys::bindings().sync(false);
            if (a == WTS_SESSION_UNLOCK || a == WTS_CONSOLE_CONNECT || a == WTS_REMOTE_CONNECT)
                keys::bindings().sync(true);
            if (desktop && (a == WTS_SESSION_LOCK || a == WTS_CONSOLE_DISCONNECT || a == WTS_REMOTE_DISCONNECT))
                desktop->away(true);
            if (desktop && (a == WTS_SESSION_UNLOCK || a == WTS_CONSOLE_CONNECT || a == WTS_REMOTE_CONNECT)) {
                desktop->away(false);
                desktop->pointersReloaded();
            }
            return 0;
        case WM_QUERYENDSESSION:
            return TRUE;
        case WM_ENDSESSION:
            if (a) {
                front.reset();
                desktop.reset(); // the arrow goes back first
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            keys::detach();
            if (inTray)
                Shell_NotifyIconW(NIM_DELETE, &tray);
            WTSUnRegisterSessionNotification(window);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(window, m, a, b);
    }
    /// His head, in the colour that can be seen on this taskbar.
    void moveIn() {
        DWORD light = 0, size = sizeof light;
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme",
                     RRF_RT_REG_DWORD, nullptr, &light, &size);
        const UINT dpi = GetDpiForSystem();
        const int side = GetSystemMetricsForDpi(SM_CXSMICON, dpi);
        trayFamily = prefs.family();
        const auto icon = [&](int id) { return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id), IMAGE_ICON, side, side, 0)); };
        HICON fresh = icon((light ? 3 : 2) + 2 * int(trayFamily));
        if (!fresh)
            fresh = icon(1);
        tray.cbSize = sizeof tray;
        tray.hWnd = window;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon = fresh;
        words(tray.szTip, 128);
        inTray = Shell_NotifyIconW(inTray ? NIM_MODIFY : NIM_ADD, &tray) != FALSE;
        if (head)
            DestroyIcon(head);
        head = fresh;
    }
    void words(wchar_t *to, size_t room) const {
        wstring s = prefs.called() + L" · " + wstring(desktop ? desktop->state().words() : L"");
        if (front)
            s += front->timerLabel();
        if (s.size() >= room) {
            const auto ends = letters::stops(s);
            s.resize(*std::prev(std::lower_bound(ends.begin(), ends.end(), room - 1)));
            s += L"…";
        }
        lstrcpynW(to, s.c_str(), int(room));
    }
    void label() {
        if (!inTray)
            return;
        words(tray.szTip, 128);
        Shell_NotifyIconW(NIM_MODIFY, &tray);
    }
    void changed() {
        prefs.save();
        desktop->use(prefs);
        trayFamily != prefs.family() ? moveIn() : label();
        if (front)
            front->refresh();
    }
    /// Where his head is, or the corner by the clock if Windows doesn't say.
    RECT whereHeIs() const {
        NOTIFYICONIDENTIFIER one{};
        one.cbSize = sizeof one;
        one.hWnd = window;
        one.uID = 1;
        RECT r{};
        if (SUCCEEDED(Shell_NotifyIconGetRect(&one, &r)) && r.right > r.left)
            return r;
        POINT p{};
        GetCursorPos(&p);
        return {p.x - 8, p.y - 8, p.x + 8, p.y + 8};
    }
    /// The window has been closed for the first time. That he is still there would be a riddle.
    void stillHere() {
        if (prefs.told || !inTray)
            return;
        prefs.told = true;
        prefs.save();
        NOTIFYICONDATAW n = tray;
        n.uFlags = NIF_INFO | NIF_SHOWTIP;
        n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_NOSOUND;
        n.hBalloonIcon = nullptr;
        lstrcpynW(n.szInfoTitle, (prefs.called() + L" stays with you").c_str(), 64);
        lstrcpynW(n.szInfo, L"Click the little head next to the clock to open the app right there. If you don't see it, it is behind the little arrow. A right click has a small menu, and Quit.", 256);
        Shell_NotifyIconW(NIM_MODIFY, &n);
    }

    // ---- The plain menu ------------------------------------------------------------------------
    static void row(HMENU m, UINT id, const wstring &text, bool on = false, bool can = true) {
        AppendMenuW(m, MF_STRING | (on ? MF_CHECKED : 0) | (can ? 0 : MF_GRAYED), id, inMenu(text).c_str());
    }
    static void line(HMENU m) { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); }
    template <size_t n> static HMENU presets(UINT from, const double (&values)[n], double current, const std::function<wstring(double)> &say) {
        const HMENU m = CreatePopupMenu();
        for (size_t i = 0; i < n; i++)
            row(m, from + UINT(i), say(values[i]), std::abs(values[i] - current) < .001);
        return m;
    }
    /// Somebody's face for his row in the menu.
    HBITMAP face(const wstring &id, int side) const {
        const auto &own = prefs.profile(id).face;
        const auto *file = prefs.file(id);
        int w = 0, h = 0;
        const auto px = decode(!own.empty() ? Resource{own.data(), own.size()} : file ? file->face : Resource{}, w, h);
        BITMAPINFO b{};
        b.bmiHeader.biSize = sizeof b.bmiHeader, b.bmiHeader.biWidth = side, b.bmiHeader.biHeight = -side, b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32;
        void *bits = nullptr;
        const HBITMAP out = px.empty() ? nullptr : CreateDIBSection(nullptr, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!out || !bits)
            return out;
        // Every point is the mean of all those it covers. They are premultiplied, as Windows wants it.
        auto *to = static_cast<uint8_t *>(bits);
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side; x++) {
                const int x0 = x * w / side, x1 = std::max(x0 + 1, (x + 1) * w / side), y0 = y * h / side, y1 = std::max(y0 + 1, (y + 1) * h / side);
                int sum[4] = {};
                for (int j = y0; j < y1; j++)
                    for (int i = x0; i < x1; i++)
                        for (int c = 0; c < 4; c++)
                            sum[c] += px[size_t(j * w + i) * 4 + size_t(c)];
                for (int c = 0; c < 4; c++)
                    to[(y * side + x) * 4 + c] = uint8_t(sum[c] / ((x1 - x0) * (y1 - y0)));
            }
        return out;
    }
    void menu() {
        const auto state = desktop->state();
        const HMENU m = CreatePopupMenu(), who = CreatePopupMenu();
        const auto sub = [&](HMENU s, const wstring &text) { AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(s), inMenu(text).c_str()); };
        const auto sizeMenu = [&](UINT from, const SizeGuide &guide, double value, const wchar_t *title) {
            const HMENU group = CreatePopupMenu();
            for (int i = 0; i < 5; ++i)
                row(group, from + UINT(i), guide.label(guide.stops[i]), guide.nearest(value) == i);
            sub(group, wstring(title) + L" · " + guide.label(value));
        };
        const auto times = [](double v) { return number(v) + L"×"; };
        const auto percent = [](double v) { return number(std::round(v * 100)) + L"%"; };
        const auto seconds = [](double v) { return number(v) + L" sec"; };
        const wstring name = prefs.called();
        const Motion now_ = prefs.motion();
        row(m, 0, name + L" · " + state.words(), false, false);
        row(m, Toggle, (prefs.enabled ? L"Pause " : L"Resume ") + name);
        row(m, UseCursor, L"Use " + name + L" as cursor", prefs.cursorOnly && !prefs.pointerTheme.enabled);
        row(m, Pin, L"Pin paws to pointer", prefs.pinned && !prefs.pointerTheme.enabled,
            prefs.cursorOnly && !prefs.pointerTheme.enabled);
        row(m, CursorOnly, L"Cursor only", prefs.pointerTheme.enabled);
        row(m, Window, L"Open as window");
        front->studioMenu(m);
        line(m);
        // Everyone, with his face.
        vector<HBITMAP> faces;
        listed.clear();
        const int side = GetSystemMetrics(SM_CYMENUSIZE);
        for (auto family : families) {
            const auto some = prefs.everyone(family);
            if (some.empty())
                continue;
            const HMENU familyMenu = CreatePopupMenu();
            AppendMenuW(who, MF_POPUP | (prefs.family() == family ? MF_CHECKED : 0), reinterpret_cast<UINT_PTR>(familyMenu), speciesInfo(family).title);
            MENUINFO style{};
            style.cbSize = sizeof style;
            style.fMask = MIM_STYLE;
            SetMenuInfo(familyMenu, &style);
            for (const auto &pet : some) {
                if (listed.size() >= SizeFrom - CatFrom)
                    break;
                const UINT id = CatFrom + UINT(listed.size());
                listed.push_back(pet);
                row(familyMenu, id, prefs.label(pet), pet == prefs.cat);
                if (const HBITMAP one = face(pet, side)) {
                    faces.push_back(one);
                    MENUITEMINFOW about{};
                    about.cbSize = sizeof about, about.fMask = MIIM_BITMAP, about.hbmpItem = one;
                    SetMenuItemInfoW(familyMenu, id, FALSE, &about);
                }
            }
        }
        // Or the mark of the chosen one would have to share its place with his face.
        MENUINFO style{};
        style.cbSize = sizeof style, style.fMask = MIM_STYLE, style.dwStyle = 0;
        SetMenuInfo(who, &style);
        sub(who, L"Pet · " + name);
        row(m, Customize, L"Customize…");
        row(m, ImportPet, L"Import pet…");
        row(m, ExportPet, L"Export pet…");
        if (const auto *outfit = costume(prefs.profile().finish.setAction(), prefs.family()); outfit && !prefs.profile().movement && !prefs.profile().fit)
            row(m, PlayCostume, wstring(L"Play ") + outfit->action, false,
                state.reason == Desktop::Active && !state.reduced && !prefs.pointerTheme.enabled);
        sizeMenu(SizeFrom, petSize, prefs.size, L"Pet size");
        sizeMenu(DotFrom, dotSize, prefs.dot.diameter, L"Dot size");
        sub(presets(SpeedFrom, speeds, now_.speed, times), L"Animation speed · " + times(now_.speed));
        sub(presets(SenseFrom, senses, now_.sensitivity, percent), L"Mouse sensitivity · " + percent(now_.sensitivity));
        sub(presets(SitFrom, sits, now_.sit, seconds), L"Sit after · " + seconds(now_.sit));
        const HMENU naps = CreatePopupMenu();
        for (size_t i = 0; i < std::size(sleeps); i++)
            if (sleeps[i] >= Motion::soonest(now_.sit))
                row(naps, SleepFrom + UINT(i), Pages::wait(sleeps[i]), std::abs(sleeps[i] - now_.sleep) < .001);
        sub(naps, L"Sleep after · " + Pages::wait(now_.sleep));
        line(m);
        row(m, SoundOn, L"Sounds", prefs.sound);
        const HMENU games = CreatePopupMenu();
        row(games, GameFrom, L"Free Roam", !prefs.sight.enabled);
        row(games, GameFrom + 1, L"Crosshair", prefs.sight.enabled);
        line(games);
        row(games, GameFrom + 2, L"Behavior…");
        row(games, GameFrom + 3, L"Free Roam settings…");
        row(games, GameFrom + 4, L"Follow apps…");
        row(games, GameFrom + 5, L"Game list…");
        line(games);
        row(games, GameFrom + 6, L"Follow an open app…");
        row(games, GameFrom + 7, L"Choose an app to follow…");
        FollowMenu followers;
        followers.append(games, prefs.followed);
        sub(games, L"Games & Apps");
        row(m, Edges, L"Play at screen edges", prefs.edges.enabled);
        line(m);
        row(m, Updates, updater.view().badge() ? L"Update available…" : L"Check for updates…");
        row(m, Quit, L"Quit Shadow");
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(window); // or it would stay open when you click somewhere else
        const UINT chosen = UINT(TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, window, nullptr));
        PostMessageW(window, WM_NULL, 0, 0);
        DestroyMenu(m);
        for (const HBITMAP one : faces)
            DeleteObject(one);
        if (front->studioCommand(chosen))
            return;
        if (chosen >= FollowMenu::first) {
            if (followers.apply(chosen, prefs.followed))
                changed();
        } else if (chosen == GameFrom + 6 || chosen == GameFrom + 7) {
            if (front->followFromTray(window, chosen == GameFrom + 7))
                changed();
        } else if (chosen)
            command(chosen);
    }
    void command(UINT c) {
        Motion m = prefs.motion();
        if (c >= SleepFrom)
            m.sleep = sleeps[c - SleepFrom];
        else if (c >= SitFrom)
            m.sit = sits[c - SitFrom];
        else if (c >= SenseFrom)
            m.sensitivity = senses[c - SenseFrom];
        else if (c >= SpeedFrom)
            m.speed = speeds[c - SpeedFrom];
        else if (c >= SizeFrom)
            prefs.size = petSize.stops[c - SizeFrom];
        else if (c >= CatFrom)
            prefs.choose(c - CatFrom < listed.size() ? listed[c - CatFrom] : prefs.cat);
        else if (c >= DotFrom && c < DotFrom + 5)
            prefs.dot.diameter = dotSize.stops[c - DotFrom];
        else if (c >= GameFrom + 2 && c < GameFrom + 6) {
            front->showGames(int(c - GameFrom - 2));
            return;
        } else if (c == GameFrom || c == GameFrom + 1)
            prefs.sight.enabled = c == GameFrom + 1;
        else
            switch (c) {
            case Toggle: prefs.enabled = !prefs.enabled; break;
            case UseCursor:
                if (prefs.pointerTheme.enabled) prefs.cursorChoice(2);
                else prefs.cursorOnly = !prefs.cursorOnly;
                break;
            case CursorOnly: prefs.pointerTheme.enabled = !prefs.pointerTheme.enabled; break;
            case Pin: prefs.pinned = !prefs.pinned; break;
            case Window: front->open(); return;
            case Customize: front->customize(); return;
            case ImportPet: front->petFile(false); return;
            case ExportPet: front->petFile(true); return;
            case PlayCostume: desktop->playCostume(prefs.cat, prefs.profile().finish.setAction()); return;
            case SoundOn: prefs.sound = !prefs.sound; break;
            case Edges: prefs.edges.enabled = !prefs.edges.enabled; break;
            case Updates: front->showUpdates(true); return;
            case Quit: DestroyWindow(window); return;
            }
        if (c >= SpeedFrom)
            prefs.motion(m);
        changed();
    }
};
} // namespace

int start(int count, wchar_t **words) {
    if (count > 1 && keys::parse(words[1]) != keys::Action::None)
        return count == 2 ? keys::send(keys::parse(words[1]), className) : 2;
    const auto has = [&](const wchar_t *w) {
        for (int i = 1; i < count; i++)
            if (!std::wcscmp(words[i], w))
                return i;
        return 0;
    };
    if (count > 1 && !std::wcscmp(words[1], L"--apply-shadow-update"))
        return updates::apply(count, words);
    if (count > 1 && (!std::wcscmp(words[1], L"--pet-guide") || !std::wcscmp(words[1], L"--check-pet") || !std::wcscmp(words[1], L"--check-clips")))
        return exchange::command(count - 1, words + 1);
    if (const int i = has(L"--guard"); i && i + 1 < count)
        return Pointer::guard(DWORD(_wtoi(words[i + 1])), has(L"--stay") != 0);
    if (has(L"--restore")) { // for when a blank pointer or a dot is left over
        Pointer::restore();
        return 0;
    }
    taking_notes = has(L"--log") != 0;
    if (const auto v = version(); taking_notes)
        note("Shadow %s, build %d, Windows %lu.%lu.%lu", updates::version, updates::build, v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
    const HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\ShadowCatCompanion");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // He is here already. Ask him to show himself, or to go.
        if (const HWND w = FindWindowW(className, nullptr)) {
            DWORD process = 0;
            GetWindowThreadProcessId(w, &process);
            AllowSetForegroundWindow(process);
            PostMessageW(w, openMessage, has(L"--quit") ? Go : has(L"--balloon") ? Pop : Show, 0);
        }
        return 0;
    }
    if (has(L"--quit") || has(L"--balloon"))
        return 0;
    if (FAILED(OleInitialize(nullptr)))
        return 1;
    darkMenus(false);
    int result;
    {
        App app;
        result = app.run(has(L"--quiet") != 0, count, words);
    }
    OleUninitialize();
    ReleaseMutex(one);
    return result;
}
} // namespace win

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int count = 0;
    wchar_t **words = CommandLineToArgvW(GetCommandLineW(), &count);
    return words ? win::start(count, words) : 1;
}
