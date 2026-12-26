#include "Pointer.hpp"

namespace win {
namespace {
// As in winuser.h, where some of the names hide behind older versions of Windows.
constexpr DWORD shapes[] = {32512, 32513, 32514, 32515, 32516, 32642, 32643, 32644, 32645, 32646, 32648, 32649, 32650, 32651, 32671, 32672};
wstring signal(DWORD parent, bool arm) { return L"Local\\ShadowPointer_" + std::to_wstring(parent) + (arm ? L"_armed" : L"_ready"); }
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
} // namespace

vector<uint8_t> Pointer::picture(int side, const DotStyle &s, bool hollow) {
    // Gold like his eyes, if nobody has chosen something else. The dark line keeps it clear of a
    // pale page and the light one of a dark page, and of him.
    vector<uint8_t> out(size_t(side) * side * 4);
    const double k = side / 32., middle = side / 2 + .5;
    const auto dye = [](uint32_t v) { return std::array<double, 3>{(v & 255) / 255., (v >> 8 & 255) / 255., (v >> 16 & 255) / 255.}; }; // blue, green, red
    const auto disc = dye(s.outer.value_or(DotStyle::cream)), line = dye(s.outline.value_or(DotStyle::ink)), core = dye(s.inner.value_or(DotStyle::gold));
    const auto inside = [](double radius, double d) { return std::clamp(radius - d + .5, 0., 1.); };
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            const double d = std::hypot(x + .5 - middle, y + .5 - middle);
            const double hole = hollow ? inside((s.innerRadius() - .7) * k, d) : 0, faint = hollow ? .62 * (1 - hole) : 1;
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
HCURSOR Pointer::make(UINT dpi, const DotStyle &s, bool hollow) {
    const int side = sideFor(dpi);
    return make(picture(side, s, hollow), side, {side / 2, side / 2}, dpi);
}
void Pointer::style(const DotStyle &s, UINT dpi) {
    if (s == how)
        return;
    how = s;
    renew(dpi);
}
void Pointer::readable(bool on, UINT dpi) {
    if (on == hollow || (on && (!active || worn())))
        return;
    hollow = on;
    if (active)
        dress(dpi);
}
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
    const HCURSOR dot = make(dpi, how, hollow);
    if (!dot)
        return false;
    bool arrow = false;
    for (const DWORD id : shapes) {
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
    if (dot.empty() || dotFor != dpi) {
        dotSide = sideFor(dotFor = dpi);
        dot = picture(dotSide, how);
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
            if (const HCURSOR c = make(dpi, how); c && !SetSystemCursor(c, id))
                DestroyCursor(c);
    wearing.clear();
}
void Pointer::giveBack() {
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
} // namespace win
