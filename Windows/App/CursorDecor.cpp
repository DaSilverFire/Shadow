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
double light(uint32_t color) {
    const auto c = pigment(color);
    return Look::light({c.r, c.g, c.b});
}
} // namespace

void CursorDecor::load(HKEY root) {
    const auto read = [&](const wchar_t *name, DWORD fallback = 0) {
        DWORD value = 0, bytes = sizeof value;
        return root && RegGetValueW(root, nullptr, name, RRF_RT_REG_DWORD, nullptr, &value, &bytes) == ERROR_SUCCESS
                   && bytes == sizeof value ? value : fallback;
    };
    const DWORD oldTrail = read(L"DotTrail"), oldClick = read(L"DotClick");
    trail = oldTrail <= 3 ? TipTrail(oldTrail) : TipTrail::Off;
    click = oldClick <= 3 ? TipClick(oldClick) : TipClick::Off;
    if (!oldTrail && read(L"DotRibbon.v1") == 1) trail = TipTrail::Ribbon;
    if (!oldClick && read(L"DotPawClick.v1") == 1) click = TipClick::Paw;
    const auto rgb = read(L"DotEffectInk.v1", 0xffffffff);
    ink = rgb <= 0xffffff ? std::optional<uint32_t>(rgb) : std::nullopt;
    const auto n = read(L"DotIntensity.v1", 75);
    intensity = n >= 25 && n <= 100 ? int(n) : 75;
}
void CursorDecor::save(HKEY root) const {
    if (!root) return;
    const auto write = [&](const wchar_t *name, DWORD value) {
        RegSetValueExW(root, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&value), sizeof value);
    };
    // Older builds clamp unrecognized numbers to Paw prints or Hearts.
    // They should show no effect when the selected style is new to this build.
    write(L"DotTrail", DWORD(trail) <= 3 ? DWORD(trail) : 0);
    write(L"DotClick", DWORD(click) <= 3 ? DWORD(click) : 0);
    write(L"DotRibbon.v1", trail == TipTrail::Ribbon);
    write(L"DotPawClick.v1", click == TipClick::Paw);
    if (ink && *ink <= 0xffffff) write(L"DotEffectInk.v1", *ink);
    else RegDeleteValueW(root, L"DotEffectInk.v1");
    write(L"DotIntensity.v1", std::clamp(intensity, 25, 100));
}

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
    switch (style.decor.trail) {
    case TipTrail::PawPrints: return .52;
    case TipTrail::Stardust: return .37;
    default: return .21;
    }
}
double CursorEffects::clickTime() const {
    return .43;
}
void CursorEffects::stop() {
    prints.clear();
    touches.clear();
    prior.reset();
    step = 1;
    last = stamp = -1;
}
bool CursorEffects::visit(Spot at, const DotStyle &s, bool clicked, double time) {
    if (s.theme >= 0 || !s.decor.animated() || !std::isfinite(at.x) || !std::isfinite(at.y) ||
        !std::isfinite(time) || time < 0) {
        stop();
        return false;
    }
    if (!(style == s)) {
        stop();
        symbols = {};
        style = s;
    }
    const auto &fx = style.decor;
    if (time < last) stop();
    while (!prints.empty() && time - prints.front().time >= trailTime()) prints.pop_front();
    while (!touches.empty() && time - touches.front().time >= clickTime()) touches.pop_front();
    if (fx.trail == TipTrail::Off) {
        if (prior && std::hypot(at.x - prior->x, at.y - prior->y) > 135) touches.clear();
        prior = at;
    } else {
        const bool paw = fx.trail == TipTrail::PawPrints, star = fx.trail == TipTrail::Stardust;
        const double gap = paw ? 22 : star ? 10 : 4;
        const auto from = prior.value_or(at);
        const auto delta = at - from;
        const double length = std::hypot(delta.x, delta.y);
        if (!prior || time - last >= .125 || length > 135) {
            // Never bridge a screen change, suspended frame or pointer warp.
            prints.clear();
            if (length > 135) touches.clear();
            prior = at;
            stamp = time;
        } else if (length >= gap && (paw || star || time - stamp >= .011)) {
            // Fill a fast stroke by distance so a slower display does not
            // leave large holes between prints. Solid strokes join samples.
            const int n = paw || star ? std::min(12, int(length / gap)) : 1;
            for (int i = 0; i < n; ++i) {
                const double t = double(i) / n, side = paw ? step * 4.3 / length : 0;
                const Spot p = from + Spot{delta.x * t - side * delta.y, delta.y * t + side * delta.x};
                if (prints.size() == 12) prints.pop_front();
                prints.push_back({p, delta, time - (1 - t) * std::min(.016, time - stamp), step});
                step *= -1;
            }
            prior = at;
            stamp = time;
        }
    }
    if (clicked && fx.click != TipClick::Off) {
        // Store the center once. The six petals are generated only at draw.
        if (touches.size() == 3) touches.pop_front();
        touches.push_back({at, {}, time});
    }
    last = time;
    return fx.orbit() || !prints.empty() || !touches.empty();
}

// Build one tapered stroke through the samples. Its edges are shared by
// every layer, so adjacent samples do not leave seams in the glow.
void CursorEffects::ribbon(Ui &ui, Spot origin, Spot current, double time, uint32_t color, uint32_t edge) const {
    if (prints.empty()) return;
    const bool glow = style.decor.trail == TipTrail::Glow;
    const double strength = style.decor.strength();
    const double radius = glow ? std::clamp(style.radius() * 1.38, 6.8, 11.5) :
                                 std::clamp(style.radius() * .76, 2.6, 5.8);
    const auto count = prints.size();
    const auto highlight = mix(pigment(color), with(white), .68);
    vector<Spot> left, right, thread;
    left.reserve(count + 1);
    right.reserve(count + 1);
    thread.reserve(count + 1);
    for (size_t i = 0; i <= count; ++i) {
        const Spot middle = (i == count ? current : prints[i].at) - origin;
        const auto &mark = prints[std::min(i, count - 1)];
        const auto before = prints[i ? i - 1 : 0].direction;
        auto d = before + mark.direction;
        if (std::hypot(d.x, d.y) < .01) d = mark.direction;
        const double width = radius * std::sqrt(double(i) / count) *
                             (1 - .65 * ease((time - mark.time) / trailTime()));
        const double v = width / std::max(.01, std::hypot(d.x, d.y));
        const Spot normal{-d.y * v, d.x * v};
        left.push_back(middle + normal);
        right.push_back(middle - normal);
        thread.push_back(middle + Spot{normal.x * .42, normal.y * .42});
    }
    const double fade = strength * (1 - ease((time - prints.back().time) / trailTime()));
    if (glow) {
        constexpr double alpha[] = {.04, .06, .09, .14, .19, .26, .45, .66};
        vector<Spot> path(left.size() * 2);
        for (size_t i = 0; i < std::size(alpha); ++i) {
            const double t = .5 * i / std::size(alpha);
            for (size_t j = 0; j < left.size(); ++j) {
                const auto a = left[j], b = right[j];
                path[j] = {mix(a.x, b.x, t), mix(a.y, b.y, t)};
                path[path.size() - 1 - j] = {mix(b.x, a.x, t), mix(b.y, a.y, t)};
            }
            ui.shape(path, pigment(color, alpha[i] * fade));
        }
        return;
    }
    left.insert(left.end(), right.rbegin(), right.rend());
    ui.shape(left, pigment(color, .88 * fade));
    ui.line(right, pigment(edge, .45 * fade), .85);
    ui.line(thread, {highlight.r, highlight.g, highlight.b, float(.80 * fade)}, 1.05);
}

void CursorEffects::draw(Ui &ui, Spot origin, Spot current, double time) {
    if (last < 0 || ui.reduced || style.theme >= 0 || !std::isfinite(time) || time < last ||
        !std::isfinite(origin.x + origin.y + current.x + current.y)) {
        stop();
        return;
    }
    const auto &fx = style.decor;
    const auto core = style.inner.value_or(DotStyle::gold), line = style.outline.value_or(DotStyle::ink);
    const auto color = fx.ink.value_or(core);
    const auto brightness = light(color);
    const auto edge = std::abs(brightness - light(line)) > .24 ? line :
                      brightness < .32 ? DotStyle::cream : DotStyle::ink;
    const auto strength = fx.strength();
    const auto glyph = [&](TipShape shape, Spot p, double radius, double turn, double alpha, bool shine = false) {
        auto &a = symbols[shine ? 3 : shape == TipShape::Heart ? 0 : shape == TipShape::Spark ? 1 : 2];
        if (!a) {
            auto s = style;
            s.decor = {shape};
            s.outer = s.outline = shine ? DotStyle::ink : edge;
            s.inner = shine ? 0xffffff : color;
            s.diameter = 16;
            s.innerPercent = 90;
            a = tipArt(ui, s);
        }
        ui.place(a, p - origin, radius / 8, 1, turn, alpha * strength);
    };
    if (fx.orbit()) {
        const double a = 2 * pi * time / (fx.motion == TipMotion::Orbit ? 3.7 : 2.2);
        const double reach = style.radius() * 1.66 + 1.2, r = std::max(1.4, style.radius() * .28);
        const Spot at = current - origin + Spot{reach * std::cos(a), reach * std::sin(a)};
        ui.disc(at, r + .44, pigment(line));
        ui.disc(at, r - .44, pigment(core));
    }
    if (fx.trail == TipTrail::Ribbon || fx.trail == TipTrail::Glow) {
        ribbon(ui, origin, current, time, color, edge);
    } else for (const auto &p : prints) {
        const bool paw = fx.trail == TipTrail::PawPrints;
        const double age = std::clamp((time - p.time) / trailTime(), 0., 1.);
        const auto d = p.direction;
        if (paw) {
            glyph(TipShape::Paw, p.at, 6.8 * (1 - .4 * age), std::atan2(d.y, d.x) + pi / 2, 1 - age);
        } else {
            // Phase is independent of a screen's origin, including a window
            // on a display to the left of the primary monitor.
            const double sway = std::sin(p.time * 12 + p.sign * 1.7);
            const auto at = p.at + Spot{age * sway * 13, -age * (9 + sway * 14)};
            glyph(TipShape::Spark, at, 2 + sway + 3 * (1 - age), age * 3.4, 1 - age, sway > .8);
        }
    }
    for (const auto &p : touches) {
        const double t = std::clamp((time - p.time) / clickTime(), 0., 1.);
        if (fx.click == TipClick::Ripple || fx.click == TipClick::Paw) {
            const auto radius = 6 + 23 * ease(t);
            ui.ring(p.at - origin, radius + .55, pigment(edge, .51 * strength * (1 - t)), 2.7);
            ui.ring(p.at - origin, radius, pigment(color, strength * (1 - t)), 1.65);
            if (fx.click == TipClick::Paw)
                glyph(TipShape::Paw, p.at, 8 + 5 * t, .18, 1 - t);
        } else {
            const bool heart = fx.click == TipClick::Hearts;
            for (int j = 0; j < 6; ++j) {
                const double a = std::fmod(p.time, 2.) + j * pi / 3;
                const double reach = 9 + (18 + (j % 2) * 6) * (1 - std::pow(1 - t, 3));
                const auto at = p.at + Spot{reach * std::cos(a), -reach * std::sin(a) - 7 * t};
                glyph(heart ? TipShape::Heart : TipShape::Spark, at, 5 - 2 * t,
                      heart ? std::cos(a) * .36 : t * 3.4, 1 - t * t);
            }
        }
    }
}
} // namespace win
