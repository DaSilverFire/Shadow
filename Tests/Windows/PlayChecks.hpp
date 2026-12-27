#pragma once
// Runs inside Creator.exe. All events go to in-memory pages or to the
// toy handlers directly. No Windows input, saved settings or playback.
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
    int old = -1;
    for (int attempt = 0; attempt < 4; ++attempt) {
        tick(12);
        const int clue = play.clue();
        expect(old != clue && clue >= 0 && clue < 3 && !score.picking, "one new Peekaboo clue");
        old = clue;
        play.assist(clue);
        expect(!score.found.has_value(), "guess blocked during clue");
        tick(33);
        expect(score.picking, "ready for a guess");
        handle(Event::Down, play.boxCenter(attempt ? clue : (clue + 1) % 3));
        expect(score.found == bool(attempt) && score.score == attempt, "miss then find it");
        play.assist(clue);
        expect(score.attempts == attempt + 1, "ignore repeated input");
        if (attempt < 3)
            tick(38);
    }
    expect(score.finished(), "Peekaboo complete");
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
    expect(!play.needsFrame() && !score.active(), "tidy after resize");
}
void playChecks(Studio &studio) {
    const int before = checks;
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
                           {2, 1810, 924}, {1, 2560, 680},   {2, 380, 402}};
    unsigned i = 0;
    for (auto family : families) {
        auto cat = CatFile::named(speciesInfo(family).favorite)->open();
        expect(cat && cat->movement() == family, "load a pet in the right family");
        rehearseRound(*cat, sizes[i], 91381 + i);
        ++i;
    }
    std::printf("Play: %d toy and game checks across six pet families\n", checks - before);
    std::fflush(stdout);
    for (auto where : {Where::Panel, Where::Window}) {
        const bool tray = where == Where::Panel;
        Scene s(studio, tray, where, tray);
        s.pages.turn(Page::Play);
        s.frame();
        const double y = tray ? 436 : 438, bottom = tray ? 493 : 494;
        auto state = [&]() -> const Round & { return s.pages.rounds()->progress(); };
        const auto &art = ToyArt::get(s.pages.ui);
        for (auto &piece : art.arts)
            expect(bool(piece), "toy art is embedded");
        expect(!s.prefs.sound && s.prefs.independentPlay && !s.prefs.playScene,
               "muted and in the sunroom");
        for (int room = 1; room <= 3; ++room) {
            s.click({tray ? 158. : 262., y});
            expect(s.prefs.playScene == room % 3, "cycle room");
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
            s.click({x + (index + .5) * (tray ? 356. : 822.) / 3, bottom});
            expect(state().game == game, "each game opens");
            if (game == RoomGame::Bubbles) {
                s.click({tray ? 315. : 785., bottom});
                expect(state().score == 1, "Pop one works");
                while (!state().finished() && state().score > 0) {
                    const int score = state().score;
                    s.click({tray ? 315. : 785., bottom});
                    expect(state().score > score, "UI progresses toward a win");
                }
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
    std::printf("PASS %d Play checks with direct events and both layouts\n", checks - before);
}
