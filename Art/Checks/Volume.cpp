// The hardware slider drives one continuous speech response. Exercise
// held keys, duplicates, reversals, muting and slow motion without audio I/O.
#include "ShadowCore.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>

namespace {
void volume(SCModel *m, int hz, double speed) {
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> player(sc_create(109), sc_destroy);
    auto *c = player.get();
    sc_use_model(c, m);
    sc_cursor_mode(c, 2);
    sc_dog_bubbles(c, 1);
    auto opt = sc_defaults();
    opt.idleDelay = 15;
    opt.speed = speed;
    SCInput in{};
    in.pointer = {611, 431};
    in.screen = {0, 0, 1200, 780};
    in.scale = 1;
    int calls = 0;
    auto step = [&] {
        in.now += 1. / hz;
        const auto output = sc_step(c, opt, in);
        if (output.cue >= 0)
            ++calls;
        assert(output.hotspot.x == in.pointer.x && output.hotspot.y == in.pointer.y);
        assert(std::isfinite(output.speech) && output.speech >= 0 && output.speech <= 1);
        return output;
    };
    for (int k = 0; k < hz; ++k)
        step();
    sc_volume_level(c, std::numeric_limits<double>::quiet_NaN());
    assert(step().speech == 0 && !calls);
    double prior = 0;
    for (int k = 0; k < hz * 4; ++k) {
        const bool rising = k < hz * 2;
        const double level = rising ? double(k) / (hz * 2) : double(hz * 4 - k) / (hz * 2);
        if (k % std::max(1, hz / 12) == 0) {
            sc_volume_level(c, level);
            sc_volume_level(c, level);
        }
        const auto f = step();
        assert(f.speech > .01);
        if (rising)
            assert(f.speech >= prior - 1e-9);
        if (k > hz * 2 + hz / 4)
            assert(f.speech <= prior + 1e-6);
        if (k == hz * 2)
            assert(f.speech > .91);
        prior = f.speech;
    }
    assert(calls == 1 && prior < .34);
    sc_volume_level(c, 0);
    for (int k = 0; k < 2 * hz; ++k) {
        const double size = step().speech;
        if (k < hz * .72)
            assert(size >= .26);
        assert(size <= prior + 1e-6);
        prior = size;
    }
    assert(calls == 1 && prior == 0);
    sc_volume_level(c, 1.31);
    for (int k = 0; k < 3 * hz; ++k) {
        const double size = step().speech;
        if (k > hz * .35 && k < hz * .67)
            assert(size > .98);
        if (k > hz * 1.4)
            assert(size == 0); // a slow jaw must never reopen the bubble
    }
    assert(calls == 2);
    sc_request(c, SCMeow);
    double loud = 0;
    for (int k = 0; k < hz * 3; ++k)
        loud = std::max(loud, step().speech);
    if (sc_model_species(m) == SCSpeciesCat || sc_model_species(m) == SCSpeciesDog)
        assert(loud > .96);
    else
        assert(loud == 0); // ordinary woodland greetings use their own art
    assert(calls == 3);
    sc_volume_level(c, .81);
    sc_reset(c);
    for (int k = 0; k < hz; ++k)
        assert(step().speech == 0);
}
} // namespace
int main(int argc, char **argv) {
    assert(argc >= 2);
    int runs = 0;
    for (int i = 1; i < argc; ++i) {
        auto m = sc_model_open(argv[i]);
        assert(m);
        for (int rate : {24, 30, 60, 120, 144})
            for (double speed : {.5, 1., 1.6, 2.}) {
                volume(m, rate, speed);
                ++runs;
            }
        sc_model_close(m);
    }
    std::printf(
        "Continuous volume reactions passed %d cases. One cue per burst, no blink on reversal.\n", runs);
}
