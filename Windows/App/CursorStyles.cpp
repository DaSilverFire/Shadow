#include "Pages.hpp"

namespace win {
namespace {
// Only the actual cursor colors, diameter and silhouette change its raster.
// Editing trail intensity should not rerasterize the whole swatch row.
DotStyle raster(DotStyle style) {
    style.decor = {style.decor.shape};
    return style;
}
} // namespace
const Art &Pages::sampleTip() {
    const auto &s = prefs.dot;
    if (raster(s) != tipStyle) {
        tipStyle = raster(s);
        shapes = {};
        palettes = {};
    }
    auto &tip = shapes[size_t(s.decor.shape)];
    if (!tip) tip = tipArt(ui, s);
    return tip;
}

void Pages::styles(const Box &demo, double gap) {
    auto &style = prefs.dot;
    auto &fx = style.decor;
    const auto &tip = sampleTip();
    const bool live = ui.enabled && !ui.reduced && !prefs.pointerTheme.enabled;
    const bool sweep = live && (fx.trail != TipTrail::Off || fx.click != TipClick::Off);
    const bool trying = ui.over(demo);
    const Spot at = trying && live ? ui.in.at :
        Spot{demo.middle().x + (sweep ? .395 * demo.w * std::sin(now * 1.86) : 0.),
             demo.middle().y - (sweep ? .15 * demo.h * std::sin(now * 3.72) : 0.)};
    const double enlargement = std::min(1.55, DotStyle::most / style.diameter);
    const auto key = id("cursor demo");
    const bool click = ui.hit(key, demo);
    ui.describe(key, demo, L"Try your trail and click effect on light and dark backgrounds");
    const Colour light{1, .976f, .945f, 1}, dark{.157f, .141f, .204f, 1};
    ui.fill({demo.x, demo.y, demo.w / 2 + 21, demo.h}, light, 20);
    ui.fill({demo.middle().x, demo.y, demo.w / 2, demo.h}, dark, 20);
    ui.fill({demo.middle().x, demo.y, 21, demo.h}, dark);
    ui.clip(demo);
    if (live && fx.animated()) {
        const int beat = int(std::fmod(now, 1690.) / 1.69);
        const bool pulse = click || (!trying && previewBeat >= 0 && beat != previewBeat);
        previewBeat = beat;
        DotStyle demoStyle = style;
        demoStyle.diameter *= enlargement;
        const bool playing = accents.visit(at, demoStyle, pulse, now);
        if (playing) accents.draw(ui, {}, at, now);
        if (playing || (!trying && sweep) || fx.movesTip()) ui.again(1. / 60);
    } else {
        accents.stop();
        previewBeat = -1;
    }
    const auto time = live ? now : -1.;
    ui.place(tip, at, enlargement * fx.pulse(time), 1, fx.turn(time));
    ui.unclip();
    ui.edge(demo, ui.look.ink(.14), 1, 20);
    if (ui.focus(key)) ui.focusRing(demo, 20);

    const bool narrow = demo.w < 400;
    const double space = std::min(7., gap - 2), label = narrow ? 54 : 68;
    const double start = demo.x + label, available = demo.w - label;
    double y = demo.bottom() + space;
    const auto heading = [&](const wchar_t *title) {
        ui.words(title, {demo.x, y, label - 3, 32}, {narrow ? 12.5 : 14., 730}, ui.look.ink());
    };
    const auto buttons = [&](int count, double height) {
        vector<Box> cells;
        const double w = (available + 3) / count - 3;
        for (int i = 0; i < count; ++i) cells.push_back({start + (w + 3) * i, y, w, height});
        return cells;
    };
    const auto draw = [&](Box b, bool on, double lit, bool focus, const Art &symbol, double r, bool palette) {
        ui.fill(b, on && !palette ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit), b.h / 2);
        if (on && palette) ui.edge(b, ui.look.strong(), 2, b.h / 2);
        if (focus) ui.focusRing(b, b.h / 2, 1);
        ui.place(symbol, b.middle(), r / style.radius());
    };
    heading(L"Shape");
    const vector<wstring> labels{L"Dot", L"Diamond", L"Square", L"Spark", L"Bloom", L"Heart", L"Paw"};
    const auto choice = ui.choice(id("tip shape"), buttons(int(labels.size()), 34), int(fx.shape),
        [&](int i, const Box &b, bool on, double lit, bool focus) {
            auto &symbol = shapes[i];
            if (!symbol) {
                auto next = style;
                next.decor.shape = TipShape(i);
                symbol = tipArt(ui, next);
            }
            draw(b, on, lit, focus, symbol, 11, false);
            ui.describe(Ui::choiceKey(id("tip shape"), i), b, L"Shape · " + labels[i], Ui::Role::Option, on, id("tip shape"));
        }, labels);
    if (choice >= 0 && choice != int(fx.shape)) {
        fx.shape = TipShape(choice);
        palettes = {};
    }
    y += 34 + space;
    heading(L"Palette");
    int which = -1;
    vector<wstring> names;
    for (const auto &set : tipColors) {
        if (style.outer == set.rim && style.outline == set.ink && style.inner == set.core)
            which = int(names.size());
        names.emplace_back(set.name);
    }
    const int palette = ui.choice(id("tip palette"), buttons(int(names.size()), 32), which,
        [&](int i, const Box &b, bool on, double lit, bool focus) {
            auto &symbol = palettes[i];
            if (!symbol) {
                auto next = style;
                next.apply(tipColors[i]);
                symbol = tipArt(ui, next);
            }
            draw(b, on, lit, focus, symbol, 10, true);
            ui.describe(Ui::choiceKey(id("tip palette"), i), b, L"Palette · " + names[i], Ui::Role::Option, on, id("tip palette"));
        }, names);
    if (palette >= 0 && palette != which) style.apply(tipColors[palette]);
    y += 32 + space;

    // Give "Paw prints" and "Stardust" more room than "Off" in the panel.
    const auto setting = [&](Id group, const wchar_t *title, const vector<wstring> &choices, int selected) {
        heading(title);
        auto labels = choices;
        if (group == id("tip trail")) {
            if (available < 372) labels.back() = L"Star";
            if (available < 278) labels[3] = L"Paws";
        }
        Type type{narrow ? 12.5 : 14., 760};
        const Box row{start, y, available, 32};
        ui.fill(row, ui.look.pale(), 12);
        double sum = 0;
        for (;;) {
            sum = 0;
            for (const auto &item : labels) sum += ui.wide(item, type);
            if (sum + 8 + 8 * labels.size() <= available || type.size <= 10.5) break;
            type.size -= .5;
        }
        const double pad = (available - 8 - 2 * (choices.size() - 1) - sum) / choices.size();
        vector<Box> tiles;
        double x = start + 4;
        for (const auto &item : labels) {
            const double w = ui.wide(item, type) + pad;
            tiles.push_back({x, y + 3, w, 26});
            x += w + 2;
        }
        const int index = ui.choice(group, tiles, selected, [&](int i, Box tile, bool on, double lit, bool focus) {
            ui.fill(tile, on ? ui.look.strong() : ui.look.ink(.10 * lit), 10);
            if (choices[i] != labels[i]) ui.help(Ui::choiceKey(group, i), tile, choices[i]);
            ui.words(labels[i], tile, ui.fitted(labels[i], type, tile.w - 7, .8),
                     on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
            ui.describe(Ui::choiceKey(group, i), tile, wstring(title) + L" · " + choices[i], Ui::Role::Option, on, group);
            if (focus) ui.focusRing(tile, 10, 1);
        }, choices);
        y += 32 + space;
        return index >= 0 ? index : selected;
    };
    fx.motion = TipMotion(setting(id("tip motion"), L"Motion", {L"Still", L"Pulse", L"Orbit", L"Spin"}, int(fx.motion)));
    fx.trail = TipTrail(setting(id("tip trail"), L"Trail", {L"Off", L"Glow", L"Stardust", L"Paw prints", L"Ribbon", L"Shooting star"}, int(fx.trail)));
    fx.click = TipClick(setting(id("tip click"), L"Click", {L"Off", L"Ripple", L"Stars", L"Hearts", L"Paw"}, int(fx.click)));

    heading(L"Ink");
    const Box ink{narrow ? demo.x + 30 : start, y, narrow ? 85. : 110., 32};
    const auto color = PalettePicker::tone(fx.ink.value_or(style.inner.value_or(DotStyle::gold)));
    const wstring code = fx.ink ? PalettePicker::hex(*fx.ink) : L"Dot color";
    const auto mixKey = id("effect ink");
    ui.describe(mixKey, ink, L"Trail and click ink · " + code + L". Mix a color or use saved palettes");
    if (ui.press(mixKey, ink, Press::pale(32), [&](Box b, Colour text) {
            const auto middle = Spot{b.x + 16, b.middle().y};
            ui.disc(middle, 10, with(color));
            ui.ring(middle, 10, ui.look.ink(.24), 1.25);
            ui.icon(Icon::Palette, middle, 12, with(Look::light(color) > .33 ? Look::soot : white));
            const Box caption{b.x + 29, b.y, b.w - 34, b.h};
            ui.words(code, caption, ui.fitted(code, {narrow ? 12. : 13.5, 740}, caption.w, .8), text, Side::Middle);
        })) {
        mixing = {17, color, ink};
        ui.again();
    }
    ui.help(mixKey, ink, L"Mix a trail and click color or use a saved palette");
    const auto followKey = id("effect match");
    const Box follow{ink.right() + 4, y, 32, 32};
    const bool enabled = ui.enabled;
    ui.enabled = enabled && fx.ink.has_value();
    ui.describe(followKey, follow, L"Use the dot color for trails and clicks");
    if (ui.press(followKey, follow, Press::bare(32, 13), L"", Icon::Undo, L"Use the dot color")) fx.ink.reset();
    ui.enabled = enabled;
    const double x = follow.right() + (narrow ? 6 : 16), sliderX = x + (narrow ? 58 : 76);
    ui.words(L"Intensity", {x, y, sliderX - x, 32}, {narrow ? 12.5 : 14., 730}, ui.look.ink());
    const Box slider{sliderX, y, demo.right() - sliderX - (narrow ? 40 : 48), 32};
    double amount = fx.intensity;
    const auto response = ui.slide(id("effect intensity"), slider, amount, 25, 100, 1, ui.in.shift ? 5 : 1);
    if (response.changed) fx.intensity = int(std::lround(amount));
    if (response.ended && !response.changed) changed();
    const auto number = std::to_wstring(fx.intensity) + L"%";
    ui.describe(id("effect intensity"), slider, L"Trail and click intensity · " + number, Ui::Role::Slider);
    ui.words(number, {slider.right(), y, demo.right() - slider.right(), 32}, {13, 770}, ui.look.ink(), Side::Right);
    const auto hint = ui.reduced ? L"Reduce motion is on. Your choices are saved."
                    : prefs.pointerTheme.enabled ? L"Switch out of cursor-only mode to try effects."
                    : L"Move and click in the preview to try your effects.";
    ui.words(hint, {demo.x, y + 35, demo.w, 20}, ui.fitted(hint, {13, 600}, demo.w, .8), ui.look.soft(), Side::Middle);
}
} // namespace win
