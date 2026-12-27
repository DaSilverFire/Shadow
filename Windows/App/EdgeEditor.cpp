#include "Pages.hpp"

namespace win {
void Pages::example(const Box &b) {
    const auto &h = prefs.edges;
    if (!edgePreview || edgePreview->pet != current || edgePreview->settings != h || edgePreview->zoom != zooming) {
        edgePreview = std::make_unique<EdgePreview>();
        auto &e = *edgePreview;
        e.pet = current;
        e.settings = h;
        e.zoom = zooming;
        sc_use_model(e.engine, current->motion());
        sc_cursor_mode(e.engine, 2);
    }
    auto &e = *edgePreview;
    const bool active = prefs.enabled && h.enabled && !ui.reduced && (!zooming || h.zoom.frequency != ZoomSettings::Off);
    if (active)
        e.time += std::clamp(ui.elapsed, 0., .06);
    ui.fill(b, ui.look.pale(), 22);
    const double w = b.w * k, height = b.h * k;
    const SCDisplay area{0, 0, w, height};
    SCPortrait pose{};
    SCPoint at{};
    double repeat = 0;
    Spot dot;
    bool showDot = false;
    for (const double dir : {-1., 1.}) {
        const double x = b.middle().x + dir * (b.w / 2 - 19), y = b.middle().y;
        const auto shade = ui.look.ink(.28);
        if (!zooming)
            ui.line({{x - 4 * dir, y - 10}, {x + 3 * dir, y}, {x - 4 * dir, y + 10}}, shade, 3);
        else
            for (const double dy : {-4., 4.})
                ui.line({{x - 6, y + dy + 3}, {x, y + dy - 3}, {x + 6, y + dy + 3}}, shade, 2.5);
    }
    if (zooming) {
        const auto end = h.zoom.end == Landing::Mix ? Landing(1 + e.round % 3) : h.zoom.end;
        ZoomPlan plan{4.2, end};
        plan.seconds += plan.landing();
        const VerticalRun trip{plan, area, w * .5, height * .44, 1};
        const auto sample = trip.sample(active ? e.time + .57 : 1.08);
        sc_model_sprint(current->motion(), sample.phase, sample.intensity, sample.yaw, trip.size, sample.end, sample.endPhase, &pose);
        at = sample.anchor;
        repeat = sample.repeatY;
        if (e.time + .57 > plan.seconds + .61)
            e.time = -.57, e.round++;
    } else {
        SCOptions o = prefs.options();
        o.size = std::min(122., b.h * .57);
        o.idleDelay = 55;
        const bool there = ui.over(b) && active;
        if (!there && e.held)
            e.time = 0;
        e.held = there;
        const double duration = 5.9 / o.speed + h.wait() + 1.9;
        const double t = std::fmod(e.time, duration * 2), part = std::fmod(t, duration);
        const double u = ramp(0, 1, std::min((part - .6) / .58, (duration - .38 - part) / .6));
        const double x = b.w / 2 + (t < duration ? 1 : -1) * (b.w / 2 - 3) * u;
        dot = there ? ui.in.at : Spot{active ? b.x + x : b.middle().x, b.y + b.h * .68};
        showDot = !there && active;
        SCInput in{};
        in.now = now;
        in.screen = area;
        in.scale = k;
        in.pointer = {(dot.x - b.x) * k, (dot.y - b.y) * k};
        in.pressed = there ? ui.in.pressed : 0;
        EdgeHabits preview = h;
        preview.zoom.frequency = ZoomSettings::Off;
        e.player.prepare(e.engine, in, o, area, {}, preview, active);
        auto frame = sc_step(e.engine, o, in);
        e.player.finish(e.engine, frame, now, o.size * k);
        sc_portrait(e.engine, &pose);
        at = frame.anchor;
    }
    const RECT clip{LONG(std::ceil(b.x * k)), LONG(std::ceil(b.y * k)), LONG(b.right() * k), LONG(b.bottom() * k)};
    ui.lift();
    studio.draw(*current, pose, *ui.page, b.x * k + at.x, b.y * k + at.y, !current->paleLine, true, &clip);
    if (repeat)
        studio.draw(*current, pose, *ui.page, b.x * k + at.x, b.y * k + at.y + repeat, !current->paleLine, true, &clip);
    ui.lower();
    if (showDot) {
        ui.clip(b);
        dotSample(dot, 1);
        ui.unclip();
    }
    if (active)
        ui.again(1. / 60);
}

void Pages::editEdges() {
    auto &h = prefs.edges;
    const auto before = h;
    const bool panel = where == Where::Panel;
    const double w = std::min(870., all.w - (panel ? 36 : 52)), left = (all.w - w) / 2;
    const double y = head + 6 + (panel ? 0 : std::max(0., (all.h - 486) / 2));
    ui.words(L"Screen edges", {left, y, w - 180, 36}, {panel ? 20. : 24., 800}, ui.look.ink());
    ui.toggle(id("edge enabled"), {left + w - 168, y + 18}, L"Play", {14, 700}, h.enabled);
    const bool done = ui.press(id("edge done"), {left + w - 72, y, 72, 36}, Press::strong(36), L"Done");
    const double tabs = std::min(w, 410.);
    zooming = ui.segments(id("edge mode"), {(all.w - tabs) / 2, y + (panel ? 42 : 50), tabs, 32}, {L"Hide and seek", L"Zoomies"}, zooming) == 1;
    const Box map{left, y + (panel ? 81 : 97), panel ? w : w - 367, panel ? 106. : 216.};
    example(map);
    auto &z = h.zoom;
    wstring hint;
    if (ui.reduced)
        hint = L"Reduce motion is on. Edge trips and jumps are paused.";
    else if (!h.enabled)
        hint = L"Edge play is off. Your pet stays on screen and runs back after games.";
    else if (!zooming)
        hint = L"Rest the pointer by a side. Slide along the edge to invite a paw. Click or move away to call your pet back.";
    else if (z.frequency == ZoomSettings::Off)
        hint = L"Zoomies are off. Your pet can still peek and play at the edges.";
    else {
        const wstring duration = z.length == ZoomSettings::Long ? L"30–60" : z.length == ZoomSettings::Short ? L"5–10" : L"5–60";
        hint = L"A surprise sprint for " + duration + L" seconds after slipping offscreen. Your pet stays still in crosshair mode.";
    }
    ui.paragraph(hint, {map.x, map.bottom() + 7, map.w, 62}, {panel ? 13. : 14., 500}, ui.look.ink());
    const double x = panel ? left : left + w - 346, wide = panel ? w : 346., gap = panel ? 6 : 10;
    double row = panel ? map.bottom() + 65 : map.y;
    ui.enabled = h.enabled && !ui.reduced;
    if (!ui.enabled)
        ui.fade = .58;
    const auto title = [&](const wchar_t *name) {
        ui.words(name, {x, row, wide, 18}, {15, 700}, ui.look.ink());
        row += 18 + gap;
    };
    const auto pick = [&](const char *key, const wchar_t *name, const vector<wstring> &items, int value) {
        title(name);
        const auto chosen = ui.segments(id(key), {x, row, wide, 30}, items, value);
        row += 30 + gap;
        return chosen;
    };
    if (zooming) {
        z.frequency = ZoomSettings::Frequency(pick("chance", L"Chance after leaving", {L"Off", L"Rare", L"Sometimes", L"Often"}, z.frequency));
        z.length = ZoomSettings::Duration(pick("duration", L"Burst length", {L"Varied", L"Short", L"Long"}, z.length));
        z.end = Landing(pick("landing", L"Landing", {L"Mix", L"Skid", L"Flop", L"Bounce"}, int(z.end)));
        ui.tile(id("spare"), {x, row, wide, panel ? 32. : 39.}, L"Allow on a spare display", z.spare, L"Let your pet run on a spare monitor while you play");
    } else {
        h.game = EdgeHabits::Game(pick("at edge", L"At the edge", {L"Mix", L"Peek", L"Reach", L"Both"}, h.game));
        const double high = panel ? 33 : 40;
        ui.bar(id("edge wait"), {x, row, wide, high}, L"Wait at edge", number(h.delay) + L" s", h.delay, .4, 2.5, .1);
        row += high + gap;
        ui.tile(id("bottom"), {x, row, wide, high}, L"Play at the bottom too", h.bottom, L"Allow peeking at the bottom edge of this screen");
        row += high + gap;
        title(L"On the way back");
        auto labels = greetings(current->movement());
        labels.insert(labels.begin() + 1, L"Run");
        vector<Greeting> values(std::begin(welcome), std::end(welcome));
        values.insert(values.begin() + 1, Greeting::Run);
        const double each = (wide - 16) / 5, height = panel ? 28 : 32;
        vector<Box> slots;
        int selected = 0;
        for (int i = 0; i < int(values.size()); i++) {
            slots.push_back({x + i % 5 * (each + 4), row + i / 5 * (height + 4), each, height});
            if (values[i] == h.greeting)
                selected = i;
        }
        const int i = ui.choice(id("edge greetings"), slots, selected, [&](int j, const Box &b, bool on, double lit, bool focus) {
            ui.fill(b, on ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit), height / 2);
            ui.words(labels[j], b, ui.fitted(labels[j], {13, 700}, b.w - 6, .73), on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
            if (focus)
                ui.focusRing(b, height / 2, 1);
        }, labels, 5);
        if (i >= 0)
            h.greeting = values[i];
    }
    ui.fade = 1;
    ui.enabled = true;
    if (h != before)
        changed();
    if (done || ui.take(VK_ESCAPE) || ui.take(VK_RETURN)) {
        edging = zooming = false;
        edgePreview.reset();
        ui.forget();
        ui.again();
    }
}
} // namespace win
