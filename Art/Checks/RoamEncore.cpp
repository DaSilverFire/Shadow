// The 0.4.1 encore. Pass the paths of the .cat files as for RoamActs.cpp.
// Keep the on-beat contacts and gestures readable when frames land between beats.
#include "RoamActs.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace shadow;

double span(const Pose &p) {
    return length(p.legs[ForeLeft].paw - p.legs[ForeRight].paw);
}

// Check the actual skinned palms. Wrist positions alone can't distinguish
// a visible gap from one coat passing through the other.
void palms(const SCModel &m, const Pose &p) {
    Bones b{};
    solve(m.rig, p, b);
    float rows[boneLimit][12];
    skin(m.rig, b, rows);
    double inner[] = {10., 10.};
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const auto &v = m.mesh.vertices[i];
        const bool left = v.bones[0] == m.rig.hand[0];
        if (!left && v.bones[0] != m.rig.hand[1])
            continue;
        double x = 0;
        for (int j = 0; j < 4; ++j) {
            if (!v.weights[j])
                continue;
            const auto *r = rows[v.bones[j]];
            x += (r[0] * v.position[0] + r[1] * v.position[1] + r[2] * v.position[2] + r[3]) *
                 (v.weights[j] / 255.);
        }
        if (left)
            inner[0] = std::min(inner[0], x);
        else
            inner[1] = std::min(inner[1], -x);
    }
    const double gap = inner[0] + inner[1];
    assert(gap >= -.002 && gap < .014);
}

void clapping(const SCModel &m, double side) {
    const double duration = roamActSeconds(17);
    const auto pose = [&](double t) {
        Pose p = m.at(SCIdle, .75 + t * duration / m.clips[SCIdle].seconds);
        roamAct(p, m, 17, t, side);
        return p;
    };
    assert(pose(.107).hip.z < m.standing.hip.z - .19);
    for (int k = 0; k < 5; ++k) {
        const double when = .28 + .12 * k;
        const auto open = pose(when - .055), hit = pose(when), land = pose(when + .06);
        assert(span(open) > 1.56 && span(hit) < .35 && span(land) > 1.55);
        assert(hit.chest.z - hit.hip.z > .69 && hit.offset.z > .14);
        assert(land.offset.z == 0 && land.hip.z < hit.hip.z - .105);
        for (int i : {0, 1}) {
            assert(open.legs[i].toe.x < -98 && std::abs(hit.legs[i].toe.y) > 79);
            assert(length(land.legs[i + 2].paw - m.standing.legs[i + 2].paw) < 1e-6);
        }
        palms(m, hit);
    }
    for (int hz : {30, 60, 120}) {
        for (int start = 0; start < 8; ++start) {
            bool touching = false, airborne = false;
            int hits = 0, landings = 0;
            for (int frame = 0; frame < int(std::ceil(hz * duration)); ++frame) {
                const double t = (frame + start / 8.) / (hz * duration);
                const Pose p = pose(t);
                const bool clap = span(p) < .39;
                if (clap && !touching) {
                    assert(p.offset.z > .115);
                    assert(std::abs(t - (.28 + hits * .12)) < .016);
                    ++hits;
                }
                if (airborne && p.offset.z == 0)
                    ++landings;
                airborne = p.offset.z > 0;
                touching = clap;
            }
            assert(hits == 5 && landings == 5);
        }
    }
}

void cues(const SCModel &m, int kind, double side) {
    const auto at = [&](double phase) {
        Pose p = m.standing;
        roamAct(p, m, kind, phase, side);
        return p;
    };
    const int hand = side < 0 ? 1 : 0;
    switch (kind) {
    case 17:
        clapping(m, side);
        break;
    case 18:
        for (int i : {0, 1}) {
            const auto first = at(.316).legs[i], slipped = at(.669).legs[i];
            assert(std::abs(first.paw.y - slipped.paw.y) < .002);
            assert(first.paw.z - slipped.paw.z > .8 && first.toe.x < -90);
        }
        assert(at(.45).legs[hand].paw.z < at(.45).legs[1 - hand].paw.z - .063);
        break;
    case 19:
        assert(at(.385).face.x < -32 && at(.385).jaw > .8);
        assert(at(.638).jaw < .1 && at(.744).jaw > .8);
        break;
    case 20: {
        int changes = 0, last = 0;
        for (int i = 14; i < 66; ++i) {
            const double yaw = at(.01 * i).face.z;
            if (std::abs(yaw) < 8)
                continue;
            if (yaw * last < 0)
                ++changes;
            last = yaw > 0 ? 1 : -1;
        }
        assert(changes >= 5 && at(.49).blink[0] > .94);
        break;
    }
    case 21:
        for (double t : {.36, .48, .60}) {
            assert(at(t).jaw > .855 && at(t + .055).jaw < .4);
            assert(at(t).head.z - at(t + .055).head.z > .26);
        }
        assert(at(.776).legs[hand].paw.z > .87);
        break;
    case 22:
        for (int k = 0; k < 4; ++k) {
            const auto p = at(.24 + .14 * k);
            const int foot = k % 2 ? 1 - hand : hand;
            assert(p.legs[foot].paw.z - p.legs[1 - foot].paw.z > .23);
            assert(length(p.ears[foot] - m.standing.ears[foot]) > 15);
        }
        break;
    case 23:
        assert(span(at(.32)) > 2 && at(.32).legs[hand].paw.z > 1.86);
        assert(at(.484).legs[hand + 2].paw.z > .385);
        assert(at(.484).legs[3 - hand].paw.z < .17);
        assert(span(at(.778)) < .75);
        break;
    case 24:
        for (double t : {.31, .43, .55, .67}) {
            const auto high = at(t - .043), low = at(t + .018);
            assert(high.legs[1 - hand].paw.z - low.legs[1 - hand].paw.z > .41);
            assert(low.legs[hand].paw.z - low.legs[1 - hand].paw.z > .33);
        }
        assert(span(at(.78)) > 1.51);
        break;
    case 25: {
        const auto stone = [&](double t) {
            const auto p = at(t);
            Bones b{};
            solve(m.rig, p, b);
            return roamPebble(m.rig, b, t, side);
        };
        for (double t : {.30, .435, .53, .685}) {
            const int finger = t < .4 || t > .6 ? hand : 1 - hand;
            const auto palm = at(t).legs[finger].paw;
            const auto hit = stone(t);
            assert(std::abs(palm.x - hit.x) < .001);
            assert(hit.z > palm.z + .18 && hit.z < palm.z + .29);
        }
        for (double t : {.3675, .6075}) {
            const auto p = at(t);
            const auto high = stone(t);
            assert(std::abs(high.x) < .105);
            assert(high.z > std::max(p.legs[0].paw.z, p.legs[1].paw.z) + .57);
        }
        assert(std::abs(stone(.816).x) < .001);
        assert(span(at(.816)) < .46);
        break;
    }
    case 26:
        for (int k = 0; k < 2; ++k) {
            const int link = k ? 1 - hand : hand;
            const auto p = at(k ? .452 : .265);
            assert(p.blink[link] > .95 && p.blink[1 - link] < .2);
            assert(p.legs[link].paw.z > p.legs[1 - link].paw.z + .69);
        }
        assert(at(.642).blink[0] > .95 && at(.642).blink[1] > .95);
        assert(span(at(.789)) > 1.84);
        break;
    case 27:
        for (int k = 0; k < 3; ++k) {
            const double t = .25 + .19 * k;
            const auto jump = at(t), landed = at(t + .085);
            assert(jump.offset.z > .18 && landed.offset.z == 0);
            assert(jump.back.z > .16);
            assert((k == 1 ? -side : side) * jump.chest.x > .31);
            for (int i = 0; i < 4; ++i) {
                assert(jump.legs[i].paw.z > m.standing.legs[i].paw.z + .063);
                assert(length(landed.legs[i].paw - m.standing.legs[i].paw) < 1.e-6);
            }
        }
        break;
    case 28: {
        const auto bent = at(.491), released = at(.714);
        assert(side * bent.face.z > 101 && side * released.face.z < -9);
        assert(bent.back.x * side < -.18 && bent.head.x * side > .48);
        const auto tip =
            bent.hip + bent.tailRoot + bent.tail[std::clamp(m.tailLength, 1, tailJoints) - 1];
        assert(tip.x * side > .87 && length(tip - bent.head) > .73);
        assert(released.head.z > bent.head.z + .34);
        // On the mirrored pass the whole tail must change sides without
        // snapping through the rump, even if the idle was mid-sweep.
        for (double start : {.04, .28, .66, .87}) {
            V3 before[tailJoints]{};
            constexpr int samples = 156;
            for (int frame = 0; frame <= samples; ++frame) {
                const double t = double(frame) / samples;
                auto p = m.at(SCIdle, start + t * roamActSeconds(kind) / m.clips[SCIdle].seconds);
                roamAct(p, m, kind, t, side);
                V3 from{};
                for (int j = 0; j < m.tailLength; ++j) {
                    const auto dir = sprint_detail::direction(p.tail[j] - from);
                    if (j > 0)
                        assert(dot(dir, before[j - 1]) > .83);
                    if (frame > 0)
                        assert(dot(dir, before[j]) > .89);
                    before[j] = dir;
                    from = p.tail[j];
                }
            }
        }
        break;
    }
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1 && roamActCount() >= 28);
    const int owners[] = {SCSpeciesCat,   SCSpeciesCat,    SCSpeciesDog,      SCSpeciesDog,
                          SCSpeciesFox,   SCSpeciesRabbit, SCSpeciesRedPanda, SCSpeciesRaccoon,
                          SCSpeciesOtter, SCSpeciesOtter,  SCSpeciesFerret,   SCSpeciesFerret};
    for (int i = 17; i <= 28; ++i)
        assert(roamActSpecies(i) == owners[i - 17]);
    assert(roamActSpecies(roamActCount() + 1) == -1);
    int checked = 0;
    for (int i = 1; i < argc; ++i) {
        auto model = SCModel::open(argv[i]);
        assert(model);
        for (int kind = 17; kind <= 28; ++kind)
            if (roamActSpecies(kind) == model->species) {
                cues(*model, kind, -1);
                cues(*model, kind, 1);
                ++checked;
            }
    }
    assert(checked);
    std::printf("Passed %d roaming performances, both sides.\n", checked);
}
