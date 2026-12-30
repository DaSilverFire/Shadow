#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "ShadowCore.h"
namespace win {
enum class LiveHold { Off, Installed, Paused, Protected, Ready, Graphics };
struct LiveChecks {
    bool installed = false, secure = false, snipping = false, paused = false, cursorOnly = false,
         sight = false, excluded = false, drawing = false, noScreen = false, menu = false,
         ownWindow = false, busy = false;
};
class LiveSwitch {
    bool active = false;

  public:
    void enable(bool enabled) { active = enabled; }
    bool armed() const { return active; }
    LiveHold poll(const LiveChecks &c) {
        if (!active)
            return LiveHold::Off;
        // Ownership is never transferred automatically. Starting regular
        // Shadow ends this preview session, even if that app closes later.
        if (c.installed) {
            active = false;
            return LiveHold::Installed;
        }
        if (c.paused || c.cursorOnly)
            return LiveHold::Paused;
        if (c.secure || c.snipping || c.sight || c.excluded || c.drawing || c.noScreen || c.menu ||
            c.ownWindow || c.busy)
            return LiveHold::Protected;
        return LiveHold::Ready;
    }
};
struct LiveButtons {
    struct Sample {
        unsigned held = 0, pressed = 0, button = 0;
    };
    Sample update(unsigned raw, int selected, bool allowed) {
        const unsigned mask = allowed && selected >= 1 && selected <= 5 ? 1u << (selected - 1) : 0;
        if (mask != lastMask || !mask) {
            lastMask = mask;
            ready = false;
            previous = 0;
        }
        // A held button when returning from another surface is never a
        // new pickup. Only observe a new down after seeing a release.
        if (!(raw & mask))
            ready = true;
        const unsigned held = ready ? raw & mask : 0;
        Sample sample{held, held & ~previous, mask};
        previous = held;
        return sample;
    }

  private:
    unsigned lastMask = 0, previous = 0;
    bool ready = false;
};
struct LivingScreens {
    int count = 0;
    std::array<SCDisplay, SCLiveScreenLimit> safe{};
    std::array<int, SCLiveScreenLimit> indices{};
    void add(SCDisplay bounds, int index, bool blocked) {
        if (blocked || count >= SCLiveScreenLimit || index < 0 ||
            !(bounds.width > 0 && bounds.height > 0) || !std::isfinite(bounds.left + bounds.width) ||
            !std::isfinite(bounds.top + bounds.height))
            return;
        indices[count] = index;
        safe[count++] = bounds;
    }
    int displayAt(SCPoint p) const {
        for (int i = 0; i < count; ++i) {
            const auto &s = safe[i];
            if (p.x >= s.left && p.y >= s.top && p.x < s.left + s.width && p.y < s.top + s.height)
                return i;
        }
        return -1;
    }
    bool contains(SCDisplay box) const {
        const int index = displayAt({box.left, box.top});
        if (index < 0 || !(box.width > 0 && box.height > 0))
            return false;
        const auto &s = safe[index];
        return box.left + box.width <= s.left + s.width && box.top + box.height <= s.top + s.height;
    }
};
inline double liveDelay(bool moving, bool reduced, bool onBattery, double requested) {
    const double fastest = !moving ? .10 : reduced ? 1. / 24 : onBattery ? 1. / 30 : 1. / 60;
    return std::clamp(std::isfinite(requested) ? requested : .10, fastest, moving ? .06 : .16);
}
} // namespace win
