#include "NewYearArt.hpp"

namespace win {
namespace {
Colour color(uint32_t rgb, double opacity) {
    return {float(rgb >> 16 & 255) / 255, float(rgb >> 8 & 255) / 255, float(rgb & 255) / 255,
            float(opacity)};
}

} // namespace

// Match the Mac jump choreography in screen space. The local Y axis points
// down on Windows. The origin is held still as the body rises and falls.
void jumpSparks(Ui &u, Spot origin, double unit, double phase) {
    if (!(phase >= 0 && phase < 1 && unit > 0))
        return;
    constexpr uint32_t palette[]{0xffcf60, 0xff769e, 0x42e3d3, 0xfff6ca};
    enum Shape { Star, Ember, Ribbon };
    const auto mark = [&](Spot at, double size, double angle, double alpha, int tint, Shape shape,
                          double fold = 1.) {
        if (alpha <= .01)
            return;
        const auto shade = color(0, alpha * .28), ink = color(palette[tint], alpha);
        if (shape == Ember) {
            u.disc(at, size, ink);
            return;
        }
        const double c = std::cos(angle), s = std::sin(angle);
        const auto place = [&](double x, double y) -> Spot {
            return {at.x + size * (c * x - s * y * fold), at.y - size * (s * x + c * y * fold)};
        };
        vector<Spot> path;
        if (shape == Ribbon)
            path = {place(-1, -.28), place(1, -.28), place(1, .28), place(-1, .28)};
        else
            for (int i = 0; i < 8; ++i) {
                const double a = i * pi / 4, r = i % 2 ? .31 : 1.;
                path.push_back(place(r * std::cos(a), r * std::sin(a)));
            }
        auto shadow = path;
        for (auto &p : shadow)
            p.y += size * .12;
        u.shape(shadow, shade);
        u.shape(path, ink);
    };
    for (int side : {-1, 1}) {
        const int tint = side < 0 ? 1 : 2;
        const double burst = side < 0 ? .382 : .431;
        const double x = origin.x + side * .52 * unit, y = origin.y - (side < 0 ? .39 : .32) * unit;
        const double t = (phase - burst) / .525;
        if (t < 0) {
            for (int i = 5; i >= 0; --i) {
                const double k = 1 + (phase - burst - i * .016) / .234;
                if (k <= 0)
                    continue;
                const double left = 1 - k;
                mark({x - side * unit * .23 * left, y + unit * .59 * left * left},
                     std::max(1., unit * (i == 0 ? .054 : .022) / (1 + i * .25)), side * k * 2,
                     std::min(1., 5 * k) * (1 - .15 * i), i ? tint : 3, i ? Ember : Star);
            }
        } else if (t < 1) {
            const double spread = 1 - std::pow(1 - t, 4), fade = std::min(1., (1 - t) * 3);
            mark({x, y}, unit * (.06 + .1 * std::sin(std::min(t * 8, pi))), -side * t, 1 - 3.1 * t, 3, Star);
            for (int i = 0; i < 14; ++i) {
                const bool strip = i % 2 == 0;
                const double a = (i + side * .33) * pi / 7;
                const double r = (strip ? .305 : .19) * unit * spread;
                const double drift = std::sin(t * 8 + 3 * a) * unit * .036 * t;
                mark({x + std::cos(a) * r + drift, y - std::sin(a) * r + (.42 + .13 * std::sin(6 * a)) * t * t * unit},
                     std::max(1.9, unit * (strip ? .044 : .036)),
                     strip ? a + side * 7 * t * t : .32 * std::sin(a + t * 9),
                     fade * std::min(1., t * 15), i % 3 == 0 ? 0 : strip ? tint : 3, strip ? Ribbon : Star,
                     strip ? .35 + .65 * std::abs(std::cos(t * 11 + a)) : 1.);
            }
        }
    }
}
} // namespace win
