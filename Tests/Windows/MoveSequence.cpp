// The rehearsal receives local view input only. Check both recovery and
// real held input against the same engine, without touching the desktop.
#include "MovePad.hpp"
#include "DragRecovery.hpp"
#include <cstdio>
#include <stdexcept>
using namespace win;
namespace {
int checks, samples, paths;
double slowest = 10, fastest = 0, lateMin = 10, lateMax = 0;
void check(bool ok, const char *label) {
    ++checks;
    if (!ok)
        throw std::runtime_error(label);
}
// Compare the original note grip with the same motion driven by the
// confirmed-drag adapter. Use independent actors with the same clock and
// path. The old two-paw gesture must keep its original joint transforms.
void compare(const CatRef &cat) {
    using Engine = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>;
    vector<Engine> actors;
    for (int i = 0; i <= SCDragCount; ++i) {
        actors.emplace_back(sc_create(118), sc_destroy);
        sc_use_model(actors.back().get(), cat->motion());
        if (i < SCDragCount)
            sc_drag_start_at(actors.back().get(), i);
    }
    SCInput in{};
    in.scale = 1;
    in.screen = {0, 0, 1400, 740};
    int different[SCDragCount][SCDragCount]{};
    for (int n = 0; n < 240; ++n) {
        const bool pulling = n >= 32 && n < 194;
        in.now = 2. + n / 60.;
        const double t = std::clamp((n - 32.) / 105., 0., 1.);
        in.pointer = {650. - std::cos(2 * pi * t) * 137., 334. + std::sin(2 * pi * t) * 34.};
        SCPortrait pose[SCDragCount + 1]{};
        for (int i = 0; i <= SCDragCount; ++i) {
            in.hold = !pulling ? SCHoldNothing : i == SCDragCount ? SCHoldNote : SCHoldDrag;
            auto *c = actors[i].get();
            const auto frame = sc_step(c, sc_defaults(), in);
            if (n >= 183 && pulling)
                check(frame.grasp > .97, "grip remains closed during a stationary hold");
            sc_portrait(c, pose + i);
            check(pose[i].boneCount > 0 && pose[i].boneCount == pose[0].boneCount, "same skeleton");
            check(sc_drag_style(c) == (pulling && i < SCDragCount ? i : -1), "selected grip only");
        }
        const auto bytes = sizeof(pose[0].skin[0]) * pose[0].boneCount;
        check(!std::memcmp(pose[SCDragTwoPaws].skin, pose[SCDragCount].skin, bytes),
              "two paws retains original grip");
        if (pulling)
            for (int i = 0; i < SCDragCount; ++i)
                for (int j = 0; j < i; ++j)
                    different[i][j] += std::memcmp(pose[i].skin, pose[j].skin, bytes) != 0;
    }
    for (int i = 0; i < SCDragCount; ++i)
        for (int j = 0; j < i; ++j)
            check(different[i][j] > 100, "two different names played the same pose");
}
void sequence(const CatRef &who, int rate, double scale) {
    MovePad pad;
    const double w = 680, h = 270;
    double t = 1;
    auto step = [&](MoveInput input = {}) {
        pad.advance(who, t, w, h, scale, input);
        t += 1. / rate;
        ++samples;
        check(pad.pose.boneCount > 0 && std::isfinite(pad.frame.anchor.x) &&
                  std::isfinite(pad.frame.anchor.y),
              "posed rehearsal");
        check(pad.frame.hotspot.x >= 0 && pad.frame.hotspot.x <= w * scale && pad.frame.hotspot.y >= 0 &&
                  pad.frame.hotspot.y <= h * scale,
              "pad bounds");
    };
    step();
    for (int i : {0, 1, 2, 3, 0, 1, 2}) {
        step({{126, 201}, true, true});
        for (int n = 1; n <= rate; ++n) {
            step({{126. + 260. * n / rate, 201. - 20. * std::sin(6. * n / rate)}, false, true});
            if (n > rate / 3)
                check(pad.playing == i, "order or changed grip in an active drag");
        }
        check(pad.frame.holding == SCHoldNote && pad.frame.grasp > .90, "closed grip");
        step({{386, 201}, false, false});
        for (int n = 0; n < rate * .60; ++n)
            step();
        check(!pad.dragging && pad.playing == -1 && pad.frame.holding == SCHoldNothing, "release");
        ++paths;
    }
    for (int i : {0, 1, 2, 3, 1, 0, 0}) {
        pad.replay(i);
        int count = 0;
        for (int n = 0; n < rate * 3.6; ++n) {
            step();
            if (pad.playing >= 0) {
                check(pad.playing == i, "selected move");
                ++count;
            }
        }
        check(count > rate && pad.playing < 0 && !pad.demonstrating(), "replay and release");
        ++paths;
    }
    pad.replay(MovePad::roll);
    int rolling = 0, dizzy = 0;
    for (int i = 0; i < rate * 7.4; i++) {
        step();
        if (pad.playing == MovePad::roll)
            ++rolling;
        if (pad.playing == MovePad::dizzy)
            ++dizzy;
    }
    check(rolling >= rate * 2 && dizzy > rate && pad.playing == -1 && !pad.demonstrating(),
          "fast roll and recovery");
    pad.replay(MovePad::roll);
    for (int n = 0; n < rate; ++n)
        step();
    step({{210, 160}, true, true});
    check(pad.dragging && !pad.demonstrating(), "direct press interrupts the demo");
    pad.cancel();
    step({{900, -200}, false, true});
    check(!pad.dragging && pad.playing == -1, "no resuming a held button");
    // A steady trackpad and a detented wheel should both wind up by elapsed
    // scroll time. Measure complete rotations independent of the frame rate.
    for (int way : {-1, 1})
        for (bool detents : {false, true}) {
            pad.cancel();
            int bursts = 0, stagger = 0;
            double early = 0, late = 0;
            for (int n = -rate / 2; n < rate * 8; ++n) {
                const bool turning = n >= 0 && n < rate * 4;
                const auto amount =
                    detents ? (n % int(std::lround(rate / 5.)) == 0 ? 40. : 0.) : 1080. / rate;
                const double last = pad.frame.phase;
                const bool wasDizzy = pad.playing == MovePad::dizzy;
                step({{300, 180}, false, false, turning ? way * amount : 0.});
                if (turning) {
                    check(pad.playing == MovePad::roll, "continuous wheel input");
                    const double turns = way * std::remainder(pad.frame.phase - last, 1.);
                    if (n >= rate / 2 && n < rate)
                        early += turns * 2;
                    if (n >= 3 * rate)
                        late += turns;
                }
                if (pad.playing == MovePad::dizzy) {
                    bursts += !wasDizzy;
                    ++stagger;
                }
            }
            slowest = std::min(slowest, early);
            fastest = std::max(fastest, early);
            lateMin = std::min(lateMin, late);
            lateMax = std::max(lateMax, late);
            check(early > 1 && early < 2.25 && std::abs(late - 4.25) < .04, "roll acceleration");
            check(bursts == 1 && stagger > rate * 1.5 && stagger < rate * 2.1 && pad.playing < 0,
                  "one stumble after release");
        }
    pad.cancel();
    for (int n = 0; n < rate * 4; ++n) {
        step({{300, 180}, false, false, n == 3 ? 200. : 0.});
        check(pad.playing != MovePad::dizzy, "one notch must not trigger a stumble");
    }
}
void adapter(const CatRef &cat, int mode) {
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(911), sc_destroy);
    sc_use_model(engine.get(), cat->motion());
    sc_cursor_mode(engine.get(), mode);
    SCInput in{};
    in.scale = 1;
    in.screen = {0, 0, 1400, 740};
    in.pointer = {500, 390};
    for (int kind : {SCHoldNote, SCHoldBall}) {
        in.hold = kind;
        for (int j = 0; j < 50; ++j) {
            in.now += 1. / 60;
            const auto f = sc_step(engine.get(), sc_defaults(), in);
            check(sc_drag_style(engine.get()) < 0, "note or ball must not advance grip");
            if (j == 49)
                check(f.holding == kind, "ordinary hold");
        }
        in.hold = SCHoldNothing;
        for (int j = 0; j < 40; ++j) {
            in.now += 1. / 60;
            sc_step(engine.get(), sc_defaults(), in);
        }
    }
    for (int index = 0; index < 10; ++index) {
        sc_reset(engine.get());
        DragRecovery polled;
        for (int i = 0; i < 135; ++i) {
            const int button = i >= 15 && i < 88 ? SCPrimary : 0;
            in.held = index % 2 ? button : 0;
            in.now += 1. / 60;
            in.pointer = {475. + std::clamp(i - 15, 0, 72) * 2.3, 400};
            in.hold = SCHoldNothing;
            polled.apply(in, button, true);
            const auto frame = sc_step(engine.get(), sc_defaults(), in);
            if (i > 37 && i < 88) {
                check(sc_drag_style(engine.get()) == index % SCDragCount && frame.holding == SCHoldNote,
                      "preserve cycle across switches and missed presses");
                check(frame.hotspot.x == in.pointer.x && frame.hotspot.y == in.pointer.y,
                      "physical hotspot");
            }
        }
        check(sc_drag_style(engine.get()) == -1, "desktop drag released");
        ++paths;
    }
}
} // namespace
int main() {
    try {
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM");
        for (const auto *name : {L"Shadow", L"Biscuit", L"Clover"}) {
            const auto cat = CatFile::named(name)->open();
            check(cat && cat->motion(), "movement model");
            compare(cat);
            for (int mode : {0, 1, 2})
                adapter(cat, mode);
            for (int hz : {24, 30, 60, 90, 120, 144})
                sequence(cat, hz, hz == 60 ? 1 : hz < 60 ? 1.5 : 2.);
            std::printf("PASS %s, 3 pointer modes and 6 frame rates\n", narrow(cat->name).c_str());
        }
        CoUninitialize();
        std::printf("PASS trackpad and wheel, %.3f to %.3f turns/s early, %.3f to %.3f after 3 s\n",
                    slowest, fastest, lateMin, lateMax);
        std::printf("PASS %d checks, %d practice frames, %d drag cycles, both scroll directions, "
                    "release, tap and interruption\n",
                    checks, samples, paths);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL after %d frames, %d drags: %s\n", samples, paths, e.what());
        return 1;
    }
}
