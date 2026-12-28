// Offline pose checks for the standing variations. Supply one or more
// .cat paths. No timers, desktop adapters or input monitoring are needed.
#include "IdleVariations.hpp"
#include "Expressions.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace shadow;
namespace idle = shadow::idle_act;

void unchanged(const Pose &p, const Pose &base, double tolerance = 0) {
    for (int j = 0; j < Pose::channels; ++j)
        assert(std::abs(p.values()[j] - base.values()[j]) <= tolerance);
}

void entrances(const SCModel &m) {
    const auto base = m.at(SCIdle, .343);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    const auto noOp = [&](double t, double s, double tolerance = 0.) {
        auto p = base;
        idle::play(p, m, t, s);
        unchanged(p, base, tolerance);
        assert(!idle::lifted(m, t, s));
    };
    for (double t : {-1., 0., 1., 1.1, nan, infinity, -infinity})
        noOp(t, 1);
    for (double s : {nan, infinity, -infinity})
        noOp(.49, s);
    for (double t : {1.e-7, 1. - 1.e-7})
        noOp(t, -1, 1.e-7);
}

// Check each gesture at its characteristic action beats
// on top of each animal's own standing pose.
void beats(const SCModel &m, double s) {
    const auto at = [&](double t) {
        auto p = m.standing;
        idle::play(p, m, t, s);
        return p;
    };
    const int lead = s < 0 ? 1 : 0;
    switch (m.species) {
    case SCSpeciesCat:
        assert(at(.451).legs[lead].paw.z > m.standing.legs[lead].paw.z + .22);
        assert(at(.754).blink[0] > .91);
        break;
    case SCSpeciesDog:
        assert(at(.348).face.y * s > 18 && at(.652).face.y * s < -12);
        break;
    case SCSpeciesFox:
        assert(at(.305).face.x < -12 && s * (at(.68).head.x - m.standing.head.x) > .107);
        break;
    case SCSpeciesRabbit:
        assert(length(at(.152).ears[lead] - m.standing.ears[lead]) > 19);
        assert(length(at(.514).ears[1 - lead] - m.standing.ears[1 - lead]) > 16);
        break;
    case SCSpeciesRedPanda:
        assert(s * (at(.33).hip.x - at(.619).hip.x) > .114 && at(.484).blink[0] > .95);
        break;
    case SCSpeciesRaccoon:
        assert(at(.536).legs[lead].toe.x < -115 && at(.414).face.x > 10);
        break;
    case SCSpeciesOtter:
        assert(s * (at(.314).head.x - at(.526).head.x) > .139 && at(.46).blink[lead] > .9);
        break;
    case SCSpeciesFerret:
        assert(at(.511).head.z - at(.207).head.z > .244 && s * at(.542).face.z > 21);
        break;
    case SCSpeciesSquirrel:
        assert(s * (at(.296).face.z - at(.734).face.z) > 22 && at(.3).gaze.z > .8);
        break;
    case SCSpeciesSkunk:
        assert(at(.487).face.z * s > 24 && at(.643).blink[0] > .89);
        break;
    case SCSpeciesHamster:
        for (double t : {.189, .342, .518})
            assert(at(t).jaw - at(t + .071).jaw > .118);
        break;
    case SCSpeciesGuineaPig:
        assert(s * (at(.258).head.x - at(.548).head.x) > .214);
        break;
    case SCSpeciesWolf:
        assert(s * at(.366).face.z > 24 && at(.637).face.x < -9);
        break;
    case SCSpeciesBear:
        assert(at(.48).blink[lead] > .95 && at(.48).legs[lead].paw.z > .35);
        break;
    default:
        assert(false);
    }
}

void skinCheck(const SCModel &m, Pose p, double t) {
    const auto e = Expression::take(p, m.dog, SCIdle, t - std::floor(t));
    e.perform(p, m);
    Bones b{};
    solve(m.rig, p, b);
    e.finish(m.rig, p, b);
    float data[boneLimit][12];
    skin(m.rig, b, data);
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const auto &v = m.mesh.vertices[i];
        V3 point{};
        for (int j = 0; j < 4; ++j) {
            if (!v.weights[j])
                continue;
            const auto *r = data[v.bones[j]];
            const auto axis = [&](int n) {
                return r[n] * v.position[0] + r[n + 1] * v.position[1] + r[n + 2] * v.position[2] +
                       r[n + 3];
            };
            point = point + V3{axis(0), axis(4), axis(8)} * (v.weights[j] / 255.);
        }
        const auto d = std::hypot(point.x, point.y);
        assert(point.z > -.025 && d < 2.38);
        assert(std::abs(point.z - 1.115) * .92718385 + .37460659 * d < 2.38);
    }
}

void check(const SCModel &m, double side, int hz) {
    const double seconds = idle::duration(m);
    assert(seconds > 1 && seconds < 3.5);
    const auto &r = m.rig;
    const int count = int(std::ceil(seconds * hz));
    const double dt = seconds / count;
    const bool moves =
        m.species == SCSpeciesCat || m.species == SCSpeciesBear || m.species == SCSpeciesRaccoon;
    unsigned masks = 0;
    Bones last{};
    for (int i = 0; i <= count; ++i) {
        const double phase = double(i) / count;
        const double clock = .382 + .2 * side + .0019 * hz + dt * i / m.clips[SCIdle].seconds;
        const auto base = m.at(SCIdle, clock);
        auto p = base;
        idle::play(p, m, phase, side);
        if (!i || i == count)
            unchanged(p, base);
        const unsigned mask = idle::lifted(m, phase, side);
        masks |= mask;
        assert(length(p.offset - base.offset) == 0 && length(p.turn - base.turn) == 0 &&
               length(p.pivot - base.pivot) == 0);
        for (int j = 0; j < Pose::channels; ++j)
            assert(std::isfinite(p.values()[j]));
        assert(length(p.head - p.chest) < .775);
        assert(p.jaw >= 0 && p.jaw <= 1 && p.blink[0] >= 0 && p.blink[0] <= 1 && p.blink[1] >= 0 &&
               p.blink[1] <= 1);
        for (int k = 0; k < 4; ++k) {
            const auto d = p.legs[k].paw - base.legs[k].paw;
            if (!(mask & (1u << k))) {
                assert(length(d) == 0);
                assert(length(p.legs[k].toe - base.legs[k].toe) == 0);
            }
            if (d.z < .03)
                assert(std::abs(d.x) + std::abs(d.y) < 1.e-7);
            assert(d.z >= 0 && d.z <= .326);
        }
        V3 previous{}, start{};
        for (int k = 0; k < tailJoints; ++k) {
            assert(std::abs(length(p.tail[k] - previous) - length(base.tail[k] - start)) < 1.e-7);
            previous = p.tail[k];
            start = base.tail[k];
        }
        Bones b{};
        solve(r, p, b);
        for (int k : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1], r.thigh[0], r.thigh[1], r.shin[0],
                      r.shin[1]})
            assert(b[k].stretch.y > .68 && b[k].stretch.y < 1.16);
        if (i)
            for (int k : {r.chest, r.head, r.pelvis, r.hand[0], r.hand[1]})
                assert(length(b[k].at - last[k].at) < 4.5 * dt);
        last = b;
        if (hz == 60 && (i == count / 4 || i == count / 2 || i == 3 * count / 4))
            skinCheck(m, p, clock);
    }
    assert(masks == (moves ? (side < 0 ? 2u : 1u) : 0u));
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        entrances(*m);
        for (double dir : {-1., 1.}) {
            beats(*m, dir);
            for (int hz : {30, 60, 120})
                check(*m, dir, hz);
        }
    }
    std::printf("Passed standing accents, both sides and three refresh rates for %d pets.\n", argc - 1);
}
