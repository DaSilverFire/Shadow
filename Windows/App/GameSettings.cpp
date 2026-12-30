#include "Pages.hpp"

namespace win {
void Pages::gamesPage(int tab) {
    aiming = true;
    fromGames = false;
    sightPage = -1;
    gamesTab = std::clamp(tab, 0, 3);
    spareDemo = -1;
    demoToy = SCRoamNone;
    sparePreview.reset();
    followerPreview.reset();
    ui.forget();
    ui.again();
}
void Pages::gameModes() {
    auto &s = prefs.sight;
    const auto before = s;
    const bool panel = where == Where::Panel;
    const double width = std::min(834., all.w - (panel ? 32 : 56));
    const double x = (all.w - width) / 2,
                 top = panel ? head + 5 : head + std::max(8., (all.h - 490) * .5);
    ui.words(L"Games & Apps", {x, top, width - 92, 36}, {panel ? 21. : 25., 850}, ui.look.ink());
    const bool done =
        ui.press(id("games done"), {x + width - 80, top, 80, 36}, Press::strong(36), L"Done");
    const Box tabs{x, top + (panel ? 45 : 49), width, 38};
    const int next = ui.segments(id("games sections"), tabs,
                                 {L"Behavior", L"Free Roam", L"Follow apps", L"Game list"}, gamesTab);
    if (next != gamesTab) {
        gamesTab = next;
        sparePreview.reset();
        spareDemo = -1;
        demoToy = SCRoamNone;
        ui.again();
    }
    const double y = tabs.bottom() + (panel ? 9 : 14);
    const double height = std::min(panel ? 390. : 324., all.h - y - (panel ? foot + 9 : 13));
    const Box content{x, y, width, height};
    if (gamesTab == 1)
        exploreSettings(content);
    else if (gamesTab == 2)
        followApps(content);
    else if (gamesTab == 3) {
        const auto w = std::min(492., width);
        const double left = x + (width - w) * .5;
        ui.icon(Icon::Check, {left + 9, y + 14}, 15, ui.look.ink());
        ui.words(L"Automatic detection is on", {left + 25, y, w - 30, 28}, {16, 800}, ui.look.ink());
        sightGames({left, y + 37, w, height - 37});
    } else {
        const double wide = panel ? width : 326;
        const double right = x + width - wide, high = panel ? 53 : 62;
        const Box preview{x, y, panel ? width : width - wide - 20, panel ? 111. : 186.};
        const double first = panel ? preview.bottom() + 10 : y;
        const vector<Box> choices{{right, first, wide, high}, {right, first + high + 7, wide, high}};
        const vector<wstring> details{L"Play on a spare display or wait offscreen.",
                                      L"Stay still at your chosen spot in games."};
        const int choice = ui.choice(
            id("default behavior"), choices, int(s.enabled),
            [&](int i, const Box &b, bool on, double lit, bool focus) {
                const auto ink = on ? ui.look.onStrong() : ui.look.ink();
                ui.fill(b, on ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit), 16);
                const double left = b.x + 15, wide = b.w - 52;
                ui.words(i ? L"Crosshair" : L"Free Roam", {left, b.middle().y - 21, wide, 23}, {16, 850},
                         ink);
                ui.words(details[i], {left, b.middle().y + 1, wide, 18},
                         ui.fitted(details[i], {13, 600}, wide, .8), ink);
                if (on)
                    ui.icon(Icon::Check, {b.right() - 22, b.middle().y}, 17, ink);
                if (focus)
                    ui.focusRing(b, 16, 1);
            },
            details, 1);
        if (choice >= 0)
            s.enabled = choice == 1;
        gameScene(preview, s.mode());
        const double by = choices[1].bottom() + 10;
        if (ui.press(id("edit behavior"), {right, by, wide, 36}, Press::pill(10, 14),
                     s.enabled ? L"Edit crosshair" : L"Free Roam settings", Icon::Sliders)) {
            if (s.enabled) {
                fromGames = true;
                sightPage = 0;
                sparePreview.reset();
                ui.forget();
                ui.again();
            } else
                gamesPage(1);
        }
        const wstring words = s.enabled ? L"The game keeps its cursor. The crosshair stays fixed and "
                                          L"silent. Use Follow apps to make an exception."
                                        : L"Your pet uses the nearest free screen during games. Choose "
                                          L"Follow apps to keep your pet with you in a specific app.";
        const double firstLine = panel ? by + 44 : preview.bottom() + 12;
        ui.paragraph(words, {x, firstLine, preview.w, 79}, {panel ? 13. : 14., 600}, ui.look.ink(.9));
        const Box info =
            panel ? Box{x, content.bottom() - 36, width, 34} : Box{right, by + 47, wide, 58};
        ui.fill(info, ui.look.pale(), 14);
        ui.icon(Icon::Check, {info.x + 16, info.middle().y}, 13, ui.look.ink());
        const wstring video = panel ? L"Full-screen videos stay clear on every display."
                                    : L"Full-screen videos stay clear, even on a spare display.";
        const Type t{panel ? 12. : 13., 700};
        const double rows = ui.high(video, t, wide - 36);
        ui.paragraph(video, {info.x + 30, info.middle().y - rows / 2, wide - 36, rows}, t,
                     ui.look.ink());
    }
    if (before != s)
        changed();
    if (done || ui.take(VK_ESCAPE)) {
        aiming = fromGames = false;
        sightPage = gamesTab = 0;
        spareDemo = -1;
        demoToy = SCRoamNone;
        sparePreview.reset();
        followerPreview.reset();
        ui.forget();
        ui.again();
    }
}

void Pages::exploreSettings(const Box &b) {
    const bool panel = where == Where::Panel;
    auto &s = prefs.sight.roam;
    const auto before = s;
    const double side = panel ? b.w : 306;
    const Box scene{b.x, b.y, panel ? b.w : b.w - side - 18, panel ? 122. : 196.};
    spareScene(scene);
    const double top = scene.bottom() + 8;
    const double width = (scene.w - 24) / 5;
    const bool on = s.enabled && !ui.reduced && prefs.enabled;
    auto preview = [&](int n, const wchar_t *text, Wander::Move move, bool allowed) {
        ui.enabled = on && allowed;
        const Box tile{scene.x + n * (width + 6), top, width, 32};
        const Id key = id("roam demo", n);
        const bool toys = move == Wander::Chase;
        ui.describe(key, tile, move == Wander::Dive ? L"Hide behind the wallpaper" : text);
        const bool click = ui.press(key, tile, Press::pill(7, panel ? 13.5 : 14.), text);
        if (move == Wander::Dive)
            ui.help(key, tile, L"Lift a corner, walk under the paper and peek out. Press again to replay.");
        const bool context = toys && ui.enabled && ((ui.over(tile) && (ui.in.released & SCSecondary)) ||
                                                    (ui.focus(key) && (ui.take(VK_APPS) || (ui.in.shift && ui.take(VK_F10)))));
        if (toys)
            ui.help(key, tile, L"Try a random toy. Right-click or press Shift+F10 to choose one.");
        if ((!click && !context) || !ui.enabled || !sparePreview)
            return;
        Item item = SCRoamNone;
        if (context) {
            vector<wstring> rows;
            for (auto toy : shelfItems)
                rows.emplace_back(PlayRounds::name(toy, prefs.movement()));
            const int index = house.audition(rows);
            if (index < 0 || size_t(index) >= shelfItems.size())
                return;
            item = shelfItems[size_t(index)];
        } else if (toys)
            item = demoBags[prefs.cat].draw(demoRandom);
        // Only the random button spends a turn. Preserve both automatic decks.
        sparePreview->request.reset();
        sparePreview->plan.stop();
        demoToy = item;
        spareDemo = item == SCRoamBall ? Wander::Toss : move;
        ui.again();
    };
    preview(0, L"Jump", Wander::Jump, s.windows);
    preview(1, L"Toy", Wander::Chase, s.play && prefs.tricks);
    preview(2, canine(prefs.movement()) ? L"Ball" : L"Yarn", Wander::Toss, s.play && prefs.tricks);
    preview(3, L"Hide", Wander::Dive, s.wallpaper && prefs.tricks);
    // The main part cycles. The chevron, context click and keyboard
    // menu all show the same movement-specific catalogue.
    const Box button{scene.x + 4 * (width + 6), top, width, 32};
    const Id meme = id("roam meme");
    ui.enabled = on && s.allowsMemes(prefs.tricks);
    const bool click = ui.press(meme, button, Press::pill(6, 14), [&](const Box &at, Colour ink) {
        ui.words(L"Act", {at.x + 4, at.y, at.w - 20, at.h}, {panel ? 12.5 : 14., 700}, ink, Side::Middle);
        ui.icon(Icon::Down, {at.right() - 11, at.middle().y}, 10, ink);
    });
    ui.help(meme, button, L"Try the next act. Right-click or use the arrow to choose one.");
    const bool context = ui.enabled && ((ui.over(button) && (ui.in.released & SCSecondary)) ||
                                        (ui.focus(meme) && (ui.take(VK_APPS) || (ui.in.shift && ui.take(VK_F10)))));
    if ((click || context) && ui.enabled && sparePreview && current) {
        int kind = 0;
        if (context || (ui.in.released & SCPrimary && ui.in.at.x >= button.right() - 19)) {
            vector<wstring> rows;
            vector<int> kinds;
            const int family = int(sc_model_species(current->motion()));
            for (int k = 1; k <= sc_roam_meme_count(); ++k) {
                if (sc_roam_meme_species(k) != family)
                    continue;
                wchar_t duration[32];
                std::swprintf(duration, std::size(duration), L"   %.1f s", sc_roam_meme_seconds(k));
                rows.push_back(wide(sc_roam_meme_name(k)) + duration);
                kinds.push_back(k);
            }
            const int index = rows.empty() ? -1 : house.audition(rows);
            kind = index >= 0 && size_t(index) < kinds.size() ? kinds[size_t(index)] : -1;
        }
        if (kind >= 0) {
            spareDemo = -1;
            demoToy = SCRoamNone;
            sparePreview->plan.stop();
            sparePreview->request = kind;
            ui.again();
        }
    }
    ui.enabled = true;
    const double x = b.right() - side, y = panel ? top + 40 : b.y, high = panel ? 28. : 37.;
    ui.fill({x, y, side, 6 * high + 8}, ui.look.pale(), 16);
    auto choice = [&](int i, const wchar_t *text, bool &value, const wchar_t *help, bool active = true) {
        const Box q{x + 4, y + 4 + i * high, side - 8, high};
        ui.enabled = active;
        auto style = Press::bare(high, 14, false);
        style.corner = 12;
        ui.describe(id("roam switch", i), q, text, Ui::Role::Check, value);
        if (ui.press(id("roam switch", i), q, style, [&](const Box &tile, Colour ink) {
                ui.words(text, {tile.x + 10, tile.y, tile.w - 44, tile.h}, {14, 700}, ink);
                const Spot p{tile.right() - 18, tile.middle().y};
                if (value) {
                    ui.disc(p, 9.5, ui.look.strong());
                    ui.icon(Icon::Check, p, 11, ui.look.onStrong());
                } else
                    ui.ring(p, 9, ui.look.ink(.49), 1.6);
            }))
            value = !value;
        ui.enabled = true;
        ui.help(id("roam switch", i), q, help);
    };
    choice(0, L"Full-screen apps", s.fullscreen,
           L"Make way for full-screen apps. In browsers, your pet stays unless Windows reports full-screen video playback.");
    choice(1, L"Roam the whole screen", s.enabled, L"Turn this off to watch quietly from the side.");
    choice(2, L"Jump onto windows", s.windows,
           L"Land on visible window edges without moving any windows.", s.enabled);
    choice(3, L"Bring Play toys", s.play,
           L"Choose from all eight toys, including the wind-up mouse and bubbles.",
           s.enabled && prefs.tricks);
    choice(4, L"Hide in the wallpaper", s.wallpaper,
           L"Lift one edge, slip behind the wallpaper and return.", s.enabled && prefs.tricks);
    choice(5, L"Play Free Roam acts", s.memes,
           L"Perform short tricks on a spare display using your pet's movement family.",
           s.enabled && prefs.tricks);
    if (before != s) {
        sparePreview.reset();
        spareDemo = -1;
        demoToy = SCRoamNone;
    }
    const auto text =
        ui.reduced       ? L"Reduced motion keeps your pet watching quietly."
        : !prefs.enabled ? L"Resume your pet to preview roaming."
        : !s.enabled     ? L"Your pet watches from the side of a free display."
        : !prefs.tricks  ? L"Turn on Little tricks for toys, acts and wallpaper hiding."
        : prefs.sight.enabled ? L"Select Free Roam in Behavior to use these settings in games."
        : s.fullscreen
            ? L"Games, full-screen apps and custom cursors start Free Roam. With one display, your pet "
              L"waits offscreen."
            : L"Games and custom cursors start Free Roam. Playing full-screen videos stay clear.";
    const double line = panel ? y + high * 6 + 14 : top + 44;
    ui.paragraph(text, {b.x, line, b.w, b.bottom() - line + 4}, {panel ? 12. : 14., 600},
                 ui.look.soft());
}

void Pages::followApps(const Box &b) {
    const bool panel = where == Where::Panel;
    const double w = panel ? b.w : std::min(367., b.w * .47), left = b.right() - w;
    const Box preview{b.x, b.y, panel ? b.w : b.w - w - 19, panel ? 90. : 183.};
    auto &list = prefs.followed;
    if (!list.contains(focusApp))
        focusApp = list.empty() ? L"" : list.begin()->first;
    auto currentRule = list.find(focusApp);
    const GameMode mode = currentRule == list.end() ? GameMode::Beside : currentRule->second.cursor;
    gameScene(preview, mode);
    const auto line = preview.bottom() + 9;
    wstring info;
    if (currentRule == list.end())
        info = L"Choose an installed or open app. Other apps keep their usual behavior.";
    else {
        const auto exe = focusApp.substr(focusApp.find_last_of(L'\\') + 1);
        if (prefs.excluded.count(exe))
            info = L"This app is excluded. Remove it from Make way in apps to start following.";
        else if (mode == GameMode::Dot)
            info = L"Your pet follows your dot. Apps that draw their own cursor may show both.";
        else
            info = L"Your pet follows this app’s pointer. The app keeps its cursor.";
    }
    const Type type{panel ? 12.5 : 14., 600};
    ui.paragraph(info, {b.x, line, preview.w, 64}, type, ui.look.ink(.88));
    const double y = panel ? line + 44 : b.y;
    if (ui.press(id("choose installed"), {left, y, w - 136, 36}, Press::strong(36), L"Choose apps…",
                 Icon::Plus, L"Choose an installed app or an .exe file")) {
        choosing = pickingInstalled = true;
    }
    if (ui.press(id("choose open"), {left + w - 128, y, 128, 36}, Press::pill(10, 14), L"Open apps",
                 Icon::Grid, L"Choose an app that is running")) {
        choosing = true;
        pickingInstalled = false;
    }
    const Box view{left, y + 46, w, b.bottom() - y - 46};
    const double stride = panel ? 77 : 81;
    if (list.empty()) {
        ui.fill({left, view.y, w, 78}, ui.look.pale(), 16);
        ui.icon(Icon::Paw, {left + w / 2, view.y + 23}, 20, ui.look.ink(.65));
        ui.words(L"No apps selected", {left, view.y + 36, w, 28}, {14, 700}, ui.look.ink(.78),
                 Side::Middle);
    }
    vector<wstring> ids;
    for (const auto &[key, _] : list)
        ids.push_back(key);
    std::sort(ids.begin(), ids.end(),
              [&](const wstring &a, const wstring &b) { return list.at(a).name < list.at(b).name; });
    const double dy = ui.scroll(id("follow list"), view, ids.size() * stride);
    wstring remove;
    int i = 0;
    ui.clip(view);
    for (const auto &key : ids) {
        auto &entry = list.at(key);
        const Box row{left, view.y + stride * i - dy, w, stride - 6};
        ++i;
        if (row.bottom() < view.y || row.y > view.bottom())
            continue;
        ui.fill(row, ui.look.card(), 16);
        if (ui.over(row) && focusApp != key) {
            focusApp = key;
            ui.again();
        }
        const double middle = row.y + 18;
        ui.edge({left + 13, middle - 6, 15, 12}, ui.look.ink(.88), 1.4, 3);
        ui.line({{left + 15, middle - 2.4}, {left + 26, middle - 2.4}}, ui.look.ink(.77), 1);
        const Box name{row.x + 36, row.y, row.w - 80, 35};
        ui.words(entry.name, name, ui.fitted(entry.name, {15, 800}, name.w, .75), ui.look.ink());
        ui.help(id("app name", i), name, key.substr(key.find(L':') + 1));
        auto previous = ui.look;
        ui.look = ui.look.onCard();
        if (ui.press(id("remove app", i), {row.right() - 34, row.y + 5, 26, 26}, Press::disc(26), L"",
                     Icon::Cross, L"Stop following " + entry.name))
            remove = key;
        const bool dot = entry.cursor == GameMode::Dot;
        const int selected = ui.segments(id("app cursor", i), {left + 8, row.bottom() - 36, w - 16, 32},
                                         {L"App cursor", L"My dot"}, dot);
        if (selected >= 0 && (selected == 1) != dot) {
            entry.cursor = selected ? GameMode::Dot : GameMode::Beside;
            focusApp = key;
            changed();
        }
        ui.look = previous;
    }
    ui.unclip();
    if (!remove.empty()) {
        list.erase(remove);
        changed();
    }
}
} // namespace win
