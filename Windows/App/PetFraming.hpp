#pragma once
#include "Ui.hpp"

namespace win {
/// Where he stands in a round picture, so that a whole turn of what he does fits into it. A wagging
/// tail must neither be cut off nor move the camera.
struct Framing {
    uint64_t body = 0;
    int clip = -1;
    bool tall = false, costumed = false;
    double yaw = 0, scale = 1;
    Spot middle;
    static double first(int clip) { return clip == SCDuck ? .405 : clip == SCBoth ? .191 : .085; }
    void look(const Cat &c, int what, double to) {
        if (body == c.body && clip == what && yaw == to && tall == c.finish.tall() && costumed == bool(c.finish.meme))
            return;
        body = c.body, clip = what, yaw = to, tall = c.finish.tall();
        costumed = c.finish.meme != 0;
        const int samples = what == SCBoth || what == SCDuck ? 1 : 24;
        const double cy = std::cos(to), sy = std::sin(to);
        double left = 0, right = 0, up = 0, down = 0;
        for (int i = 0; i < samples; i++) {
            SCPortrait p{};
            sc_model_portrait(c.motion(), what, samples == 1 ? first(what) : double(i) / samples, to, 1, &p);
            for (int j = 0; j < p.poolCount; j++) {
                const double x = p.pools[j][0], y = p.pools[j][1], z = p.pools[j][2], radius = p.pools[j][3] + (j >= 7 ? .20 : .12);
                const double across = x * cy - y * sy, high = z * std::cos(p.elevation) + (x * sy + y * cy) * std::sin(p.elevation);
                left = std::max(left, (radius - across) * p.span);
                right = std::max(right, (across + radius) * p.span);
                const double crown = c.longEars() ? (tall ? .882 : .78) : (tall ? .495 : .36);
                up = std::max(up, (high + radius + (j == 2 ? crown : 0)) * p.span);
                down = std::max(down, (radius - high) * p.span);
            }
        }
        const double most = c.imported ? .68 : costumed ? .70 : samples == 1 ? 1.10 : .83;
        scale = std::min({most, .92 / std::max(.001, left + right), .92 / std::max(.001, up + down)});
        middle = {.5 + (left - right) * scale * .5, .5 + (up - down) * scale * .5};
    }
};
} // namespace win
