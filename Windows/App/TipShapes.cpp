#include "Dot.hpp"

namespace win {
namespace {
// Coordinates in the template use a unit radius and positive Y up. Build
// the two curved outlines once, independently of DPI, theme and rotation.
struct V {
    double x, y;
};
struct Outline {
    vector<V> p;
    explicit Outline(V start) : p{start} {}
    void cubic(V a, V b, V c) {
        const V origin = p.back();
        for (int j = 1; j <= 16; ++j) {
            const double v = j / 16., u = 1 - v;
            p.push_back(
                {u * u * u * origin.x + 3 * u * u * v * a.x + 3 * u * v * v * b.x + v * v * v * c.x,
                 u * u * u * origin.y + 3 * u * u * v * a.y + 3 * u * v * v * b.y + v * v * v * c.y});
        }
    }
    bool inside(double x, double y) const {
        bool fill = false;
        for (size_t i = 1; i < p.size(); ++i) {
            const auto a = p[i - 1], b = p[i];
            if ((a.y > y) != (b.y > y) && x < a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y))
                fill = !fill;
        }
        return fill;
    }
};
bool footprint(double x, double y, double border) {
    static const auto pad = [] {
        Outline p({0, .27});
        p.cubic({.38, .27}, {.66, -.26}, {.66, -.56});
        p.cubic({.66, -.99}, {.28, -.96}, {0, -.84});
        return p;
    }();
    const auto toe = [&](double cx, double cy, double rx, double ry) {
        const auto u = (x - cx) / (rx + border), v = (y - cy) / (ry + border);
        return u * u + v * v <= 1;
    };
    if (toe(.286, .707, .205, .272) || toe(.78, .285, .188, .245))
        return true;
    if (x > .66 + border || y > .27 + border)
        return false;
    if (pad.inside(x, y))
        return true;
    if (!border)
        return false;
    for (size_t i = 1; i < pad.p.size(); ++i) {
        const auto a = pad.p[i - 1], b = pad.p[i];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double f = std::clamp(((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy), 0., 1.);
        const double u = x - a.x - f * dx, v = y - a.y - f * dy;
        if (u * u + v * v <= border * border)
            return true;
    }
    return false;
}
bool contains(TipShape shape, double x, double y) {
    x = std::abs(x);
    if (x > 1 || std::abs(y) > 1)
        return false;
    if (shape == TipShape::Heart) {
        static const auto heart = [] {
            Outline p({0, -.98});
            p.cubic({.12, -.78}, {1, -.3}, {1, .32});
            p.cubic({1, .98}, {.36, 1.16}, {0, .65});
            return p;
        }();
        return heart.inside(x, y);
    }
    y = std::abs(y);
    switch (shape) {
    case TipShape::Square: {
        const double a = std::max(0., x - .55), b = std::max(0., y - .55);
        return a * a + b * b <= .45 * .45;
    }
    case TipShape::Diamond: {
        const double v = std::min(x, y), u = std::max(x, y);
        if (v >= .14)
            return u + v <= 1.04;
        const double t = (std::sqrt(.0064 + .24 * v) - .08) / .12;
        return u <= 1 - .1 * t * t;
    }
    case TipShape::Spark: {
        const double t = (1 + x - y) * .5;
        return x + y <= 1 - 1.12 * t * (1 - t);
    }
    case TipShape::Bloom: {
        const double dx = x - .285, dy = y - .57 * .866025403784;
        return x * x + y * y <= .25 || (x - .57) * (x - .57) + y * y <= .43 * .43 ||
               dx * dx + dy * dy <= .43 * .43;
    }
    default:
        return x * x + y * y <= 1;
    }
}
// Label a sample as outer rim, outline, center or clear.
int paint(TipShape shape, double x, double y, double ratio, double inner) {
    if (shape == TipShape::Paw) {
        const auto line = .055 + .23 * (1 - ratio);
        const double scale = 1 - line;
        x = std::abs(x) / scale;
        y /= scale;
        if (footprint(x, y, 0))
            return 3;
        if (footprint(x, y, .67 * line / scale))
            return 2;
        return footprint(x, y, line / scale) ? 1 : 0;
    }
    if (!contains(shape, x, y))
        return 0;
    if (!contains(shape, x / ratio, y / ratio))
        return 1;
    if (shape == TipShape::Bloom)
        return x * x + y * y <= .58 * .58 * ratio * ratio ? 3 : 2;
    return contains(shape, x / inner, y / inner) ? 3 : 2;
}
} // namespace
vector<uint8_t> tipPixels(const DotStyle &s, int side, double scale, double time) {
    if (side < 1 || side > 1024 || !(scale > 0))
        return {};
    vector<uint8_t> pixels(size_t(side) * side * 4);
    const double ratio = s.innerRadius() / s.radius();
    const double inner = std::max(.37, ratio - .76 * s.line() / s.radius());
    const uint32_t color[]{0, s.outer.value_or(DotStyle::cream), s.outline.value_or(DotStyle::ink),
                           s.inner.value_or(DotStyle::gold)};
    const double turn = s.decor.turn(time), radius = s.radius() * scale * s.decor.pulse(time);
    const double co = std::cos(turn) / radius, si = std::sin(turn) / radius;
    const int origin = side / 2, reach = int(std::ceil(radius * 1.27 + .5));
    const int lo = std::max(0, origin - reach), hi = std::min(side - 1, origin + reach);
    // Sample symmetrically about the center of the hot pixel. Keep straight
    // alpha here, including the thin outlines, for CreateIconIndirect.
    for (int y = lo; y <= hi; ++y)
        for (int x = lo; x <= hi; ++x) {
            int count[4]{};
            double white = 0, shade = 0;
            constexpr int n = 4;
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const double u = x - origin + (i + .5) / n - .5, v = y - origin + (j + .5) / n - .5;
                    const double tx = u * co + v * si, ty = u * si - v * co;
                    const int layer = paint(s.decor.shape, tx, ty, ratio, inner);
                    ++count[layer];
                    if (layer != 3 || (x == origin && y == origin))
                        continue;
                    // Match the enamel highlight of the stationary dot during a pulse and a spin.
                    const double span = s.decor.shape == TipShape::Paw
                                            ? .56
                                            : inner * (s.decor.shape == TipShape::Spark     ? .48
                                                       : s.decor.shape == TipShape::Diamond ? .75
                                                       : s.decor.shape == TipShape::Heart   ? .73
                                                                                            : 1.);
                    const double px =
                        (tx + (s.decor.shape == TipShape::Heart ? .19 * inner : 0.)) / span;
                    const double py = (ty + (s.decor.shape == TipShape::Paw     ? .25
                                             : s.decor.shape == TipShape::Heart ? -.18 * inner
                                                                                : 0.)) /
                                      span;
                    const double t = std::clamp(((px + .25) * .42 + (1 - py) * 2) / 4.1764, 0., 1.);
                    const double a = t < .46  ? mix(.55, .02, t / .46)
                                     : t < .6 ? .02 * (.6 - t) / .14
                                              : 0.;
                    const double b = t > .6 ? .32 * (t - .6) / .4 : 0.;
                    const double qx = px * std::cos(.58) + py * std::sin(.58),
                                 qy = py * std::cos(.58) - px * std::sin(.58);
                    auto inside = [](double x, double y) { return x * x + y * y <= 1; };
                    const double gloss = inside((qx + .06) / .35, (qy - .5) / .16)     ? .92
                                         : inside((qx - .575) / .115, (qy + .41) / .1) ? .44
                                                                                       : 0.;
                    white += a * (1 - gloss) + gloss;
                    shade += b * (1 - gloss);
                }
            if (count[0] == n * n)
                continue;
            const double a = count[1] * s.rim(), b = count[2], c = count[3], alpha = a + b + c;
            auto *dst = pixels.data() + size_t(y * side + x) * 4;
            for (int k = 0; k < 3; ++k) {
                const auto component = [&](int i) { return (color[i] >> (8 * k)) & 255; };
                dst[k] = uint8_t(std::lround((a * component(1) + (b + shade) * component(2) +
                                              (c - white - shade) * component(3) + white * 255) /
                                             alpha));
            }
            dst[3] = uint8_t(std::lround(255 * alpha / (n * n)));
        }
    return pixels;
}
} // namespace win
