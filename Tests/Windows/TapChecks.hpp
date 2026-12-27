#pragma once
// Replay raw edges and independently timed button polls, never real mouse input.
static void tapChecks() {
    int cases = 0;
    for (const int hz : {30, 60, 120})
        for (const auto button : {SCPrimary, SCSecondary, SCMiddle}) {
            const auto replay = [&](const char *label, std::initializer_list<std::pair<int, bool>> events,
                                    int first, int last, int expected = 1) {
                ButtonEdges buttons;
                std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(109), sc_destroy);
                sc_cursor_mode(engine.get(), 2);
                int taps = 0;
                for (int i = -10; i < hz * 2; ++i) {
                    for (auto [step, down] : events)
                        if (i == step)
                            buttons.event(down ? uint32_t(button) : 0u, down ? 0u : uint32_t(button));
                    const auto [held, pressed] = buttons.sample(first <= i && i < last ? uint32_t(button) : 0u);
                    SCInput in{};
                    in.pointer = {622, 359};
                    in.scale = 1;
                    in.screen = {0, 0, 1440, 900};
                    in.now = (i + 20.) / hz;
                    in.held = held;
                    in.pressed = pressed;
                    const auto frame = sc_step(engine.get(), sc_defaults(), in);
                    if (frame.rings[0].age == 0) {
                        ++taps;
                        check(frame.clip == (button == SCPrimary ? SCLeft : button == SCSecondary ? SCRight : SCBoth), "correct paw");
                    }
                }
                if (taps != expected)
                    std::printf("%s at %d Hz button %d: expected %d taps, saw %d\n", label, hz, int(button), expected, taps);
                check(taps == expected, label);
                ++cases;
            };
            replay("poll before raw down", {{1,true}, {4,false}}, 0, 3);
            replay("raw before poll", {{1,true}, {4,false}}, 2, 5);
            replay("raw delayed past release", {{1,true}, {4,false}}, 0, 1);
            replay("short press", {{1,true}, {1,false}}, 2, 3);
            replay("duplicate down", {{1,true}, {2,true}, {4,false}}, 1, 4);
            replay("missed release", {{1,true}}, 1, 4);
            replay("two presses between polls", {{1,true}, {4,false}, {4,true}, {7,false}}, 0, 7, 2);
            replay("two presses in one refresh", {{1,true}, {1,false}, {1,true}, {1,false}}, 0, 0, 2);
            replay("button held on resume", {}, 0, 4, 0);
        }
    for (int hz : {30, 60, 120}) {
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(220), sc_destroy);
        ButtonEdges drag;
        drag.event(SCPrimary, 0);
        const int end = hz * 4 / 5, release = hz * 3 / 10;
        for (int i = 0; i < end; ++i) {
            auto [held, pressed] = drag.sample(i >= 1 && i < release ? uint32_t(SCPrimary) : 0u);
            SCInput in{};
            in.pointer = {622. + i * 240. / hz, 359};
            in.screen = {0, 0, 1440, 900};
            in.scale = 1;
            in.now = 1 + double(i) / hz;
            in.held = held;
            in.pressed = pressed;
            check(pressed == (i == 0 ? uint32_t(SCPrimary) : 0u) && held == (i < release ? uint32_t(SCPrimary) : 0u), "drag edges and release");
            const auto frame = sc_step(engine.get(), sc_defaults(), in);
            if (i == release - 1)
                check(frame.holding == SCHoldNote, "drag held");
            if (i == end - 1)
                check(frame.holding == SCHoldNothing, "drag released");
        }
    }
    std::printf("%d button sequences and three drags replayed without pointer input\n", cases);
}
