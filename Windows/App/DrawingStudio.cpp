#include "Pages.hpp"

namespace win {
namespace {
constexpr Colour mint{.065f, .56f, .56f, .9f}, lead{.19f, .2f, .28f, 1};

void toolIcon(Ui &u, Spot c, bool brush, Colour ink) {
    if (brush) {
        u.line({c + Spot{-2, 2}, c + Spot{6, -6}}, ink, 3.5);
        u.line({c + Spot{-4, 4}, c + Spot{-2, 2}}, ink, 4.);
        u.disc(c + Spot{-4, 5}, 3.4, ink);
        u.shape({c + Spot{-9, 8}, c + Spot{-5, 4}, c + Spot{-3, 8}}, ink);
    } else
        u.icon(Icon::Pencil, c, 16, ink);
}
} // namespace

void Pages::openDrawing() {
    if (draft || browsing || booth)
        return;
    turn(Page::Settings);
    topic = 2;
    pad.emplace();
    pad->brush = prefs.drawing.mode != DrawingMode::Pencil;
    ui.forget();
    ui.keepPath = true;
    ui.again();
}

void Pages::drawingApps() {
    // Use the ordinary program picker only at the user's request. Added
    // apps use a brush in Auto and are never targets for toolbar queries.
    auto &extra = prefs.drawing.extra;
    vector<wstring> menu{L"Add an open app…", L"Add an installed app…"};
    constexpr size_t group = 18;
    if (!extra.empty()) {
        menu.push_back({});
        if (extra.size() <= group) {
            for (const auto &[key, name] : extra)
                menu.push_back(L"Remove " + name.substr(0, 52));
        } else {
            for (size_t i = 0; i < extra.size(); i += group)
                menu.push_back(L"Remove app " + std::to_wstring(i + 1) + L" – " +
                               std::to_wstring(std::min(i + group, extra.size())) + L"…");
        }
    }
    const int pick = house.audition(menu);
    if (pick == 0 || pick == 1) {
        if (extra.size() >= DrawingTools::limit)
            house.issue(L"Remove one of the added drawing apps before adding another.");
        else {
            pickingInstalled = pick == 1;
            choosing = true;
        }
    } else if (pick >= 3 && size_t(pick - 3) < extra.size()) {
        size_t index = size_t(pick - 3);
        if (extra.size() > group) {
            index *= group;
            if (index >= extra.size())
                return;
            vector<wstring> part;
            for (auto it = std::next(extra.begin(), index); it != extra.end() && part.size() < group; ++it)
                part.push_back(L"Remove " + it->second.substr(0, 52));
            const int n = house.audition(part);
            if (n < 0 || size_t(n) >= part.size())
                return;
            index += n;
        }
        extra.erase(std::next(extra.begin(), index));
        changed();
    }
}

void Pages::paper(Box card) {
    auto &sheet = *pad;
    const bool compact = where == Where::Panel;
    const auto outside = ui.look;
    const Box area{card.x, card.y, card.w, card.h - (compact ? 50 : 61)};
    sheet.paper = area;
    const auto paperId = id("practice pad");
    ui.hit(paperId, area, false);
    if (ui.isDown(paperId) && (ui.in.pressed & SCPrimary))
        sheet.point(ui.in.at, true);
    if (sheet.active) {
        for (Spot p : ui.path)
            sheet.point(p);
        sheet.point(ui.in.at);
        if (!(ui.in.held & SCPrimary) || !ui.isDown(paperId))
            sheet.active = false;
    }
    ui.fill(card, outside.card(), 20);
    ui.look = outside.onCard();
    const auto buttons = card.in(compact ? 11 : 14);
    const double height = compact ? 32 : 35, y = (area.bottom() + card.bottom() - height) * .5;
    const auto action = [&](Id key, int i, Icon icon, const wchar_t *help, bool enabled) {
        const Box rect{buttons.right() - height - (height + 7) * (2 - i), y, height, height};
        const bool before = ui.enabled;
        ui.enabled &= enabled;
        ui.describe(key, rect, help);
        auto style = Press::disc(height);
        style.size = 14;
        const bool hit = ui.press(key, rect, style, L"", icon, help);
        ui.enabled = before;
        return hit;
    };
    const double w = std::min(101., (buttons.w - 3 * (height + 7) - 12) * .5);
    for (int i = 0; i < 2; ++i) {
        const bool brush = i == 0, on = brush == sheet.brush;
        const auto name = brush ? L"Brush" : L"Pencil";
        const auto key = id("practice tool", i);
        const Box rect{buttons.x + (w + 7) * i, y, w, height};
        ui.describe(key, rect, name, Ui::Role::Check, on);
        const auto style = Press{on ? Press::Strong : Press::Pale, height, 8, 14, 750};
        if (ui.press(key, rect, style, [&](Box b, Colour c) {
                toolIcon(ui, b.middle() + Spot{-22, 0}, brush, c);
                ui.words(name, b.moved(10, 0), {13.5, 750}, c, Side::Middle);
            })) {
            sheet.brush = brush;
            ui.again();
        }
    }
    if (action(id("turn artist"), 0, Icon::Redo, L"Turn pet", true)) {
        sheet.facing = (sheet.facing + 1) % int(DrawingPad::angles.size());
        ui.again();
    }
    if (action(id("undo stroke"), 1, Icon::Undo, L"Undo stroke", !sheet.ink.empty()) || ui.take('Z', true)) {
        sheet.undo();
        ui.again();
    }
    if (action(id("clear sketch"), 2, Icon::Bin, L"Clear drawing", !sheet.ink.empty())) {
        sheet.clear();
        ui.again();
    }
    ui.look = outside;

    ui.fill(area, {1.f, .963f, .875f, 1}, 20);
    ui.fill({area.x, area.bottom() - 21, area.w, 21}, {1.f, .963f, .875f, 1});
    ui.clip(area.in(5));
    for (double y = area.y + 14; y < area.bottom() - 9; y += 16)
        for (double x = area.x + 14; x < area.right() - 9; x += 16)
            ui.disc({x, y}, .95, {.19f, .20f, .28f, .13f});
    if (sheet.ink.empty()) {
        const Box prompt{area.x, area.y + area.h * .41 - 16, area.w * .37, 32};
        ui.words(L"Draw here", prompt, {compact ? 15. : 19., 800}, {.25f, .23f, .32f, .73f}, Side::Middle);
    }
    vector<Spot> stroke;
    for (const auto &ink : sheet.ink) {
        stroke.clear();
        for (const auto &p : ink.points)
            stroke.push_back({area.x + area.w * p.x, area.y + area.h * p.y});
        const auto c = ink.brush ? mint : lead;
        const double width = ink.brush ? 8 : 2.2;
        if (stroke.size() == 1)
            ui.disc(stroke[0], width / 2, c);
        else
            ui.line(stroke, c, width);
    }
    ui.unclip();
    if (current) {
        if (prefs.enabled && !ui.reduced) {
            sheet.phase = std::fmod(sheet.phase + ui.elapsed * prefs.motion().speed / sc_clip(SCIdle).seconds, 1.);
            ui.again(1. / 30);
        }
        const auto place = sheet.placement(*current);
        SCPortrait pose{};
        sc_model_portrait(current->motion(), SCIdle, sheet.phase, place.yaw, place.size * k, &pose);
        const auto tool = prefs.drawing.tool(sheet.brush ? SCArtBrush : SCArtPencil, SCIdle);
        const RECT clip{LONG(area.x * k), LONG(area.y * k), LONG(area.right() * k), LONG(area.bottom() * k)};
        ui.lift();
        studio.draw(*current, pose, *ui.page, place.root.x * k, place.root.y * k,
                    !current->paleLine, true, &clip, true, tool);
        ui.lower();
    }
    ui.edge(card, outside.ink(.09), 1, 20);
}

void Pages::drawingTools() {
    const bool compact = where == Where::Panel;
    const auto before = ui.look;
    const double width = std::min(944., all.w - (compact ? 36 : 56));
    const double left = (all.w - width) * .5;
    const Box bar{left, head + (compact ? 5. : 10.), width, 36};
    ui.words(L"Drawing tools", {bar.x, bar.y, width - 90, bar.h}, {compact ? 21. : 25., 850}, ui.look.ink());
    const Box done{bar.right() - 80, bar.y, 80, 36};
    ui.describe(id("drawing done"), done, L"Done");
    if (ui.press(id("drawing done"), done, Press::strong(36), L"Done") ||
        ui.take(VK_ESCAPE)) {
        pad.reset();
        ui.keepPath = false;
        ui.path.clear();
        ui.forget();
        ui.focusKey(id("drawing tools"));
        ui.again();
        return;
    }
    const double y = bar.bottom() + (compact ? 9. : 17.);
    const double h = std::min(542., all.h - y - (compact ? foot + 10. : 25.));
    const Box options{compact ? left : left + width - 332, y, compact ? width : 332, h};
    if (!compact) {
        ui.fill(options, before.card(), 22);
        ui.look = before.onCard();
        ui.words(L"In drawing apps", {options.x + 19, y + 15, 288, 28}, {19, 800}, ui.look.ink());
    }
    const Box modes = compact ? Box{left, y, width, 38} : Box{options.x + 17, y + 55, 298, 39};
    const int mode = ui.segments(id("drawing mode"), modes, {L"Auto", L"Brush", L"Pencil", L"Off"},
                                 int(prefs.drawing.mode));
    if (mode != int(prefs.drawing.mode) && mode >= 0 && mode <= int(DrawingMode::Off)) {
        prefs.drawing.mode = DrawingMode(mode);
        if (mode == int(DrawingMode::Brush) || mode == int(DrawingMode::Pencil))
            pad->brush = mode == int(DrawingMode::Brush);
        changed();
    }
    const double x = modes.x + 3, w = modes.w - 6;
    const Box apps{x, options.bottom() - (compact ? 36 : 55), w, 36};
    const auto desc = current && current->imported ? L"Choose a built-in body so the tool fits your pet’s mouth."
        : prefs.drawing.mode == DrawingMode::Auto
            ? (house.preview ? L"Switch tools on the pad to see your pet match you. This preview stays inside Shadow."
                             : L"Matches the selected tool when available. Otherwise your pet carries the app’s usual brush or pencil.")
        : prefs.drawing.mode == DrawingMode::Off
            ? L"Your pet puts the tool away. You can still draw on the pad."
            : L"Your pet keeps this tool even if you switch tools on the practice pad.";
    const Box tip{x, compact ? apps.y - 52 : modes.bottom() + 10, w, compact ? 48. : 62.};
    ui.paragraph(desc, tip, {compact ? 13. : 14., 600}, ui.look.soft());
    if (!compact) {
        const double line = tip.bottom() + 11;
        ui.fill({x, line, w, 1}, ui.look.ink(.12));
        ui.words(L"Try it here", {x, line + 12, w, 24}, {16, 800}, ui.look.ink());
        ui.paragraph(L"Draw on the pad or turn your pet for another angle. Your sketch clears when you leave.",
                     {x, line + 41, w, 61}, {14, 600}, ui.look.soft());
        if (apps.y > line + 163)
            ui.paragraph(L"Paint, Krita, Photoshop and more. Extra apps use a brush in Auto.",
                         {x, apps.y - 55, w, 50}, {13, 600}, ui.look.soft());
    }
    auto title = wstring(L"Drawing apps");
    if (const auto n = prefs.drawing.extra.size())
        title += L" +" + std::to_wstring(n);
    ui.describe(id("drawing apps"), apps, title);
    if (ui.press(id("drawing apps"), apps, Press::pill(8, 14), title, Icon::Palette,
                 L"Includes Paint, Krita and Photoshop. Added apps use a brush in Auto without reading toolbars."))
        drawingApps();
    ui.look = before;
    const Box sketch = compact ? Box{left, modes.bottom() + 10, width, tip.y - modes.bottom() - 19}
                               : Box{left, y, width - options.w - 18, h};
    paper(sketch);
}
} // namespace win
