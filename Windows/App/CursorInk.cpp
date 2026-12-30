#include "CursorArrows.hpp"

// CursorSymbols.swift in Windows logical pixels, with +y down. These tiny paths
// are rasterized on a role, palette or DPI change, never by the pet renderer.
// The same code works in the recovery-safe cursor path and headless checks,
// without a graphics device, a window, or a dependency on a system font.
namespace win {
namespace {
struct P {
    double x, y;
    P operator+(P b) const { return {x + b.x, y + b.y}; }
    P operator-(P b) const { return {x - b.x, y - b.y}; }
    P operator*(double k) const { return {x * k, y * k}; }
    double dot(P b) const { return x * b.x + y * b.y; }
    P rotate(double angle) const {
        const auto c = std::cos(angle), s = std::sin(angle);
        return {x * c - y * s, y * c + x * s};
    }
};
struct Trace : vector<P> {
    using vector<P>::vector;
    Trace &line(P p) {
        push_back(p);
        return *this;
    }
    Trace &close() { return line(front()); }
    Trace &quad(P b, P end) {
        const auto a = back();
        for (int i = 1; i <= 12; ++i) {
            const double t = i / 12., u = 1 - t;
            line(a * (u * u) + b * (2 * u * t) + end * (t * t));
        }
        return *this;
    }
    Trace &curve(P b, P c, P end) {
        const auto a = back();
        for (int i = 1; i <= 18; ++i) {
            const double t = i / 18., u = 1 - t;
            line(a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + end * (t * t * t));
        }
        return *this;
    }
    Trace &arc(P center, double radius, double a, double b) {
        const int count = std::max(8, int(std::ceil((b - a) * 14)));
        for (int i = 0; i <= count; ++i) {
            const double t = mix(a, b, double(i) / count);
            line(center + P{std::cos(t), std::sin(t)} * radius);
        }
        return *this;
    }
};
Trace oval(double x, double y, double rx, double ry, double angle = 0) {
    Trace path;
    for (int i = 0; i < 64; ++i) {
        const auto t = i * pi / 32;
        path.line(P{x, y} + P{rx * std::cos(t), ry * std::sin(t)}.rotate(angle));
    }
    return path.close();
}
Trace disc(double r) {
    return oval(0, 0, r, r);
}
Trace arc(double r, double a, double b) {
    return Trace().arc({0, 0}, r, a, b);
}
Trace box(double r, double c) {
    const double d = r - c;
    return Trace()
        .arc({d, d}, c, 0, pi / 2)
        .arc({-d, d}, c, pi / 2, pi)
        .arc({-d, -d}, c, pi, 1.5 * pi)
        .arc({d, -d}, c, 1.5 * pi, 2 * pi)
        .close();
}
Trace star(double x, double y, double r, double h = 0) {
    if (!h)
        h = r;
    return Trace{{x, y - h}}
        .quad({x + .18 * r, y - .18 * h}, {x + r, y})
        .quad({x + .18 * r, y + .18 * h}, {x, y + h})
        .quad({x - .18 * r, y + .18 * h}, {x - r, y})
        .quad({x - .18 * r, y - .18 * h}, {x, y - h});
}
struct Paint {
    uint32_t rgb;
    double a = 1;
    double light() const {
        return (.21 * (rgb >> 16 & 255) + .72 * (rgb >> 8 & 255) + .07 * (rgb & 255)) / 255.;
    }
    Paint opacity(double alpha) const { return {rgb, alpha}; }
};
struct Pixel {
    float b = 0, g = 0, r = 0, a = 0;
    void over(Paint paint) {
        const float t = float(paint.a);
        b = b * (1 - t) + (paint.rgb & 255) * t;
        g = g * (1 - t) + (paint.rgb >> 8 & 255) * t;
        r = r * (1 - t) + (paint.rgb >> 16 & 255) * t;
        a = a * (1 - t) + t;
    }
};

// Scan-convert fills. For strokes, union the capsules of adjacent segments
// before compositing, so translucent round joins cannot develop dark seams.
struct Ink {
    int side, n, stride;
    double k, center;
    Paint rim, ink, gold, detail;
    vector<Pixel> page;
    vector<uint8_t> mask;
    vector<int> touched;
    P offset{0, 0};
    double turn = 0, mirror = 1;
    Ink(int size, double scale, const DotStyle &style)
        : side(size), n(scale < 1.25  ? 6
                        : scale < 2.5 ? 4
                        : scale < 4   ? 3
                        : scale < 7   ? 2
                                      : 1),
          stride(n * size), k(scale * n), center((size / 2 + .5) * n - .5),
          rim{style.outer.value_or(DotStyle::cream), style.rim()},
          ink{style.outline.value_or(DotStyle::ink)}, gold{style.inner.value_or(DotStyle::gold)},
          detail(ink), page(stride * stride), mask(stride * stride) {
        const double contrast = std::abs(ink.light() - gold.light());
        if (contrast < .24 && std::abs(rim.light() - gold.light()) > contrast)
            detail = rim;
    }
    P at(P p) const { return (P{mirror * p.x, p.y}.rotate(turn) + offset) * k + P{center, center}; }
    int limit(double x) const { return std::clamp(int(std::ceil(x)), 0, stride); }
    void pen(const Trace &path, Paint color, double width) {
        const double r = width * k * .5;
        auto a = at(path.front());
        for (size_t j = 1; j < path.size(); ++j) {
            const P b = at(path[j]), d = b - a;
            const double inv = d.dot(d) > 0 ? 1 / d.dot(d) : 0;
            const int l = limit(std::min(a.x, b.x) - r), end = limit(std::max(a.x, b.x) + r);
            const int top = limit(std::min(a.y, b.y) - r), bottom = limit(std::max(a.y, b.y) + r);
            for (int y = top; y < bottom; ++y)
                for (int x = l; x < end; ++x) {
                    const int i = y * stride + x;
                    if (mask[i])
                        continue;
                    const auto u = P{x - a.x, y - a.y};
                    const auto delta = u - d * std::clamp(u.dot(d) * inv, 0., 1.);
                    if (delta.dot(delta) <= r * r) {
                        mask[i] = 1;
                        touched.push_back(i);
                    }
                }
            a = b;
        }
        for (int i : touched) {
            page[i].over(color);
            mask[i] = 0;
        }
        touched.clear();
    }
    void fill(Trace path, Paint color, bool gloss = false) {
        P lo = path.front(), hi = lo;
        for (auto &v : path) {
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y)};
            hi = {std::max(hi.x, v.x), std::max(hi.y, v.y)};
            v = at(v);
        }
        const P light = at({mix(lo.x, hi.x, .28), lo.y});
        const P axis = at({mix(lo.x, hi.x, .68), hi.y}) - light;
        const double inv = axis.dot(axis) > 0 ? 1 / axis.dot(axis) : 0;
        double top = path.front().y, bottom = top;
        for (auto v : path) {
            top = std::min(top, v.y);
            bottom = std::max(bottom, v.y);
        }
        vector<double> cuts;
        for (int y = limit(top); y < limit(bottom); ++y) {
            auto a = path.back();
            cuts.clear();
            for (auto b : path) {
                if ((a.y > y) != (b.y > y))
                    cuts.push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
                a = b;
            }
            std::sort(cuts.begin(), cuts.end());
            for (size_t i = 1; i < cuts.size(); i += 2) {
                const int stop = limit(cuts[i]);
                for (int x = limit(cuts[i - 1]); x < stop; ++x) {
                    auto &p = page[y * stride + x];
                    p.over(color);
                    if (!gloss)
                        continue;
                    const double t = std::clamp(P{x - light.x, y - light.y}.dot(axis) * inv, 0., 1.);
                    if (t < .34)
                        p.over(rim.opacity(.43 * (1 - t / .34)));
                    if (t > .63)
                        p.over(ink.opacity(.23 * (t - .63) / .37));
                }
            }
        }
    }
    void enamel(const Trace &path) {
        pen(path, rim, 5.1);
        pen(path, ink, 2.95);
        fill(path, gold, true);
    }
    void stroke(std::initializer_list<Trace> paths, double width) {
        for (const auto &p : paths)
            pen(p, rim, width + 4.45);
        for (const auto &p : paths)
            pen(p, ink, width + 2.5);
        for (const auto &p : paths)
            pen(p, gold, width);
    }
    void gleam(double r) { pen(arc(r, 3.53, 4.16), rim, 1.04); }
    void glint(const Trace &path, double outer, double inner) {
        pen(path, rim, outer);
        pen(path, ink, inner);
        fill(path, gold);
    }
    vector<uint8_t> pixels(double alpha = 1) const {
        vector<uint8_t> data(side * side * 4);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                double b = 0, g = 0, r = 0, a = 0;
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i) {
                        const auto &p = page[(y * n + j) * stride + x * n + i];
                        b += p.b;
                        g += p.g;
                        r += p.r;
                        a += p.a;
                    }
                if (!a)
                    continue;
                auto *out = data.data() + 4 * (y * side + x);
                out[0] = uint8_t(std::lround(b / a));
                out[1] = uint8_t(std::lround(g / a));
                out[2] = uint8_t(std::lround(r / a));
                out[3] = uint8_t(std::lround(255 * a * alpha / (n * n)));
            }
        return data;
    }
    void openPaw();
    void curledPaw();
    void badge(Arrow, double);
    void tool(Arrow, double);
};

// Both paws turn about the same click, with the outline and pad fitted to
// each gesture separately. Do not shrink the spread paw to simulate a grip.
void Ink::openPaw() {
    turn = -.12;
    enamel(Trace{{0, -8}}
               .curve({2, -13.4}, {6.9, -11.5}, {6, -6.35})
               .curve({10.6, -9.5}, {13.3, -4}, {10.35, .1})
               .curve({8.8, 2.3}, {9.25, 10.3}, {0, 10})
               .curve({-9.25, 10.3}, {-8.8, 2.3}, {-10.35, .1})
               .curve({-13.3, -4}, {-10.6, -9.5}, {-6, -6.35})
               .curve({-6.9, -11.5}, {-2, -13.4}, {0, -8}));
    for (double s : {-1., 1.}) {
        fill(oval(s * 3, -6.30, 1.85, 2.67), detail);
        fill(oval(s * 8.05, -2.84, 1.66, 2.45, s * .47), detail);
    }
    fill(Trace{{-5, 3.4}}
             .curve({-4.2, 1.6}, {-2.6, -2.1}, {0, -2.1})
             .curve({2.6, -2.1}, {4.2, 1.6}, {5, 3.4})
             .curve({6.6, 7.55}, {3.4, 8.4}, {0, 6.5})
             .curve({-3.4, 8.4}, {-6.6, 7.55}, {-5, 3.4}),
         detail);
    const auto shine = detail.rgb == rim.rgb ? gold : rim;
    fill(oval(-3.55, -7.2, .72, .94), shine);
    fill(oval(-8.65, -3.3, .72, .88), shine);
    pen({{-2.5, 2.95}, {-1.25, 1.35}}, shine, 1.18);
}
void Ink::curledPaw() {
    turn = -.12;
    enamel(Trace{{0, -6.38}}
               .curve({1.69, -8.64}, {5.03, -8.21}, {5.51, -4.74})
               .curve({9.1, -5.94}, {11.67, -2.09}, {9.49, 1.02})
               .curve({8.1, 5.24}, {7.1, 9.8}, {0, 9.77})
               .curve({-7.1, 9.8}, {-8.1, 5.24}, {-9.49, 1.02})
               .curve({-11.67, -2.09}, {-9.1, -5.94}, {-5.51, -4.74})
               .curve({-5.03, -8.21}, {-1.69, -8.64}, {0, -6.38}));
    fill(Trace{{-4.8, 3.69}}
             .curve({-4.1, 1.2}, {-2.35, -1.16}, {0, -1.16})
             .curve({2.35, -1.16}, {4.1, 1.2}, {4.8, 3.69})
             .curve({6.2, 7.76}, {3.3, 8.08}, {0, 6.47})
             .curve({-3.3, 8.08}, {-6.2, 7.76}, {-4.8, 3.69}),
         detail);
    for (double s : {-1., 1.}) {
        mirror = s;
        const Trace fold = Trace{{10.04, -.46}}
                               .curve({9.68, 2.98}, {6.28, 4.70}, {4.32, 1.97})
                               .curve({2.15, 3.29}, {0, 1.59}, {0, -1.3});
        fill(fold, gold);
        fill(Trace{{9.68, -.31}}
                 .quad({6.78, 2.49}, {4.33, 1.72})
                 .curve({3.23, .46}, {.64, 1.45}, {0, -1.3})
                 .curve({0, 1.59}, {2.15, 3.29}, {4.32, 1.97})
                 .curve({6.28, 4.70}, {9.68, 2.98}, {10.04, -.46}),
             ink.opacity(.145));
        pen(fold, detail, 1.33);
        fill(Trace{{3.72, 2.21}}
                 .curve({4.99, 1.28}, {5.55, -.52}, {5.82, -3.75})
                 .quad({6.64, -.22}, {4.77, 2.52}),
             detail);
    }
    fill(Trace{{-.68, -1.21}}.quad({-.72, -4.02}, {0, -5.34}).quad({.72, -4.02}, {.68, -1.21}), detail);
    pen({{-2.52, 4.8}, {-1.8, 3.84}}, detail.rgb == rim.rgb ? gold : rim, 1.12);
    pen(Trace{{-3.75, -4.21}}.quad({-3.49, -5.36}, {-2.48, -5.8}), rim, 1.21);
}
void Ink::badge(Arrow role, double radius) {
    const auto r = std::clamp(radius, 4., 7.);
    enamel(disc(r));
    gleam(r - 1.3);
    offset = {5 + r * .78, 5 + r * .78};
    if (role == Arrow::Copy || role == Arrow::Menu) {
        enamel(box(6.3, 2.7));
        pen({{-4.4, -5.05}, {-2.45, -5.05}}, rim, .78);
    } else {
        enamel(disc(6.9));
        gleam(5.55);
    }
    switch (role) {
    case Arrow::Help:
        pen(Trace{{-2.10, -1.99}}.curve({-.95, -6.15}, {5., -2.55}, {0, .85}).line({0, 1.16}), detail,
            1.95);
        fill(oval(0, 3.6, 1.03, 1.03), detail);
        break;
    case Arrow::Copy:
        pen({{-3.55, 0}, {3.55, 0}}, detail, 1.95);
        pen({{0, -3.55}, {0, 3.55}}, detail, 1.95);
        break;
    case Arrow::Remove:
        pen({{-2.64, -2.64}, {2.64, 2.64}}, detail, 1.95);
        pen({{-2.64, 2.64}, {2.64, -2.64}}, detail, 1.95);
        break;
    case Arrow::Menu:
        for (double y : {-3., 0., 3.})
            pen({{-3.4, y}, {3.4, y}}, detail, 1.65);
        break;
    case Arrow::Alias:
        pen(Trace{{-3.8, 2.85}}.quad({-3.1, -1.15}, {.9, -1.15}).line({3.6, -1.15}), detail, 1.95);
        pen({{.95, -3.8}, {3.6, -1.15}, {.95, 1.65}}, detail, 1.95);
        break;
    default:
        break;
    }
}
void Ink::tool(Arrow role, double radius) {
    switch (role) {
    case Arrow::Link: {
        const double r = radius + 4.25;
        stroke({arc(r, 2.50, 3.78), arc(r, -.40, .64)}, 1.75);
        pen(arc(r, 3.25, 3.60), rim, .84);
        glint(star(r * .88, -r * .88 - 1.6, 2), 3.15, 1.8);
        break;
    }
    case Arrow::Grab:
        openPaw();
        break;
    case Arrow::Grabbing:
        curledPaw();
        break;
    case Arrow::ZoomIn:
    case Arrow::ZoomOut:
        stroke({{{5.3, 5.3}, {11, 11}}}, 4.);
        pen({{8.8, 9.7}, {10.5, 11.4}}, ink.opacity(.34), 1.);
        enamel(disc(8));
        fill(disc(5.6), ink);
        fill(disc(4.65), rim);
        gleam(6.8);
        pen({{-2.8, 0}, {2.8, 0}}, ink, 1.75);
        if (role == Arrow::ZoomIn)
            pen({{0, -2.8}, {0, 2.8}}, ink, 1.75);
        break;
    case Arrow::Precision:
        stroke({{{6.1, 0}, {10.6, 0}},
                {{0, 6.1}, {0, 10.6}},
                {{-6.1, 0}, {-10.6, 0}},
                {{0, -6.1}, {0, -10.6}}},
               1.55);
        enamel(disc(1.85));
        fill(oval(-.67, -.7, .63, .55), rim);
        break;
    case Arrow::Cell:
        enamel(Trace{{-3, -9.5},
                     {3, -9.5},
                     {3, -3},
                     {9.5, -3},
                     {9.5, 3},
                     {3, 3},
                     {3, 9.5},
                     {-3, 9.5},
                     {-3, 3},
                     {-9.5, 3},
                     {-9.5, -3},
                     {-3, -3}}
                   .close());
        pen(box(1.9, .65), detail, 1.18);
        pen({{-1.5, -8.1}, {.7, -8.1}}, rim, 1.1);
        break;
    case Arrow::Working:
        stroke({arc(8.35, -1.27, 3.04)}, 2.6);
        pen(arc(8.35, .14, .70), rim, 1.);
        glint(star(-6.9, -5.6, 3.1), 3.7, 2.1);
        enamel(disc(2.8));
        gleam(1.55);
        break;
    case Arrow::Unavailable:
        stroke({disc(8.45), {{-5.98, -5.98}, {5.98, 5.98}}}, 2.65);
        pen(arc(8.45, 3.86, 4.48), rim, 1.);
        break;
    default:
        badge(role, radius);
        break;
    }
}
} // namespace

vector<uint8_t> toolPixels(int side, double scale, Arrow role, const DotStyle &s) {
    if (side < 1 || side > 1024 || !(scale > 0) || !std::isfinite(scale))
        return {};
    if (role == Arrow::Dot)
        return tipPixels(s, side, scale);
    const bool link = role == Arrow::Link;
    Ink art(side, scale * (link ? 1. : std::clamp(s.arrows.span() / 24., .92, 1.12)), s);
    // An enlarged link on a 32-point Windows cursor still needs a clear
    // border. Only pull in its outer ornament, never the underlying dot.
    art.tool(role,
             link ? std::min(s.radius(), std::max(4.5, (side / 2 - 1.5) / scale - 8.65)) : s.radius());
    auto image = art.pixels();
    if (link) {
        auto plain = s;
        plain.decor = {};
        const auto dot = tipPixels(plain, side, scale);
        for (size_t i = 0; i < dot.size(); i += 4)
            if (dot[i + 3])
                std::copy_n(dot.data() + i, 4, image.data() + i);
    }
    return image;
}

vector<uint8_t> writingPixels(int side, double scale, const DotStyle &s, bool faint) {
    Ink art(side, scale, s);
    const auto &text = s.text;
    if (!text.beam()) {
        const double r = s.innerRadius(), line = s.radius() - r;
        art.pen(disc(r + .5 * line), art.rim, line);
        art.pen(disc(r - .48), art.ink, .96);
        art.pen(arc(std::max(.35, r - 1.28), -2.92, -.66), art.gold, .9);
        return art.pixels(faint ? .58 : .90);
    }
    const Paint pen{text.color.value_or(DotStyle::ink)};
    const double value =
        (.25 * (pen.rgb >> 16 & 255) + .66 * (pen.rgb >> 8 & 255) + .09 * (pen.rgb & 255)) / 255.;
    const Paint outline{value > .56 ? 0x0d0d0du : 0xffffffu, .98};
    const bool split = text.kind == TextPointer::Split, slim = text.kind == TextPointer::Slim;
    const double r = text.length() * .5, start = split ? std::min(3.3, r * .39) : 0.;
    for (double sign : {-1., 1.}) {
        const double y = sign * r, w = std::min(5.2, r * .41);
        for (bool edge : {true, false}) {
            const auto color = edge ? outline : pen;
            const double width = text.width() + (edge ? 2. : 0.);
            art.pen({{0, sign * start}, {0, y}}, color, width);
            if (!slim)
                for (double d : {-1., 1.})
                    art.pen(Trace{{0, y - sign * r * .21}}.quad({d * w * .23, y + sign * .46},
                                                                {d * w, y - sign * .28}),
                            color, width);
        }
        const double center = (r - (slim ? .3 : .75)) * sign;
        const double rx = slim ? 1.14 : split ? 1.84 : 1.62, ry = slim ? 1.55 : rx;
        const auto cap = Trace{{0, center + ry}}
                             .quad({rx * .46, center + ry * .42}, {rx, center})
                             .quad({rx * .46, center - ry * .42}, {0, center - ry})
                             .quad({-rx * .46, center - ry * .42}, {-rx, center})
                             .quad({-rx * .46, center + ry * .42}, {0, center + ry});
        art.pen(cap, outline, 3.1);
        art.pen(cap, pen, 1.36);
        art.fill(cap, art.gold);
    }
    return art.pixels(faint ? .68 : 1.);
}
} // namespace win
