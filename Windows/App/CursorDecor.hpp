#pragma once
#include "Ui.hpp"
#include "Dot.hpp"

namespace win {
// The control room and the desktop share the same glyphs and short-lived
// marks. Neither needs to subscribe to input or retain a history of clicks.
Art tipArt(Ui &, const DotStyle &);
class CursorEffects {
    struct Mark {
        Spot at, direction;
        double time = 0;
        int sign = 0;
    };
    DotStyle style;
    std::deque<Mark> prints, touches;
    std::optional<Spot> prior;
    double last = -1, stamp = -1;
    int step = 1;
    double meteorSpeed = 0, meteorTravel = 0;
    std::array<Art, 4> symbols;
    double trailTime() const;
    double clickTime() const;
    void meteor(Ui &, Spot origin, Spot current, double time, uint32_t color) const;
    void ribbon(Ui &, Spot origin, Spot current, double time, uint32_t color, uint32_t edge) const;

  public:
    void stop();
    bool visit(Spot, const DotStyle &, bool click, double time);
    void draw(Ui &, Spot origin, Spot current, double time);
    size_t tracks() const { return prints.size(); }
    size_t clicks() const { return touches.size(); }
};
} // namespace win
