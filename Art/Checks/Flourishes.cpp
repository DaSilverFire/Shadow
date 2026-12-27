// Rehearse each additive reaction over a moving idle. Check the solved
// skeleton as well as the mask consumed by the desktop foot placement pass.
#include "Flourishes.hpp"
#include "Expressions.hpp"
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
    unsigned previousFree = 0;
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
        const bool pivot = kind == SCFlourishShow;
        const bool jump = kind == SCFlourishHop || kind == SCFlourishCatch;
        assert(p.turn.x == idle.turn.x && p.turn.y == idle.turn.y);
        assert(pivot ? std::abs(p.turn.z) <= 63 : p.turn.z == idle.turn.z);
        assert(p.offset.z >= idle.offset.z && p.offset.z - idle.offset.z < .24);
        assert(jump || p.offset.z == idle.offset.z);
        if (pivot)
            assert(!free || free == 6 || free == 9);
        else if (kind == SCFlourishCatch)
            assert(free <= 3 || free == 15);
        else
            assert(free < 3 || (kind == SCFlourishHop && free == 15));
        assert(p.jaw >= 0 && p.jaw <= 1);
        for (int i = 0; i < Pose::channels; ++i)
            assert(std::isfinite(p.values()[i]));
        for (int i = 0; i < 4; ++i) {
            const auto &leg = p.legs[i];
            assert(leg.paw.z >= idle.legs[i].paw.z - 1e-9);
            if (!pivot && !(free & (1u << i))) {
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
        // Check a support through the *solved* turn. A pad that was
        // already down has to stay at exactly the same place and angle.
        if (pivot) {
            const int pads[] = {r.hand[0], r.hand[1], r.foot[0], r.foot[1]};
            for (int i = 0; i < 4; ++i) {
                const int pad = pads[i];
                if (!(free & (1u << i))) {
                    assert(std::abs(bones[pad].at.z - idle.legs[i].paw.z) < 1e-7);
                    if (n && !(previousFree & (1u << i))) {
                        assert(length(bones[pad].at - before[pad].at) < 1e-7);
                        assert(length(bones[pad].axes.y - before[pad].axes.y) < 1e-7);
                    }
                }
            }
            for (int i : {r.thigh[0], r.thigh[1], r.shin[0], r.shin[1]})
                assert(bones[i].stretch.y < 1.16);
        }
        previousFree = free;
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
            // The overlay now has a second pass for the eyes, ears and jaw.
            // Check every joint in the final skin and independently compare
            // the rest of the body with the original unadorned performance.
            Pose face = p;
            const auto expression = Expression::take(p, m.dog, SCIdle, clock, kind, phase, side);
            expression.perform(face, m);
            Bones complete{};
            solve(r,face,complete);
            expression.finish(r,face,complete);
            float expected[SCBoneLimit][12], body[SCBoneLimit][12];
            skin(r,complete,expected);
            skin(r,bones,body);
            assert(std::abs(portrait.face.pupil)<=1 && portrait.face.glint>=0 && portrait.face.glint<=1);
            assert(portrait.face.jaw>=0 && portrait.face.jaw<=1 && portrait.face.joy>=0 && portrait.face.joy<=1);
            for (int i : {r.head,r.pelvis,r.chest,r.hand[0],r.hand[1],r.foot[0],r.foot[1],r.tail[7]})
                for (int j=0;j<12;++j)
                    assert(std::abs(portrait.skin[i][j]-body[i][j])<1e-5);
            if (!n || n == frames) {
                SCPortrait resting{};
                sc_model_portrait(&m,SCIdle,clock,-.31,108,&resting);
                assert(!portrait.markCount);
                for (int i=0;i<r.count;++i)
                    for(int j=0;j<12;++j)
                        assert(std::abs(portrait.skin[i][j]-resting.skin[i][j])<1e-5);
            }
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

    // Sneeze, inspect and recover. Only the puppy has a second sneeze.
    const Pose inhale = at(SCFlourishSneeze, .344);
    const Pose sneeze = at(SCFlourishSneeze, .454);
    const Pose late = at(SCFlourishSneeze, .675);
    assert(inhale.head.z - sneeze.head.z > .42);
    assert(sneeze.blink[0] > .96 && sneeze.blink[1] > .96 && sneeze.jaw > .8);
    if (m.dog)
        assert(late.blink[0] > .95 && late.blink[1] > .95 && late.jaw > .6);
    else
        assert(late.legs[paw].paw.z > .9 && late.blink[paw] > late.blink[1 - paw]);

    // The cat encloses the fly and lets it escape. The puppy takes
    // the catch with the muzzle, then lands on its forepaws.
    const Pose spring = at(SCFlourishCatch, .407);
    assert(spring.offset.z > .15 && flourishLifted(SCFlourishCatch, .407, side) == 15);
    if (m.dog) {
        assert(at(SCFlourishCatch, .374).jaw > .91 && at(SCFlourishCatch, .47).jaw < .1);
        assert(at(SCFlourishCatch, .611).legs[paw].paw.z < .18);
        assert(at(SCFlourishKiss, .474).jaw > .89 && at(SCFlourishKiss, .704).jaw > .73);
        assert(at(SCFlourishKiss, .474).head.y < m.standing.head.y - .3);
    } else {
        const Pose caught = at(SCFlourishCatch, .458);
        const Pose free = at(SCFlourishCatch, .753);
        assert(length(caught.legs[0].paw - caught.legs[1].paw) < .54);
        assert(length(free.legs[0].paw - free.legs[1].paw) > 1.13);
        const Pose kiss = at(SCFlourishKiss, .482);
        const Pose release = at(SCFlourishKiss, .682);
        assert(kiss.blink[0] > .95 && kiss.blink[1] > .95);
        assert(side * (release.legs[paw].paw.x - kiss.legs[paw].paw.x) > .47);
    }

    const Pose show = at(SCFlourishShow, .542);
    assert(flourishLifted(SCFlourishShow, .542, side) == 0);
    if (m.dog) {
        assert(show.face.x < -39 && show.jaw > .68);
        assert(show.chest.z - show.hip.z > .28);
    } else {
        assert(side * show.turn.z > 60 && show.back.z > .3);
        assert(show.hip.z > m.standing.hip.z + .08);
    }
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
        double progress = 0;
        assert(sc_motion_progress(engine, &progress) == kind && progress > 0 && progress < .43);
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
    for (int i : {int(SCFlourishNone), int(SCBrakeFinish), int(SCSlideFinish), int(SCBounceFinish)}) {
        assert(flourishSeconds(i) == 0 && sc_flourish_seconds(i) == 0);
        assert(flourishLifted(i, .4, 1) == 0);
    }
    for (int kind : {SCFlourishPeek, SCFlourishHook, SCFlourishWave, SCFlourishHop, SCFlourishSnuggle,
                     SCFlourishPlay, SCFlourishSneeze, SCFlourishCatch, SCFlourishKiss, SCFlourishShow})
        for (int hz : {30, 60, 120}) {
            checkInterruption(m, kind, hz);
            for (double side : {-1., -.37, 0., .42, 1.})
                checkPose(m, kind, side, hz);
        }
    if (m.species == SCSpeciesDog || m.species == SCSpeciesCat)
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
        std::printf("%s  ·  ten flourishes, planted paws, grounded pivot and click interruption passed\n", m->name);
    }
}
