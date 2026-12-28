#include "CursorDecor.hpp"

namespace win {
namespace {
Colour pigment(uint32_t rgb, double alpha = 1) {
    return {float((rgb >> 16) & 255) / 255, float((rgb >> 8) & 255) / 255, float(rgb & 255) / 255,
            float(alpha)};
}
double ease(double t) {
    const auto u = std::clamp(1 - t, 0., 1.);
    return 1 - u * u;
}
} // namespace

Art tipArt(Ui &ui, const DotStyle &style) {
    constexpr int side = 97; // odd, so its middle is the center of a whole pixel
    const double scale = 36 / style.radius();
    auto pixels = tipPixels(style, side, scale);
    for (size_t i = 0; i < pixels.size(); i += 4)
        for (int c = 0; c < 3; ++c)
            pixels[i + c] = uint8_t((pixels[i + c] * pixels[i + 3] + 127) / 255);
    return ui.art(pixels.data(), side, side, side * 4, scale, .5, .5);
}
double CursorEffects::trailTime() const {
    return style.decor.trail == TipTrail::Tracks  ? .47
           : style.decor.trail == TipTrail::Stars ? .34
                                                  : .17;
}
double CursorEffects::clickTime() const {
    return style.decor.click == TipClick::Ripple ? .36 : .46;
}
void CursorEffects::stop() {
    prints.clear();
    touches.clear();
    prior.reset();
    step = 1;
    last = stamp = -1;
}
bool CursorEffects::visit(Spot at, const DotStyle &s, bool clicked, double time) {
    if (!(style == s)) {
        stop();
        symbols = {};
        style = s;
    }
    const auto &fx = style.decor;
    if (!fx.animated()) {
        stop();
        return false;
    }
    if (time < last)
        stop();
    while (!prints.empty() && time - prints.front().time >= trailTime())
        prints.pop_front();
    while (!touches.empty() && time - touches.front().time >= clickTime())
        touches.pop_front();
    if (clicked && fx.click != TipClick::Off) {
        const int n = fx.click == TipClick::Ripple ? 0 : 1;
        for (int i = -n; i <= n; ++i) {
            if (touches.size() == 9)
                touches.pop_front();
            touches.push_back({at, {}, time, i});
        }
    }
    if (fx.trail != TipTrail::Off) {
        const bool paw = fx.trail == TipTrail::Tracks, star = fx.trail == TipTrail::Stars;
        const double gap = paw ? 21 : star ? 11 : 5.5;
        const auto from = prior.value_or(at);
        const auto delta = at - from;
        const double length = std::hypot(delta.x, delta.y);
        if (!prior || time - last >= .125 || length > 135) {
            prior = at;
            stamp = time;
        } else if (length >= gap && time - stamp >= (paw ? .037 : .015)) {
            const auto lateral = (paw ? 3.25 : star ? 2 : 0) * step;
            const Spot offset{-lateral * delta.y / length, lateral * delta.x / length};
            if (prints.size() == 12)
                prints.pop_front();
            prints.push_back({from + offset, delta, time});
            step *= -1;
            prior = at;
            stamp = time;
        }
    }
    last = time;
    return fx.orbit() || !prints.empty() || !touches.empty();
}
void CursorEffects::draw(Ui &ui, Spot origin, Spot current, double time) {
    const auto &fx = style.decor;
    const auto core = style.inner.value_or(DotStyle::gold), line = style.outline.value_or(DotStyle::ink);
    const auto glyph = [&](TipShape shape, Spot p, double radius, double turn, double alpha) {
        auto &a = symbols[shape == TipShape::Heart ? 0 : shape == TipShape::Spark ? 1 : 2];
        if (!a) {
            auto s = style;
            s.decor = {shape};
            s.outer = s.outline = line;
            s.diameter = 16;
            s.innerPercent = 90;
            a = tipArt(ui, s);
        }
        ui.place(a, p - origin, radius / 8, 1, turn, alpha);
    };
    if (fx.orbit()) {
        const double a = 2 * pi * time / (fx.motion == TipMotion::Orbit ? 3.7 : 2.2);
        const double reach = style.radius() * 1.66 + 1.2, r = std::max(1.4, style.radius() * .28);
        const Spot at = current - origin + Spot{reach * std::cos(a), reach * std::sin(a)};
        ui.disc(at, r + .44, pigment(line));
        ui.disc(at, r - .44, pigment(core));
    }
    for (const auto &p : prints) {
        const bool paw = fx.trail == TipTrail::Tracks;
        const double t = ease((time - p.time) / trailTime()), factor = mix(1., paw ? .67 : .32, t);
        const double r = std::clamp(style.radius() * .72, 2.2, 5.3) * factor,
                     opacity = (paw ? .66 : .58) * (1 - t);
        const auto d = p.direction;
        if (fx.trail == TipTrail::Comet) {
            const double s = std::min(1., 25 / std::hypot(d.x, d.y)) * factor;
            ui.line({p.at - origin, p.at - origin + Spot{d.x * s, d.y * s}}, pigment(core, opacity),
                    r * 1.16);
        } else
            glyph(paw ? TipShape::Paw : TipShape::Spark, p.at, r * (paw ? 1.44 : 1),
                  paw ? std::atan2(d.y, d.x) + pi / 2 : 0, opacity);
    }
    for (const auto &p : touches) {
        const double t = ease((time - p.time) / clickTime());
        if (fx.click == TipClick::Ripple)
            ui.ring(p.at - origin, (8 + style.radius()) * mix(.5, 1.9, t), pigment(core, .88 * (1 - t)),
                    1.15);
        else
            glyph(fx.click == TipClick::Hearts ? TipShape::Heart : TipShape::Spark,
                  p.at + Spot{p.sign * 17 * t, -(p.sign ? 13 : 27) * t},
                  (p.sign ? 3.7 : 5.4) * mix(.85, 1.31, t), 0, .94 * (1 - t));
    }
}
} // namespace win
