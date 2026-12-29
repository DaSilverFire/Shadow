#pragma once
// Included by Creator's --play branch. All input is delivered to an
// in-memory room. The only optional files are the requested UI renders.
void checkPlayRecords() {
    PlayRecords records;
    records.load(nullptr);
    expect(roomGames.size() == 6 && !records.best(RoomGame::None), "empty score book");
    for (const auto game : roomGames) {
        Round round{game};
        const bool timed = game == RoomGame::Bubbles || game == RoomGame::Toss;
        round.attempts = 12;
        round.seconds = 24.15;
        expect(!records.record(round) && !records.best(game), "no partial scores");
        round.score = round.goal();
        expect(records.record(round) && records.best(game) == (timed ? 242 : 12),
               "record a completed round");
        expect(!records.record(round), "a tie is not a new record");
        round.seconds += 1;
        round.attempts += 2;
        expect(!records.record(round), "do not replace a better result");
        round.seconds = 12.38;
        round.attempts = 6;
        expect(records.record(round) && records.best(game) == (timed ? 124 : 6),
               "lower scores improve a record");
        expect(!Round::resultLabel(game, round.result()).empty(), "all game results have a caption");
    }
    for (const auto game : {RoomGame::Bells, RoomGame::Stars}) {
        Round round{game};
        round.score = round.goal();
        expect(records.record(round) && records.best(game) == 0 &&
                   Round::resultLabel(game, 0) == L"Perfect",
               "perfect is distinct from no record");
    }
    expect(records.best(RoomGame::Find) == 6 && records.best(RoomGame::Toss) == 124 &&
               records.best(RoomGame::Post) == 6 && records.best(RoomGame::Bubbles) == 124,
           "independent scores");
    expect(Round::resultLabel(RoomGame::Bubbles, 200) == L"20.0s" &&
               Round::resultLabel(RoomGame::Bells, 1) == L"1 replay" &&
               Round::resultLabel(RoomGame::Stars, 2) == L"2 misses",
           "score units");
}

// Find a route without using the game's own movement checks. A legal
// neighbor is exactly one horizontal or vertical step from the current cell.
vector<int> deliveryPath(const RoomChallenge &post) {
    std::deque<std::pair<int, vector<int>>> queue{{post.cell(), {}}};
    std::set<int> seen{post.cell()};
    while (!queue.empty()) {
        auto [at, path] = std::move(queue.front());
        queue.pop_front();
        if (at == post.goal())
            return path;
        constexpr int offsets[] = {-1, 5, -5, 1};
        for (int i = 0; i < 4; ++i) {
            const int next = at + offsets[i];
            if (next < 0 || next >= 15 || post.flower(next))
                continue;
            if (std::abs(next % 5 - at % 5) + std::abs(next / 5 - at / 5) != 1)
                continue;
            if (!seen.insert(next).second)
                continue;
            auto more = path;
            more.push_back(i);
            queue.emplace_back(next, std::move(more));
        }
    }
    throw std::runtime_error("Paw Post route disconnected");
}

void checkChallenges(const Cat &pet, const Floor &floor, bool reduced, uint32_t seed) {
    Ball ball;
    Toys toys;
    ball.resize(floor.w, floor.h);
    ball.suit(pet);
    toys.resize(floor.w, floor.h);
    toys.family = pet.movement();
    PlayRounds play(ball, toys, seed);
    play.resize(floor.w, floor.h);
    play.selectPet(pet.name);
    const auto &score = play.progress();
    PlayRecords records;
    const GameBoard board{floor.w, floor.h};
    double clock = 100;
    const auto tick = [&](int count = 1) {
        while (count-- > 0) {
            clock += 1. / 30;
            play.setup({}, clock, reduced, true);
            play.update(floor, {}, 1. / 30);
            if (const auto target = play.guide()) {
                const auto pixel = floor.down(*target);
                expect(pixel.x > 0 && pixel.x < floor.w * floor.k && pixel.y > Ball::head * floor.k &&
                           pixel.y < floor.h * floor.k,
                       "guide in playable area at every DPI");
            }
        }
    };
    const auto hint = [&] {
        expect(play.challenge() != nullptr, "challenge still running");
        return play.challenge()->hint(reduced);
    };
    const auto press = [&](Spot at, bool move = false, bool drag = false) {
        Input event;
        if (move || drag)
            event.movedAt = clock;
        else
            event.pressed = SCPrimary;
        if (drag || event.pressed)
            event.held = SCPrimary;
        expect(play.handle(event, at, true) == Ball::Taken, "challenge accepts direct input");
    };
    const auto solved = [&](RoomGame game, int count) {
        expect(score.game == game && score.finished() && !play.guide() && !play.challenge() &&
                   score.attempts == count && play.effect() == Noise::Chord,
               "win stops guide with expected score and sound");
        expect(play.saveResult(records) && !play.saveResult(records) && score.newBest &&
                   records.best(game) == count,
               "one local record per round");
        const double elapsed = score.seconds;
        play.assist(0);
        tick(36);
        expect(!play.needsFrame() && score.attempts == count && score.seconds == elapsed,
               "win is stable");
        play.start(game);
        expect(!score.newBest && score.score == 0 && score.seconds == 0 && play.guide() &&
                   !play.saveResult(records),
               "replay starts empty and retains previous best");
        play.reset();
        tick();
        expect(!score.active() && !play.guide() && play.showsBall() && !play.needsFrame() &&
                   play.offered() == SCRoamNone,
               "leaving restores ordinary play");
    };

    tick();
    play.start(RoomGame::Bells);
    const auto listen = [&]() {
        vector<int> tune;
        int previous = hint().pressed;
        for (int i = 0; i < 210; ++i) {
            tick();
            const auto clue = hint();
            if (clue.ready)
                return tune;
            if (clue.pressed >= 0 && previous != clue.pressed) {
                constexpr Noise notes[] = {Noise::Tonic, Noise::Third, Noise::Fifth};
                expect(clue.pressed < 3 && play.effect() == notes[clue.pressed],
                       "note matches highlighted bell");
                expect(tune.empty() || tune.back() != clue.pressed, "distinct consecutive notes");
                tune.push_back(clue.pressed);
            }
            previous = clue.pressed;
        }
        throw std::runtime_error("Moon Bells did not hand over");
    };
    play.assist(1);
    const auto first = listen();
    expect(first.size() == 2 && score.attempts == 0, "two-note start ignores early presses");
    play.assist((first.front() + 1) % 3);
    expect(play.effect() == Noise::LowPing && listen() == first && score.attempts == 1,
           "replay after a wrong note");
    play.assist(3);
    expect(play.effect() == Noise::Rustle, "repeat cue");
    auto previous = first;
    for (int verse = 0; verse < 4; ++verse) {
        const auto tune = listen();
        expect(tune.size() == size_t(verse + 2) &&
                   std::equal(previous.begin(), previous.end(), tune.begin()),
               "extend the same tune by one note");
        previous = tune;
        for (size_t i = 0; i < tune.size(); ++i) {
            if (i % 2)
                play.assist(tune[i]);
            else
                press(board.lane(tune[i]));
        }
        expect(score.score == verse + 1, "one point per verse");
    }
    solved(RoomGame::Bells, 2);

    play.start(RoomGame::Stars);
    tick(120);
    expect(!play.needsFrame() && score.score == 0 && score.attempts == 0,
           "rain waits for the first input");
    Input motion;
    motion.movedAt = clock;
    const int firstStar = play.challenge()->starLane();
    expect(play.handle(motion, board.lane(firstStar), false) == Ball::Ignored,
           "outside the room ignored");
    motion.control = true;
    expect(play.handle(motion, board.lane(firstStar), true) == Ball::Ignored,
           "control movement ignored");
    motion.control = false;
    if (reduced)
        expect(play.handle(motion, board.lane(firstStar), true) == Ball::Ignored,
               "reduced motion needs a choice");
    const auto finishFall = [&] {
        for (int t = 0; t < 80 && play.challenge() && hint().ready; ++t)
            tick();
    };
    play.assist(play.challenge()->rainLane());
    finishFall();
    expect(!hint().ready && score.attempts == 1 && play.effect() == Noise::Bubble, "rain counts a miss");
    play.assist(firstStar);
    expect(score.score == 0 && score.attempts == 1, "a landing cannot be answered again");
    tick(150);
    expect(!play.needsFrame() && score.attempts == 1 && score.score == 0, "a miss waits for new input");
    int lastLane = hint().pressed;
    for (int n = 1; n <= 8; ++n) {
        const auto i = play.challenge()->starLane();
        expect(i != lastLane && i != play.challenge()->rainLane(), "each star requires a move");
        lastLane = i;
        if (n % 2)
            press(board.lane(i), !reduced);
        else
            play.assist(i);
        expect(play.handle({}, board.lane((i + 1) % 3), true) == Ball::Ignored,
               "a parked pointer never overrides the keyboard");
        finishFall();
        expect(score.score == n && score.attempts == 1, "catch one star");
        if (n < 8) {
            expect(play.effect() == Noise::Twinkle, "catch cue");
            tick(17);
        }
    }
    solved(RoomGame::Stars, 1);

    play.start(RoomGame::Post);
    play.assist(-1);
    play.assist(4);
    expect(score.attempts == 0, "reject invalid steps");
    int total = 0;
    for (int level = 0; level < 3; ++level) {
        for (bool carrying : {false, true}) {
            expect(play.challenge()->carrying() == carrying, "carry the letter before delivery");
            const auto path = deliveryPath(*play.challenge());
            for (int d : path) {
                const auto &post = *play.challenge();
                const int next = post.cell() + RoomChallenge::steps[d];
                for (int other = 0; other < 4; ++other) {
                    const int q = post.cell() + RoomChallenge::steps[other];
                    if (q >= 0 && q < 15 && !post.flower(q) &&
                        std::abs(q % 5 - post.cell() % 5) + std::abs(q / 5 - post.cell() / 5) == 1)
                        continue;
                    const int was = post.cell();
                    play.assist(other);
                    expect(post.cell() == was && score.attempts == total,
                           "no wraparound, obstacles or off-board moves");
                }
                expect(post.canStep(d), "independent shortest route is legal");
                if (total % 2 == 0)
                    play.assist(d);
                else
                    press(board.stone(next), false, total % 4 == 3);
                ++total;
                expect(score.attempts == total && (score.finished() || play.challenge()->cell() == next),
                       "one step per click, drag or key");
                tick(2);
            }
        }
        expect(score.score == level + 1, "three different deliveries");
        if (level < 2) {
            play.assist(0);
            expect(score.attempts == total && !hint().ready, "wait for the next garden");
            play.resize(floor.w * .85, floor.h * .9);
            tick(30);
            expect(hint().ready && play.guide() && !play.challenge()->carrying(),
                   "resize during the transition");
            play.resize(floor.w, floor.h);
        }
    }
    expect(total == 34, "all mirrored gardens have the same shortest route");
    solved(RoomGame::Post, 34);
}

void challengeUI(Studio &studio, const wstring &folder) {
    for (bool panel : {false, true}) {
        for (bool dark : {false, true}) {
            const Size size = panel ? Size{380, 620} : dark ? Size{1152, 720} : Size{762, 500};
            const double dpi = panel ? (dark ? 1.5 : 1.) : (dark ? 1. : 1.25);
            Scene s(studio, panel, panel ? Where::Panel : Where::Window, dark, dpi, Page::Play, size);
            const wstring prefix =
                wstring(panel ? L"Panel-" : L"Window-") + (dark ? L"Dark-" : L"Light-");
            auto &ui = s.pages.ui;
            ui.reduced = dark;
            s.pages.turn(Page::Play);
            s.frame();
            auto control = [&](Id key) {
                for (const auto &c : ui.controls)
                    if (c.key == key) {
                        expect(!c.name.empty() && c.box.x >= 0 && c.box.right() <= size.wide + .5 &&
                                   c.box.y > 54 && c.box.bottom() <= size.high - (panel ? 66 : 0) + .5 &&
                                   c.box.w > 30 && c.box.h >= 32,
                               "named game control fits its surface");
                        return c;
                    }
                throw std::runtime_error("missing challenge control " + std::to_string(key));
            };
            auto save = [&](const wstring &name) {
                if (!folder.empty())
                    expect(s.save((updates::Path(folder) / (prefix + name + L".png")).wstring()),
                           "export offscreen Play frame");
            };
            auto invoke = [&](Id key) {
                expect(ui.assist(key, true), "accessible game action");
                s.frame();
                s.frame();
            };
            auto game = [&]() -> const Round & { return s.pages.rounds()->progress(); };
            auto current = [&]() -> const RoomChallenge & {
                const auto *challenge = s.pages.rounds()->challenge();
                expect(challenge != nullptr, "active game challenge");
                return *challenge;
            };
            const auto leave = [&] {
                s.key(VK_ESCAPE);
                expect(!game().active() && s.pages.page == Page::Play && !s.pages.rounds()->guide(),
                       "Escape leaves the game and clears its route");
            };
            s.click(s.center(Ui::choiceKey(id("play tabs"), 1)));
            vector<Box> grid;
            for (int i = 0; i < 6; ++i) {
                const auto tile = control(id("start game", i));
                expect(tile.enabled && tile.name.find(Round::title(roomGames[i])) != wstring::npos,
                       "six accessible named game tiles");
                for (const auto &previous : grid) {
                    const auto shared = tile.box.shared(previous);
                    expect(shared.w == 0 || shared.h == 0, "no overlapping game tiles");
                }
                grid.push_back(tile.box);
            }
            expect((grid[3].y > grid[0].y) == panel, "two rows in the panel and one in the window");
            save(L"Games");

            s.key('4');
            expect(game().game == RoomGame::Bells && !current().hint(dark).ready,
                   "number shortcut starts Moon Bells");
            for (int i = 0; i < 3; ++i)
                expect(!control(id("challenge", i)).enabled, "wait for the tune before answering");
            expect(!control(id("repeat tune")).enabled, "cannot restart a demonstration");
            for (int i = 0; i < 10 && current().hint(dark).pressed < 0; ++i)
                s.frame(.08);
            const int lit = current().hint(dark).pressed;
            expect(lit >= 0 && control(id("challenge", lit)).checked, "watch the cue with sound muted");
            save(L"Moon-Bells");
            if (panel && !dark) {
                for (int i = 0; i < 30 && !current().hint(false).ready; ++i)
                    s.frame(.08);
                expect(control(id("repeat tune")).enabled, "repeat becomes available");
                s.key('R');
                expect(game().attempts == 1 && !current().hint(false).ready, "R repeats the melody");
            }
            leave();

            invoke(id("start game", 4));
            expect(game().game == RoomGame::Stars && current().hint(dark).ready,
                   "Star Catch via accessibility");
            for (int i = 0; i < 3; ++i)
                expect(control(id("challenge", i)).enabled, "three named lanes");
            const int lucky = current().starLane();
            expect(control(id("challenge", lucky))
                           .name.find(L"Star in lane " + std::to_wstring(lucky + 1)) != wstring::npos,
                   "star location available to assistive technology");
            if (dark)
                save(L"Star-Catch");
            s.key(UINT(VK_NUMPAD1 + lucky));
            if (dark) {
                expect(game().score == 1 && !current().hint(true).ready,
                       "reduced motion uses a single choice");
            } else {
                for (int i = 0; i < 12; ++i)
                    s.frame(.08);
                expect(current().hint(false).pressed == lucky && game().attempts == 0,
                       "numpad steers the basket");
                save(L"Star-Catch");
            }
            leave();

            s.click(s.center(id("start game", 5)));
            expect(game().game == RoomGame::Post, "open Paw Post with a click");
            expect(control(id("challenge", 0)).name.find(L"Target at row") != wstring::npos,
                   "garden positions available to assistive technology");
            for (int i = 0; i < 4; ++i)
                expect(control(id("challenge", i)).enabled == current().canStep(i),
                       "arrow enabled only on legal moves");
            constexpr UINT keys[] = {VK_LEFT, VK_UP, VK_DOWN, VK_RIGHT};
            auto path = deliveryPath(current());
            expect(path.size() >= 3, "enough path for mixed control test");
            s.key(keys[path[0]]);
            invoke(id("challenge", path[1]));
            s.click(s.center(id("challenge", path[2])));
            expect(game().attempts == 3 && current().carrying() && s.pages.page == Page::Play,
                   "keyboard, accessible action and click reach the letter");
            for (int i = 0; i < 9; ++i)
                s.frame(.08);
            save(L"Paw-Post");
            leave();
            expect(!s.prefs.playRecords.best(RoomGame::Bells) &&
                       !s.prefs.playRecords.best(RoomGame::Stars) &&
                       !s.prefs.playRecords.best(RoomGame::Post) && !s.prefs.sound,
                   "incomplete rounds leave no record or audio");
        }
    }
}
