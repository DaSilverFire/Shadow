#pragma once
// In the isolated test prefix only. Drive the production Desktop loop with
// three synthetic monitors and an inert game, offstage, without real input.
struct SyntheticHand final : Hand {
    std::atomic<int> point{0}, game{0}, callbacks{0}, sightings{0};
    std::atomic<double> x{0}, y{0};
    std::atomic<bool> loseScreen{false}, hideWindows{false};
    bool real() const override { return false; }
    bool pointer(POINT &p) override {
        p = {point ? 2956 : 883, 972};
        return true;
    }
    vector<Display> screens() override {
        const auto make = [](double x, int width, int height, double scale) {
            return Display{{x,0,double(width),double(height)}, {x,0,double(width),height - 44.}, scale};
        };
        vector<Display> result{make(0,3840,2160,1)};
        if (!loseScreen) {
            result.push_back(make(-2560,2560,1440,1.25));
            result.push_back(make(3840,682,2560,1.5));
        }
        return result;
    }
    vector<Surface> view(SCDisplay b, HWND) override {
        ++sightings;
        return hideWindows ? vector<Surface>{} : fakeWindows(b);
    }
    Program front() override {
        Program p;
        p.process = DWORD(-1);
        p.exe = game ? L"testgame.exe" : L"ordinary.exe";
        return p;
    }
    bool plays(const Program &p) override { return p.exe == L"testgame.exe"; }
    uint32_t held() override { return 0; }
    bool busy() override { return false; }
    bool overText() override { return false; }
    WritingSpace::Look field() override { return [] { return Field{}; }; }
    void shown(const Stage &, const SCOutput &o, double) override {
        x = o.anchor.x; y = o.anchor.y;
        ++callbacks;
    }
};
static void handoff() {
    Stage::offstage = true;
    // Match normal startup, which loads the catalog before Desktop starts.
    // Do not measure a test fixture's one-time extraction in a retreat.
    test(!CatFile::all().empty(), "test library ready");
    auto input = std::make_unique<SyntheticHand>();
    auto *hand = input.get();
    Prefs p;
    p.sound = p.music = p.gestures = p.power = p.typing = p.cursorOnly = false;
    p.edges.zoom.frequency = ZoomSettings::Off;
    Desktop desktop(p, [] {}, std::move(input));
    auto waitUntil = [&](auto done, double seconds, const char *why) {
        const double stop = now() + seconds;
        do {
            if (done()) {
                std::printf("PASS %s (%.0f,%.0f)\n", why, hand->x.load(), hand->y.load());
                std::fflush(stdout);
                ++assertions;
                return;
            }
            Sleep(25);
        } while (now() < stop);
        const auto state = desktop.state();
        std::printf("reason %d activity %d reduced %d at %.0f,%.0f with %d draws\n", int(state.reason), int(state.activity),
                    state.reduced, hand->x.load(), hand->y.load(), hand->callbacks.load());
        throw std::runtime_error(why);
    };
    const auto normal = [&] {
        return desktop.state().reason == Desktop::Active && std::abs(hand->x - (hand->point ? 2956 : 883)) < 155 && std::abs(hand->y - 972) < 150;
    };
    waitUntil(normal, 20, "initial cursor");
    for (int side : {0, 1}) {
        hand->point = side;
        waitUntil(normal, 7, "departure side");
        hand->game = 1;
        desktop.use(p);
        const auto correct = [&] { return side ? hand->x >= 3840 && hand->x < 4522 : hand->x < 0 && hand->x > -2560; };
        waitUntil([&] { return desktop.state().watching && correct(); }, 10, "nearest spare");
        hand->point = 1 - side;
        waitUntil([&] { return desktop.state().activity == Wander::Walk && correct(); }, 15, "exploration after pointer crosses");
        test(!desktop.hasDot(), "do not take the game cursor");
        if (!side) {
            waitUntil([&] { return desktop.state().activity == Wander::Perch && correct(); }, 22, "window landing");
            hand->hideWindows = true;
            waitUntil([&] { return desktop.state().activity == Wander::Jump && correct(); }, 3, "window removed during perch");
            hand->hideWindows = false;
            p.sight.roam.enabled = false;
            desktop.use(p);
            waitUntil([&] { return desktop.state().activity == Wander::Watch && correct(); }, 3, "watch only");
            p.sight.roam.enabled = true;
            desktop.use(p);
        } else {
            hand->loseScreen = true;
            desktop.displaysChanged();
            waitUntil([&] { return !desktop.state().watching && desktop.state().reason == Desktop::Game; }, 7, "monitor unplugged");
            hand->loseScreen = false;
            desktop.displaysChanged();
            hand->point = side;
            waitUntil([&] { return desktop.state().watching; }, 8, "spare restored");
        }
        hand->game = 0;
        desktop.use(p);
        waitUntil(normal, 10, "return from game");
    }
    test(hand->sightings >= 2, "visited the synthetic windows");
    std::printf("PASS %d production desktop checks, %d offscreen frames\n", assertions, hand->callbacks.load());
}
