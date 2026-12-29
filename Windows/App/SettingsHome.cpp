// The desktop window keeps the size preview beside the inspector. In the tray,
// Motion is the first tab and the other topics keep the same order.
#include "Pages.hpp"

namespace win {
namespace {
void caption(Ui &ui, Box box, const wstring &name, const wstring &note) {
    const double x = box.x + 41, width = box.w - 45;
    ui.words(name, {x, box.middle().y - 21, width, 21}, ui.fitted(name, {15.5, 800}, width, .8),
             ui.look.ink());
    ui.words(note, {x, box.middle().y, width, 19}, ui.fitted(note, {13, 600}, width, .77),
             ui.look.soft());
}

void rule(Ui &ui, Box box) {
    ui.fill({box.x, box.bottom() - .5, box.w, 1}, ui.look.ink(.115));
}
} // namespace

void Pages::desk(Box b) {
    const double row = std::clamp((b.h - 120) / 5, 43., 56.);
    const double sky = b.h - 5 * row;
    ui.fill(b, ui.look.card(), 22);
    home.paint(ui, Home::Desk, {b.x, b.y, b.w, sky}, prefs.playScene, {}, 1, 22);
    const double w = b.w - 2 * Ui::barSide - Ui::barName - Ui::barSaid - 2 * Ui::barGap;
    const auto knob = [&](double v) {
        return b.x + Ui::barSide + Ui::barName + Ui::barGap + Ui::knobAt(v, 38, 132, w);
    };
    const double size = prefs.size, room = knob(38) - b.x - 24;
    const Spot paws{std::max(b.x + room + 21 + .08 * size, knob(size) - .33 * size), b.y + sky + 2};
    const auto name = prefs.called();
    const wstring status = petStatus();
    const Box title{b.x + 15, b.y + sky * .5 - 35, room, 42};
    ui.words(name, title, ui.fitted(name, {35, 850, -.85}, room, .24),
             ui.look.dark ? ui.look.strong() : ui.look.ink());
    ui.words(status, {title.x, title.bottom(), room, 20}, ui.fitted(status, {14, 700}, room, .65),
             ui.look.soft());
    if (!small)
        small = std::make_unique<Performer>(studio);
    small->show(ui, all, {size, paws, !prefs.enabled, ui.look.dark}, company(), voice);
    const auto outer = ui.look;
    ui.look = outer.onCard();
    double y = b.y + sky;
    motion(b.x, y, b.w, row, 0);
    ui.look = outer;
}

void Pages::controlRoom() {
    const bool panel = where == Where::Panel;
    const double wide = panel ? all.w - 36 : std::min(all.w - 72, 1000.);
    const double col = panel ? wide : (wide - 22) * .5, left = (all.w - wide) * .5;
    const double height = panel ? 416 : std::min(all.h - 115, 525.),
                 y = panel ? 68. : 64 + (all.h - 115 - height) * .5;
    const Box tabs{panel ? left : left + col + 22, y, col, 40};
    const Box card{tabs.x, tabs.bottom() + (panel ? 10 : 14), col, height - (panel ? 50 : 54)};
    const Box area = card.in(panel ? 15 : 16, 10);
    const auto outer = ui.look;
    if (topic < 0 || (!panel && topic == 0))
        topic = panel ? 0 : 1;
    static constexpr const wchar_t *captions[] = {L"Motion", L"Cursor", L"Reactions", L"Apps"};
    static constexpr Icon icons[] = {Icon::Motion, Icon::Arrow, Icon::Heart, Icon::Screen};
    const int first = panel ? 0 : 1;
    vector<Box> sections;
    const double stride = (tabs.w - 8) / (4 - first);
    for (int i = first; i < 4; ++i)
        sections.push_back({tabs.x + 4 + (i - first) * stride, tabs.y + 4, stride, 32});
    ui.fill(tabs, ui.look.card(), 15);
    const int pick =
        ui.choice(id("settings topics"), sections, topic - first,
                  [&](int i, const Box &b, bool active, double lit, bool focus) {
                      const auto name = captions[first + i];
                      const auto color = active ? ui.look.onStrong() : ui.look.ink();
                      ui.fill(b, active ? ui.look.strong() : ui.look.ink(lit * .1), 12);
                      const auto font = ui.fitted(name, {panel ? 13.5 : 14., active ? 800 : 700},
                                                  b.w - (panel ? 6 : 25), .85);
                      const double x = b.middle().x - (ui.wide(name, font) + (panel ? 0 : 21)) * .5;
                      if (!panel)
                          ui.icon(icons[first + i], {x + 7, b.middle().y}, 16, color);
                      ui.words(name, {x + (panel ? 0 : 21), b.y, 0, b.h}, font, color);
                      ui.describe(Ui::choiceKey(id("settings topics"), i), b, name, Ui::Role::Tab,
                                  active, id("settings topics"));
                      if (focus)
                          ui.focusRing(b, 12, 0);
                  });
    if (pick >= 0 && pick + first != topic) {
        topic = pick + first;
        if (panel && topic)
            small.reset();
        ui.again();
    }
    if (!panel || topic == 0) {
        const Box picture = panel ? card : Box{left, y, col, height - 60};
        desk(picture);
        const Box restore = panel ? Box{all.w - 145, all.h - foot - 50, 127, 36}
                                  : Box{left, picture.bottom() + 16, 128, 44};
        ui.describe(id("reset"), restore, L"Reset motion");
        if (ui.press(id("reset"), restore, Press::pill(9, 15), L"Reset motion", Icon::None,
                     L"Restore size, speed, sensitivity and rest times")) {
            prefs.resetMotion();
            changed();
        }
        if (!panel)
            pause({picture.right() - 110, restore.y, 110, 44}, 44, true);
    }
    if (topic) {
        ui.fill(card, outer.card(), 22);
        ui.look = outer.onCard();
        if (topic == 2)
            reactions(area);
        else
            links(area, topic == 3);
        ui.look = outer;
    }
    updateButton(panel ? Box{left, all.h - foot - 50, 134, 36}
                       : Box{all.w - 3 * buttonWide - 138, 10, 128, 36});
}

void Pages::links(Box area, bool apps) {
    if (!apps) {
        ui.words(L"Pointer", {area.x, area.y, area.w, 28}, {18, 850}, ui.look.ink());
        pointers({area.x, area.y + 33, area.w, 42});
        const wstring text =
            prefs.cursorOnly && !house.cursorAvailable()
                ? L"The arrow stays visible here. Your pet walks beside it."
            : prefs.mode() == 2 ? L"Your pet follows the pointer. The dot shows exactly where you click."
            : prefs.mode() == 1 ? L"Your pet stays at the dot, even when you move quickly."
                                : L"Keep the Windows pointer in view. Your pet follows beside it.";
        ui.paragraph(text, {area.x, area.y + 83, area.w, 42}, {13.5, 600}, ui.look.soft());
        area.y += 123;
        area.h -= 123;
    }
    const int n = apps ? 5 : 3;
    const double h = area.h / n;
    int index = 0;
    const auto link = [&](const char *key, Icon icon, const wchar_t *title, const wstring &desc) {
        const Box row{area.x, area.y + index * h, area.w, h};
        const Id control = id(key);
        if (++index < n)
            rule(ui, row);
        ui.describe(control, row, title);
        ui.help(control, row, desc);
        return ui.press(control, row.in(-4, 1), {Press::Bare, h, 0, 14, 700, false, false, 12},
                        [&](const Box &, Colour ink) {
                            const Spot center{row.x + 18, row.middle().y};
                            if (icon == Icon::None)
                                dotSample(center, 1.25);
                            else
                                ui.icon(icon, center, 22, ui.look.strong());
                            caption(ui, {row.x + 3, row.y, row.w - 21, row.h}, title, desc);
                            ui.icon(Icon::Next, {row.right() - 10, center.y}, 14, ink);
                        });
    };
    if (apps) {
        if (link("games", Icon::Screen, L"Games & Apps",
                 prefs.sight.enabled ? L"Current behavior · Crosshair"
                                     : L"Current behavior · Free Roam"))
            gamesPage(0);
        if (link("open free roam", Icon::Paw, L"Free Roam", L"Toys and tricks on another display"))
            gamesPage(1);
        if (link("open following", Icon::Arrow, L"Follow apps", L"Pick which cursors to follow"))
            gamesPage(2);
        if (link("open game list", Icon::Gamepad, L"Game list", L"Include games Shadow missed"))
            gamesPage(3);
        if (link("programs", Icon::EyeOff, L"Make way in apps…", L"Hide your pet in specific apps"))
            programs = true;
    } else {
        if (link("dot", Icon::None, L"Cursor dot", L"Shape, colors and typing cursor"))
            editing = true;
        if (link("open edge", Icon::Edge, L"Edges", L"Peeks, sprints and returns"))
            edging = true, zooming = false;
        if (link("open sight", Icon::Scope, L"Crosshair",
                 prefs.sight.enabled ? L"On in games" : L"Fixed aim point in games"))
            aiming = true, fromGames = false, sightPage = 0;
        if (editing || edging || aiming) {
            ui.forget();
            ui.again();
        }
    }
}

void Pages::reactions(Box area) {
    const double height = area.h / 7;
    bool any = false;
    int i = 0;
    const auto toggle = [&](const char *key, Icon icon, const wchar_t *name, const wchar_t *note,
                            bool &on, const wstring &help = {}) {
        const Box row{area.x, area.y + height * i, area.w - (i == 5 ? 40 : 0), height};
        if (++i < 7)
            rule(ui, row);
        const auto control = id(key);
        ui.describe(control, row, name, Ui::Role::Check, on);
        ui.help(control, row, help.empty() ? wstring(note) : help);
        if (ui.press(control, row.in(-3, 1), {Press::Bare, height, 0, 14, 700, false, false, 12},
                     [&](const Box &, Colour) {
                         ui.icon(icon, {row.x + 14, row.middle().y}, 21, ui.look.strong());
                         caption(ui, {row.x - 3, row.y, row.w - 50, row.h}, name, note);
                         const Box track{row.right() - 43, row.middle().y - 10, 43, 20};
                         ui.fill(track, on ? ui.look.strong() : ui.look.ink(.23), 10);
                         ui.disc({track.x + (on ? 30. : 13.), track.middle().y}, 8, with(white));
                         ui.oval({track.x + (on ? 27. : 16.), track.middle().y}, 7, 8, with(white));
                     })) {
            on = !on;
            any = true;
        }
    };
    toggle("typing", Icon::Keyboard, L"Typing", L"Steps away from text fields", prefs.typing,
           L"Taps along and steps away from text fields. Shadow never stores keys or text.");
    toggle("music", Icon::Note, L"Music", L"Bobs along to playback", prefs.music);
    toggle("power", Icon::Battery, L"Battery", L"Reacts to power and low battery", prefs.power);
    toggle("tricks", Icon::Sparkle, L"Little tricks", L"Yawns, dreams and plays", prefs.tricks);
    toggle("gestures", Icon::Hand, L"Gestures", L"Follows touchpad gestures", prefs.gestures);
    toggle("sounds", Icon::Wave, L"Sounds", L"Pet voices and effects", prefs.sound,
           speciesInfo(prefs.movement()).sounds);
    if (any) {
        if (!prefs.sound)
            voice.quiet();
        changed();
    }
    const Box volume{area.right() - 32, area.bottom() - height * 1.5 - 16, 32, 32};
    auto button = Press::disc(32);
    button.size = 14;
    const auto label =
        L"Effects volume " + std::to_wstring(std::lround(100 * prefs.effectsVolume)) + L"%";
    ui.describe(id("open effects"), volume, label);
    if (ui.press(id("open effects"), volume, button, L"",
                 prefs.effectsVolume > 0 ? Icon::Sound : Icon::Mute, label))
        effectsOpen = true;
    const Box row{area.x, area.bottom() - height, area.w, height};
    const auto drawing = id("drawing tools");
    ui.describe(drawing, row, L"Drawing tools");
    ui.help(drawing, row, L"Choose a tool for drawing apps or try it on the practice pad.");
    if (ui.press(drawing, row.in(-3, 1), {Press::Bare, height, 0, 14, 700, false, false, 12},
                 [&](const Box &, Colour ink) {
                     ui.icon(Icon::Palette, {row.x + 14, row.middle().y}, 21, ui.look.strong());
                     caption(ui, {row.x - 3, row.y, row.w - 20, row.h}, L"Drawing tools", prefs.drawing.description());
                     ui.icon(Icon::Next, {row.right() - 12, row.middle().y}, 14, ink);
                 }))
        openDrawing();
}
} // namespace win
