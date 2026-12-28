// Species-specific acting on the shared ten greeting clocks. Include original
// cats and dogs in the argument list to verify that no gestures leak across.
#include "Flourishes.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace shadow;

constexpr int kinds[] = {SCFlourishPeek,    SCFlourishHook, SCFlourishWave,   SCFlourishHop,
                         SCFlourishSnuggle, SCFlourishPlay, SCFlourishSneeze, SCFlourishCatch,
                         SCFlourishKiss,    SCFlourishShow};

void beats(const SCModel &m, double side) {
    const bool fox = m.species == SCSpeciesFox;
    const int lead = side < 0 ? 1 : 0;
    const auto at = [&](int kind, double t) {
        auto p = m.standing;
        flourish(p, m, kind, t, side);
        return p;
    };
    // The two edge poses keep the reveal and the wrist clear of the lip.
    assert(side * at(SCFlourishPeek, .135).gaze.x > .65);
    assert(side * at(SCFlourishPeek, .364).head.x > .4);
    assert(at(SCFlourishHook, .305).legs[lead].paw.z > at(SCFlourishHook, .393).legs[lead].paw.z + .14);
    assert(side * at(SCFlourishHook, .624).legs[lead].paw.x > .95);
    assert(at(SCFlourishHook, .393).legs[lead].toe.x > 30);

    const auto wave = at(SCFlourishWave, .394);
    assert(wave.legs[lead].paw.z > 1.24 && wave.legs[lead].toe.x < -66);
    const auto first = at(SCFlourishHop, .335);
    const auto next = at(SCFlourishHop, .666);
    assert(first.offset.z > .16 && next.offset.z > .1);
    assert(first.haunchTwist * next.haunchTwist < 0 && at(SCFlourishHop, .523).offset.z == 0);
    assert(at(SCFlourishPlay, .482).legs[lead].paw.z > .39);
    assert(at(SCFlourishPlay, .658).legs[1 - lead].paw.z > .39);
    const auto sneeze = at(SCFlourishSneeze, .452);
    const auto later = at(SCFlourishSneeze, .671);
    assert(at(SCFlourishSneeze, .343).head.z - sneeze.head.z > .42);
    if (forest::active(m) || river::active(m) || grove::active(m)) {
        const bool panda = m.species == SCSpeciesRedPanda;
        assert(sneeze.blink[0] > .96 && sneeze.blink[1] > .96 && sneeze.jaw > .61);
        assert(later.blink[0] > .91 && later.legs[lead].paw.z > .62);
        const auto glint = at(SCFlourishCatch, .407);
        const auto turn = at(SCFlourishShow, .56);
        assert(glint.offset.z > .15);
        assert(turn.turn.z * side > 36 && !flourishLifted(SCFlourishShow, .56, side));
        assert(at(SCFlourishKiss, .46).blink[0] > .98);
        if (panda) {
            assert(glint.legs[0].paw.z > 1.7 && glint.legs[1].paw.z > 1.7);
            assert(glint.legs[0].toe.x < -80 && glint.legs[1].toe.x < -80);
            const int tip = m.tailLength - 1;
            assert(at(SCFlourishSnuggle, .47).tail[tip].y < -.25);
            assert(turn.tail[tip].z > m.standing.tail[tip].z + .57);
        } else {
            assert(length(glint.legs[0].paw - glint.legs[1].paw) < .54);
            const auto out = at(SCFlourishCatch, .75);
            assert(length(out.legs[0].paw - out.legs[1].paw) > 1.18);
            const auto kiss = at(SCFlourishKiss, .469), send = at(SCFlourishKiss, .7);
            assert(side * (send.legs[lead].paw.x - kiss.legs[lead].paw.x) > .47);
        }
        return;
    }
    assert(sneeze.blink[0] > .96 && sneeze.blink[1] > .96 && sneeze.jaw > .8);
    assert(at(SCFlourishCatch, .407).offset.z > .15);
    const auto show = at(SCFlourishShow, .55);
    assert(side * show.turn.z > 40 && !flourishLifted(SCFlourishShow, .55, side));
    if (fox) {
        const int tip = m.tailLength - 1;
        assert(at(SCFlourishWave, .47).tail[tip].z > m.standing.tail[tip].z + .55);
        assert(side * at(SCFlourishSnuggle, .29).face.y > 20 &&
               side * at(SCFlourishSnuggle, .61).face.y < -20);
        assert(later.blink[0] > .95 && later.jaw > .6);
        assert(at(SCFlourishCatch, .37).jaw > .94 && at(SCFlourishCatch, .47).jaw < .1);
        const auto kiss = at(SCFlourishKiss, .459);
        assert(kiss.head.y < m.standing.head.y - .3 && kiss.jaw < .1);
        assert(at(SCFlourishShow, .381).jaw > .8 && at(SCFlourishShow, .46).jaw < .2 && show.jaw > .65);
    } else {
        const auto lean = at(SCFlourishSnuggle, .46);
        assert(lean.blink[0] == 1 && lean.blink[1] == 1 && side * lean.head.x > .33);
        assert(later.legs[lead].paw.z > .94 && later.jaw == 0);
        const auto catchIt = at(SCFlourishCatch, .451), release = at(SCFlourishCatch, .757);
        assert(length(catchIt.legs[0].paw - catchIt.legs[1].paw) < .54);
        assert(length(release.legs[0].paw - release.legs[1].paw) > 1.13);
        const auto near = at(SCFlourishKiss, .482), away = at(SCFlourishKiss, .682);
        assert(near.blink[0] > .95 && near.blink[1] > .95);
        assert(side * (away.legs[lead].paw.x - near.legs[lead].paw.x) > .47);
        assert(length(show.ears[lead] - at(SCFlourishShow, .381).ears[lead]) > 15);
    }
}

void sample(const SCModel &m, int kind, int hz, double side) {
    const int frames = int(std::round(hz * flourishSeconds(kind)));
    const auto &r = m.rig;
    const int feet[] = {r.hand[0], r.hand[1], r.foot[0], r.foot[1]};
    Bones last{};
    unsigned previous = 0;
    for (int k = 0; k <= frames; ++k) {
        const double t = double(k) / frames;
        const double idle =
            std::fmod(.419 + .157 * side + t * flourishSeconds(kind) / m.clips[SCIdle].seconds, 1.);
        const auto base = m.at(SCIdle, idle);
        auto p = base;
        flourish(p, m, kind, t, side);
        const auto free = flourishLifted(kind, t, side);
        if (!k || k == frames) {
            assert(!free);
            assert(std::equal(p.values(), p.values() + Pose::channels, base.values()));
        }
        assert(p.offset.x == base.offset.x && p.offset.y == base.offset.y);
        assert(p.offset.z >= 0 && p.offset.z < .24);
        assert(length(p.head - p.chest) < .78 && length(p.legs[0].paw - p.legs[1].paw) > .42);
        Bones b{};
        solve(r, p, b);
        for (int arm : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1]})
            assert(b[arm].stretch.y > .69 && b[arm].stretch.y < 1.15);
        for (int i = 0; i < 4; ++i) {
            const auto &pad = b[feet[i]];
            assert(pad.at.z >= base.legs[i].paw.z - 1e-7);
            if (!(free & (1u << i)) && k && !(previous & (1u << i))) {
                assert(length(pad.at - last[feet[i]].at) < 1e-7);
                assert(length(pad.axes.y - last[feet[i]].axes.y) < 1e-7);
            }
        }
        V3 prior{}, neutral{};
        for (int j = 0; j < tailJoints; ++j) {
            assert(std::abs(length(p.tail[j] - prior) - length(base.tail[j] - neutral)) < 1e-7);
            prior = p.tail[j];
            neutral = base.tail[j];
        }
        previous = free;
        last = b;
    }
}

void check(const SCModel &m) {
    const bool wild = grove::active(m) || river::active(m) || forest::active(m) || m.species == SCSpeciesFox || m.species == SCSpeciesRabbit;
    const auto ignore = [&](int kind, double t, double side) {
        auto p = m.standing;
        assert(!wildGreeting(p, m, kind, t, side));
        assert(std::equal(p.values(), p.values() + Pose::channels, m.standing.values()));
    };
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (int kind : {-1, 0, 7, 8, 9, 14, 18, 22, 30, 77})
        ignore(kind, .45, -1);
    for (int kind : kinds) {
        ignore(kind, nan, 1);
        ignore(kind, .37, nan);
        if (!wild) {
            ignore(kind, .46, 1);
            continue;
        }
        for (double side : {-1., -.4, 0., .42, 1.})
            for (int hz : {30, 60, 120})
                sample(m, kind, hz, side);
    }
    if (wild) {
        beats(m, -1);
        beats(m, 1);
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        check(*m);
        std::printf("%s · gesture acting and species isolation passed\n", m->name);
    }
}
