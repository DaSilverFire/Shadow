// Compare rig attachment, cyclic playback and live settling independently.
#include "Ears.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace shadow;

void cues(const SCModel &m) {
    assert(m.earDrop >= 0 && m.earDrop <= 1 && m.earFold >= 0 && m.earFold <= 1);
    assert(m.earDrop + m.earFold <= 1.000001);
    if (!std::strcmp(m.name, "Dumpling"))
        assert(m.earFold > .9 && m.earDrop == 0);
    if (!std::strcmp(m.name, "Sunny") || !std::strcmp(m.name, "Frankie"))
        assert(m.earDrop > .95);
    if (!std::strcmp(m.name, "Shadow") || !std::strcmp(m.name, "Biscuit"))
        assert(!m.earDrop && !m.earFold);
    for (int clip : {SCIdle, SCSit, SCSleep, SCDream, SCWalk, SCRun, SCPurr, SCListen, SCWake}) {
        auto sample = [&](double at) {
            Pose p{};
            EarCue::take(clip, at).apply(p, m);
            return p;
        };
        const auto first = sample(0.), end = sample(1.);
        double peak[2]{};
        Pose previous = first;
        for (int j = 1; j <= 240; ++j) {
            auto p = sample(j / 240.);
            for (int i = 0; i < 2; ++i) {
                peak[i] = std::max(peak[i], length(p.ears[i]));
                assert(length(p.ears[i] - previous.ears[i]) < 4);
                assert(length(first.ears[i] - end.ears[i]) < 1.e-6);
            }
            previous = p;
        }
        assert(peak[0] > 1 && peak[0] < 31 && peak[1] < 31);
        if (clip == SCSleep || clip == SCDream)
            assert(peak[0] < 8 && peak[1] < .22 * peak[0]);
        if (clip == SCIdle) {
            auto early = sample(.175), late = sample(.656);
            assert(length(early.ears[0]) > 6 && length(early.ears[1]) < 1.e-6);
            assert(length(late.ears[0]) < 3 && length(late.ears[1]) > 6);
        }
    }
}

double spring(const SCModel &m, int hz) {
    EarFollow follow;
    const auto step = [&](double t, double turn, bool quiet) {
        auto p = m.standing;
        p.face.z += 21*t;
        p.head.z -= .094*t;
        follow.apply(p, m, 1. / hz, turn, 0, quiet);
        return p.ears[0] - m.standing.ears[0];
    };
    assert(length(step(0,0,false)) == 0);
    double peak = 0;
    for (int j = 1; j <= hz/5; ++j)
        peak = std::max(peak, length(step(j*5. / hz, 6, false)));
    assert(peak > 4 && peak < 30);
    // The first frame after stopping still carries the tip's momentum.
    assert(length(step(1,0,false)) > 1.5);
    for (int i = 0; i < hz; ++i)
        step(1, 0, false);
    assert(length(step(1,0,false)) < .002);
    step(0, -7, false);
    assert(length(step(0, 0, true)) == 0);
    assert(length(step(0, 0, false)) == 0);
    return peak;
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        cues(*m);
        const double peak = spring(*m, 120);
        for (int hz : {30, 60, 90})
            assert(std::abs(spring(*m, hz) - peak) < 1.1);
        std::printf("%s  ·  %.1f degrees of follow-through, clean sleep and loop seams\n", m->name, peak);
    }
}
