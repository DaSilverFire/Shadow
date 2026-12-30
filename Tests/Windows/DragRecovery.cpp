// Replay a title-bar drag, a missed button report and actual raw wheel
// *data*. No windows, real input devices or changes to system settings.
#include "Senses.hpp"
#include "DragRecovery.hpp"
#include <stdexcept>
using namespace win;
namespace {
int checks = 0, frames = 0;
void check(bool pass, const char *text) {
    ++checks;
    if (!pass) throw std::runtime_error(text);
}
#include "TapChecks.hpp"
void track(int hz, int kind, int axis, double scale) {
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> pet(sc_create(123), sc_destroy);
    sc_cursor_mode(pet.get(), 2);
    const int end = hz * 7 / 10;
    ButtonEdges raw;
    DragRecovery fallback;
    int rings = 0, carrying = 0;
    for (int i = -hz / 2; i < hz * 2; ++i) {
        const bool primary = i >= 0 && i < end;
        const uint32_t polled = primary ? SCPrimary : 0;
        if (kind == 1 && i == 0) raw.event(SCPrimary, 0);
        if (kind == 2 && i == hz / 5) raw.event(SCPrimary, 0);
        if (kind == 3 && i == 0) raw.event(SCPrimary, 0);
        if (kind == 3 && i == hz / 6) raw = {}; // a switch or re-registration
        if (kind == 4 && i == 0) raw.event(SCPrimary, 0); // no release packet
        if (i == end && kind != 4) raw.event(0, SCPrimary);
        SCInput in{};
        in.now = 4. + double(i) / hz;
        const double distance = scale * std::min(225., std::max(0., (i * 400.) / hz));
        in.pointer = {520 + (axis == 1 ? 0 : distance), 320 + (axis == 0 ? 0 : distance * .61)};
        in.screen = {0, 0, 1560, 980};
        in.scale = scale;
        const auto [held, pressed] = raw.sample(polled);
        in.held = held;
        in.pressed = pressed;
        fallback.apply(in, polled, true);
        check(in.held == held && in.pressed == pressed, "recovery must not create a tap");
        const auto f = sc_step(pet.get(), sc_defaults(), in);
        ++frames;
        rings += f.rings[0].age == 0;
        // The visible paws release over several ticks. The active drag ends
        // immediately even though the output can still show the carried note.
        const int grip = sc_drag_style(pet.get());
        if (primary && f.holding == SCHoldNote) {
            ++carrying;
            check(grip == SCDragHangOn, "same grip across a recovered or delayed button report");
        } else
            check(grip < 0, "stale grip before a drag or after button-up");
        if (i >= hz / 3 && i < end)
            check(f.holding == SCHoldNote, "title bar moved but pet did not grab");
        if (i == 2 * hz - 1) check(f.holding == SCHoldNothing, "release without raw up");
    }
    check(carrying && rings <= 1, "one drag, no duplicate click");
}
void exclusions() {
    for (int kind = 0; kind < 7; ++kind) {
        DragRecovery fallback;
        for (int i = 0; i < 60; ++i) {
            SCInput in{};
            in.scale = 1.25;
            in.pointer = {300 + (kind == 1 ? 3. : kind == 2 ? 0. : double(i)), 200};
            in.now = 3 + i / 60.;
            if (kind == 5) in.hold = SCHoldBall;
            if (kind == 6) in.scroll = 1;
            const auto poll = kind == 0 ? SCSecondary : kind == 3 && i % 4 == 0 ? 0 : SCPrimary;
            fallback.apply(in, poll, kind != 4 && kind != 6);
            check(in.hold == (kind == 5 ? SCHoldBall : SCHoldNothing), "protected, click, blocked or other button");
        }
    }
    DragRecovery recovery;
    SCInput press{};
    press.scale = 1;
    press.now = 1;
    press.pointer = {11, 23};
    recovery.apply(press, SCPrimary, true);
    press.pointer.y += 8;
    press.now += .03;
    recovery.apply(press, SCPrimary, true);
    check(!press.hold, "too early");
    press.now += .07;
    recovery.apply(press, SCPrimary, true);
    check(press.hold == SCHoldDrag, "stopped moving before drag threshold");
    press.hold = 0;
    recovery.apply(press, SCPrimary, false);
    press.now += .30;
    recovery.apply(press, SCPrimary, true);
    check(!press.hold, "no replay after interruption");
}
void wheel() {
    for (USHORT flags : {RI_MOUSE_WHEEL, RI_MOUSE_HWHEEL})
        for (int direction : {-1, 1}) {
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> pet(sc_create(191), sc_destroy);
            SCInput in{};
            in.pointer = {511, 232};
            in.scale = 1;
            in.screen = {0, 0, 1440, 900};
            int rolls = 0;
            for (int i = 0; i < 120; ++i) {
                in.now = 1 + i / 60.;
                RAWMOUSE packet{}; // zero dx and dy
                if (i >= 24 && i < 40) {
                    packet.usButtonFlags = flags;
                    packet.usButtonData = USHORT(SHORT(30 * direction));
                }
                in.scroll = wheelMovement(packet);
                check(in.scroll == (i >= 24 && i < 40 ? (flags == RI_MOUSE_WHEEL ? -10 : 10) * direction : 0),
                      "high resolution wheel or absent reports");
                const auto f = sc_step(pet.get(), sc_defaults(), in);
                ++frames;
                if (f.clip == SCRoll) ++rolls;
            }
            check(rolls > 4, "wheel without motion must still roll");
        }
}
} // namespace
int main() {
    try {
        tapChecks();
        int tracks = 0;
        for (int hz : {24, 30, 60, 90, 120, 144})
            for (int kind : {0, 1, 2, 3, 4})
                for (int axis : {0, 1, 2})
                    for (double scale : {1., 1.25, 1.5, 2.}) {
                        track(hz, kind, axis, scale);
                        ++tracks;
                    }
        exclusions();
        wheel();
        std::printf("PASS %d title bar drags, %d frames, %d input checks, no real input\n", tracks, frames, checks);
    } catch (const std::exception &e) {
        std::printf("FAIL after %d frames: %s\n", frames, e.what());
        return 1;
    }
}
