// The desktop window keeps the size preview beside the inspector. In the tray,
// Motion is the first tab and the other topics keep the same order.
#include "Pages.hpp"
#include "Pointer.hpp"
#include "SignIn.hpp"

namespace win {
namespace {
constexpr DWORD examples[]{32512, 32513, 32649, 32644, 32514};
Art roleArt(Ui &ui, DWORD role, const DotStyle &style) {
    const int side = role == 32512 || role == 32513 || role == 32649 ? 120 : 96;
    auto pixels = Pointer::forRole(role, side, style);
    for (size_t i = 0; i < pixels.size(); i += 4)
        for (int c = 0; c < 3; ++c)
            pixels[i + c] = uint8_t((pixels[i + c] * pixels[i + 3] + 127) / 255);
    return ui.art(pixels.data(), side, side, side * 4, 3., .5, .5);
}
void caption(Ui &ui, Box box, const wstring &name, const wstring &note) {
    const double x = box.x + 41, width = box.w - 45;
    if (box.h < 36.) {
        ui.words(name, {x, box.middle().y - 15, width, 16}, ui.fitted(name, {14, 800}, width, .85), ui.look.ink());
        ui.words(note, {x, box.middle().y + 1, width, 14}, ui.fitted(note, {11.8, 600}, width, .8), ui.look.soft());
        return;
    }
    if (box.h < 42.) {
        ui.words(name, {x, box.middle().y - 17, width, 18}, ui.fitted(name, {14.5, 800}, width, .83), ui.look.ink());
        ui.words(note, {x, box.middle().y + 1, width, 16}, ui.fitted(note, {12, 600}, width, .8), ui.look.soft());
        return;
    }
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

DWORD Pages::themeRole(Spot p) const {
    for (size_t i = 0; i < themeTargets.size(); ++i)
        if (themeTargets[i].has(p))
            return examples[i];
    if (ui.overWords())
        return 32513;
    for (const auto &control : ui.controls)
        if (control.enabled && control.box.has(p))
            return control.role == Ui::Role::Slider ? 32644 : control.role == Ui::Role::Edit ? 32513 : 32649;
    return 32512;
}
void Pages::pointerThemes(Box area) {
    auto &choice = prefs.pointerTheme;
    constexpr double gap = 6;
    const double w = (area.w - 2 * gap) / 3;
    const double h = std::clamp((area.h - 119) * .5, 53., 76.);
    const auto key = id("pointer themes");
    vector<Box> boxes;
    vector<wstring> labels;
    for (int i = 0; i < int(std::size(PointerTheme::choices)); ++i) {
        boxes.push_back({area.x + (i % 3) * (w + gap), area.y + (i / 3) * (h + gap), w, h});
        labels.emplace_back(PointerTheme::choices[i].name);
    }
    int next = ui.choice(key, boxes, choice.index, [&](int i, Box tile, bool on, double lit, bool focus) {
        ui.describe(Ui::choiceKey(key, i), tile, labels[i] + L" cursor", Ui::Role::Option, on, key);
        ui.fill(tile, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 13);
        const auto s = PointerTheme{true, i, 10}.style();
        const double scale = std::min(1.1, (h - 22) / 34);
        for (int j = 0; j < 2; ++j) {
            auto &image = themeCards[2 * i + j];
            if (!image)
                image = roleArt(ui, j ? 32649 : 32512, s);
            if (image)
                ui.place(image, {tile.middle().x + (j ? 15. : -10.) * scale, tile.middle().y - 7}, scale);
        }
        ui.words(labels[i], {tile.x, tile.bottom() - 22, tile.w, 19}, {13, 800},
                 ui.look.ink(), Side::Middle);
        if (on) {
            ui.edge(tile, ui.look.strong(), 2, 13);
            const Spot mark{tile.right() - 12, tile.y + 12};
            ui.disc(mark, 7, ui.look.strong());
            ui.icon(Icon::Check, mark, 9, ui.look.onStrong());
        }
        if (focus)
            ui.focusRing(tile, 13, 0);
    }, labels, 3);
    if (next != choice.index && next >= 0) {
        choice.index = next;
        changed();
    }
    const double y = area.y + 2 * (h + gap);
    const Box slide{area.x + 53, y + 3, area.w - 106, 32};
    ui.words(L"Small", {area.x, y, 47, 38}, {13, 700}, ui.look.soft());
    ui.words(L"Large", {area.right() - 48, y, 48, 38}, {13, 700}, ui.look.soft(), Side::Right);
    if (ui.slide(id("theme size"), slide, choice.size, 8, 14, 1).changed)
        changed();
    ui.describe(id("theme size"), slide, L"Cursor size " + std::to_wstring(int(choice.size)), Ui::Role::Slider);
    if (sampleTheme != choice) {
        themeExamples = {};
        sampleTheme = choice;
    }
    if (area.bottom() - y < 92)
        return;
    const wchar_t *const names[]{L"Arrow", L"Text", L"Link", L"Resize", L"Busy"};
    const double row = area.w / std::size(examples);
    for (int i = 0; i < int(std::size(examples)); ++i) {
        const Box cell{area.x + row * i, y + 39, row, 54};
        themeTargets[i] = cell;
        auto &picture = themeExamples[i];
        if (!picture)
            picture = roleArt(ui, examples[i], choice.style());
        if (picture)
            ui.place(picture, {cell.middle().x + (i == 0 ? 5 : 0), cell.y + 19}, 1.);
        ui.words(names[i], {cell.x, cell.bottom() - 16, cell.w, 16}, {11.5, 650},
                 ui.look.soft(), Side::Middle);
    }
    if (area.bottom() - y >= 122) {
        const wstring hint = L"Your pet stays in Shadow. Hover over a sample to try it.";
        ui.words(hint, {area.x, y + 99, area.w, 22}, ui.fitted(hint, {12.5, 600}, area.w, .78),
                 ui.look.soft(), Side::Middle);
    }
}

void Pages::links(Box area, bool apps) {
    if (!apps) {
        ui.words(L"Pointer", {area.x, area.y, area.w, 28}, {18, 850}, ui.look.ink());
        pointers({area.x, area.y + 33, area.w, 42});
        if (prefs.pointerTheme.enabled) {
            const Box moves{area.right() - 121, area.y - 2, 121, 31};
            ui.describe(id("try moves"), moves, L"Try moves");
            if (ui.press(id("try moves"), moves, Press::pill(8, 14), L"Try moves", Icon::Motion)) {
                openMoves();
                return;
            }
            return pointerThemes({area.x, area.y + 85, area.w, area.h - 85});
        }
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
    const int n = apps ? 8 : 4;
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
        if (link("living settings", Icon::Paw, L"Living Desktop", L"Friends, furniture and window play")) {
            openTool(Tool::Living);
            return;
        }
        if (link("visibility shortcuts", Icon::Keyboard, L"Pet shortcuts", L"Show or hide all desktop pets")) {
            openKeys();
            return;
        }
        const auto login = signin::state();
        const bool starts = login == signin::State::On;
        const Box sign{area.x, area.y + index++ * h, area.w, h};
        const auto action = id("open at login");
        const bool changeable = starts || login == signin::State::Off;
        rule(ui, sign);
        ui.describe(action, sign, L"Open at sign-in", Ui::Role::Check, starts);
        const wstring detail = login == signin::State::Portable ? L"Available after installing with Setup"
                             : !changeable ? L"Check your Windows Startup folder"
                             : L"Start quietly in the tray";
        ui.help(action, sign, detail);
        if (ui.press(action, sign.in(-4, 1), {Press::Bare, h, 0, 14, 700, false, false, 12},
                     [&](const Box &, Colour) {
                         ui.icon(Icon::Screen, {sign.x + 18, sign.middle().y}, 22, ui.look.strong());
                         caption(ui, {sign.x + 3, sign.y, sign.w - 54, sign.h}, L"Open at sign-in", detail);
                         const Box track{sign.right() - 43, sign.middle().y - 10, 43, 20};
                         ui.fill(track, starts ? ui.look.strong() : ui.look.ink(changeable ? .23 : .10), 10);
                         ui.disc({track.x + (starts ? 30. : 13.), track.middle().y}, 8, with(white));
                     })) {
            if (!changeable) house.issue(detail);
            else if (!signin::set(!starts)) house.issue(L"Couldn’t update the sign-in shortcut. Your other settings are unchanged.");
            ui.again();
        }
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
        if (link("dot", Icon::None, L"Cursor dot", L"Shape, trails, clicks and typing"))
            editing = true;
        if (link("try moves", Icon::Motion, L"Try moves", L"Drag and scroll with your pet")) {
            openMoves();
            return;
        }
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
    const double height = area.h / 9;
    bool any = false;
    int i = 0;
    const auto toggle = [&](const char *key, Icon icon, const wchar_t *name, const wchar_t *note,
                            bool &on, const wstring &help = {}) {
        const Box row{area.x, area.y + height * i, area.w - (i == 6 ? 40 : 0), height};
        if (++i < 9)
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
    const Box rhythm{area.x, area.y + height * i++, area.w, height};
    const auto games = id("rhythm games");
    ui.describe(games, rhythm, L"Rhythm games");
    rule(ui, rhythm);
    if (ui.press(games, rhythm.in(-3, 1), {Press::Bare, height, 0, 14, 700, false, false, 12},
                 [&](const Box &, Colour ink) {
                     ui.icon(Icon::Gamepad, {rhythm.x + 14, rhythm.middle().y}, 21, ui.look.strong());
                     caption(ui, {rhythm.x - 3, rhythm.y, rhythm.w - 20, rhythm.h}, L"Rhythm games",
                             prefs.rhythm.rules.empty() ? L"Choose games and try a dance" : L"Dance to selected games");
                     ui.icon(Icon::Next, {rhythm.right() - 12, rhythm.middle().y}, 14, ink);
                 })) {
        openRhythm();
        return;
    }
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
    const Box volume{area.right() - 32, area.bottom() - height * 2.5 - 16, 32, 32};
    auto button = Press::disc(32);
    button.size = 14;
    const auto label =
        L"Effects volume " + std::to_wstring(std::lround(100 * prefs.effectsVolume)) + L"%";
    ui.describe(id("open effects"), volume, label);
    if (ui.press(id("open effects"), volume, button, L"",
                 prefs.effectsVolume > 0 ? Icon::Sound : Icon::Mute, label))
        effectsOpen = true;
    const Box library{area.x, area.bottom() - 2 * height, area.w, height};
    const auto sounds = id("sound library");
    ui.describe(sounds, library, L"Sound library");
    rule(ui, library);
    if (ui.press(sounds, library.in(-3, 4), {Press::Bare, height, 0, 14, 700, false, false, 12},
                 [&](const Box &, Colour ink) {
                     ui.icon(Icon::Sliders, {library.x + 14, library.middle().y}, 21, ui.look.strong());
                     caption(ui, {library.x - 3, library.y, library.w - 20, library.h},
                             L"Sound library", L"Choose clips and adjust each volume");
                     ui.icon(Icon::Next, {library.right() - 12, library.middle().y}, 14, ink);
                 })) {
        openSounds();
        return;
    }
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
