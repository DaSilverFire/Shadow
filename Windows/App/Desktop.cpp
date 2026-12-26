#include "Desktop.hpp"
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
bool Hand::overText() {
    CURSORINFO c{};
    c.cbSize = sizeof c;
    return GetCursorInfo(&c) && c.hCursor && c.hCursor == LoadCursorW(nullptr, IDC_IBEAM);
}
const wchar_t *Desktop::State::words() const {
    if (!drawing)
        return L"Can’t be drawn on this computer";
    if (watching)
        return reason == Game ? L"Watching you play" : L"Watching from over there";
    switch (reason) {
    case Active: return L"On your desktop";
    case Disabled: return L"Paused";
    case Crosshair: return L"Game crosshair";
    case Game: return L"Away while you play";
    case Screen: return L"Display asleep";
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
    }
    SetEvent(senses->stir);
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
        stage = std::make_unique<Stage>(*studio);
    ears = std::make_unique<Ears>(senses->stir);
    writing = std::make_unique<WritingSpace>(hand->field());
    engine = sc_create(uint64_t(GetTickCount64()) * 2654435761u + GetCurrentProcessId());
    sc_dog_bubbles(engine, 1);
    Beat beat;
    Tally tally;
    int begun = 1;
    while (!quit && studio) {
        if (news & Displays)
            beat.look();
        hear();
        if (coming)
            change();
        const double t = now(), wait = std::min(tick(), coming ? .008 : 1e9);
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
        if (wait <= .022) {
            const int seat = outing == Outing::Watching ? retreat.seat : display;
            if (seat >= 0 && seat < int(displays.size()))
                if (beat.follow(displays[size_t(seat)].limits))
                    tally.tell(); // each has a rhythm of its own
            beat.wait(moving, battery.saving);
        } else {
            MsgWaitForMultipleObjects(1, &senses->stir, FALSE, wait > 60 ? INFINITE : DWORD(std::lround(wait * 1000)), QS_ALLINPUT);
            beat.rested();
        }
        if (studio->lost() || failed > 12) {
            // The graphics driver was updated or fell over. Begin anew with whatever is there now.
            // One that is there but doesn't draw gets one more chance, and then the processor does it.
            note(failed > 12 ? "nothing gets drawn" : "the graphics device is gone");
            const bool hopeless = failed > 12;
            failed = 0;
            stage.reset();
            studio.reset();
            Sleep(400);
            if (!hopeless || begun < 3)
                studio = Studio::open(hopeless && begun > 1);
            begun += hopeless;
            if (studio)
                stage = std::make_unique<Stage>(*studio);
            beat.look();
        }
    }
    if (!quit) { // give up, and the pointer back
        available = false;
        publish();
    }
    pointer.giveBack();
    isDotted = false;
    voice.quiet();
    stage.reset();
    studio.reset();
    ears.reset();
    writing.reset();
    sc_destroy(std::exchange(engine, nullptr));
}
/// Whatever the rest of the app had to say since the last time.
void Desktop::hear() {
    const uint32_t what = news.exchange(0);
    if (what & (Displays | Settings | Pointers)) {
        BOOL moves = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
        reduced = !moves;
    }
    if (what & Displays) {
        spare.reset(engine);
        edges.stop(engine);
        writing->clear();
        displays = Display::all();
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
        change();
        if (cat)
            voice.match(cat, prefs.motion().speed);
        sc_nap_after(engine, prefs.motion().sleep);
        if (!prefs.sound)
            voice.quiet();
        if (!prefs.cursorOnly && pointer.taken()) {
            pointer.giveBack();
            dotted = false;
        }
        pointer.style(prefs.dot, dpiAt(display));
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
        if (requestedCostume.kind)
            pendingCostume = std::exchange(requestedCostume, {});
        if (reduced || reason != Active)
            pendingCostume = {};
    }
    if (const uint32_t v = ears->volumeChanges; v != volume) {
        volume = v;
        pending = SCMeow;
    }
    const uint32_t f = senses->front;
    if (f != front || (what & Displays)) {
        writing->clear();
        textMouse = {};
        pointer.readable(TextMouse::Phase::Plain, false, dpiAt(display));
    }
    consider(what || f != front);
    front = f;
}
/// Another one takes over, in the very same place, or the same one in other clothes. That takes a
/// moment, and until then everything goes on as it was.
void Desktop::change() {
    const auto *file = prefs.file();
    if (!file)
        return;
    CatRef next = cat && cat->name == file->name ? cat : cat ? file->fetch() : file->open();
    coming = !next && file->opens();
    if (!next)
        return;
    next = dressed(next, prefs.profile().finish);
    if (next == cat)
        return;
    edges.stop(engine);
    spare.reset(engine);
    const bool other = cat && cat->body != next->body;
    // The engine first, as it looks at the old one until it is told not to.
    sc_use_model(engine, next->model);
    cat = next;
    voice.match(cat, prefs.motion().speed);
    if (other)
        pending = SCPerk;
}
UINT Desktop::dpiAt(int i) const { return i >= 0 && i < int(displays.size()) ? UINT(std::lround(displays[size_t(i)].scale * 96)) : 96; }

/// Whose turn is it with the pointer?
void Desktop::consider(bool sure) {
    const double t = now();
    if (!sure && t - considered < .5)
        return;
    considered = t;
    const Program p = hand->front();
    manners.enter(p.exe);
    Reason next = Active;
    if (!prefs.enabled)
        next = Disabled;
    else if (isAway || displays.empty())
        next = Screen;
    else if (p.process != GetCurrentProcessId()) {
        if (prefs.excluded.count(p.exe))
            next = Excluded;
        else if (prefs.sight.enabled && (prefs.sight.games.count(p.exe) || hand->plays(p)))
            next = Crosshair;
        else if (prefs.games)
            next = hand->plays(p) ? Game : manners.makingWay ? OwnCursor : Active;
    }
    enter(next, p);
}
void Desktop::enter(Reason next, const Program &p) {
    const bool other = next != reason;
    reason = next;
    if (next != Active)
        pendingCostume = {};
    if (other) {
        edges.stop(engine);
        spare.reset(engine);
        stage->dreams.stop();
        textMouse = {};
        writing->clear();
        static const char *const names[] = {"on the desktop", "paused", "away from a game", "away from the display", "away from a program", "away from a cursor", "game crosshair"};
        note("%s, with %s in front", names[next], narrow(p.exe).c_str());
    }
    const bool making = next == Game || next == Excluded || next == OwnCursor;
    if (next != Crosshair)
        stage->unmark();
    if (next == Active) {
        senses->listen({hand->real(), hand->real() && prefs.typing, hand->real() && prefs.gestures});
        ears->listen(prefs.music);
        if (outing != Outing::None)
            comeBack();
        else if (other)
            sc_reset(engine);
        const int m = dotted ? prefs.mode() : 0;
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
    s.reduced = reduced;
    s.watching = outing == Outing::Watching;
    s.cursorAvailable = available;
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
    int show = displayOf(p.window, displays);
    if (show < 0)
        show = watching ? gameDisplay : Display::at(displays, cursor);
    if (!watching || show != gameDisplay)
        departure = there ? portrait.anchor : cursor;
    game = p.window;
    gameDisplay = show;
    foundGameAt = t;
    const double size = prefs.size * (show >= 0 ? displays[size_t(show)].scale : 1);
    const auto next = Retreat::plan(departure, size, show, displays);
    if (next.seat < 0) {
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
    if (!there) {
        sc_reset(engine);
        const auto &destination = displays[size_t(next.seat)];
        sc_enter(engine, Retreat::outside(next.at, destination.limits, prefs.size * destination.scale));
    }
    outing = Outing::Watching;
    ears->listen(prefs.music);
    setOut(next, t);
}
void Desktop::setOut(const Retreat &next, double t) {
    spare.reset(engine);
    if (next.seat >= 0 && prefs.edges.enabled && !reduced)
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
    senses->listen({reason == OwnCursor && hand->real(), false, false});
    publish();
}
/// The pointer is his again. He runs up to it from wherever he is.
void Desktop::comeBack() {
    const auto was = std::exchange(outing, Outing::None);
    spare.reset(engine);
    if (prefs.edges.enabled && !reduced)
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
    if (!prefs.games || !hand->real())
        return false;
    bool edge = true;
    if (const int i = Display::at(displays, {double(p.x), double(p.y)}); i >= 0) {
        const auto &d = displays[size_t(i)].limits;
        edge = p.x < d.left + 2 || p.x > d.left + d.width - 3 || p.y < d.top + 2 || p.y > d.top + d.height - 3;
    }
    if (!moved && !fresh)
        return false;
    const Program front_ = hand->front();
    if (front_.process == GetCurrentProcessId())
        return false;
    return manners.look(shapeOf(front_), moved, int(fresh), edge, hand->held() != 0, elapsed);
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
        const bool allowed = prefs.edges.enabled && prefs.edges.zoom.spare && prefs.edges.zoom.frequency != ZoomSettings::Off &&
                             !reduced && !near_ && pending < 0;
        if (!spare.prepare(engine, t, t - setOutAt, elapsed, displays[size_t(seat)].limits, portrait.anchor, retreat.at,
                           prefs.size * scale, prefs.motion().speed, allowed)) {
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
    const SCOutput f = sc_step(engine, o, in);
    sc_portrait(engine, &portrait);
    noted(f);
    voice.react(f, engine, prefs.sound);
    stage->show(*cat, portrait, f, scale, displays[size_t(seat)].limits, false, spare.busy(), spare.repeatY());
    stage->raise();
    hand->shown(*stage, f, t);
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
    return spare.busy() ? 0 : f.nextTick;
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
SCWorld Desktop::world() const { return {prefs.tricks, prefs.music && ears->playing, prefs.power && battery.tired, senses->keys}; }
/// A password is nothing to tap along to.
void Desktop::tell(SCWorld w) {
    if (!writing->secret())
        typed += w.typed - typedSoFar;
    typedSoFar = w.typed;
    w.typed = prefs.typing ? typed : 0u;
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
double Desktop::tick() {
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
        stage->hide();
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
    if (suppressed && !home_) {
        sc_reset(engine);
        suppressed = false;
        stature = nearlyGone;
    }
    if (prefs.cursorOnly && !pointer.taken() && t >= retryAt) {
        dotted = pointer.take(dpiAt(index));
        note(dotted ? "the pointer is the dot" : "the pointer stays the arrow");
        if (!dotted)
            retryAt = t + 5;
        if (available != dotted) {
            available = dotted;
            publish();
        }
    }
    dotted = prefs.cursorOnly && pointer.taken();
    if (const int m = dotted ? prefs.mode() : 0; m != mode) {
        mode = m;
        sc_retarget(engine, mode, prefs.size);
    }
    if (home_) {
        edges.stop(engine);
        writing->clear();
    }
    if (home_ && (suppressed || stature <= nearlyGone)) {
        if (!suppressed) {
            suppressed = true;
            stage->hide();
            pointer.takeOff(dpiAt(index));
        }
        const auto events = senses->take();
        if (dotted) {
            const bool over = hand->overText();
            pointer.readable(textMouse.sample(mouse, over, over && prefs.typing ? std::optional(senses->keys.load()) : std::nullopt,
                                              hand->held(), events.pressed, events.scroll != 0 || !events.trail.empty()), false, dpiAt(index));
        }
        reports = senses->reports;
        last = mouse;
        return .1;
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
    if (home_ || !dotted) // on his own page, or while the pointer is the arrow and stays it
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
    auto heard = senses->take();
    SCGesture touch = prefs.gestures ? senses->gesture() : SCGesture{};
    SCWorld about = world();
    hand->add(heard, touch, about, t);
    tell(about);
    sc_gesture(engine, touch);
    SCInput in{};
    in.now = t;
    in.pointer = at;
    in.screen = limits.size() > 1 ? sc_cursor_bounds(at, limits[size_t(index)], limits.data(), int32_t(limits.size())) : limits[size_t(index)];
    in.scale = scale;
    in.held = hand->held();
    in.pressed = heard.pressed;
    in.scroll = heard.scroll / scale;
    in.trail = heard.trail.data();
    in.trailCount = int32_t(heard.trail.size());
    // Somebody writes, and he is in the way. So he walks out of it, for as long as the mouse rests.
    if (prefs.typing && goal == 1 && !menus.isOpen() && WritingSpace::isFree(touch, t)) {
        if (const auto seat = writing->step(in, about.typed, portrait.anchor, o.size, displays[size_t(index)].open, [&] { return hand->overText(); }))
            sc_make_room(engine, *seat);
    } else
        writing->clear();
    const bool reading = hand->overText() || writing->movedAside();
    const bool allowed = !home_ && !riding && goal == 1 && !menus.isOpen() && !reading && !reduced && !touch.live;
    const auto was = edges.step();
    const int gesture = pendingCostume.ready(prefs.cat, cat->finish.meme, in, allowed && !edges.traveling(), t - lastMoved);
    if (gesture)
        sc_flourish(engine, gesture, -1);
    edges.prepare(engine, in, o, limits[size_t(index)], limits, prefs.edges, allowed && !pendingCostume.kind);
    SCOutput f = sc_step(engine, o, in);
    if (gesture && sc_flourish_active(engine) == gesture) {
        note("costume reaction %d", gesture);
        pendingCostume = {};
    }
    edges.finish(engine, f, t, o.size * scale);
    if (was != edges.step())
        note("edge step %d", int(edges.step()));
    sc_portrait(engine, &portrait);
    noted(f);
    voice.react(f, engine, prefs.sound);
    stage->dreams.update(*cat, portrait, f, limits[size_t(index)], scale, t, prefs.tricks && !home_ && !riding && !reduced);
    const bool overText = !riding && dotted && reading;
    const auto phase = textMouse.sample(mouse, overText, prefs.typing ? std::optional(about.typed) : std::nullopt,
                                        in.held, in.pressed, in.scroll != 0 || in.trailCount > 0);
    pointer.readable(riding ? TextMouse::Phase::Plain : phase, f.clip == SCType && f.marker > .8 && !riding, dpiAt(index));
    // In the pointer the two never miss each other. A new picture is only for what he does, and
    // 125 of them a second are plenty.
    const bool due = !riding || t - wornAt > .0078;
    bool drawn = !due || stage->show(*cat, portrait, f, scale, limits[size_t(index)], riding, edges.step() == EdgePlay::Sprinting, edges.repeatY());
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
        return .1;
    stage->raise();
    hand->shown(*stage, f, t);
    // Movement, buttons, the wheel and music wake him at once. This is only how long the picture
    // can stay up by itself.
    double delay = f.nextTick;
    if (stature != goal)
        delay = 0;
    if (menus.isOpen() || menus.expecting(t) || riding)
        delay = std::min(delay, .05);
    if (pendingCostume.kind)
        delay = std::min(delay, 1. / 30);
    moving = edges.traveling() || t - lastMoved < .35 || f.velocity > 8 || stature != goal;
    return delay;
}
} // namespace win
