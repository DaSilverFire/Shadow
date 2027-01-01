#include "Desktop.hpp"
#include "DesktopLiving.hpp"
#include "PetFiles.hpp"
#include <dwmapi.h>

namespace win {
namespace {
/// So small that the dot can take over from him.
constexpr double nearlyGone = .24, onMenu = .58;

/// Waits for the next refresh of the display he is on. Each one has a rhythm of its own.
class Beat {
    HANDLE timer = nullptr;
    int hasty = 0;
    double last = 0;
    // Asked for once, as the graphics driver takes a hundred megabytes for a while every time.
    struct Face {
        SCDisplay place{};
        Ref<IDXGIOutput> output;
        double period = 1 / 60.;
    };
    vector<Face> faces;
    Face here;

    bool refreshed() const { return SUCCEEDED(here.output ? here.output->WaitForVBlank() : DwmFlush()); }
    static bool same(const SCDisplay &a, const SCDisplay &b) { return a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height; }

  public:
    Beat() {
        timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /* high resolution */, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    ~Beat() { CloseHandle(timer); }
    /// The displays are known now, or have changed.
    void look() {
        faces.clear();
        here = {};
        Ref<IDXGIFactory1> factory;
        CreateDXGIFactory1(__uuidof(IDXGIFactory1), factory.any());
        for (UINT a = 0; factory; a++) {
            Ref<IDXGIAdapter1> adapter;
            if (FAILED(factory->EnumAdapters1(a, adapter.put())))
                break;
            for (UINT o = 0;; o++) {
                Face f;
                DXGI_OUTPUT_DESC about{};
                if (FAILED(adapter->EnumOutputs(o, f.output.put())) || FAILED(f.output->GetDesc(&about)))
                    break;
                const RECT &r = about.DesktopCoordinates;
                f.place = {double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)};
                DEVMODEW m{};
                m.dmSize = sizeof m;
                if (EnumDisplaySettingsW(about.DeviceName, ENUM_CURRENT_SETTINGS, &m) && m.dmDisplayFrequency >= 30)
                    f.period = 1. / m.dmDisplayFrequency;
                faces.push_back(f);
            }
        }
    }
    /// True if it is another one than before.
    bool follow(const SCDisplay &d) {
        if (same(d, here.place))
            return false;
        here = {};
        here.place = d;
        hasty = 0;
        for (const auto &f : faces)
            if (same(f.place, d)) {
                here = f;
                break;
            }
        note("he goes by the display at %.0f,%.0f, %.0f times a second%s", d.left, d.top, 1 / here.period, here.output ? "" : ", as far as Windows says");
        return true;
    }
    /// Following the pointer uses everything the display has. Poses on their own play well at 60.
    void wait(bool brisk, bool frugal) {
        const double enough = brisk && !frugal ? 0 : 1 / 60. - .003;
        do {
            const double t = now();
            if (hasty < 8 && refreshed()) {
                hasty = now() - t < .0005 ? hasty + 1 : 0; // it doesn't wait on this system
                if (hasty == 8 && here.output) {           // but the other way may
                    here.output = nullptr;
                    hasty = 0;
                }
            } else {
                const double due = std::max(0., last + here.period - t);
                LARGE_INTEGER l;
                l.QuadPart = -LONGLONG(due * 1e7) - 1;
                if (due > 0 && SetWaitableTimer(timer, &l, 0, nullptr, nullptr, FALSE))
                    WaitForSingleObject(timer, 100);
            }
        } while (now() - last < enough);
        last = now();
    }
    void rested() { last = now(); }
};
} // namespace

uint32_t Hand::held() {
    uint32_t h = 0;
    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
        h |= SCPrimary;
    if (GetAsyncKeyState(VK_RBUTTON) & 0x8000)
        h |= SCSecondary;
    if (GetAsyncKeyState(VK_MBUTTON) & 0x8000)
        h |= SCMiddle;
    if ((h & 3u) && GetSystemMetrics(SM_SWAPBUTTON))
        h = (h & 4u) | ((h & 1u) << 1) | ((h & 2u) >> 1);
    return h;
}
// The foreground notification arrives before some windows finish starting.
// Probe once with a zero timeout. The ordinary wait cursor covers later loads.
static bool starting(DWORD process) {
    if (!process || process == GetCurrentProcessId())
        return false;
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process);
    if (!handle)
        return false;
    FILETIME made{}, exit{}, kernel{}, user{}, clock{};
    GetSystemTimeAsFileTime(&clock);
    const auto ticks = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    const bool result = GetProcessTimes(handle, &made, &exit, &kernel, &user) &&
                        ticks(clock) >= ticks(made) && ticks(clock) - ticks(made) < 900000000ull &&
                        WaitForSingleObject(handle, 0) == WAIT_TIMEOUT && WaitForInputIdle(handle, 0) == WAIT_TIMEOUT;
    CloseHandle(handle);
    return result;
}
bool Hand::busy() {
    CURSORINFO c{sizeof(CURSORINFO)};
    return real() && GetCursorInfo(&c) && (c.flags & CURSOR_SHOWING) && c.hCursor &&
           (c.hCursor == LoadCursorW(nullptr, IDC_WAIT) || c.hCursor == LoadCursorW(nullptr, IDC_APPSTARTING));
}
bool Hand::overText() {
    CURSORINFO c{};
    c.cbSize = sizeof c;
    return GetCursorInfo(&c) && c.hCursor && c.hCursor == LoadCursorW(nullptr, IDC_IBEAM);
}
const wchar_t *Desktop::State::words() const {
    if (!drawing)
        return L"Can’t be drawn on this computer";
    if (watching) {
        if (performing)
            return L"Performing on the spare screen";
        switch (activity) {
        case Wander::Jump: return L"Leaping across the spare screen";
        case Wander::Perch: return L"Perched on a window";
        case Wander::Chase:
            return L"Playing with a toy";
        case Wander::Toss: return L"Playing ball";
        case Wander::Nap: return L"Taking a nap";
        case Wander::Dive:
        case Wander::Under:
        case Wander::Emerge: return L"Behind the wallpaper";
        case Wander::Walk: return L"Exploring the spare screen";
        default: return reason == Game ? L"Watching you play" : L"Watching from over there";
        }
    }
    switch (reason) {
    case Active:
        if (solo)
            return L"Cursor only";
        if (follower == GameMode::Beside)
            return inGame ? L"Following the game cursor" : L"Following the app cursor";
        if (follower == GameMode::Dot)
            return inGame ? L"Using your dot in game" : L"Following your dot";
        return L"On your desktop";
    case Video:
        return L"Keeping a video clear";
    case FullScreen:
        return L"Making way for full screen";
    case Disabled: return L"Paused";
    case Crosshair: return L"Game crosshair";
    case Game: return L"Away while you play";
    case Screen: return L"Display asleep";
    case Snipping: return L"Keeping the screen clear for Snipping Tool";
    case Excluded: return L"Making way for this app";
    case OwnCursor: return L"Making way for its cursor";
    }
    return L"";
}

Desktop::Desktop(const Prefs &p, std::function<void()> c, std::unique_ptr<Hand> h) : hand(std::move(h)), changed(std::move(c)), asked(p) {
    senses = std::make_unique<Senses>();
    news = Settings | Displays | Power;
    thread = CreateThread(nullptr, 0, begin, this, 0, nullptr);
    if (thread)
        SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL);
}
Desktop::~Desktop() {
    quit = true;
    SetEvent(senses->stir);
    if (thread) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
}
void Desktop::tell(uint32_t what) {
    news |= what;
    SetEvent(senses->stir);
}
void Desktop::use(const Prefs &p) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        asked = p;
    }
    tell(Settings);
}
void Desktop::request(int clip) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        wanted = clip;
    }
    SetEvent(senses->stir);
}
void Desktop::playCostume(const wstring &pet, int kind) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (told.reason != Active || told.reduced || !costume(kind))
            return;
        requestedCostume = {pet, kind, now() + 3};
        trickRequest = {};
    }
    SetEvent(senses->stir);
}
bool Desktop::perform(const wstring &pet, int kind, bool sparkles) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (kind < 1 || kind > sc_trick_count() || !clearForVisit() || told.reason != Active ||
            told.reduced || told.inGame || told.follower != GameMode::Away)
            return false;
        trickRequest = {pet, kind, now() + 5, sparkles && kind == SCTrickStarJump};
        readyToVisit = false;
        requestedCostume = {};
    }
    SetEvent(senses->stir);
    return true;
}
void Desktop::pop() {
    popWanted = true;
    SetEvent(senses->stir);
}
Desktop::State Desktop::state() const {
    const std::lock_guard<std::mutex> hold(lock);
    return told;
}
void Desktop::home(HWND w, bool there) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        there ? void(homes.insert(w)) : void(homes.erase(w));
    }
    SetEvent(senses->stir);
}
void Desktop::away(bool a) {
    isAway = a;
    tell(Away);
}
DWORD WINAPI Desktop::begin(void *raw) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    static_cast<Desktop *>(raw)->run();
    CoUninitialize();
    return 0;
}

// ---- The loop -----------------------------------------------------------------------------------
namespace {
/// How well it goes, for the notes.
struct Tally {
    int pictures = 0, steps = 0;
    double began = now(), spent = 0, longest = 0, last = 0, way = 0, gap = 0;
    void add(double t, bool moving) {
        const double seconds = now() - t;
        pictures++;
        spent += seconds;
        longest = std::max(longest, seconds);
        if (last > 0) {
            steps++;
            way += t - last;
            gap = std::max(gap, t - last);
        }
        last = moving ? t : 0;
        if (now() - began > 10)
            tell();
    }
    void tell() {
        if (pictures > 10)
            note("%d pictures in %.0f s, %.2f ms each, %.1f ms at most. On the move one every %.2f ms, and after %.1f ms at the latest", pictures, now() - began,
                 1000 * spent / pictures, 1000 * longest, 1000 * way / std::max(1, steps), 1000 * gap);
        const double keep = last;
        *this = {};
        last = keep;
    }
    void rested() { last = 0; }
};
} // namespace
void Desktop::run() {
    studio = Studio::open();
    if (studio)
        Studio::warmLoading();
    if (studio)
        stage = std::make_unique<Stage>(*studio);
    ears = std::make_unique<Ears>(senses->stir);
    if (hand->real())
        survey = std::make_unique<ScreenSurvey>(senses->stir);
    writing = std::make_unique<WritingSpace>(hand->field());
    engine = sc_create(uint64_t(GetTickCount64()) * 2654435761u + GetCurrentProcessId());
    sc_dog_bubbles(engine, 1);
    Beat beat;
    Tally tally;
    int resets = 0;
    bool rebuiltLayer = false;
    double lastReset = -10;
    while (!quit && studio) {
        if (news & Displays)
            beat.look();
        hear();
        if (coming)
            change();
        const double t = now();
        const int previousFailures = failed;
        const double requested = std::min(tick(), coming ? .008 : 1e9);
        const bool missed = failed > previousFailures;
        if (!missed && !failed)
            rebuiltLayer = false;
        // Wake for expiry even if the pet is asleep and the media service
        // hasn't returned. The next hear() revokes the old permission.
        const double wait = survey ? survey->delay(requested) : requested;
        isDotted = pointer.taken();
        if (taking_notes && stage && (stage->visible() || riding))
            tally.add(t, moving && wait <= .022);
        else
            tally.rested();
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        if (quit)
            break;
        // A lost device must not wait for its own vertical blank. A short
        // interruption on a healthy device gets another frame at about 60 Hz,
        // even with no mouse reports or a continuous stream of them.
        const bool lost = studio->lost();
        // Only a healthy stretch of actual pictures replenishes the retry
        // budget. A slow rebuild itself must not buy unlimited attempts.
        if (resets && !lost && !failed && stage->visible() && t - lastReset > 5)
            resets = 0;
        if (!lost && failed > 12 && !rebuiltLayer) {
            // Keep the working device, shader programs and fitted pet.
            // Recreate only the transparent windows and their bitmaps first.
            note("refreshing the desktop layers");
            failed = 0;
            rebuiltLayer = true;
            company.reset();
            stage.reset();
            stage = std::make_unique<Stage>(*studio);
            stage->protect(displays, blocked);
            continue;
        }
        if (lost || failed > 12) {
            note(lost ? "the graphics device is gone" : "nothing gets drawn");
            failed = 0;
            rebuiltLayer = false;
            if (pointer.worn())
                pointer.takeOff(dpiAt(display));
            company.reset();
            stage.reset();
            studio.reset();
            lastReset = t;
            if (!quit && resets < 2) {
                studio = Studio::open(resets != 0);
                ++resets;
                if (!studio && resets == 1) {
                    studio = Studio::open(true);
                    ++resets;
                }
            }
            if (studio) {
                stage = std::make_unique<Stage>(*studio);
                stage->protect(displays, blocked);
                beat.look();
            }
            continue;
        }
        if (missed) {
            const double delay = std::max(0., 1. / 60 - (now() - t));
            MsgWaitForMultipleObjectsEx(0, nullptr, DWORD(std::ceil(delay * 1000)),
                                        QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            beat.rested();
            continue;
        }
        if (wait <= .022) {
            const int seat = outing == Outing::Watching ? retreat.seat : display;
            if (seat >= 0 && seat < int(displays.size()))
                if (beat.follow(displays[size_t(seat)].limits))
                    tally.tell(); // each has a rhythm of its own
            beat.wait(moving && !outingPet.active(), battery.saving);
        } else {
            // Continuous game mouse reports need not redraw a sleeping pet.
            const DWORD count = outingPet.active() ? 0 : 1;
            MsgWaitForMultipleObjects(count, &senses->stir, FALSE, wait > 60 ? INFINITE : DWORD(std::lround(wait * 1000)), QS_ALLINPUT);
            beat.rested();
        }
    }
    if (!quit) { // give up, and the pointer back
        available = false;
        publish();
    }
    pointer.giveBack();
    isDotted = false;
    voice.quiet();
    gameAudio.follow({}, nullptr);
    company.reset();
    stage.reset();
    studio.reset();
    survey.reset();
    ears.reset();
    writing.reset();
    sc_destroy(std::exchange(engine, nullptr));
}
/// Whatever the rest of the app had to say since the last time.
void Desktop::hear() {
    const uint32_t what = news.exchange(0);
    if (what & (Displays | Settings | Pointers)) {
        arrowSensor.reset();
        if (stage) stage->clearGrip();
        BOOL moves = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
        reduced = !moves;
    }
    if (what & Displays) {
        company.reset();
        leaveSpare();
        spare.reset(engine);
        edges.stop(engine);
        writing->clear();
        displays = hand->screens();
        gameDisplay = -1; // display indices may have changed
        for (const auto &d : displays)
            note("display at %.0f,%.0f, %.0f by %.0f, scaled %.0f%%", d.limits.left, d.limits.top, d.limits.width, d.limits.height, d.scale * 100);
        display = std::clamp(display, 0, std::max(0, int(displays.size()) - 1));
        if (outing == Outing::Watching)
            foundGameAt = -10;
    }
    if (what & (Displays | Pointers))
        pointer.renew(dpiAt(display));
    if (what & Settings) {
        const Prefs before = prefs;
        {
            const std::lock_guard<std::mutex> hold(lock);
            prefs = asked;
        }
        if (company && (!prefs.living.enabled || prefs.pointerTheme.enabled))
            company.reset();
        if (outingPet.active() && (before.sight.roam != prefs.sight.roam || before.tricks != prefs.tricks)) {
            leaveSpare();
            setOutAt = now();
        }
        if (prefs.pointerTheme.enabled)
            coming = false;
        else
            change();
        if (cat && !prefs.pointerTheme.enabled)
            voice.match(cat, prefs.motion().speed, prefs.cat);
        sc_nap_after(engine, prefs.motion().sleep);
        if (prefs.pointerTheme.enabled || !prefs.sound || prefs.effectsVolume <= 0)
            voice.quiet();
        else if (!before.sound || before.effectsVolume != prefs.effectsVolume)
            voice.level(prefs.effectsVolume);
        pointer.style(prefs.desktopPointer(), dpiAt(display));
        retryAt = 0;
        mode = -1;
    }
    if (what & Power || now() - lifted > 20) {
        lifted = now();
        const auto e = battery.look();
        if (prefs.power && e == Battery::PluggedIn)
            pending = SCPerk;
        else if (prefs.power && e == Battery::Low)
            pending = SCYawn;
    }
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (wanted >= 0)
            pending = std::exchange(wanted, -1);
        if (requestedCostume.kind) {
            pendingCostume = std::exchange(requestedCostume, {});
            deskTricks.pending = {};
        }
        if (trickRequest.kind) {
            deskTricks.pending = std::exchange(trickRequest, {});
            pendingCostume = {};
        }
        if (reduced || reason != Active || !clearForVisit())
            deskTricks.pending = {};
        if (reduced || reason != Active)
            pendingCostume = {};
    }
    if (const auto level = ears->volume.exchange(-1.f);
        !prefs.pointerTheme.enabled && level >= 0 && (reason == Active || outing == Outing::Watching))
        sc_volume_level(engine, level);
    const uint32_t f = senses->front;
    if (f != front || (what & Displays)) {
        writing->clear();
        textMouse = {};
        pointer.readable(TextMouse::Phase::Plain, false, dpiAt(display));
    }
    bool sceneChanged = false;
    if (survey) {
        const bool enabled = prefs.enabled && !isAway && !displays.empty();
        if ((what & Displays) || enabled != surveying) {
            surveying = enabled;
            survey->watch(displays, enabled);
        } else if (f != front)
            survey->refresh();
        sceneChanged = survey->take(scene);
        if (!blocked.empty()) {
            POINT p{};
            if (hand->pointer(p)) {
                const int screen = Display::at(displays, {double(p.x), double(p.y)});
                if (screen != pointerScreen)
                    sceneChanged = true;
            }
        }
    }
    consider(what || f != front || sceneChanged);
    front = f;
}
/// Another one takes over, in the very same place, or the same one in other clothes. That takes a
/// moment, and until then everything goes on as it was.
void Desktop::change() {
    const auto *file = prefs.file();
    if (!file)
        return;
    CatRef next = file->matches(cat) ? cat : cat ? file->fetch() : file->open();
    coming = !next && file->opens();
    if (!next)
        return;
    next = forProfile(next, prefs.profile(), prefs.cat, prefs.modelDirectory);
    if (next == cat)
        return;
    sparkleOrigin.reset();
    edges.stop(engine);
    leaveSpare();
    spare.reset(engine);
    const bool other = cat && cat->body != next->body;
    // The engine first, as it looks at the old one until it is told not to.
    sc_use_model(engine, next->motion());
    cat = next;
    voice.match(cat, prefs.motion().speed, prefs.cat);
    if (other)
        pending = SCPerk;
}
UINT Desktop::dpiAt(int i) const { return i >= 0 && i < int(displays.size()) ? UINT(std::lround(displays[size_t(i)].scale * 96)) : 96; }

/// Whose turn is it with the pointer?
void Desktop::consider(bool sure) {
    const double t = now();
    if (!sure && reason != Snipping && t - considered < (scene.paused.empty() ? .5 : .15))
        return;
    considered = t;
    const HWND previous = frontApp.window;
    frontApp = hand->front();
    const auto &p = frontApp;
    const bool browser = ScreenMap::browser(p.exe);
    manners.enter(p, browser && hand->real() && pointerConfined());
    // Browser windows can share the same process and program path. Do not
    // carry an invisible player cursor into a newly active browser window.
    if (browser && (previous != p.window || reason == Video))
        manners.forget();
    toolsVisible = desktopTools(p.exe);
    const bool external = p.process != GetCurrentProcessId() && !p.exe.empty();
    const bool sleeping = isAway || displays.empty();
    const bool snipping = prefs.enabled && !sleeping && hand->real() &&
                          (RegionSelector::visible(senses->selector.load()) ||
                           RegionSelector::visible(scene.selector) ||
                           (external && RegionSelector::visible(p.window, &p)));
    const bool detected = external && prefs.enabled && !sleeping && !prefs.excluded.count(p.exe) && hand->plays(p);
    const bool full = external && !sleeping && prefs.enabled && hand->real() && p.fills(displays);
    foregroundFull = full;
    const bool paused = full && scene.confirmedPause(p);
    const int foreground = (full || !scene.blocked.empty()) ? displayOf(p.window, displays) : -1;
    auto video = scene.protection(p, foreground, full);
    POINT mouse{};
    pointerScreen = !video.blocked.empty() && hand->pointer(mouse)
                        ? Display::at(displays, {double(mouse.x), double(mouse.y)})
                        : -1;
    movieDisplay = video.movie(pointerScreen);
    blocked = std::move(video.blocked);
    stage->protect(displays, blocked);
    const auto proposed =
        Route::choose(prefs, sleeping, external ? p.exe : wstring{}, detected,
                      !prefs.pointerTheme.enabled && manners.makingWay,
                      external ? p.identity() : wstring{}, full, movieDisplay >= 0, paused, snipping);
    protectedDisplay = prefs.pointerTheme.enabled || full || !blocked.empty() || proposed.reason != Active ||
                       proposed.follows() || proposed.inGame;
    if (protectedDisplay) {
        readyToVisit = false;
        deskTricks.pending = {};
    }
    enter(proposed, p);
    const bool listenForBeat = hand->real() && !solo && prefs.enabled && prefs.music && !reduced &&
                               cat && !writing->secret() && blocked.empty() && !sleeping && !snipping &&
                               proposed.allowsDance(outing == Outing::Watching);
    const auto *gameRule = listenForBeat && external ? prefs.rhythm.find(p) : nullptr;
    const auto *player = !gameRule && listenForBeat && proposed.allowsPlayer() && prefs.rhythm.player
                             ? &*prefs.rhythm.player
                             : nullptr;
    gameAudio.follow(p, gameRule, false, player, &prefs.excluded);
    if (!gameAudio.tracking()) {
        gameBeat = {};
        dance = {};
    }
    if (!solo && hand->real() && proposed.reason == Active && !proposed.follows())
        launches.foreground(external ? p.process : 0, t, starting);
    else
        launches = {};
}
void Desktop::enter(Route proposed, const Program &p) {
    const bool other = proposed != route || solo != prefs.pointerTheme.enabled;
    solo = prefs.pointerTheme.enabled;
    route = proposed;
    artDefault = route.drawing ? DrawingTools::fallback(p.exe, p.identity()) : SCArtNone;
    artWatch.follow(artDefault && hand->real() && cat && !cat->imported && prefs.drawing.mode == DrawingMode::Auto
                        ? &p : nullptr);
    const Reason next = route.reason;
    if (solo || next != Active || route.inGame || route.drawing)
        dragRecovery = {};
    reason = next;
    if (solo) {
        if (other) {
            if (pointer.worn())
                pointer.takeOff(dpiAt(display));
            senses->listen({});
            ears->listen(false);
            stage->unmark();
            outing = Outing::None;
            vanish();
            pending = mode = -1;
            deskTricks = {};
            manners.forget();
            moving = false;
            loads.reset();
            failed = 0;
        }
        if (next != Active) {
            pointer.giveBack();
            dotted = isDotted = false;
        }
        publish();
        return;
    }
    if (next != Active || route.follows())
        pendingCostume = {};
    if (other) {
        if (next == Snipping) {
            // Restore every system role before touching any optional art.
            // In particular the sizing cross must belong to Windows again.
            pointer.giveBack();
            dotted = isDotted = false;
            manners.forget();
            pending = -1;
            retryAt = 0;
        }
        arrowSensor.reset();
        stage->clearGrip();
        stage->clearDecor();
        pointer.decorate(false, 0, dpiAt(display));
        edges.stop(engine);
        leaveSpare();
        spare.reset(engine);
        stage->dreams.stop();
        stage->chase = {};
        loads.reset();
        sc_loading(engine, SCWaitOff);
        textMouse = {};
        writing->clear();
        static const char *const names[] = {"on the desktop",      "paused",
                                            "away from a game",    "away from the display",
                                            "away from a program", "away from a cursor",
                                            "game crosshair",      "full screen",
                                            "full-screen video",   "snipping region"};
        note("%s, with %s in front", names[next], narrow(p.exe).c_str());
    }
    const bool making =
        next == Game || next == Excluded || next == OwnCursor || next == FullScreen || next == Video;
    if (next != Crosshair)
        stage->unmark();
    if (next == Active) {
        if (route.inGame || route.follows())
            manners.forget();
        if (!route.pointerMode(prefs) && pointer.taken()) {
            pointer.giveBack();
            dotted = false;
        }
        senses->listen({hand->real(), hand->real() && !route.follows() && prefs.typing,
                        hand->real() && prefs.gestures && !route.drawing});
        ears->listen(prefs.music && !prefs.rhythm.player && !reduced);
        if (outing != Outing::None)
            comeBack();
        else if (other)
            sc_reset(engine);
        const int m = dotted ? route.pointerMode(prefs) : 0;
        if (m != mode) {
            mode = m;
            sc_retarget(engine, mode, prefs.size);
        }
    } else if (next == Crosshair) {
        game = p.window;
        if (other) {
            // Only the small still remains. The game owns the cursor and every input.
            pointer.giveBack();
            dotted = false, mode = -1, pending = -1;
            senses->listen({});
            ears->listen(false);
            outing = Outing::None;
            vanish();
        }
    } else if (making) {
        makeWay(p);
    } else if (other || outing != Outing::None) {
        senses->listen({});
        ears->listen(false);
        pointer.giveBack();
        dotted = false, mode = -1;
        outing = Outing::None;
        vanish();
    }
    publish();
}
void Desktop::publish() {
    State s;
    s.reason = reason;
    s.follower = route.follower;
    s.inGame = route.inGame;
    s.reduced = reduced;
    s.watching = outing == Outing::Watching;
    if (s.watching && outingPet.active()) {
        s.activity = Wander::Move(outingPet.frame().move);
        s.performing = outingPet.frame().meme != 0;
    }
    s.cursorAvailable = available;
    s.solo = solo;
    s.drawing = studio != nullptr;
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (told == s)
            return;
        told = s;
    }
    if (changed)
        changed();
}
void Desktop::vanish() {
    sparkleOrigin.reset();
    if (company)
        company->pause(prefs, now());
    outingPet.stop();
    pendingCostume = {};
    popWanted = false;
    edges.stop(engine);
    spare.reset(engine);
    suppressed = false;
    riding = false;
    stature = 1;
    if (stage)
        stage->hide();
    voice.quiet();
    sc_reset(engine);
}

// ---- Making way -----------------------------------------------------------------------------------
/// The pointer belongs to the program in front from this moment on. He takes a little longer to
/// be gone, and with a display to spare he only goes that far.
void Desktop::makeWay(const Program &p) {
    POINT mouse{};
    const SCPoint cursor = hand->pointer(mouse) ? SCPoint{double(mouse.x), double(mouse.y)} : portrait.anchor;
    const double t = now();
    const bool there = stage->visible() && outing != Outing::Gone;
    pointer.giveBack();
    dotted = false, mode = -1;
    riding = false;
    pending = -1;
    // Repeated foreground checks must not send him to a different monitor
    // as he runs, follows the pointer with his eyes or plays on the spare.
    const bool watching = outing == Outing::Watching && game == p.window && gameDisplay >= 0;
    int show = movieDisplay >= 0 ? movieDisplay : displayOf(p.window, displays);
    if (show < 0)
        show = watching ? gameDisplay : Display::at(displays, cursor);
    if (!watching || show != gameDisplay)
        departure = there ? portrait.anchor : cursor;
    game = p.window;
    gameDisplay = show;
    foundGameAt = t;
    const double size = prefs.size * (show >= 0 ? displays[size_t(show)].scale : 1);
    auto occupied = scene.occupied();
    occupied.insert(blocked.begin(), blocked.end());
    if (reason == Video) {
        const int foreground = displayOf(p.window, displays);
        if (foreground >= 0 && (prefs.sight.games.contains(p.exe) || hand->plays(p)))
            occupied.insert(foreground);
    }
    const auto next = Retreat::plan(departure, size, show, displays, occupied);
    if (next.seat < 0) {
        if (reason == Video || !blocked.empty() || reduced) {
            ears->listen(false);
            if (outing != Outing::Gone)
                goAway();
            return;
        }
        if (outing == Outing::Leaving || outing == Outing::Gone)
            return;
        if (!there) {
            goAway();
            return;
        }
        ears->listen(false);
        outing = Outing::Leaving;
        setOut(next, t);
        return;
    }
    if (outing == Outing::Watching && retreat == next)
        return;
    if (!there || reason == Video || reduced || !blocked.empty()) {
        sc_reset(engine);
        const auto &destination = displays[size_t(next.seat)];
        sc_enter(engine, Retreat::outside(next.at, destination.limits, prefs.size * destination.scale));
    }
    outing = Outing::Watching;
    ears->listen(prefs.music && !prefs.rhythm.player && !reduced);
    setOut(next, t);
}
void Desktop::setOut(const Retreat &next, double t) {
    leaveSpare();
    spare.reset(engine);
    if (next.seat >= 0 && prefs.sight.roam.enabled && prefs.edges.enabled && !reduced)
        spare.consider(prefs.edges.zoom);
    retreat = next;
    setOutAt = t;
    suppressed = false;
    // The mouse is still heard, to know how lively it is over there, and when it is over.
    senses->listen({hand->real(), hand->real() && prefs.typing, false});
    sc_lure(engine, SCLure{});
    sc_retarget(engine, 2, prefs.size);
    sc_send(engine, errand(next.look));
    publish();
}
SCErrand Desktop::errand(SCPoint eye) const {
    return {outing == Outing::Watching ? SCErrandWatch : SCErrandLeave, retreat.at, retreat.look, eye,
            outing == Outing::Watching ? senses->clicks + (prefs.typing ? senses->keys.load() : 0u) : 0u};
}
/// Off the screen. Nothing of him runs now, unless he has to find out by himself when a program is
/// done with its cursor.
void Desktop::goAway() {
    outing = Outing::Gone;
    vanish();
    senses->listen({(reason == OwnCursor || (reason == Video && displays.size() > 1)) && hand->real(),
                    false, false});
    publish();
}
// sc_act leaves the pose at its current feet. Rejoin normal movement
// from there on any interruption, including a change of monitor or pet.
void Desktop::leaveSpare() {
    if (!outingPet.active())
        return;
    const auto at = outingPet.frame().anchor;
    outingPet.stop();
    if (stage)
        stage->dreams.stop();
    sc_lure(engine, {});
    sc_enter(engine, at);
}
/// The pointer is his again. He runs up to it from wherever he is.
void Desktop::comeBack() {
    leaveSpare();
    const auto was = std::exchange(outing, Outing::None);
    spare.reset(engine);
    if (!route.follows() && prefs.edges.enabled && !reduced)
        edges.welcome(was == Outing::Gone);
    sc_send(engine, SCErrand{});
    sc_lure(engine, SCLure{});
    if (was == Outing::Gone) {
        POINT p{};
        hand->pointer(p);
        const SCPoint at{double(p.x), double(p.y)};
        sc_reset(engine);
        if (const int i = Display::at(displays, at); i >= 0)
            sc_enter(engine, Retreat::outside(at, displays[size_t(i)].limits, prefs.size * displays[size_t(i)].scale));
    }
}
/// Does the program in front show a cursor of its own? Asked at every look while the mouse moves.
bool Desktop::mind(POINT p, bool moved, double elapsed) {
    const uint32_t count = senses->reports, fresh = std::min<uint32_t>(count - reports, 60);
    reports = count;
    region = {};
    if (const int i = Display::at(displays, {double(p.x), double(p.y)}); i >= 0) {
        const auto &d = displays[size_t(i)];
        region = hand->real() ? PointerRegion::at(d, p, foregroundFull || route.inGame)
                              : PointerRegion::classify(d, p, nullptr, nullptr, false);
    }
    if (route.inGame || route.follows() || !hand->real())
        return false;
    if (region.shell)
        return region.observe(manners,Shape::Ordinary,moved,int(fresh),false,elapsed);
    if (!moved && !fresh)
        return false;
    // Foreground changes wake hear(). Reuse that identity between changes.
    // Opening the same process and resolving its package on every pointer
    // report is unnecessary, especially on a high-refresh display.
    if (frontApp.process == GetCurrentProcessId())
        return false;
    return region.observe(manners,shapeOf(frontApp),moved,int(fresh),hand->held()!=0,elapsed);
}
/// On his way, or watching. The mouse is only something to look at.
double Desktop::roam() {
    const double t = now(), elapsed = std::clamp(t - lastTick, 0., .35);
    lastTick = t;
    POINT mouse{};
    if (!hand->pointer(mouse))
        mouse = last;
    const SCPoint at{double(mouse.x), double(mouse.y)};
    const bool moved = mouse.x != last.x || mouse.y != last.y;
    if (reason == OwnCursor && mind(mouse, moved, elapsed)) {
        last = mouse;
        consider(true);
        return 0;
    }
    if (moved) {
        last = mouse;
        arrowMovedAt = t;
    }
    const int seat = retreat.seat >= 0 ? retreat.seat : std::max(0, Display::at(displays, {portrait.anchor.x, portrait.anchor.y}));
    if (seat >= int(displays.size()))
        return .1;
    const double scale = displays[size_t(seat)].scale;
    if (outing == Outing::Watching) {
        // It can go to another display, or full screen, after it was started.
        if (t - foundGameAt > (t - setOutAt < 6 ? .8 : 3)) {
            const auto before = retreat;
            makeWay(hand->front());
            if (outing != Outing::Watching || !(retreat == before))
                return 0;
        }
        // An arrow that comes over is fair game.
        const bool over = Display::at(displays, at) == seat;
        const bool near_ = over && t - arrowMovedAt < 2.5 && std::hypot(at.x - portrait.anchor.x, at.y - portrait.anchor.y) < 3 * prefs.size * scale;
        const auto &settings = prefs.sight.roam;
        const auto &monitor = displays[size_t(seat)];
        const auto work = monitor.open;
        const auto size = Wander::fitSize(work, prefs.size * scale);
        const auto speed = prefs.motion().speed;
        const bool explore = settings.enabled && !reduced && Wander::enough(work, size);
        if (outingPet.active() && (!explore || !outingPet.fits(work, size) || pending >= 0)) {
            leaveSpare();
            setOutAt = t;
            publish();
        }
        const bool sprint = explore && prefs.edges.enabled && prefs.edges.zoom.spare &&
                            prefs.edges.zoom.frequency != ZoomSettings::Off && !near_ && pending < 0;
        const bool zooming = !outingPet.active() && spare.prepare(engine, t, t - setOutAt, elapsed, monitor.limits,
                                                                 portrait.anchor, retreat.at, size, speed, sprint);
        if (!zooming && !outingPet.active() && explore && pending < 0 && !near_ && t - setOutAt > 2.85 &&
            (std::hypot(portrait.anchor.x - retreat.at.x, portrait.anchor.y - retreat.at.y) < 1.8 * size || t - setOutAt > 8.)) {
            sc_lure(engine, {});
            outingPet.setPet(prefs.cat);
            outingPet.start(work, size, portrait.anchor, portrait.yaw, cat->motion(), settings, prefs.tricks);
        }
        if (outingPet.active()) {
            if (outingPet.asks(t))
                outingPet.observe(settings.windows || (settings.wallpaper && prefs.tricks) ? hand->view(work, game) : vector<Surface>{}, t);
            const auto aim = t - arrowMovedAt < 1.5 && !over ? at : retreat.look;
            const auto before = outingPet.frame().move;
            const int previousAct = outingPet.frame().meme;
            const auto frame = outingPet.advance(elapsed, speed, aim, settings, prefs.tricks,
                                                  near_ ? std::optional<SCPoint>(at) : std::nullopt);
            if (before != frame.move || previousAct != frame.meme)
                publish();
            senses->take();
            if (gameAudio.tracking()) tell(world());
            auto f = poseWander(engine, frame, prefs.options(), t, portrait);
            if (gameBeat.strength > 0 && !frame.meme && !frame.play &&
                (frame.move == Wander::Watch || frame.move == Wander::Walk || frame.move == Wander::Perch)) {
                dance.pose(cat->motion(), gameBeat, portrait, f, elapsed, near_, frame.move == Wander::Walk);
            } else dance = {};
            noted(f);
            voice.react(f, engine, prefs.sound, prefs.effectsVolume, .82);
            stage->dreams.update(*cat, portrait, f, work, scale, t, prefs.tricks && frame.move == Wander::Nap);
            const bool ok = stage->show(*cat, portrait, f, scale, work, false, true, 0, &frame);
            failed = ok ? 0 : failed + 1;
            if (ok)
                stage->raise();
            hand->shown(*stage, f, t);
            // A performance uses Watch and SCIdle, but the rig and timed signs still move.
            moving = !frame.resting() || gameBeat.strength > 0;
            return moving ? 0. : (frame.clip == SCSleep ? 1. / 15 : 1. / 30);
        }
        if (!zooming) {
            sc_lure(engine, near_ ? SCLure{SCLurePrey, at, 0} : SCLure{});
            sc_send(engine, errand(t - arrowMovedAt < 1.5 && !over ? at : retreat.look));
        }
    }
    if (pending >= 0)
        sc_request(engine, std::exchange(pending, -1));
    stature += (1 - stature) * (1 - std::exp(-elapsed / .07));
    if (std::abs(1 - stature) < .002)
        stature = 1;
    SCOptions o = prefs.options();
    o.size *= stature;
    tell(world());
    senses->take();
    SCInput in{};
    in.now = t;
    in.pointer = retreat.at;
    in.screen = displays[size_t(seat)].open;
    in.scale = scale;
    SCOutput f = sc_step(engine, o, in);
    sc_portrait(engine, &portrait);
    if (outing == Outing::Watching && gameAudio.tracking())
        dance.pose(cat->motion(), gameBeat, portrait, f, elapsed,
                   spare.busy() || sc_flourish_active(engine) || sc_trick_active(engine));
    noted(f);
    voice.react(f, engine, prefs.sound, prefs.effectsVolume);
    const bool ok = stage->show(*cat, portrait, f, scale, displays[size_t(seat)].limits,
                                false, spare.busy(), spare.repeatY());
    failed = ok ? 0 : failed + 1;
    if (ok) {
        stage->raise();
        hand->shown(*stage, f, t);
    }
    if (outing == Outing::Leaving) {
        // Out of sight, on every side of every display.
        const double tile = portrait.span * 4.76;
        const bool seen = std::any_of(displays.begin(), displays.end(), [&](const Display &d) {
            return f.anchor.x + .64 * tile > d.limits.left && f.anchor.x - .64 * tile < d.limits.left + d.limits.width &&
                   f.anchor.y + .42 * tile > d.limits.top && f.anchor.y - .88 * tile < d.limits.top + d.limits.height;
        });
        if (!seen || t - setOutAt > 4) {
            goAway();
            return .25;
        }
    }
    moving = spare.busy() || f.velocity > 8;
    return spare.busy() || gameBeat.strength > 0 ? 0 :
           gameAudio.tracking() ? std::min(.10, f.nextTick) : f.nextTick;
}
/// Nobody can see him. All that is left to do is to notice when a program no longer uses a cursor
/// of its own, or has gone.
double Desktop::listen() {
    if (reason != OwnCursor)
        return 1; // another program in front is heard of right away
    const double t = now(), elapsed = std::clamp(t - lastTick, 0., .35);
    lastTick = t;
    POINT p{};
    if (!hand->pointer(p))
        return .5;
    const bool moved = p.x != last.x || p.y != last.y;
    last = p;
    if (mind(p, moved, elapsed)) {
        consider(true);
        return 0;
    }
    return .25;
}

// ---- One step ---------------------------------------------------------------------------------------
/// Under the Start menu and the like nobody could see him. So there he goes into the picture of
/// the pointer, which is above everything, and comes along with it.
void Desktop::ride(POINT mouse, double t) {
    if (t - askedAt > .015) {
        askedAt = t;
        Size s;
        POINT at{};
        size_t row = 0;
        const bool known = stage->pixels(s, at, row) != nullptr;
        // Without his margins, which are for signs and rings.
        const LONG x = known ? s.wide / 5 : 0, y = known ? s.high / 6 : 0;
        const RECT place = known ? RECT{at.x + x, at.y + y, at.x + s.wide - x, at.y + s.high - y} : RECT{mouse.x, mouse.y, mouse.x, mouse.y};
        if (isUnderWindows(place, mouse))
            underAt = t;
    }
    const bool now_ = t - underAt < .15;
    if (now_ != riding)
        note((riding = now_) ? "he is in the pointer, above something of Windows' own" : "he is on the desktop again");
}
SCWorld Desktop::world() const {
    // Unrelated player sessions must never drive a selected game's dance.
    const int music = Dance::activity(prefs.music && !reduced, gameAudio.tracking(), gameBeat,
                                      ears->playing && !prefs.rhythm.player);
    return {prefs.tricks, music, prefs.power && battery.tired, senses->keys};
}
/// A password is nothing to tap along to.
void Desktop::tell(SCWorld w) {
    if (!writing->secret())
        typed += w.typed - typedSoFar;
    typedSoFar = w.typed;
    w.typed = prefs.typing && !route.follows() ? typed : 0u;
    sc_tell(engine, w);
}
/// What he is doing, for the notes.
void Desktop::noted(const SCOutput &f) {
    if (!taking_notes)
        return;
    if (f.clip != saidClip)
        note("he does: %s", sc_clip(saidClip = f.clip).key);
    if (menus.isOpen() != saidMenu)
        note((saidMenu = menus.isOpen()) ? "a menu is open" : "no menu any more");
}
bool Desktop::isHome(POINT p) const {
    const std::lock_guard<std::mutex> hold(lock);
    if (homes.empty())
        return false;
    const HWND w = GetAncestor(WindowFromPoint(p), GA_ROOT);
    return homes.count(w) > 0;
}
double Desktop::cursorTick() {
    // The native cursor tracks movement itself. No animation, raw input,
    // pet actions, crosshair, spare-screen visit or sound is needed.
    pending = -1;
    pendingCostume = {};
    popWanted = false;
    if (reason != Active || !hand->real() || displays.empty())
        return .12;
    CURSORINFO cursor{sizeof(CURSORINFO)};
    const bool ordinary = GetCursorInfo(&cursor) && cursor.flags == CURSOR_SHOWING &&
                          cursor.hCursor && Pointer::isOrdinary(cursor.hCursor);
    const auto p = cursor.ptScreenPos;
    const int index = ordinary ? Display::at(displays, {double(p.x), double(p.y)}) : -1;
    if (index < 0 || blocked.contains(index)) {
        pointer.giveBack();
        dotted = false;
        return .06;
    }
    if (dpiAt(index) != dpiAt(display))
        pointer.renew(dpiAt(index));
    display = index;
    if (!pointer.taken() && now() >= retryAt) {
        dotted = pointer.take(dpiAt(index));
        if (!dotted)
            retryAt = now() + 5;
        if (available != dotted) {
            available = dotted;
            publish();
        }
    }
    return .06;
}
double Desktop::tick() {
    // Includes every early exit, even a home-window fade, a failed
    // pointer read or a session switch in the middle of a pickup.
    struct PauseGroup {
        Desktop &desk;
        bool used = false;
        ~PauseGroup() {
            if (!used && desk.company && desk.company->active()) {
                desk.company->pause(desk.prefs, now());
                desk.stage->protect(desk.displays, desk.blocked);
            }
        }
    } group{*this};
    gameBeat = gameAudio.read(now());
    musicBpm = gameAudio.player() && gameBeat.strength > 0 ? int(std::lround(gameBeat.bpm)) : 0;
    if (gameBeat.strength <= 0) dance = {};
    if (solo)
        return cursorTick();
    if (reason == Snipping)
        return .06; // recover even if a non-activating overlay disappears without a focus change
    if (!cat || displays.empty())
        return .5;
    switch (outing) {
    case Outing::Leaving:
    case Outing::Watching:
        return roam();
    case Outing::Gone:
        return listen();
    case Outing::None:
        break;
    }
    if (reason == Crosshair) {
        stage->marker(*cat, prefs.sight, game, displays);
        return .5; // foreground changes wake us immediately, only check for a moved window
    }
    if (reason != Active)
        return 1;
    POINT mouse{};
    if (!hand->pointer(mouse)) {
        // Windows shows something that no program may look at, like the question whether one may
        // change the computer.
        dragRecovery = {};
        readyToVisit = false;
        deskTricks.pending = {};
        stage->hide();
        gameAudio.follow({}, nullptr);
        return .25;
    }
    const double t = now(), elapsed = std::clamp(t - lastTick, 0., .1);
    lastTick = t;
    const SCPoint at{double(mouse.x), double(mouse.y)};
    const int index = Display::at(displays, at);
    if (index < 0)
        return .1;
    if (index != display) {
        if (dpiAt(index) != dpiAt(display))
            pointer.renew(dpiAt(index));
        display = index;
    }
    const double scale = displays[size_t(index)].scale;
    const bool moved = mouse.x != last.x || mouse.y != last.y;
    // In a window of ours he is at home. There he is on the page, large or in his room.
    const bool home_ = isHome(mouse);
    if (gameAudio.tracking() &&
        ((home_ && !gameAudio.player()) || writing->secret() || blocked.contains(index))) {
        gameAudio.follow({}, nullptr);
        gameBeat = {};
        musicBpm = 0;
    }
    if (home_)
        readyToVisit = false;
    if (suppressed && !home_) {
        sc_reset(engine);
        suppressed = false;
        stature = nearlyGone;
    }
    const int desired = route.pointerMode(prefs);
    if (desired && !pointer.taken() && t >= retryAt) {
        dotted = pointer.take(dpiAt(index));
        note(dotted ? "the pointer is the dot" : "the pointer stays the arrow");
        if (!dotted)
            retryAt = t + 5;
        if (available != dotted) {
            available = dotted;
            publish();
        }
    }
    dotted = desired && pointer.taken();
    if (const int m = dotted ? route.pointerMode(prefs) : 0; m != mode) {
        mode = m;
        sc_retarget(engine, mode, prefs.size);
    }
    if (home_) {
        dragRecovery = {};
        loads.reset();
        stage->chase = {};
        sc_loading(engine, SCWaitOff);
        edges.stop(engine);
        writing->clear();
    }
    const bool canMark = dotted && hand->real() && (!route.follows() || (toolsVisible && !route.inGame));
    const auto hint = canMark ? arrowSensor.look(mouse, prefs.dot.arrows.titleBars,
                                                 (hand->held() & SCPrimary) != 0, t, toolsVisible)
                              : ArrowHint{};
    if (!canMark)
        arrowSensor.reset();
    auto decorate = [&](bool normal, bool pressed) {
        if (!pointer.decorate(normal && canMark && hint.shape == Arrow::None && !reduced &&
                              !route.inGame && prefs.dot.decor.animated(), t, dpiAt(index))) {
            stage->clearDecor();
            return false;
        }
        return stage->decorate(mouse, dpiAt(index), prefs.dot, pressed, t) || prefs.dot.decor.movesTip();
    };
    if (home_ && (suppressed || stature <= nearlyGone)) {
        if (!suppressed) {
            suppressed = true;
            stage->hide();
            pointer.takeOff(dpiAt(index));
        }
        const auto events = senses->take();
        const bool over = dotted && !route.follows() && hand->overText();
        const auto phase = textMouse.sample(mouse, over, over && prefs.typing ? std::optional(senses->keys.load()) : std::nullopt,
                                             hand->held(), events.pressed, events.scroll != 0 || !events.trail.empty());
        if (dotted) pointer.readable(phase, false, dpiAt(index));
        const bool animated = decorate(phase == TextMouse::Phase::Plain, events.pressed != 0);
        stage->showGrip(hint, mouse, dpiAt(index), prefs.dot);
        reports = senses->reports;
        last = mouse;
        return animated ? 1./60 : .1;
    }
    if (mind(mouse, moved, home_ ? 0 : elapsed)) {
        last = mouse;
        consider(true);
        return 0;
    }
    if (moved) {
        last = mouse;
        lastMoved = t;
    }
    // Make himself small on a menu, so that it can be read.
    menus.update(t, senses->pressedAt);
    if (home_ || !dotted ||
        !blocked.empty()) // on his own page, or while the pointer is the arrow and stays it
        riding = false;
    else
        ride(mouse, t);
    const double goal = home_ ? 0 : riding || (menus.isOpen() && menus.holds(mouse, scale)) ? onMenu : 1;
    stature += (goal - stature) * (1 - std::exp(-elapsed / .07));
    if (std::abs(goal - stature) < .002)
        stature = goal;
    if (pending >= 0)
        sc_request(engine, std::exchange(pending, -1));
    if (popWanted.exchange(false)) {
        note("he is asked for the balloon");
        sc_pop(engine);
    }

    SCOptions o = prefs.options();
    o.size *= stature;
    vector<SCDisplay> limits;
    for (const auto &d : displays)
        limits.push_back(d.limits);
    const auto polled = hand->held();
    auto heard = senses->take(polled);
    SCGesture touch = prefs.gestures && !route.drawing ? senses->gesture() : SCGesture{};
    SCWorld about = world();
    hand->add(heard, touch, about, t);
    const bool typingNow = about.typed != typedSoFar;
    tell(about);
    sc_gesture(engine, touch);
    SCInput in{};
    in.now = t;
    in.pointer = at;
    in.screen = limits.size() > 1 ? sc_cursor_bounds(at, limits[size_t(index)], limits.data(), int32_t(limits.size())) : limits[size_t(index)];
    in.scale = scale;
    in.held = heard.held;
    in.pressed = heard.pressed;
    in.scroll = heard.scroll / scale;
    in.trail = heard.trail.data();
    in.trailCount = int32_t(heard.trail.size());
    dragRecovery.apply(in, polled, !home_ && !touch.live && !route.drawing && !route.inGame &&
                       !blocked.contains(index) && !writing->secret() && !menus.isOpen());
    // Somebody writes, and he is in the way. So he walks out of it, for as long as the mouse rests.
    if (!route.follows() && prefs.typing && goal == 1 && !menus.isOpen() && WritingSpace::isFree(touch, t)) {
        if (const auto seat = writing->step(in, about.typed, portrait.anchor, o.size, displays[size_t(index)].open, [&] { return hand->overText(); }))
            sc_make_room(engine, *seat);
    } else
        writing->clear();
    const bool reading = !route.follows() && (hand->overText() || writing->movedAside());
    const bool free = !home_ && !riding && !route.inGame && !route.follows() && goal == 1 && !menus.isOpen() && !reading;
    const bool interrupt = in.pressed || in.held || in.hold || in.scroll != 0 || touch.live;
    const bool boot = launches.waiting(t, starting);
    const auto request = loads.step(t, free && (boot || hand->busy()), free && !edges.traveling(), interrupt, reduced);
    // The body stretches even if it borrows another family's gait. A custom mesh keeps its own shape.
    const auto wait = cat->waitStyle(request, reduced);
    sc_loading(engine, wait);
    const bool allowed = free && !reduced && !touch.live && wait == SCWaitOff && !stage->chase.active();
    const auto was = edges.step();
    const int gesture = pendingCostume.ready(prefs.cat, cat->finish.setAction(), in, allowed && !edges.traveling(), t - lastMoved);
    if (gesture)
        sc_flourish(engine, gesture, -1);
    // The counter is cumulative. Only a change means fresh typing.
    if (typingNow)
        lastTyping = t;
    const bool input = interrupt || typingNow;
    if (input || moved)
        lastInteraction = t;
    const double still = t - std::max(lastInteraction, lastMoved);
    const bool quiet = free && clearForVisit() && !writing->secret() && t - lastTyping >= 2 &&
                       !edges.traveling() && !pendingCostume.kind && !coming && !stage->chase.active() &&
                       !sc_flourish_active(engine) && !sc_trick_active(engine) && wait == SCWaitOff;
    const bool safe = allowed && quiet;
    const double stand = prefs.motion().sit;
    bool automatic = prefs.tricks && prefs.routines.idleTricks && !inFocus;
    // Typing reactions can be turned off. The last-input timestamp still
    // lets us avoid a spontaneous trick without monitoring any extra keys.
    if (automatic && safe && !deskTricks.performed && !deskTricks.pending.kind && hand->real() &&
        still >= DeskTricks::threshold(stand) && still < std::min(9., stand - .08)) {
        LASTINPUTINFO lastInput{sizeof lastInput};
        automatic = GetLastInputInfo(&lastInput) &&
                    GetTickCount() - lastInput.dwTime >= DWORD(DeskTricks::threshold(stand) * 1000);
    }
    const int trick = deskTricks.decide(t, still, prefs.cat, prefs.routines, stand, safe, input, automatic);
    readyToVisit = quiet && !input && still > 1 && !deskTricks.pending.kind && !trick && !popWanted;
    const bool celebrate = trick == SCTrickStarJump && deskTricks.pending.sparkles;
    if (trick) {
        sparkleOrigin.reset();
        sc_trick(engine, trick, -1);
    }
    edges.prepare(engine, in, o, limits[size_t(index)], limits, prefs.edges,
                  allowed && !region.skipEdge && !pendingCostume.kind && !deskTricks.pending.kind && !trick && !sc_trick_active(engine));
    // Keep the application's exact cursor and feed strokes to the quiet
    // locomotion path. A fast pencil stroke is not a shake or a toy toss.
    const bool drawing = route.drawing && !home_ && goal == 1 && !riding && !cat->imported &&
                         !coming && !menus.isOpen() && !edges.traveling() && !writing->secret() &&
                         !hand->overText() && !hand->busy() &&
                         (!hand->real() || GetForegroundWindow() == frontApp.window);
    int automaticTool = artDefault ? artDefault : SCArtBrush;
    if (drawing && artDefault && hand->real() && prefs.drawing.mode == DrawingMode::Auto)
        automaticTool = artWatch.sample(t, mouse, (in.pressed & SCPrimary) != 0, !interrupt);
    SCOutput f = route.drawing ? sc_art_step(engine, o, in) : sc_step(engine, o, in);
    if (trick && sc_trick_active(engine) == trick)
        deskTricks.started(trick, t);
    stage->chase.followWait(elapsed, wait, f.clip, prefs.motion().speed, free, reduced, interrupt);
    if (gesture && sc_flourish_active(engine) == gesture) {
        note("costume reaction %d", gesture);
        pendingCostume = {};
    }
    edges.finish(engine, f, t, o.size * scale);
    if (was != edges.step())
        note("edge step %d", int(edges.step()));
    sc_portrait(engine, &portrait);
    // Only the explicit New Year request may decorate a jump. The sound
    // cursor reads the engine's current phase without triggering any audio.
    JumpSparks sparks;
    if (celebrate || sparkleOrigin) {
        SCTrickSound clock{};
        sc_sound_trick(engine, &clock);
        if (clock.kind == SCTrickStarJump && allowed && !input && !route.drawing && !coming &&
            clearForVisit() && !writing->secret() && !edges.traveling() && !region.taskbar) {
            if (celebrate)
                sparkleOrigin = SCPoint{f.anchor.x + portrait.head.x, f.anchor.y + portrait.head.y};
            sparks = {*sparkleOrigin, clock.phase};
        } else
            sparkleOrigin.reset();
    }
    if (gameAudio.tracking() && !home_ && !riding && goal == 1 && !writing->secret())
        dance.pose(cat->motion(), gameBeat, portrait, f, elapsed,
                   input || reading || menus.isOpen() || edges.traveling() ||
                   sc_trick_active(engine) || sc_flourish_active(engine) || wait != SCWaitOff);
    noted(f);
    voice.react(f, engine, prefs.sound, prefs.effectsVolume);
    const bool safeDesk = free && !route.drawing && !writing->secret() && !coming && !touch.live &&
                          !blocked.contains(index) && t - lastTyping >= .8 && !isAway &&
                          !edges.traveling() && !stage->chase.active() && wait == SCWaitOff &&
                          !sc_trick_active(engine) && !sc_flourish_active(engine);
    if (safeDesk && !region.taskbar && prefs.living.enabled) {
        if (!company)
            company = std::make_unique<DesktopLiving>(*studio, GetTickCount64() ^ 0x4c697665);
        group.used = company->step(prefs, cat, displays, blocked, scene, {f, portrait},
                                   {at, t, frontApp.window, polled, reduced, battery.saving, hand->real(),
                                    interrupt});
        if (!group.used)
            stage->protect(displays, blocked);
    }
    const bool driven = group.used && company->driving();
    stage->dreams.update(*cat, portrait, f, limits[size_t(index)], scale, t,
                         prefs.tricks && !home_ && !riding && !reduced && !driven);
    const bool overText = !riding && dotted && reading;
    const auto phase = textMouse.sample(mouse, overText, prefs.typing ? std::optional(about.typed) : std::nullopt,
                                        in.held, in.pressed, in.scroll != 0 || in.trailCount > 0);
    const bool plain = riding || hint.shape != Arrow::None;
    pointer.readable(plain ? TextMouse::Phase::Plain : phase, f.clip == SCType && f.marker > .8 && !plain, dpiAt(index));
    const bool animated = decorate(!reading && phase == TextMouse::Phase::Plain && f.clip != SCType, in.pressed != 0);
    stage->showGrip(riding ? ArrowHint{} : hint, mouse, dpiAt(index), prefs.dot);
    // In the pointer the two never miss each other. A new picture is only for what he does, and
    // 125 of them a second are plenty.
    const bool due = !riding || t - wornAt > .0078;
    const int artTool = drawing ? prefs.drawing.tool(automaticTool, f.clip) : SCArtNone;
    bool drawn = group.used ? company->show(*stage, displays)
                            : !due || stage->show(*cat, portrait, f, scale, limits[size_t(index)], riding,
                                                 edges.step() == EdgePlay::Sprinting, edges.repeatY(),
                                                 nullptr, artTool, sparks);
    if (drawn && riding) {
        if (due) {
            Size s;
            POINT corner{};
            size_t row = 0;
            const uint8_t *bits = stage->pixels(s, corner, row);
            if (pointer.wear(bits, row, s, {mouse.x - corner.x, mouse.y - corner.y}, dpiAt(index))) {
                wornAt = t;
                stage->withdraw();
            } else // a program shows a pointer of its own
                drawn = stage->show(*cat, portrait, f, scale, limits[size_t(index)]);
        }
    } else if (pointer.worn())
        pointer.takeOff(dpiAt(index)); // now that his window is there again
    failed = drawn ? 0 : failed + 1;
    if (!drawn)
        return 1. / 60;
    // Raising the lead alone would put it in front of the box lip.
    if (!group.used)
        stage->raise();
    hand->shown(*stage, driven ? company->actors().pose(0) : f, t);
    // Movement, buttons, the wheel and music wake him at once. This is only how long the picture
    // can stay up by itself.
    double delay = f.nextTick;
    if (group.used)
        delay = std::min(delay, company->next());
    // Mouse messages normally wake a resting pet. If Windows withholds
    // them, a short idle check still notices movement and a held button.
    if (hand->real() && !route.inGame && !route.drawing && !home_ && !blocked.contains(index))
        delay = std::min(delay, (polled & SCPrimary) || moved ? 1. / 60 : .10);
    if (gameAudio.tracking())
        delay = std::min(delay, gameBeat.strength > 0 ? 1. / 60 : .10);
    if (drawing && artDefault && prefs.drawing.mode == DrawingMode::Auto)
        delay = std::min(delay, artWatch.pending() ? .06 : .85);
    if (stature != goal)
        delay = 0;
    if (menus.isOpen() || menus.expecting(t) || riding)
        delay = std::min(delay, .05);
    if (animated || loads.pending() || stage->chase.active())
        delay = std::min(delay, 1. / 60);
    if (pendingCostume.kind || deskTricks.pending.kind)
        delay = std::min(delay, 1. / 30);
    if (prefs.routines.idleTricks && !inFocus && !deskTricks.performed && allowed) {
        const auto threshold = DeskTricks::threshold(stand);
        if (still < threshold)
            delay = std::min(delay, threshold + .01 - still);
    }
    moving = edges.traveling() || t - lastMoved < .35 || f.velocity > 8 || stature != goal;
    return delay;
}
} // namespace win
