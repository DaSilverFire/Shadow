// The original 28 Free Roam gestures. Use the live clock and the skinned
// face and paw positions, including on the short dogs and long-eared coats.
#include "RoamActs.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace shadow;

void support(const SCModel &m, int kind, double side, int hz) {
    const double duration = roamActSeconds(kind);
    int jumps = 0, contacts = 0;
    bool inFlight = false, alternating = false;
    const double offset = side < 0 ? .286 : .717;
    const int last = int(std::ceil(duration * hz));
    for (int frame = 0; frame <= last; ++frame) {
        // A different point within a refresh on each side catches contacts
        // both before and after a beat. The base keeps breathing at 90%.
        const double at = std::min(duration, (frame + offset) / hz);
        const double t = at / duration;
        const double idle = offset + .90 * at / m.clips[SCIdle].seconds;
        const Pose base = m.at(SCIdle, idle);
        auto p = base;
        roamAct(p, m, kind, t, side);
        const double air = p.offset.z - base.offset.z;
        if (air > 0 && !inFlight)
            ++jumps;
        inFlight = air > 0;
        int feet = 0;
        for (int i = 0; i < 4; ++i) {
            const auto &paw = p.legs[i], &from = base.legs[i];
            const auto d = paw.paw - from.paw;
            if (d.z + air < .021) {
                assert(std::abs(d.x) + std::abs(d.y) < 1.e-6);
                assert(length(paw.toe - from.toe) < 1.e-6);
            }
            if (d.z + air < 1.e-6)
                ++feet;
        }
        if (!inFlight)
            assert(feet >= 1);
        // The flourish at the end may pick up both paws. The preceding
        // drumroll or kneading pattern must always have support on one.
        if ((kind == 2 || kind == 11) && t < .659) {
            const int i = kind == 2 ? ForeLeft : HindLeft;
            const double a = p.legs[i].paw.z - base.legs[i].paw.z;
            const double b = p.legs[i + 1].paw.z - base.legs[i + 1].paw.z;
            assert(std::min(a, b) < 1.e-7);
            const bool lifted = std::max(a, b) > .13;
            if (lifted && !alternating)
                ++contacts;
            alternating = lifted;
        }
    }
    const int expected = kind == 17 ? 5 : kind == 27 ? 3 : kind == 1 || kind == 6 || kind == 12 ? 1 : 0;
    assert(jumps == expected);
    if (kind == 2 || kind == 11)
        assert(contacts == (kind == 2 ? 6 : 5));
}

V3 point(const float *r, V3 v) {
    return {r[0] * v.x + r[1] * v.y + r[2] * v.z + r[3], r[4] * v.x + r[5] * v.y + r[6] * v.z + r[7],
            r[8] * v.x + r[9] * v.y + r[10] * v.z + r[11]};
}

// Keep the central volume of each pad clear of the face. Actual fur
// contact on the outside of a paw is allowed during a wash or a rub.
void cheeks(const SCModel &m, int kind, double t, double side) {
    const double idle = .411 + t * .90 * roamActSeconds(kind) / m.clips[SCIdle].seconds;
    SCPortrait draw{};
    sc_model_roam_meme(&m, kind, t, side, idle, 0, 108, &draw);
    assert(draw.boneCount == m.rig.count);
    const auto &r = m.rig;
    V3 palms[2]{};
    for (int i = 0; i < 2; ++i)
        palms[i] = point(draw.skin[r.hand[i]], r.rest[r.hand[i]].at + V3{0, -.044, 0});
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const auto &v = m.mesh.vertices[i];
        const auto joint = v.bones[0];
        if (joint != r.head && joint != r.ear[0] && joint != r.ear[1])
            continue;
        V3 q{};
        for (int j = 0; j < 4; ++j) {
            if (!v.weights[j])
                continue;
            V3 from{v.position[0], v.position[1], v.position[2]};
            q = q + point(draw.skin[v.bones[j]], from) * (v.weights[j] / 255.);
        }
        for (auto center : palms)
            assert(length(q - center) > .164);
    }
}

void check(const SCModel &m, int kind, double side) {
    // Simulate an idle-keyed toe lift. An actor that was already moving
    // before this gesture must not jump to a generic footprint on entry.
    Pose original = m.at(SCIdle, .348);
    original.shiftPaw(ForeLeft, {.036, -.105, .017});
    original.legs[ForeLeft].toe.x -= 7;
    for (double t : {1.e-6, 1. - 1.e-6}) {
        auto p = original;
        roamAct(p, m, kind, t, side);
        assert(length(p.legs[ForeLeft].paw - original.legs[ForeLeft].paw) < 1.e-7);
        assert(length(p.legs[ForeLeft].toe - original.legs[ForeLeft].toe) < 1.e-7);
    }
    for (int hz : {30, 60, 120})
        support(m, kind, side, hz);
    const auto checkAt = [&](std::initializer_list<double> instants) {
        for (double t : instants)
            cheeks(m, kind, t, side);
    };
    switch (kind) {
    case 5:
        checkAt({.391, .467, .508, .583});
        break;
    case 6:
        checkAt({.163, .308, .465, .613});
        break;
    case 7:
        checkAt({.372, .425, .481});
        break;
    case 8:
        checkAt({.476, .508});
        break;
    case 13:
        checkAt({.205, .216, .281, .418, .557, .721, .808});
        break;
    case 14:
        checkAt({.32, .52, .76, .79});
        break;
    case 15:
        checkAt({.325, .45, .527, .669});
        break;
    case 16:
        checkAt({.342, .458, .533, .731});
        break;
    case 21:
        checkAt({.735, .776});
        break;
    case 23:
        checkAt({.283, .54, .825});
        break;
    case 24:
        checkAt({.336, .489, .775});
        break;
    case 25:
        checkAt({.309, .539, .842});
        break;
    case 26:
        checkAt({.225, .265, .451, .642, .779});
        break;
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    int count = 0;
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        for (int k = 1; k <= 28; ++k)
            if (int(m->species) == shadow::roamActSpecies(k)) {
                check(*m, k, -1.);
                check(*m, k, 1.);
                ++count;
            }
    }
    std::printf("Passed %d Free Roam performances on both sides at 30/60/120 Hz.\n", count);
}
