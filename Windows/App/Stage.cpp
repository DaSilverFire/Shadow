#include "Stage.hpp"
#include "Pointer.hpp"
#include <dwmapi.h>

namespace win {
bool Stage::offstage = false;
int Stage::refuse = 0;

// ---- A window one can see through ------------------------------------------------------------------
Glass::Glass(Studio &s, const wchar_t *kind) : studio(s) {
    WNDCLASSW c{};
    c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == WM_NCHITTEST)
            return HTTRANSPARENT;
        if (m == WM_MOUSEACTIVATE)
            return MA_NOACTIVATE;
        return DefWindowProcW(w, m, a, b);
    };
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = kind;
    RegisterClassW(&c);
    window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"Shadow",
                             WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
}
Glass::~Glass() {
    if (memory) {
        SelectObject(memory, before);
        DeleteDC(memory);
    }
    if (bitmap)
        DeleteObject(bitmap);
    if (window)
        DestroyWindow(window);
}
bool Glass::prepare(Size s) {
    // Sizes come in steps, so a change of size doesn't mean new surfaces each time.
    const Size steps{(s.wide + 63) / 64 * 64, (s.high + 63) / 64 * 64};
    if (canvas && size.wide >= s.wide && size.high >= s.high && size.wide <= steps.wide * 2 + 128)
        return true;
    if (memory)
        SelectObject(memory, before);
    if (bitmap)
        DeleteObject(bitmap);
    bitmap = nullptr;
    canvas = studio.canvas(steps);
    if (!canvas)
        return false;
    size = steps;
    if (!memory)
        memory = CreateCompatibleDC(nullptr);
    BITMAPINFO b{};
    b.bmiHeader.biSize = sizeof b.bmiHeader;
    b.bmiHeader.biWidth = size.wide, b.bmiHeader.biHeight = -size.high; // top row first
    b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32;
    void *raw = nullptr;
    bitmap = CreateDIBSection(memory, &b, DIB_RGB_COLORS, &raw, nullptr, 0);
    bits = static_cast<uint8_t *>(raw);
    if (!bitmap)
        return false;
    before = SelectObject(memory, bitmap);
    return true;
}
bool Glass::fetch(Size need, POINT corner) {
    if (!studio.read(*canvas, need, bits, size_t(size.wide) * 4))
        return false;
    GdiFlush();
    used = need, at = corner;
    return true;
}
bool Glass::put(double opacity) {
    return part(*this, {at.x, at.y, at.x + used.wide, at.y + used.high}, 0, opacity);
}
bool Glass::part(const Glass &source, const RECT &viewport, LONG shift, double opacity) {
    const POINT start{source.at.x, source.at.y + shift};
    const RECT full{start.x, start.y, start.x + source.used.wide, start.y + source.used.high};
    RECT area{};
    if (!IntersectRect(&area, &full, &viewport)) {
        hide();
        return true;
    }
    if (Stage::offstage)
        return shown = true;
    POINT to{area.left, area.top}, from{area.left - start.x, area.top - start.y};
    SIZE extent{area.right - area.left, area.bottom - area.top};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, BYTE(std::lround(255 * std::clamp(opacity, 0., 1.))), AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(window, nullptr, &to, &extent, source.memory, &from, 0, &blend, ULW_ALPHA)) {
        note("can't be shown: %lu", GetLastError());
        return false;
    }
    if (!shown) {
        shown = true;
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    }
    return true;
}
void Glass::hide() {
    if (!shown)
        return;
    shown = false;
    ShowWindow(window, SW_HIDE);
}

// ---- Him ----------------------------------------------------------------------------------------------
Stage::Stage(Studio &s) : studio(s), marks(s), him(s, L"ShadowOnDesktop") {}
bool Stage::protectedArea(RECT r) const {
    for (const auto &s : protectedScreens) {
        RECT shared{};
        if (IntersectRect(&shared, &r, &s))
            return true;
    }
    return false;
}
void Stage::protect(const vector<Display> &displays, const std::set<int> &blocked) {
    vector<RECT> screens;
    for (int i : blocked)
        if (i >= 0 && i < int(displays.size())) {
            const auto &b = displays[i].limits;
            screens.push_back(
                {LONG(b.left), LONG(b.top), LONG(b.left + b.width), LONG(b.top + b.height)});
        }
    if (screens.size() == protectedScreens.size() &&
        std::equal(screens.begin(), screens.end(), protectedScreens.begin(),
                   [](auto &a, auto &b) { return EqualRect(&a, &b); }))
        return;
    protectedScreens = std::move(screens);
    hide();
    unmark();
}
void Stage::unmark() {
    if (markerGlass)
        markerGlass->hide();
}
void Stage::marker(const Cat &cat, const GameSight &style, HWND game, const vector<Display> &displays) {
    RECT client{};
    if (!game || game != GetForegroundWindow() || !IsWindowVisible(game) || IsIconic(game) || !GetClientRect(game, &client))
        return unmark();
    MapWindowPoints(game, nullptr, reinterpret_cast<POINT *>(&client), 2);
    const auto aim = style.target(client, displays);
    if (!aim || protectedArea(aim->viewport))
        return unmark();
    if (!markerGlass)
        markerGlass = std::make_unique<Glass>(studio, L"ShadowGameSight");
    auto &g = *markerGlass;
    const auto picture = artwork.picture(studio, cat, style, aim->scale);
    if (!picture || !g.window)
        return unmark();
    const bool fresh = picture.get() != lastStill;
    if (!fresh && g.shown && EqualRect(&lastGame, &aim->viewport) && lastAim.x == aim->point.x && lastAim.y == aim->point.y && lastOpacity == style.opacity)
        return;
    if (fresh) {
        if (!g.prepare(picture->size))
            return unmark();
        g.canvas = picture;
        if (!g.fetch(picture->size, {}))
            return unmark();
        lastStill = picture.get();
    }
    lastGame = aim->viewport, lastAim = aim->point, lastOpacity = style.opacity;
    g.at = {lastAim.x - g.used.wide / 2, lastAim.y - g.used.high / 2};
    if (game != GetForegroundWindow() || !g.part(g, lastGame, 0, lastOpacity / 100))
        unmark();
}
bool Stage::show(const Cat &cat, const SCPortrait &p, const SCOutput &f, double scale, const SCDisplay &display,
                 bool aside, bool confined, double repeatY, const Wander::Frame *adventure, int artTool) {
    drawn = false;
    if (!protectedScreens.empty()) {
        // A trailing paw or tail must not cross the monitor seam either.
        confined = true;
        if (protectedArea({LONG(display.left), LONG(display.top), LONG(display.left + display.width),
                           LONG(display.top + display.height)})) {
            hide();
            return true;
        }
    }
    if (!him.window || p.boneCount <= 0 || (refuse > 0 && refuse--))
        return false;
    // He himself, with ears, tail, a hop and the little signs over his head.
    const double tile = p.span * 4.76;
    double left = f.anchor.x - .64 * tile, top = f.anchor.y - .88 * tile, right = f.anchor.x + .64 * tile, bottom = f.anchor.y + .42 * tile;
    if (adventure) {
        const auto &a = *adventure;
        if (a.underground()) {
            left = std::min(left, a.anchor.x - 1.18 * a.size);
            right = std::max(right, a.anchor.x + 1.18 * a.size);
            top = std::min(top, a.anchor.y - 1.45 * a.size);
            bottom = std::max(bottom, a.anchor.y + .96 * a.size);
        }
        if (a.play > 0) {
            const double extra = (a.item == SCRoamBubbles ? 1.01
                                  : a.item == SCRoamBox   ? .88
                                                          : .72) *
                                 a.size;
            left = std::min(left, a.toy.x - extra);
            right = std::max(right, a.toy.x + extra);
            top = std::min(top, a.toy.y - extra);
            bottom = std::max(bottom, a.toy.y + extra + a.arc);
        }
    }
    const double unit = f.tile / sc_tile_for_size(108);
    // The ring around a click is in his picture, too. But he may have run away from it since, and
    // a picture that reaches back to it could be as wide as the display.
    uint32_t with = 0, behind = 0;
    for (int n = 0; n < SCRingCount; n++) {
        const auto &r = f.rings[n];
        if (r.age < 0)
            continue;
        const double k = unit * r.reach, l = std::min(left, r.at.x - 48 * k), h = std::max(right, r.at.x + 48 * k), t = std::min(top, r.at.y - 30 * k),
                     b = std::max(bottom, r.at.y + 30 * k);
        if (h - l > 2.4 * tile || b - t > 2.4 * tile) {
            behind |= 1u << n;
            continue;
        }
        with |= 1u << n;
        left = l, right = h, top = t, bottom = b;
    }
    const bool aloud = f.speech > .01 && !aside; // there is no room for it on a pointer
    D2D1_RECT_F words{};
    if (aloud) {
        words = marks.bubbleAt(f, {}, scale, {float(display.left), float(display.top), float(display.left + display.width), float(display.top + display.height)});
        left = std::min(left, double(words.left) - 6 * scale), right = std::max(right, double(words.right) + 6 * scale);
        top = std::min(top, double(words.top) - 6 * scale), bottom = std::max(bottom, double(words.bottom) + 6 * scale);
    }
    if (dreams.active()) {
        const auto b = dreams.bounds();
        left = std::min(left, b.left), right = std::max(right, b.left + b.width);
        top = std::min(top, b.top), bottom = std::max(bottom, b.top + b.height);
    }
    const POINT corner{LONG(std::floor(left)), LONG(std::floor(top))};
    const Size need{int(std::ceil(right)) - int(corner.x) + 1, int(std::ceil(bottom)) - int(corner.y) + 1};
    if (need.wide > 4000 || need.high > 4000 || !him.prepare(need))
        return false;
    leaveBehind(f, scale, unit, behind);
    const Place place{double(corner.x), double(corner.y)};
    studio.clear(*him.canvas);
    auto *pen = studio.pen();
    const auto root = place(f.anchor);
    if (p.desk > 0 || with) {
        pen->SetTarget(him.canvas->page.get());
        pen->BeginDraw();
        marks.keyboard(p, root, scale);
        marks.rings(f, place, scale, with);
        pen->EndDraw();
        pen->SetTarget(nullptr);
    }
    if (!chase.active())
        runners.clear();
    const bool split = chase.active() && runners.draw(studio, *him.canvas, cat, p, root, chase);
    if (adventure && (adventure->underground() || adventure->play > 0 || adventure->move == Wander::Jump)) {
        if (!paints)
            paints = std::make_unique<Ui>(studio);
        paints->begin(*him.canvas, 1, adventure->age, {});
        const bool ok = drawWander(*paints, cat, p, *adventure, {root.x, root.y}, {0, 0, double(need.wide), double(need.high)});
        if (!paints->end() || !ok)
            return false;
    } else if (!split && !studio.draw(cat, p, *him.canvas, root.x, root.y, true, true, nullptr, true,
                                     adventure || aside ? SCArtNone : artTool))
        return false;
    if (aloud || dreams.active()) {
        pen->SetTarget(him.canvas->page.get());
        pen->BeginDraw();
        dreams.draw(studio, place);
        if (aloud)
            marks.bubble(f, {words.left - float(corner.x), words.top - float(corner.y), words.right - float(corner.x), words.bottom - float(corner.y)}, cat.movement());
        pen->EndDraw();
        pen->SetTarget(nullptr);
    }
    if (!him.fetch(need, corner))
        return false;
    drawn = true;
    // A vertical wrap must never spill onto a screen above or below this one. Both windows read
    // the same bitmap, so there is no second pose, draw, or GPU readback.
    if (wrap && (!confined || !repeatY || aside))
        wrap->hide();
    if (aside || !confined)
        return aside || him.put(f.opacity);
    const RECT viewport{LONG(display.left), LONG(display.top), LONG(display.left + display.width), LONG(display.top + display.height)};
    if (repeatY) {
        if (!wrap)
            wrap = std::make_unique<Glass>(studio, L"ShadowWrap");
        if (!wrap->part(him, viewport, std::lround(repeatY), f.opacity))
            return false;
    }
    return him.part(him, viewport, 0, f.opacity);
}
/// Rings that go on spreading where he was. Each has a small window for that half second.
void Stage::leaveBehind(const SCOutput &f, double scale, double unit, uint32_t which) {
    for (int n = 0; n < SCRingCount; n++) {
        auto &g = rings[size_t(n)];
        if (!(which >> n & 1)) {
            if (g)
                g->hide();
            continue;
        }
        if (!g)
            g = std::make_unique<Glass>(studio, L"ShadowRing");
        const auto &r = f.rings[n];
        const double k = unit * r.reach;
        const POINT corner{LONG(std::floor(r.at.x - 48 * k)), LONG(std::floor(r.at.y - 30 * k))};
        const Size need{int(std::ceil(96 * k)) + 2, int(std::ceil(60 * k)) + 2};
        if (protectedArea({corner.x, corner.y, corner.x + need.wide, corner.y + need.high})) {
            g->hide();
            continue;
        }
        if (need.wide > 2000 || !g->window || !g->prepare(need))
            continue;
        studio.clear(*g->canvas);
        auto *pen = studio.pen();
        pen->SetTarget(g->canvas->page.get());
        pen->BeginDraw();
        marks.rings(f, {double(corner.x), double(corner.y)}, scale, 1u << n);
        pen->EndDraw();
        pen->SetTarget(nullptr);
        if (g->fetch(need, corner))
            g->put(1);
    }
}
void Stage::raise() {
    if (!him.shown || offstage)
        return;
    // Menus and tooltips are made on top of everything, and that includes him.
    const RECT mine{him.at.x, him.at.y, him.at.x + him.used.wide, him.at.y + him.used.high};
    HWND over = nullptr;
    for (HWND w = GetWindow(him.window, GW_HWNDPREV); w && !over; w = GetWindow(w, GW_HWNDPREV)) {
        RECT box{}, both{};
        DWORD cloaked = 0;
        if ((!accents || w != accents->window) && IsWindowVisible(w) && GetWindowRect(w, &box) && IntersectRect(&both, &box, &mine) &&
            !(SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked))
            over = w;
    }
    if (!over) {
        above = nullptr;
        return;
    }
    // At once, or he would blink. But one that insists on being higher gets its way before long.
    const double t = now();
    if (over != above)
        above = over, since = t;
    const double every = t - since < .1 ? 0 : t - since < 1.5 ? .05 : 2;
    if (t - tried < every)
        return;
    tried = t;
    SetWindowPos(him.window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING);
}
// The hardware cursor is always the click target. This cached, transparent
// layer follows its hot spot when the system gives us an ordinary arrow
// on a caption or the app owns a tool such as zoom, grab or split.
void Stage::clearGrip() {
    if (gripGlass)
        gripGlass->hide();
    gripDpi = 0;
}
void Stage::showGrip(ArrowHint hint, POINT p, UINT dpi, const DotStyle &style) {
    if (hint.shape == Arrow::None) {
        clearGrip();
        return;
    }
    if (!gripGlass)
        gripGlass = std::make_unique<Glass>(studio, L"ShadowGrip");
    auto &glass = *gripGlass;
    if (!glass.window)
        return;
    const bool rebuild = grip != hint || gripStyle != style || gripDpi != dpi;
    if (rebuild) {
        const int base = Pointer::cursorSide(dpi);
        const double unit = hint.unit(base / 32.);
        const int side = hint.shape == Arrow::Link ? base : int(std::ceil(22 * unit)) * 2;
        if (!glass.prepare({side, side}) || !glass.bits) {
            clearGrip();
            return;
        }
        const auto pixels = hintPixels(side, hint, unit, style);
        GdiFlush();
        for (int y = 0; y < side; ++y) {
            const auto *src = pixels.data() + size_t(y) * side * 4;
            auto *dst = glass.bits + size_t(y) * glass.size.wide * 4;
            for (int x = 0; x < side; ++x, src += 4, dst += 4) {
                for (int c = 0; c < 3; ++c)
                    dst[c] = uint8_t((src[c] * src[3] + 127) / 255);
                dst[3] = src[3];
            }
        }
        glass.used = {side, side};
        grip = hint;
        gripStyle = style;
        gripDpi = dpi;
    }
    const POINT at{p.x + hint.dx - glass.used.wide / 2, p.y + hint.dy - glass.used.high / 2};
    if (protectedArea({at.x, at.y, at.x + glass.used.wide, at.y + glass.used.high})) {
        glass.hide();
        return;
    }
    if (!rebuild && glass.shown && glass.at.x == at.x && glass.at.y == at.y)
        return;
    glass.at = at;
    if (!glass.put(1))
        clearGrip();
}
void Stage::clearDecor() {
    effects.stop();
    if (accents) accents->hide();
    accentTime = -1;
}
bool Stage::decorate(POINT p, UINT dpi, const DotStyle &s, bool click, double now) {
    // A small click-through area follows the pointer. Never allocate a
    // monitor-sized surface or keep a timer going for an empty trail.
    const double scale = Pointer::cursorSide(dpi)/32.;
    if (scale != accentScale) {
        clearDecor();
        accentScale = scale;
    }
    const Spot center{p.x/scale, p.y/scale};
    if (!effects.visit(center, s, click, now)) {
        if (accents) accents->hide();
        return false;
    }
    const int half = int(std::ceil((effects.tracks() || effects.clicks() ? 134 : 27)*scale));
    const POINT at{p.x-half, p.y-half};
    const Size size{half*2, half*2};
    if (protectedArea({at.x, at.y, at.x+size.wide, at.y+size.high})) {
        clearDecor();
        return false;
    }
    if (!accents) {
        accents = std::make_unique<Glass>(studio, L"ShadowAccents");
        accentInk = std::make_unique<Ui>(studio);
    }
    auto &glass = *accents;
    if (!click && glass.shown && now-accentTime < 1./65 && at.x == glass.at.x && at.y == glass.at.y) return true;
    if (!glass.window || !glass.prepare(size) || !glass.bits) {
        clearDecor();
        return false;
    }
    studio.clear(*glass.canvas);
    accentInk->begin(*glass.canvas, scale, now, {});
    effects.draw(*accentInk, {at.x/scale, at.y/scale}, center, now);
    if (!accentInk->end() || !glass.fetch(size, at) || !glass.put(1)) {
        clearDecor();
        return false;
    }
    accentTime = now;
    return true;
}
void Stage::hide() {
    clearDecor();
    clearGrip();
    dreams.stop();
    chase = {};
    runners.clear();
    him.hide();
    if (wrap)
        wrap->hide();
    for (auto &g : rings)
        if (g)
            g->hide();
}
const uint8_t *Stage::pixels(Size &s, POINT &p, size_t &row) const {
    s = him.used, p = him.at, row = size_t(him.size.wide) * 4;
    return drawn ? him.bits : nullptr;
}
} // namespace win
