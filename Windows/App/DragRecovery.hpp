#pragma once
#include "Base.hpp"

namespace win {
// A tap must come from the existing edge queue. A genuine drag can
// outlive that queue (a moving window switched foreground or the mouse
// report never arrived). Use only the current high bit and already known
// pointer position. Never synthesize a click, wheel delta or release.
struct DragRecovery {
    double started = -1;
    SCPoint origin{};
    bool moved = false, rescued = false;

    void apply(SCInput &in, uint32_t polled, bool allowed) {
        if (!allowed || !(polled & SCPrimary) || in.hold || !std::isfinite(in.now) ||
            in.scale <= 0 || !std::isfinite(in.scale)) {
            *this = {};
            return;
        }
        if (started < 0 || in.now < started) {
            started = in.now;
            origin = in.pointer;
            moved = rescued = false;
            return;
        }
        moved |= std::hypot(in.pointer.x - origin.x, in.pointer.y - origin.y) > 4. * in.scale;
        if (moved && in.now - started > .08 && !(in.held & SCPrimary)) rescued = true;
        if (rescued) in.hold = SCHoldDrag;
    }
};
inline double wheelMovement(const RAWMOUSE &m) {
    if (!(m.usButtonFlags & (RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL))) return 0;
    const double delta = double(SHORT(m.usButtonData)) / WHEEL_DELTA * 40;
    return m.usButtonFlags & RI_MOUSE_WHEEL ? -delta : delta;
}
} // namespace win
