#include "Pages.hpp"

namespace win {
const Art &Pages::sampleTip() {
    const auto &s = prefs.dot;
    if (s != tipStyle) {
        tipStyle = s;
        shapes = {};
        palettes = {};
    }
    auto &tip = shapes[size_t(s.decor.shape)];
    if (!tip)
        tip = tipArt(ui, s);
    return tip;
}
void Pages::styles(const Box &demo, double gap) {
    auto &style = prefs.dot;
    auto &fx = style.decor;
    const auto &tip = sampleTip();
    const bool live = !ui.reduced;
    const bool sweep = live && (fx.trail != TipTrail::Off || fx.click != TipClick::Off);
    const Spot at{demo.middle().x + (sweep ? .395 * demo.w * std::sin(now * 1.86) : 0.),
                  demo.middle().y - (sweep ? .17 * demo.h * std::sin(now * 3.72) : 0.)};
    const double enlargement = std::min(1.55, DotStyle::most / style.diameter);
    const auto key = id("cursor demo");
    const bool click = ui.hit(key, demo);
    ui.describe(key, demo, L"Try the click effect on light and dark backgrounds");
    ui.help(key, demo, L"Click to try the effect");
    const Colour light{1, .976f, .945f, 1}, dark{.157f, .141f, .204f, 1};
    ui.fill({demo.x, demo.y, demo.w / 2 + 21, demo.h}, light, 20);
    ui.fill({demo.middle().x, demo.y, demo.w / 2, demo.h}, dark, 20);
    ui.fill({demo.middle().x, demo.y, 21, demo.h}, dark);
    ui.clip(demo);
    if (live && fx.animated()) {
        const int beat = int(std::fmod(now, 1690.) / 1.69);
        const bool pulse = click || (previewBeat >= 0 && beat != previewBeat);
        previewBeat = beat;
        DotStyle demoStyle = style;
        demoStyle.diameter *= enlargement;
        const bool playing = accents.visit(at, demoStyle, pulse, now);
        if (playing)
            accents.draw(ui, {}, at, now);
        if (playing || sweep || fx.movesTip())
            ui.again(1. / 60);
    } else {
        accents.stop();
        previewBeat = -1;
    }
    const auto time = live ? now : -1.;
    ui.place(tip, at, enlargement * fx.pulse(time), 1, fx.turn(time));
    ui.unclip();
    if (ui.focus(key))
        ui.focusRing(demo, 20);

    double y = demo.bottom() + gap;
    const auto buttons = [&](int count, double height) {
        vector<Box> cells;
        const double w = (demo.w + 3) / count - 3;
        for (int i = 0; i < count; ++i)
            cells.push_back({demo.x + (w + 3) * i, y, w, height});
        return cells;
    };
    const auto draw = [&](Box b, bool on, double lit, bool focus, const Art &symbol, double r,
                          bool palette) {
        ui.fill(b, on && !palette ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit),
                b.h / 2);
        if (on && palette)
            ui.edge(b, ui.look.strong(), 2, b.h / 2);
        if (focus)
            ui.focusRing(b, b.h / 2, 1);
        ui.place(symbol, b.middle(), r / style.radius());
    };
    const vector<wstring> labels{L"Dot", L"Diamond", L"Square", L"Spark", L"Bloom", L"Heart", L"Paw"};
    const auto choice = ui.choice(
        id("tip shape"), buttons(int(labels.size()), 37), int(fx.shape),
        [&](int i, const Box &b, bool on, double lit, bool focus) {
            auto &symbol = shapes[i];
            if (!symbol) {
                auto next = style;
                next.decor.shape = TipShape(i);
                symbol = tipArt(ui, next);
            }
            draw(b, on, lit, focus, symbol, 12, false);
        },
        labels);
    if (choice >= 0 && choice != int(fx.shape)) {
        fx.shape = TipShape(choice);
        palettes = {};
    }
    y += 37 + gap;
    int which = -1;
    vector<wstring> names;
    for (const auto &set : tipColors) {
        if (style.outer == set.rim && style.outline == set.ink && style.inner == set.core)
            which = int(names.size());
        names.emplace_back(set.name);
    }
    const int palette = ui.choice(
        id("tip palette"), buttons(int(names.size()), 32), which,
        [&](int i, const Box &b, bool on, double lit, bool focus) {
            auto &symbol = palettes[i];
            if (!symbol) {
                auto next = style;
                next.apply(tipColors[i]);
                symbol = tipArt(ui, next);
            }
            draw(b, on, lit, focus, symbol, 10, true);
        },
        names);
    if (palette >= 0 && palette != which)
        style.apply(tipColors[palette]);
    y += 32 + gap;
    const auto setting = [&](Id key, const wchar_t *name, const vector<wstring> &choices, int selected) {
        const double label = demo.w < 400 ? 60 : 74;
        ui.words(name, {demo.x, y, label, 30}, {14, 700}, ui.look.ink());
        const int index = ui.segments(key, {demo.x + label, y, demo.w - label, 30}, choices, selected);
        y += 30 + gap;
        return index >= 0 ? index : selected;
    };
    fx.motion = TipMotion(
        setting(id("tip motion"), L"Motion", {L"Still", L"Pulse", L"Orbit", L"Spin"}, int(fx.motion)));
    fx.trail = TipTrail(
        setting(id("tip trail"), L"Trail", {L"Off", L"Comet", L"Stars", L"Tracks"}, int(fx.trail)));
    fx.click = TipClick(
        setting(id("tip click"), L"Click", {L"Off", L"Ripple", L"Spark", L"Hearts"}, int(fx.click)));
    const auto hint = ui.reduced ? L"Reduce motion is on. Your choices are saved."
                                 : L"Try clicking the preview. The center stays on your click.";
    ui.words(hint, {demo.x, y, demo.w, 20}, ui.fitted(hint, {13, 600}, demo.w, .8), ui.look.soft(),
             Side::Middle);
}
} // namespace win
