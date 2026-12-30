#pragma once
#include "Dot.hpp"

namespace win {
// Standard roles use the hardware cursor. A client can supply private
// artwork for zooming, grabbing and scrolling. We accent its actual outline
// on the same click-through layer used for split handles.
enum class Arrow {
    None,
    Horizontal,
    Vertical,
    Falling,
    Rising,
    Move,
    Column,
    Row,
    Wait,
    Precision,
    Up,
    Unavailable,
    Link,
    Working,
    Help,
    Location,
    Person,
    ZoomIn,
    ZoomOut,
    Grab,
    Grabbing,
    Copy,
    Alias,
    Pan,
    Cell,
    VerticalText,
    Tool,
    Menu,
    Remove,
    Dot
};
struct ArrowHint {
    Arrow shape = Arrow::None;
    int wide = 0, high = 0, dx = 0, dy = 0; // private cursor silhouette, relative to its hot spot
    std::shared_ptr<const vector<uint8_t>> outline;
    double unit(double standard) const;
    bool operator==(const ArrowHint &) const = default;
    bool split() const { return shape == Arrow::Column || shape == Arrow::Row; }
};
Arrow standardArrow(DWORD cursor);
Arrow hitArrow(LRESULT hit, bool titleBars);
// Straight-alpha BGRA, click point at floor(side / 2) on both axes.
vector<uint8_t> arrowPixels(int side, Arrow, const DotStyle &);
// The hardware bitmap is centered on its active pixel. Larger offscreen
// samples use the same paths at an explicit number of pixels per point.
vector<uint8_t> toolPixels(int side, double scale, Arrow, const DotStyle &);
vector<uint8_t> writingPixels(int side, double scale, const DotStyle &, bool faint);
vector<uint8_t> handlePixels(int side, double scale, Arrow, const DotStyle &, bool onDot = false);
vector<uint8_t> themePixels(int side, bool link, const DotStyle &);
// The supplemental layer never owns a cursor or accepts input.
vector<uint8_t> hintPixels(int side, ArrowHint, double unit, const DotStyle &);
ArrowHint dividerShape(const vector<uint8_t> &mask, int w, int h, POINT hot);
ArrowHint clientCursor(HCURSOR cursor, bool desktopApp = false);
ArrowHint clientShape(const vector<uint8_t> &mask, const vector<uint8_t> &tone, int w, int h, POINT hot,
                      bool desktopApp = false);

class ArrowSensor {
  public:
    ArrowHint look(POINT, bool titleBars, bool down, double t, bool desktopApp = false);
    void reset() { *this = {}; }

  private:
    HWND owner = nullptr;
    POINT sampled{LONG_MIN, LONG_MIN};
    Arrow hit = Arrow::None, held = Arrow::None;
    double when = -1, retry = -1;
    bool pressed = false;
};
} // namespace win
