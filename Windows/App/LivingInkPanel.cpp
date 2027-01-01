#include "LivingInkPanel.hpp"
#include "Prefs.hpp"

namespace win {
namespace {
void glyph(Ui &u, Spot p, bool trail, int i, double size, Colour color) {
    const double r = size * .4;
    if (!i) {
        u.ring(p, r, color, 1.5);
        u.line({p + Spot{-.69 * r, -.69 * r}, p + Spot{.69 * r, .69 * r}}, color, 1.45);
    } else if (i == 1 && trail) {
        u.disc(p, .52 * r, color);
        for (int j = 0; j < 8; ++j) {
            const double a = j * pi * .25;
            const auto point = [&](double t) { return p + Spot{r * t * std::cos(a), r * t * std::sin(a)}; };
            u.line({point(.82), point(1.08)}, color, 1.5);
        }
    } else if (i == 1) {
        u.disc(p, .25 * r, color);
        u.ring(p, .72 * r, color, 1.35);
        u.ring(p, 1.13 * r, color, 1.2);
    } else if (i == 2 && !trail) {
        vector<Spot> star;
        for (int j = 0; j < 10; ++j) {
            const double a = j * pi * .2, radius = r * (j % 2 ? .54 : 1.22);
            star.push_back(p + Spot{radius * std::sin(a), -radius * std::cos(a)});
        }
        u.shape(star, color);
    } else if (i == 5 && trail) {
        const Spot head = p + Spot{.4 * r, -.25 * r};
        for (int j = 0; j < 2; ++j) {
            const double y = (.32 + .45 * j) * r;
            u.shape({head, p + Spot{-1.15 * r, y}, p + Spot{-.50 * r, y + 1.1}}, color);
        }
        vector<Spot> star;
        for (int j = 0; j < 10; ++j) {
            const double a = j * pi * .2, radius = r * (j % 2 ? .42 : .9);
            star.push_back(head + Spot{radius * std::sin(a), -radius * std::cos(a)});
        }
        u.shape(star, color);
    } else if (i == 4 && trail) {
        // A filled strip has bounded edges at fractional origins. Some
        // Direct2D backends spike above a tiny stroked path at the inflection.
        constexpr int n = 24;
        vector<Spot> wave(2 * (n + 1));
        for (int j = 0; j <= n; ++j) {
            const double t = 2. * j / n - 1.;
            const auto center = p + Spot{r * t, -.54 * r * std::sin(4.2 * t)};
            const Spot edge{0, 1.08 + .69 * std::abs(std::cos(4.2 * t))};
            wave[j] = center - edge;
            wave[2 * n + 1 - j] = center + edge;
            if (!j || j == n)
                u.disc(center, 1.1, color);
        }
        u.shape(wave, color);
    } else {
        const auto icon = i == 2 ? Icon::Sparkle : !trail && i == 3 ? Icon::Heart : Icon::Paw;
        u.icon(icon, p, size, color);
    }
}

int choices(Ui &u, Box row, bool trail, int selected, bool compact) {
    static const vector<wstring> paths{L"Off", L"Glow", L"Stardust", L"Paw prints", L"Ribbon", L"Shooting star"};
    static const vector<wstring> clicks{L"Off", L"Ripple", L"Stars", L"Hearts", L"Paw"};
    const auto &names = trail ? paths : clicks;
    const auto group = trail ? id("living trail") : id("living click");
    const auto step = (row.w + 4) / names.size();
    vector<Box> cells;
    for (size_t i = 0; i < names.size(); ++i)
        cells.push_back({row.x + i * step, row.y, step - 4, row.h});
    return u.choice(group, cells, selected, [&](int i, Box tile, bool on, double lit, bool focus) {
        const auto ink = on ? u.look.onStrong() : u.look.ink();
        u.fill(tile, on ? u.look.strong() : mix(u.look.pale(), u.look.paleLit(), lit), 10);
        const Spot center{tile.middle().x, tile.y + tile.h * .32};
        glyph(u, center, trail, i, compact ? 15. : 18., ink);
        const Box text{tile.x, tile.middle().y, tile.w, tile.h * .43};
        const wstring label = trail && i == 5 && tile.w < 82 ? L"Star"
                            : trail && i == 3 && tile.w < 55 ? L"Paws" : names[i];
        u.words(label, text, u.fitted(label, {11.5, 770}, tile.w - 4, .78), ink, Side::Middle);
        if (label != names[i]) u.help(Ui::choiceKey(group, i), tile, names[i]);
        u.describe(Ui::choiceKey(group, i), tile, (trail ? L"Trail · " : L"Click · ") + names[i],
                   Ui::Role::Option, on, group);
        if (focus) u.focusRing(tile.in(1), 10, 1);
    }, names);
}

void colors(Ui &u, Box row, CursorDecor &style) {
    constexpr uint32_t inks[]{0, 0xffffff, 0x1a141f, 0xffba40, 0xff557f, 0x32d797, 0x459fff, 0x9c72fa};
    static const vector<wstring> names{L"Use dot color", L"Snow", L"Ink", L"Gold", L"Rose", L"Mint", L"Sky", L"Iris"};
    const auto group = id("living swatches");
    int current = style.ink ? -1 : 0;
    const double step = row.w / std::size(inks);
    vector<Box> cells;
    for (int i = 0; i < int(std::size(inks)); ++i) {
        if (i > 0 && style.ink == inks[i]) current = i;
        cells.push_back({row.x + step * i, row.y, step, row.h});
    }
    const int next = u.choice(group, cells, current, [&](int i, Box tile, bool on, double lit, bool focus) {
        const auto center = tile.middle();
        const double r = std::min({11.5, tile.w * .5 - 3.5, tile.h * .5 - 3.5});
        const auto color = PalettePicker::tone(inks[i]);
        u.disc(center, r, i ? with(color) : u.look.pale());
        u.ring(center, r, u.look.ink(.19 + lit * .3), 1);
        if (!i) u.icon(Icon::Undo, center, 12, u.look.ink());
        else if (on) u.icon(Icon::Check, center, 11, with(Look::light(color) > .35 ? Look::soot : white));
        if (on) u.ring(center, r + 2.5, u.look.ink(), 1.7);
        if (focus) u.focusRing(Box::around(center, 2 * r + 4, 2 * r + 4), r + 2, .5);
        u.describe(Ui::choiceKey(group, i), tile, L"Effect color · " + names[i], Ui::Role::Option, on, group);
    }, names);
    if (next >= 0 && next != current) style.ink = next ? DotStyle::Dye(inks[next]) : std::nullopt;
}
} // namespace

bool LivingInkPanel::draw(Ui &u, Prefs &prefs, Box area, bool compact, const std::function<void()> &changed) {
    auto &fx = prefs.dot.decor;
    const auto before = fx;
    const bool enabled = u.enabled;
    u.enabled = enabled && !choosing;
    const bool small = compact || area.h < 285;
    const double gap = std::clamp((area.h - (small ? 176 : 298)) / 6., 0., small ? 4. : 10.);
    const double height = small ? std::clamp((area.h - 102) * .5, 31., 37.) : 52;
    const double title = small ? 20 : 25;
    const bool paused = u.reduced || !prefs.enabled || prefs.pointerTheme.enabled;
    const auto label = [&](const wstring &s, Box b, double size) {
        u.words(s, b, u.fitted(s, {size, 780}, b.w, .82), u.look.ink());
    };
    double y = area.y;
    label(paused && small ? L"Pointer trail · Effects paused" : L"Pointer trail",
          {area.x, y, area.w - 66, title}, small ? 13 : 15);
    const Box reset{area.right() - 62, y, 62, title};
    u.enabled = u.enabled && (fx.trail != TipTrail::Off || fx.click != TipClick::Off || fx.ink || fx.intensity != 75);
    u.describe(id("living ink reset"), reset, L"Reset trail, clicks, ink and intensity");
    if (u.press(id("living ink reset"), reset, Press::bare(title, 12.5, false), L"Reset", Icon::None,
                L"Reset trail, clicks, ink and intensity")) {
        fx.trail = TipTrail::Off;
        fx.click = TipClick::Off;
        fx.ink.reset();
        fx.intensity = 75;
    }
    u.enabled = enabled && !choosing;
    y += title + 2 + gap;
    fx.trail = TipTrail(choices(u, {area.x, y, area.w, height}, true, int(fx.trail), small));
    y += height + (small ? 1 : 7) + gap;
    label(L"On click", {area.x, y, area.w, title - 2}, small ? 13 : 15);
    y += title - 2 + (small ? 1 : 4) + gap;
    fx.click = TipClick(choices(u, {area.x, y, area.w, height}, false, int(fx.click), small));
    if (!small) u.fill({area.x, y + height + 8 + gap * .5, area.w, 1}, u.look.ink(.12));
    y += height + (small ? 4 : 15) + gap;
    const double colorHeight = small ? 26 : 34;
    label(L"Color", {area.x, y, 42, colorHeight}, small ? 12.5 : 14);
    const Box well{area.right() - 38, y, 38, colorHeight};
    colors(u, {area.x + 44, y, area.w - 86, colorHeight}, fx);
    const auto tint = fx.ink.value_or(prefs.dot.inner.value_or(DotStyle::gold));
    const auto ink = PalettePicker::tone(tint);
    const auto key = id("living ink");
    u.describe(key, well, L"Mix effect color or use saved palettes · " + PalettePicker::hex(tint));
    if (u.press(key, well, Press::pale(colorHeight), [&](Box b, Colour) {
            u.fill(b.in(2), with(ink), 8);
            u.edge(b.in(2), u.look.ink(.22), 1.25, 8);
            u.icon(Icon::Palette, b.middle(), 15, with(Look::light(ink) > .33 ? Look::soot : white));
        })) {
        color = ink;
        choosing = true;
        u.again();
    }
    u.help(key, well, L"Mix a color or use saved palettes");
    y += colorHeight + (small ? 2 : 8) + gap;
    const double sliderHeight = small ? 28 : 32;
    label(L"Intensity", {area.x, y, 69, sliderHeight}, small ? 12.5 : 14);
    const Box slider{area.x + 70, y, area.w - 116, sliderHeight};
    double amount = fx.intensity;
    const auto response = u.slide(id("living intensity"), slider, amount, 25, 100, 1, u.in.shift ? 5 : 1);
    if (response.changed) fx.intensity = int(std::lround(amount));
    const auto number = std::to_wstring(fx.intensity) + L"%";
    u.describe(id("living intensity"), slider, L"Effect intensity · " + number, Ui::Role::Slider);
    u.words(number, {slider.right(), y, 46, sliderHeight}, {13, 750}, u.look.ink(), Side::Right);
    if (!small) {
        const auto hint = u.reduced ? L"Effects pause while Reduce Motion is on."
                        : prefs.pointerTheme.enabled ? L"Effects pause in cursor-only mode."
                        : !prefs.enabled ? L"Resume Shadow to try your effects."
                        : before.trail == TipTrail::Off && before.click == TipClick::Off
                            ? L"Choose an effect, then try it in the room."
                            : L"Move and click in the room to try your effects.";
        const Box note{area.x, y + sliderHeight + 5, area.w, 20};
        u.words(hint, note, u.fitted(hint, {12.5, 630}, note.w, .86), u.look.soft(), Side::Middle);
    }
    if (choosing) {
        u.enabled = true;
        if (picker.draw(u, id("living palette"), well, color, choosing, prefs.swatches, changed, true))
            fx.ink = PalettePicker::rgb(color);
    }
    u.enabled = enabled;
    if (fx != before || response.ended) {
        u.again();
        if (!u.isDown(id("living intensity"))) changed();
    }
    return choosing;
}
} // namespace win
