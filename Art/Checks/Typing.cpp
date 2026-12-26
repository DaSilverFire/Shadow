// Exercise the independent walk, including a mouse event that cuts it short.
// No key codes, window access or generated system input are needed.
#include "Model.hpp"
#include "Follow.hpp"
#include <cassert>
#include <cstdio>

using namespace shadow;

static void take(const SCModel *m, int mode, double size, int hz, SCPoint by, int interrupt = 0) {
    auto *c = sc_create(98);
    sc_cursor_mode(c, mode);
    sc_use_model(c, m);
    auto opt = sc_defaults();
    opt.size = size;
    opt.idleDelay = .5;
    SCInput input{};
    SCWorld world{};
    world.typed = 800;
    input.pointer = {-960, -470};
    input.screen = {-1920, -1080, 1920, 1080};
    input.scale = 1.;
    const SCPoint seat{input.pointer.x + by.x, input.pointer.y + by.y};
    bool walked = false, typed = false, paw = false;
    SCOutput f{};
    for (int i = -hz * 2; i <= hz * 7; i++) {
        input.now = 3 + double(i) / hz;
        input.pressed = 0;
        if (i >= 0 && i < hz * 3 && i % (hz / 5) == 0)
            world.typed += i == 0 ? 4 : 1;
        const int finish = interrupt ? hz / 4 : hz * 5;
        if (i == finish) {
            if (interrupt == 1)
                input.pressed = SCPrimary;
            else
                input.pointer.x += interrupt ? 120. : 18.;
        }
        const bool away = i >= 0 && i < finish;
        sc_tell(c, world);
        if (away)
            sc_make_room(c, seat);
        const auto was = f;
        f = sc_step(c, opt, input);
        assert(f.hotspot.x == input.pointer.x && f.hotspot.y == input.pointer.y);
        assert(f.clip != SCSpin && f.clip != SCPurr);
        if (away) {
            if (f.clip == SCWalk)
                walked = true;
            if (f.clip == SCType) {
                typed = true;
                assert(distance(f.anchor, seat) < 1);
            }
            assert(distance(f.anchor, was.anchor) < 600. / hz);
            if (mode)
                assert(f.marker > .98);
            if (i > hz * 2)
                assert(distance(f.anchor, seat) < 1);
        }
        if (i >= finish) {
            if (f.clip == SCLeft)
                paw = true;
            // Catching up may take a dash. The path never snaps across the screen.
            assert(distance(was.anchor, f.anchor) < 1700. / hz);
        }
    }
    if (!interrupt)
        assert(walked && typed);
    if (interrupt == 1)
        assert(paw);
    assert(distance(f.paws, input.pointer) < 2. && f.marker < .03);
    sc_destroy(c);
}

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; i++) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        for (int mode : {0, 1, 2})
            for (int hz : {30, 60, 120}) {
                for (double size : {48., 108., 132.}) {
                    take(m.get(), mode, size, hz, {24, -92});
                    take(m.get(), mode, size, hz, {-156, 4});
                    take(m.get(), mode, size, hz, {3, 175});
                }
                for (int interrupt : {1, 2})
                    take(m.get(), mode, 108., hz, {-120, -62}, interrupt);
            }
        std::printf("%s  ·  passed 99 typing, click and return takes\n", m->name);
    }
}
