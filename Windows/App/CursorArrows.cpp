#include "CursorArrows.hpp"
#include "Pointer.hpp"

namespace win {
Arrow standardArrow(DWORD cursor) {
    switch (cursor) {
    case 32514:
        return Arrow::Wait;
    case 32515:
        return Arrow::Precision;
    case 32516:
        return Arrow::Up;
    case 32648:
        return Arrow::Unavailable;
    case 32649:
        return Arrow::Link;
    case 32650:
        return Arrow::Working;
    case 32651:
        return Arrow::Help;
    case 32671:
        return Arrow::Location;
    case 32672:
        return Arrow::Person;
    case 32642:
        return Arrow::Falling; // IDC_SIZENWSE
    case 32643:
        return Arrow::Rising; // IDC_SIZENESW
    case 32644:
        return Arrow::Horizontal; // IDC_SIZEWE
    case 32645:
        return Arrow::Vertical; // IDC_SIZENS
    case 32646:
        return Arrow::Move; // IDC_SIZEALL
    default:
        return Arrow::None;
    }
}
Arrow hitArrow(LRESULT hit, bool titleBars) {
    switch (hit) {
    case HTLEFT:
    case HTRIGHT:
        return Arrow::Horizontal;
    case HTTOP:
    case HTBOTTOM:
        return Arrow::Vertical;
    case HTTOPLEFT:
    case HTBOTTOMRIGHT:
    case HTGROWBOX:
        return Arrow::Falling;
    case HTTOPRIGHT:
    case HTBOTTOMLEFT:
        return Arrow::Rising;
    case HTCAPTION:
        return titleBars ? Arrow::Move : Arrow::None;
    default:
        return Arrow::None;
    }
}

namespace {
double segment(double x, double y, double ax, double ay, double bx, double by) {
    const double dx = bx - ax, dy = by - ay;
    const double k = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0., 1.);
    return std::hypot(x - ax - k * dx, y - ay - k * dy);
}
// Signed distance to one arrowhead and its half of the shaft. Rotating the
// geometry before sampling keeps both diagonals as crisp as the straight ones.
double arm(double x, double y, double tip, bool open, bool move) {
    x = std::abs(x);
    y = std::abs(y);
    const double d = tip * (move ? .31 : .40), b = tip - d, width = d * (move ? .80 : .88);
    const double stroke = segment(x, y, 0, 0, b + d * .68, 0) - .97;
    const double slash = segment(x, y, b, width, tip, 0);
    if (open)
        return std::min(stroke, slash - 1.07);
    const double head = std::min(slash, std::hypot(x - b, std::max(0., y - width)));
    const bool inside = x >= b && y * d <= (tip - x) * width;
    return std::min(stroke, (inside ? -head : head) - .46);
}
struct Palette {
    uint32_t light, dark, accent;
    explicit Palette(const DotStyle &s)
        : light(s.outer.value_or(DotStyle::cream)), dark(s.outline.value_or(DotStyle::ink)),
          accent(s.inner.value_or(DotStyle::gold)) {}
    void write(uint8_t *p, double distance, double scale, double facing = 1.) const {
        auto fill = [](double radius) { return std::clamp(radius + .5, 0., 1.); };
        const double edge = fill((1.92 - distance) * scale), rim = fill((1.03 - distance) * scale);
        const double main = fill(-distance * scale);
        for (int c = 0; c < 3; ++c) {
            const double a = (light >> (8 * c)) & 255, b = (dark >> (8 * c)) & 255,
                         k = (accent >> (8 * c)) & 255;
            p[c] = uint8_t(std::lround(mix(mix(a, b, rim), mix(a, k, facing), main)));
        }
        p[3] = uint8_t(std::lround(255 * edge));
    }
};
// The two short arcs leave the dot, its click point and a gap of clear
// pixels intact. Draw once per cursor style or DPI change, not per frame.
vector<uint8_t> linkDot(int side, const DotStyle &style) {
    auto link = style;
    link.decor = {}; // The interaction mark stays a dot with two arcs.
    auto data = Pointer::picture(side, link);
    const Palette ink(style);
    const double scale = side / 32.;
    const double r = style.radius() + 3.25;
    constexpr double angle = 25 * pi / 180;
    const double xTip = r * std::cos(angle), yTip = r * std::sin(angle);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            auto *pixel = data.data() + 4 * size_t(y * side + x);
            if (pixel[3])
                continue;
            const double u = std::abs(x - side / 2) / scale, v = std::abs(y - side / 2) / scale;
            const double d = v * xTip <= u * yTip ? std::abs(std::hypot(u, v) - r)
                                                  : std::hypot(u - xTip, v - yTip);
            ink.write(pixel, (d - .56) / .65, scale * .65);
        }
    return data;
}
// Each symbol has a dark keyline and a pale rim. The working end of
// the tool stays on pixel (side/2, side/2) even at fractional scale.
double symbol(Arrow role, double x, double y) {
    const double r = std::hypot(x, y);
    switch (role) {
    case Arrow::Precision:
        return std::min({r - 1.16, std::abs(r - 4.) - .50,
                         segment(std::abs(x), std::abs(y), 4, 0, 10.4, 0) - .62,
                         segment(std::abs(y), std::abs(x), 4, 0, 10.4, 0) - .62});
    case Arrow::Up:
        return std::min({r - 1.47, segment(x, y, 0, .35, 0, 10.6) - 1.,
                         segment(std::abs(x), y, 0, 0, 5.3, 5.5) - 1.24});
    case Arrow::Unavailable:
        return std::min(std::abs(r - 8.15) - 1.22, segment(x, y, -5.65, -5.65, 5.65, 5.65) - 1.07);
    case Arrow::Wait:
        return std::min({r - 1.71, segment(std::abs(x), std::abs(y), .05, 8.4, 5.86, 8.4) - 1.04,
                         segment(std::abs(x), std::abs(y), .0, .0, 5.2, 7.4) - 1.02});
    case Arrow::Working: {
        const double a = x - 6.8, b = y + 6.8;
        const double arc = a > .05 && b > .05
                               ? std::min(std::hypot(a, b - 3.55), std::hypot(a - 3.55, b))
                               : std::abs(std::hypot(a, b) - 3.55);
        return std::min(r - 2.85, arc - 1.04);
    }
    case Arrow::Help: {
        const double a = x - 7.35, b = y + 7.51;
        double curve = b > 0 && a < .0 ? 100 : std::abs(std::hypot(a, b) - 2.86);
        return std::min({r - 2.86, curve - .92, segment(a, b, 0., 2.85, -.23, 4.8) - .97,
                         std::hypot(a + .23, b - 8.6) - 1.13});
    }
    case Arrow::Location:
        return std::min({r - 1.47, segment(std::abs(x), y, 0., 0., 4.18, -5.82) - 1.11,
                         std::abs(std::hypot(x, y + 7.17) - 4.36) - 1.08});
    case Arrow::Person:
        return std::min({r - 2.39, std::hypot(x - 6.34, y + 8.03) - 2.94,
                         std::hypot((x - 6.34) * .64, y + 1.60) - 2.87});
    default:
        return 100;
    }
}
vector<uint8_t> draw(int side, Arrow kind, double scale, const DotStyle &style, const ArrowHint *under) {
    vector<uint8_t> data(size_t(side) * side * 4);
    const Palette ink(style);
    const double tip = style.arrows.span() * .5 - (style.arrows.open ? 2.85 : 2.32);
    const bool diagonal = kind == Arrow::Falling || kind == Arrow::Rising;
    const bool split = under && under->split();
    for (int j = 0; j < side; ++j)
        for (int i = 0; i < side; ++i) {
            double x = (i - side / 2) / scale, y = (j - side / 2) / scale;
            if (diagonal) {
                const double k = kind == Arrow::Falling ? y : -y;
                y = (k - x) * .7071067811865476;
                x = (x + k) * .7071067811865476;
            } else if (kind == Arrow::Vertical || kind == Arrow::Row)
                std::swap(x, y);
            auto *pixel = data.data() + size_t(j * side + i) * 4;
            if (!under && kind >= Arrow::Wait) {
                ink.write(pixel, symbol(kind, x, y), scale);
            } else if (split) {
                // An app-owned pointer is already above the overlay. Frame
                // its two bars with one contrasting grip, leaving the actual
                // lines and arrow tips to the app. Keep their native hot spot.
                const double w = (kind == Arrow::Column ? under->wide : under->high) * .5 / scale;
                const double h = (kind == Arrow::Column ? under->high : under->wide) * .5 / scale;
                const double u = std::abs(x), v = std::abs(y);
                const double radius = std::clamp(h * .22, 1., 2.);
                const double stem =
                    std::hypot(std::max(0., u - w + .4), std::max(0., v - h * .18)) - 1.15;
                const double handle =
                    std::hypot(std::max(0., u - 1.6), std::max(0., v - h + .35)) - radius;
                const double cap = (std::abs(u - w * .80) + v * .80) - std::max(3.8, w * .42);
                ink.write(pixel, std::min({handle, stem, cap}), scale,
                          std::clamp((u - 2.5) / 3., .0, 1.));
            } else {
                // Extend the points past a deliberately enlarged dot on a title bar.
                const double reach = under ? std::max(tip, style.radius() + 6.3) : tip;
                double d = arm(x, y, reach, style.arrows.open, kind == Arrow::Move);
                if (kind == Arrow::Move)
                    d = std::min(d, arm(y, x, reach, style.arrows.open, true));
                if (!under)
                    d = std::min(d, std::hypot(x, y) - 1.85);
                ink.write(pixel, d, scale);
            }
        }
    return data;
}
// A short two-pass distance transform keeps a continuous border under
// the client's actual glyph, including fingers, the lens stem and the
// small '+' or link on a drag cursor. Only recomputed when the tool changes.
vector<uint8_t> accent(int side, const ArrowHint &hint, double scale, const DotStyle &style) {
    vector<uint8_t> pixels(size_t(side) * side * 4);
    if (!hint.outline || hint.outline->size() != size_t(hint.wide) * hint.high || side < hint.wide + 2 ||
        side < hint.high + 2 || scale <= 0)
        return pixels;
    vector<float> distance(size_t(side) * side, float(side * 2));
    const int left = (side - hint.wide) / 2, top = (side - hint.high) / 2;
    for (int y = 0; y < hint.high; ++y)
        for (int x = 0; x < hint.wide; ++x)
            if ((*hint.outline)[y * hint.wide + x])
                distance[(y + top) * side + left + x] = 0;
    for (int step : {1, -1}) {
        const int start = step > 0 ? 1 : side - 2, end = step > 0 ? side - 1 : 0;
        for (int y = start; y != end; y += step)
            for (int x = start; x != end; x += step) {
                const int n = y * side + x, prev = n - step * side;
                distance[n] =
                    std::min({distance[n], distance[n - step] + 1.f, distance[prev] + 1.f,
                              distance[prev - 1] + 1.41421356f, distance[prev + 1] + 1.41421356f});
            }
    }
    const Palette ink(style);
    const bool glove = hint.shape == Arrow::Grab || hint.shape == Arrow::Grabbing;
    const bool lens = hint.shape == Arrow::ZoomIn || hint.shape == Arrow::ZoomOut;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const int n = y * side + x;
            const double u = (x - side / 2) / scale, v = (y - side / 2) / scale;
            double d = (distance[n] - .5) / scale - (glove ? 2.1 : lens ? 1.74 : 1.56);
            // Fitted cuff, with a lighter piping across the wrist.
            double hue = 1.;
            if (glove) {
                const double hem = v - .5 * hint.high / scale - 2.32;
                d = std::min(d, segment(u, hem, -3.88, 0, 3.88, 0) - 1.67);
                if (std::abs(hem + .6) < .45 && std::abs(u) < 3.85)
                    hue = .18;
            } else if (lens) {
                const double tip = hint.wide * .5 / scale;
                const double cx = hint.dx / scale, cy = hint.dy / scale;
                const double radius = std::clamp(tip - cx + .48, 5.4, 9.);
                d = std::min(d, std::hypot(u + cx, v + cy) - radius - 1.86);
                d = std::min(d, segment(u, v, tip - 3.4, tip - 3.4, tip + 2.1, tip + 2.1) - 2.23);
                // A small highlight on the rim, clear of both +/- and the tip.
                if (std::hypot(u + cx + radius * .69, v + cy + radius * .76) < 1.38)
                    hue = .08;
            }
            ink.write(pixels.data() + n * 4, d, scale, hue);
        }
    return pixels;
}
} // namespace
double ArrowHint::unit(double system) const {
    if (split())
        return std::max(wide, high) / 21.;
    // Match the *observed* size. Some viewers don't rescale a legacy cursor
    // when crossing monitors, even when their window has picked up the new DPI.
    if (!outline)
        return system;
    const int width = std::max(wide, high);
    return std::clamp(width / 18., .75, 8.);
}
// The arrow point and the index fingertip are the actual click locations.
// Draw into straight-alpha BGRA for CreateIconIndirect, like the other roles.
vector<uint8_t> themePixels(int side, bool link, const DotStyle &style) {
    const auto hot = Pointer::hotspot(link ? 32649 : 32512, side, style);
    // Keep every slider step distinct, with room for the cuff and outline.
    const double k = side / 40. * (.8 + (std::clamp(style.diameter, 8., 14.) - 8.) * .065);
    const bool dart = style.theme == 2 || style.theme == 5;
    const bool round = style.theme == 3 || style.theme == 4;
    const SCPoint classic[]{{0,0}, {16.4,14.4}, {9.2,14.4}, {12.7,21.7},
                            {8.3,23.7}, {4.8,16.4}, {0,21.3}};
    const SCPoint wedge[]{{0,0}, {18,14}, {9.5,14.6}, {4.2,21}};
    const SCPoint leaf[]{{0,0}, {6,4.5}, {12,9.4}, {16.3,13.6}, {16.8,14.9}, {15.2,15.5},
                         {9.4,15}, {12,21}, {11.4,22.8}, {10,23.2}, {8,22.6}, {5,16.6},
                         {1.7,19.6}, {.4,20}, {0,19.6}};
    const auto outline = [](const auto &path, double x, double y) {
        bool inside = false;
        double nearest = 100;
        auto a = path[std::size(path) - 1];
        for (const auto b : path) {
            nearest = std::min(nearest, segment(x, y, a.x, a.y, b.x, b.y));
            if ((a.y > y) != (b.y > y) && x < a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y))
                inside = !inside;
            a = b;
        }
        return inside ? -nearest : nearest;
    };
    const Palette ink(style);
    vector<uint8_t> data(size_t(side) * side * 4);
    for (int j = 0; j < side; ++j)
        for (int i = 0; i < side; ++i) {
            const double x = (i - hot.x) / k, y = (j - hot.y) / k;
            auto *pixel = data.data() + size_t(j * side + i) * 4;
            if (link) {
                const double palm = std::max(std::abs(x - 5.45) - 6.35, std::abs(y - 14.8) - 5.05) - 1.35;
                const double thumb = segment(x, y, -5.15, 12.2, 1.9, 20.1) - 1.98;
                double hand = std::min({palm, thumb, segment(x, y, 0, 2.05, 0, 14) - 2.05});
                for (int finger = 0; finger < 3; ++finger) {
                    const double at = 4.05 + finger * 3.65;
                    hand = std::min(hand, segment(x, y, at, 8 + finger, at, 12.5) - 1.96);
                }
                const double cuff = std::hypot(std::max(0., std::abs(x - 5.5) - 4.05),
                                               std::max(0., std::abs(y - 22) - .45)) - 1.7;
                ink.write(pixel, std::min(hand, cuff), k, cuff < 0);
                if (cuff <= 1.03 && y > 17)
                    ink.write(pixel, cuff, k);
            } else {
                const double d = dart ? outline(wedge, x, y) : round ? outline(leaf, x, y)
                                                                      : outline(classic, x, y);
                const double glint = segment(x, y, 3, 6, dart ? 4.7 : 3, 13);
                ink.write(pixel, d, k, 1. - .84 * std::clamp((.64 - glint) * k + .5, 0., 1.));
            }
        }
    return data;
}
vector<uint8_t> arrowPixels(int side, Arrow kind, const DotStyle &style) {
    if (kind == Arrow::Link)
        return linkDot(side, style);
    return draw(side, kind, side / 32., style, nullptr);
}
vector<uint8_t> hintPixels(int side, ArrowHint hint, double unit, const DotStyle &style) {
    if (hint.shape == Arrow::Link)
        return linkDot(side, style);
    return hint.outline ? accent(side, hint, unit, style) : draw(side, hint.shape, unit, style, &hint);
}
} // namespace win
