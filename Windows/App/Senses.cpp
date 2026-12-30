#include "Senses.hpp"
#include "DragRecovery.hpp"
#include "ScreenSurvey.hpp"
extern "C" {
#include <hidsdi.h>
#include <hidpi.h>
}

namespace win {
/// How one touchpad reports its fingers, asked for once.
struct Senses::Glass {
    vector<BYTE> about; // what hid.dll calls preparsed data
    struct Slot {
        USHORT link;
        double x0, xScale, y0, yScale; // to millimetres
        USAGE xPage, yPage;
    };
    vector<Slot> slots;
    USHORT countLink = 0;
    bool counts = false, good = false;
    // Some pads need more than one report for all the fingers.
    vector<SCFinger> gathered;
    ULONG expected = 0, seen = 0;

    PHIDP_PREPARSED_DATA data() { return reinterpret_cast<PHIDP_PREPARSED_DATA>(about.data()); }
    explicit Glass(HANDLE device) {
        UINT size = 0;
        if (GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, nullptr, &size) != 0 || !size)
            return;
        about.resize(size);
        if (GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, about.data(), &size) == UINT(-1))
            return;
        HIDP_CAPS caps{};
        if (HidP_GetCaps(data(), &caps) != HIDP_STATUS_SUCCESS)
            return;
        vector<HIDP_VALUE_CAPS> values(caps.NumberInputValueCaps);
        USHORT n = caps.NumberInputValueCaps;
        if (!n || HidP_GetValueCaps(HidP_Input, values.data(), &n, data()) != HIDP_STATUS_SUCCESS)
            return;
        values.resize(n);
        const auto usage = [](const HIDP_VALUE_CAPS &v) { return v.IsRange ? v.Range.UsageMin : v.NotRange.Usage; };
        // Sizes are told as inches or centimetres with a power of ten.
        const auto scale = [](const HIDP_VALUE_CAPS &v) {
            int power = int(v.UnitsExp & 15);
            if (power > 7)
                power -= 16;
            const double unit = (v.Units & 15) == 3 ? 25.4 : 10., wide = double(v.PhysicalMax - v.PhysicalMin) * std::pow(10, power) * unit;
            const double steps = double(v.LogicalMax) - v.LogicalMin;
            // One that doesn't say is taken for a pad of the usual width.
            return steps > 0 ? (wide > 20 && wide < 400 ? wide : 110.) / steps : 0.;
        };
        for (const auto &x : values) {
            if (x.UsagePage == HID_USAGE_PAGE_DIGITIZER && usage(x) == 0x54) {
                counts = true;
                countLink = x.LinkCollection;
            }
            if (x.UsagePage != HID_USAGE_PAGE_GENERIC || usage(x) != HID_USAGE_GENERIC_X)
                continue;
            for (const auto &y : values)
                if (y.LinkCollection == x.LinkCollection && y.UsagePage == HID_USAGE_PAGE_GENERIC && usage(y) == HID_USAGE_GENERIC_Y)
                    slots.push_back({x.LinkCollection, double(x.LogicalMin), scale(x), double(y.LogicalMin), scale(y), x.UsagePage, y.UsagePage});
        }
        good = !slots.empty() && slots[0].xScale > 0 && slots[0].yScale > 0;
        note("touchpad with %zu fingers to a report, %s", slots.size(), good ? "understood" : "not understood");
    }
};

Senses::Senses() {
    stir = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    begun = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
    if (thread) {
        SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL);
        WaitForSingleObject(begun, 4000);
    }
}
Senses::~Senses() {
    if (window)
        PostMessageW(window, WM_CLOSE, 0, 0);
    if (thread) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
    CloseHandle(begun);
    CloseHandle(stir);
    sc_fingers_destroy(fingers);
}
void Senses::listen(Wanted w) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (wanted == w)
            return;
        wanted = w;
        if (!w.mouse) {
            heard = {};
            buttons = {};
        }
    }
    if (window)
        PostMessageW(window, WM_APP, 0, 0);
}
Senses::Heard Senses::take(uint32_t polled) {
    const std::lock_guard<std::mutex> hold(lock);
    auto result = std::exchange(heard, {});
    if (wanted.mouse && mouseReady) {
        const auto [held, pressed] = buttons.sample(polled);
        result.held = held;
        result.pressed = pressed;
    } else
        result.held = polled; // simulated hands or unavailable Raw Input
    return result;
}
SCGesture Senses::gesture() const {
    const std::lock_guard<std::mutex> hold(lock);
    return sc_fingers_read(fingers);
}

DWORD WINAPI Senses::run(void *raw) {
    auto *self = static_cast<Senses *>(raw);
    WNDCLASSW c{};
    c.lpfnWndProc = procedure;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"ShadowSenses";
    RegisterClassW(&c);
    self->window = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, self);
    // Told when another program comes to the front, without being part of it.
    static Senses *only = nullptr;
    only = self;
    const HWINEVENTHOOK hook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
        [](HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
            if (only) {
                only->front++;
                SetEvent(only->stir);
            }
        },
        0, 0, WINEVENT_OUTOFCONTEXT);
    // A non-activating snip won't generate a foreground switch. Observe
    // window visibility only. No hotkeys, screen data or window titles.
    const HWINEVENTHOOK clipping = SetWinEventHook(
        EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr,
        [](HWINEVENTHOOK, DWORD event, HWND h, LONG object, LONG child, DWORD, DWORD) {
            if (!only || !h || object != OBJID_WINDOW || child != CHILDID_SELF)
                return;
            if (event == EVENT_OBJECT_SHOW) {
                if (GetAncestor(h, GA_ROOT) != h || !RegionSelector::visible(h))
                    return;
                only->selector = h;
            } else if (only->selector == h)
                only->selector = nullptr;
            else
                return;
            ++only->front;
            SetEvent(only->stir);
        },
        0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    SetEvent(self->begun);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        DispatchMessageW(&m);
    only = nullptr;
    if (hook)
        UnhookWinEvent(hook);
    if (clipping)
        UnhookWinEvent(clipping);
    return 0;
}
LRESULT CALLBACK Senses::procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_NCCREATE)
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(b)->lpCreateParams));
    auto *self = reinterpret_cast<Senses *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    switch (m) {
    case WM_INPUT:
        if (self)
            self->input(reinterpret_cast<HRAWINPUT>(b));
        break; // and on to the default, which tidies up
    case WM_APP:
        if (self)
            self->apply();
        return 0;
    case WM_TIMER:
        if (a == 1 && self) {
            KillTimer(w, 1);
            self->apply();
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
void Senses::apply() {
    Wanted w;
    {
        const std::lock_guard<std::mutex> hold(lock);
        w = wanted;
    }
    bool retryMouse = false;
    const auto set = [&](USHORT page, USHORT usage, bool was, bool now_) {
        if (was == now_)
            return;
        RAWINPUTDEVICE d{page, usage, DWORD(now_ ? RIDEV_INPUTSINK : RIDEV_REMOVE), now_ ? window : nullptr};
        const bool registered = RegisterRawInputDevices(&d, 1, sizeof d) != FALSE;
        if (!registered)
            note("raw input %x/%x: %lu", page, usage, GetLastError());
        if (page == 1 && usage == 2) {
            retryMouse = now_ && !registered;
            const std::lock_guard<std::mutex> hold(lock);
            mouseReady = registered && now_;
            buttons = {};
        }
    };
    set(1, 2, given.mouse, w.mouse);
    set(1, 6, given.keys, w.keys);
    set(HID_USAGE_PAGE_DIGITIZER, 5, given.fingers, w.fingers); // a touchpad that tells of its fingers
    given = w;
    // A transient registration failure used to leave the current route
    // permanently without any wheel reports, even after switching apps.
    if (retryMouse) {
        given.mouse = false;
        SetTimer(window, 1, 2500, nullptr);
    } else {
        KillTimer(window, 1);
    }
    if (!w.fingers) {
        glasses.clear();
        const std::lock_guard<std::mutex> hold(lock);
        sc_fingers_frame(fingers, now(), nullptr, 0);
    }
}
void Senses::input(HRAWINPUT raw) {
    // The beginning says which kind it is. For a key that is all that gets looked at.
    RAWINPUTHEADER head{};
    UINT size = sizeof head;
    if (GetRawInputData(raw, RID_HEADER, &head, &size, sizeof head) == UINT(-1))
        return;
    if (head.dwType == RIM_TYPEKEYBOARD) {
        // It tells of a key going down and coming up again, and here nobody knows which it is.
        // So every other one counts.
        static bool half = false;
        half = !half;
        if (half) {
            keys++;
            SetEvent(stir);
        }
        return;
    }
    if (head.dwType == RIM_TYPEMOUSE) {
        RAWINPUT r{};
        size = sizeof r;
        if (GetRawInputData(raw, RID_INPUT, &r, &size, sizeof head) == UINT(-1))
            return;
        const auto &m = r.data.mouse;
        POINT p{};
        const bool known = GetCursorPos(&p);
        const double t = now();
        uint32_t down = 0;
        if (m.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN)
            down |= SCPrimary;
        if (m.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN)
            down |= SCSecondary;
        if (m.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN)
            down |= SCMiddle;
        uint32_t up = 0;
        if (m.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP)
            up |= SCPrimary;
        if (m.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_UP)
            up |= SCSecondary;
        if (m.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_UP)
            up |= SCMiddle;
        if (((down | up) & 3u) && GetSystemMetrics(SM_SWAPBUTTON)) {
            const auto swap = [](uint32_t v) { return (v & ~3u) | ((v & 1u) << 1) | ((v & 2u) >> 1); };
            down = swap(down);
            up = swap(up);
        }
        const double turned = wheelMovement(m);
        if (m.lLastX || m.lLastY)
            reports++;
        if (down) {
            clicks++;
            pressedAt = t;
        }
        {
            const std::lock_guard<std::mutex> hold(lock);
            if (!wanted.mouse)
                return;
            buttons.event(down, up);
            heard.scroll += turned;
            if (turned)
                sc_fingers_scrolled(fingers);
            if (known) {
                const SCPoint at{double(p.x), double(p.y)};
                if (heard.trail.empty() || heard.trail.back().p.x != at.x || heard.trail.back().p.y != at.y) {
                    if (heard.trail.size() >= SCTrailCount)
                        heard.trail.erase(heard.trail.begin());
                    heard.trail.push_back({t, at});
                }
            }
        }
        SetEvent(stir);
        return;
    }
    if (head.dwType == RIM_TYPEHID) {
        vector<BYTE> all(head.dwSize);
        size = head.dwSize;
        if (all.empty() || GetRawInputData(raw, RID_INPUT, all.data(), &size, sizeof head) == UINT(-1))
            return;
        pad(head.hDevice, reinterpret_cast<const RAWINPUT *>(all.data())->data.hid);
    }
}
void Senses::pad(HANDLE device, const RAWHID &h) {
    auto &g = glasses[device];
    if (!g)
        g = std::make_unique<Glass>(device);
    if (!g->good)
        return;
    for (DWORD i = 0; i < h.dwCount; i++) {
        auto *report = reinterpret_cast<PCHAR>(const_cast<BYTE *>(h.bRawData) + size_t(i) * h.dwSizeHid);
        ULONG count = 0;
        if (g->counts)
            HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_DIGITIZER, g->countLink, 0x54, &count, g->data(), report, h.dwSizeHid);
        // The first of several reports says how many fingers there are in all, and the others say 0.
        if (count || g->seen >= g->expected) {
            g->gathered.clear();
            g->expected = count;
            g->seen = 0;
        }
        for (const auto &s : g->slots) {
            if (g->counts && g->seen >= std::max<ULONG>(1, g->expected))
                break;
            g->seen++;
            USAGE on[16];
            ULONG n = 16, id = 0, x = 0, y = 0;
            if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_DIGITIZER, s.link, on, &n, g->data(), report, h.dwSizeHid) != HIDP_STATUS_SUCCESS)
                n = 0;
            bool touching = false, sure = false;
            for (ULONG k = 0; k < n; k++) {
                touching |= on[k] == 0x42;
                sure |= on[k] == 0x47; // not the ball of a hand
            }
            if (!touching || !sure ||
                HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_DIGITIZER, s.link, 0x51, &id, g->data(), report, h.dwSizeHid) != HIDP_STATUS_SUCCESS ||
                HidP_GetUsageValue(HidP_Input, s.xPage, s.link, HID_USAGE_GENERIC_X, &x, g->data(), report, h.dwSizeHid) != HIDP_STATUS_SUCCESS ||
                HidP_GetUsageValue(HidP_Input, s.yPage, s.link, HID_USAGE_GENERIC_Y, &y, g->data(), report, h.dwSizeHid) != HIDP_STATUS_SUCCESS)
                continue;
            if (g->gathered.size() < 10)
                g->gathered.push_back({int32_t(id), (x - s.x0) * s.xScale, (y - s.y0) * s.yScale});
        }
        if (g->seen < g->expected)
            continue; // the rest of them comes with the next one
        bool fresh = false;
        {
            const std::lock_guard<std::mutex> hold(lock);
            sc_fingers_frame(fingers, now(), g->gathered.data(), int32_t(g->gathered.size()));
            const auto latest = sc_fingers_read(fingers).serial;
            fresh = latest != noticed;
            noticed = latest;
        }
        if (fresh)
            SetEvent(stir);
    }
}
} // namespace win
