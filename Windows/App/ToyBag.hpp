#pragma once
#include "Base.hpp"
#include <random>

namespace win {
using Item = SCRoamToy;
constexpr std::array<Item, 8> shelfItems{SCRoamBall,    SCRoamFood,  SCRoamBubbles,   SCRoamMouse,
                                         SCRoamFeather, SCRoamLaser, SCRoamButterfly, SCRoamBox};

// Peek before handing a choice to the planner. Interrupted walks, a new
// monitor and visits from the pointer must not spend a turn with a toy.
class ToyBag {
    std::array<Item, 8> bag{};
    int left = 0;
    Item last = SCRoamNone;

  public:
    Item peek(std::mt19937 &rng) {
        if (!left) {
            bag = shelfItems;
            std::shuffle(bag.begin(), bag.end(), rng);
            if (bag.back() == last)
                std::swap(bag.front(), bag.back());
            left = int(bag.size());
        }
        return bag[size_t(left - 1)];
    }
    Item draw(std::mt19937 &rng) {
        last = peek(rng);
        --left;
        return last;
    }
};
} // namespace win
