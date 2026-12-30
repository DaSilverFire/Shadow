#pragma once

namespace win {
// One set of limits for the transparent window, the D3D scissor and
// occluder selection. At its widest, the bottom pin reaches 1.24 * 1.85
// inward from the display edge, or 1.354 from the anchor, before shading.
// Reserve the extra width only on the inward side of a lifted corner.
struct PaperBounds {
    double left, top, right, bottom;
    static constexpr PaperBounds around(double side, bool corner) {
        constexpr double half = 1.21, inward = 1.65;
        return {corner && side > 0 ? inward : half, corner ? 1.66 : 1.41,
                corner && side < 0 ? inward : half, .91};
    }
};
} // namespace win
