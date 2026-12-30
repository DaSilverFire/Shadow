#pragma once
// Exercise the actual Windows planner on a synthetic display left of the
// origin. Keep every tick, including the walk to the corner and the settle.
#include "Wander.hpp"
#include "Pets.hpp"
#include <stdexcept>

namespace win::paperTest {
struct Crossing {
    static constexpr SCDisplay screen{-640, 111, 640, 360};
    static constexpr double height = 106;
    vector<Wander::Frame> ticks;
    std::array<int, 3> first{-1, -1, -1}, count{};
    int start = 0, end = 0;
    Crossing(const Cat &cat, int side, double tempo = 1.) {
        Wander path(1207);
        const SCPoint origin{screen.left + screen.width * (.5 + .14 * side),
                             screen.top + screen.height * .63};
        path.setPet(cat.name);
        path.start(screen, height, origin, side, cat.motion());
        path.observe({}, 0);
        path.tryMove(Wander::Dive);
        int previous = -1;
        for (int i = 0; i < 2400; ++i) {
            const auto f = path.advance(1. / 60, tempo, origin, {}, true);
            ticks.push_back(f);
            if (f.underground()) {
                const int group = f.move - Wander::Dive;
                if (group < previous || group > previous + 1 || group < 0 || group >= 3)
                    throw std::runtime_error("paper phases out of order");
                if (!count[group]) first[group] = i;
                if (first[group] + count[group] != i ||
                    (previous >= 0 && previous != group && first[previous] + count[previous] != i))
                    throw std::runtime_error("interrupted paper route");
                if (group != 1 && f.direction != (group == 0 ? side : -side))
                    throw std::runtime_error("unexpected paper corner");
                ++count[group];
                previous = group;
                if (group == 2) end = i + 34;
            }
            if (end > 0 && i >= end) break;
        }
        if (first[0] < 0 || end == 0 || int(ticks.size()) <= end ||
            *std::min_element(count.begin(), count.end()) < 10)
            throw std::runtime_error("incomplete paper crossing");
        start = std::max(0, first[0] - 46);
    }
    int sample(int group, double k) const { return first[group] + int(k * (count[group] - 1)); }
};
} // namespace win::paperTest
