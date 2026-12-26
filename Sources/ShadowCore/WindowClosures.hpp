#pragma once
// The desktop tells us about the world on each step. Sample only during those steps.
// Keep just the current set of numeric IDs in memory. Ignore minimising,
// hiding and desktop changes. We never need titles, pixels or an input hook.
#include <algorithm>
#include <cstdint>
#include <vector>
#include <memory>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// Legacy Win16 macros collide with ordinary names in the motion solver.
#undef far
#undef near
#undef small
#endif

namespace shadow_desktop {
class WindowClosures {
    double sampled = -1;
#if defined(__APPLE__) && defined(SWIFT_PACKAGE)
    struct Observation;
    std::shared_ptr<Observation> observation;

  public:
    void forget() {
        sampled = -1;
        observation.reset();
    }
    bool poll(double now, bool enabled, bool tired); // WindowClosures.mm, in the Mac library only
#elif defined(_WIN32)
    using IDs = std::vector<uintptr_t>;
    IDs watched;
    uint64_t nextCheck = 0;
    static BOOL CALLBACK collect(HWND window, LPARAM context) {
        auto &visible = *reinterpret_cast<IDs *>(context);
        if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER))
            return TRUE;
        DWORD owner = 0;
        if (!GetWindowThreadProcessId(window, &owner) || owner == GetCurrentProcessId())
            return TRUE;
        const auto style = GetWindowLongPtrW(window, GWL_STYLE);
        const auto extra = GetWindowLongPtrW(window, GWL_EXSTYLE);
        if ((style & WS_CHILD) || (extra & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) ||
            (!(style & WS_SYSMENU) && !(extra & WS_EX_APPWINDOW)))
            return TRUE;
        RECT r{};
        if (IsIconic(window) ||
            (GetWindowRect(window, &r) && r.right - r.left >= 100 && r.bottom - r.top >= 50))
            visible.push_back(reinterpret_cast<uintptr_t>(window));
        return TRUE;
    }
    bool scan(bool &closed) {
        IDs visible;
        visible.reserve(watched.size() + 8);
        if (!EnumWindows(collect, reinterpret_cast<LPARAM>(&visible)))
            return false;
        // A window can still exist after its app has hidden it or changed its style.
        std::sort(visible.begin(), visible.end());
        const auto end = visible.size();
        for (auto id : watched) {
            if (std::binary_search(visible.begin(), visible.begin() + end, id))
                continue;
            if (IsWindow(reinterpret_cast<HWND>(id)))
                visible.push_back(id);
            else
                closed = true;
        }
        watched.swap(visible);
        return true;
    }

  public:
    void forget() {
        sampled = -1;
        watched.clear();
    }

    bool poll(double now, bool enabled, bool tired) {
        if (!enabled) {
            if (sampled >= 0)
                forget();
            return false;
        }
        // Use real time to bound OS work even in a fast replay, or if an
        // enumeration fails while the desktop is locked.
        const auto tick = GetTickCount64();
        if (tick < nextCheck)
            return false;
        nextCheck = tick + (tired ? 1200 : 400);
        const double gap = now - sampled;
        const bool continuous = sampled >= 0 && gap >= 0 && gap < 2.5;
        if (!continuous)
            forget();
        bool closed = false;
        if (!scan(closed)) {
            forget();
            return false;
        }
        sampled = now;
        return continuous && closed;
    }
#else
  public:
    void forget() { sampled = -1; }
    bool poll(double, bool, bool) { return false; } // headless art tools and portable tests
#endif
};
} // namespace shadow_desktop
