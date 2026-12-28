// Tries the real Shadow.exe on a real desktop, with a hand of its own, while nobody is there:
//   Trial.exe <Shadow.exe> <folder for the results> [rest:60] [within:420] [most:300] [no-pictures] [glass:<exe>] [alone] [chapter ...]
// It begins when nobody has touched the mouse or the keyboard for `rest` seconds, and gives up if
// that doesn't happen `within` so many. As soon as somebody does, it stops. Then everything is as
// it was before: the pointer, the window in front and Shadow's settings. With `alone` it doesn't
// look out for anybody, for Wine.
// All of it happens on a plain cloth that lies over the other windows. A picture is only taken
// where nothing but the cloth, Shadow and the trial's own windows can be seen. `glass` names a
// program whose empty window over everything doesn't matter.
#include "Trial.hpp"
using namespace trial;

static Look before;     // Windows' arrow, as its owner has chosen it
static bool started = false;
static RECT around(POINT p, int w, int h) { return {p.x - w / 2, p.y - h / 2, p.x - w / 2 + w, p.y - h / 2 + h}; }
static POINT on(const Screen &s, double x, double y) { return {LONG(mix(s.r.left, s.r.right, x)), LONG(mix(s.r.top, s.r.bottom, y))}; }
/// Him, on the desktop, close to a point.
static bool isNear(POINT p, double within) {
    const RECT r = box(cat());
    return isSeen(cat()) && std::hypot((r.left + r.right) / 2. - p.x, (r.top + r.bottom) / 2. - p.y) < within;
}
/// First in the order of windows, among these two.
static bool isAbove(HWND a, HWND b) {
    for (HWND w = GetTopWindow(nullptr); w; w = GetWindow(w, GW_HWNDNEXT))
        if (w == a || w == b)
            return w == a;
    return false;
}
static int hit(HWND w, POINT p) { return int(SendMessageW(w, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y))); }
static std::string where(const RECT &r) {
    char s[80];
    std::snprintf(s, sizeof s, "%ld,%ld, %ldx%ld", r.left, r.top, r.right - r.left, r.bottom - r.top);
    return s;
}
static void dressed() {
    DWORD flags = 0;
    const Look now_ = pointer(&flags), a = arrow();
    expect(a.isDot() && now_.isDot() && flags == CURSOR_SHOWING, "the pointer is the dot: %s", words(now_).c_str());
}
static void undressed(const char *when) {
    const double t = now();
    const bool back = until(2, [] { return arrow().print == before.print; });
    expect(back, "%s the arrow is back after %.0f ms: %s", when, 1000 * (now() - t), words(arrow()).c_str());
}
/// Our cloth is in front, and everything that is clicked is ours.
static void onStage(POINT p) {
    lay();
    glide(p.x, p.y, .3);
    POINT q{};
    GetCursorPos(&q);
    if (std::abs(q.x - p.x) > 1 || std::abs(q.y - p.y) > 1)
        say("the pointer went to %ld,%ld instead of %ld,%ld", q.x, q.y, p.x, p.y);
    std::string who;
    if (!isOurs(around(p, 8, 8), &who)) {
        say("%s is over the cloth", who.c_str());
        throw Stopped{"something else is in the way"};
    }
    click();
    rest(.25);
}

// ---- Chapters --------------------------------------------------------------------------------------------
static void begin() {
    if (started)
        return;
    const Screen &s = screens[0];
    onStage(on(s, .25, .5));
    say("in front is %s", nameOf(GetForegroundWindow()).c_str());
    there([] {
        for (const auto &x : screens)
            SetWindowPos(x.cloth, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    });
    const double t = now();
    if (!run(L"--log"))
        throw Stopped{"Shadow can't be started"};
    started = true;
    const bool up = until(12, [] { return isSeen(window()); });
    expect(up, "the window is there after %.0f ms, at %s", 1000 * (now() - t), where(box(window())).c_str());
    expect(until(2, [] { return GetForegroundWindow() == window(); }), "and in front");
    until(4, [] { return arrow().isDot(); });
    say("the dot is there after %.0f ms", 1000 * (now() - t));
    rest(1.5);
    dressed();
    say("%zu processes", shadows().size());
    notes();
}
static void windowed() {
    begin();
    HWND w = window();
    if (!isSeen(w)) {
        run(L"--log");
        until(5, [&] { return isSeen(w = window()); });
    }
    lay(w);
    const RECT first = box(w);
    look(L"window-1", {first.left - 30, first.top - 30, first.right + 30, first.bottom + 30});
    // Where its three buttons are
    std::map<int, POINT> at;
    for (int x = first.right - 6, from = 0, last = 0; x > first.right - 260; x--) {
        const int h = hit(w, {x, first.top + 14});
        if (h != last)
            from = x, last = h;
        at[h] = {(x + from) / 2, first.top + 14};
    }
    expect(at.count(HTCLOSE) && at.count(HTMAXBUTTON) && at.count(HTMINBUTTON), "the three buttons are where the pages say");
    if (!at.count(HTCLOSE) || !at.count(HTMAXBUTTON) || !at.count(HTMINBUTTON))
        return;
    const auto to = [&](int which, double s = .3) { glide(at[which].x, at[which].y, s); };
    for (const int which : {HTMINBUTTON, HTCLOSE}) {
        to(which);
        rest(.3);
        look(which == HTCLOSE ? L"button-close" : L"button-minimize", {first.right - 240, first.top - 20, first.right + 20, first.top + 90});
    }
    // Resting on the one in the middle brings up Windows 11's choice of places.
    to(HTMAXBUTTON);
    vector<HWND> old;
    for (HWND x = GetTopWindow(nullptr); x; x = GetWindow(x, GW_HWNDNEXT))
        if (isSeen(x))
            old.push_back(x);
    vector<HWND> choice;
    const double rested = now();
    until(2.2, [&] {
        for (HWND x = FindWindowExW(nullptr, nullptr, nullptr, nullptr); x; x = FindWindowExW(nullptr, x, nullptr, nullptr))
            if (isSeen(x) && std::find(old.begin(), old.end(), x) == old.end() && std::find(choice.begin(), choice.end(), x) == choice.end() && box(x).bottom - box(x).top > 30) {
                choice.push_back(x);
                say("resting on the middle button: %s comes up at %s after %.0f ms", nameOf(x).c_str(), where(box(x)).c_str(), 1000 * (now() - rested));
            }
        return false;
    });
    expect(!choice.empty(), "Windows offers places for the window there");
    look(L"button-larger", {first.right - 240, first.top - 20, first.right + 20, first.top + 90});
    // Moved by its top, as any window
    POINT hold{0, first.top + 20};
    for (int x = (first.left + first.right) / 2; x < first.right - 170 && !hold.x; x += 6)
        if (hit(w, {x, hold.y}) == HTCAPTION)
            hold.x = x;
    glide(hold.x ? hold.x : first.left + 300, first.top + 300, .3);
    rest(.6);
    if (expect(hold.x != 0, "the top can be taken hold of, at %ld", hold.x - first.left)) {
        haul(hold, {hold.x - 220, hold.y + 130}, .8);
        const RECT now_ = box(w);
        expect(std::abs(now_.left - first.left + 220) < 3 && std::abs(now_.top - first.top - 130) < 3 && now_.right - now_.left == first.right - first.left,
               "it was moved along: now at %s", where(now_).c_str());
        haul({now_.right - 3, now_.top + 300}, {now_.right + 157, now_.top + 300}, .6);
        const RECT wider = box(w);
        expect(std::abs(wider.right - now_.right - 160) < 4, "and made wider: %s", where(wider).c_str());
        look(L"window-wider", {wider.left - 10, wider.top - 10, wider.right + 10, wider.bottom + 10});
        haul({wider.right - 3, wider.top + 300}, {wider.right - 163, wider.top + 300}, .5);
        // Twice on the top
        const RECT r = box(w);
        glide(hold.x - 220, hold.y + 130, .3);
        click(), rest(.06), click();
        expect(until(1.5, [&] { return IsZoomed(w) != 0; }), "two clicks on its top make it as large as the display");
        rest(.8);
        say("as large as the display: %s, inside %s", where(box(w)).c_str(), [&] {
            RECT c{};
            GetClientRect(w, &c);
            return where(c);
        }().c_str());
        const RECT all = screens[0].r;
        look(L"window-large", {all.left + 4, all.top + 4, all.right - 4, all.bottom - 4}, 3);
        look(L"window-large-corner", {all.right - 604, all.top + 4, all.right - 4, all.top + 204});
        glide(all.right - 69, all.top + 14, .4);
        rest(.2);
        expect(hit(w, {all.right - 69, all.top + 14}) == HTMAXBUTTON, "the middle button is in the corner then");
        click();
        expect(until(1.5, [&] { return !IsZoomed(w); }), "and it puts the window back");
        rest(.5);
        expect(EqualRect(&r, [&] { static RECT b; b = box(w); return &b; }()), "to where it was: %s", where(box(w)).c_str());
        // Windows' own keys for the halves of the display
        tap(VK_LEFT, VK_LWIN);
        rest(.9);
        say("in the left half: %s", where(box(w)).c_str());
        const HWND chooser = GetForegroundWindow();
        if (chooser != w) {
            say("Windows offers others for the right half (%s)", nameOf(chooser).c_str());
            tap(VK_ESCAPE);
            rest(.4);
        }
        WINDOWPLACEMENT back{};
        back.length = sizeof back;
        back.showCmd = SW_SHOWNORMAL, back.rcNormalPosition = r;
        SetWindowPlacement(w, &back);
        SetWindowPos(w, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        rest(.4);
    }
    // Made small, and called again by starting it a second time
    lay(w);
    RECT here = box(w);
    const POINT least{here.right - (first.right - at[HTMINBUTTON].x), here.top + 14};
    glide(least.x, least.y, .3);
    rest(.15);
    click();
    expect(until(1.5, [&] { return IsIconic(w) != 0; }), "the first button makes it small");
    rest(.4);
    run(L"");
    expect(until(3, [&] { return isSeen(w); }), "and starting it again brings it back");
    rest(.6);
    say("in front is %s", nameOf(GetForegroundWindow()).c_str());
    // The other pages
    lay(w);
    here = box(w);
    glide((here.left + here.right) / 2, here.bottom - 120, .3);
    if (GetForegroundWindow() == w)
        for (int i = 2; i <= 3; i++) {
            tap(WORD('0' + i), VK_CONTROL);
            rest(1.3);
            look(L"window-" + std::to_wstring(i), here);
        }
    if (GetForegroundWindow() == w)
        tap('1', VK_CONTROL);
    rest(.5);
    {
        Load load(shadows());
        rest(3);
        load.tell("with the window open");
    }
    // Away by the last button
    glide(here.right - (first.right - at[HTCLOSE].x), here.top + 14, .3);
    rest(.15);
    click();
    expect(until(1.5, [] { return !isSeen(window()); }), "the last button closes it");
    rest(.3);
    expect(!shadows().empty(), "and he stays");
    notes();
}
static void byTheClock() {
    begin();
    if (isSeen(window())) {
        PostMessageW(window(), WM_CLOSE, 0, 0);
        until(2, [] { return !isSeen(window()); });
    }
    const Screen &s = screens[0];
    onStage(on(s, .25, .5));
    // What the taskbar is like
    APPBARDATA bar{};
    bar.cbSize = sizeof bar;
    const UINT state = UINT(SHAppBarMessage(ABM_GETSTATE, &bar));
    SHAppBarMessage(ABM_GETTASKBARPOS, &bar);
    const HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    say("taskbar: state %u, says %s, is at %s", state, where(bar.rc).c_str(), where(box(tray)).c_str());
    NOTIFYICONIDENTIFIER one{};
    one.cbSize = sizeof one, one.hWnd = app(), one.uID = 1;
    RECT head{};
    HRESULT known = Shell_NotifyIconGetRect(&one, &head);
    say("his head by the clock: %08lx, %s", known, where(head).c_str());
    // Down to the edge, where a taskbar comes out if it hides
    glide(s.r.left + (s.r.right - s.r.left) * .8, s.r.bottom - 1, .5);
    rest(1.2);
    say("with the pointer at the lower edge: taskbar at %s, he is %s it", where(box(tray)).c_str(), isAbove(cat(), tray) ? "above" : "UNDER");
    expect(isAbove(cat(), tray), "he is above the taskbar");
    dressed();
    known = Shell_NotifyIconGetRect(&one, &head);
    say("his head by the clock now: %08lx, %s", known, where(head).c_str());
    RECT both{}, mine{};
    const auto press = [](const RECT &r) {
        glide((r.left + r.right) / 2., (r.top + r.bottom) / 2., .4);
        rest(.25);
        click();
    };
    if (findHead(tray, mine)) {
        say("his head is on the taskbar, at %s", where(mine).c_str());
        press(mine);
    } else { // among the hidden ones, behind the little arrow. That is the place Windows gives for him
        press(head);
        HWND more = nullptr;
        until(2, [&] { return isSeen(more = FindWindowW(L"TopLevelWindowForOverflowXamlIsland", nullptr)); });
        rest(.5);
        if (until(2, [&] { return findHead(more, mine); })) {
            say("his head is behind the little arrow, at %s in %s", where(mine).c_str(), where(box(more)).c_str());
            press(mine);
        } else {
            say("his head can't be found (%s)", more ? where(box(more)).c_str() : "nothing opened");
            PostMessageW(app(), WM_APP + 1, 1, WM_LBUTTONUP);
        }
    }
    if (!expect(until(3, [] { return isSeen(panel()); }), "a click on his head opens the panel"))
        return;
    rest(.8);
    const RECT p = box(panel()), d = s.r, t = box(tray);
    say("the panel is at %s, the taskbar at %s, in front is %s", where(p).c_str(), where(t).c_str(), nameOf(GetForegroundWindow()).c_str());
    expect(p.left >= d.left && p.top >= d.top && p.right <= d.right && p.bottom <= d.bottom, "all of the panel is on the display");
    expect(!IntersectRect(&both, &p, &t), "and none of it is on the taskbar");
    glide((p.left + p.right) / 2., p.top + 200, .3);
    for (int i = 1; i <= 3 && GetForegroundWindow() == panel(); i++) {
        tap(WORD('0' + i), VK_CONTROL);
        rest(1.);
        look(L"panel-" + std::to_wstring(i), box(panel()));
    }
    if (GetForegroundWindow() == panel())
        tap('1', VK_CONTROL);
    rest(.3);
    if (GetForegroundWindow() == panel())
        tap(VK_ESCAPE);
    expect(until(1, [] { return !isSeen(panel()); }), "Esc closes it");
    rest(.5);
    PostMessageW(app(), WM_APP + 1, 1, WM_LBUTTONUP);
    until(2, [] { return isSeen(panel()); });
    rest(.4);
    onStage(on(s, .25, .4));
    expect(until(1, [] { return !isSeen(panel()); }), "and so does a click somewhere else");
    notes();
}
static void running() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    for (size_t n = 0; n < screens.size(); n++) {
        const Screen &s = screens[n];
        const double w = std::min(1100., (s.r.right - s.r.left) * .36), h = std::min(500., (s.r.bottom - s.r.top) * .3);
        const POINT m = on(s, .5, .5);
        const auto path = [&](double u) { return SCPoint{m.x + w * std::sin(2 * pi * 1.5 * u), m.y + h * std::sin(2 * pi * 3 * u)}; };
        glide(m.x, m.y, .8);
        rest(.8);
        expect(isNear(m, 160), "display %zu, %ld by %ld with %d Hz: he is there", n + 1, s.r.right - s.r.left, s.r.bottom - s.r.top, s.hertz);
        dressed();
        lay();
        rest(.2);
        {
            Pace pace("running on display " + std::to_string(n + 1), m);
            along(4, path);
            pace.stop();
            if (pace.perSecond > 0)
                expect(pace.perSecond > .85 * s.hertz && pace.perSecond < 1.5 * s.hertz, "a new picture for almost every refresh, and not many more");
        }
        Film film(L"running-" + std::to_wstring(n + 1), .07);
        along(2.1, path);
        rest(.7);
    }
    notes();
}
static void playing() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    const POINT light = on(s, .22, .5), dark = on(s, .72, .5);
    onStage(light);
    rest(.8);
    {
        Film film(L"click", .06);
        rest(.2), click(), rest(.5), click(), rest(.08), click(), rest(.5), click(SCSecondary), rest(.8);
    }
    onStage(dark);
    rest(.8);
    {
        Film film(L"shake", .12);
        along(1.1, [&](double u) { return SCPoint{dark.x + 130 * std::sin(2 * pi * 5 * u), double(dark.y)}; });
        rest(3.4);
    }
    onStage(light);
    rest(.6);
    {
        // The ring stays where it is, and he is somewhere else in no time.
        const RECT place{light.x - 150, light.y - 120, light.x + 150, light.y + 110};
        click();
        rest(.12);
        look(L"ring-1", place);
        point(light.x + 900, light.y - 500);
        rest(.05);
        look(L"ring-2", place);
        rest(.1);
        look(L"ring-3", place);
        const RECT h = box(cat());
        expect(h.right - h.left < 500 && h.bottom - h.top < 500, "flicked away from a click, his picture is %ldx%ld", h.right - h.left, h.bottom - h.top);
        rest(.8);
    }
    onStage(light);
    rest(.6);
    {
        Film film(L"wheel", .08);
        for (int i = 0; i < 24; i++)
            wheel(i < 12 ? -1 : 1), rest(.045);
        rest(.8);
    }
    if (GetForegroundWindow() == screens[0].cloth) {
        Film film(L"typing", .12);
        for (int i = 0; i < 26; i++) {
            if (GetForegroundWindow() != screens[0].cloth)
                break;
            tap(WORD('A' + i)), rest(.05);
        }
        rest(.9);
    }
    // How soon he is on top of something that comes up over him
    onStage(light);
    rest(.5);
    HWND tip = nullptr;
    const RECT r = box(cat());
    there([&] {
        tip = make(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, WS_POPUP, {r.left + 20, r.top + 20, r.right - 20, r.bottom - 20}, L"");
        SetWindowPos(tip, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    });
    const double t = now();
    const bool up = until(1.5, [&] { return isAbove(cat(), tip); });
    expect(up, "something comes up over him, and he is on top again after %.0f ms", 1000 * (now() - t));
    strike(tip);
    notes();
}

/// Takes something and brings it nowhere.
class Basket final : public IDropTarget {
    Ref<IDropTargetHelper> helper;
    HWND window;

  public:
    explicit Basket(HWND w) : window(w) { CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IDropTargetHelper), helper.any()); }
    virtual ~Basket() = default;
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        const bool ok = id == IID_IUnknown || id == IID_IDropTarget;
        *out = ok ? this : nullptr;
        return ok ? S_OK : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *d, DWORD, POINTL p, DWORD *effect) override {
        *effect = DROPEFFECT_COPY;
        POINT q{p.x, p.y};
        return helper ? helper->DragEnter(window, d, &q, *effect) : S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL p, DWORD *effect) override {
        *effect = DROPEFFECT_COPY;
        POINT q{p.x, p.y};
        return helper ? helper->DragOver(&q, *effect) : S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override { return helper ? helper->DragLeave() : S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject *d, DWORD, POINTL p, DWORD *effect) override {
        *effect = DROPEFFECT_NONE;
        POINT q{p.x, p.y};
        return helper ? helper->Drop(d, &q, *effect) : S_OK;
    }
};
static void dragging() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    const POINT m = on(s, .2, .4);
    onStage({m.x, m.y + 500});
    // A window by its title
    HWND w = nullptr;
    there([&] {
        w = make(WS_EX_TOPMOST, WS_OVERLAPPEDWINDOW | WS_VISIBLE, {m.x, m.y, m.x + 420, m.y + 260}, L"A window of the trial", [](UINT msg, WPARAM a, LPARAM, LRESULT &r) {
            if (msg != WM_ERASEBKGND)
                return false;
            RECT all{0, 0, 4000, 4000};
            FillRect(HDC(a), &all, GetSysColorBrush(COLOR_WINDOW));
            r = 1;
            return true;
        });
    });
    rest(.4);
    const RECT r = box(w);
    {
        Film film(L"drag-window", .06);
        haul({r.left + 180, r.top + 15}, {r.left + 700, r.top + 115}, 1.4);
        rest(.5);
    }
    const RECT moved = box(w);
    expect(std::abs(moved.left - r.left - 520) < 4 && std::abs(moved.top - r.top - 100) < 4, "a window was dragged by its title: %s", where(moved).c_str());
    strike(w);
    notes();
    // Text, marked with the mouse
    HWND page = nullptr, text = nullptr;
    HFONT font = nullptr;
    there([&] {
        page = make(WS_EX_TOPMOST, WS_OVERLAPPEDWINDOW | WS_VISIBLE, {m.x, m.y, m.x + 760, m.y + 300}, L"Some text of the trial");
        text = CreateWindowExW(0, L"EDIT", L"The cat sat on the pointer and would not let go of it.\r\nThe pointer went for a walk, and the cat came along.\r\nThen both of them had a rest.",
                               WS_CHILD | WS_VISIBLE | ES_MULTILINE, 20, 20, 700, 200, page, nullptr, GetModuleHandleW(nullptr), nullptr);
        font = CreateFontW(-26, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendMessageW(text, WM_SETFONT, WPARAM(font), TRUE);
    });
    rest(.4);
    const RECT q = box(text);
    glide(q.left + 30, q.top + 18, .4);
    rest(.3);
    say("over text the pointer is %s", words(pointer()).c_str());
    {
        Film film(L"drag-text", .12);
        haul({q.left + 30, q.top + 18}, {q.left + 500, q.top + 52}, 1.5);
        rest(.4);
    }
    DWORD from = 0, to = 0;
    SendMessageW(text, EM_GETSEL, WPARAM(&from), LPARAM(&to));
    expect(to > from + 20, "text was marked: %lu letters", to - from);
    strike(page);
    DeleteObject(font);
    notes();
    // A file, the way the Explorer does it, into a window that takes it
    const wstring file = folder + L"A file of the trial.txt";
    if (FILE *f = _wfopen(file.c_str(), L"w"))
        std::fputs("Only here to be dragged around.\n", f), std::fclose(f);
    HWND source = nullptr, target = nullptr;
    std::unique_ptr<Basket> basket;
    std::atomic<int> state{0};
    there([&] {
        source = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER | WS_VISIBLE, {m.x, m.y, m.x + 260, m.y + 200}, L"Trial", [&](UINT msg, WPARAM a, LPARAM, LRESULT &answer) {
            if (msg == WM_ERASEBKGND) {
                RECT all{0, 0, 4000, 4000};
                FillRect(HDC(a), &all, GetSysColorBrush(COLOR_WINDOW));
                TextOutW(HDC(a), 20, 90, L"a file to be dragged", 20);
                answer = 1;
                return true;
            }
            if (msg != WM_LBUTTONDOWN)
                return false;
            Ref<IShellItem> item;
            Ref<IDataObject> data;
            DWORD effect = 0;
            state = 1;
            if (SUCCEEDED(SHCreateItemFromParsingName(file.c_str(), nullptr, __uuidof(IShellItem), item.any())) &&
                SUCCEEDED(item->BindToHandler(nullptr, BHID_DataObject, __uuidof(IDataObject), data.any())))
                state = SHDoDragDrop(source, data.get(), nullptr, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect) == DRAGDROP_S_DROP ? 2 : 3;
            else
                state = 4;
            return true;
        });
        target = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER | WS_VISIBLE, {m.x + 620, m.y, m.x + 960, m.y + 260}, L"Trial", [](UINT msg, WPARAM a, LPARAM, LRESULT &answer) {
            if (msg != WM_ERASEBKGND)
                return false;
            RECT all{0, 0, 4000, 4000};
            FillRect(HDC(a), &all, GetSysColorBrush(COLOR_BTNFACE));
            TextOutW(HDC(a), 20, 200, L"a place to drop it", 18);
            answer = 1;
            return true;
        });
        basket = std::make_unique<Basket>(target);
        RegisterDragDrop(target, basket.get());
    });
    rest(.4);
    glide(m.x + 100, m.y + 60, .4);
    rest(.3);
    {
        Film film(L"drag-file", .14);
        button(SCPrimary, true);
        rest(.2);
        glide(m.x + 420, m.y + 300, .9);
        rest(.3);
        say("a file over nothing: the pointer is %s", words(pointer()).c_str());
        glide(m.x + 760, m.y + 100, .8);
        rest(.4);
        say("a file over a place that takes it: the pointer is %s", words(pointer()).c_str());
        look(L"drag-file-large", around({m.x + 760, m.y + 80}, 300, 260));
        for (HWND x = GetTopWindow(nullptr); x; x = GetWindow(x, GW_HWNDNEXT)) {
            wchar_t kind[40] = {};
            GetClassNameW(x, kind, 40);
            if (!std::wcscmp(kind, L"SysDragImage") && IsWindowVisible(x))
                expect(isAbove(cat(), x), "he is above the picture of the file, which is at %s", where(box(x)).c_str());
        }
        button(SCPrimary, false);
        until(2, [&] { return state > 1; });
        rest(.6);
    }
    expect(state == 2, "the file was dropped (%d)", state.load());
    there([&] { RevokeDragDrop(target); });
    strike(source), strike(target);
    DeleteFileW(file.c_str());
    dressed();
    notes();
}
static void menus() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    const POINT m = on(s, .2, .4);
    onStage({m.x, m.y + 500});
    rest(1); // or he takes the window for a menu, as it would come up right after a click
    HWND w = nullptr;
    there([&] {
        w = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER | WS_VISIBLE, {m.x, m.y, m.x + 500, m.y + 340}, L"Trial", [&w](UINT msg, WPARAM a, LPARAM b, LRESULT &r) {
            if (msg == WM_ERASEBKGND) {
                RECT all{0, 0, 4000, 4000};
                FillRect(HDC(a), &all, GetSysColorBrush(COLOR_WINDOW));
                r = 1;
                return true;
            }
            if (msg != WM_RBUTTONUP)
                return false;
            const HMENU menu = CreatePopupMenu(), more = CreatePopupMenu();
            for (const wchar_t *t : {L"This", L"That", L"Something else"})
                AppendMenuW(more, MF_STRING, 9, t);
            AppendMenuW(menu, MF_STRING, 1, L"Open");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(more), L"Open with");
            AppendMenuW(menu, MF_STRING, 2, L"Cut");
            AppendMenuW(menu, MF_STRING, 3, L"Copy");
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, 4, L"Properties");
            POINT p{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
            ClientToScreen(w, &p);
            SetForegroundWindow(w);
            TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, p.x, p.y, w, nullptr);
            DestroyMenu(menu);
            return true;
        });
    });
    rest(.2);
    glide(m.x + 90, m.y + 90, .4);
    rest(1.);
    const auto tall = [] { const RECT r = box(cat()); return double(r.bottom - r.top); };
    const double usual = tall();
    click(SCSecondary);
    const auto find = [] {
        vector<HWND> all;
        for (HWND x = FindWindowExW(nullptr, nullptr, L"#32768", nullptr); x; x = FindWindowExW(nullptr, x, L"#32768", nullptr))
            if (isSeen(x))
                all.push_back(x);
        return all;
    };
    if (!expect(until(1.5, [&] { return !find().empty(); }), "a menu opens"))
        return strike(w);
    rest(.6);
    const HWND first = find()[0];
    const RECT r = box(first);
    const double high = (r.bottom - r.top) / 5.6;
    glide(r.left + 60, r.top + high * 1.5, .3);
    until(1.5, [&] { return find().size() > 1; });
    rest(.6);
    expect(find().size() == 2, "and the one inside of it");
    say("he is %.0f high on the menu, and %.0f otherwise", tall(), usual);
    expect(tall() < .8 * usual, "he makes himself small");
    bool top = true;
    for (const HWND x : find()) {
        const RECT a = box(cat()), b = box(x);
        RECT both{};
        top &= !IntersectRect(&both, &a, &b) || isAbove(cat(), x);
    }
    expect(top, "and is above whichever he touches");
    dressed();
    look(L"menu", {m.x + 4, m.y + 4, m.x + 496, m.y + 336});
    tap(VK_ESCAPE), rest(.1), tap(VK_ESCAPE);
    rest(.8);
    expect(find().empty() && tall() > .85 * usual, "the menu closes, and he is as large as before: %.0f", tall());
    strike(w);
    notes();
}
/// His menu by the clock, gone through with the keyboard.
class HisMenu {
    DWORD his = 0;

  public:
    bool open = false;
    HisMenu() {
        GetWindowThreadProcessId(app(), &his);
        AllowSetForegroundWindow(his); // as a click on his head would
        PostMessageW(app(), WM_APP + 1, 1, WM_RBUTTONUP);
        if (!expect(until(2, [&] { return parts().size() == 1; }), "his menu opens"))
            return;
        rest(.3);
        open = expect(mine(), "and has the keyboard");
        if (!open)
            tap(VK_ESCAPE);
    }
    vector<HWND> parts() const {
        vector<HWND> all;
        for (HWND x = FindWindowExW(nullptr, nullptr, L"#32768", nullptr); x; x = FindWindowExW(nullptr, x, L"#32768", nullptr))
            if (DWORD p = 0; isSeen(x) && GetWindowThreadProcessId(x, &p) && p == his)
                all.push_back(x);
        return all;
    }
    /// Nothing is pressed once somebody else has the keyboard.
    bool mine() const {
        DWORD p = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &p);
        return p == his;
    }
    void press(WORD key, int times = 1) const {
        for (int i = 0; i < times && mine(); i++)
            tap(key), rest(.06);
    }
    bool closed() const { return until(1.5, [&] { return parts().empty(); }); }
    /// Down to the row that begins like this. Wine keeps its rows to itself, and there it is a key
    /// pressed so many times.
    bool go(HWND part, const wstring &row, WORD key_, int times) const {
        const HMENU m = reinterpret_cast<HMENU>(SendMessageW(part, 0x01e1 /* MN_GETHMENU */, 0, 0));
        const int rows = GetMenuItemCount(m);
        if (rows <= 0) {
            if (!key_)
                return false;
            press(key_, times);
            return mine();
        }
        for (int i = 0; i <= 2 * rows && mine(); i++) {
            for (int n = 0; n < rows; n++)
                if (GetMenuState(m, UINT(n), MF_BYPOSITION) & MF_HILITE) {
                    wchar_t t[120] = {};
                    GetMenuStringW(m, UINT(n), t, 120, MF_BYPOSITION);
                    if (!row.compare(0, row.size(), t, std::min(row.size(), std::wcslen(t))))
                        return true;
                }
            tap(VK_DOWN), rest(.05);
        }
        return false;
    }
};
/// Everybody there is, as they stand in his menu.
constexpr const wchar_t *cats[] = {L"Shadow", L"Atlas", L"Chai", L"Domino", L"Dumpling", L"Latte", L"Mango", L"Miso", L"Mochi", L"Pebble", L"Poppy"};
constexpr const wchar_t *dogs[] = {L"Bean", L"Biscuit", L"Bruno", L"Dash", L"Fifi", L"Flynn", L"Frankie", L"Koda", L"Kodiak",
                                   L"Onyx", L"Pepper", L"Pretzel", L"Ranger", L"Schnitzel", L"Skye", L"Sunny", L"Yuzu"};
constexpr const wchar_t *foxes[] = {L"Birch", L"Cinder", L"Dune", L"Ember", L"Frost", L"Radar", L"Rowan", L"Sage"};
constexpr const wchar_t *rabbits[] = {L"Button", L"Cloud", L"Clover", L"Freckles", L"Maple", L"Pip", L"Thistle", L"Truffle"};
constexpr const wchar_t *pandas[] = {L"Cedar", L"Jun", L"Saffron"};
constexpr const wchar_t *raccoons[] = {L"Ash", L"Bandit", L"Nutmeg"};
constexpr const wchar_t *otters[] = {L"Brook", L"Kelp", L"Skipper"};
constexpr const wchar_t *ferrets[] = {L"Churro", L"Noodle", L"Pearl"};
static wstring chosen() {
    wchar_t s[64] = L"Shadow";
    DWORD size = sizeof s;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\ShadowCat\\Companion", L"Cat", RRF_RT_REG_SZ, nullptr, s, &size);
    return s;
}
/// Another one, by the menu.
static bool choose(const wstring &who, bool pictures = false) {
    const HisMenu menu;
    if (!menu.open)
        return false;
    if (!expect(menu.go(menu.parts().front(), L"Pet \u00b7", 'P', 3), "the row with his name is there"))
        return menu.press(VK_ESCAPE, 2), false;
    const HWND main = menu.parts().front();
    menu.press(VK_RIGHT);
    if (!expect(until(1.5, [&] { return menu.parts().size() == 2; }), "the list of pets opens"))
        return menu.press(VK_ESCAPE, 2), false;
    rest(.2);
    int row = -1, down = 0;
    const wchar_t *titles[] = {L"Cats", L"Dogs", L"Foxes", L"Rabbits", L"Red pandas", L"Raccoons", L"Otters", L"Ferrets"};
    const auto find = [&](int family, const auto &names) {
        for (size_t i = 0; i < std::size(names); ++i)
            if (names[i] == who)
                row = family, down = int(i);
    };
    find(0, cats); find(1, dogs); find(2, foxes); find(3, rabbits); find(4, pandas); find(5, raccoons); find(6, otters); find(7, ferrets);
    HWND groups = nullptr;
    for (HWND x : menu.parts())
        if (x != main)
            groups = x;
    if (row < 0 || !groups || !menu.go(groups, titles[row], VK_DOWN, row))
        return menu.press(VK_ESCAPE, 2), false;
    menu.press(VK_RIGHT);
    if (!expect(until(1.5, [&] { return menu.parts().size() == 3; }), "the family submenu opens"))
        return menu.press(VK_ESCAPE, 3), false;
    HWND list = nullptr;
    for (HWND x : menu.parts())
        if (x != main && x != groups)
            list = x;
    if (!list)
        return menu.press(VK_ESCAPE, 3), false;
    if (!expect(menu.go(list, who, VK_DOWN, down), "%s is in it", narrow(who).c_str()))
        return menu.press(VK_ESCAPE, 3), false;
    if (pictures)
        for (const HWND x : menu.parts())
            look(x == list ? L"pets-menu-2" : L"pets-menu-1", box(x));
    menu.press(VK_RETURN);
    return expect(menu.closed() && until(1, [&] { return chosen() == who; }), "%s is chosen", narrow(who).c_str());
}
/// The trick that only comes by itself. Tests can ask for it.
static void balloon() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    onStage(on(screens[0], .22, .5));
    rest(1.4);
    Film film(L"balloon", .05);
    run(L"--balloon");
    rest(2.8);
    // After the bang there is nothing left of him but stars. Then he drops back in.
    const auto black = film.black();
    const auto least = std::min_element(black.begin(), black.end());
    if (expect(black.size() > 20, "it was filmed"))
        expect(*least < black.front() / 6 && black.back() > black.front() / 2, "he bursts, and is back: %d black pixels, %d after %.2f s, and %d in the end",
               black.front(), *least, .05 * double(least - black.begin()), black.back());
    notes();
}
/// Each of the others is the pointer for a while.
static void everybody(const vector<const wchar_t *> &names) {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    DWORD main = 0;
    GetWindowThreadProcessId(app(), &main);
    vector<double> held{memoryOf({main})};
    std::string list = std::to_string(int(std::lround(held[0])));
    for (size_t n = 0; n < names.size(); n++) {
        const POINT m = on(screens[0], n % 2 ? .68 : .18, .5);
        onStage(m);
        rest(.4);
        if (!choose(names[n], n == 0))
            return;
        rest(.3);
        Film film(wstring(L"pet-") + names[n], .075);
        along(1.1, [&](double u) { return SCPoint{m.x + 260 * std::sin(2 * pi * u), m.y + 90 * std::sin(4 * pi * u)}; });
        rest(.9);
        expect(isNear(m, 160), "and is there");
        dressed();
        held.push_back(memoryOf({main}));
        list += " " + std::to_string(int(std::lround(held.back())));
    }
    say("asked for after each of them, in MB: %s", list.c_str());
    // The graphics driver keeps something to use again. But that has an end.
    const size_t half = held.size() / 2;
    const double first = *std::max_element(held.begin(), held.begin() + long(half) + 1), second = *std::max_element(held.begin() + long(half) + 1, held.end());
    expect(held.size() < 6 || second < first + 20, "none of them leaves anything behind: %.0f MB at the most, and then %.0f", first, second);
    notes();
}
static void allCats() { everybody({L"Atlas", L"Chai", L"Dumpling", L"Miso", L"Domino", L"Latte", L"Mango", L"Mochi", L"Pebble", L"Poppy", L"Shadow"}); }
static void aFew() { everybody({L"Biscuit", L"Koda", L"Shadow"}); }
static void allDogs() { everybody({L"Bean", L"Biscuit", L"Bruno", L"Dash", L"Fifi", L"Frankie", L"Koda", L"Pepper", L"Ranger", L"Sunny", L"Yuzu", L"Shadow"}); }
static void everyone() {
    everybody({L"Biscuit", L"Atlas", L"Bruno", L"Chai", L"Frankie", L"Dumpling", L"Koda", L"Miso", L"Pepper", L"Domino", L"Sunny", L"Latte", L"Mango", L"Mochi", L"Pebble", L"Poppy",
               L"Yuzu", L"Fifi", L"Ranger", L"Bean", L"Dash", L"Cinder", L"Ember", L"Frost", L"Dune",
               L"Button", L"Clover", L"Maple", L"Cloud", L"Shadow"});
}

/// The app's window over the cloth, at the size at which its places are known.
static HWND opened() {
    if (!isSeen(window()))
        run(L"");
    if (!expect(until(5, [] { return isSeen(window()); }), "the window opens"))
        throw Stopped{"without it there is nothing to try"};
    const HWND w = window();
    lay(w);
    RECT c{};
    GetClientRect(w, &c);
    const RECT r = box(w);
    const double k = GetDpiForWindow(w) / 96.;
    SetWindowPos(w, nullptr, 0, 0, int(r.right - r.left - c.right + std::lround(862 * k)), int(r.bottom - r.top - c.bottom + std::lround(541 * k)), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    rest(.6);
    return w;
}
/// Closed, and really gone, before anybody opens it again.
static void shut(HWND w) {
    PostMessageW(w, WM_CLOSE, 0, 0);
    expect(until(2, [] { return !isSeen(window()); }), "the window closes");
    rest(.3);
}
/// On its pages, in points.
static POINT inside(HWND w, double x, double y) {
    const double k = GetDpiForWindow(w) / 96.;
    POINT p{LONG(std::lround(x * k)), LONG(std::lround(y * k))};
    ClientToScreen(w, &p);
    return p;
}
static void press(HWND w, double x, double y) {
    const POINT p = inside(w, x, y);
    glide(p.x, p.y, .25);
    rest(.12);
    std::string who;
    if (!isOurs(around(p, 8, 8), &who)) {
        say("%s is over the window", who.c_str());
        throw Stopped{"something else is in the way"};
    }
    click();
    rest(.35);
}
/// What is kept about a pet.
constexpr auto pets = L"Software\\ShadowCat\\Companion\\Pets\\";
static DWORD numberOf(const wstring &pet, const wchar_t *what) {
    DWORD v = 0xffffffff, size = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, (pets + pet).c_str(), what, RRF_RT_REG_DWORD, nullptr, &v, &size);
    return v;
}
static wstring wordOf(const wstring &pet, const wchar_t *what) {
    wchar_t s[80] = {};
    DWORD size = sizeof s;
    RegGetValueW(HKEY_CURRENT_USER, (pets + pet).c_str(), what, RRF_RT_REG_SZ, nullptr, s, &size);
    return s;
}
static bool isKept(const wstring &pet) {
    HKEY k{};
    const bool there = RegOpenKeyExW(HKEY_CURRENT_USER, (pets + pet).c_str(), 0, KEY_READ, &k) == ERROR_SUCCESS;
    if (k)
        RegCloseKey(k);
    return there;
}
/// The way he is now, on a pale cloth and a dark one.
static void parade(const wchar_t *name) {
    for (const double x : {.2, .7}) {
        const POINT m = on(screens[0], x, .5);
        onStage(m);
        rest(.5);
        Film film(wstring(name) + (x < .5 ? L"-light" : L"-dark"), .075);
        along(1.3, [&](double u) { return SCPoint{m.x + 260 * std::sin(2 * pi * u), m.y + 90 * std::sin(4 * pi * u)}; });
        rest(.7);
        dressed();
    }
}
/// A hand on the pet on his page. He leans into it, and it says so beside him.
static void petted() {
    begin();
    const HWND w = opened();
    press(w, 430, 525);
    notes();
    const auto felt = [&](const char *how) {
        const std::string said = notes();
        expect(said.find("he is stroked on his page") != std::string::npos && said.find("and that was enough") != std::string::npos, "he feels %s, and then it is over", how);
    };
    const POINT a = inside(w, 585, 205), b = inside(w, 665, 190);
    glide(a.x, a.y, .3);
    along(2.2, [&](double u) { const double k = .5 - .5 * std::cos(8 * pi * u); return SCPoint{mix(double(a.x), double(b.x), k), mix(double(a.y), double(b.y), k)}; });
    look(L"petted", box(w));
    press(w, 430, 525);
    rest(1.6);
    felt("a stroke");
    press(w, 620, 200);
    rest(1.8);
    felt("a pat");
    shut(w);
    notes();
}
/// A Christmas set with one click and another hat with it. He wears all of it as the pointer.
static void clothed() {
    begin();
    HWND w = opened();
    press(w, 252, 297); // Customize
    press(w, 656, 160); // Outfit
    press(w, 480, 213); // Christmas
    rest(.4);
    press(w, 626, 290); // Reindeer
    rest(.4);
    look(L"clothed-1", box(w));
    press(w, 599, 213); // Hats
    rest(.3);
    look(L"clothed-hats", box(w)); // it begins where the one he wears is
    press(w, 802, 283); // the page before
    rest(.3);
    press(w, 802, 310); // the first one
    rest(.4);
    press(w, 492, 398); // Crown
    glide(inside(w, 600, 500).x, inside(w, 600, 500).y, .2);
    rest(.5);
    look(L"clothed-2", box(w));
    press(w, 669, 30); // Done
    rest(.5);
    look(L"clothed-3", box(w));
    const wstring hat = wordOf(L"Shadow", L"Hat"), clothes = wordOf(L"Shadow", L"Clothes"), glasses = wordOf(L"Shadow", L"Glasses"), back = wordOf(L"Shadow", L"Back");
    const DWORD wear = numberOf(L"Shadow", L"Wear");
    expect(hat == L"Crown" && !clothes.empty() && !glasses.empty() && !back.empty() && wear == 1, "he is kept with these: %s, %s, %s, %s, and number %ld around his neck", narrow(hat).c_str(),
           narrow(clothes).c_str(), narrow(glasses).c_str(), narrow(back).c_str(), long(wear));
    shut(w);
    parade(L"clothed");
    w = opened();
    press(w, 252, 297);
    press(w, 656, 160);
    press(w, 480, 213);
    press(w, 776, 475); // Take off
    press(w, 669, 30);
    rest(.4);
    expect(!isKept(L"Shadow"), "without them nothing is left of it");
    shut(w);
    notes();
}
/// A cat of one's own: made, seen on the desktop and in the menu, and gone again.
static void created() {
    begin();
    HWND w = opened();
    press(w, 446, 476); // the plus behind the cats
    rest(.4);
    press(w, 652, 105); // his name
    if (GetForegroundWindow() == w) {
        tap('A', VK_CONTROL);
        for (const WORD c : {'J', 'U', 'N', 'I'})
            tap(c), rest(.04);
    }
    press(w, 521, 472); // Chai on the originals row
    rest(.4);
    press(w, 520, 160); // Shape
    press(w, 652, 213); // a round face
    press(w, 772, 257); // tilted ears
    press(w, 693, 301); // a plume
    press(w, 614, 345); // white paws
    rest(.3);
    look(L"created-1", box(w));
    press(w, 664, 30); // Create
    rest(1);
    look(L"created-2", box(w));
    const wstring who = chosen();
    expect(who.rfind(L"custom-", 0) == 0 && wordOf(who, L"Base") == L"Chai" && wordOf(who, L"Name") == L"juni" && numberOf(who, L"Head") == 1 && numberOf(who, L"Ears") == 3 &&
               numberOf(who, L"Tail") == 2 && numberOf(who, L"Markings") == 1,
           "there is another cat, %s from %s", narrow(wordOf(who, L"Name")).c_str(), narrow(wordOf(who, L"Base")).c_str());
    shut(w);
    parade(L"created");
    if (const HisMenu menu; menu.open) {
        expect(menu.go(menu.parts().front(), L"Pet \u00b7 juni", 'P', 3), "the menu knows him");
        menu.press(VK_RIGHT);
        if (until(1.5, [&] { return menu.parts().size() == 2; }))
            for (const HWND x : menu.parts())
                look(x == menu.parts().front() ? L"created-menu-1" : L"created-menu-2", box(x));
        menu.press(VK_ESCAPE, 3);
    }
    w = opened();
    press(w, 252, 297);
    press(w, 425, 30); // the bin
    rest(.3);
    look(L"created-3", box(w));
    press(w, 557, 330); // Remove cat
    rest(.8);
    expect(chosen() == L"Chai" && !isKept(who), "he is gone, and the one he was made from is there: %s", narrow(chosen()).c_str());
    press(w, 55, 476); // Shadow again
    expect(until(1, [] { return chosen() == L"Shadow"; }), "and Shadow is back");
    shut(w);
    notes();
}
/// A name, a colour and something to wear, all by hand. Then he is the pointer like that.
static void looks() {
    begin();
    constexpr auto his = L"Software\\ShadowCat\\Companion\\Pets\\Shadow";
    const auto number = [&](const wchar_t *what) { return numberOf(L"Shadow", what); };
    // The panel by the clock has no room for it, and brings up the window.
    PostMessageW(window(), WM_CLOSE, 0, 0);
    until(1.5, [] { return !isSeen(window()); });
    PostMessageW(app(), WM_APP + 1, 1, WM_LBUTTONUP);
    if (expect(until(2, [] { return isSeen(panel()); }), "the panel opens")) {
        rest(.7);
        press(panel(), 335, 109);
        expect(until(3, [] { return isSeen(window()) && !isSeen(panel()); }), "the sliders in it bring up the window");
        rest(.5);
        look(L"looks-0", box(window()));
        if (isSeen(window()) && GetForegroundWindow() == window())
            tap(VK_ESCAPE);
        rest(.3);
    }
    HWND w = opened();
    press(w, 252, 297); // Customize
    look(L"looks-1", box(w));
    press(w, 600, 106); // the name
    if (GetForegroundWindow() == w)
        for (const WORD c : {'M', 'O', 'M', 'O'})
            tap(c), rest(.04);
    press(w, 645, 226); // a brown coat
    press(w, 656, 160); // Outfit
    press(w, 542, 213); // Neck
    press(w, 626, 265); // Bandana
    press(w, 626, 377); // Dots
    glide(inside(w, 600, 470).x, inside(w, 600, 470).y, .2);
    rest(.6);
    look(L"looks-2", box(w));
    press(w, 669, 30); // Done
    rest(.6);
    look(L"looks-3", box(w));
    wchar_t name[80] = {};
    DWORD size = sizeof name, face = 0;
    RegGetValueW(HKEY_CURRENT_USER, his, L"Name", RRF_RT_REG_SZ, nullptr, name, &size);
    RegGetValueW(HKEY_CURRENT_USER, his, L"Face", RRF_RT_REG_BINARY, nullptr, nullptr, &face);
    expect(number(L"Coat") == 0x8c533e && number(L"Wear") == 2 && number(L"Pattern") == 2 && wstring(name) == L"momo" && face > 500,
           "he is kept as %s: coat %06lx, wears %lu with pattern %lu, his face is %lu bytes", narrow(name).c_str(), number(L"Coat"), number(L"Wear"), number(L"Pattern"), face);
    shut(w);
    parade(L"looks");
    // And all of it back
    w = opened();
    press(w, 252, 297);
    press(w, 486, 30); // Reset
    press(w, 669, 30);
    rest(.4);
    expect(!isKept(L"Shadow"), "after Reset nothing is left of it");
    shut(w);
    notes();
}
/// How many points of the arrow have this colour. `rgb` is 0xRRGGBB.
static int inArrow(uint32_t rgb) {
    ICONINFO i{};
    if (!GetIconInfo(LoadCursorW(nullptr, IDC_ARROW), &i))
        return 0;
    BITMAP b{};
    GetObjectW(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b);
    vector<uint8_t> px(size_t(b.bmWidth) * std::abs(b.bmHeight) * 4);
    BITMAPINFO h{};
    h.bmiHeader.biSize = sizeof h.bmiHeader, h.bmiHeader.biWidth = b.bmWidth, h.bmiHeader.biHeight = -b.bmHeight, h.bmiHeader.biPlanes = 1, h.bmiHeader.biBitCount = 32;
    const HDC dc = GetDC(nullptr);
    if (i.hbmColor)
        GetDIBits(dc, i.hbmColor, 0, UINT(b.bmHeight), px.data(), &h, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(i.hbmMask);
    if (i.hbmColor)
        DeleteObject(i.hbmColor);
    int n = 0;
    const auto close = [](int a, int c) { return std::abs(a - c) < 12; };
    for (size_t k = 0; k + 3 < px.size(); k += 4)
        n += px[k + 3] > 200 && close(px[k], int(rgb & 255)) && close(px[k + 1], int(rgb >> 8 & 255)) && close(px[k + 2], int(rgb >> 16 & 255));
    return n;
}
static DWORD setting(const wchar_t *name) {
    DWORD v = 0xffffffff, size = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\ShadowCat\\Companion", name, RRF_RT_REG_DWORD, nullptr, &v, &size);
    return v;
}
static void tab(HWND w, WORD number) {
    if (GetForegroundWindow() != w)
        throw Stopped{"the test window lost focus"};
    tap(number, VK_CONTROL);
    rest(.4);
}

/// Add a dog from a standard pet and edit both details without changing the original.
static void puppy() {
    begin();
    HWND w = opened();
    tab(w, '1');
    press(w, 182, 375);
    if (!expect(until(2, [] { return chosen() == L"Biscuit"; }), "Dogs opens on Biscuit"))
        throw Stopped{"no dog to test"};
    press(w, 446, 476);
    press(w, 544, 107);
    if (GetForegroundWindow() != w)
        throw Stopped{"the editor lost focus"};
    tap('A', VK_CONTROL);
    for (const WORD c : {'J', 'U', 'N', 'O'})
        tap(c), rest(.04);
    press(w, 480, 239); // Shiba Inu
    rest(.4);
    press(w, 626, 160); // Details
    press(w, 783, 210); // Heart
    press(w, 693, 278); // Rings
    press(w, 495, 409); // Tilt
    press(w, 664, 30);
    rest(.7);
    const auto who = chosen();
    if (!expect(who.starts_with(L"custom-") && wordOf(who, L"Base") == L"Koda" && wordOf(who, L"Design") == L"shiba" && wordOf(who, L"Name") == L"juno",
                "the new dog is a separate design"))
        throw Stopped{"the custom dog was not made"};
    expect(numberOf(who, L"Glint") == 3 && numberOf(who, L"TailInk") == 2 && numberOf(who, L"DoubleClick") == 3,
           "heart highlights, tail rings and a head tilt persist");
    press(w, 96, 375);
    press(w, 182, 375);
    expect(chosen() == who, "the last custom dog comes back");
    rest(1.5);
    notes();
    const auto at = inside(w, 626, 247);
    glide(at.x, at.y, .25);
    if (GetForegroundWindow() != w)
        throw Stopped{"the pet window lost focus"};
    click();
    rest(.06);
    click();
    rest(.9);
    expect(notes().find("pet reaction 5") != std::string::npos, "a double click asks for the selected tilt");
    press(w, 252, 297);
    press(w, 425, 30);
    press(w, 557, 330);
    expect(until(2, [&] { return chosen() == L"Koda" && !isKept(who); }), "removing the design selects the original");
    press(w, 96, 375);
    expect(chosen() == L"Shadow", "back on the original cat");
    shut(w);
}
/// Check the new families in the actual picker, creator and tray. The active
/// profile belongs to this trial and the only clicks land on trial surfaces.
static void newFamilies() {
    begin();
    for (bool fox : {true, false}) {
        const auto w = opened();
        tab(w, '1');
        const double tabX = fox ? 278 : 374, tabY = 375;
        const auto original = fox ? L"Ember" : L"Clover";
        const auto breed = fox ? L"Frost" : L"Maple";
        press(w, tabX, tabY);
        if (!expect(chosen() == original, "family opens on %s", narrow(original).c_str()))
            throw Stopped{"unexpected family"};
        press(w, 436, 479);
        press(w, 525, 382);
        press(w, 732, 160);
        notes();
        press(w, fox ? 720 : 528, fox ? 252 : 386);
        const int kind = fox ? SCFlourishDive : SCFlourishMagic;
        expect(notes().find("costume preview " + std::to_string(kind)) != std::string::npos, "custom pet previews the chosen outfit");
        press(w, 665, 30);
        const auto who = chosen();
        if (!expect(who.starts_with(L"custom-") && wordOf(who, L"Base") == breed &&
                    wordOf(who, L"Meme") == (fox ? L"dive" : L"magic"), "saved a custom %s with its outfit", narrow(breed).c_str()))
            throw Stopped{"new profile missing"};
        press(w, 96, 375);
        expect(chosen() == L"Shadow", "original cat remains available");
        press(w, tabX, tabY);
        expect(chosen() == who, "family remembers its saved custom pet");
        rest(1);
        const auto at = inside(w, 626, 247);
        glide(at.x, at.y, .25);
        notes();
        for (int i = 0; i < 2; ++i) {
            if (GetForegroundWindow() != w || !isOurs(around(at, 8, 8)))
                throw Stopped{"the pet window lost focus"};
            click();
            rest(.06);
        }
        rest(.65);
        expect(notes().find("pet reaction " + std::to_string(kind)) != std::string::npos, "double-click repeats the saved reaction");
        press(w, 252, 297);
        press(w, 425, 30);
        press(w, 557, 330);
        expect(chosen() == breed && !isKept(who), "removing the custom pet keeps the original breed");
        shut(w);
        const auto m = on(screens[0], .25, .5);
        onStage(m);
        if (!choose(fox ? L"Dune" : L"Button") || !choose(L"Shadow"))
            throw Stopped{"family missing from the tray"};
        dressed();
    }
}
/// Use a temporary Shadow profile to try an outfit, the matching window
/// gesture and the named tray action. Only the app's own menu may receive keys.
static void costume() {
    begin();
    auto w = opened();
    tab(w, '1');
    if (!expect(chosen() == L"Shadow", "costume trial starts on the original cat"))
        throw Stopped{"unexpected starting pet"};
    press(w, 252, 297);
    press(w, 720, 160);
    notes();
    press(w, 577, 252); // Keyboard Cat, second card of four
    expect(notes().find("costume preview 15") != std::string::npos, "Keyboard Cat previews its piano solo");
    press(w, 468, 475); // My colors
    press(w, 776, 475); // Replay
    expect(notes().find("costume preview 15") != std::string::npos, "the preview repeats");
    press(w, 665, 30);
    if (!expect(wordOf(L"Shadow", L"Meme") == L"keyboard" && numberOf(L"Shadow", L"MyColors") == 1,
                "Done saves the stable outfit key and personal colours"))
        throw Stopped{"costume missing"};
    rest(1.);
    const auto at = inside(w, 626, 247);
    glide(at.x, at.y, .25);
    if (GetForegroundWindow() != w || !isOurs(around(at, 8, 8)))
        throw Stopped{"the pet window lost focus"};
    notes();
    click();
    rest(.06);
    if (GetForegroundWindow() != w || !isOurs(around(at, 8, 8)))
        throw Stopped{"the pet window lost focus"};
    click();
    rest(.65);
    expect(notes().find("pet reaction 15") != std::string::npos, "double-click asks for a piano solo");
    shut(w);
    const auto mid = on(screens[0], .46, .52);
    glide(mid.x, mid.y, .36);
    rest(.85);
    notes();
    HisMenu menu;
    const auto parts = menu.parts();
    if (!menu.open || parts.size() != 1 || !menu.mine() ||
        !expect(menu.go(parts.front(), L"Play Piano solo", 0, 0), "tray lists the named costume action")) {
        if (menu.mine())
            menu.press(VK_ESCAPE);
        throw Stopped{"the expected Shadow menu item could not be selected"};
    }
    menu.press(VK_RETURN);
    if (!expect(menu.closed(), "the tray menu closes after Play"))
        throw Stopped{"the tray did not close"};
    expect(until(3.5, [] { return notes().find("costume reaction 15") != std::string::npos; }),
           "tray action starts the gesture in the desktop engine");
    w = opened();
    tab(w, '1');
    press(w, 252, 297);
    press(w, 720, 160);
    press(w, 675, 475); // Take off
    press(w, 665, 30);
    expect(wordOf(L"Shadow", L"Meme").empty() && !isKept(L"Shadow"), "Take off restores the original");
    shut(w);
    dressed();
}

/// Count the native cursor's pixels. This never reads a frame from the display.
static void precision() {
    begin();
    HWND w = opened();
    tab(w, '3');
    press(w, 390, 466);
    press(w, 540, 154);
    const auto hover = inside(w, 310, 370);
    glide(hover.x, hover.y, .5);
    rest(.4);
    const auto mark = [] { return lookOf(LoadCursorW(nullptr, IDC_IBEAM)); };
    const auto size = mark();
    expect(size.seen > 0 && size.isDot() && size.seen < arrow().seen, "over text a smaller gold mark, %d pixels", size.seen);
    button(SCPrimary, true);
    glide(hover.x + 86, hover.y, .3);
    const bool reduced = until(1, [&] { return mark().seen > 0 && mark().seen < size.seen; });
    const auto selected = mark();
    button(SCPrimary, false);
    rest(.25);
    expect(reduced && selected.hotX == size.hotX && selected.hotY == size.hotY, "selecting uses fewer pixels at the same hotspot: %d", selected.seen);
    if (GetForegroundWindow() != w)
        throw Stopped{"the practice field lost focus"};
    tap('A');
    expect(until(1.5, [&] { return mark().seen == 0; }), "the mark hides while typing");
    point(hover.x + 87, hover.y);
    expect(until(1, [&] { return mark().seen == size.seen; }), "one pixel of movement brings it back");
    for (int n = 1; n <= 4; n++) {
        press(w, 241 + 95 * n, 285);
        expect(setting(L"TextCursor") == DWORD(n), "text style %d is saved", n);
        if (n == 1) {
            press(w, 583, 376);
            press(w, 583, 422);
            expect(setting(L"TextHeight") == 32 && setting(L"TextWeight") == 6, "maximum beam height and weight are saved");
        }
        if (n <= 3) {
            const auto beam = mark();
            expect(beam.seen > 0 && beam.top > 0 && beam.bottom < beam.high - 1 &&
                   std::abs(beam.top + beam.bottom - 2 * beam.hotY) <= 1,
                   "beam %d has both tips around the hotspot, rows %d to %d in %d", n, beam.top, beam.bottom, beam.high);
        }
    }
    press(w, 549, 112);
    expect(setting(L"TextCursor") == 0 && setting(L"DotSize") == 9, "reset text appearance independently");
    press(w, 630, 112);
    tab(w, '1');
    shut(w);
}
// Clipping to a whole single-monitor desktop equals releasing the pointer. Constrain the
// mouse just inside its frame so Windows reports a genuinely confined pointer there too.
static void confineToGame(const Screen &s) {
    RECT bounds = s.r;
    if (screens.size() == 1)
        InflateRect(&bounds, -8, -8);
    ClipCursor(&bounds);
}
/// A real full-screen test window keeps the cursor while a fixed mark follows its client area.
static void sight() {
    begin();
    const HWND w = opened();
    tab(w, '3');
    press(w, 533, 162);
    press(w, 737, 100);
    press(w, 646, 191);
    haul(inside(w, 247, 236), inside(w, 137, 288), .5);
    const double x = setting(L"SightX") / 1e6, y = setting(L"SightY") / 1e6;
    if (!expect(setting(L"SightEnabled") == 1 && setting(L"SightShape") == 2 && std::abs(x - .25) < .01 && std::abs(y - .75) < .01,
                "crosshair saved at %.3f %.3f", x, y))
        throw Stopped{"unable to place the crosshair"};
    press(w, 800, 100);
    tab(w, '1');
    shut(w);
    const auto &s = screens.front();
    onStage(on(s, .3, .5));
    HWND game = nullptr;
    there([&] {
        game = make(WS_EX_TOPMOST, WS_POPUP | WS_VISIBLE, s.r, L"Trial game");
        SetForegroundWindow(game);
        confineToGame(s);
    });
    const auto target = [] { return FindWindowW(L"ShadowGameSight", nullptr); };
    const bool shown = until(4, [&] { return isSeen(target()); });
    const auto pos = box(target());
    const auto aim = on(s, x, y);
    const auto style = GetWindowLongPtrW(target(), GWL_EXSTYLE);
    const DWORD flags = WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_LAYERED;
    const bool placed = std::abs((pos.left + pos.right) / 2 - aim.x) <= 1 && std::abs((pos.top + pos.bottom) / 2 - aim.y) <= 1;
    expect(shown && placed, "the chosen position is accurate to one pixel: %s", where(pos).c_str());
    expect(shown && (style & flags) == flags && GetForegroundWindow() == game && !isSeen(cat()), "inactive and click-through with no running pet");
    undressed("the game owns its cursor");
    glide(aim.x, aim.y, .3);
    rest(.4);
    expect(WindowFromPoint(aim) == game && GetForegroundWindow() == game, "the mouse reaches the test game");
    there([&] { ClipCursor(nullptr); });
    strike(game);
    expect(until(4, [&] { return !isSeen(target()); }), "game closed and sight gone");
    expect(until(4, [&] { return arrow().isDot(); }), "the dot is back after the game");
    HWND page = opened();
    tab(page, '3');
    press(page, 533, 162);
    press(page, 737, 100);
    press(page, 565, 405);
    press(page, 800, 100);
    tab(page, '1');
    shut(page);
}
/// Trigger a genuine dwell on the outside of a monitor, without a shortcut.
static void borders() {
    begin();
    const HWND w = opened();
    tab(w, '3');
    // Wine reports the test cloth as an app with a foreign pointer. Exercise the edge visit
    // there with game detection disabled. Real Windows always tests the default settings.
    if (externalWatch) {
        press(w, 604, 404);
        expect(setting(L"Games") == 0, "disable the Wine cloth's foreign cursor for this chapter");
    }
    press(w, 730, 162);
    press(w, 788, 225); // both
    press(w, 534, 155); // zoomies
    press(w, 560, 225); // off, for a reproducible visit
    press(w, 717, 294); // short
    press(w, 788, 360); // bounce
    expect(setting(L"EdgeGame") == 3 && setting(L"ZoomChance") == 0 && setting(L"ZoomLength") == 1 && setting(L"ZoomLanding") == 3,
           "both edge tricks and the zoom settings were kept");
    press(w, 794, 107);
    tab(w, '1');
    shut(w);
    const auto &left = *std::min_element(screens.begin(), screens.end(), [](const Screen &a, const Screen &b) { return a.r.left < b.r.left; });
    onStage(left.middle());
    notes();
    glide(left.r.left + 3, left.middle().y, .4);
    rest(5.8);
    const auto text = notes();
    expect(text.find("edge step 4") != std::string::npos && text.find("edge step 5") != std::string::npos, "peek and reach at the outer edge");
    const auto p = on(left, .35, .55);
    glide(p.x, p.y, .5);
    expect(until(3, [&] { return isNear(p, 155); }), "the pet returns to the real cursor");
    dressed();
    if (externalWatch) {
        const auto page = opened();
        tab(page, '3');
        press(page, 604, 404);
        expect(setting(L"Games") == 1, "restore game detection after the Wine check");
        tab(page, '1');
        shut(page);
    }
}
/// The dot in other colours, and larger. It is the real pointer, so that is where it has to show.
static void dotted() {
    begin();
    constexpr auto home = L"Software\\ShadowCat\\Companion";
    const auto number = [&](const wchar_t *what) {
        DWORD v = 0, size = sizeof v;
        return RegGetValueW(HKEY_CURRENT_USER, home, what, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS ? int(v) : -1;
    };
    const HWND w = opened();
    press(w, 430, 525);
    if (GetForegroundWindow() == w)
        tap('3', VK_CONTROL);
    rest(.5);
    press(w, 390, 466); // Cursor dot
    const int usual = arrow().seen;
    press(w, 591, 286); // the outer circle in Sky
    press(w, 531, 362); // the inner one in Rose
    haul(inside(w, 400, 408), inside(w, 520, 408), .5);
    rest(.4);
    look(L"dot-1", box(w));
    const int sky = inArrow(0x459fff), rose = inArrow(0xff557f), larger = arrow().seen;
    expect(sky > 20 && rose > 6 && larger > usual * 1.8, "the real pointer has them: %d points of blue, %d of rose, %d in all and %d before", sky, rose, larger, usual);
    expect(number(L"DotOuter") == 0x459fff && number(L"DotInner") == 0xff557f && number(L"DotSize") > 12, "and they are kept, with a size of %d", number(L"DotSize"));
    press(w, 549, 117); // Reset
    expect(until(1.5, [&] { return arrow().isDot() && inArrow(0x459fff) == 0 && arrow().seen == usual; }), "after Reset it is the gold one again");
    expect(number(L"DotOuter") == -1 && number(L"DotSize") == 9, "and nothing is kept of the other");
    press(w, 630, 117); // Done
    look(L"dot-2", box(w));
    if (GetForegroundWindow() == w)
        tap('1', VK_CONTROL);
    shut(w);
    notes();
}
/// In the room with a dog: the ball is thrown, fetched and brought back, and a biscuit is eaten.
static void fetching() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    onStage(on(screens[0], .25, .5));
    rest(.4);
    const bool already = chosen() == L"Biscuit";
    if (!already && !choose(L"Biscuit"))
        return;
    const HWND w = opened();
    press(w, 125, 28); // Play, by its name
    look(L"fetch-0", box(w));
    if (GetForegroundWindow() == w)
        tap('2', VK_CONTROL); // for Wine, which keeps the top of a window to itself
    glide(inside(w, 430, 200).x, inside(w, 430, 200).y, .3);
    rest(1);
    notes();
    const POINT ball = inside(w, 655, 294), to = inside(w, 400, 190);
    {
        Film film(L"fetch", .13);
        glide(ball.x, ball.y, .3);
        rest(.2);
        button(SCPrimary, true);
        rest(.1);
        glide(to.x, to.y, .2);
        button(SCPrimary, false);
        rest(4.6);
    }
    auto said = notes();
    expect(said.find("Fetch!") != said.npos, "the ball is thrown");
    expect(said.find("Another throw?") != said.npos, "and he has brought it back");
    look(L"fetch-1", box(w));
    haul(inside(w, 174, 490), inside(w, 250, 250), .5);
    rest(4.4);
    said = notes();
    expect(said.find("A biscuit!") != said.npos && said.find("All gone") != said.npos, "a biscuit was pulled into the room and eaten");
    {
        Load load(shadows());
        along(3, [&](double u) { const POINT p = inside(w, 430 + 250 * std::sin(2 * pi * 2 * u), 230 + 110 * std::sin(2 * pi * 3 * u)); return SCPoint{double(p.x), double(p.y)}; });
        load.tell("while he plays in the window");
    }
    look(L"fetch-2", box(w));
    PostMessageW(w, WM_CLOSE, 0, 0);
    onStage(on(screens[0], .25, .5));
    if (!already)
        choose(L"Shadow");
    notes();
}
/// One page of the window after the other. Its memory must come to rest.
static void leafing() {
    begin();
    const HWND w = opened();
    press(w, 430, 420);
    DWORD main = 0;
    GetWindowThreadProcessId(app(), &main);
    vector<double> used;
    std::string list;
    for (int round = 0; round < 48 && GetForegroundWindow() == w; round++) {
        tap(WORD('1' + round % 3), VK_CONTROL);
        const POINT p = inside(w, 430 + 250 * std::sin(round * 1.), 250 + 90 * std::cos(round * 1.7));
        glide(p.x, p.y, .22);
        rest(.32);
        double set = 0;
        used.push_back(memoryOf({main}, &set));
        if (round % 4 == 3)
            list += " " + std::to_string(int(std::lround(used.back()))) + "/" + std::to_string(int(std::lround(set)));
    }
    say("asked for and in use after every fourth page, in MB:%s", list.c_str());
    if (expect(used.size() == 48, "48 pages were turned")) {
        const double first = *std::min_element(used.begin() + 6, used.begin() + 27), second = *std::min_element(used.begin() + 27, used.end());
        expect(second - first < 8, "at the least he held %.1f and then %.1f MB", first, second);
    }
    PostMessageW(w, WM_CLOSE, 0, 0);
    onStage(on(screens[0], .25, .5));
    rest(1.5);
    double set = 0;
    const double asked = memoryOf({main}, &set);
    say("with the window closed he holds %.0f MB, and %.0f are in use", asked, set);
    notes();
}
/// Somebody writes right where he stands. He walks out of the box, and comes back with the mouse.
/// What is written, and that something is, in a password is nobody's business.
static void writing() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    const POINT m = on(s, .15, .3);
    onStage({m.x, m.y + 560});
    HWND page = nullptr, field = nullptr, secret = nullptr;
    HFONT font = nullptr;
    there([&] {
        page = make(WS_EX_TOPMOST, WS_OVERLAPPEDWINDOW | WS_VISIBLE, {m.x, m.y, m.x + 800, m.y + 470}, L"A form of the trial", [](UINT msg, WPARAM a, LPARAM, LRESULT &r) {
            if (msg != WM_ERASEBKGND)
                return false;
            RECT all{0, 0, 4000, 4000};
            FillRect(HDC(a), &all, GetSysColorBrush(COLOR_WINDOW));
            r = 1;
            return true;
        });
        const auto box_ = [&](int y, DWORD more) {
            return CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | more, 130, y, 520, 46, page, nullptr, GetModuleHandleW(nullptr), nullptr);
        };
        field = box_(150, 0), secret = box_(300, ES_PASSWORD);
        font = CreateFontW(-26, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendMessageW(field, WM_SETFONT, WPARAM(font), TRUE);
        SendMessageW(secret, WM_SETFONT, WPARAM(font), TRUE);
    });
    rest(.4);
    const RECT q = box(field), z = box(secret);
    // The letters begin on the left. He is where they aren't.
    const auto covered = [](const RECT &r) { return black({r.right - 240, r.top + 4, r.right - 4, r.bottom - 4}); };
    const auto type = [&](int letters) {
        for (int i = 0; i < letters && GetForegroundWindow() == page; i++)
            tap(WORD('A' + i % 26)), rest(.07);
    };
    const POINT in{q.right - 90, (q.top + q.bottom) / 2 + 10};
    glide(in.x, in.y, .4);
    rest(.2);
    click();
    rest(1.4);
    const int first = noPictures ? 0 : covered(q);
    if (!noPictures)
        expect(first > 250, "he stands on the box that is about to be written in: %d of him", first);
    notes();
    {
        Film film(L"write", .1);
        type(16);
        rest(.4);
    }
    if (!noPictures)
        expect(covered(q) < 40, "while somebody writes he has walked out of it: %d of him", covered(q));
    look(L"write-1", box(page));
    auto said = notes();
    expect(said.find("In a box") != said.npos && said.find("he does: type") != said.npos, "Windows says where the box is, and he taps along beside it");
    const double t = now();
    along(.5, [&](double u) { return SCPoint{in.x - 60 * u, double(in.y)}; });
    expect(until(2, [&] { return isNear({in.x - 60, in.y}, 160) && (noPictures || covered(q) > 250); }), "the mouse is used again, and he is back after %.1f s", now() - t);
    rest(.5);
    glide(z.right - 90, (z.top + z.bottom) / 2 + 10, .4);
    click();
    rest(1.2);
    notes();
    type(16);
    rest(.4);
    said = notes();
    expect(said.find("a password") != said.npos && said.find("he does: type") == said.npos, "he doesn't tap along to a password");
    strike(page);
    DeleteObject(font);
    notes();
}
// Use only the trial's monitor geometry and Shadow's own window. The pet may
// be off the game display long before it actually sits down on a spare one.
static void checkWatch(POINT from, const char *why) {
    if (screens.size() < 2)
        return;
    const auto distance = [&](const RECT &r) {
        return std::hypot(from.x - std::clamp(from.x, r.left, r.right), from.y - std::clamp(from.y, r.top, r.bottom));
    };
    double best = 1e20;
    for (size_t i = 1; i < screens.size(); i++)
        best = std::min(best, distance(screens[i].r));
    const auto watching = [] {
        if (!isSeen(cat()))
            return -1;
        const RECT r = box(cat());
        const POINT p{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        for (size_t i = 1; i < screens.size(); i++)
            if (PtInRect(&screens[i].r, p))
                return int(i);
        return -1;
    };
    const bool arrived = until(5, [&] { return watching() >= 0; });
    rest(1.2);
    const int at = watching();
    // Allow for the small circle the pointer makes while detection settles.
    expect(arrived && at >= 0 && distance(screens[size_t(at)].r) <= best + 180,
           "%s from %ld,%ld chose a nearby display: %s", why, from.x, from.y, at < 0 ? "none" : where(screens[size_t(at)].r).c_str());
    if (at >= 0) {
        if (screens[0].r.right - screens[0].r.left > 1500) {
            const POINT opposite = on(screens[0], from.x < screens[0].middle().x ? .8 : .2, .5);
            glide(opposite.x, opposite.y, .22);
        }
        rest(1.2);
        expect(watching() == at, "%s stays on the chosen display across foreground checks", why);
    }
}
static void gameAt(double fraction) {
    const Screen &s = screens[0];
    const POINT m = on(s, fraction, .45);
    onStage(m);
    expect(until(4, [&] { return isNear(m, 150); }), "pet ready at %ld,%ld", m.x, m.y);
    rest(.6);
    // A program that has the display to itself, doesn't let the pointer off it, and hides it
    HWND game = nullptr;
    there([&] {
        game = make(WS_EX_TOPMOST, WS_POPUP | WS_VISIBLE, s.r, L"A pretend game of the trial", [](UINT msg, WPARAM a, LPARAM, LRESULT &r) {
            if (msg == WM_SETCURSOR) {
                SetCursor(nullptr);
                r = 1;
                return true;
            }
            if (msg != WM_ERASEBKGND)
                return false;
            RECT all{0, 0, 9000, 9000};
            const HBRUSH b = CreateSolidBrush(RGB(24, 40, 52));
            FillRect(HDC(a), &all, b);
            DeleteObject(b);
            r = 1;
            return true;
        });
        SetForegroundWindow(game);
        confineToGame(s);
    });
    if (!until(2, [&] { return GetForegroundWindow() == game; }))
        throw Stopped{"the practice game lost focus"};
    const double t = now();
    const bool off = until(9, [&] {
        const RECT r = box(cat());
        const POINT c{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        const double u = now() - t;
        point(m.x + 90 * std::sin(u * 3), m.y + 60 * std::cos(u * 2));
        return !isSeen(cat()) || !PtInRect(&s.r, c);
    });
    expect(off, "a game comes up, and after %.1f s he is off its display", now() - t);
    undressed("in a game");
    checkWatch(m, "game");
    if (screens.size() > 1 && !noPictures) {
        const RECT r = box(cat());
        expect(isSeen(cat()), "he watches from %s", where(r).c_str());
        look(L"watching", around({(r.left + r.right) / 2, (r.top + r.bottom) / 2}, 420, 320));
        Pace pace("him watching", {(r.left + r.right) / 2, std::min((r.top + r.bottom) / 2, r.bottom - 60)});
        rest(3);
    }
    there([&] { ClipCursor(nullptr); });
    strike(game);
    onStage(m);
    const double u = now();
    const bool back = until(8, [&] { return isNear(m, 160); });
    expect(back, "the game is over, and he is back after %.1f s", now() - u);
    rest(.4);
    dressed();
    notes();
    // And one with a cursor of its own
    HWND own = nullptr;
    HCURSOR cross = nullptr;
    const POINT c{std::clamp(m.x, s.r.left + 450, std::max(s.r.left + 450, s.r.right - 450)), m.y};
    const POINT a{c.x - 450, c.y - 300};
    there([&] {
        vector<BYTE> mask(32 * 4, 0xff), colour(32 * 4, 0);
        for (int i = 4; i < 28; i++)
            mask[size_t(i) * 4 + 1] &= 0xfe, mask[size_t(i) * 4 + 2] &= 0x7f;
        cross = CreateCursor(GetModuleHandleW(nullptr), 15, 15, 32, 32, mask.data(), colour.data());
        own = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER | WS_VISIBLE, {a.x, a.y, a.x + 900, a.y + 600}, L"Trial", [&](UINT msg, WPARAM b, LPARAM, LRESULT &r) {
            if (msg == WM_SETCURSOR) {
                SetCursor(cross);
                r = 1;
                return true;
            }
            if (msg != WM_ERASEBKGND)
                return false;
            RECT all{0, 0, 4000, 4000};
            FillRect(HDC(b), &all, GetSysColorBrush(COLOR_WINDOW));
            r = 1;
            return true;
        });
        SetForegroundWindow(own);
    });
    if (!until(2, [&] { return GetForegroundWindow() == own; }))
        throw Stopped{"the practice cursor window lost focus"};
    glide(c.x, c.y, .3);
    const double v = now();
    const bool gone = until(8, [&] {
        const double z = now() - v;
        point(c.x + 70 * std::sin(z * 3), c.y + 45 * std::cos(z * 2));
        const RECT r = box(cat());
        return !isSeen(cat()) || !PtInRect(&s.r, POINT{(r.left + r.right) / 2, (r.top + r.bottom) / 2});
    });
    expect(gone, "a program with a cursor of its own comes up, and after %.1f s he has made way", now() - v);
    say("the pointer there is %s", words(pointer()).c_str());
    checkWatch(c, "custom cursor");
    strike(own);
    there([&] { DestroyCursor(cross); });
    onStage(on(s, .3, .5));
    const double y = now();
    const POINT h = on(s, .3, .5);
    until(12, [&] {
        const double z = now() - y;
        point(h.x + 60 * std::sin(z * 3), h.y + 40 * std::cos(z * 2));
        return isNear(h, 220);
    });
    expect(isNear(h, 220), "it has gone, and he is back after %.1f s", now() - y);
    rest(.4);
    dressed();
    notes();
}
static void games() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    gameAt(.23);
    if (screens.size() >= 3)
        gameAt(.77);
}
static void startMenu() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    onStage(on(s, .5, .5));
    rest(.4);
    tap(VK_LWIN);
    rest(1.3);
    const HWND f = GetForegroundWindow();
    say("the Start menu: in front is %s at %s, he is %s it", nameOf(f).c_str(), where(box(f)).c_str(), isAbove(cat(), f) ? "above" : "under");
    along(.6, [&](double u) { return SCPoint{mix(s.middle().x, s.middle().x + 150, u), mix(s.middle().y, s.r.bottom - 260, u)}; });
    rest(.4);
    expect(pointer().isHim(), "he is in the picture of the pointer: %s", words(pointer()).c_str());
    {
        Load load(shadows());
        rest(2);
        load.tell("behind the Start menu");
    }
    tap(VK_ESCAPE);
    rest(.7);
    if (GetForegroundWindow() == f) {
        tap(VK_LWIN);
        rest(.7);
    }
    say("in front is %s again", nameOf(GetForegroundWindow()).c_str());
    onStage(on(s, .5, .5));
    expect(isAbove(cat(), s.cloth), "and he is on top of what is left");
    notes();
}
/// Which of Windows' own things lie above him, and how much of him is left to see there. Only
/// numbers are written down.
static void above() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    onStage(on(s, .25, .75));
    rest(1.6);
    say("he is in layer %lu, our cloth in %lu, the taskbar in %lu", bandOf(cat()), bandOf(s.cloth), bandOf(FindWindowW(L"Shell_TrayWnd", nullptr)));
    const int all = black(box(cat()));
    say("on the cloth there is %d of him to see", all);
    struct Way {
        const char *name;
        WORD key, with;
    };
    for (const Way &w : {Way{"the Start menu", VK_LWIN, 0}, Way{"the quick settings", 'A', VK_LWIN}, Way{"the messages", 'N', VK_LWIN}, Way{"the search", 'S', VK_LWIN}, Way{"all windows", VK_TAB, VK_LWIN}}) {
        vector<HWND> old;
        for (HWND x = FindWindowExW(nullptr, nullptr, nullptr, nullptr); x; x = FindWindowExW(nullptr, x, nullptr, nullptr))
            if (isSeen(x))
                old.push_back(x);
        tap(w.key, w.with);
        rest(1.3);
        HWND most = nullptr;
        for (HWND x = FindWindowExW(nullptr, nullptr, nullptr, nullptr); x; x = FindWindowExW(nullptr, x, nullptr, nullptr)) {
            const RECT r = box(x);
            if (!isSeen(x) || std::find(old.begin(), old.end(), x) != old.end() || r.right - r.left < 60 || r.bottom - r.top < 60)
                continue;
            say("%s: %s at %s in layer %lu", w.name, nameOf(x).c_str(), where(r).c_str(), bandOf(x));
            if (!most || bandOf(x) > bandOf(most))
                most = x;
        }
        if (!most) {
            say("%s: nothing came up", w.name);
            continue;
        }
        RECT r = box(most), both{};
        IntersectRect(&both, &r, &s.r);
        // Some of these windows are higher than what can be seen of them, which is at the bottom.
        const POINT c{(both.left + both.right) / 2, both.bottom - (both.bottom - both.top < 1000 ? (both.bottom - both.top) / 3 : 160)};
        glide(c.x, c.y, .4);
        rest(1.2);
        DWORD flags = 0;
        const Look l = pointer(&flags);
        const RECT h = box(cat());
        say("%s: with the pointer on it there is %d of him to see (%.0f%%), he is at %s, the pointer is %s", w.name, black(h), 100. * black(h) / std::max(1, all), where(h).c_str(), words(l).c_str());
        const HWND under = GetAncestor(WindowFromPoint(c), GA_ROOT);
        say("%s: what lies under the pointer is %s in layer %lu", w.name, nameOf(under).c_str(), bandOf(under));
        if (bandOf(under) > 1)
            expect(l.isHim() && flags == CURSOR_SHOWING, "%s: all of him is to be seen there, in the pointer", w.name);
        else
            expect(black(h) > all / 6, "%s: he is on the cloth beside it", w.name);
        tap(VK_ESCAPE);
        rest(.6);
        if (isSeen(most))
            tap(w.key, w.with), rest(.6);
        onStage(on(s, .25, .75));
        rest(.4);
    }
    notes();
}
/// Over the Start menu, where he is a part of the pointer: running about, clicking nothing.
static void riding() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    onStage(on(s, .5, .4));
    rest(.6);
    const auto all = shadows();
    say("he holds %s", holdings(all).c_str());
    tap(VK_LWIN);
    HWND menu = nullptr;
    until(3, [&] { return isSeen(menu = GetForegroundWindow()) && bandOf(menu) > 1; });
    rest(.7);
    if (!expect(bandOf(menu) > 1, "the Start menu is open"))
        return;
    const RECT r = box(menu);
    const POINT m{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    const auto path = [&](double u) { return SCPoint{m.x + 300 * std::sin(2 * pi * 2 * u), m.y + 260 * std::sin(2 * pi * 3 * u)}; };
    {
        Portraits film(L"in-the-pointer", .1);
        glide(m.x, m.y, .5);
        rest(.5);
        along(2.4, path);
        rest(.6);
    }
    Pace pace("him in the pointer", m);
    rest(.3);
    const int first = pace.pointers();
    {
        Load load(all);
        const double t = now();
        along(4, path);
        const double each = (pace.pointers() - first) / (now() - t);
        expect(each > 55, "the pointer gets %.0f new pictures a second, %d wide", each, pace.pointerSide());
        load.tell("while he runs in the pointer");
    }
    pace.tellPointers();
    rest(1.5);
    expect(pointer().isHim(), "and he is in it when he stands still: %s", words(pointer()).c_str());
    say("he holds %s", holdings(all).c_str());
    const double t = now();
    tap(VK_ESCAPE);
    until(2, [&] { return GetForegroundWindow() != menu; });
    if (GetForegroundWindow() == menu)
        tap(VK_LWIN);
    expect(until(2, [] { return isSeen(cat()) && pointer().isDot() && !pointer().isHim(); }), "the menu closes, and he is on the desktop again after %.0f ms", 1000 * (now() - t));
    onStage(on(s, .5, .4));
    dressed();
    notes();
}
/// Can the pointer have a new picture for every refresh? A bar that turns, 128 pixels wide.
static void turning() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    run(L"--quit");
    until(3, [] { return shadows().empty(); });
    started = false;
    const Screen &s = screens[0];
    const POINT m = on(s, .3, .5);
    onStage(m);
    const auto bar = [](double a, int side) {
        BITMAPV5HEADER h{};
        h.bV5Size = sizeof h, h.bV5Width = side, h.bV5Height = -side, h.bV5Planes = 1, h.bV5BitCount = 32, h.bV5Compression = BI_BITFIELDS;
        h.bV5RedMask = 0xff0000, h.bV5GreenMask = 0xff00, h.bV5BlueMask = 0xff, h.bV5AlphaMask = 0xff000000;
        void *bits = nullptr;
        const HDC dc = GetDC(nullptr);
        const HBITMAP colour = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO *>(&h), DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, dc);
        auto *p = static_cast<uint32_t *>(bits);
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side; x++) {
                const double u = x - side / 2., v = y - side / 2.;
                p[y * side + x] = std::abs(u * std::sin(a) - v * std::cos(a)) < 6 && std::hypot(u, v) < side * .48 ? 0xff202020u : 0u;
            }
        vector<uint8_t> none(size_t((side + 15) / 16 * 2) * side, 0xff);
        const HBITMAP mask = CreateBitmap(side, side, 1, 1, none.data());
        ICONINFO i{FALSE, DWORD(side / 2), DWORD(side / 2), mask, colour};
        const HCURSOR c = CreateIconIndirect(&i);
        DeleteObject(mask);
        DeleteObject(colour);
        return c;
    };
    for (const int side : {128, 256})
        for (const int rate : {60, 240})
            for (const bool moves : {false, true}) {
                Pace pace("the pointer", m);
                rest(.3);
                const int before_ = pace.pointers();
                double spent = 0, worst = 0;
                int n = 0;
                const double t0 = now();
                while (now() - t0 < 1.2) {
                    const double t = now();
                    if (!SetSystemCursor(bar(t * 5, side), 32512)) {
                        say("refused: %lu", GetLastError());
                        break;
                    }
                    n++;
                    spent += now() - t, worst = std::max(worst, now() - t);
                    if (moves)
                        point(m.x + 300 * std::sin((t - t0) * 6), m.y + 200 * std::sin((t - t0) * 9));
                    const double due = t0 + double(n) / rate;
                    if (due > now())
                        rest(due - now());
                }
                rest(.1);
                say("%d wide, %3d times a second, the mouse %s: %d set, %d reached the display (%d wide), %.2f ms each, %.1f ms at most", side, rate, moves ? "moves" : "rests", n,
                    pace.pointers() - before_, pace.pointerSide(), 1000 * spent / std::max(1, n), 1000 * worst);
            }
    SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);
    undressed("afterwards");
}
static void loads() {
    begin();
    PostMessageW(window(), WM_CLOSE, 0, 0);
    const Screen &s = screens[0];
    const POINT m = on(s, .5, .5);
    onStage(m);
    const auto all = shadows();
    {
        Load load(all);
        along(6, [&](double u) { return SCPoint{m.x + 900 * std::sin(2 * pi * 2 * u), m.y + 300 * std::sin(2 * pi * 4 * u)}; });
        load.tell("while he runs all the time");
    }
    rest(.6);
    {
        Load load(all);
        rest(5);
        load.tell("while he sits");
    }
    {
        Load load(all);
        rest(9);
        load.tell("later");
    }
    notes();
}
/// A minute of everything, on all displays and on the Start menu. His memory must come to rest.
static void lasting() {
    if (shadows().empty()) {
        run(L"--log --quiet");
        started = until(6, [] { return app() && arrow().isDot(); });
        rest(1);
    }
    DWORD main = 0;
    GetWindowThreadProcessId(app(), &main);
    const vector<DWORD> all{main};
    vector<double> asked, used;
    std::string list;
    say("he begins with %.0f MB: %s", memoryOf(all), piecesOf(main).c_str());
    {
        Watcher watcher(all);
        for (int round = 0; round < 12; round++) {
            const Screen &s = screens[size_t(round) % screens.size()];
            const POINT m = on(s, .5, .5);
            const double w = (s.r.right - s.r.left) * .3, h = (s.r.bottom - s.r.top) * .3;
            watcher.during = "on his way to another display";
            onStage(m);
            watcher.during = "running";
            along(2.6, [&](double u) { return SCPoint{m.x + w * std::sin(2 * pi * 2 * u), m.y + h * std::sin(2 * pi * 3 * u)}; });
            watcher.during = "clicking and gone at once";
            click();
            glide(mix(s.r.left, s.r.right, .9), mix(s.r.top, s.r.bottom, .1), .16);
            glide(mix(s.r.left, s.r.right, .1), mix(s.r.top, s.r.bottom, .9), .3);
            click();
            watcher.during = "rolling";
            for (int i = 0; i < 6; i++)
                wheel(-1), rest(.04);
            rest(.3);
            if (round % 3 == 2) {
                const POINT c = on(screens[0], .5, .85);
                watcher.during = "on his way to the Start menu";
                glide(c.x, c.y, .2);
                rest(.2);
                watcher.during = "waiting for the Start menu";
                tap(VK_LWIN);
                rest(.7);
                watcher.during = "in the pointer";
                along(.8, [&](double u) { return SCPoint{c.x + 200 * std::sin(2 * pi * u), double(c.y)}; });
                watcher.during = "leaving the Start menu";
                tap(VK_ESCAPE);
                rest(.4);
            }
            double set = 0;
            asked.push_back(memoryOf(all, &set)), used.push_back(set);
            char one[40];
            std::snprintf(one, sizeof one, " %.0f/%.0f", asked.back(), set);
            list += one;
        }
        say("his memory round after round, asked for and in use, in MB:%s. At most %.0f and %.0f", list.c_str(), watcher.most, watcher.mostUsed);
    }
    say("he holds %s", holdings(all).c_str());
    // The driver takes and gives back as it likes. So it is the least of each half that counts.
    const auto least = [&](size_t n) { return *std::min_element(used.begin() + long(n * used.size() / 2), used.begin() + long((n + 1) * used.size() / 2)); };
    expect(least(1) - least(0) < 6, "at the least he used %.1f and then %.1f MB", least(0), least(1));
    notes();
}
/// Whatever happens to him, the arrow comes back.
static void endings() {
    begin();
    const auto main = [] {
        DWORD p = 0;
        GetWindowThreadProcessId(app(), &p);
        return p;
    };
    const auto again = [&] {
        until(3, [] { return shadows().empty(); });
        run(L"--log --quiet");
        until(6, [] { return app() && arrow().isDot(); });
        rest(.5);
        return expect(arrow().isDot(), "started again without a window");
    };
    const auto end = [](DWORD p) { endTrialCopy(p); };
    notes();
    end(main());
    undressed("he is ended the hard way:");
    expect(until(2, [] { return shadows().empty(); }), "and nothing of him is left");
    if (!again())
        return;
    // The whole family at once, as in the Task Manager: the one that watches first, then him
    auto all = family(main());
    say("%zu of his %zu processes belong to him in Windows' eyes", all.size(), shadows().size());
    for (size_t i = all.size(); i-- > 0;)
        end(all[i]);
    undressed("all of them are ended, the guard first:");
    until(2, [] { return shadows().empty(); });
    if (arrow().print != before.print)
        run(L"--restore"), rest(.6);
    if (!again())
        return;
    all = family(main());
    for (const DWORD p : all)
        end(p);
    undressed("all of them are ended, the guard last:");
    until(2, [] { return shadows().empty(); });
    if (arrow().print != before.print)
        run(L"--restore"), rest(.6);
    if (!again())
        return;
    run(L"--quit");
    undressed("he is asked to go:");
    expect(until(3, [] { return shadows().empty(); }), "and nothing of him is left");
    started = false;
    notes();
}

/// If anything of this gets stuck, it still doesn't stay in the way.
static DWORD WINAPI watchdog(void *) {
    for (double seen = 0;; Sleep(200)) {
        if (somebody && seen == 0)
            seen = now();
        if (now() < limit + 25 && (seen == 0 || now() < seen + 9))
            continue;
        letGo();
        ClipCursor(nullptr);
        for (const DWORD p : shadows())
            endTrialCopy(p);
        SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);
        Kept::restore();
        say("STUCK, and ended the hard way");
        ExitProcess(9);
    }
}
int wmain(int argc, wchar_t **argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc < 3)
        return 2;
    wchar_t absolute[32768];
    const DWORD length = GetFullPathNameW(argv[1], DWORD(std::size(absolute)), absolute, nullptr);
    if (!length || length >= std::size(absolute))
        return 2;
    program = absolute, folder = wstring(argv[2]) + L"\\";
    CreateDirectoryW(argv[2], nullptr);
    report = _wfopen((folder + L"trial.txt").c_str(), L"w");
    const std::pair<const wchar_t *, void (*)()> chapters[] = {{L"window", windowed}, {L"panel", byTheClock}, {L"run", running},   {L"play", playing},
                                                               {L"drag", dragging},   {L"menu", menus},       {L"pop", balloon}, {L"cats", allCats}, {L"dogs", allDogs}, {L"few", aFew}, {L"all", everyone}, {L"looks", looks}, {L"petted", petted}, {L"clothed", clothed}, {L"created", created}, {L"puppy", puppy}, {L"costume", costume}, {L"families", newFamilies}, {L"precision", precision}, {L"borders", borders}, {L"sight", sight}, {L"dot", dotted}, {L"fetch", fetching}, {L"pages", leafing}, {L"write", writing},
                                                               {L"game", games},      {L"start", startMenu},  {L"above", above}, {L"ride", riding},
                                                               {L"load", loads},      {L"end", endings}, {L"last", lasting}, {L"turn", turning}};
    double wanted = 60, within = 420, most = 300;
    bool alone = false;
    vector<void (*)()> todo;
    for (int i = 3; i < argc; i++) {
        const wstring w = argv[i], what = w.substr(0, w.find(L':')), rest_ = w.size() > what.size() ? w.substr(what.size() + 1) : L"";
        if (what == L"rest") wanted = _wtof(rest_.c_str());
        else if (what == L"within") within = _wtof(rest_.c_str());
        else if (what == L"most") most = _wtof(rest_.c_str());
        else if (what == L"glass") glass.push_back(narrow(rest_));
        else if (what == L"alone") alone = externalWatch = true;
        else if (what == L"no-pictures") noPictures = true;
        else
            for (const auto &c : chapters)
                if (what == c.first)
                    todo.push_back(c.second);
    }
    if (noPictures && todo.empty()) {
        say("name a chapter that does not require screen pixels");
        return 2;
    }
    if (todo.empty())
        for (const auto &c : chapters)
            if (c.second != turning && c.second != lasting && c.second != aFew && c.second != everyone) // an experiment, one that takes a minute, and what is tried in parts
                todo.push_back(c.second);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    timeBeginPeriod(1);

    // Not while somebody works, plays or watches something.
    const auto full = [] {
        QUERY_USER_NOTIFICATION_STATE q = QUNS_ACCEPTS_NOTIFICATIONS;
        return FAILED(SHQueryUserNotificationState(&q)) || q == QUNS_RUNNING_D3D_FULL_SCREEN || q == QUNS_BUSY ||
               q == QUNS_PRESENTATION_MODE || q == QUNS_NOT_PRESENT;
    };
    for (const double t = now(); !alone && (idle() < wanted || full()); Sleep(500))
        if (now() - t > within) {
            say("not tried: %s", full() ? "something fills the whole display" : "somebody is using this PC");
            return 3;
        }
    if (!shadows(true).empty() || app()) {
        say("not tried: Shadow is running already");
        return 4;
    }
    const HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    const auto startWorker = [&](LPTHREAD_START_ROUTINE routine, bool wait) {
        const HANDLE h = CreateThread(nullptr, 0, routine, ready, 0, nullptr);
        if (!h)
            return false;
        CloseHandle(h);
        return !wait || WaitForSingleObject(ready, 3000) == WAIT_OBJECT_0;
    };
    if (!ready || (!alone && (!startWorker(watch, true) || !watchingInput)) ||
        !startWorker(backstage, true) || !stagehand || (!alone && (somebody || idle() < wanted || full()))) {
        say("not tried: the desktop or input monitor is not ready");
        return 3;
    }
    limit = now() + most;
    if (!startWorker(watchdog, false))
        return 3;
    CloseHandle(ready);
    if (externalWatch && GetFileAttributesW((folder + L"stop.now").c_str()) != INVALID_FILE_ATTRIBUTES)
        return 3;
    before = arrow();
    const HWND front = GetForegroundWindow();
    POINT place{};
    GetCursorPos(&place);
    findScreens();
    if (screens.empty() || somebody)
        return 3;
    for (const auto &s : screens)
        say("display %s, %d Hz%s", where(s.r).c_str(), s.hertz, s.first ? ", the main one" : "");
    say("the arrow of this PC: %s", words(before).c_str());
    int code = 0;
    {
        const Kept kept;
        if (kept.good) {
            try {
                spread();
                rest(.3);
                for (const auto chapter : todo)
                    chapter();
            } catch (const Stopped &s) {
                say("STOPPED: %s", s.why);
                code = somebody ? 3 : 5;
            }
        } else {
            say("not tried: his settings can't be put aside");
            code = 6;
        }
        // Everything as it was, and the way free first
        letGo();
        ClipCursor(nullptr);
        if (somebody)
            fold();
        if (!shadows().empty()) {
            run(L"--quit");
            for (int i = 0; i < 300 && !shadows().empty(); i++)
                Sleep(10);
            for (const DWORD p : shadows())
                if (endTrialCopy(p))
                    say("he had to be stopped"), Sleep(400);
        }
        if (arrow().print != before.print) {
            expect(false, "the arrow isn't back at the end");
            SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);
        }
    }
    notes();
    if (!somebody)
        SetCursorPos(place.x, place.y);
    fold();
    if (front && IsWindow(front) && !somebody)
        SetForegroundWindow(front);
    say("%d right, %d wrong%s", trial::right, trial::wrong, code ? ", and not everything was tried" : "");
    if (report)
        std::fclose(report);
    timeEndPeriod(1);
    ExitProcess(UINT(code ? code : trial::wrong ? 1 : 0));
}
