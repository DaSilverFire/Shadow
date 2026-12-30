#pragma once
#include "World.hpp"

namespace win {
// Physical display pixels, including the last visible pixel. The work area
// only masks shell controls. Its top and bottom are not new play edges.
struct PointerRegion {
    bool edge = false;
    bool taskbar = false;
    bool shell = false;
    bool skipEdge = false;
    static bool trayClass(const wchar_t *);
    static PointerRegion classify(const Display &, POINT, const wchar_t *root, const wchar_t *hit,
                                  bool protectedSurface);
    static PointerRegion at(const Display &, POINT, bool protectedSurface);
    bool observe(Manners &, Shape, bool moved, int reports, bool pressed, double elapsed) const;
    SCPoint target(const Display &, POINT) const;
};
// Queried when display geometry is refreshed, never while animating.
unsigned autoHideEdges(HMONITOR, const RECT &);
} // namespace win
