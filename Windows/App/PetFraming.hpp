#pragma once
#include "Ui.hpp"

namespace win {
/// Where he stands in a round picture, so that a whole turn of what he does fits into it. A wagging
/// tail must neither be cut off nor move the camera.
struct Framing {
    uint64_t body = 0;
    int clip = -1;
    bool tall = false, costumed = false;
    Eyewear glasses = Eyewear::none;
    double yaw = 0, scale = 1;
    Spot middle;
    static double first(int clip) { return clip == SCDuck ? .405 : clip == SCBoth ? .191 : .085; }
    void look(const Cat &c, int what, double to) {
        if (body == c.body && clip == what && yaw == to && tall == c.finish.tall() &&
            costumed == bool(c.finish.meme) && glasses == c.finish.glasses)
            return;
        body = c.body, clip = what, yaw = to, tall = c.finish.tall();
        costumed = c.finish.meme != 0;
        glasses = c.finish.glasses;
        const int samples = what == SCBoth || what == SCDuck ? 1 : 24;
        const double cy = std::cos(to), sy = std::sin(to);
        // The head's contact shadow falls short of the snout and glasses in profile.
        // Use the same allowance in the editor, the outfit tiles and exported poses.
        const bool longNose = c.name == L"Frankie";
        const double snout = longNose ? .242 : c.dog ? .108 : 0.;
        const double rim = glasses == Eyewear::none ? 0. : .138;
        const double clearance = std::max(snout, rim) * (.67 + .33 * std::abs(sy));
        double left = 0, right = 0, up = 0, down = 0;
        for (int i = 0; i < samples; i++) {
            SCPortrait p{};
            sc_model_portrait(c.motion(), what, samples == 1 ? first(what) : double(i) / samples, to, 1, &p);
            for (int j = 0; j < p.poolCount; j++) {
                const double x = p.pools[j][0], y = p.pools[j][1], z = p.pools[j][2], radius = p.pools[j][3] + (j >= 7 ? .20 : .12);
                const double across = x * cy - y * sy, high = z * std::cos(p.elevation) + (x * sy + y * cy) * std::sin(p.elevation);
                const double reach = radius + (j == 2 ? clearance : 0.);
                left = std::max(left, (reach - across) * p.span);
                right = std::max(right, (across + reach) * p.span);
                const double crown = c.longEars() ? (tall ? .882 : .78) : (tall ? .495 : .36);
                up = std::max(up, (high + radius + (j == 2 ? crown : 0)) * p.span);
                down = std::max(down, (radius - high) * p.span);
            }
        }
        const double most = c.imported ? .68 : costumed ? .70 : samples == 1 ? 1.10 : .83;
        const double margin = longNose ? .862 : c.dog ? .90 : .92;
        scale = std::min(most, margin / std::max({.001, left + right, up + down}));
        middle = {.5 + (left - right) * scale * .5, .5 + (up - down) * scale * .5};
    }
};
} // namespace win
