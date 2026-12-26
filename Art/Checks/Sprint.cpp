// Exercise the skeletal sprint with the production models and rendering API.
#include "Sprint.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace shadow;

void samePose(const Pose &a, const Pose &b) {
    for (int i = 0; i < Pose::channels; ++i)
        assert(std::abs(a.values()[i] - b.values()[i]) < 1e-8);
}

void checkPose(const SCModel &m, const Pose &p) {
    const auto &r = m.rig;
    for (int i = 0; i < Pose::channels; ++i)
        assert(std::isfinite(p.values()[i]));
    assert(p.offset.x == 0 && p.offset.y == 0 && p.offset.z >= 0 && p.offset.z < .4);
    assert(length(p.head - p.chest) < .78);
    for (int i = 0; i < 4; ++i)
        assert(p.legs[i].paw.z >= (i < 2 ? .169 : .164) - 1e-6);
    Bones bones{};
    solve(r, p, bones);
    for (const int bone : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1], r.thigh[0], r.thigh[1],
                           r.shin[0], r.shin[1], r.hock[0], r.hock[1]})
        assert(bones[bone].stretch.y < 1.23 && bones[bone].stretch.y > .58);
    V3 prior{};
    for (int i = 0; i < m.tailLength; ++i) {
        const double size = length(p.tail[i] - prior);
        assert(size > .065 && size < .26);
        prior = p.tail[i];
    }
}

void gallop(const SCModel &m) {
    for (double speed : {0., .25, .5, .75, 1.}) {
        assert(sprintElevation(speed) > .8 && sprintElevation(speed) < 1.2);
        samePose(sprintPose(m, 0, speed), sprintPose(m, 1, speed));
        double narrow = 9, longBack = 0, widest = 0;
        int planted[4]{};
        for (int frame = 0; frame < 180; ++frame) {
            const double t = frame / 180.;
            const auto p = sprintPose(m, t, speed);
            samePose(p, sprintPose(m, t - 1., speed));
            checkPose(m, p);
            const auto original = m.at(SCRun, t);
            for (int i = 0; i < 4; ++i) {
                const auto &contact = original.legs[i];
                if (contact.paw.z > (i < 2 ? .169 : .164) + 1e-7)
                    continue;
                assert(length(p.legs[i].paw - contact.paw) < 1e-6);
                assert(length(p.legs[i].toe - contact.toe) < 1e-6);
                ++planted[i];
            }
            narrow = std::min(narrow, p.hip.y - p.chest.y);
            longBack = std::max(longBack, p.hip.y - p.chest.y);
            widest = std::max(widest, p.legs[0].paw.x - p.legs[1].paw.x);
        }
        for (auto count : planted)
            assert(count >= 42);
        assert(longBack - narrow > .44);
        assert(widest > .94 + .22 * speed);
    }
}

void landing(const SCModel &m, int ending) {
    for (int seed = 0; seed < 16; ++seed) {
        const double phase = seed / 16.;
        samePose(sprintFinish(m, ending, 0, phase), sprintPose(m, phase, 0));
        samePose(sprintFinish(m, ending, 1, phase), m.at(SCIdle, 0));
        for (int frame = 0; frame <= 120; ++frame) {
            const double t = frame / 120.;
            // The last step continues while the pet coasts to a stop.
            const double braking = std::min(1., 4 * t);
            const double stride = phase + 1.72 * braking * (1 - .5 * braking);
            checkPose(m, sprintFinish(m, ending, t, stride));
        }
    }
    if (ending == 1) {
        const Pose skid = sprintFinish(m, ending, .39, .82);
        assert(skid.legs[0].paw.x - skid.legs[1].paw.x > 1);
        assert(skid.blink[0] > .6);
    } else if (ending == 2) {
        assert(sprintFinish(m, ending, .314, .33).chest.z < .68);
        assert(sprintFinish(m, ending, .61, .53).blink[1] > .99);
    } else {
        assert(sprintFinish(m, ending, .392, .8).offset.z > .3);
        assert(sprintFinish(m, ending, .587, .1).offset.z == 0);
    }
}

// The preview and the live overlay share the pose clock. Simulate both
// on a display with a negative origin, including the wrap and the turn.
void playback(const SCModel &m, int ending, int hz) {
    auto *c = sc_create(43);
    sc_use_model(c, &m);
    sc_cursor_mode(c, 2);
    SCInput in{};
    in.screen = {-1280, -768, 1280, 768};
    in.scale = 1;
    in.pointer = {-720, -444};
    auto options = sc_defaults();
    in.now = 1;
    sc_step(c, options, in);
    SCErrand leave{};
    leave.kind = SCErrandLeave;
    leave.at = {-812, 120};
    sc_send(c, leave);
    const double duration = ending == 1 ? 1.26 : ending == 2 ? 1.68 : 1.38;
    for (int i = 0; i <= std::ceil((2 + duration) * hz); ++i) {
        const double elapsed = double(i) / hz;
        const double t = std::clamp((elapsed - 2) / duration, 0., 1.);
        const double run = std::min(1., .5 * elapsed);
        const double distance = 3 * run * (.37 + .63 * run);
        const double speed = run * (1 - std::pow(std::clamp((run - .96) * 25, 0., 1.), 2));
        const int finish = t > 0 ? ending : 0;
        const double turn = detail::eased(0, .25, t);
        const double yaw = 3.141592653589793 * (1 - turn) + .23 * turn;
        const double phase = 2 * run * (2.95 + 1.23 * run) + .8 * turn;
        const SCPoint anchor{-812, finish ? -270. : -768 * (distance - std::floor(distance))};
        in.now += 1. / hz;
        sc_sprint_pose(c, phase, speed, anchor, yaw, finish, t);
        const auto frame = sc_step(c, options, in);
        assert(sc_edge_away(c));
        assert(frame.hotspot.x == in.pointer.x && frame.hotspot.y == in.pointer.y);
        SCPortrait actual{}, expected{};
        sc_portrait(c, &actual);
        sc_model_sprint(&m, phase, speed, yaw, options.size, finish, t, &expected);
        assert(actual.boneCount == m.rig.count && actual.boneCount == expected.boneCount);
        assert(std::abs(actual.anchor.x - anchor.x) < .01 && std::abs(actual.anchor.y - anchor.y) < .01);
        assert(std::abs(actual.elevation - expected.elevation) < 1e-6);
        assert(actual.markCount == expected.markCount && actual.markCount <= SCMarkLimit);
        for (int b = 0; b < actual.boneCount; ++b)
            for (int j = 0; j < 12; ++j)
                assert(std::abs(actual.skin[b][j] - expected.skin[b][j]) < 1e-5);
    }
    sc_edge_return(c);
    assert(!sc_edge_away(c));
    sc_destroy(c);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        gallop(*m);
        for (int ending : {1, 2, 3}) {
            landing(*m, ending);
            for (int hz : {30, 60, 120})
                playback(*m, ending, hz);
        }
        std::printf("%s  ·  gallop, three stops and live sprint at 30, 60 and 120 Hz passed\n", m->name);
    }
}
