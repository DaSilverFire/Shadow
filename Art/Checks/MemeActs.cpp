// Verify wearables against the production standing animation, solver
// and live input priority rules. Run with the bundled .cat files.
#include "Expressions.hpp"
#include "MemeActs.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {
using namespace shadow;

bool same(const Pose &a, const Pose &b) {
    return std::equal(a.values(), a.values() + Pose::channels, b.values());
}

void checkMotion(const SCModel &m, int kind, int hz, double side) {
    const auto &r = m.rig;
    const double seconds = memeSeconds(kind);
    assert(seconds > 1 && seconds < 3 && seconds == sc_flourish_seconds(kind));
    const int frames = int(std::lround(hz * seconds));
    Bones last{};
    for (int frame = 0; frame <= frames; ++frame) {
        const double t = double(frame) / frames;
        const double clock = std::fmod(.426 + side * .24 + hz * .003 + t * seconds / m.clips[SCIdle].seconds, 1.);
        const auto idle = m.at(SCIdle, clock);
        Pose p = idle;
        memeAct(p, m, kind, t, side);
        const unsigned free = memeLifted(kind, t, side);
        if (!frame || frame == frames)
            assert(!free && same(idle, p));
        for (int i = 0; i < Pose::channels; ++i)
            assert(std::isfinite(p.values()[i]));
        assert(p.offset.x == idle.offset.x && p.offset.y == idle.offset.y);
        assert(length(p.turn - idle.turn) == 0);
        assert(p.offset.z >= 0 && p.offset.z < .35);
        assert(free < 16 && (p.offset.z == idle.offset.z || free == 15));
        assert(p.jaw >= 0 && p.jaw <= 1);
        assert(length(p.head - p.chest) < .78);
        assert(length(p.legs[0].paw - p.legs[1].paw) > .42);
        for (int i = 0; i < 4; ++i) {
            const auto &leg = p.legs[i];
            assert(leg.paw.z >= idle.legs[i].paw.z - 1e-8);
            if (!(free & (1u << i))) {
                assert(length(leg.paw - idle.legs[i].paw) == 0.);
                assert(length(leg.toe - idle.legs[i].toe) == 0.);
            }
            if (i < 2)
                assert(p.blink[i] >= 0 && p.blink[i] <= 1);
        }

        V3 a{}, b{};
        for (int i = 0; i < tailJoints; ++i) {
            assert(std::abs(length(p.tail[i] - a) - length(idle.tail[i] - b)) < 1e-7);
            a = p.tail[i];
            b = idle.tail[i];
        }
        const auto face = Expression::take(p, m.dog, SCIdle, clock, kind, t, side);
        face.perform(p, m);
        Bones solved{};
        solve(r, p, solved);
        face.finish(r, p, solved);
        for (int k : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1], r.thigh[0], r.thigh[1], r.shin[0], r.shin[1]})
            assert(solved[k].stretch.y > .60 && solved[k].stretch.y < 1.19);
        for (int k : {r.head, r.chest, r.pelvis, r.hand[0], r.hand[1], r.foot[0], r.foot[1]}) {
            assert(solved[k].at.z > .14);
            if (frame)
                assert(length(solved[k].at - last[k].at) < 16. * seconds / frames);
        }
        last = solved;
        if (frame % (hz / 10) == 0 || frame == frames) {
            SCPortrait portrait{};
            sc_model_flourish(&m, kind, t, side, clock, -.42, 108, &portrait);
            assert(portrait.boneCount == r.count && portrait.markCount <= SCMarkLimit);
            if (frame && frame != frames) {
                assert(portrait.reaction == kind);
                assert(std::abs(portrait.reactionPhase - t) < 1e-6);
            }
            float expected[SCBoneLimit][12];
            skin(r, solved, expected);
            for (int i = 0; i < r.count; ++i)
                for (int j = 0; j < 12; ++j)
                    assert(std::abs(portrait.skin[i][j] - expected[i][j]) < 1e-5);
        }
    }
}

void keyboard(const SCModel &m) {
    // The surface is .14 above the floor. Both palms touch down on
    // the last note. X is positive on the animal's left.
    constexpr double strikes[] = {.285, -.405, .529, -.279, .392, -.532, .277, -.391, .459, -.459};
    for (int i = 0; i < 10; ++i) {
        const int hand = i % 2;
        const double t = i < 8 ? .188 + .082 * i : .846;
        Pose p = m.standing;
        memeAct(p, m, SCFlourishKeys, t, -1);
        const V3 target{strikes[i], -.977, .309};
        assert(length(p.legs[hand].paw - target) < .00001);
        assert(length(p.legs[hand].toe) < .00001);
        assert(memeKey(hand, t) == 1);
        if (i < 8) {
            assert(memeKey(1 - hand, t) == 0);
            assert(p.legs[1 - hand].paw.z > .4);
        }
    }
}

void beats(const SCModel &m, double side) {
    const int paw = side < 0 ? ForeRight : ForeLeft;
    const auto at = [&](int kind, double t) {
        Pose p = m.standing;
        memeAct(p, m, kind, t, side);
        return p;
    };
    if (m.dog) {
        const auto rise = at(SCFlourishGeeble, .46);
        assert(rise.offset.z > .18 && rise.legs[2].paw.z > .24);
        assert(at(SCFlourishGeeble, .757).blink[paw] > .8);
        assert(at(SCFlourishWow, .16).gaze.x * side > 1.2);
        assert(at(SCFlourishWow, .49).face.y * side > 24);
        assert(at(SCFlourishWow, .763).jaw > .59);
        const auto offer = at(SCFlourishFetch, .47), guard = at(SCFlourishFetch, .23);
        const auto away = at(SCFlourishFetch, .62);
        assert(guard.hip.z - guard.chest.z > .19);
        assert(away.head.y - offer.head.y > .35 && side * away.face.z > 24);
        assert(at(SCFlourishSnoop, .522).head.y < m.standing.head.y - .31);
        assert(at(SCFlourishSnoop, .8).face.x < -17);
    } else {
        const auto ping = at(SCFlourishGnarp, .105), echo = at(SCFlourishGnarp, .191);
        assert(length(ping.ears[paw] - echo.ears[paw]) > 25);
        assert(at(SCFlourishGnarp, .416).offset.z > .18);
        assert(at(SCFlourishGnarp, .777).blink[paw] > .87);
        keyboard(m);
        assert(at(SCFlourishBanana, .36).jaw > .68);
        const auto wipe = at(SCFlourishBanana, .684);
        assert(wipe.legs[paw].paw.z > .97 && wipe.blink[paw] > .9);
        const auto tucked = at(SCFlourishToast, .312);
        assert(tucked.head.z < m.standing.head.z - .351);
        for (int i : {ForeLeft, ForeRight}) {
            assert(tucked.legs[i].paw.y > -.34);
            assert(tucked.legs[i].paw.z == m.standing.legs[i].paw.z);
        }
        assert(at(SCFlourishToast, .504).offset.z > .3);
        assert(at(SCFlourishToast, .685).offset.z == 0);
        assert(at(SCFlourishToast, .783).offset.z > .062);
    }
}

void interrupt(const SCModel &m, int kind, bool valid) {
    auto *c = sc_create(43);
    sc_use_model(c, &m);
    sc_cursor_mode(c, 2);
    auto opt = sc_defaults();
    opt.idleDelay = 15;
    SCInput in{};
    in.screen = {-1440, -900, 1440, 900};
    in.pointer = {-749, -531};
    in.scale = 1;
    const auto step = [&] {
        in.now += 1. / 60;
        const auto frame = sc_step(c, opt, in);
        in.pressed = 0;
        assert(frame.hotspot.x == in.pointer.x && frame.hotspot.y == in.pointer.y);
        return frame;
    };
    for (int i = 0; i < 40; ++i)
        step();
    sc_flourish(c, kind, -1);
    for (int i = 0; i < int(memeSeconds(kind) * .47 * 60); ++i) {
        step();
        assert(sc_flourish_active(c) == (valid ? kind : 0));
    }
    in.pressed = SCPrimary;
    const auto tap = step();
    assert(sc_flourish_active(c) == 0 && tap.clip == SCLeft);
    bool hit = false;
    for (int i = 0; i < 50; ++i) {
        const auto f = step();
        for (const auto &ring : f.rings)
            hit |= ring.age >= 0;
    }
    assert(hit);
    sc_destroy(c);
}

void check(const SCModel &m) {
    const Pose base = m.at(SCIdle, .33);
    const auto unchanged = [&](int kind, double t, double side) {
        auto p = base;
        memeAct(p, m, kind, t, side);
        assert(same(p, base));
    };
    const double invalid = std::numeric_limits<double>::quiet_NaN();
    for (int k : {-1, 0, 6, 8, 13, int(SCFlourishCount), 1000}) {
        assert(memeSeconds(k) == 0 && memeLifted(k, .37, 1) == 0);
        unchanged(k, .37, 1);
    }
    for (int kind = SCFlourishGnarp; kind < SCFlourishCount; ++kind) {
        unchanged(kind, invalid, 1);
        unchanged(kind, .4, invalid);
        const bool valid = sc_meme_species(kind) == int(m.species);
        interrupt(m, kind, valid);
        if (!valid) {
            unchanged(kind, .43, 1);
            continue;
        }
        if (const auto act=encore(kind)) {
            // The new acts deliberately touch the palms or leave the
            // ground. Verify that the wearable path uses exactly the
            // performance validated by RoamActs and RoamEncore.
            assert(memeSeconds(kind)==sc_roam_meme_seconds(act));
            for (double side : {-1.,1.}) {
                int marks=0;
                for (int j=0; j<=240; ++j) {
                    const double t=j/240., clock=.058+.602*t;
                    Pose a=m.at(SCIdle,clock), b=a;
                    roamAct(a,m,act,t,side);
                    memeAct(b,m,kind,t,side);
                    assert(same(a,b));
                    SCPortrait p{};
                    sc_model_flourish(&m,kind,t,side,clock,0,108,&p);
                    assert(p.boneCount==48);
                    marks+=p.markCount;
                    if (j>0 && j<240) assert(p.reaction==kind);
                }
                assert(marks>0);
            }
            continue;
        }
        for (int hz : {30, 60, 120})
            for (double side : {-1., 0., 1.})
                checkMotion(m, kind, hz, side);
    }
    if (m.species == SCSpeciesDog || m.species == SCSpeciesCat) {
        beats(m, -1.);
        beats(m, 1.);
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        check(*m);
        std::printf("%s  ·  wearables, species isolation and click interruptions passed\n", m->name);
    }
}
