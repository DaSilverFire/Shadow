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
    else if (!oldTrail && read(L"DotShootingStar.v1") == 1) trail = TipTrail::ShootingStar;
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
    write(L"DotShootingStar.v1", trail == TipTrail::ShootingStar);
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
    case TipTrail::ShootingStar: return .38;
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
    meteorSpeed = meteorTravel = 0;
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
    } else if (fx.trail == TipTrail::ShootingStar) {
        const Spot delta = at - prior.value_or(at);
        const double length = std::hypot(delta.x, delta.y), dt = time - stamp;
        // The shooting star keeps one filtered heading, never a trail of
        // independent sprites. Direction snaps on a deliberate reversal.
        if (!prior || length > 135 || (dt > .125 && length >= 1)) {
            if (length > 135) touches.clear();
            prints.clear();
            prior = at;
            stamp = time;
            meteorSpeed = meteorTravel = 0;
        } else if (length >= 1) {
            const Spot next{delta.x / length, delta.y / length};
            const Spot before = prints.empty() ? next : prints.back().direction;
            const bool turning = before.x * next.x + before.y * next.y < -.35;
            const double k = prints.empty() || turning ? 1. : 1. - std::exp(-std::max(dt / .031, length / 15));
            const Spot v{mix(before.x, next.x, k), mix(before.y, next.y, k)};
            const double magnitude = std::max(.0001, std::hypot(v.x, v.y));
            const Spot direction{v.x / magnitude, v.y / magnitude};
            const double speed = std::min(1., length / std::max(dt, 1. / 240) / 400);
            meteorSpeed = mix(meteorSpeed, speed, k);
            meteorTravel = std::fmod(meteorTravel + length, 144.);
            const double gap = 11 + style.radius();
            prints.clear();
            prints.push_back({at - Spot{gap * direction.x, gap * direction.y}, direction, time});
            prior = at;
            stamp = time;
        } else if (prints.empty()) {
            meteorSpeed = meteorTravel = 0;
        }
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

void CursorEffects::meteor(Ui &ui, Spot origin, Spot current, double time, uint32_t color) const {
    if (prints.empty()) return;
    const auto &head = prints.back();
    const double t = std::clamp((time - head.time) / trailTime(), 0., 1.);
    const double fade = style.decor.strength() * (1 - t * t * (3 - 2 * t));
    if (fade <= .001) return;
    const Spot d = head.direction;
    // Positive Y points down in the Windows overlay. Let a stopped
    // downward stroke drift sideways, clear of the click target.
    const double drift = std::clamp(d.y * 2, 0., 1.) * (d.x > 0 ? -22 : 22);
    Spot center = head.at + Spot{drift * t * (2 - t), 17 * t * t};
    const auto delta = center - current;
    const double distance = std::hypot(delta.x, delta.y);
    const double radius = 9.5 + style.radius();
    if (distance < radius && distance > .01)
        center = current + Spot{delta.x * radius / distance, delta.y * radius / distance};
    center = center - origin;
    const double phase = meteorTravel * pi / 72, stretch = .34 + .76 * meteorSpeed, height = .78 + .22 * meteorSpeed;
    const auto pen = pigment(0x1f1738, .85 * fade), ink = pigment(color, fade), ivory = pigment(0xfffadb, fade);
    const auto at = [&](double x, double y) {
        return center + Spot{d.x * x * stretch + d.y * y * height, d.y * x * stretch - d.x * y * height};
    };
    // Filled rims keep sharp tips bounded on fractional-DPI screens.
    const auto band = [&](Spot a, Spot b, Spot c, Spot e, Colour fill) {
        for (double edge : {.8, 0.}) {
            constexpr int n = 18;
            vector<Spot> curve(2 * (n + 1));
            for (int i = 0; i <= n; ++i) {
                const double u = double(i) / n, v = 1 - u;
                const auto p = [&](Spot m, double offset) {
                    return at(v*v*a.x + 2*u*v*m.x + u*u*c.x, v*v*a.y + 2*u*v*m.y + u*u*c.y + offset);
                };
                curve[i] = p(b, edge);
                curve[2*n+1-i] = p(e, -edge);
            }
            ui.shape(curve, edge ? pen : fill);
        }
    };
    band({-65, -2}, {-27, 16}, {-1, 2.8}, {-24, 7}, ink);
    band({-49, -5}, {-19, 6}, {-2, 1}, {-14, 0}, ivory);
    const auto star = [&](Spot p, int count, double radius, double angle, Colour tint) {
        vector<Spot> path;
        for (int i = 0; i < 2 * count; ++i) {
            const double a = i * pi / count - angle;
            const double r = radius * (i % 2 ? count == 5 ? .5 : .29 : 1.);
            path.push_back(p + Spot{std::sin(a) * r, -std::cos(a) * r});
        }
        ui.shape(path, tint);
    };
    for (int i = 0; i < 3; ++i) {
        const double w = phase + i * 2.1, angle = .4 * std::sin(w) - std::atan2(d.y, d.x);
        const double r = (i == 2 ? 2.7 : 3.7) * (.82 + .18 * std::sin(w));
        const auto p = at(-17 - 15*i, (i == 1 ? -6.5 : 10.5) + 1.3 * std::cos(w));
        star(p, 4, r + .9, angle, pen);
        star(p, 4, r, angle, i == 1 ? ink : ivory);
    }
    const double angle = .25 * std::sin(phase);
    star(center, 5, 9.1, angle, pen);
    star(center, 5, 7.7, angle, ink);
    star(center, 5, 4.6, angle, ivory);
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
    if (fx.trail == TipTrail::ShootingStar) {
        meteor(ui, origin, current, time, color);
    } else if (fx.trail == TipTrail::Ribbon || fx.trail == TipTrail::Glow) {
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
