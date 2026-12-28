// Offline checks of the 28 roaming performances added in 0.4.3.
// Link Model.cpp and Atlas.cpp, then pass one or more .cat paths.
#include "RoamActs.hpp"
#include <cassert>
#include <cstdio>
#include <iterator>

namespace {
using namespace shadow;

int firstAct(SCSpecies s) {
    const SCSpecies families[] = {
        SCSpeciesCat,     SCSpeciesDog,       SCSpeciesFox,    SCSpeciesRabbit,   SCSpeciesRedPanda,
        SCSpeciesRaccoon, SCSpeciesOtter,     SCSpeciesFerret, SCSpeciesSquirrel, SCSpeciesSkunk,
        SCSpeciesHamster, SCSpeciesGuineaPig, SCSpeciesWolf,   SCSpeciesBear};
    for (int i = 0; i < int(std::size(families)); ++i)
        if (families[i] == s)
            return 29 + i * 2;
    return 0;
}

void cues(const SCModel &m, int kind, double side) {
    const int lead = side < 0 ? 1 : 0;
    const auto at = [&](double t) {
        Pose p = m.standing;
        roamAct(p, m, kind, t, side);
        return p;
    };
    const auto spread = [&](double t) {
        const auto p = at(t);
        return length(p.legs[0].paw - p.legs[1].paw);
    };
    const auto lift = [&](int foot, double t) {
        return at(t).legs[foot].paw.z - m.standing.legs[foot].paw.z;
    };
    const auto step = [&](int foot, double hit) {
        assert(lift(foot, hit - .053) > .155);
        assert(length(at(hit).legs[foot].paw - m.standing.legs[foot].paw) < 1.e-6);
    };
    switch (kind) {
    case 29:
        assert(side * (at(.465).legs[lead].paw.x - at(.261).legs[lead].paw.x) > .29);
        assert(at(.58).face.x > 18 && at(.796).gaze.z > .83);
        break;
    case 30:
        for (double t : {.38, .5, .62})
            assert(side * (at(t).legs[lead].paw.x - at(t - .054).legs[lead].paw.x) > .22);
        assert(lift(lead, .244) < .1 && at(.343).head.z > at(.225).head.z + .29);
        break;
    case 31:
        for (double t : {.33, .43, .53, .63}) {
            assert(lift(lead + 2, t) > .69);
            assert(lift(lead + 2, t) - lift(lead + 2, t + .046) > .22);
        }
        assert(at(.533).blink[0] > .93);
        break;
    case 32:
        assert(spread(.55) < spread(.75) - .12);
        assert(at(.55).blink[0] > .9 && at(.75).gaze.z > .9);
        break;
    case 33:
        assert(side * at(.45).face.z > 71);
        assert(at(.63).blink[lead] > .93 && at(.63).blink[1 - lead] < .16);
        break;
    case 34:
        for (int i = 0; i < 3; ++i) {
            const int j = i % 2 ? 1 - lead : lead;
            const double t = .26 + .16 * i;
            step(j, t);
            assert(lift(3 - j, t - .066) > .17);
        }
        assert(at(.75).head.z < m.standing.head.z - .28);
        break;
    case 35:
        assert(side * at(.416).turn.y > 73 && at(.61).blink[0] > .95);
        assert(at(.593).legs[3 - lead].paw.y - at(.43).legs[3 - lead].paw.y > .27);
        break;
    case 36:
        assert(spread(.42) > spread(.30) + .82 && spread(.71) > spread(.57) + .79);
        assert(at(.42).blink[lead] > .84 && at(.68).blink[lead] > .84);
        break;
    case 37:
        assert(lift(lead, .39) > .42 && lift(3 - lead, .39) > .27);
        assert(at(.329).face.y * at(.516).face.y < -288);
        break;
    case 38:
        for (int i = 0; i < 3; ++i) {
            const int j = i % 2 ? 1 - lead : lead;
            const double t = .26 + .16 * i;
            assert(lift(j, t) > lift(1 - j, t) + .46);
        }
        assert(spread(.758) > 1.95);
        break;
    case 39:
        assert(lift(0, .422) > 1.47 && lift(1, .422) > 1.47);
        assert(at(.397).face.z * at(.57).face.z < -127 && at(.741).jaw > .38);
        break;
    case 40:
        assert(spread(.31) < .4 && spread(.49) < .4 && spread(.68) > 1.68);
        assert(lift(lead, .818) > lift(1 - lead, .818) + .49);
        break;
    case 41:
        assert(side * at(.51).turn.y > 135);
        assert(at(.456).legs[lead + 2].paw.y - at(.579).legs[lead + 2].paw.y > .31);
        break;
    case 42:
        assert(lift(lead, .259) > .19 && lift(1 - lead, .436) > .19);
        assert(spread(.64) > 1.73 && at(.732).blink[0] > .93);
        break;
    case 43:
        assert(at(.25).head.z < m.standing.head.z - .436);
        assert(side * (at(.411).head.x - at(.547).head.x) > .24);
        assert(at(.718).head.z > m.standing.head.z + .16);
        break;
    case 44:
        assert(at(.568).head.z < m.standing.head.z - .54);
        assert(at(.58).blink[0] > .96 && at(.766).gaze.z > .91);
        break;
    case 45:
        for (double t : {.21, .32, .43}) {
            assert(spread(t) < .45);
            assert(spread(t + .05) > spread(t) + .15);
        }
        assert(at(.591).squeeze > .11);
        break;
    case 46:
        assert(at(.355).chest.x * at(.53).chest.x < -.007);
        assert(at(.718).offset.z > .19 && at(.815).offset.z == 0);
        break;
    case 47:
        step(lead, .25);
        step(1 - lead, .39);
        step(0, .622);
        step(1, .622);
        break;
    case 48:
        step(lead, .278);
        step(1 - lead, .448);
        assert(lift(lead, .763) > .32 && at(.763).blink[lead] > .93);
        break;
    case 49:
        for (double t : {.27, .36, .45, .54})
            assert(at(t).jaw > .31 && at(t + .042).jaw < .06);
        assert(at(.832).squeeze > .09);
        break;
    case 50:
        for (int i = 0; i < 4; ++i) {
            const double t = .25 + .115 * i;
            assert(lift(lead + 2, t + .02875) > .211);
            assert(lift(3 - lead, t + .08625) > (i == 3 ? .15 : .225));
        }
        assert(at(.792).blink[lead] > .95);
        break;
    case 51:
        assert(at(.22).offset.z > .198 && at(.39).offset.z > .14);
        assert(at(.65).turn.z * side > 23 && at(.65).offset.z > .246);
        for (double t : {.30, .47, .75})
            assert(at(t).offset.z == 0 && at(t).turn.z == 0);
        break;
    case 52:
        for (int i = 0; i < 4; ++i)
            step(i % 2 ? lead : 1 - lead, .20 + .17 * i);
        assert(at(.288).jaw > .48 && at(.65).jaw > .6 && at(.45).jaw < .04);
        break;
    case 53:
        assert(at(.294).jaw > .5 && at(.37).jaw < .11);
        assert(at(.62).jaw > .81 && at(.62).face.x < -39);
        break;
    case 54:
        assert(at(.22).face.z * at(.36).face.z < -400);
        assert(lift(lead, .652) > .43 && at(.652).legs[lead].paw.y < -1.08);
        break;
    case 55:
        assert(lift(lead, .269) < .18);
        assert(at(.479).jaw > .681 && at(.606).jaw > .681);
        assert(at(.784).legs[lead].toe.x < -93);
        break;
    case 56:
        assert(spread(.257) > 2 && spread(.514) < .51 && spread(.794) > 1.8);
        assert(at(.50).head.x * at(.65).head.x < -.042);
        break;
    }
}

// Extra samples during and between turns. Check actual skin at the low
// point of a roll and the tail's maximum outward sweep near the idle seam.
void limits(const SCModel &m, const Bones &b) {
    float rows[boneLimit][12];
    skin(m.rig, b, rows);
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const auto &v = m.mesh.vertices[i];
        V3 q{};
        for (int j = 0; j < 4; ++j) {
            if (!v.weights[j])
                continue;
            const auto *row = rows[v.bones[j]];
            const auto axis = [&](int n) {
                return row[n] * v.position[0] + row[n + 1] * v.position[1] + row[n + 2] * v.position[2] +
                       row[n + 3];
            };
            q = q + V3{axis(0), axis(4), axis(8)} * (v.weights[j] / 255.);
        }
        const double r = std::hypot(q.x, q.y);
        assert(q.z > -.025 && r < 2.38);
        assert(std::abs(q.z - 1.115) * .92718385 + .37460659 * r < 2.38);
    }
}

// Reconstruct the moving idle under each gesture. An action must leave
// no residual pose and no single-frame jump in any bone on either side.
void motion(const SCModel &m, int kind, double side) {
    for (int hz : {30, 60, 120}) {
        const double seconds = roamActSeconds(kind);
        const int frames = int(std::ceil(hz * seconds));
        const double dt = seconds / frames;
        int jumps = 0;
        double z = 0;
        Bones last{};
        for (int i = 0; i <= frames; ++i) {
            const double t = double(i) / frames;
            const Pose basis = m.at(SCIdle, .091 * side + .617 + i * dt / m.clips[SCIdle].seconds);
            auto p = basis;
            roamAct(p, m, kind, t, side);
            if (i == 0 || i == frames)
                for (int j = 0; j < Pose::channels; ++j)
                    assert(p.values()[j] == basis.values()[j]);
            if (p.offset.z > .003 && z <= .003)
                ++jumps;
            z = p.offset.z;
            Bones current{};
            solve(m.rig, p, current);
            for (int j = 0; j < m.rig.count; ++j) {
                assert(std::isfinite(length(current[j].at)));
                if (i)
                    assert(length(last[j].at - current[j].at) < 23 * dt);
            }
            if (hz == 60) {
                if (kind == 35 || kind == 41) {
                    for (double sample : {.23, .29, .42, .61, .72, .81})
                        if (i == std::lround(sample * frames))
                            limits(m, current);
                }
                if (kind == 33 || kind == 46 || kind == 47 || kind == 53 || kind == 54) {
                    for (double sample : {.03, .12, .91, .973})
                        if (i == std::lround(sample * frames))
                            limits(m, current);
                }
            }
            last = current;
        }
        if (kind == 46 || kind == 51)
            assert(jumps == (kind == 46 ? 1 : 3));
    }
}
} // namespace
int main(int argc, char **argv) {
    assert(argc > 1 && roamActCount() >= 56);
    int n = 0;
    for (int i = 1; i < argc; ++i) {
        const auto m = SCModel::open(argv[i]);
        assert(m);
        const int start = firstAct(m->species);
        if (!start)
            continue;
        for (int kind : {start, start + 1}) {
            assert(roamActSpecies(kind) == int(m->species));
            for (double dir : {-1., 1.}) {
                cues(*m, kind, dir);
                motion(*m, kind, dir);
            }
            ++n;
        }
    }
    assert(n > 0);
    std::printf("Passed %d matching 0.4.3 acts, mirrored at 30/60/120 Hz.\n", n);
}
