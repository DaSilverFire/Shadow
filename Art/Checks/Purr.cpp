// Standalone check for the non-turning purr. All distances are in rig
// units. Use the same pose and expression pipeline as the live portrait.
#include "Expressions.hpp"
#include "Purr.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace shadow;
constexpr double tau = 6.283185307179586;

bool identical(const Pose &a, const Pose &b) {
    return std::equal(a.values(), a.values() + Pose::channels, b.values());
}

void checkCycle(const SCModel &m, int rate, unsigned stroke, int path) {
    const auto &r = m.rig;
    const int count = int(std::lround(m.clips[SCPurr].seconds * rate));
    double lift[2]{}, highest[2]{};
    double left = 0, right = 0, chin = 0, tip = 0, chest = 0;
    int smiles = 0;
    bool peek = false;
    Bones previous{};
    for (int i = 0; i <= count; ++i) {
        const double t = double(i) / count;
        const double side = path == 0 ? 0. : path == 1 ? std::sin(tau * 1.91 * t) : path == 2 ? -1. : 1.;
        const double up = path == 1 ? std::cos(tau * 1.43 * t) : path == 2 ? 1. : path == 3 ? -1. : 0.;
        const double back = path == 1 ? detail::eased(.31, .699, t) : 0.;
        Pose p = m.standing;
        purrPose(p, m, t, side, up, back, stroke);
        const unsigned free = purrLifted(t, side, stroke);
        assert(free == 0 || free == 1 || free == 2);
        assert(free == purrLifted(t, -side, stroke));
        if (!i || i == count)
            assert(free == 0 && identical(p, m.standing));
        for (int channel = 0; channel < Pose::channels; ++channel)
            assert(std::isfinite(p.values()[channel]));
        assert(length(p.offset - m.standing.offset) == 0);
        assert(length(p.turn - m.standing.turn) == 0);
        assert(length(p.head - p.chest) < .78);
        for (int limb = 0; limb < 4; ++limb) {
            if (!(free & (1u << limb))) {
                assert(length(p.legs[limb].paw - m.standing.legs[limb].paw) == 0);
                assert(length(p.legs[limb].toe - m.standing.legs[limb].toe) == 0);
            }
        }
        V3 from{}, rest{};
        for (int j = 0; j < tailJoints; ++j) {
            const double a = length(p.tail[j] - from);
            const double b = length(m.standing.tail[j] - rest);
            assert(std::abs(a - b) < 1e-7);
            from = p.tail[j];
            rest = m.standing.tail[j];
        }
        tip = std::max(tip, length(from - rest));
        left = std::max(left, p.head.x);
        right = std::min(right, p.head.x);
        chin = std::min(chin, p.face.x);
        chest = std::max(chest, length(p.chest - m.standing.chest));
        const auto expression = Expression::take(p, false, SCPurr, t, 0, 0, 1, stroke != 0);
        expression.perform(p, m);
        Bones posed{};
        solve(r, p, posed);
        expression.finish(r, p, posed);
        if (t > .428 && t < .481)
            peek |= std::min(p.blink[0], p.blink[1]) < .58;
        if ((t > .18 && t < .303) || (t > .674 && t < .803)) {
            assert(p.blink[0] > .93 && p.blink[1] > .93);
            ++smiles;
        }
        for (int k = 0; k < 2; ++k) {
            const double high = posed[r.hand[k]].at.z;
            assert(high >= .169 - 1e-6);
            highest[k] = std::max(highest[k], high);
            if (high > .28 && !lift[k])
                lift[k] = t;
            assert(length(posed[r.foot[k]].at - m.standing.legs[k + 2].paw) < 1e-7);
            for (int leg : {r.arm[k], r.forearm[k], r.thigh[k], r.shin[k]})
                assert(posed[leg].stretch.y > .7 && posed[leg].stretch.y < 1.16);
        }
        assert(std::abs(std::min(posed[r.hand[0]].at.z, posed[r.hand[1]].at.z) - .169) < 1e-6);
        if (i)
            for (int b : {r.hand[0], r.hand[1], r.head, r.chest, r.pelvis, r.tail[tailJoints - 1]})
                assert(length(posed[b].at - previous[b].at) < 12. / rate);
        previous = posed;
    }
    const int first = stroke && stroke % 2 == 0 ? 1 : 0;
    assert(lift[first] > .09 && lift[first] < .2);
    assert(lift[1 - first] > .56 && lift[1 - first] < .74);
    assert(highest[0] > .49 && highest[1] > .49);
    assert(smiles > count / 5 && peek);
    assert(chin < -16 && chest > .16 && tip > .17);
    if (path == 0)
        assert(left > .235 && right < -.235);
}

void leave(const SCModel &m, int hz, double speed, int cursor) {
    auto *c = sc_create(52);
    sc_use_model(c, &m);
    sc_cursor_mode(c, cursor);
    auto options = sc_defaults();
    options.idleDelay = 15;
    options.speed = speed;
    SCInput input{};
    input.pointer = {445, 334};
    input.scale = 1;
    input.screen = {0, 0, 1900, 1040};
    const auto step = [&]() {
        input.now += 1. / hz;
        auto f = sc_step(c, options, input);
        assert(f.hotspot.x == input.pointer.x && f.hotspot.y == input.pointer.y);
        return f;
    };
    for (int i = 0; i < hz; ++i)
        step();
    sc_request(c, SCPurr);
    SCPoint fixed{};
    int frames = 0, voices = 0;
    bool done = false, following = false;
    for (int i = 0; i < 7*hz; ++i) {
        // Change the goal twice. Only the last position should matter.
        if (frames > hz*.33)
            input.pointer = {1250, 632};
        if (frames > hz*.75)
            input.pointer = {1403, 740};
        const auto f = step();
        voices += f.cue == SCVoicePurr;
        if (f.clip == SCPurr) {
            assert(!done);
            if (frames == 0)
                fixed = f.anchor;
            assert(std::hypot(fixed.x - f.anchor.x, fixed.y - f.anchor.y) < .01);
            ++frames;
        } else if (frames > 0) {
            done = true;
            if (std::hypot(f.paws.x - input.pointer.x, f.paws.y - input.pointer.y) < (cursor ? 4 : 32)) {
                following = true;
                break;
            }
        }
    }
    sc_destroy(c);
    assert(done && following && voices == 1);
    assert(std::abs(frames / double(hz) - m.clips[SCPurr].seconds / speed) <= 1.1 / hz);
}

void check(const SCModel &m) {
    if (m.species != SCSpeciesCat) {
        auto bow = m.at(SCPurr, .33);
        const auto original = bow;
        purrPose(bow, m, .33, .73, .65, .5, 1);
        assert(identical(original, bow));
        return;
    }
    assert(std::abs(m.clips[SCPurr].seconds - 2.6) < 1e-5);
    for (int hz : {30, 60, 120})
        for (double speed : {.65, 1., 1.7})
            for (int mode : {0, 1, 2})
                leave(m, hz, speed, mode);
    for (int rate : {30, 60, 120})
        for (int path = 0; path < 4; ++path)
            for (unsigned stroke : {0u, 1u, 2u, 3u})
                checkCycle(m, rate, stroke, path);

    Pose a = m.standing, b = a;
    purrPose(a, m, .185, 0, 0, 0, 1);
    purrPose(b, m, .185, 0, 0, 0, 2);
    assert(length(a.head - b.head) > .45);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        check(*m);
        std::printf("%s  ·  %s\n", m->name, m->species != SCSpeciesCat ? "non-feline affection unchanged" : "stationary purr and kneads passed");
    }
}
