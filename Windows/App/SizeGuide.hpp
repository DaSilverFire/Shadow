#pragma once
#include "Base.hpp"

namespace win {
// Preserve the exact slider value. Only choosing a preset changes the size.
struct SizeGuide {
    double stops[5];
    bool ink = false;
    int nearest(double value) const {
        for (int i = 0; i < 4; ++i)
            if (value < (stops[i] + stops[i + 1]) * .5)
                return i;
        return 4;
    }
    const wchar_t *label(double value) const {
        constexpr const wchar_t *sizes[] = {L"Tiny", L"Small", L"Medium", L"Large", L"Huge"};
        constexpr const wchar_t *weights[] = {L"Fine", L"Light", L"Medium", L"Bold", L"Heavy"};
        return (ink ? weights : sizes)[nearest(value)];
    }
};
inline constexpr SizeGuide petSize{{38, 60, 84, 108, 132}}, dotSize{{7, 9, 12, 15, 18}}, arrowSize{{20, 22, 24, 26, 28}},
    insideSize{{55, 65, 75, 80, 90}}, sightSize{{14, 20, 28, 40, 54}}, beamSize{{14, 17, 20, 26, 32}},
    penWeight{{1, 1.5, 2, 2.5, 3}, true};
} // namespace win
