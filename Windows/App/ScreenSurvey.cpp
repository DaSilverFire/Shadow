#include "ScreenSurvey.hpp"
#include "NowPlaying.hpp"
#include <dwmapi.h>

namespace win {
bool RegionSelector::matches(const Program &p, bool full, LONG_PTR style, LONG_PTR extended,
                             bool maximized, bool foreground) {
    if (p.exe == L"screenclippinghost.exe" ||
        (p.appId.starts_with(L"microsoftwindows.client.cbs_") &&
         (p.appId.ends_with(L"!screenclipping") || p.appId.ends_with(L"!screenclippinghost"))))
        return foreground || full;
    if (p.exe != L"snippingtool.exe" && p.exe != L"screensketch.exe" &&
        !p.appId.starts_with(L"microsoft.screensketch_"))
        return false;
    // A maximized or pinned editor still has a normal caption and resize frame.
    if (!full || (maximized && (style & WS_CAPTION)))
        return false;
    return !(style & WS_CAPTION) ||
           (!(style & WS_THICKFRAME) && (extended & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)));
}
bool RegionSelector::visible(HWND window, const Program *front) {
    if (!window || !IsWindowVisible(window) || IsIconic(window))
        return false;
    RECT box{};
    MONITORINFO monitor{sizeof(MONITORINFO)};
    if (!GetWindowRect(window, &box) || IsRectEmpty(&box) ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONULL), &monitor))
        return false;
    const RECT &m = monitor.rcMonitor;
    const bool full = ScreenMap::covers(
        box, {double(m.left), double(m.top), double(m.right - m.left), double(m.bottom - m.top)});
    if (!full && !front)
        return false;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked)
        return false;
    const auto &program = front ? *front : Program::from(window);
    return matches(program, full, GetWindowLongPtrW(window, GWL_STYLE),
                   GetWindowLongPtrW(window, GWL_EXSTYLE), IsZoomed(window), front != nullptr);
}

bool ScreenMap::browser(const wstring &exe) {
    static const std::set<wstring> names{L"chrome.exe",
                                         L"msedge.exe",
                                         L"firefox.exe",
                                         L"brave.exe",
                                         L"opera.exe",
                                         L"vivaldi.exe",
                                         L"arc.exe",
                                         L"zen.exe",
                                         L"librewolf.exe",
                                         L"waterfox.exe",
                                         L"chromium.exe",
                                         L"duckduckgo.exe",
                                         L"floorp.exe"};
    return names.contains(exe);
}
bool ScreenMap::dedicatedPlayer(const wstring &exe) {
    static const std::set<wstring> names{L"vlc.exe",
                                         L"mpv.exe",
                                         L"mpvnet.exe",
                                         L"mpc-hc.exe",
                                         L"mpc-hc64.exe",
                                         L"mpc-be.exe",
                                         L"mpc-be64.exe",
                                         L"potplayer.exe",
                                         L"potplayermini.exe",
                                         L"potplayermini64.exe",
                                         L"wmplayer.exe",
                                         L"mediaplayer.exe",
                                         L"microsoft.media.player.exe",
                                         L"video.ui.exe",
                                         L"videos.ui.exe",
                                         L"moviesandtv.exe",
                                         L"kodi.exe",
                                         L"plex.exe",
                                         L"plex htpc.exe",
                                         L"jellyfinmediaplayer.exe",
                                         L"netflix.exe",
                                         L"primevideo.exe",
                                         L"disneyplus.exe",
                                         L"appletv.exe",
                                         L"hulu.exe",
                                         L"quicktimeplayer.exe"};
    return names.contains(exe);
}
bool ScreenMap::player(const wstring &exe) {
    return browser(exe) || dedicatedPlayer(exe);
}
bool ScreenMap::covers(RECT r, const SCDisplay &b) {
    return b.width > 0 && b.height > 0 && r.left <= b.left + 2 && r.top <= b.top + 2 &&
           r.right >= b.left + b.width - 2 && r.bottom >= b.top + b.height - 2;
}
ScreenMap::Protection ScreenMap::protection(const Program &p, int display, bool fullscreen) const {
    Protection result{blocked};
    // Browsers reuse processes across independent windows. A movie elsewhere
    // protects its own monitor without sending this window's pet away.
    for (const auto &row : full) {
        const bool same = row.owner == p.process && row.window == uintptr_t(p.window);
        // A restore or a different full-display surface can beat the next
        // media sample. A focus change on another monitor cannot end the
        // movie still visible here. Recheck a replacement player below.
        const bool restored = same && (!fullscreen || display != row.screen);
        const bool replaced = !same && display == row.screen &&
                              (fullscreen || (browserVideo.contains(row.screen) && browser(p.exe)));
        if (restored || replaced)
            result.blocked.erase(row.screen);
        if (same && fullscreen && row.screen == display && result.blocked.contains(display))
            result.foreground = display;
    }
    if (fullscreen && display >= 0 && dedicatedPlayer(p.exe) && !confirmedPause(p)) {
        result.blocked.insert(display);
        result.foreground = display;
    }
    return result;
}
void ScreenMap::expire() {
    // An expired browser play cannot keep a tab blocked. An expired pause
    // in a dedicated player cannot expose a movie that may have resumed.
    for (int index : browserVideo)
        blocked.erase(index);
    browserVideo.clear();
    blocked.insert(paused.begin(), paused.end());
    paused.clear();
}
bool ScreenMap::confirmedPause(const Program &p) const {
    return std::any_of(full.begin(), full.end(), [&](const FullWindow &f) {
        return f.owner == p.process && f.window == uintptr_t(p.window) && paused.contains(f.screen);
    });
}
std::set<int> ScreenMap::occupied() const {
    std::set<int> result;
    for (const auto &row : full)
        result.insert(row.screen);
    return result;
}
ScreenMap VideoGuard::apply(const vector<Reading> &input, double time, double sampled) {
    if (sampled < 0) sampled = time;
    // A slow reply is old evidence even if it just reached the desktop.
    // After expiration we need a fresh playing -> paused transition.
    const bool late = time >= sampled + lifetime || sampled > time;
    if (late || (expires > 0 && time >= expires)) last.clear();
    ScreenMap result;
    std::map<int, Seen> next;
    for (const auto &r : input) {
        const auto &surface = r.surface;
        result.full.push_back(surface);
        if (!ScreenMap::player(surface.exe))
            continue;
        // Only one full-size window may own a matching playback session.
        // An unrelated paused tab cannot lift protection on another display.
        const bool sole = std::none_of(input.begin(), input.end(), [&](const Reading &other) {
            const auto &b = other.surface;
            return b.screen != surface.screen &&
                   (b.owner == surface.owner || (r.session && other.session == r.session));
        });
        if (ScreenMap::browser(surface.exe)) {
            // A full-size browser is also an ordinary workspace. Require a
            // fresh, unambiguous playing video before sending the pet away.
            if (!late && sole && r.session && r.state == Playback::Playing) {
                result.browserVideo.insert(surface.screen);
                result.blocked.insert(surface.screen);
            }
            continue;
        }
        Seen state{surface, r.session};
        auto prior = last.find(surface.screen);
        if (prior != last.end() && prior->second.surface == surface &&
            prior->second.session == r.session)
            state = prior->second;
        if (late || !sole || !r.session || r.state == Playback::Unknown)
            state.playing = false;
        else if (r.state == Playback::Playing)
            state.playing = true;
        if (sole && state.playing && r.state == Playback::Paused) {
            if (state.since < 0)
                state.since = time;
        } else
            state.since = -1;
        if (state.since >= 0 && time - state.since >= .32)
            result.paused.insert(surface.screen);
        else
            result.blocked.insert(surface.screen);
        next[surface.screen] = state;
    }
    expires = result.paused.empty() && result.browserVideo.empty() ? 0 : sampled + lifetime;
    last = std::move(next);
    return result;
}

namespace {
vector<VideoGuard::Reading> survey(const vector<Display> &monitors, HWND &selector) {
    struct Pass {
        const vector<Display> &monitors;
        HWND &selector;
        HWND shell = GetShellWindow();
        std::set<int> seen;
        vector<VideoGuard::Reading> rows;
    } pass{monitors, selector};
    EnumWindows(
        [](HWND h, LPARAM raw) -> BOOL {
            auto &p = *reinterpret_cast<Pass *>(raw);
            if (h == p.shell || h == GetDesktopWindow() || IsIconic(h) || !IsWindowVisible(h))
                return TRUE;
            DWORD process = 0;
            GetWindowThreadProcessId(h, &process);
            if (!process || process == GetCurrentProcessId())
                return TRUE;
            RECT box{};
            if (!GetWindowRect(h, &box))
                return TRUE;
            const auto extended = GetWindowLongPtrW(h, GWL_EXSTYLE);
            for (int i = 0; i < int(p.monitors.size()); ++i) {
                const auto &d = p.monitors[i].limits;
                if (p.seen.contains(i) || !ScreenMap::covers(box, d))
                    continue;
                DWORD cloaked = 0;
                if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) &&
                    cloaked)
                    return TRUE;
                const auto app = Program::from(h);
                if (RegionSelector::matches(app, true, GetWindowLongPtrW(h, GWL_STYLE), extended,
                                            IsZoomed(h), false)) {
                    p.selector = h;
                    return TRUE;
                }
                if (extended & WS_EX_TRANSPARENT)
                    return TRUE;
                RECT visible{};
                if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &visible,
                                                    sizeof visible)) &&
                    !ScreenMap::covers(visible, d))
                    continue;
                if (!app.fills(p.monitors))
                    continue;
                if ((GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) &&
                    !ScreenMap::player(app.exe))
                    continue;
                p.rows.push_back({{uintptr_t(h), app.process, i, app.exe, app.appId}});
                p.seen.insert(i);
            }
            return p.seen.size() < p.monitors.size();
        },
        reinterpret_cast<LPARAM>(&pass));
    return std::move(pass.rows);
}
} // namespace

struct ScreenSurvey::State {
    HANDLE wake = nullptr, request = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::atomic<bool> closing{false}, changed{false};
    std::mutex lock;
    vector<Display> displays;
    uint64_t generation = 0;
    ScreenMap map;
    double deadline = 0;
    ~State() {
        if (wake)
            CloseHandle(wake);
        if (request)
            CloseHandle(request);
    }
};
ScreenSurvey::ScreenSurvey(HANDLE wake) : state(std::make_shared<State>()) {
    if (!state->request || !DuplicateHandle(GetCurrentProcess(), wake, GetCurrentProcess(), &state->wake,
                                            EVENT_MODIFY_STATE, FALSE, 0))
        return;
    auto start = new std::shared_ptr<State>(state);
    worker = CreateThread(nullptr, 0, run, start, 0, nullptr);
    if (!worker)
        delete start;
}
ScreenSurvey::~ScreenSurvey() {
    if (!worker)
        return;
    state->closing = true;
    refresh();
    // A slow external media service must not delay pointer restoration.
    // The worker retains its own state and duplicated event until it exits.
    WaitForSingleObject(worker, 500);
    CloseHandle(worker);
}
void ScreenSurvey::watch(const vector<Display> &displays, bool enabled) {
    std::lock_guard hold(state->lock);
    ++state->generation;
    state->displays = enabled ? displays : vector<Display>{};
    state->map = {};
    state->deadline = 0;
    state->changed = true;
    refresh();
}
void ScreenSurvey::refresh() {
    if (worker)
        SetEvent(state->request);
}
bool ScreenSurvey::take(ScreenMap &out) {
    if (!state->changed && (!deadline || now() < deadline))
        return false;
    std::lock_guard hold(state->lock);
    state->changed = false;
    deadline = state->deadline;
    if (deadline > 0 && now() >= deadline) {
        deadline = state->deadline = 0;
        state->map.expire();
    }
    if (out == state->map)
        return false;
    out = state->map;
    return true;
}
DWORD WINAPI ScreenSurvey::run(void *raw) {
    std::unique_ptr<std::shared_ptr<State>> context(static_cast<std::shared_ptr<State> *>(raw));
    auto &s = **context;
    NowPlaying playback;
    VideoGuard guard;
    uint64_t last = 0;
    while (!s.closing) {
        vector<Display> displays;
        uint64_t version;
        {
            std::lock_guard hold(s.lock);
            displays = s.displays;
            version = s.generation;
        }
        if (last != version)
            guard = {}, last = version;
        DWORD wait = INFINITE;
        if (!displays.empty()) {
            const double sampled = now();
            HWND selector = nullptr;
            auto visible = survey(displays, selector);
            const bool movies = std::any_of(visible.begin(), visible.end(), [](const auto &row) {
                return ScreenMap::player(row.surface.exe);
            });
            if (movies) {
                // Dedicated players can be protected immediately. Browsers
                // need the playback result before we move the pet.
                {
                    std::lock_guard hold(s.lock);
                    if (version != s.generation)
                        continue;
                    bool changed = false;
                    for (const auto &r : visible) {
                        const auto &f = r.surface;
                        if (!ScreenMap::dedicatedPlayer(f.exe))
                            continue;
                        if (std::find(s.map.full.begin(), s.map.full.end(), f) == s.map.full.end()) {
                            s.map.full.push_back(f);
                            s.map.blocked.insert(f.screen);
                            s.map.paused.erase(f.screen);
                            s.map.browserVideo.erase(f.screen);
                            changed = true;
                        }
                    }
                    if (changed) {
                        s.changed = true;
                        SetEvent(s.wake);
                    }
                }
                playback.sample(visible);
            }
            const auto t = now();
            auto next = guard.apply(visible, t, sampled);
            next.selector = selector;
            wait = guard.deadline() ? 145 : (movies ? 330 : 625);
            std::lock_guard hold(s.lock);
            if (version != s.generation)
                continue;
            s.deadline = guard.deadline();
            if (next != s.map) {
                s.map = std::move(next);
                s.changed = true;
                SetEvent(s.wake);
            }
        }
        if (!s.closing)
            WaitForSingleObject(s.request, wait);
    }
    return 0;
}
} // namespace win
