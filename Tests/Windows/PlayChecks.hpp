#pragma once
#include "ChallengeChecks.hpp"
// Runs inside Creator.exe. All events go to in-memory pages or to the
// toy handlers directly. No Windows input, saved settings or playback.
void throwBetweenFrames(const Cat &pet, Floor floor) {
    Ball ball;
    ball.resize(floor.w, floor.h);
    ball.suit(pet);
    SCOutput frame{};
    frame.tile = sc_tile_for_size(108) * floor.k;
    frame.anchor = frame.crown = frame.paws = {-800, -800};
    for (auto &ring : frame.rings)
        ring.age = -1;
    Input down, move, up;
    down.pressed = down.held = move.held = up.released = SCPrimary;
    const Spot start{floor.w * .5, floor.h * .4};
    const auto distance = [](Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); };
    double t = 500;
    for (int way : {-1, 1})
        for (int mode = 0; mode < 6; ++mode) {
            const bool calm = mode == 1, paused = mode == 2, slow = mode == 3, coalesced = mode == 4;
            const bool launch = !calm && !paused && !slow;
            const double interval = slow ? .7 : mode == 5 ? 0. : .005;
            const Spot change{way * (slow ? 8. : 31.), way * (slow ? 1. : 5.)};
            const Spot end = start + change + change + change;
            t += 3;
            ball.give(&start, t, calm);
            expect(ball.handle(down, start, true, t, calm) == Ball::Taken, "grab ball for quick throw");
            Spot p = start;
            // No animate(), physics or draw tick between these messages.
            for (int i = 0; i < 3; ++i) {
                p = p + change;
                t += interval;
                if (!coalesced)
                    ball.handle(move, p, true, t, calm);
            }
            t += paused ? .23 : .001;
            expect(ball.handle(up, end, true, t, calm) == Ball::Ignored, "release a drag, not a tap");
            expect(distance(ball.middle(), end) < .001 && !ball.isBusy() && ball.held == SCHoldNothing,
                   "release consumes the last drag before the first render");
            SCLure lure{};
            expect(ball.animate(frame, {}, floor, t + .02, .02, calm, lure) == launch, "only flicks start a chase");
            const Spot delta = ball.middle() - end;
            if (launch) {
                expect(delta.x * way > 3 && delta.y * way > .5 && lure.kind == SCLurePrey, "throw follows hand");
                expect(std::hypot(delta.x, delta.y / Yarn::tilt) <= 22.001, "hand throw speed cap");
            } else
                expect(distance(ball.middle(), end) < .001, "slow, paused and reduced motion placement stays still");
        }
    ball.give(&start, t, false);
    ball.handle(down, start, true, t, false);
    expect(ball.handle(up, start + Spot{2, 1}, true, t + .04, false) == Ball::Tapped, "brief tap still bats ball");
    expect(ball.handle(up, start, true, t + .05, false) == Ball::Ignored, "tap consumes one release");

    // Same event sequence as the Mac check. The wall clock is frozen,
    // mouse-up may move farther than the last drag, and a second up is inert.
    for (const int samples : {1, 4, 12, 32})
        for (int mode = 0; mode < 3; ++mode) {
            const bool reduced = mode == 1, rest = mode == 2 && samples % 2 == 0;
            ball.resize(floor.w, floor.h, true);
            const Spot a = ball.middle(), b = a + Spot{-std::min(134., floor.w * .30), 33};
            double clock = 120;
            auto send = [&](Input event, Spot point) {
                event.mouseTime = clock;
                return ball.handle(event, point, true, 140, reduced);
            };
            expect(send(down, a) == Ball::Taken, "batched press");
            for (int i = 1; i <= samples; ++i) {
                clock += .061 / samples;
                const double portion = i / (samples + .5);
                send(move, {mix(a.x, b.x, portion), mix(a.y, b.y, portion)});
            }
            expect(ball.held == SCHoldBall, "batched move picks up ball");
            clock += .002;
            if (samples % 2 == 0)
                send(move, b);
            if (rest)
                clock += .24;
            ball.said.clear();
            send(up, b);
            const bool cast = !reduced && !rest;
            expect(ball.held == SCHoldNothing && distance(ball.middle(), b) < .01, "last position includes mouse-up");
            expect(cast ? (ball.said == L"Fetch!" || ball.said == L"Yarn tossed") : ball.said.empty(),
                   "one throw notification only for a flick");
            ball.said.clear();
            expect(send(up, b) == Ball::Ignored && ball.said.empty(), "duplicate release cannot start a second throw");
            SCLure lure{};
            expect(ball.animate(frame, {}, floor, 140.01, .01, reduced, lure) == cast, "expected chase after batched input");
        }
}

void queuedThrow(Studio &studio) {
    // Feed a real Ui queue. Down gets one input pass, all moves plus Up
    // share the next one. Neither pass advances the ball before release.
    auto canvas = studio.canvas({380, 402});
    expect(bool(canvas), "queued throw canvas");
    const Floor floor{1, 380, 402};
    for (const bool paused : {false, true}) {
        Ui ui(studio);
        Ball ball;
        ball.resize(floor.w, floor.h);
        const Spot start{225, 146}, end{130, 166};
        ball.give(&start, 10, false);
        auto queue = [&](Event::Kind kind, Spot p, double t) {
            Event event{kind, floor.page(p), SCPrimary};
            event.time = t;
            ui.feed(event);
        };
        queue(Event::Down, start, 10.);
        queue(Event::Move, {170, 154}, 10.005);
        queue(Event::Move, end, 10.012);
        queue(Event::Up, end, paused ? 10.4 : 10.014);
        for (int i = 0; i < 2; ++i) {
            ui.begin(*canvas, 1, 20 + .25 * i, {});
            auto response = ball.handle(ui.in, floor.page(ui.in.at), true, ui.now, false);
            expect(response == (i ? Ball::Ignored : Ball::Taken) && ui.end(), "consume queued throw");
        }
        expect(std::hypot(ball.middle().x - end.x, ball.middle().y - end.y) < .001, "coalesced release position");
        SCLure lure{};
        expect(ball.animate({}, {}, floor, 20.27, .02, false, lure) == !paused, "use input time, not delayed paint time");
        expect(paused ? std::abs(ball.middle().x - end.x) < .001 : ball.middle().x < end.x - 3, "honor pause before up");
    }

    Yarn yarn;
    yarn.resize({0, 0, 480, 310}, true);
    const Spot start = yarn.middle();
    const Spot end = start + Spot{-105, 16};
    yarn.pickUp(start, start, 1);
    yarn.drag(end, 1.012);
    yarn.step(.012);
    const Spot spring = yarn.middle();
    const double speed = yarn.speed();
    expect(spring.x > end.x && spring.x < start.x && speed > 60, "ordinary drag uses spring");
    yarn.release(false, 1.015);
    expect(yarn.middle().x == spring.x && std::abs(yarn.speed() - std::min(speed, 1100.)) < .001,
           "already rendered motion is not applied twice");
}

void rehearseRound(const Cat &pet, Floor floor, uint32_t seed) {
    const double dt = 1. / 30;
    double t = 100;
    Ball ball;
    Toys toys;
    PlayRounds play(ball, toys, seed);
    ball.resize(floor.w, floor.h);
    ball.suit(pet);
    toys.family = pet.movement();
    toys.resize(floor.w, floor.h);
    play.resize(floor.w, floor.h);
    play.selectPet(pet.name);
    Spot home{floor.w * .33, floor.h * .4};
    SCOutput frame{};
    frame.tile = sc_tile_for_size(108) * floor.k;
    frame.anchor = frame.crown = frame.paws = {-800, -800};
    for (auto &ring : frame.rings)
        ring.age = -1;
    SCLure want{};
    bool calm = false, solo = false;
    auto tick = [&](int count = 1) {
        while (count-- > 0) {
            t += dt;
            play.setup(home, t, calm, solo);
            if (play.showsBall())
                ball.animate(frame, {}, floor, t, dt, calm, want);
            const auto classic = toys.animate(frame, floor, dt, play.focus());
            play.update(floor, frame, dt);
            want = play.lure(floor, classic);
        }
    };
    const auto &score = play.progress();
    auto handle = [&](Event::Kind kind, Spot point) {
        Input evt;
        if (kind == Event::Down)
            evt.pressed = SCPrimary;
        if (kind != Event::Up)
            evt.held = SCPrimary;
        else
            evt.released = SCPrimary;
        return play.handle(evt, point, true);
    };
    auto gap = [](Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); };
    tick();
    for (auto item : shelfItems) {
        play.give(item, &home);
        if (item == SCRoamBall)
            expect(gap(home, ball.middle()) < .1, "ball dropped exactly under pointer");
        else
            expect(play.out(item), "each toy can be dropped in the room");
        if (item == SCRoamFeather || item == SCRoamMouse) {
            expect(handle(Event::Down, home) == Ball::Taken, "grab new toy");
            const auto goal = home + Spot{85, -34};
            handle(Event::Move, goal);
            tick(20);
            expect(gap(item == SCRoamMouse ? play.mouse() : play.plume(), goal) < 7, "follow drag");
            expect(handle(Event::Up, goal) == Ball::Taken && !play.busy(), "end a drag");
        }
        tick();
        play.reset();
        tick();
        expect(!play.needsFrame() && !play.out(item) && !toys.occupied() && !score.active() &&
                   play.showsBall(),
               "room reset");
    }
    const double scale = std::clamp(floor.w / 500., .66, 1.);
    play.give(SCRoamMouse, &home);
    tick(6);
    expect(play.mouseTurns() == 0 && gap(play.mouse(), home) < .01, "key rests before the first run");
    double expected = 0;
    std::array<bool, ToyArt::clockFrames> poses{};
    for (int i = 0; i < 99; ++i) {
        const auto was = play.mouse();
        tick();
        expected = std::fmod(expected + gap(was, play.mouse()) / (91 * scale), 1.);
        expect(std::abs(play.mouseTurns() - expected) < 1e-8, "wind-up key follows actual distance");
        poses[ToyArt::mouseFrame(play.mouseTurns())] = true;
    }
    expect(std::all_of(poses.begin(), poses.end(), [](bool on) { return on; }), "all twelve key poses visited");
    const auto held = play.mouseTurns();
    auto p = play.mouse();
    expect(handle(Event::Down, p) == Ball::Taken, "grab the running mouse");
    handle(Event::Move, home);
    tick(4);
    expect(play.mouseTurns() == held, "dragging is not scurrying");
    handle(Event::Up, home);
    calm = true;
    tick(20);
    expect(play.mouseTurns() == 0 && gap(play.mouse(), home) < .01, "reduce motion freezes frame zero");
    calm = false;
    play.reset();
    tick();
    play.give(SCRoamMouse, &home);
    play.give(SCRoamButterfly, &home);
    tick();
    expect(play.focus() == SCRoamButterfly, "newest toy has priority");
    tick(207);
    expect(play.focus() == SCRoamMouse && want.kind == SCLurePrey, "revisit another toy");
    play.start(RoomGame::Bubbles);
    expect(play.centers().size() == 5 && !play.showsBall(), "start Bubble Pop");
    for (int i = 1; i <= 12; ++i) {
        expect(!play.centers().empty(), "refill bubble rack");
        handle(Event::Down, play.centers().front());
        tick();
        expect(score.score == i, "one bubble per tap");
    }
    expect(score.finished() && play.centers().empty() && play.effect() == Noise::Chord,
           "complete Bubble Pop");
    play.start(RoomGame::Bubbles);
    tick(12);
    expect(score.score == 0, "replay resets score");
    frame.crown = floor.down(play.centers().front());
    tick();
    expect(score.score > 0, "pet can pop too");
    frame.crown = frame.anchor;
    play.assist();
    expect(score.score >= 2, "pop button");
    play.start(RoomGame::Find);
    const double first = play.petHeight(floor.h, 1. / 60);
    expect(first > floor.h - 6 && first < floor.h && first == play.petHeight(floor.h, 1. / 60),
           "predict one eased step without advancing the room twice");
    for (int j = 0; j < 3; ++j)
        expect(gap(play.boxCenter(j), {floor.w * (.22 + .28 * j), std::max(90., floor.h - 88) * .34}) < .001,
               "parcel hit targets use the full floor");
    int old = -1;
    for (int attempt = 0; attempt < 4; ++attempt) {
        tick(12);
        const int clue = play.clue();
        const auto edge = play.petHeight(floor.h, 0);
        expect(std::abs(floor.h - edge - play.boxCenter(0).y - 16 * scale) < .001 && edge > .5 * floor.h,
               "pet stays behind the row without shrinking the pointer area");
        expect(old != clue && clue >= 0 && clue < 3 && !score.picking, "one new Peekaboo clue");
        old = clue;
        const auto up = play.peek(clue);
        expect(up.lift == 1 && std::abs(up.at.y - play.boxCenter(clue).y - 36 * scale) < .001 &&
                   std::abs(up.turns - .26) < .001 && play.peek((clue + 1) % 3).lift == 0,
               "only the right mouse peeks over the flap at the room scale");
        play.assist(clue);
        expect(!score.found.has_value(), "guess blocked during clue");
        tick(18);
        expect(!score.picking && play.peek(clue).lift == 0, "hide before accepting guesses");
        tick(15);
        expect(score.picking && play.peek(clue).lift == 0, "mouse stays hidden during picking");
        handle(Event::Down, play.boxCenter(attempt ? clue : (clue + 1) % 3));
        expect(score.found == bool(attempt) && score.score == attempt, "miss then find it");
        play.assist(clue);
        expect(score.attempts == attempt + 1, "ignore repeated input");
        if (attempt < 3) {
            tick(4);
            const auto reveal = play.peek(clue);
            expect(reveal.lift > .6 && reveal.lift < .7 &&
                       std::abs(reveal.at.y - play.boxCenter(clue).y - (9 + 27 * reveal.lift) * scale) < .001,
                   "mouse returns from the same anchor after a guess");
            tick(34);
        }
    }
    expect(score.finished(), "Peekaboo complete");
    expect(play.petHeight(floor.h, 1. / 60) < floor.h, "win releases the floor gradually");
    tick(10);
    expect(play.petHeight(floor.h, 0) == floor.h, "win restores the full floor");
    calm = true;
    play.setup(home, t, calm, false);
    play.start(RoomGame::Find);
    const auto still = play.petHeight(floor.h, 1. / 120);
    tick(8);
    expect(still == play.petHeight(floor.h, 0) && still < floor.h, "reduced motion moves the boundary immediately");
    expect(play.peek(play.clue()).lift == 1 && play.peek(play.clue()).turns == 0,
           "reduced motion keeps the Peekaboo key still");
    tick(24);
    expect(play.peek(play.clue()).lift == 0, "reduced motion still hides the clue");
    play.reset();
    expect(play.petHeight(floor.h, 0) == floor.h, "reduced motion restores the full floor immediately");
    tick();
    for (bool reduced : {false, true}) {
        calm = reduced;
        play.start(RoomGame::Toss);
        tick(2);
        for (int i = 1; i <= 3; ++i) {
            play.assist();
            tick(51);
            if (score.score != i)
                std::fprintf(stderr, "Toss %.0fx%.0f, reduced %d, shot %d, got %d\n", floor.w, floor.h,
                             calm, i, score.score);
            expect(score.score == i, "aim and toss reaches opposite target");
        }
        expect(score.finished(), "three different targets");
    }
    play.start(RoomGame::Toss);
    tick();
    Input down;
    down.pressed = down.held = SCPrimary;
    ball.handle(down, ball.middle(), true, t, true);
    Input move;
    move.held = SCPrimary;
    ball.handle(move, play.goal(), true, t, true);
    tick(14);
    expect(score.score == 0 && ball.held == SCHoldBall, "holding over target cannot score");
    Input up;
    up.released = SCPrimary;
    ball.handle(up, play.goal(), true, t, true);
    tick();
    expect(score.score == 1, "release scores once");
    play.reset();
    solo = true;
    tick(210);
    expect(play.offered() == SCRoamNone, "no solo during reduced motion");
    calm = false;
    play.give(SCRoamFood, &home);
    tick(240);
    expect(toys.occupied() && play.offered() == SCRoamNone, "leave user toys in place");
    play.reset();
    tick(120);
    expect(play.offered() == SCRoamNone, "allow quiet time");
    tick(72);
    expect(play.offered() != SCRoamNone, "choose a solo toy");
    solo = false;
    tick();
    expect(play.offered() == SCRoamNone, "solo stops promptly");
    play.start(RoomGame::Find);
    play.resize(floor.w * .7, floor.h * .85);
    tick(10);
    expect(play.boxCenter(2).x < floor.w * .7, "box inside resized room");
    play.reset();
    expect(play.needsFrame() && !score.active() && play.clue() == -1, "tidy immediately but finish easing the boundary");
    tick(7);
    expect(!play.needsFrame() && play.petHeight(floor.h, 0) == floor.h, "tidy after resize");
}

// The solid underlay stands in for a pet crossing the entire row. None of
// the back or painted shadow can be lost behind it, even during the fade.
void parcelLayers(Studio &studio, const Floor &floor) {
    Ball ball;
    Toys toys;
    PlayRounds play(ball, toys, 42);
    play.resize(floor.w, floor.h);
    play.start(RoomGame::Find);
    play.setup({}, 0., false, false);
    const int width = int(floor.w * floor.k), height = int(floor.h * floor.k);
    auto page = studio.canvas({width, height});
    expect(bool(page), "parcel canvas");
    Ui ui(studio);
    double elapsed = 0;
    for (int step = 1; step <= 44; ++step) {
        elapsed += 1. / 30;
        play.update(floor, {}, 1. / 30);
        if (step != 3 && step != 12 && step != 34 && step != 44)
            continue;
        const auto draw = [&](bool actual) {
            studio.clear(*page);
            ui.begin(*page, floor.k, elapsed, {});
            if (actual)
                play.below(ui, floor);
            ui.fill({0, 0, floor.w, floor.h}, with(Tone{.23, .48, .91}));
            if (actual)
                play.above(ui, floor);
            else {
                const auto &art = ToyArt::get(ui);
                const double unit = std::clamp(floor.w / 500., .66, 1.);
                const double t = std::min(1., elapsed / .22), opacity = t * t * (3 - 2 * t);
                for (int j = 0; j < 3; ++j) {
                    const auto p = floor.page(play.boxCenter(j));
                    ui.place(art[ToyArt::BoxBack], p, .84 * unit, 1, 0, opacity);
                    if (const auto mouse = play.peek(j); mouse.lift > 0)
                        ui.place(art.mouse(mouse.turns), floor.page(mouse.at), .9 * unit, 1, 0, mouse.lift * opacity);
                    ui.place(art[ToyArt::BoxFront], p, .84 * unit, 1, 0, opacity);
                }
            }
            vector<uint8_t> bytes(size_t(width) * height * 4);
            expect(ui.end() && studio.read(*page, page->size, bytes.data(), 4 * width), "read parcel row");
            return bytes;
        };
        const auto actual = draw(true);
        expect(actual == draw(false), "back, clue and front stay together above the pet");
    }
}
void playChecks(Studio &studio, const wstring &folder = L"") {
    const int before = checks;
    checkPlayRecords();
    queuedThrow(studio);
    parcelLayers(studio, {2, 380, 402});
    parcelLayers(studio, {1, 862, 409});
    std::mt19937 rng(9123);
    ToyBag bag;
    Item last = SCRoamNone;
    for (int i = 0; i < 64; ++i) {
        unsigned used = 0;
        for (size_t j = 0; j < shelfItems.size(); ++j) {
            Item a = bag.peek(rng);
            expect(a == bag.draw(rng) && a != last && !(used & (1u << a)),
                   "shuffled shelf with no repeat");
            last = a;
            used |= 1u << a;
        }
        expect(used == 510, "complete toy bag");
    }
    expect(PlayRounds::swept({-340, 1}, {390, 2}, {0, 0}, 1), "long flick hits");
    expect(!PlayRounds::swept({-340, 40}, {390, 40}, {0, 0}, 1), "clear miss");
    expect(!PlayRounds::swept({12, 38}, {12, 38}, {0, 0}, 1), "resting outside");
    const Floor sizes[] = {{1, 380, 402},  {1.25, 762, 368}, {1.5, 862, 409},
                           {2, 1810, 924}, {1, 2560, 680},   {2, 380, 402},
                           {1.5, 380, 402}, {1.25, 862, 409}, {2, 762, 368}, {1, 862, 409},
                           {1.25, 380, 402}, {1.5, 762, 368}, {1, 1810, 924}, {2, 862, 409}};
    static_assert(std::size(sizes) == SCSpeciesCount);
    unsigned i = 0;
    for (auto family : families) {
        auto cat = CatFile::named(speciesInfo(family).favorite)->open();
        expect(cat && cat->movement() == family, "load a pet in the right family");
        throwBetweenFrames(*cat, sizes[i]);
        rehearseRound(*cat, sizes[i], 91381 + i);
        for (bool reduced : {false, true})
            checkChallenges(*cat, sizes[i], reduced, 1247 + 2 * i + reduced);
        ++i;
    }
    std::printf("Play: %d toy and game checks across fourteen pet families\n", checks - before);
    std::fflush(stdout);
    for (auto where : {Where::Panel, Where::Window}) {
        const bool tray = where == Where::Panel;
        Scene s(studio, tray, where, tray, 1, Page::Play);
        s.pages.turn(Page::Play);
        s.frame();
        s.event(Event::Move, {175, 201});
        s.frame();
        expect(s.pages.wantsDot(), "ordinary Play uses the selected pet pointer");
        s.prefs.cursorChoice(3);
        s.frame();
        expect(!s.pages.wantsDot(), "cursor-only Play never adds the pet dot");
        s.prefs.cursorChoice(2);
        s.frame();
        expect(s.pages.wantsDot(), "returning to the pet restores its Play pointer");
        const double y = tray ? 436 : 438, bottom = tray ? 493 : 494;
        auto state = [&]() -> const Round & { return s.pages.rounds()->progress(); };
        const auto &art = ToyArt::get(s.pages.ui);
        for (auto &piece : art.arts)
            expect(bool(piece), "toy art is embedded");
        for (int j = 0; j < ToyArt::clockFrames; ++j) {
            const auto &cell = art.mouse((j + .01) / 12.);
            expect(bool(cell) && cell.w == 72 && cell.h == 46 && cell.ax == .5 && cell.ay == .5 &&
                       &cell == &art.clockwork[j], "cached 4 by 3 clockwork atlas with centre pivot");
        }
        expect(ToyArt::mouseFrame(1.) == 0 && ToyArt::mouseFrame(-.01) == 11, "key wraps in both directions");
        const auto &back = art[ToyArt::BoxBack], &flap = art[ToyArt::BoxFront];
        expect(back.w == 164 && back.h == 104 && back.ax == .5 && std::abs(back.ay * back.h - 70) < .01 &&
                   flap.w == 112 && flap.h == 50 && flap.ax == .5 && std::abs(flap.ay * flap.h - 34) < .01,
               "same world pivot under the front and back of the parcel");
        expect(!s.prefs.sound && s.prefs.independentPlay && !s.prefs.playScene,
               "muted and in the sunroom");
        for (int room = 1; room <= 5; ++room) {
            s.click({tray ? 158. : 262., y});
            expect(s.prefs.playScene == room % 5, "cycle room");
        }
        s.click({tray ? 195. : 365., y});
        expect(s.prefs.playInverted, "switch the sky");
        s.click({tray ? 232. : 450., y});
        expect(!s.prefs.independentPlay, "change Solo play");
        const double x = tray ? 12. : 20., dx = (tray ? 356. : 822.) / 8;
        s.click({x + dx * 2.5, bottom});
        expect(s.pages.rounds()->out(SCRoamBubbles), "tap bubbles on shelf");
        s.event(Event::Down, {x + dx * 3.5, bottom});
        s.event(Event::Move, {175, 201});
        s.event(Event::Up, {175, 201});
        s.frame();
        expect(s.pages.rounds()->out(SCRoamMouse), "drag wind-up mouse from shelf");
        s.click({tray ? 104. : 123., y});
        for (auto game : {RoomGame::Bubbles, RoomGame::Toss, RoomGame::Find}) {
            const int index = int(game) - 1;
            s.click(s.center(id("start game", index)));
            expect(state().game == game, "each game opens");
            if (game == RoomGame::Bubbles) {
                s.click({tray ? 315. : 785., bottom});
                expect(state().score == 1, "Pop one works");
                while (!state().finished() && state().score > 0) {
                    const int score = state().score;
                    s.click({tray ? 315. : 785., bottom});
                    expect(state().score > score, "UI progresses toward a win");
                }
                expect(s.prefs.playRecords.best(game) == state().result() && state().newBest, "UI saves completed record");
                s.click({tray ? 315. : 785., bottom});
                expect(state().score == 0 && !state().finished(), "replay button");
            }
            if (game == RoomGame::Find)
                s.key(VK_ESCAPE);
            else
                s.click({x + 30, y});
            expect(!state().active(), "leave round");
        }
        expect(!s.prefs.sound, "play never enables sound on its own");
    }
    challengeUI(studio, folder);
    std::printf("PASS %d Play checks with six games, records, both layouts and both themes\n", checks - before);
}
