// Mac defaults and explicit sleep schedules. Exercise the same variable frame
// intervals as the desktop, and allow the engine to pick its own idle acting.
#include "Model.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

static void rehearse(const SCModel *m, int seed, int mode, double speed, double sit, double nap, bool show) {
    auto *c = sc_create(seed);
    sc_use_model(c, m);
    sc_nap_after(c, nap);
    sc_cursor_mode(c, mode); // a reset must keep the chosen timings
    SCInput in{};
    in.scale = 1;
    in.screen = {0, 0, 1440, 900};
    in.pointer = {380, 500};
    auto options = sc_defaults();
    options.speed = speed;
    options.idleDelay = sit;
    SCWorld world{};
    world.tricks = seed % 3 != 0;
    world.music = seed % 7 == 0;
    auto step = [&](double dt) {
        in.now += dt;
        sc_tell(c, world);
        return sc_step(c, options, in);
    };
    for (int i = 0; i < 72; ++i) {
        in.pointer.x += 4;
        step(1. / 60.);
    }
    const double start = in.now;
    double sat = -1, lay = -1, slept = -1, longest = 0, steady = 0, dt = 1. / 60.;
    int before = -1;
    while (in.now - start < nap + 3) {
        const auto f = step(dt);
        const double elapsed = in.now - start;
        if (f.clip != before && show)
            std::printf("  %5.2f s   %s\n", elapsed, sc_clip(f.clip).key);
        before = f.clip;
        steady = f.clip == SCIdle ? steady + dt : 0;
        longest = std::max(longest, steady);
        if (sat < 0 && f.clip == SCSit)
            sat = elapsed;
        if (lay < 0 && f.clip == SCLie)
            lay = elapsed;
        if (f.clip == SCSleep) {
            slept = elapsed;
            break;
        }
        dt = std::clamp(f.nextTick, 1. / (seed % 2 ? 60 : 30), .1667);
    }
    const double lower = sc_clip(SCLie).seconds / (speed * 1.384);
    if (std::abs(sat - sit) > .26 || std::abs(lay + lower - nap) > .34 || std::abs(slept - nap) > .4 ||
        longest < std::min(sit - 1.2, sc_clip(SCIdle).seconds / speed)) {
        std::fprintf(stderr, "%s, seed %d, mode %d, %.2fx, sit %.3f, lie %.3f, sleep %.3f, idle %.3f\n",
                     m->name, seed, mode, speed, sat, lay, slept, longest);
        std::abort();
    }
    in.pointer.x += 84;
    const auto startled = step(1. / 60.);
    assert(startled.clip == SCWake);
    for (int j = 0; j < 34; ++j)
        step(1. / 60.);
    const auto awake = step(1. / 60.);
    assert(awake.clip != SCSleep && awake.clip != SCWake && awake.clip != SCLie);
    sc_destroy(c);
}

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto pet = SCModel::open(argv[i]);
        assert(pet);
        for (int seed = 1; seed <= 12; ++seed)
            for (double speed : {.5, 1., 2.})
                rehearse(pet.get(), seed, seed % 3, speed, 15., 60., i == 1 && seed == 5 && speed == 1.);
        rehearse(pet.get(), 22, 2, 1.25, 8, 35, false);
        rehearse(pet.get(), 27, 1, 1., 25, 100, false);
        std::printf("%s  ·  38 rest and wake takes passed\n", pet->name);
    }
}
