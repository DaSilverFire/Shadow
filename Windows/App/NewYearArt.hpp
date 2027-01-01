#pragma once
#include "Ui.hpp"

namespace win {
inline int celebrationYear() {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    return sc_new_year_number(time.wYear, time.wMonth);
}

// Same ordered drawing and logical coordinates in the chooser, preview and export.
namespace photo {
bool paintNewYear(Ui &, const Box &, int year, double seconds);
} // namespace photo
void jumpSparks(Ui &, Spot origin, double unit, double phase);
} // namespace win
