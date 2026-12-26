// Rehearse each additive reaction over a moving idle. Check the solved
// skeleton as well as the mask consumed by the desktop foot placement pass.
#include "Flourishes.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace shadow;

void checkPose(const SCModel &m, int kind, double side, int hz) {
    const double seconds = flourishSeconds(kind);
    assert(seconds > 0 && seconds < 3);
    const int frames = int(std::round(hz * seconds));
    const int lead = side < 0 ? ForeRight : ForeLeft;
    const auto &r = m.rig;
    Bones before{};
    for (int n = 0; n <= frames; ++n) {
        const double phase = double(n) / frames;
        const double clock = std::fmod(.5 + side * .19 + hz * .003 + phase * seconds / m.clips[SCIdle].seconds, 1.);
        const Pose idle = m.at(SCIdle, clock);
        Pose p = idle;
        flourish(p, m, kind, phase, side);
        const unsigned free = flourishLifted(kind, phase, side);
        if (!n || n == frames) {
            assert(!free);
            assert(std::equal(p.values(), p.values() + Pose::channels, idle.values()));
        }
        assert(p.offset.x == idle.offset.x && p.offset.y == idle.offset.y);
        assert(length(p.turn - idle.turn) == 0);
        assert(p.offset.z >= idle.offset.z && p.offset.z - idle.offset.z < .24);
        assert(kind == SCFlourishHop || p.offset.z == idle.offset.z);
        assert(free < 16 && (free < 3 || (kind == SCFlourishHop && free == 15)));
        assert(p.jaw >= 0 && p.jaw <= 1);
        for (int i = 0; i < Pose::channels; ++i)
            assert(std::isfinite(p.values()[i]));
        for (int i = 0; i < 4; ++i) {
            const auto &leg = p.legs[i];
            assert(leg.paw.z >= idle.legs[i].paw.z - 1e-9);
            if (!(free & (1u << i))) {
                assert(length(leg.paw - idle.legs[i].paw) == 0);
                assert(length(leg.toe - idle.legs[i].toe) == 0);
            }
            if (i < 2) {
                assert(p.blink[i] >= 0 && p.blink[i] <= 1);
                assert(length(leg.root - p.chest) < .46);
                if (kind == SCFlourishHook || kind == SCFlourishWave)
                    assert(i == lead || !(free & (1u << i)));
            }
        }
        assert(length(p.legs[0].paw - p.legs[1].paw) > .42);
        assert(length(p.head - p.chest) < .78);
        V3 from{}, rest{};
        for (int i = 0; i < tailJoints; ++i) {
            assert(std::abs(length(p.tail[i] - from) - length(idle.tail[i] - rest)) < 1e-7);
            from = p.tail[i];
            rest = idle.tail[i];
        }
        Bones bones{};
        solve(r, p, bones);
        for (int i : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1]})
            assert(bones[i].stretch.y > .69 && bones[i].stretch.y < 1.15);
        for (int i : {r.head, r.chest, r.pelvis, r.hand[0], r.hand[1], r.foot[0], r.foot[1]}) {
            assert(bones[i].at.z > .14);
            if (n)
                assert(length(bones[i].at - before[i].at) < 17. * seconds / frames);
        }
        if (n % (hz / 10) == 0 || n == frames) {
            SCPortrait portrait{};
            sc_model_flourish(&m, kind, phase, side, clock, -.31, 108, &portrait);
            assert(portrait.boneCount == r.count);
            float expected[SCBoneLimit][12];
            skin(r, bones, expected);
            for (int i = 0; i < r.count; ++i)
                for (int j = 0; j < 12; ++j)
                    assert(std::abs(portrait.skin[i][j] - expected[i][j]) < 1e-5);
        }
        before = bones;
    }
}

void checkBeats(const SCModel &m, double side) {
    const int paw = side > 0 ? ForeLeft : ForeRight;
    const auto at = [&](int kind, double phase) {
        Pose p = m.standing;
        flourish(p, m, kind, phase, side);
        return p;
    };
    // The eye leads the reveal. The paw clears the lip, then curls
    // over it. A wave turns its pads to face the viewer.
    assert(side * at(SCFlourishPeek, .135).gaze.x > .65);
    assert(side * at(SCFlourishPeek, .36).head.x > .4);
    assert(at(SCFlourishHook, .305).legs[paw].paw.z > at(SCFlourishHook, .393).legs[paw].paw.z + .14);
    assert(side * at(SCFlourishHook, .624).legs[paw].paw.x > .95);
    assert(at(SCFlourishHook, .393).legs[paw].toe.x > 30);
    assert(at(SCFlourishWave, .394).legs[paw].paw.z > 1.24);
    assert(at(SCFlourishWave, .394).legs[paw].toe.x < -66);
    // Two impacts, never a drift of the pointer or the resting feet.
    assert(at(SCFlourishHop, .135).chest.z < m.standing.chest.z - .19);
    assert(at(SCFlourishHop, .335).offset.z > .16);
    assert(at(SCFlourishHop, .523).offset.z == 0);
    assert((at(SCFlourishHop, .666).offset.z > .13) == m.dog);
    assert(at(SCFlourishHop, .805).offset.z == 0);
    if (m.dog) {
        assert(side * at(SCFlourishSnuggle, .30).face.y > 20 && side * at(SCFlourishSnuggle, .61).face.y < -20);
        assert(at(SCFlourishSnuggle, .66).jaw > .52);
        assert(at(SCFlourishPlay, .51).hip.z - at(SCFlourishPlay, .51).chest.z > .26);
    } else {
        for (double t : {.32, .46, .58})
            assert(at(SCFlourishSnuggle, t).blink[0] == 1 && at(SCFlourishSnuggle, t).blink[1] == 1);
        assert(side * at(SCFlourishSnuggle, .46).head.x > .33);
        assert(at(SCFlourishSnuggle, .59).face.x < -17);
        assert(std::abs(at(SCFlourishPlay, .39).hip.x - at(SCFlourishPlay, .59).hip.x) > .24);
    }
    assert(flourishLifted(SCFlourishPlay, .482, side) == (1u << paw));
    assert(flourishLifted(SCFlourishPlay, .658, side) == (1u << (1 - paw)));
}

void checkInterruption(const SCModel &m, int kind, int hz) {
    SCCompanion *engine = sc_create(41);
    sc_use_model(engine, &m);
    sc_cursor_mode(engine, 2);
    auto options = sc_defaults();
    options.idleDelay = 15;
    SCInput input{};
    input.scale = 1;
    input.screen = {-1440, 0, 1440, 900};
    input.pointer = {-517, 332};
    const auto step = [&] {
        input.now += 1. / hz;
        const auto frame = sc_step(engine, options, input);
        input.pressed = 0;
        assert(frame.hotspot.x == input.pointer.x && frame.hotspot.y == input.pointer.y);
        return frame;
    };
    for (int i = 0; i < hz; ++i)
        step();
    const double seconds = sc_flourish_seconds(kind);
    assert(seconds == flourishSeconds(kind));
    sc_flourish(engine, kind, -1);
    for (int i = 0; i < int(.41 * seconds * hz); ++i) {
        step();
        assert(sc_flourish_active(engine) == kind);
    }
    input.pressed = SCPrimary;
    const auto strike = step();
    assert(sc_flourish_active(engine) == SCFlourishNone && strike.clip == SCLeft);
    bool landed = false;
    for (int i = 0; i < hz; ++i) {
        const auto frame = step();
        for (const auto &ring : frame.rings)
            landed |= ring.age >= 0;
        assert(sc_flourish_active(engine) == SCFlourishNone);
    }
    assert(landed);
    sc_destroy(engine);
}

void checkModel(const SCModel &m) {
    for (int kind = SCFlourishPeek; kind <= SCFlourishPlay; ++kind)
        for (int hz : {30, 60, 120}) {
            checkInterruption(m, kind, hz);
            for (double side : {-1., -.37, 0., .42, 1.})
                checkPose(m, kind, side, hz);
        }
    for (double side : {-1., 1.})
        checkBeats(m, side);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        checkModel(*m);
        std::printf("%s  ·  six flourishes, both directions, planted paws and click interruption passed\n", m->name);
    }
}
