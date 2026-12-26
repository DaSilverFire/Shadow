// Exercise the files the two renderers open. This needs no GUI or window access.
#include "Acting.hpp"
#include "Balloon.hpp"
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace shadow;

struct Take {
    SCCompanion *cat = sc_create(1234);
    SCInput input{};
    SCOutput frame{};
    SCPortrait picture{};
    SCOptions options = sc_defaults();

    explicit Take(const SCModel *model) {
        sc_use_model(cat, model);
        sc_cursor_mode(cat, 2);
        input.scale = 1;
        input.screen = {-3000, -1100, 12000, 3000};
        input.pointer = {450, 300};
        options.idleDelay = 9;
    }
    ~Take() { sc_destroy(cat); }
    void tick(double dt = 1. / 60., double pace = 0) {
        input.now += dt;
        input.pointer.x += pace * dt;
        frame = sc_step(cat, options, input);
        sc_portrait(cat, &picture);
        assert(frame.hotspot.x == input.pointer.x && frame.hotspot.y == input.pointer.y);
        assert(picture.boneCount == 48 && picture.markCount <= SCMarkLimit);
        for (int i = 0; i < picture.boneCount; ++i)
            for (float component : picture.skin[i])
                assert(std::isfinite(component));
        input.pressed = 0;
    }
    void wait(int frames) {
        while (frames--)
            tick();
    }
    bool burst() const {
        if (!picture.impactAlpha) return false;
        assert(picture.impactAge >= 0 && picture.impactAge < .436 && picture.impactAlpha <= 1);
        if (picture.impactAlpha <= .01) return false;
        int puffs = 0;
        for (int i = 0; i < picture.markCount; ++i) {
            const auto &sign = picture.marks[i];
            puffs += sign.kind == SCMarkPuff;
            assert(std::abs(sign.at.y) < picture.span);
            assert(sign.alpha > 0 && sign.alpha <= 1 && sign.size > 0);
        }
        assert(puffs == 7);
        return true;
    }
};

// The worst projection across *all* headings is at most the horizontal radius
// away from the centre, plus the elevation component in the vertical direction.
static double clearance(const SCMesh &mesh, const SCPortrait &p) {
    double spare = 10;
    for (int i = 0; i < mesh.vertexCount; ++i) {
        const auto &v = mesh.vertices[i];
        V3 point{};
        for (int j = 0; j < 4 && v.weights[j]; ++j) {
            const auto m = p.skin[v.bones[j]];
            const auto row = [&](int k) {
                return double(m[k] * v.position[0] + m[k + 1] * v.position[1] +
                              m[k + 2] * v.position[2] + m[k + 3]);
            };
            point = point + V3{row(0), row(4), row(8)} * (v.weights[j] / 255.);
        }
        const double r = std::sqrt(point.x * point.x + point.y * point.y);
        const double h = point.z * upright;
        spare = std::min({spare, 2.38 - r, 4.76 * sc_pivot_y() - h - r * depth,
                          4.76 * (1 - sc_pivot_y()) + h - r * depth});
    }
    return spare;
}

static void perform(const SCModel &model, double pace, double speed, int hz) {
    Take cat(&model), plain(&model);
    cat.options.speed = plain.options.speed = speed;
    const double dt = 1. / hz;
    bool seen = false;
    int bursts = 0, absent = 0;
    double border = 10;
    float round = 0;
    for (int i = -hz; i <= (Balloon::duration + .2) / (speed * dt); ++i) {
        if (i == 0)
            sc_pop(cat.cat);
        cat.tick(dt, pace);
        plain.tick(dt, pace);
        if (i < 0)
            continue;
        round = std::max(round, cat.picture.face.articulation);
        assert(distance(cat.frame.anchor, plain.frame.anchor) < .001);
        if (cat.burst()) {
            if (!seen)
                ++bursts;
            assert(cat.frame.marker == 1 && !cat.frame.breath && cat.frame.nextTick <= 1. / 60.);
        }
        seen = cat.burst();
        if (std::abs(cat.picture.skin[0][0]) < .0001) {
            ++absent;
            assert(seen);
        }
        if (speed == 1 && i * dt < Balloon::duration)
            border = std::min(border, clearance(model.mesh, cat.picture));
    }
    const double hold = (Balloon::back - Balloon::burst - .012) * hz / speed;
    assert(bursts == 1 && std::abs(absent - hold) <= 1.1);
    assert(round > .93 && cat.picture.face.articulation == plain.picture.face.articulation);
    assert(border >= 0);
    assert(!cat.picture.markCount);
    assert(!std::memcmp(cat.picture.skin, plain.picture.skin, sizeof cat.picture.skin));
}

static void priorities(const SCModel &m) {
    Take click(&m);
    click.wait(36);
    click.input.pressed = SCPrimary;
    sc_pop(click.cat);
    click.tick();
    assert(click.frame.clip == SCLeft);
    bool burst = false;
    for (int i = 0; i < 84; ++i) {
        click.tick();
        if (click.frame.clip == SCLeft)
            assert(!click.burst());
        burst |= click.burst();
    }
    assert(burst);

    Take interrupt(&m);
    interrupt.wait(34);
    sc_pop(interrupt.cat);
    interrupt.wait(int(60 * (Balloon::burst + .095)));
    assert(interrupt.burst());
    interrupt.input.pressed = SCSecondary;
    interrupt.tick();
    assert(interrupt.frame.clip == SCRight);
    interrupt.wait(6);
    assert(!interrupt.burst() && interrupt.picture.skin[0][0] > .9);

    Take asleep(&m);
    asleep.options.idleDelay = .5;
    sc_request(asleep.cat, SCSleep);
    asleep.wait(180);
    assert(asleep.frame.clip == SCSleep);
    sc_pop(asleep.cat);
    burst = false;
    for (int i = 0; i < 95; ++i) {
        asleep.tick();
        burst |= asleep.burst();
    }
    assert(burst);

    Take guarded(&m);
    sc_tell(guarded.cat, {0, 0, 0, 0});
    sc_pop(guarded.cat);
    for (int i = 0; i < 90; ++i) {
        guarded.tick();
        assert(!guarded.burst());
    }
    sc_tell(guarded.cat, {1, 0, 0, 0});
    sc_send(guarded.cat, {SCErrandLeave, {-4200, 0}, {}, {}, 0});
    sc_pop(guarded.cat);
    for (int i = 0; i < 90; ++i) {
        guarded.tick();
        assert(!guarded.burst());
    }

    Take drag(&m);
    drag.wait(30);
    drag.input.held = SCPrimary;
    for (int i = 0; i < 90; ++i) {
        if (i == 16)
            sc_pop(drag.cat);
        drag.tick(1. / 60., 160.);
        assert(!drag.burst());
    }
    assert(drag.frame.holding == SCHoldNote);
}

static void corners(const SCModel &m) {
    for (double scale : {1., 1.5, 2.}) {
        for (SCPoint point : {SCPoint{-2048, -350}, SCPoint{-1, 849}}) {
            Take c(&m);
            c.input.screen = {-2048, -350, 2048, 1200};
            c.input.pointer = point;
            c.input.scale = scale;
            c.wait(90);
            sc_pop(c.cat);
            for (int f = 0; f < 90; ++f) {
                const auto previous = c.frame.anchor;
                c.tick();
                assert(distance(previous, c.frame.anchor) < 6 * scale);
                if (c.burst())
                    assert(c.frame.marker == 1);
            }
        }
    }
}

static void lottery() {
    CloseChance die{28492};
    int won = 0;
    for (int i = 0; i < 100000; ++i) {
        const double t = 100. * i;
        const bool play = die.offer(t);
        won += play;
        const auto after = die.die;
        assert(!die.offer(t + .01) && !die.offer(t + .6) && !die.offer(t + 1.35));
        if (play)
            assert(!die.offer(t + 45.));
        assert(die.die == after);
    }
    assert(std::abs(won - 100000. / CloseChance::odds) < 240);
    std::printf("%d wins from 100000 separate close batches\n", won);
}
int main(int argc, char **argv) {
    assert(argc > 1);
    lottery();
    for (int i = 1; i < argc; ++i) {
        auto model = SCModel::open(argv[i]);
        assert(model);
        std::printf("Checking %s\n", model->name);
        std::fflush(stdout);
        for (double pace : {0., 117., 420., 940.})
            perform(*model, pace, 1., 60);
        perform(*model, 0., .5, 30);
        perform(*model, 0., 2., 120);
        priorities(*model);
        corners(*model);
    }
    std::puts("All takes passed.");
}
