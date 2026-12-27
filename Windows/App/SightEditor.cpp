// Preview and placement use the game's top-left coordinate convention in both the tray and window.
#include "Pages.hpp"
#include "WanderArt.hpp"

namespace win {
namespace {
wstring pct(double value) { return number(std::round(value * 10000) / 100) + L"%"; }
void landscape(Ui &ui, const Box &b) {
    const Tone sky{.094, .106, .22}, horizon{.245, .273, .465};
    ui.fill(b, with(sky), 19);
    // Rounded ends and a quiet blue field, with a grid and two ridges under a crescent.
    for (int i = 0; i < 64; i++) {
        const double y = b.h * i / 64;
        const double rise = std::clamp(19 - std::min(y, b.h - y - b.h / 64), 0., 19.);
        const double inset = 19 - std::sqrt(19 * 19 - rise * rise);
        ui.fill({b.x + inset, b.y + y, b.w - 2 * inset, b.h / 64 + .45}, with(mix(sky, horizon, y / b.h)));
    }
    for (int i = 1; i < 16; i++)
        for (int j = 1; j < 8; j++)
            ui.disc({b.x + b.w * i / 16, b.y + b.h * j / 8}, .8, with(white, .24));
    for (int d = 0; d < 2; d++) {
        vector<Spot> ridge;
        for (int n = 0; n <= 64; n++) {
            const double u = n / 64., v = .73 + .118 * d - .068 * std::sin(u * 8 + d * 3.4) - .043 * std::sin(u * 17 + d * 4);
            ridge.push_back({b.x + b.w * u, b.y + b.h * v});
        }
        for (int i = 0; i <= 18; i++) {
            const double a = i * pi / 36;
            ridge.push_back({b.right() - 19 + 19 * std::cos(a), b.bottom() - 19 + 19 * std::sin(a)});
        }
        for (int i = 0; i <= 18; i++) {
            const double a = i * pi / 36;
            ridge.push_back({b.x + 19 - 19 * std::sin(a), b.bottom() - 19 + 19 * std::cos(a)});
        }
        ui.shape(ridge, with({.055, .068, .159}, .38 + .34 * d));
    }
    const Spot moon{b.x + .86 * b.w, b.y + .23 * b.h};
    ui.disc(moon, 10, with({1, .85, .54}));
    ui.disc(moon + Spot{4, -4}, 9, with(mix(sky, horizon, .21)));
}
} // namespace

void Pages::tools(const Box &b) {
    const bool panel = where == Where::Panel;
    const double w = panel ? 115 : (b.w - 8) * .5;
    Press s = Press::pill(6, 14);
    s.height = b.h;
    s.on = prefs.sight.enabled;
    const Box sight{b.x, b.y, w, b.h};
    if (ui.press(id("open sight"), sight, s, [&](const Box &q, Colour ink) {
            const Type type{14, 700};
            const double x = q.middle().x - ui.wide(L"Crosshair", type) / 2 - 10;
            const Spot m{x + 6, q.middle().y};
            ui.ring(m, 6.3, ink, 1.5);
            ui.disc(m, 1.4, ink);
            for (double i : {-1., 1.}) {
                ui.line({{m.x + i * 4, m.y}, {m.x + i * 8, m.y}}, ink, 1.3);
                ui.line({{m.x, m.y + i * 4}, {m.x, m.y + i * 8}}, ink, 1.3);
            }
            ui.words(L"Crosshair", {x + 18, q.y, q.w, q.h}, type, ink);
        })) {
        aiming = true;
        sightPage = 0;
        fromGames = false;
        ui.forget();
        ui.again();
    }
    ui.help(id("open sight"), sight, L"Place a stationary crosshair in games");
    s.on = false;
    const Box edge{sight.right() + 7, b.y, b.w - w - 7, b.h};
    if (ui.press(id("open edge"), edge, s, [&](const Box &q, Colour ink) {
            const Type type{14, 700};
            const double x = q.middle().x - ui.wide(L"Edges", type) / 2 - 10;
            const double y = q.middle().y;
            ui.edge({x - 1, y - 6, 15, 12}, ink, 1.5, 3);
            ui.line({{x + 4, y - 5}, {x + 4, y + 5}}, ink, 1.5);
            ui.words(L"Edges", {x + 19, q.y, q.w, q.h}, type, ink);
        })) {
        edging = true;
        zooming = false;
        ui.forget();
        ui.again();
    }
    ui.help(id("open edge"), edge, L"Choose edge play, zoomies and greetings");
}

void Pages::sightMap(const Box &b) {
    GameSight &s = prefs.sight;
    const Id key = id("position map");
    const bool held = ui.isDown(key);
    ui.hit(key, b);
    const bool moving = held || ui.isDown(key);
    if (moving)
        s.place((ui.in.at.x - b.x) / b.w, (ui.in.at.y - b.y) / b.h);
    if (ui.selected(key)) {
        const double dx = ui.take(VK_LEFT) ? -.0005 : ui.take(VK_RIGHT) ? .0005 : 0;
        const double dy = ui.take(VK_UP) ? -.0005 : ui.take(VK_DOWN) ? .0005 : 0;
        s.place(s.x + dx, s.y + dy);
    }
    landscape(ui, b);
    const Spot aim{b.x + b.w * s.x, b.y + b.h * s.y};
    ui.clip(b);
    if (moving || sightPage == 1 || ui.focus(key)) {
        for (double x = b.x; x < b.right(); x += 7)
            ui.line({{x, aim.y}, {x + 3, aim.y}}, with(white, .45), .8);
        for (double y = b.y; y < b.bottom(); y += 7)
            ui.line({{aim.x, y}, {aim.x, y + 3}}, with(white, .45), .8);
    }
    ui.lift();
    const auto pic = sightPreview.picture(studio, *current, s, std::max(2., k));
    ui.lower();
    if (pic)
        ui.picture(pic->page.get(), Box::around(aim, 2 * s.radius(), 2 * s.radius()), s.opacity / 100);
    if (!moving) {
        const Box label{b.x + 10, s.y > .67 && s.x < .5 ? b.y + 10 : b.bottom() - 36, 130, 26};
        ui.fill(label, {0, 0, 0, .31f}, 13);
        ui.words(L"Drag to position", label, {12, 700}, with(white), Side::Middle);
    }
    ui.unclip();
    if (ui.focus(key))
        ui.focusRing(b, 19, 1);
    ui.help(key, b, L"Click or drag to place the mark. Use arrow keys to fine-tune.");
}

void Pages::sightGames(const Box &b) {
    auto &games = prefs.sight.games;
    ui.paragraph(
        L"Add a game if automatic detection missed it. To follow its pointer, choose it in Follow apps.",
        {b.x, b.y, b.w, 52}, {13, 500}, ui.look.ink());
    const Box view{b.x, b.y + 54, b.w, b.h - 54 - 42};
    double y = view.y - ui.scroll(id("sight list"), view, games.size() * 36.);
    int i = 0;
    wstring remove;
    ui.clip(view);
    for (const auto &[exe, title] : games) {
        const Box row{b.x, y, b.w, 32};
        y += 36;
        i++;
        if (row.bottom() < view.y || row.y > view.bottom())
            continue;
        ui.fill(row, ui.look.pale(), 14);
        ui.words(title, {row.x + 12, row.y, row.w - 54, 32}, ui.fitted(title, {14, 700}, row.w - 54, .78), ui.look.ink());
        if (ui.press(id("forget game", i), {row.right() - 31, row.y + 3, 26, 26}, Press::bare(26, 12), L"", Icon::Minus, L"Remove"))
            remove = exe;
    }
    ui.unclip();
    if (games.empty()) {
        const Box empty{view.x, view.y, view.w, std::min(56., view.h)};
        ui.fill(empty, ui.look.pale(), 14);
        ui.words(L"No extra games added", empty, {14, 700}, ui.look.soft(), Side::Middle);
    }
    if (!remove.empty())
        games.erase(remove);
    if (ui.press(id("add game"), {b.x, b.bottom() - 34, 133, 34}, Press::pill(), L"Add game…", Icon::Plus))
        choosing = true;
}

// The preview is a private, miniature work area. It uses the same planner,
// poses and compositing as the real display, with two invented windows.
void Pages::spareScene(const Box &b) {
    landscape(ui, b);
    const auto &options = prefs.sight.roam;
    const bool running = options.enabled && prefs.enabled && !ui.reduced;
    const double w = b.w * k, h = b.h * k;
    const SCDisplay area{0, 0, w, h};
    const double size = std::min({h * .245, w * .15, 66. * k});
    const SCPoint initial{w * .477, h * .89};
    vector<Surface> scene;
    if (options.windows && options.enabled) {
        const auto window = [&](uintptr_t key, double x, double y, double width, double height, Tone colour) {
            const Box r{b.x + x * b.w, b.y + y * b.h, width * b.w, height * b.h};
            scene.push_back({key, {x * w, y * h, width * w, height * h}, true});
            const double bar = std::clamp(r.h * .235, 8., 16.);
            ui.fill(r.moved(0, 3), with(Look::soot, .28), 6);
            ui.fill(r, with(colour, .94), 6);
            ui.fill({r.x + 2, r.y + bar, r.w - 4, r.h - bar - 2}, with({.155, .186, .325}), 4);
            for (int i = 0; i < 3; ++i)
                ui.disc({r.x + 7 + 5. * i, r.y + bar * .5}, 1.38, with(Look::soot, .57));
            const double text = r.w - 18;
            for (int row = 0; row < 3; ++row) {
                const double line = r.y + bar + 7 + row * 6.;
                if (line + 3 < r.bottom() - 4)
                    ui.fill({r.x + 8, line, text * (.52 + .14 * std::sin(key * 2. + row)), 2.5}, with(colour, .43), 1);
            }
        };
        window(1, .055, .605, .32, .238, {.642, .826, .974});
        window(2, .585, .45, .353, .326, {.774, .693, .962});
    }
    if (!sparePreview || sparePreview->pet != current) {
        sparePreview = std::make_unique<SparePreview>();
        sparePreview->pet = current;
        sc_use_model(sparePreview->engine, current->motion());
    }
    auto &e = *sparePreview;
    if (!running) {
        e.plan.stop();
        e.request.reset();
        spareDemo = -1;
        demoToy = SCRoamNone;
    } else if (!e.plan.fits(area, size)) {
        // Reuse this preview's deck across manual requests. A jump or a
        // wallpaper crossing need not finish before a requested performance.
        e.clock = 0;
        e.plan.setPet(prefs.cat);
        e.plan.start(area, size, initial, .76, current->motion(), options, prefs.tricks);
        e.plan.observe(scene, 0);
        if (const auto act = std::exchange(e.request, std::nullopt))
            e.plan.tryMeme(*act);
        else if (spareDemo >= 0)
            e.plan.tryMove(Wander::Move(spareDemo), demoToy);
    }
    const auto dt = running ? std::clamp(ui.elapsed, .0, .09) : 0.;
    e.clock += dt;
    if (e.plan.asks(e.clock))
        e.plan.observe(scene, e.clock);
    Wander::Frame frame;
    if (running) {
        frame = e.plan.advance(dt, prefs.motion().speed, {w * 1.25, h * .88}, options, prefs.tricks);
        ui.again(1. / 60);
    } else {
        frame.anchor = {w * .32, h * .85};
        frame.clip = SCSit;
        frame.yaw = .63;
        frame.phase = .26;
        frame.size = size;
    }
    SCPortrait pose{};
    poseWander(e.engine, frame, prefs.options(), e.clock, pose);
    const Spot root{b.x + frame.anchor.x / k, b.y + frame.anchor.y / k};
    drawWander(ui, *current, pose, frame, root, b);
}

void Pages::gameScene(const Box &b, GameMode mode) {
    if (mode == GameMode::Away)
        return spareScene(b);
    sparePreview.reset();
    landscape(ui, b);
    ui.clip(b);
    if (mode == GameMode::Crosshair) {
        const auto &s = prefs.sight;
        const Spot at{b.x + b.w * s.x, b.y + b.h * s.y};
        ui.lift();
        const auto art = sightPreview.picture(studio, *current, s, std::max(2., k));
        ui.lower();
        if (art)
            ui.picture(art->page.get(), Box::around(at, 2 * s.radius(), 2 * s.radius()), s.opacity / 100);
    } else {
        const bool hover = ui.over(b);
        Spot at{b.x + b.w * (mode == GameMode::Beside ? .41 : .5), b.y + .58 * b.h};
        if (hover)
            at = {std::clamp(ui.in.at.x, b.x + 16, b.right() - 22), std::clamp(ui.in.at.y, b.y + 16, b.bottom() - 20)};
        {
            if (!followerPreview || previewPet != current->serial) {
                ui.lift();
                auto target = studio.canvas({264, 216});
                if (target) {
                    SCPortrait pose{};
                    sc_model_portrait(current->motion(), SCWalk, .21, -.8, 142, &pose);
                    studio.clear(*target);
                    if (studio.draw(*current, pose, *target, 92, 178)) {
                        followerPreview = std::move(target);
                        previewPet = current->serial;
                    }
                }
                ui.lower();
            }
            if (followerPreview) {
                const double side = std::min(b.h - 12, prefs.size * 1.04);
                const double x = std::min(b.right() - .50 * side, at.x + side * (mode == GameMode::Dot ? .50 : .69));
                const double y = std::clamp(at.y - .235 * side, b.y + side * .5, b.bottom() - side * .5);
                ui.picture(followerPreview->page.get(), Box::around({x, y}, side * 1.22, side), 1);
            }
        }
        if (mode == GameMode::Dot)
            dotSample(at, 1.5);
        else {
            const auto arrow = [&](double s, Colour ink) {
                ui.shape({at, at + Spot{1*s, 23*s}, at + Spot{7*s, 18*s}, at + Spot{11*s, 27*s},
                          at + Spot{16*s, 25*s}, at + Spot{12*s, 16*s}, at + Spot{20*s, 16*s}}, ink);
            };
            arrow(.81, with(white));
            at = at + Spot{1.3, 2.9};
            arrow(.58, with(Look::soot));
        }
    }
    ui.unclip();
}

void Pages::editSight() {
    const bool panel = where == Where::Panel;
    auto &s = prefs.sight;
    const GameSight before = s;
    ui.enabled = mixing.row < 0;
    const double width = std::min(850., all.w - (panel ? 36 : 56)), left = (all.w - width) / 2, right = left + width;
    const double top = head + (panel ? 6 : 12) + (panel ? 0 : std::max(0., (all.h - 515) / 2));
    const double y = top + (panel ? 44 : 52);
    ui.words(L"Game crosshair", {left, top, width - 176, 36}, {panel ? 19. : 24., 800}, ui.look.ink());
    ui.toggle(id("enable sight"), {right - 179, top + 18}, L"In games", {13, 700}, s.enabled);
    bool done = ui.press(id("sight done"), {right - 72, top, 72, 36}, Press::strong(36), fromGames ? L"Back" : L"Done");
    const Box map{left, y, panel ? width : width - 368, panel ? 122. : 207.};
    sightMap(map);
    ui.words(L"X " + pct(s.x) + L"     Y " + pct(s.y), {left, map.bottom() + 7, map.w - 90, 30}, {14, 700}, ui.look.ink());
    if (ui.press(id("center sight"), {map.right() - 82, map.bottom() + 7, 82, 30}, Press::pill(9, 14), L"Center"))
        s.place(.5, .5);
    const double x = panel ? left : right - 346, w = right - x, top_ = panel ? map.bottom() + 45 : y, gap = panel ? 7 : 11;
    sightPage = ui.segments(id("sight pages"), {x, top_, w, 32}, {L"Design", L"Position", L"Games"}, sightPage);
    double row = top_ + 32 + gap;
    const double high = panel ? 34 : 40;
    const auto bar = [&](const char *key, const wchar_t *name, wstring text, double &v, double from, double to, double step) {
        ui.bar(id(key), {x, row, w, high}, name, text, v, from, to, step);
        row += high + gap;
    };
    if (sightPage == 0) {
        s.shape = GameSight::Kind(ui.segments(id("shape"), {x, row, w, 32}, {L"Pet", L"Paw", L"Cross", L"Ring", L"Dot"}, s.shape));
        row += 32 + gap;
        dyes(16, {x, row, w, high}, L"Color", Mark, s.color, GameSight::mint);
        row += high + gap;
        bar("sight size", L"Size", sightSize.label(s.size), s.size, 14, 54, 1);
        bar("sight opacity", L"Opacity", number(s.opacity) + L"%", s.opacity, 25, 100, 5);
    } else if (sightPage == 1) {
        double u = s.x * 100, v = s.y * 100;
        bar("aim x", L"Horizontal", pct(s.x), u, 0, 100, .1);
        bar("aim y", L"Vertical", pct(s.y), v, 0, 100, .1);
        if (u != s.x * 100 || v != s.y * 100)
            s.place(u / 100, v / 100);
        if (s.shape == GameSight::Pet) {
            ui.words(L"Pet side", {x, row, 90, 32}, {15, 700}, ui.look.ink());
            s.right = ui.segments(id("sight side"), {x + 96, row, w - 96, 32}, {L"Left", L"Right"}, s.right) == 1;
            row += 32 + gap;
        }
        ui.paragraph(L"Position follows the game window, even on another display.", {x, row, w, 40}, {13, 500}, ui.look.ink());
    } else {
        sightGames({x, row, w, panel ? 160. : 202.});
    }
    if (!panel && sightPage != 2 && ui.press(id("sight reset"), {x, top_ + 256, 164, 34}, Press::pill(), L"Reset crosshair")) {
        s.resetDesign();
    }
    const wstring hint = s.enabled ? L"Only in games. Your pet stays still and the game keeps its mouse controls."
                                   : L"Preview only. Turn on In games for a fixed crosshair.";
    ui.paragraph(hint, {left, panel ? all.h - foot - 49 : map.bottom() + 50, map.w, 42}, {panel ? 13. : 14., 500}, ui.look.ink());
    if (mixing.row >= 0) {
        if (blend()) {
            const auto value = [](double c) { return uint32_t(std::lround(c * 255)); };
            s.color = value(mixing.tone.r) << 16 | value(mixing.tone.g) << 8 | value(mixing.tone.b);
        }
    } else if (ui.take(VK_ESCAPE) || ui.take(VK_RETURN))
        done = true;
    if (s != before)
        changed();
    if (done) {
        aiming = fromGames;
        sightPage = fromGames ? -1 : 0;
        fromGames = false;
        ui.forget();
        ui.again();
    }
}
} // namespace win
