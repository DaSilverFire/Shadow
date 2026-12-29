// Exercise the ordinary pet physics with stylus-like input. No OS events are posted.
#include "ShadowCore.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>

int main(int argc, char **argv) {
    assert(argc > 1);
    int frames = 0;
    for (int i = 1; i < argc; ++i) {
        auto model = std::unique_ptr<SCModel, decltype(&sc_model_close)>(sc_model_open(argv[i]), sc_model_close);
        assert(model);
        for (int hz : {60, 120}) {
            auto engine = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>(sc_create(103), sc_destroy);
            auto pet = engine.get();
            sc_use_model(pet, model.get());
            sc_cursor_mode(pet, 0);
            SCInput pen{};
            pen.screen = {-1920, -1080, 1920, 1080};
            pen.scale = hz == 120 ? 1.5 : 1.;
            SCOptions opts = sc_defaults();
            opts.idleDelay = 15;
            double lo = 0, hi = -2000;
            for (int j = 0; j < 4 * hz; ++j) {
                pen.now += 1. / hz;
                // Tight hatching, repeated pen-downs, rolling zoom and long drags.
                pen.pointer = {-1500. + 268 * pen.now + 96 * std::sin(54 * pen.now),
                               -540. + 31 * std::cos(23 * pen.now)};
                pen.held = j % hz < hz-4 ? 1 : 0;
                pen.pressed = j % hz == 0 ? 1 : 0;
                pen.scroll = j % 10 == 0 ? 36 : 0;
                auto frame = sc_art_step(pet, opts, pen);
                assert(frame.hotspot.x == pen.pointer.x && frame.hotspot.y == pen.pointer.y);
                assert(!frame.holding && frame.grasp == 0);
                assert(frame.clip != SCLeft && frame.clip != SCRight && frame.clip != SCBoth &&
                       frame.clip != SCRoll && frame.clip != SCPurr && frame.clip != SCSpin &&
                       frame.clip != SCYarn && frame.clip != SCWobble && frame.clip != SCGrip);
                for (const auto &r : frame.rings) assert(r.age < 0);
                lo = std::min(lo, frame.anchor.x);
                hi = std::max(hi, frame.anchor.x);
                ++frames;
            }
            assert(hi-lo > 550);
            // Switching apps restores normal interaction on the same engine.
            int hits = 0;
            for (int j = 0; j < 3*hz; ++j) {
                pen.now += 1. / hz;
                pen.held = pen.pressed = j == hz ? 1 : 0;
                pen.scroll = 0;
                auto frame = sc_step(pet, opts, pen);
                if (frame.rings[0].age == 0) ++hits;
            }
            assert(hits == 1);
        }
    }
    std::printf("%d pets, %d drawing frames, exact pointer, continuous movement, no toy reactions, one tap after exit\n",
                argc - 1, frames);
}
