// Pass one or more .cat files. These checks exercise just the offline
// pose and skin path, without a window manager or a roaming session.
#include "RoamActs.hpp"
#include "Expressions.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
using namespace shadow;

void same(const Pose &a, const Pose &b, double tolerance = 0) {
    for (int k = 0; k < Pose::channels; ++k)
        assert(std::abs(a.values()[k] - b.values()[k]) <= tolerance);
}

void catalog() {
    for (int i : {-1, 0, roamActCount()+1, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}) {
        assert(roamActSpecies(i) == -1);
        assert(roamActSeconds(i) == 0);
        assert(!*roamActName(i));
    }
    constexpr int owners[] = {SCSpeciesCat,      SCSpeciesCat,      SCSpeciesCat,     SCSpeciesCat,
                              SCSpeciesDog,      SCSpeciesDog,      SCSpeciesDog,     SCSpeciesDog,
                              SCSpeciesFox,      SCSpeciesFox,      SCSpeciesRabbit,  SCSpeciesRabbit,
                              SCSpeciesRedPanda, SCSpeciesRedPanda, SCSpeciesRaccoon, SCSpeciesRaccoon,
                              SCSpeciesCat, SCSpeciesCat, SCSpeciesDog, SCSpeciesDog,
                              SCSpeciesFox, SCSpeciesRabbit, SCSpeciesRedPanda, SCSpeciesRaccoon,
                              SCSpeciesOtter, SCSpeciesOtter, SCSpeciesFerret, SCSpeciesFerret,
                              SCSpeciesCat, SCSpeciesCat,
                              SCSpeciesDog, SCSpeciesDog,
                              SCSpeciesFox, SCSpeciesFox,
                              SCSpeciesRabbit, SCSpeciesRabbit,
                              SCSpeciesRedPanda, SCSpeciesRedPanda,
                              SCSpeciesRaccoon, SCSpeciesRaccoon,
                              SCSpeciesOtter, SCSpeciesOtter,
                              SCSpeciesFerret, SCSpeciesFerret,
                              SCSpeciesSquirrel, SCSpeciesSquirrel,
                              SCSpeciesSkunk, SCSpeciesSkunk,
                              SCSpeciesHamster, SCSpeciesHamster,
                              SCSpeciesGuineaPig, SCSpeciesGuineaPig,
                              SCSpeciesWolf, SCSpeciesWolf,
                              SCSpeciesBear, SCSpeciesBear};
    assert(roamActCount() == int(std::size(owners)));
    for (int i = 1; i <= roamActCount(); ++i) {
        assert(roamActSpecies(i) == owners[i - 1]);
        assert(roamActSeconds(i) > 1 && roamActSeconds(i) < 4 && *roamActName(i));
        for (int j = 1; j < i; ++j)
            assert(std::strcmp(roamActName(i), roamActName(j)) != 0);
    }
}

// Check the action landmarks that the accent drawings follow. A reaction
// can choose either leading paw, and resting paws retain their coordinates.
void accents(const SCModel &m, int kind, double side) {
    const auto at = [&](double t) {
        Pose p = m.standing;
        roamAct(p, m, kind, t, side);
        return p;
    };
    const int lead = side < 0 ? 1 : 0;
    const auto span = [](const Pose &p) { return length(p.legs[0].paw - p.legs[1].paw); };
    const auto strike = [&](int i, double t) {
        assert(at(t - .054).legs[i].paw.z > m.standing.legs[i].paw.z + .078);
        assert(length(at(t).legs[i].paw - m.standing.legs[i].paw) < 1e-7);
    };
    switch (kind) {
    case 1:
        assert(at(.37).offset.z > .167 && side * at(.37).hip.x > .25);
        assert(at(.48).offset.z == 0 && at(.48).blink[0] > .82);
        break;
    case 2:
        for (int i = 0; i < 6; ++i)
            strike(i % 2 ? 1 - lead : lead, .20 + i * .09);
        for (int i : {0, 1})
            strike(i, .79);
        break;
    case 3:
        assert(length(at(.24).head - at(.53).head) < 1e-7);
        assert(at(.64).face.y * side < -12 && at(.75).blink[0] > .96);
        break;
    case 4:
        assert(at(.23).head.z < m.standing.head.z - .43);
        assert(at(.54).hip.z < m.standing.hip.z - .20);
        assert(at(.76).head.z > m.standing.head.z + .08);
        break;
    case 5:
        assert(at(.20).gaze.x * side > .75);
        assert(at(.46).legs[lead].paw.z > .71 && at(.69).jaw > .75);
        break;
    case 6:
        for (int i = 0; i < 4; ++i)
            strike(i % 2 ? 1 - lead : lead, .24 + i * .15);
        assert(at(.78).offset.z > .15 && at(.861).offset.z == 0);
        break;
    case 7:
        assert(at(.43).face.z * side > 50 && at(.59).head.z > m.standing.head.z + .1);
        break;
    case 8:
        assert(at(.36).jaw > .9 && at(.45).jaw < .08 && at(.61).gaze.y < -.74);
        break;
    case 9:
        assert(at(.16).face.z * side > 15 && at(.32).face.z * side < -15);
        assert(at(.66).head.z > m.standing.head.z + .11);
        break;
    case 10:
        assert(length(at(.4).legs[lead].paw - at(.53).legs[lead].paw) < 1e-6);
        assert(at(.643).head.z - at(.43).head.z > .31);
        break;
    case 11:
        for (int i = 0; i < 5; ++i)
            strike(i % 2 ? 3 - lead : 2 + lead, .24 + i * .1);
        for (int i : {2, 3})
            strike(i, .77);
        break;
    case 12:
        assert(at(.26).chest.z < m.standing.chest.z - .21);
        assert(at(.39).offset.z > .28 && at(.54).offset.z == 0);
        break;
    case 13:
        assert(at(.28).blink[0] > .96 && at(.28).blink[1] > .96);
        assert(at(.42).blink[lead] < .1 && at(.56).blink[1 - lead] < .1);
        assert(span(at(.72)) > 1.19);
        break;
    case 14:
        for (double t : {.32, .52, .76}) {
            assert(span(at(t)) < .36 && span(at(t - .093)) > 1.28);
            assert(at(t).legs[0].toe.y > 79);
        }
        break;
    case 15:
        assert(span(at(.34)) < .43 && at(.52).legs[0].paw.z > .95);
        assert(at(.69).legs[0].paw.x * side + at(.69).legs[1].paw.x * side < -.51);
        break;
    case 16:
        assert(span(at(.28)) < .45 && at(.73).legs[lead].paw.z > 1.325);
        break;
    }
}

void run(const SCModel &m, int kind, int hz, double side) {
    const int frames = int(std::ceil(roamActSeconds(kind) * hz));
    const double dt = roamActSeconds(kind) / frames;
    const auto &r = m.rig;
    Bones last{};
    for (int k = 0; k <= frames; ++k) {
        const double t = double(k) / frames,
                     clock = .436 + .216 * side + k * dt / m.clips[SCIdle].seconds;
        const Pose idle = m.at(SCIdle, clock);
        Pose p = idle;
        roamAct(p, m, kind, t, side);
        if (k == 0 || k == frames)
            same(p, idle);
        for (int j = 0; j < Pose::channels; ++j)
            assert(std::isfinite(p.values()[j]));
        assert(p.offset.x == idle.offset.x && p.offset.y == idle.offset.y);
        assert(p.offset.z >= 0 && p.offset.z < .31);
        assert(length(p.head - p.chest) < .775 && p.jaw >= 0 && p.jaw <= 1);
        for (double lid : p.blink)
            assert(lid >= 0 && lid <= 1);
        // At the clap the palms meet, leaving a much smaller gap than
        // during a regular step. The wrists must never pass one another.
        assert(p.legs[0].paw.x - p.legs[1].paw.x > .342);
        for (int i = 0; i < 4; ++i) {
            const auto &arm = p.legs[i], &ground = idle.legs[i];
            assert(arm.paw.z >= ground.paw.z - 1e-8);
            if (arm.paw.z <= ground.paw.z + 1e-10) {
                assert(length(arm.paw - ground.paw) < 1e-6);
                assert(length(arm.toe - ground.toe) < 1e-6);
            }
        }
        V3 a{}, b{};
        for (int j = 0; j < tailJoints; ++j) {
            assert(std::abs(length(p.tail[j] - a) - length(idle.tail[j] - b)) < 1e-7);
            a = p.tail[j];
            b = idle.tail[j];
        }
        Bones bones{};
        solve(r, p, bones);
        for (int j : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1], r.thigh[0], r.thigh[1], r.shin[0],
                      r.shin[1]})
            assert(bones[j].stretch.y > .68 && bones[j].stretch.y < 1.16);
        if (k)
            for (int j : {r.pelvis, r.chest, r.head, r.hand[0], r.hand[1], r.foot[0], r.foot[1]})
                assert(length(bones[j].at - last[j].at) < 16 * dt);
        last = bones;
    }
}

// Include the ear ornaments, long brushes and actual fur at key poses.
// Check against the orthographic window for every horizontal camera angle.
void bounds(const SCModel &m, int kind, double phase, double side) {
    const double clock = .43 + .218 * side + phase * roamActSeconds(kind) / m.clips[SCIdle].seconds;
    Pose p = m.at(SCIdle, clock);
    roamAct(p, m, kind, phase, side);
    const auto e = Expression::take(p, m.dog, SCIdle, clock - std::floor(clock));
    e.perform(p, m);
    Bones b{};
    solve(m.rig, p, b);
    e.finish(m.rig, p, b);
    float rows[boneLimit][12];
    skin(m.rig, b, rows);
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const auto &v = m.mesh.vertices[i];
        V3 point{};
        for (int j = 0; j < 4; ++j)
            if (v.weights[j]) {
                const auto *r = rows[v.bones[j]];
                const auto axis = [&](int k) {
                    return r[k] * v.position[0] + r[k + 1] * v.position[1] + r[k + 2] * v.position[2] +
                           r[k + 3];
                };
                point = point + V3{axis(0), axis(4), axis(8)} * (v.weights[j] / 255.);
            }
        const double radius = std::hypot(point.x, point.y);
        assert(point.z > -.025 && radius < 2.38);
        assert(std::abs(point.z - 1.115) * .92718385 + .37460659 * radius < 2.38);
    }
}

void check(const SCModel &m) {
    const double nan = std::numeric_limits<double>::quiet_NaN(),
                 infinity = std::numeric_limits<double>::infinity();
    const auto base = m.at(SCIdle, .298);
    int owned = 0;
    for (int kind = -1; kind <= roamActCount()+1; ++kind) {
        const auto idle = [&](double t, double s) {
            Pose p = base;
            roamAct(p, m, kind, t, s);
            same(p, base);
        };
        if (roamActSpecies(kind) != static_cast<int>(m.species)) {
            idle(.413, -1);
            continue;
        }
        ++owned;
        for (double x : {nan, -infinity, infinity}) {
            idle(x, 1);
            idle(.48, x);
        }
        for (double x : {-.01, 0., 1., 1.01})
            idle(x, -1);
        for (double t : {1e-7, 1. - 1e-7}) {
            auto p = base;
            roamAct(p, m, kind, t, 1);
            same(p, base, 1e-7);
        }
        for (int hz : {30, 60, 120})
            for (double side : {-1., -.42, 0., .25, 1.})
                run(m, kind, hz, side);
        for (double side : {-1., 1.}) {
            accents(m, kind, side);
            for (double t : {.26, .37, .49, .64, .73})
                bounds(m, kind, t, side);
        }
    }
    assert(owned == ((m.species == SCSpeciesCat || m.species == SCSpeciesDog) ? 8 :
                     (m.species == SCSpeciesOtter || m.species == SCSpeciesFerret) ? 4 :
                     m.species >= SCSpeciesSquirrel ? 2 : 5));
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    catalog();
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        check(*m);
        std::printf("%s · free-roam acting, contacts and clearance passed\n", m->name);
    }
}
