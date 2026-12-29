#include "Pointer.hpp"

namespace win {
namespace {
// As in winuser.h, where some of the names hide behind older versions of Windows.
constexpr DWORD shapes[] = {32512, 32513, 32514, 32515, 32516, 32642, 32643, 32644, 32645, 32646, 32648, 32649, 32650, 32651, 32671, 32672};
#ifndef SHADOW_ROOM_PREVIEW
wstring signal(DWORD parent, bool arm) { return L"Local\\ShadowPointer_" + std::to_wstring(parent) + (arm ? L"_armed" : L"_ready"); }
#endif
/// Tells Windows how large a display the cursors made meanwhile are meant for, so that it can fit
/// them to the others. Windows 11 knows about this.
class MeantFor {
    using Set = UINT(WINAPI *)(UINT);
    static Set set() {
        static const auto f = reinterpret_cast<Set>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadCursorCreationScaling")));
        return f;
    }
    UINT before = 0;

  public:
    explicit MeantFor(UINT dpi) : before(set() ? set()(dpi) : 0) {}
    ~MeantFor() {
        if (before)
            set()(before);
    }
    MeantFor(const MeantFor &) = delete;
};
/// 1, or more for someone who has chosen a larger pointer in Windows' settings.
double chosenSize() {
    DWORD v = 32, size = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Cursors", L"CursorBaseSize", RRF_RT_REG_DWORD, nullptr, &v, &size);
    return std::clamp(v / 32., 1., 4.);
}
int sideFor(UINT dpi) { return std::clamp(int(std::lround(32. * dpi / 96 * chosenSize())), 32, 256); }
#ifndef SHADOW_ROOM_PREVIEW
/// Another Shadow.exe, without a window.
HANDLE launch(const wstring &words, DWORD *number = nullptr) {
    const wstring self = thisFile();
    wstring command = L"\"" + self + L"\" " + words;
    STARTUPINFOW s{};
    s.cb = sizeof s;
    PROCESS_INFORMATION p{};
    // Not in the same job as this one if it can be helped, or both would end together.
    BOOL ok = CreateProcessW(self.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB, nullptr, nullptr, &s, &p);
    if (!ok)
        ok = CreateProcessW(self.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p);
    if (!ok)
        return nullptr;
    if (number)
        *number = p.dwProcessId;
    CloseHandle(p.hThread);
    return p.hProcess;
}
#endif
} // namespace

vector<uint8_t> Pointer::picture(int side, const DotStyle &s, bool hollow, TextMouse::Phase phase) {
    using Phase = TextMouse::Phase;
    // Gold like his eyes, if nobody has chosen something else. The dark line keeps it clear of a
    // pale page and the light one of a dark page, and of him.
    if (!hollow && phase == Phase::Plain && s.decor.shape != TipShape::Dot)
        return tipPixels(s, side, side / 32.);
    vector<uint8_t> out(size_t(side) * side * 4);
    if (phase == Phase::Hidden)
        return out;
    const bool text = phase != Phase::Plain;
    const bool beam = text && s.text.beam();
    const bool thin = text && s.text.kind == TextPointer::Dot;
    const double k = side / (beam ? double(beamCanvas) : 32.) * (thin ? s.textScale(phase == Phase::Selecting) : 1);
    const double middle = side / 2 + .5;
    const auto dye = [](uint32_t v) { return std::array<double, 3>{(v & 255) / 255., (v >> 8 & 255) / 255., (v >> 16 & 255) / 255.}; }; // blue, green, red
    const auto disc = dye(s.outer.value_or(DotStyle::cream)), line = dye(s.outline.value_or(DotStyle::ink)), core = dye(s.inner.value_or(DotStyle::gold));
    const auto inside = [](double radius, double d) { return std::clamp(radius - d + .5, 0., 1.); };
    if (beam) {
        // Distance to a round stroke. The two tips curl outward along short quadratic arcs.
        const auto pen = dye(s.text.color.value_or(DotStyle::ink));
        const double rim = pen[2] * .25 + pen[1] * .66 + pen[0] * .09 > .56 ? .05 : 1;
        const double r = s.text.length() * .5, half = s.text.width() * .5;
        const double start = s.text.kind == TextPointer::Split ? 2.75 : 0;
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side; x++) {
                const double u = std::abs(x + .5 - middle) / k, v = std::abs(y + .5 - middle) / k;
                if (u > r * .37 + 4 || v > r + 4)
                    continue;
                double distance = std::hypot(u, v - std::clamp(v, start, r));
                if (s.text.kind != TextPointer::Slim && v > r - 6) {
                    double a = 0, b = r - 1.5;
                    for (int j = 1; j <= 6; j++) {
                        const double t = j / 6., c = t * (1 - t) + r * .37 * t * t, d = r - 1.5 * (1 - t) * (1 - t);
                        const double dx = c - a, dy = d - b, f = std::clamp(((u - a) * dx + (v - b) * dy) / (dx * dx + dy * dy), 0., 1.);
                        distance = std::min(distance, std::hypot(u - a - f * dx, v - b - f * dy));
                        a = c, b = d;
                    }
                }
                uint8_t *pixel = out.data() + size_t(y * side + x) * 4;
                const double fg = inside(half * k, distance * k), bg = inside((half + 1) * k, distance * k) * .98;
                for (int i = 0; i < 3; i++)
                    pixel[i] = uint8_t(std::lround(255 * mix(rim, pen[i], fg)));
                pixel[3] = uint8_t(std::lround(255 * (fg + bg * (1 - fg)) * (hollow ? .68 : 1)));
            }
        return out;
    }
    hollow = text ? s.text.kind == TextPointer::Ring : hollow;
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            const double d = std::hypot(x + .5 - middle, y + .5 - middle);
            const double hole = hollow ? inside((s.innerRadius() - .7) * k, d) : 0, faint = hollow ? .58 * (1 - hole) : 1;
            const double edge = inside(s.radius() * k, d) * s.rim() * faint, dark = inside(s.innerRadius() * k, d) * faint;
            const double middle_ = hollow ? 0 : inside((s.innerRadius() - s.line()) * k, d);
            double c[4] = {};
            for (size_t i = 0; i < 3; i++)
                c[i] = mix(mix(disc[i], line[i], dark), core[i], middle_);
            c[3] = edge + dark * (1 - edge);
            for (int i = 0; i < 4; i++)
                out[size_t(y * side + x) * 4 + i] = uint8_t(std::lround(255 * std::clamp(c[i], 0., 1.)));
        }
    return out;
}
int Pointer::cursorSide(UINT dpi) { return sideFor(dpi); }
vector<uint8_t> Pointer::forRole(DWORD id, int side, const DotStyle &style, bool typing, TextMouse::Phase phase) {
    if (style.theme >= 0) {
        if (id == 32512 || id == 32649)
            return themePixels(side, id == 32649, style);
        if (id == 32513)
            return picture(side, style, false, TextMouse::Phase::Hover);
    }
    const auto arrow = standardArrow(id);
    if (arrow != Arrow::None)
        return arrowPixels(side, arrow, style);
    return picture(side, style, typing, phase);
}
POINT Pointer::hotspot(DWORD id, int side, const DotStyle &s) {
    if (s.theme >= 0 && (id == 32512 || id == 32649))
        return {std::lround(side * (id == 32649 ? .35 : .15)), std::lround(side * .125)};
    return {side / 2, side / 2};
}
HCURSOR Pointer::themed(UINT dpi, DWORD role, const DotStyle &s) {
    const int base = sideFor(dpi);
    const int side = role == 32512 || role == 32649 || role == 32513
                         ? std::min(256, (base * 40 + 16) / 32) : base;
    return make(forRole(role, side, s), side, hotspot(role, side, s), dpi);
}
HCURSOR Pointer::make(UINT dpi, const DotStyle &s, bool hollow) {
    if (s.theme >= 0)
        return themed(dpi, 32512, s);
    const int side = sideFor(dpi);
    return make(picture(side, s, hollow), side, {side / 2, side / 2}, dpi);
}
#ifndef SHADOW_ROOM_PREVIEW
void Pointer::style(const DotStyle &s, UINT dpi) {
    if (s == how)
        return;
    how = s;
    renew(dpi);
}
bool Pointer::replace(DWORD id, UINT dpi, TextMouse::Phase phase, bool typing) {
    const int base = sideFor(dpi);
    const int side = standardArrow(id) != Arrow::None || phase == TextMouse::Phase::Plain ? base : textSide(base, how);
    const auto c = how.theme >= 0 ? themed(dpi, id, how)
                                  : make(forRole(id, side, how, typing, phase), side, {side / 2, side / 2}, dpi);
    if (!c)
        return false;
    if (SetSystemCursor(c, id))
        return true;
    DestroyCursor(c);
    return false;
}
bool Pointer::decorate(bool allow, double time, UINT dpi) {
    CURSORINFO c{sizeof(CURSORINFO)};
    const bool show = allow && taken() && !changedShape && how.decor.animated() &&
                      GetCursorInfo(&c) && (c.flags & CURSOR_SHOWING) &&
                      c.hCursor == LoadCursorW(nullptr, IDC_ARROW);
    if (!show || !how.decor.movesTip()) {
        // A text role already owns its replacement and must stay hidden or
        // hollow until readable() restores it.
        if (movingTip && taken() && !worn() && changedShape != 32512) normal(32512, dpi);
        movingTip = false;
        if (tipTick >= 0) dot.clear();
        tipTick = -1;
        return show;
    }
    const auto tick = int64_t(time * 24);
    if (tipTick == tick) return true;
    tipTick = tick;
    dot.clear();
    if (worn()) return true;
    const int side = sideFor(dpi);
    const auto frame = make(tipPixels(how, side, side / 32., tick / 24.), side, {side/2, side/2}, dpi);
    if (frame && SetSystemCursor(frame, 32512)) movingTip = true;
    else {
        if (frame) DestroyCursor(frame);
        if (movingTip) normal(32512, dpi);
        movingTip = false;
        tipTick = -1;
        return false;
    }
    return true;
}
void Pointer::normal(DWORD id, UINT dpi) {
    if (!replace(id, dpi, id == 32513 ? TextMouse::Phase::Hover : TextMouse::Phase::Plain))
        giveBack(); // Don't leave a hidden cursor behind if Windows refuses the replacement.
}
void Pointer::readable(TextMouse::Phase phase, bool typing, UINT dpi) {
    using Phase = TextMouse::Phase;
    if (!taken() || worn())
        return;
    DWORD id = 0;
    if (phase != Phase::Plain || typing) {
        CURSORINFO c{sizeof(CURSORINFO)};
        if (GetCursorInfo(&c) && c.hCursor) {
            if (c.hCursor == LoadCursorW(nullptr, IDC_IBEAM))
                id = 32513;
            else
                for (const DWORD name : shapes)
                    if (LoadCursorW(nullptr, MAKEINTRESOURCEW(name)) == c.hCursor) {
                        id = name;
                        break;
                    }
        }
    }
    // Windows picks its own I-beam instantly. Its regular picture is already our hover mark.
    if (standardArrow(id) != Arrow::None || (id == 32513 && phase == Phase::Hover && !typing) || (!typing && phase == Phase::Plain))
        id = 0;
    if (changedShape == id && (!id || (phase == changedPhase && typing == changedTyping)))
        return;
    if (changedShape && changedShape != id)
        normal(std::exchange(changedShape, 0), dpi);
    if (id && taken() && replace(id, dpi, phase, typing))
        changedShape = id, changedPhase = phase, changedTyping = typing;
}
#endif
HCURSOR Pointer::make(const vector<uint8_t> &pixels, int side, POINT hot, UINT dpi) {
    BITMAPV5HEADER h{};
    h.bV5Size = sizeof h, h.bV5Width = side, h.bV5Height = -side, h.bV5Planes = 1, h.bV5BitCount = 32;
    h.bV5Compression = BI_BITFIELDS;
    h.bV5RedMask = 0xff0000, h.bV5GreenMask = 0xff00, h.bV5BlueMask = 0xff, h.bV5AlphaMask = 0xff000000;
    void *bits = nullptr;
    const HDC screen = GetDC(nullptr);
    const HBITMAP colour = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO *>(&h), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (!colour || !bits)
        return nullptr;
    std::memcpy(bits, pixels.data(), pixels.size());
    // Where there is nothing at all. Only used by displays without transparency.
    vector<uint8_t> none(size_t((side + 15) / 16 * 2) * side, 0xff);
    const HBITMAP mask = CreateBitmap(side, side, 1, 1, none.data());
    ICONINFO i{FALSE, DWORD(hot.x), DWORD(hot.y), mask, colour};
    const MeantFor meant(dpi);
    const HCURSOR made = CreateIconIndirect(&i);
    DeleteObject(mask);
    DeleteObject(colour);
    return made;
}
bool Pointer::isOrdinary(HCURSOR c) {
    if (!c)
        return false;
    for (const DWORD id : shapes)
        if (LoadCursorW(nullptr, MAKEINTRESOURCEW(id)) == c)
            return true;
    return false;
}
#ifndef SHADOW_ROOM_PREVIEW
void Pointer::restore() { SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0); }

bool Pointer::hire() {
    if (watcher)
        return WaitForSingleObject(ready, 0) == WAIT_OBJECT_0;
    const DWORD me = GetCurrentProcessId();
    if (!armed)
        armed = CreateEventW(nullptr, TRUE, FALSE, signal(me, true).c_str());
    if (!ready)
        ready = CreateEventW(nullptr, TRUE, FALSE, signal(me, false).c_str());
    if (!armed || !ready)
        return false;
    ResetEvent(ready);
    DWORD number = 0;
    if (const HANDLE first = launch(L"--guard " + std::to_wstring(me))) {
        if (WaitForSingleObject(first, 8000) != WAIT_OBJECT_0 || !GetExitCodeProcess(first, &number))
            number = 0;
        CloseHandle(first);
    }
    if (number)
        watcher = OpenProcess(SYNCHRONIZE, FALSE, number);
    if (!watcher || !RegisterWaitForSingleObject(&vigil, watcher, gone, this, INFINITE, WT_EXECUTEONLYONCE)) {
        note("no guard: %lu", GetLastError());
        dismiss();
        return false;
    }
    return WaitForSingleObject(ready, 4000) == WAIT_OBJECT_0;
}
/// The guard has ended, and this one may be next. So the pointers go back before anything else.
void CALLBACK Pointer::gone(void *raw, BOOLEAN) {
    auto *self = static_cast<Pointer *>(raw);
    if (self->active)
        restore();
    self->alone = true;
}
void Pointer::dismiss() {
    if (vigil)
        UnregisterWaitEx(std::exchange(vigil, nullptr), INVALID_HANDLE_VALUE);
    if (watcher)
        CloseHandle(std::exchange(watcher, nullptr));
    alone = false;
}
int Pointer::guard(DWORD parent, bool stays) {
    if (!stays) {
        DWORD number = 0;
        if (const HANDLE h = launch(L"--guard " + std::to_wstring(parent) + L" --stay", &number))
            CloseHandle(h);
        return int(number);
    }
    const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, parent), on = OpenEventW(SYNCHRONIZE, FALSE, signal(parent, true).c_str()),
                 tell = OpenEventW(EVENT_MODIFY_STATE, FALSE, signal(parent, false).c_str());
    if (!process || !on || !tell)
        return 1;
    // It has to outlive everything but the session.
    SetProcessShutdownParameters(0x100, SHUTDOWN_NORETRY);
    SetProcessWorkingSetSize(GetCurrentProcess(), SIZE_T(-1), SIZE_T(-1));
    SetEvent(tell);
    WaitForSingleObject(process, INFINITE);
    if (WaitForSingleObject(on, 0) == WAIT_OBJECT_0)
        restore();
    return 0;
}
bool Pointer::dress(UINT dpi) {
    const MeantFor meant(dpi); // and the copies of it, too
    changedShape = 0;
    const HCURSOR dot = make(dpi, how);
    if (!dot)
        return false;
    bool arrow = false;
    for (const DWORD id : shapes) {
        if (standardArrow(id) != Arrow::None) {
            // Preserve the native symbol if a role is unavailable.
            if (!replace(id, dpi, TextMouse::Phase::Plain))
                note("could not set cursor role %lu", id);
            continue;
        }
        if (id == 32513 && replace(id, dpi, TextMouse::Phase::Hover))
            continue;
        // Windows keeps the one it is given, so everyone gets a copy.
        const HCURSOR copy = CopyCursor(dot);
        const bool ok = copy && SetSystemCursor(copy, id);
        if (id == 32512)
            arrow = ok;
        if (!ok && copy)
            DestroyCursor(copy);
    }
    DestroyCursor(dot);
    note("a dot for %u dots to the inch%s", dpi, arrow ? "" : ", but it was refused");
    return arrow;
}
bool Pointer::take(UINT dpi) {
    if (alone) {
        note("the guard is gone, and another one comes");
        giveBack();
        dismiss();
    }
    if (active)
        return true;
    if (!hire() || !SetEvent(armed))
        return false;
    active = dress(dpi);
    if (!active) {
        note("the pointer can't be changed: %lu", GetLastError());
        restore();
        ResetEvent(armed);
    }
    return active;
}
void Pointer::renew(UINT dpi) {
    tipTick = -1;
    movingTip = false;
    dot.clear(); // it may have another size now
    wearing.clear();
    if (active)
        dress(dpi);
}
Pointer::Worn Pointer::together(const uint8_t *bits, size_t row, Size size, POINT hand, const vector<uint8_t> &dot, int dotSide) {
    // Only as much of the picture as there is something on, with the whole dot.
    const int half = dotSide / 2;
    RECT box{hand.x - half, hand.y - half, hand.x - half + dotSide, hand.y - half + dotSide};
    for (int y = 0; y < size.high; y++) {
        const uint8_t *p = bits + size_t(y) * row;
        int first = -1, last = -1;
        for (int x = 0; x < size.wide; x++)
            if (p[x * 4 + 3] > 3) {
                first = first < 0 ? x : first;
                last = x;
            }
        if (first >= 0) {
            box.left = std::min<LONG>(box.left, first), box.right = std::max<LONG>(box.right, last + 1);
            box.top = std::min<LONG>(box.top, y), box.bottom = std::max<LONG>(box.bottom, y + 1);
        }
    }
    // 256 is as large as a pointer gets. What is close to the dot matters most then.
    Worn w;
    const int need = int(std::max(box.right - box.left, box.bottom - box.top));
    w.side = std::clamp((need + 31) / 32 * 32, 32, 256);
    const auto from = [&](LONG lo, LONG hi, LONG at) {
        const LONG start = (lo + hi - w.side) / 2; // in the middle, but the dot stays on it
        return std::clamp(start, at - half + dotSide - w.side, at - half);
    };
    const LONG left = from(box.left, box.right, hand.x), top = from(box.top, box.bottom, hand.y);
    w.hot = {hand.x - left, hand.y - top};
    w.pixels.assign(size_t(w.side) * w.side * 4, 0);
    for (int y = 0; y < w.side; y++)
        for (int x = 0; x < w.side; x++) {
            const LONG sx = left + x, sy = top + y, dx = sx - hand.x + half, dy = sy - hand.y + half;
            double c[4] = {};
            if (sx >= 0 && sy >= 0 && sx < size.wide && sy < size.high)
                for (int i = 0; i < 4; i++)
                    c[i] = bits[size_t(sy) * row + size_t(sx) * 4 + size_t(i)] / 255.;
            if (dx >= 0 && dy >= 0 && dx < dotSide && dy < dotSide) {
                const uint8_t *d = &dot[size_t(dy * dotSide + dx) * 4];
                const double a = d[3] / 255.;
                for (int i = 0; i < 3; i++)
                    c[i] = d[i] / 255. * a + c[i] * (1 - a);
                c[3] = a + c[3] * (1 - a);
            }
            uint8_t *to = &w.pixels[size_t(y * w.side + x) * 4];
            if (c[3] > 0)
                for (int i = 0; i < 3; i++)
                    to[i] = uint8_t(std::lround(255 * std::min(1., c[i] / c[3])));
            to[3] = uint8_t(std::lround(255 * std::min(1., c[3])));
        }
    return w;
}
bool Pointer::wear(const uint8_t *bits, size_t row, Size size, POINT hand, UINT dpi) {
    CURSORINFO now_{};
    now_.cbSize = sizeof now_;
    if (!taken() || !bits || !GetCursorInfo(&now_) || !now_.hCursor)
        return false;
    // The one that is shown is enough. Another shape gets its turn with the next picture.
    DWORD shape = 0;
    for (const DWORD id : shapes)
        if (LoadCursorW(nullptr, MAKEINTRESOURCEW(id)) == now_.hCursor)
            shape = id;
    if (!shape)
        return false;
    if (dot.empty() || dotFor != dpi || shape != wornRole) {
        dotSide = sideFor(dotFor = dpi);
        if (shape == 32513)
            dotSide = textSide(dotSide, how);
        wornRole = shape;
        dot = shape == 32512 && tipTick >= 0 ? tipPixels(how, dotSide, dotSide / 32., tipTick / 24.) :
              forRole(shape, dotSide, how, false,
                      shape == 32513 ? TextMouse::Phase::Hover : TextMouse::Phase::Plain);
    }
    const Worn w = together(bits, row, size, hand, dot, dotSide);
    const HCURSOR c = make(w.pixels, w.side, w.hot, dpi);
    if (!c || !SetSystemCursor(c, shape)) {
        if (c)
            DestroyCursor(c);
        return false;
    }
    if (std::find(wearing.begin(), wearing.end(), shape) == wearing.end())
        wearing.push_back(shape);
    return true;
}
void Pointer::takeOff(UINT dpi) {
    if (wearing.empty())
        return;
    if (active)
        for (const DWORD id : wearing)
            if (!replace(id, dpi, id == 32513 ? TextMouse::Phase::Hover : TextMouse::Phase::Plain)) {
                giveBack();
                return;
            }
    wearing.clear();
}
void Pointer::giveBack() {
    tipTick = -1;
    movingTip = false;
    dot.clear();
    changedShape = 0;
    wearing.clear();
    if (!active)
        return;
    active = false;
    restore();
    ResetEvent(armed);
}
Pointer::~Pointer() {
    giveBack();
    dismiss();
    for (const HANDLE h : {armed, ready})
        if (h)
            CloseHandle(h);
}
#endif
} // namespace win
