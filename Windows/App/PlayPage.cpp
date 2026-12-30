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
    } else if (scene == 3) {
        u.shape({p + Spot{-10, 6}, p + Spot{-2, -8}, p + Spot{6, 6}}, c);
        u.shape({p + Spot{0, 6}, p + Spot{5, -4}, p + Spot{10, 6}}, c);
        u.line({p + Spot{-5, -1}, p + Spot{-3, -2}, p + Spot{-1, 0}, p + Spot{1, -2}}, u.look.card(), 1.3);
    } else if (scene == 4) {
        u.ovalEdge(p + Spot{0, 5}, 8, 2.7, c, 1.5);
        u.oval(p + Spot{0, 1}, 2.5, 6, c);
        u.oval(p + Spot{-4, 1}, 3, 3, c);
        u.oval(p + Spot{4, 1}, 3, 3, c);
        u.disc(p + Spot{6, -6}, 1.6, c);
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
bool numberKey(Ui &ui, int i) {
    return ui.enabled && (ui.take(UINT('1' + i)) || ui.take(UINT(VK_NUMPAD1 + i)));
}

void gameChoices(Ui &ui, Room &room, const Prefs &prefs, const Box &row, bool window) {
    const int columns = window ? 6 : 3;
    const double gap = window ? 7 : 5, width = (row.w - (columns - 1) * gap) / columns;
    const double high = window ? 64 : 34;
    const double side = window ? (width >= 130 ? 33 : 27) : 22;
    constexpr Item symbols[] = {SCRoamBubbles, SCRoamBall, SCRoamBox};
    const auto &art = ToyArt::get(ui);
    for (int i = 0; i < int(roomGames.size()); ++i) {
        const Id key = id("start game", i);
        const RoomGame game = roomGames[i];
        const Box tile{row.x + (i % columns) * (width + gap), row.y + (i / columns) * (high + gap), width, high};
        const auto score = prefs.playRecords.best(game);
        const wstring best = score ? Round::resultLabel(game, *score) : L"";
        const wstring title = Round::title(game);
        const wstring hint = wstring(Round{game}.prompt()) + (score ? L" · Best " + best : L"");
        const wstring name = std::to_wstring(i + 1) + L" · " + title;
        ui.describe(key, tile, name + L". " + hint);
        Press style = Press::pale(high);
        style.corner = window ? 15 : 11;
        const bool fired = ui.press(key, tile, style, [&](const Box &p, Colour c) {
            const Spot icon{p.x + 6 + side * .5, p.middle().y};
            if (i < int(std::size(symbols)))
                art.button(ui, symbols[i], icon, side / 48., prefs.movement());
            else
                RoomChallenge::icon(ui, game, icon, side);
            const double left = p.x + side + (window ? 11 : 9);
            const double space = p.right() - left - 4;
            const auto type = ui.fitted(title, {window ? 13.5 : 12., 800}, space, .8);
            const bool two = score && window;
            ui.words(title, {left, p.middle().y - (two ? 20 : 10), space, 20}, type, c);
            if (two) {
                const bool badge = ui.wide(best, {10.5, 650}) + 16 <= space;
                if (badge) ui.icon(Icon::Sparkle, {left + 6, p.middle().y + 10}, 12, ui.look.soft());
                const double dx = badge ? 15 : 0;
                const Type detail = ui.fitted(best, {11.5, 650}, space - dx, .8);
                ui.words(best, {left + dx, p.middle().y, space - dx, 19}, detail, ui.look.soft());
            }
        });
        ui.help(key, tile, name + L" · " + hint);
        if (fired || numberKey(ui, i)) {
            room.start(game);
            ui.again();
        }
    }
}

void challengeControls(Ui &ui, Room &room, const Box &row, bool window) {
    const auto game = room.games().progress().game;
    const auto &challenge = *room.games().challenge();
    const auto hint = challenge.hint(ui.reduced);
    const bool bells = game == RoomGame::Bells, post = game == RoomGame::Post;
    wstring spoken = hint.words;
    if (post && hint.ready) {
        const auto location = [](int cell) {
            return L"row " + std::to_wstring(3 - cell / 5) + L", column " + std::to_wstring(1 + cell % 5);
        };
        spoken += L". Pet at " + location(challenge.cell()) + L". Target at " + location(challenge.goal());
    } else if (game == RoomGame::Stars && hint.ready) {
        spoken = L"Star in lane " + std::to_wstring(challenge.starLane() + 1) + L". Rain in lane " +
                 std::to_wstring(challenge.rainLane() + 1);
    }
    const int n = post ? 4 : 3;
    const double gap = window ? 8 : 6, repeat = bells ? 46 : 0;
    const double width = window ? (post ? 65 : bells ? 109 : 99) : (row.w - (n - 1) * gap - repeat) / n;
    const double left = row.right() - n * width - (n - 1) * gap - repeat;
    if (window)
        ui.words(hint.words, {row.x, row.y, left - row.x - 12, 40}, {15, 700}, ui.look.ink());
    else
        ui.words(hint.words, {row.x, row.y + 42, row.w, 22}, {13, 700}, ui.look.ink(), Side::Middle);
    const bool enabled = ui.enabled;
    int choice = -1;
    for (int i = 0; i < n; ++i) {
        constexpr const wchar_t *lanes[] = {L"Left", L"Middle", L"Right"};
        constexpr const wchar_t *directions[] = {L"Left", L"Up", L"Down", L"Right"};
        constexpr UINT keys[] = {VK_LEFT, VK_UP, VK_DOWN, VK_RIGHT};
        const Id key = id("challenge", i);
        const bool pressed = hint.pressed == i;
        const Box tile{left + i * (width + gap), row.y, width, 40};
        const wstring name = post ? wstring(L"Step ") + directions[i]
                                  : std::to_wstring(i + 1) + L" · " + (bells ? RoomChallenge::notes[i] : lanes[i]);
        const wstring shortcut = post ? wstring(directions[i]) + L" arrow" : L"Press " + std::to_wstring(i + 1);
        ui.enabled = enabled && hint.ready && (!post || challenge.canStep(i));
        ui.describe(key, tile, name + L". " + spoken, Ui::Role::Button, pressed);
        Press style = pressed && !post ? Press::strong(40) : Press::pale(40);
        style.on = pressed;
        style.corner = 13;
        const bool fired = ui.press(key, tile, style, [&](const Box &q, Colour ink) {
            if (post) {
                constexpr Spot vectors[] = {{-1, 0}, {0, -1}, {0, 1}, {1, 0}};
                const Spot d = vectors[i], p = q.middle();
                const auto at = [&](double along, double across = 0.) {
                    return p + Spot{d.x * along - d.y * across, d.y * along + d.x * across};
                };
                ui.line({at(-8), at(8)}, ink, 2.3);
                ui.line({at(1, -6.5), at(8), at(1, 6.5)}, ink, 2.3);
            } else {
                const double side = bells ? (window ? 26 : 22) : 0, space = q.w - side - 10;
                const Type t = ui.fitted(name, {window ? 14. : 13., 750}, space, .8);
                const double x = q.middle().x - (ui.wide(name, t) + side) * .5;
                if (bells) RoomChallenge::icon(ui, game, {x + side * .5 - 2, q.middle().y}, side, i);
                ui.words(name, {x + side, q.y, space, q.h}, t, ink);
            }
        });
        ui.help(key, tile, name + L" · " + shortcut);
        // Consume blocked arrows as well. Page tabs should never move a pet
        // through a wall, or take the player to another page during a turn.
        const bool keyed = enabled && (post ? ui.take(keys[i]) : numberKey(ui, i));
        if (ui.enabled && (fired || keyed)) choice = i;
    }
    if (bells) {
        ui.enabled = enabled && hint.ready;
        const Id key = id("repeat tune");
        const Box b{row.right() - 40, row.y, 40, 40};
        ui.describe(key, b, L"Repeat tune · R. " + hint.words);
        if (ui.press(key, b, Press::disc(40), L"", Icon::Undo, L"Repeat tune · R") ||
            (ui.enabled && ui.take('R')))
            choice = 3;
    }
    ui.enabled = enabled;
    // Only now is it safe for a final choice to retire the challenge.
    if (choice >= 0) {
        room.assist(choice);
        ui.again();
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
    // A round can finish either in the simulation or via a shelf button.
    if (room->saveResult(prefs.playRecords)) changed();
    strip({0, floor.bottom(), all.w, window ? 132. : 139.});
    if (room->saveResult(prefs.playRecords)) changed();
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
            if (prefs.sound) {
                voice.level(prefs.effectsVolume);
                room->volumeLevel(prefs.effectsVolume);
            } else
                voice.quiet();
            changed();
        }
        const Box groove{start + 40, y + 4, width - 47, 28};
        const auto volume = ui.slide(id("volume"), groove, prefs.effectsVolume, 0, 1, .01, 5, !prefs.sound);
        if (volume.changed) {
            if (prefs.sound) {
                voice.level(prefs.effectsVolume);
                room->volumeLevel(prefs.effectsVolume);
            }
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
        static const wchar_t *const scenes[] = {L"Sunroom", L"Orchard", L"Seaside", L"Alpine", L"Pond"};
        const int scene = std::clamp(prefs.playScene, 0, int(std::size(scenes)) - 1);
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
            prefs.playScene = (scene + 1) % int(std::size(scenes));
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
                voice.level(prefs.effectsVolume);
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
        gameChoices(ui, *room, prefs, {x, bottom, w, b.bottom() - bottom}, window);
        if (room->games().progress().active()) said.clear();
    } else {
        const double stride = w / shelfItems.size();
        shelfArea = {x, bottom, w, window ? 67. : 50.};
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
    const wstring title = Round::title(game);
    const auto record = prefs.playRecords.best(game);
    const wstring best = record ? L"Best · " + Round::resultLabel(game, *record) : L"";
    const wstring tally = std::to_wstring(state.score) + L" / " + std::to_wstring(state.goal());
    ui.describe(id("leave game"), back, L"Leave " + title + L" · " + tally + (record ? L". " + best : L""));
    if (ui.press(id("leave game"), back, Press::pill(8, 14), L"Leave", Icon::None,
                 L"Leave game (Esc)") ||
        (ui.enabled && ui.take(VK_ESCAPE))) {
        room->resetToys();
        gameShelf = true;
        ui.again();
        return;
    }
    const auto titleWidth = ui.wide(title, {17, 850});
    ui.words(title, {back.right() + 12, y, w - 168, 36}, {17, 850}, ui.look.ink());
    if (window && record)
        ui.words(best, {back.right() + 26 + titleWidth, y, w - titleWidth - 208, 36}, {13, 650}, ui.look.soft());
    const Box score{right - 80, y, 80, 36};
    ui.fill(score, ui.look.pale(), 18);
    ui.icon(state.finished() ? Icon::Sparkle : Icon::Paw, {score.x + 17, score.middle().y}, 14,
            ui.look.ink());
    ui.words(tally, {score.x + 25, y, 48, 36}, {15, 850}, ui.look.ink(), Side::Middle);
    const bool find = game == RoomGame::Find && !state.finished();
    const double by = y + (window ? 56. : 46.);
    if (room->games().challenge())
        return challengeControls(ui, *room, {x, by, w, 40}, window);
    const double action = state.finished() ? 125. : game == RoomGame::Toss ? 115. : 102.;
    const auto words = game == RoomGame::Toss && !canine(prefs.movement()) && !state.finished()
                           ? L"Flick the yarn through each target"
                           : state.prompt();
    if (state.finished()) {
        ui.words(words, {x, by - 2, w - action - 10, 23}, {16, 800}, ui.look.ink());
        ui.words(Round::resultLabel(game, state.result()), {x, by + 22, w - action - 10, 20},
                 {13, 650}, ui.look.soft());
    } else if (find && !window)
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
            ui.describe(id("guess", i), tile, wstring(names[i]) + L". " + words);
            const bool fired = ui.press(id("guess", i), tile, Press::pale(tile.h), names[i]);
            if (ui.enabled && (fired || numberKey(ui, i))) {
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
        const Box button{right - action, by, action, 42};
        const auto outcome = state.finished() ? L" " + Round::resultLabel(game, state.result()) : L"";
        ui.describe(id("game assist"), button, wstring(next) + L". " + words + outcome);
        if (ui.press(id("game assist"), button, style, next) ||
            (ui.enabled && state.finished() && ui.take(VK_RETURN))) {
            if (state.finished())
                room->start(game);
            else
                room->assist();
            ui.again();
        }
    }
}
} // namespace win
