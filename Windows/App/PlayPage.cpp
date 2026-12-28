#include "Pages.hpp"

namespace win {
namespace {
// Compact scene symbols are drawn on the same pixel grid as the tray controls.
void sceneryIcon(Ui &u, int scene, Spot p, Colour c) {
    if (scene == 0) {
        u.line({p + Spot{-8, 0}, p + Spot{0, -7}, p + Spot{8, 0}}, c, 2.4);
        u.fill({p.x - 6, p.y, 12, 7}, c, 1.6);
        u.shape({p + Spot{-6, 0}, p + Spot{0, -5}, p + Spot{6, 0}}, c);
        u.fill({p.x - 1.7, p.y + 2, 3.4, 5}, u.look.card(), .65);
    } else if (scene == 1) {
        u.line({p + Spot{0, 0}, p + Spot{0, 7}}, c, 2.8);
        for (Spot d : {Spot{-4, -1}, Spot{4, -1}, Spot{0, -5}})
            u.disc(p + d, 4, c);
        u.line({p + Spot{-4, 7}, p + Spot{4, 7}}, c, 2.);
    } else {
        for (int j = -1; j <= 1; ++j) {
            vector<Spot> line;
            for (int i = -8; i <= 8; ++i)
                line.push_back(p + Spot{double(i), 4.5 * j + 1.25 * std::cos(.72 * i)});
            u.line(line, c, 1.9);
        }
    }
}
void skyIcon(Ui &ui, bool night, Spot center, Colour c) {
    if (night) {
        ui.disc(center, 4.5, c);
        for (int i = 0; i < 8; ++i) {
            const double angle = pi * i / 4;
            auto p = [&](double r) { return center + Spot{std::cos(angle) * r, std::sin(angle) * r}; };
            ui.line({p(6.7), p(8)}, c, 1.8);
        }
    } else {
        vector<Spot> moon;
        for (int i = 0; i <= 26; ++i) {
            const double a = -pi * .53 - i * .5 * pi * 2.99 / 26;
            moon.push_back(center + Spot{7. * std::cos(a), 1 + 7. * std::sin(a)});
        }
        for (int i = 0; i <= 17; ++i) {
            const double a = pi * .305 + i * .974 * pi / 17;
            moon.push_back(center + Spot{4.9 + 6. * std::cos(a), -3.8 + 6. * std::sin(a)});
        }
        ui.shape(moon, c);
        auto p = center + Spot{4, -4};
        ui.line({p - Spot{2, 0}, p + Spot{2, 0}}, c, 1.5);
        ui.line({p - Spot{0, 2}, p + Spot{0, 2}}, c, 1.5);
    }
}
} // namespace

void Pages::play() {
    const bool window = where == Where::Window;
    const Look outer = ui.look;
    if (!room)
        room = std::make_unique<Room>(studio);
    const Box floor{0, 0, all.w, window ? all.h - 132 : 402};
    ui.enabled = !help;
    if (prefs.playInverted)
        ui.look = ui.look.switched();
    room->scenery(ui, floor, prefs.playScene);
    if (std::exchange(playing, prefs.cat) != prefs.cat) {
        room->resetToys();
        said.clear();
        dragged = -1;
        dragging = false;
    }
    if (auto s = room->news(); !s.empty())
        tell(s);
    room->draw(ui, floor, company(), voice, pointerMode(), prefs.effectsVolume, true);
    if (now - saidAt > 1.35 || room->games().progress().active())
        said.clear();
    if (!said.empty()) {
        const Type t{14, 700};
        const auto width = std::min(floor.w - 24, ui.wide(said, t) + 28);
        const Box label{(floor.w - width) / 2, floor.bottom() - 42, width, 32};
        ui.fill(label, ui.look.card(), 16);
        ui.words(said, label, t, ui.look.ink(), Side::Middle);
        ui.again(1.36 - (now - saidAt));
    }
    ui.look = outer;
    strip({0, floor.bottom(), all.w, window ? 132. : 139.});
    // A drag keeps its original shelf item, even when it crosses another tile.
    if (dragged >= 0) {
        const auto item = shelfItems[dragged];
        if (std::hypot(ui.in.at.x - draggedFrom.x, ui.in.at.y - draggedFrom.y) > 5)
            dragging = true;
        if (dragging)
            ToyArt::get(ui).button(ui, item, ui.in.at, 1.18, prefs.movement());
        if (ui.in.released & SCPrimary) {
            if (dragging && floor.has(ui.in.at) && ui.in.at.y > head)
                room->give(item, &ui.in.at);
            dragged = -1;
            dragging = false;
        }
        ui.again();
    }
    if (help)
        howTo();
    ui.look = outer;
}

void Pages::strip(const Box &b) {
    const bool window = where == Where::Window;
    const Look before = ui.look;
    ui.fill(b, ui.look.card());
    // Only the shelf changes. Keep the existing floor and toy event coordinates.
    const double light = ui.look.dark ? .7 : 1.;
    ui.blend({b.x, b.y, b.w, 5}, mix(ui.look.card(), with({.97, .72, .45}), light),
             mix(ui.look.card(), with({.67, .38, .27}), light), true);
    ui.look = ui.look.onCard();
    const double w = std::min(966., b.w - (window ? 40 : 24)), x = b.x + (b.w - w) * .5,
                 y = b.y + (window ? 10 : 16);
    const auto &rounds = room->games();
    if (rounds.progress().active()) {
        roundControls({x, y, w, b.h - 20}, rounds.progress());
        ui.look = before;
        return;
    }
    auto sound = [&](double start, double width) {
        if (ui.press(id("mute"), {start, y, 36, 36}, Press::bare(36, 16), L"",
                     prefs.sound ? Icon::Sound : Icon::Mute,
                     (prefs.sound ? L"Mute " : L"Unmute ") + prefs.called())) {
            prefs.sound = !prefs.sound;
            if (prefs.sound)
                room->volumeLevel(prefs.effectsVolume);
            changed();
        }
        const Box groove{start + 40, y + 4, width - 47, 28};
        const auto volume = ui.slide(id("volume"), groove, prefs.effectsVolume, 0, 1, .01, 5, !prefs.sound);
        if (volume.changed) {
            if (prefs.sound) room->volumeLevel(prefs.effectsVolume);
            if (!prefs.effectsVolume) voice.quiet();
        }
        if (volume.ended) changed();
        ui.help(id("volume"), groove, L"Effects volume  ·  " + std::to_wstring(int(std::lround(prefs.effectsVolume * 100))) + L"%");
    };
    if (!window && playVolume) {
        sound(x, w - 85);
        if (ui.press(id("volume done"), {x + w - 78, y, 78, 36}, Press::strong(36), L"Done") ||
            ui.take(VK_ESCAPE))
            playVolume = false;
    } else {
        const double tabs = window ? 142 : 122, slot = window ? 40 : (w - tabs - 6) / 6;
        gameShelf = ui.segments(id("play tabs"), {x, y, tabs, 37}, {L"Toys", L"Games"}, gameShelf) == 1;
        static const wchar_t *const scenes[] = {L"Sunroom", L"Orchard", L"Seaside"};
        const int scene = std::clamp(prefs.playScene, 0, 2);
        const double sceneWidth = window ? 132 : 34, pawWidth = window ? 128 : 34,
                     size = window ? 36 : 34;
        const auto right = x + w;
        const double soundWidth = window ? std::clamp(w - 550., 134., 176.) : slot;
        const double soundX = right - 2 * slot - soundWidth;
        const double free = soundX - (x + tabs) - sceneWidth - slot - pawWidth;
        const double start =
            window ? x + tabs + std::max(0., free * .5) : right - 6 * slot + (slot - size) * .5;
        const Box cycle{start, y + 2, sceneWidth, 33};
        ui.describe(id("play room"), cycle, wstring(L"Change room, ") + scenes[scene]);
        if (ui.press(id("play room"), cycle, Press::pale(33), [&](const Box &q, Colour c) {
                auto p = q.middle();
                if (window)
                    p.x = q.x + 20;
                sceneryIcon(ui, scene, p, c);
                if (window) {
                    ui.words(scenes[scene], {p.x + 6, q.y, q.w - 48, q.h}, {14, 800}, c, Side::Middle);
                    const Spot m{q.right() - 15, p.y};
                    ui.line({m + Spot{-2, -4}, m + Spot{2, 0}, m + Spot{-2, 4}}, c, 1.8);
                }
            })) {
            prefs.playScene = (scene + 1) % 3;
            tell(scenes[prefs.playScene]);
            changed();
        }
        ui.help(id("play room"), cycle, wstring(L"Change room · ") + scenes[scene]);
        const Box light{window ? cycle.right() + 2 : start + slot, y + 1, size, size};
        ui.describe(id("light"), light, L"Switch between day and night");
        if (ui.press(id("light"), light, Press::bare(size, 15), [&](const Box &q, Colour c) {
                skyIcon(ui, ui.look.dark != prefs.playInverted, q.middle(), c);
            })) {
            prefs.playInverted = !prefs.playInverted;
            changed();
        }
        ui.help(id("light"), light, L"Switch between day and night");
        const bool enabled = ui.enabled;
        const bool solo = prefs.independentPlay && !ui.reduced;
        const Box paw{window ? cycle.right() + slot : start + 2 * slot, y + 2, pawWidth, 33};
        Press selected = Press::pale(33);
        selected.on = solo;
        ui.enabled = enabled && !ui.reduced;
        ui.describe(id("solo play"), paw, L"Solo play", Ui::Role::Check, solo);
        if (ui.press(id("solo play"), paw, selected, [&](const Box &q, Colour c) {
                const auto m = q.middle();
                ui.icon(Icon::Paw, {window ? q.x + 19 : m.x, m.y}, 16, c);
                if (window) {
                    ui.words(L"Solo play", {q.x + 27, q.y, 75, q.h}, {14, 800}, c, Side::Middle);
                    if (solo)
                        ui.icon(Icon::Check, {q.right() - 16, m.y}, 13, c);
                } else if (solo)
                    ui.disc({q.right() - 4, q.y + 4}, 3.35, with(ui.look.eye));
            })) {
            prefs.independentPlay = !prefs.independentPlay;
            tell(prefs.independentPlay ? L"Your pet can choose a toy" : L"You choose the toys");
            changed();
        }
        ui.enabled = enabled;
        ui.help(id("solo play"), paw,
                ui.reduced ? L"Solo play pauses with reduced motion"
                           : L"Let your pet pick a toy when the room is quiet");
        auto tool = [&](Id key, int n, Icon symbol, const wchar_t *tip) {
            ui.describe(key, {right - slot * n + (slot - size) * .5, y + 1, size, size}, tip);
            return ui.press(key, {right - slot * n + (slot - size) * .5, y + 1, size, size},
                            Press::bare(size, 16), L"", symbol, tip);
        };
        if (window)
            sound(soundX, soundWidth);
        else if (tool(id("play sound"), 3, prefs.sound ? Icon::Sound : Icon::Mute,
                      L"Play sound and volume")) {
            playVolume = true;
            if (!prefs.sound) {
                prefs.sound = true;
                changed();
                room->volumeLevel(prefs.effectsVolume);
            }
        }
        if (tool(id("tidy"), 2, Icon::Undo, L"Put the toys away")) {
            room->resetToys();
            tell(L"Toys put away");
        }
        if (tool(id("ask"), 1, Icon::Question, L"What to try"))
            help = true;
    }
    const double bottom = y + (window ? 45 : 49);
    const auto family = prefs.movement();
    auto &kit = ToyArt::get(ui);
    if (gameShelf) {
        constexpr RoomGame games[] = {RoomGame::Bubbles, RoomGame::Toss, RoomGame::Find};
        constexpr Item symbols[] = {SCRoamBubbles, SCRoamBall, SCRoamBox};
        const double gap = window ? 10 : 6, width = (w - 2 * gap) / 3;
        for (int i = 0; i < 3; ++i) {
            const Box tile{x + i * (width + gap), bottom, width, window ? 66. : 58.};
            const auto game = games[i];
            const Round fresh{game};
            Press style = Press::pale(tile.h);
            style.corner = 15;
            ui.describe(id("start game", i), tile, Round::title(game));
            if (ui.press(id("start game", i), tile, style, [&](const Box &p, Colour c) {
                    if (window) {
                        kit.button(ui, symbols[i], {p.x + 33, p.middle().y}, .93, family);
                        const double left = p.x + 62, wide = p.w - 69;
                        const Type small{12, 600};
                        const double rows = ui.high(fresh.prompt(), small, wide);
                        const double first = p.middle().y - (22 + rows) / 2;
                        ui.words(Round::title(game), {left, first, wide, 20}, {15, 800}, c);
                        ui.paragraph(fresh.prompt(), {left, first + 22, wide, rows}, small,
                                     ui.look.soft());
                    } else {
                        kit.button(ui, symbols[i], {p.middle().x, p.y + 19}, .67, family);
                        ui.words(Round::title(game), {p.x, p.y + 34, p.w, 21}, {12, 800}, c,
                                 Side::Middle);
                    }
                })) {
                room->start(game);
                said.clear();
                ui.again();
            }
            ui.help(id("start game", i), tile, fresh.prompt());
        }
    } else {
        const double stride = w / shelfItems.size();
        for (int i = 0; i < int(shelfItems.size()); ++i) {
            const Item item = shelfItems[i];
            const Box tile{x + i * stride + 1, bottom, stride - 2, window ? 67. : 50.};
            Press style = Press::bare(tile.h, 14, false);
            style.on = rounds.out(item);
            style.corner = 15;
            const auto key = id("toy", i);
            ui.describe(key, tile, PlayRounds::name(item, family), Ui::Role::Check, style.on);
            const bool fired = ui.press(key, tile, style, [&](const Box &p, Colour c) {
                const Spot m{p.middle().x, p.y + (window ? 25. : 26.)};
                kit.button(ui, item, m, window ? 1. : .82, family);
                if (window) {
                    const wstring label = PlayRounds::name(item, family);
                    const auto type = ui.fitted(label, {13, 750}, p.w - 5, .8);
                    ui.words(label, {p.x, p.y + 46, p.w, 19}, type, c, Side::Middle);
                }
                if (style.on) {
                    Spot at{p.right() - (window ? 11 : 7), p.y + (window ? 11. : 8.)};
                    ui.disc(at, 6.5, ui.look.ink());
                    ui.icon(Icon::Check, at, 8, ui.look.card());
                }
            });
            if (ui.isDown(key) && dragged < 0) {
                dragged = i;
                draggedFrom = ui.in.at;
                dragging = false;
            }
            if (fired && !dragging) {
                room->give(item);
                ui.again();
            }
            ui.help(key, tile, PlayRounds::help(item, family));
        }
    }
    ui.look = before;
}

void Pages::roundControls(const Box &b, const Round &state) {
    const bool window = where == Where::Window;
    const auto game = state.game;
    const double x = b.x, y = b.y, w = b.w, right = b.right();
    const Box back{x, y, window ? 84. : 73., 36};
    ui.describe(id("leave game"), back, L"Leave game");
    if (ui.press(id("leave game"), back, Press::pill(8, 14), L"Leave", Icon::None,
                 L"Leave game (Esc)") ||
        ui.take(VK_ESCAPE)) {
        room->resetToys();
        gameShelf = true;
        ui.again();
        return;
    }
    ui.words(Round::title(game), {back.right() + 12, y, w - 168, 36}, {17, 850}, ui.look.ink());
    const Box score{right - 80, y, 80, 36};
    ui.fill(score, ui.look.pale(), 18);
    ui.icon(state.finished() ? Icon::Sparkle : Icon::Paw, {score.x + 17, score.middle().y}, 14,
            ui.look.ink());
    ui.words(std::to_wstring(state.score) + L" / " + std::to_wstring(state.goal()),
             {score.x + 25, y, 48, 36}, {15, 850}, ui.look.ink(), Side::Middle);
    const bool find = game == RoomGame::Find && !state.finished();
    const double by = y + (window ? 56. : 46.);
    const double action = state.finished() ? 125. : game == RoomGame::Toss ? 115. : 102.;
    const auto words = game == RoomGame::Toss && !canine(prefs.movement()) && !state.finished()
                           ? L"Flick the yarn through each target"
                           : state.prompt();
    if (find && !window)
        ui.words(words, {x, by + 41, w, 22}, {12, 700}, ui.look.ink(), Side::Middle);
    else {
        const double wide = w - (find ? 328. : action + 15);
        const Type t{window ? 15. : 13., 700};
        const double lines = ui.high(words, t, wide);
        ui.paragraph(words, {x, by + 21 - lines / 2, wide, lines}, t, ui.look.ink());
    }
    if (find) {
        const double width = window ? 98. : (w - 16) / 3;
        static const wchar_t *const names[] = {L"1 · Left", L"2 · Middle", L"3 · Right"};
        const bool enabled = ui.enabled;
        ui.enabled = enabled && state.picking;
        for (int i = 0; i < 3; ++i) {
            const Box tile{right - (3 - i) * width - (2 - i) * 8, by, width, window ? 42. : 38.};
            const bool fired = ui.press(id("guess", i), tile, Press::pale(tile.h), names[i]);
            if (ui.enabled && (fired || ui.take(UINT('1' + i)) || ui.take(UINT(VK_NUMPAD1 + i)))) {
                room->assist(i);
                ui.again();
                break;
            }
        }
        ui.enabled = enabled;
    } else {
        const auto next = state.finished()            ? L"Play again"
                          : game == RoomGame::Bubbles ? L"Pop one"
                                                      : L"Aim & toss";
        Press style = Press::strong(42);
        style.size = 15;
        if (ui.press(id("game assist"), {right - action, by, action, 42}, style, next)) {
            if (state.finished())
                room->start(game);
            else
                room->assist();
            ui.again();
        }
    }
}
} // namespace win
