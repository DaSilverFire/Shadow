#include "LivingHost.hpp"
#include "Taskbar.hpp"
#include "DragRecovery.hpp"
#include "LivingLayers.hpp"
#include "ScreenSurvey.hpp"
#include "Wander.hpp"
#include <dwmapi.h>
#include <thread>

namespace win {
// One window survey for the controller and for the independent rehearsal.
// Caller owns the cache and has already excluded protected monitors.
void scanLedges(LivingFrame &frame, const vector<Display> &monitors, const std::set<int> &blocked,
                HWND foreground, double t, double &shelvesAt, bool &movingWindow) {
    if (t >= shelvesAt) {
        frame.windows.clear();
        if (!frame.screens.count)
            return;
        auto area = frame.screens.safe[0];
        double r = area.left + area.width, b = area.top + area.height;
        for (int i = 1; i < frame.screens.count; ++i) {
            const auto &s = frame.screens.safe[i];
            r = std::max(r, s.left + s.width);
            b = std::max(b, s.top + s.height);
            area.left = std::min(area.left, s.left);
            area.top = std::min(area.top, s.top);
        }
        area.width = r - area.left;
        area.height = b - area.top;
        frame.windows = surfaces(area, nullptr, true);
        shelvesAt = t + .16;
    }
    // Read the dragged window every tick without enumerating the entire
    // desktop at the display rate. Its handle is never stored to disk.
    for (auto &w : frame.windows) {
        if (w.key != reinterpret_cast<uintptr_t>(foreground))
            continue;
        RECT rect{};
        if (!IsWindowVisible(foreground) || IsIconic(foreground) || IsZoomed(foreground) ||
            (FAILED(DwmGetWindowAttribute(foreground, DWMWA_EXTENDED_FRAME_BOUNDS, &rect,
                                          sizeof rect)) &&
             !GetWindowRect(foreground, &rect))) {
            w.perch = 0;
            shelvesAt = -1;
            continue;
        }
        const SCDisplay box{double(rect.left), double(rect.top), double(rect.right - rect.left),
                            double(rect.bottom - rect.top)};
        movingWindow = w.box.left != box.left || w.box.top != box.top;
        w.box = box;
    }
    // Do not offer a shelf crossing from a protected display. Full
    // coordinates never enter the simulation for disabled monitors.
    std::erase_if(frame.windows, [&](const auto &window) {
        const auto &b = window.box;
        const int index = frame.screens.displayAt({b.left + b.width / 2, b.top});
        if (index < 0)
            return true;
        for (int n : blocked) {
            const auto &s = monitors[n].limits;
            if (b.left < s.left + s.width && b.left + b.width > s.left && b.top < s.top + s.height &&
                b.top + b.height > s.top)
                return true;
        }
        return false;
    });
}

namespace {
bool installedRunning() {
    // Observe the release and prior desktop previews without starting,
    // signalling, or waiting on any of them.
    if (FindWindowW(L"ShadowApp", nullptr) || FindWindowW(L"ShadowLivingPreview094", nullptr) ||
        FindWindowW(L"ShadowWallpaperPreview096", nullptr) || FindWindowW(L"ShadowTrailPreview098", nullptr) ||
        FindWindowW(L"ShadowUndercoverPreview100", nullptr) || FindWindowW(L"ShadowImprintPreview102", nullptr) ||
        FindWindowW(L"ShadowLiftPreview104", nullptr) || FindWindowW(L"ShadowSoundLibraryPreview106", nullptr) ||
        FindWindowW(L"ShadowDragPreview116", nullptr) || FindWindowW(L"ShadowHabitatsPreview132", nullptr))
        return true;
    for (const auto name : {L"Local\\ShadowCatCompanion", L"Local\\ShadowLivingPreview094",
                            L"Local\\ShadowWallpaperPreview096", L"Local\\ShadowTrailPreview098",
                            L"Local\\ShadowUndercoverPreview100", L"Local\\ShadowImprintPreview102",
                            L"Local\\ShadowLiftPreview104", L"Local\\ShadowSoundLibraryPreview106", L"Local\\ShadowDragPreview116", L"Local\\ShadowHabitatsPreview132"}) {
        if (const auto handle = OpenMutexW(SYNCHRONIZE, FALSE, name)) {
            CloseHandle(handle);
            return true;
        }
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return true;
    }
    return false;
}
bool regularSession() {
    HDESK desk = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!desk)
        return false;
    wchar_t name[128]{};
    DWORD need = 0;
    const bool safe = GetUserObjectInformationW(desk, UOI_NAME, name, sizeof name, &need) &&
                      !_wcsicmp(name, L"Default");
    CloseDesktop(desk);
    return safe;
}
bool sameDisplay(const Display &a, const Display &b) {
    const auto same = [](const SCDisplay &x, const SCDisplay &y) {
        return x.left == y.left && x.top == y.top && x.width == y.width && x.height == y.height;
    };
    return same(a.limits, b.limits) && same(a.open, b.open) && a.scale == b.scale && a.autoHide == b.autoHide;
}
bool ours(POINT p) {
    const HWND hovered = WindowFromPoint(p);
    DWORD owner = 0;
    GetWindowThreadProcessId(hovered, &owner);
    return owner == GetCurrentProcessId() &&
           !(GetWindowLongPtrW(hovered, GWL_EXSTYLE) & WS_EX_TRANSPARENT);
}
bool menu() {
    GUITHREADINFO info{sizeof(GUITHREADINFO)};
    return GetGUIThreadInfo(0, &info) &&
           (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE));
}
unsigned held(int n) {
    // Only the current state, never asynchronous press history. A pickup
    // uses its chosen button. Pointer games pause while any button is down.
    static constexpr int codes[]{0, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    if (n < 1 || n > 5)
        return 0;
    const int index = n <= 2 && GetSystemMetrics(SM_SWAPBUTTON) ? 3 - n : n;
    return (GetAsyncKeyState(codes[index]) & 0x8000) ? 1u << (n - 1) : 0;
}
class DesktopReadings {
    ScreenSurvey survey;
    ScreenMap surveyData;
    HWND foreground = nullptr;
    Program focus;
    double topologyAt = -1, refreshAt = -1, shelvesAt = -1, programAt = -1, settleUntil = 0;
    bool detectedGame = false;
    LiveButtons press, clickEdge;
    DragRecovery drag;
    int lastDisplay = -1;
    SCPoint lastPoint{};
    bool hadPoint = false;
    bool displayChange = false;
    void displaysChanged(double t) {
        vector<Display> next = Display::all();
        if (std::equal(next.begin(), next.end(), monitors.begin(), monitors.end(), sameDisplay))
            return;
        monitors = std::move(next);
        survey.watch(monitors, true);
        surveyData = {};
        frame.windows.clear();
        lastDisplay = -1;
        settleUntil = t + .35;
        displayChange = true;
        shelvesAt = -1;
    }

  public:
    LivingFrame frame;
    vector<Display> monitors;
    std::set<int> blocked;
    bool click = false, movingWindow = false, moved = false, reset = false, saving = false;
    bool onTaskbar = false;
    explicit DesktopReadings(HANDLE wake) : survey(wake) {}
    void cancel() {
        drag = {};
        press = {};
        clickEdge = {};
        lastDisplay = -1;
        hadPoint = false;
    }
    LiveChecks read(const Prefs &p, bool suspended, double t) {
        LiveChecks check;
        check.installed = installedRunning();
        check.secure = suspended || !regularSession();
        check.paused = !p.enabled;
        check.cursorOnly = p.pointerTheme.enabled;
        if (check.installed || check.secure || check.paused || check.cursorOnly)
            return check;
        POINT pointer{};
        if (!GetCursorPos(&pointer)) {
            check.secure = true;
            return check;
        }
        if (t >= topologyAt) {
            displaysChanged(t);
            topologyAt = t + .8;
            SYSTEM_POWER_STATUS power{};
            saving = GetSystemPowerStatus(&power) && (power.SystemStatusFlag || power.ACLineStatus == 0);
            BOOL animate = TRUE;
            frame.reduced =
                SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0) && !animate;
        }
        const auto current = GetForegroundWindow();
        if (current != foreground || t >= programAt) {
            foreground = current;
            focus = Program::from(current);
            detectedGame = isGame(focus);
            programAt = t + .35;
            survey.refresh();
            shelvesAt = -1;
        }
        if (t >= refreshAt) {
            survey.refresh();
            refreshAt = t + .35;
        }
        survey.take(surveyData);
        check.snipping = RegionSelector::visible(surveyData.selector) ||
                         RegionSelector::visible(focus.window, &focus);
        check.ownWindow = ours(pointer);
        check.menu = menu();
        check.excluded = p.excluded.contains(focus.exe);
        check.drawing = !focus.exe.empty() && p.drawing.enabled(focus.exe, focus.identity());
        const bool game = detectedGame || p.sight.games.contains(focus.exe);
        check.sight = game && p.sight.enabled;
        check.noScreen = monitors.empty() || t < settleUntil;
        if (check.noScreen || check.snipping || check.sight || check.menu || check.ownWindow ||
            check.excluded || check.drawing)
            return check;

        const bool full = focus.fills(monitors);
        const int focused = focus.window ? displayOf(focus.window, monitors) : -1;
        const auto prior = blocked;
        blocked = surveyData.protection(focus, focused, full).blocked;
        for (const auto &row : surveyData.full)
            if (!ScreenMap::browser(row.exe) && !surveyData.paused.contains(row.screen))
                blocked.insert(row.screen);
        const int pointDisplay = Display::at(monitors,{double(pointer.x),double(pointer.y)});
        PointerRegion region;
        if (pointDisplay>=0)
            region=PointerRegion::at(monitors[pointDisplay],pointer,full || game);
        onTaskbar = region.taskbar;
        const bool owned = !region.shell && shapeOf(focus) != Shape::Ordinary;
        if ((game || owned ||
             (full && !ScreenMap::browser(focus.exe) && !surveyData.confirmedPause(focus))) &&
            focused >= 0)
            blocked.insert(focused);
        for (int i = SCLiveScreenLimit; i < int(monitors.size()); ++i)
            blocked.insert(i);
        std::erase_if(blocked, [&](int i) { return i < 0 || i >= int(monitors.size()); });
        frame.screens = {};
        for (int i = 0; i < int(monitors.size()); ++i)
            frame.add(monitors[i].open, i, monitors[i].scale, blocked.contains(i));
        check.noScreen = frame.screens.count == 0;
        if (check.noScreen)
            return check;
        frame.pointer = pointDisplay>=0 ? region.target(monitors[pointDisplay],pointer)
                                        : SCPoint{double(pointer.x),double(pointer.y)};
        const int local = frame.screens.displayAt(frame.pointer);
        frame.pointerActive = local >= 0 && !game && !owned;
        moved = !hadPoint || frame.pointer.x != lastPoint.x || frame.pointer.y != lastPoint.y;
        lastPoint = frame.pointer;
        hadPoint = true;
        reset = std::exchange(displayChange, false) || prior != blocked;
        if (local != lastDisplay || reset) {
            press = {};
            clickEdge = {};
            drag = {};
        }
        lastDisplay = local;
        frame.defaultDisplay = frame.screens.indices[0];
        frame.size = p.size;
        frame.now = t;
        const bool allow = frame.pointerActive && !onTaskbar && !pointerConfined();
        frame.touch = press.update(allow ? held(p.living.button) : 0, p.living.button, allow);
        const unsigned primary = allow ? held(1) : 0;
        SCInput normal{};
        normal.now = t;
        normal.pointer = frame.pointer;
        normal.scale = local >= 0 ? frame.scale[local] : 1;
        drag.apply(normal, primary, allow && !frame.reduced && !frame.touch.held);
        frame.dragging = normal.hold == SCHoldDrag;
        frame.allowPointerPlay = p.living.pointerPlay && allow && !frame.reduced &&
                                 !(primary || held(2) || held(3) || held(4) || held(5));
        const bool clicks = allow && !frame.reduced && p.dot.decor.click != TipClick::Off;
        click = clickEdge.update(clicks ? primary : 0, 1, clicks).pressed != 0;
        movingWindow = false;
        if (reset)
            shelvesAt = -1;
        if (p.living.windows)
            scanLedges(frame, monitors, blocked, foreground, t, shelvesAt, movingWindow);
        else {
            frame.windows.clear();
            shelvesAt = -1;
        }
        return check;
    }
};
} // namespace

struct LivingHost::Worker {
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::thread runner;
    std::mutex lock;
    std::shared_ptr<const Prefs> requested;
    std::atomic<bool> active{false}, suspended{false};
    std::atomic<LiveHold> status{LiveHold::Off};

    ~Worker() {
        stop();
        if (wake)
            CloseHandle(wake);
    }
    void stop() {
        active = false;
        if (wake)
            SetEvent(wake);
        if (runner.joinable())
            runner.join();
    }
    void use(const Prefs &p) {
        auto latest = std::make_shared<Prefs>(p);
        {
            std::lock_guard hold(lock);
            requested = std::move(latest);
        }
        SetEvent(wake);
    }
    void run() {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try {
            tick();
        } catch (...) {
            status = LiveHold::Graphics;
        }
        active = false;
        if (SUCCEEDED(com))
            CoUninitialize();
    }
    void tick() {
        LiveSwitch gate;
        gate.enable(true);
        DesktopReadings input(wake);
        auto studio = Studio::open();
        if (!studio) {
            status = LiveHold::Graphics;
            return;
        }
        LivingScene scene(GetTickCount64() ^ 0x4c697665);
        LivingLayers layers(*studio);
        unsigned failures = 0;
        bool hidden = true;
        double due = 0;
        while (active) {
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT)
                    return;
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            std::shared_ptr<const Prefs> cfg;
            {
                std::lock_guard hold(lock);
                cfg = requested;
            }
            const double t = now();
            auto check = input.read(*cfg, suspended, t);
            const auto ready = gate.poll(check);
            status = ready;
            if (ready == LiveHold::Installed)
                break;
            if (ready != LiveHold::Ready) {
                if (!hidden) {
                    layers.hide();
                    LivingFrame paused;
                    paused.now = t;
                    paused.paused = true;
                    scene.step(*cfg, paused);
                }
                input.cancel();
                hidden = true;
                due = t + .12;
            } else {
                if (input.reset) {
                    layers.hide();
                    scene.reset();
                }
                hidden = false;
                auto &frame = input.frame;
                const double suggested = scene.step(*cfg, frame);
                if (!active || suspended || installedRunning()) {
                    layers.hide();
                    if (active && !suspended) {
                        status = LiveHold::Installed;
                        break;
                    }
                    continue;
                }
                const bool ok = layers.show(scene, frame, input.monitors, input.blocked,
                                            frame.pointerActive && !input.onTaskbar ? &cfg->dot : nullptr, input.click);
                failures = ok ? 0 : failures + 1;
                if (failures >= 4) {
                    status = LiveHold::Graphics;
                    break;
                }
                const bool moving =
                    input.moved || input.movingWindow || frame.touch.held || frame.dragging || scene.moving();
                due = t + liveDelay(moving, frame.reduced, input.saving,
                                    input.moved || input.movingWindow ? 0 : suggested);
            }
            const DWORD wait = DWORD(std::clamp(std::ceil(1000 * (due - now())), 1., 160.));
            MsgWaitForMultipleObjectsEx(1, &wake, wait, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
        layers.hide();
    }
};

LivingHost::LivingHost() : worker(std::make_unique<Worker>()) {}
LivingHost::~LivingHost() = default;
void LivingHost::toggle(const Prefs &p) {
    if (worker->active) {
        worker->stop();
        worker->status = LiveHold::Off;
        return;
    }
    worker->stop();
    if (installedRunning()) {
        worker->status = LiveHold::Installed;
        return;
    }
    if (!worker->wake) {
        worker->status = LiveHold::Graphics;
        return;
    }
    worker->use(p);
    worker->active = true;
    worker->status = LiveHold::Ready;
    try {
        worker->runner = std::thread([this] { worker->run(); });
    } catch (...) {
        worker->active = false;
        worker->status = LiveHold::Graphics;
    }
}
void LivingHost::changed(const Prefs &p) {
    if (worker->active)
        worker->use(p);
}
void LivingHost::suspend(bool away) {
    worker->suspended = away;
    if (worker->active)
        SetEvent(worker->wake);
}
bool LivingHost::enabled() const {
    return worker->active;
}
bool LivingHost::ownsKeys() const {
    const auto state = status();
    return worker->active && !worker->suspended &&
           (state == LiveHold::Ready || state == LiveHold::Paused) && !installedRunning();
}
LiveHold LivingHost::status() const {
    return worker->status;
}
const wchar_t *LivingHost::description() const {
    switch (status()) {
    case LiveHold::Installed:
        return L"Quit other Shadow copies for desktop mode.";
    case LiveHold::Paused:
        return L"Paused while Shadow is off or in cursor-only mode.";
    case LiveHold::Protected:
        return L"Waiting for a safe area outside Shadow.";
    case LiveHold::Ready:
        return L"Desktop on for this session. Your pointer stays visible.";
    case LiveHold::Graphics:
        return L"Desktop stopped. The room is still available.";
    default:
        return L"Only in this room. Your desktop is unchanged.";
    }
}
} // namespace win
