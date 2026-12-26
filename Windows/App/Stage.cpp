#include "Stage.hpp"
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
    if (!aim)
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
bool Stage::show(const Cat &cat, const SCPortrait &p, const SCOutput &f, double scale, const SCDisplay &display, bool aside, bool confined, double repeatY) {
    drawn = false;
    if (!him.window || p.boneCount <= 0 || (refuse > 0 && refuse--))
        return false;
    // He himself, with ears, tail, a hop and the little signs over his head.
    const double tile = p.span * 4.76;
    double left = f.anchor.x - .64 * tile, top = f.anchor.y - .88 * tile, right = f.anchor.x + .64 * tile, bottom = f.anchor.y + .42 * tile;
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
    if (!studio.draw(cat, p, *him.canvas, root.x, root.y))
        return false;
    if (aloud || dreams.active()) {
        pen->SetTarget(him.canvas->page.get());
        pen->BeginDraw();
        dreams.draw(studio, place);
        if (aloud)
            marks.bubble(f, {words.left - float(corner.x), words.top - float(corner.y), words.right - float(corner.x), words.bottom - float(corner.y)}, cat.dog);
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
        if (IsWindowVisible(w) && GetWindowRect(w, &box) && IntersectRect(&both, &box, &mine) &&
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
void Stage::hide() {
    dreams.stop();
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
