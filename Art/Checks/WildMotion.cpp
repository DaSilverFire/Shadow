// Test the species layer through the packed model, the contact mixer and
// the same rendered pose used by the menu. Pass Shadow.cat first to check
// the reference head anchor as well as all the individual performances.
#include "WildMotion.hpp"
#include "Transitions.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
using namespace shadow;
void same(const Pose &a, const Pose &b) {
    for (int i = 0; i < Pose::channels; ++i)
        assert(std::abs(a.values()[i] - b.values()[i]) < 1e-7);
}
void joined(const SCModel &m, int first, double t, int second, double u, double tolerance) {
    Bones a{}, b{};
    solve(m.rig, m.at(first, t), a);
    solve(m.rig, m.at(second, u), b);
    for (int k = 0; k < m.rig.count; ++k)
        assert(length(a[k].at - b[k].at) < tolerance);
}
void anchors(const SCModel &m, const SCModel *shadow) {
    if (shadow) {
        for (int c : {SCIdle, SCRun, SCSleep, SCSpin, SCBelly, SCYawn}) {
            SCPortrait a{}, b{};
            sc_model_portrait(&m, c, .4, 0, 108, &a);
            sc_model_portrait(shadow, c, .4, 0, 108, &b);
            assert(std::abs(a.head.x - b.head.x) < 6 && std::abs(a.head.y - b.head.y) < 6);
        }
    }
    // Compare against the original float tracks at their own keyframes.
    // An interaction point is in local space, independently of the camera.
    for (int c :
         {SCIdle, SCSit,  SCLower, SCRise, SCLie,   SCSleep,  SCWake, SCQuick, SCLeft,   SCRight, SCBoth,
          SCYarn, SCGrip, SCCarry, SCType, SCStalk, SCPounce, SCLeap, SCCurl,  SCUncurl, SCRoll}) {
        const auto &clip = m.clips[c];
        for (int j = 0; j < clip.frames; ++j) {
            const double t = double(j) / (clip.frames - 1);
            const auto pose = m.at(c, t);
            Pose raw;
            const auto frame = m.tracks + (clip.first + j) * Pose::channels;
            std::copy_n(frame, Pose::channels, raw.values());
            for (int i = 0; i < 4; ++i) {
                if (c == SCPounce && raw.legs[i].paw.z > .21)
                    continue;
                assert(length(pose.legs[i].paw - raw.legs[i].paw) < 1e-6);
            }
        }
    }
    joined(m, SCCurl, 1, SCRoll, .15, .012);
    joined(m, SCUncurl, 0, SCRoll, .90, .012);
    joined(m, SCLower, 0, SCIdle, 0, .018);
    joined(m, SCLower, 1, SCSit, 0, .018);
    joined(m, SCRise, 0, SCSit, 0, .018);
    joined(m, SCRise, 1, SCIdle, 0, .018);
    joined(m, SCLie, 1, SCSleep, 0, .018);
    joined(m, SCWake, 0, SCSleep, 0, .018);
}
void stride(const SCModel &m, bool run, double shortStep, double middle, int hz) {
    const int c = run ? SCRun : SCWalk;
    const bool bunny = m.species == SCSpeciesRabbit;
    const Stride mixer{shortStep, middle};
    const int n = std::max(16, int(std::ceil(hz * m.clips[c].seconds)));
    const double step = m.clips[c].stride * mixer.lengthScale() / n;
    int planted[4]{}, flight = 0;
    auto previous = mixer.sample(m, run, 0);
    for (int k = 1; k <= n; ++k) {
        const auto p = mixer.sample(m, run, double(k) / n);
        int support = 0;
        for (int i = 0; i < 4; ++i) {
            const V3 now = p.legs[i].paw;
            const double floor = i < 2 ? .169 : .164;
            assert(now.z >= floor - 1e-6);
            for (int j = i + 1; j < 4; ++j)
                assert(length(now - p.legs[j].paw) > .315);
            if (now.z > floor + 1e-6)
                continue;
            ++planted[i];
            ++support;
            // In the rabbit's stance interval, the local foot travels back
            // precisely as fast as the body travels forward.
            const V3 was = previous.legs[i].paw;
            if (bunny && was.z <= floor + 1e-6) {
                assert(std::abs(now.y - was.y - step) < 1e-6);
                assert(std::abs(now.x - was.x) < 1e-6);
            }
        }
        if (bunny) {
            const auto l = p.legs[HindLeft].paw, r = p.legs[HindRight].paw;
            assert(length(l - V3{-r.x, r.y, r.z}) < 1e-7);
        }
        if (!support)
            ++flight;
        previous = p;
    }
    for (int count : planted)
        assert(count > 1);
    if (run && bunny)
        assert(flight >= n / 5 && flight < n / 2);
}
// A small pet can stand lower while sharing the walk/run contact clock.
// Check the actual packed contact points, not just their height.
void groveStride(const SCModel &m) {
    for (int clip : {SCWalk, SCRun, SCTiptoe, SCTrot, SCCanter}) {
        const auto &track = m.clips[clip];
        int swinging[4]{}, planted[4]{};
        for (int i = 0; i < track.frames - 1; ++i) {
            Pose raw;
            std::copy_n(m.tracks + (track.first + i) * Pose::channels, Pose::channels, raw.values());
            const auto p = m.at(clip, double(i) / (track.frames - 1));
            for (int j = 0; j < 4; ++j) {
                const auto &from = raw.legs[j], &to = p.legs[j];
                if (from.paw.z < (j < 2 ? .17 : .165)) {
                    ++planted[j];
                    assert(length(to.paw - from.paw) < 1.e-6 && length(to.toe - from.toe) < 1.e-6);
                } else if (to.paw.z > from.paw.z + .001)
                    ++swinging[j];
            }
        }
        for (int j = 0; j < 4; ++j) {
            assert(swinging[j] > 0);
            if (clip == SCWalk || clip == SCRun || clip == SCTiptoe)
                assert(planted[j] > 0);
        }
    }
}
void groveAct(const SCModel &m) {
    const auto at = [&](double t) { return m.at(SCPurr, t); };
    const auto voice = [&](double t) { return m.at(SCMeow, t); };
    const auto a = at(.338), b = at(.663);
    assert(a.blink[0] > .96 && b.blink[1] > .96);
    for (int k = 0; k <= 120; ++k) {
        const double t = k / 120.;
        const auto p = at(t);
        for (int c : {SCIdle, SCWalk, SCSit, SCListen, SCPurr})
            assert(m.at(c, t).jaw == 0.);
        assert(length(p.legs[0].paw - p.legs[1].paw) > .37);
        assert(length(p.head - p.chest) < .76);
        for (const auto &q : {p, voice(t)}) {
            Bones b{};
            solve(m.rig, q, b);
            for (int bone : {m.rig.arm[0], m.rig.arm[1], m.rig.forearm[0], m.rig.forearm[1],
                             m.rig.shin[0], m.rig.shin[1], m.rig.thigh[0], m.rig.thigh[1]})
                assert(b[bone].stretch.y > .59 && b[bone].stretch.y < 1.17);
        }
    }
    switch (m.species) {
    case SCSpeciesSquirrel:
        assert(a.legs[0].paw.z > 1.12 && b.legs[1].paw.z > 1.12);
        assert(voice(.218).jaw > .49 && voice(.422).jaw > .42 && voice(.728).jaw > .35);
        assert(voice(.307).jaw == 0 && voice(.58).jaw == 0);
        break;
    case SCSpeciesSkunk:
        assert(a.head.x - b.head.x > .37 && a.head.y < m.standing.head.y - .11);
        assert(voice(.301).head.z < m.standing.head.z - .069 && voice(.55).jaw < .08);
        break;
    case SCSpeciesHamster:
        assert(a.legs[0].paw.z - a.legs[1].paw.z > .192);
        assert(b.legs[1].paw.z - b.legs[0].paw.z > .192);
        assert(voice(.247).jaw > .46 && voice(.521).jaw > .41);
        assert(voice(.119).squeeze > voice(.247).squeeze + .091);
        break;
    case SCSpeciesGuineaPig:
        assert(a.face.x < -19 && b.face.x < -19 && b.head.z - m.standing.head.z > .095);
        assert(voice(.36).jaw > .48 && voice(.465).face.x < -20 && voice(.731).jaw > .38);
        break;
    case SCSpeciesWolf:
        assert(a.ears[0].x < m.standing.ears[0].x - 30 && a.head.x - b.head.x > .21);
        for (double t : {.32, .48, .67}) {
            const auto note = voice(t);
            assert(note.jaw > .69 && note.face.x < -32 && note.blink[1] > .96);
        }
        break;
    case SCSpeciesBear:
        assert(at(.234).legs[0].paw.x > .72 && at(.49).legs[0].paw.x < .29);
        assert(voice(.449).chest.z < m.standing.chest.z - .05);
        assert(voice(.34).jaw > .49 && voice(.62).jaw > .23);
        break;
    default:
        assert(false);
    }
    // These actions begin and end sitting. They cannot apply the
    // short-legged correction a second time on the way in or out.
    for (int c : {SCGroom, SCKnead, SCTailChase, SCYawn, SCScratch, SCStretch, SCYum}) {
        joined(m, c, 0, SCSit, 0, .002);
        joined(m, c, 1, SCSit, 0, .002);
    }
    groveStride(m);
}

void acting(const SCModel &m) {
    const bool fox = m.species == SCSpeciesFox;
    for (int c : {SCMeow, SCPurr}) {
        same(m.standing, m.at(c, 0));
        same(m.standing, m.at(c, 1));
        assert(std::strcmp(wildTitle(m, c), sc_model_clip(&m, c).title) == 0);
        for (int k = 0; k <= 180; ++k) {
            const Pose p = m.at(c, k / 180.);
            assert(length(p.turn) < 1e-6);
            const bool hands = forest::active(m) || m.species == SCSpeciesOtter ||
                               m.species == SCSpeciesHamster || m.species == SCSpeciesSquirrel ||
                               m.species == SCSpeciesBear;
            const int first = hands && c == SCPurr ? 2 : 0;
            for (int i = first; i < 4; ++i)
                assert(length(p.legs[i].paw - m.standing.legs[i].paw) < 1e-7);
        }
    }
    if (grove::active(m)) {
        groveAct(m);
        return;
    }
    if (river::active(m)) {
        const bool otter = m.species == SCSpeciesOtter;
        for (double t : {.08, .26, .52, .88})
            for (int c : {SCIdle, SCSit, SCWalk, SCRun, SCLoading, SCPurr})
                assert(m.at(c, t).jaw == 0);
        assert(m.at(SCMeow, otter ? .31 : .176).jaw > .43);
        const auto a = m.at(SCPurr, .315), b = m.at(SCPurr, .641);
        assert(a.blink[0] > .96 && b.blink[1] > .96);
        if (otter) {
            assert(a.legs[0].paw.z > .88 && a.legs[1].paw.z > .88);
            assert(length(a.legs[0].paw - a.legs[1].paw) > .315);
        } else {
            assert(a.head.x - b.head.x > .32 && a.back.z > .09);
        }
        return;
    }
    if (forest::active(m)) {
        const bool panda = m.species == SCSpeciesRedPanda;
        const auto affection = m.at(SCPurr, .29);
        const auto reply = m.at(SCPurr, .67);
        assert(affection.legs[0].paw.z > .46 && reply.legs[1].paw.z > .46);
        for (int k = 0; k <= 120; ++k) {
            const double t = k / 120.;
            for (int c : {SCIdle, SCWalk, SCRun, SCListen, SCPurr})
                assert(m.at(c, t).jaw == 0);
            const auto p = m.at(SCPurr, t);
            assert(length(p.legs[0].paw - p.legs[1].paw) > .38);
            assert(length(p.head - p.chest) < .78);
        }
        if (panda) {
            assert(affection.head.x > .12 && reply.head.x < -.12);
            assert(affection.blink[0] > .95 && reply.blink[1] > .95);
            const auto startle = m.at(SCRear, .31);
            for (int i : {0, 1})
                assert(startle.legs[i].paw.z > 1.8 && startle.legs[i].toe.x < -70);
            assert(m.at(SCMeow, .26).jaw > .58 && m.at(SCMeow, .55).jaw > .49);
        } else {
            // The hands wash in opposite circles, then raise the find.
            const auto a = m.at(SCPurr, .26), b = m.at(SCPurr, .33);
            assert(a.legs[0].paw.z - a.legs[1].paw.z > .21);
            assert(b.legs[1].paw.z - b.legs[0].paw.z > .21);
            assert(m.at(SCPurr, .777).legs[1].paw.z > 1);
            for (double t : {.19, .37, .66})
                assert(m.at(SCMeow, t).jaw > .34);
        }
        return;
    }
    assert(m.at(SCPurr, .28).blink[0] > .94);
    if (fox) {
        assert(m.at(SCMeow, .262).jaw > .84 && m.at(SCMeow, .519).jaw > .77);
        assert(m.at(SCMeow, .41).jaw < .1);
        assert(m.at(SCPounce, .346).offset.z > .27);
        for (int k = 0; k < 120; ++k) {
            const auto p = m.at(SCIdle, k / 120.);
            assert(p.jaw == 0 && p.tail[m.tailLength - 1].y > 0);
        }
    } else {
        assert(m.at(SCTailChase, .294).offset.z > .36);
        assert(m.at(SCTailChase, .536).offset.z > .20);
        assert(m.at(SCKnead, .28).legs[HindLeft].paw.z > .37);
        assert(m.at(SCKnead, .57).legs[HindLeft].paw.z > .35);
        for (int i : {0, 1})
            assert(m.at(SCGroom, .309).legs[i].paw.z > 1.23);
        for (int c : {SCIdle, SCSit, SCMeow, SCPurr}) {
            bool open = false;
            int pulses = 0;
            for (int k = 0; k < 180; ++k) {
                const double jaw = m.at(c, k / 180.).jaw;
                assert(jaw >= 0 && jaw <= .037);
                if (!open && jaw > .016)
                    ++pulses;
                open = jaw > .016;
            }
            assert(pulses >= 2);
        }
    }
}

// The skeleton alone cannot tell when the outer fur, a lop ear or a brush
// catches the ground. Skin representative extreme poses on the actual mesh.
void envelope(const SCModel &m, int clip, double t) {
    SCPortrait shot{};
    sc_model_portrait(&m, clip, t, -.8, 108, &shot);
    assert(shot.boneCount == m.rig.count);
    for (int i = 0; i < m.mesh.vertexCount; ++i) {
        const SCVertex &v = m.mesh.vertices[i];
        V3 at{};
        for (int j = 0; j < 4; ++j) {
            if (!v.weights[j])
                continue;
            const float *rows = shot.skin[v.bones[j]];
            const auto transform = [&](int k) {
                return rows[k] * v.position[0] + rows[k + 1] * v.position[1] +
                       rows[k + 2] * v.position[2] + rows[k + 3];
            };
            at = at + V3{transform(0), transform(4), transform(8)} * (v.weights[j] / 255.);
        }
        const double radial = std::hypot(at.x, at.y);
        assert(at.z > -.025 && radial < 2.38);
        assert(std::abs(at.z - 1.115) * .92718385 + .37460659 * radial < 2.38);
    }
}
void check(const SCModel &m, const SCModel *shadow) {
    const bool wild = grove::active(m) || river::active(m) || forest::active(m) ||
                      m.species == SCSpeciesRabbit || m.species == SCSpeciesFox;
    const bool original = !wild && !(m.speciesVersion && m.species == SCSpeciesDog);
    const Pose base = m.at(SCIdle, .04);
    for (int c = 0; c < SCClipCount; ++c) {
        Pose p = base;
        wildMotion(p, m, c, std::numeric_limits<double>::quiet_NaN());
        same(p, base);
        if (original) {
            wildMotion(p, m, c, .53);
            same(p, base);
            assert(wildTitle(m, c) == nullptr);
            continue;
        }
        if (forest::active(m) || grove::active(m)) {
            // A different coat or tail alone should not count as a new
            // performance. Check the trunk, face and ears against the
            // underlying rig at its original sample positions.
            const auto &track = m.clips[c];
            double change = 0;
            for (int i = 1; i < track.frames - 1; ++i) {
                const auto p = m.at(c, double(i) / (track.frames - 1));
                const float *v = m.tracks + (track.first + i) * Pose::channels;
                for (int j = 0; j < 31; ++j)
                    change = std::max(change, std::abs(p.values()[j] - v[j]));
            }
            assert(change > .01);
        }
        if (m.clips[c].loops)
            joined(m, c, 0, c, 1. - 1e-8, .0001);
        for (int hz : {30, 60, 120}) {
            const int n = int(std::ceil(m.clips[c].seconds * hz));
            for (int i = 0; i <= n; ++i) {
                const Pose q = m.at(c, double(i) / n);
                for (int j = 0; j < Pose::channels; ++j)
                    assert(std::isfinite(q.values()[j]));
            }
        }
    }
    if (original)
        return;
    anchors(m, shadow);
    if (wild) {
        acting(m);
        for (int hz : {30, 60, 120})
            for (double blend : {0., .5, 1.}) {
                stride(m, false, 0, blend, hz);
                stride(m, false, blend, 0, hz);
                stride(m, true, 0, blend, hz);
            }
    }
    if (grove::active(m) || !std::strcmp(m.name, "Brie")) {
        // Check support at the brief contacts between even sample times,
        // then follow the sweep of the fur through each whole action.
        envelope(m, SCHuddle, .363);
        envelope(m, SCTeeter, .743);
        envelope(m, SCTeeter, .871);
        envelope(m, SCBelly, .068);
        envelope(m, SCBelly, .104);
        envelope(m, SCRoll, .31);
        for (int c :
             {SCSpin,  SCTeeter,  SCTrip, SCRoll, SCBelly,     SCTimber, SCCoin,   SCCopter, SCGroom,
              SCKnead, SCLoading, SCYawn, SCRun,  SCCanter,    SCMeow,   SCPurr,   SCStar,   SCStretch,
              SCStalk, SCPounce,  SCLeap, SCGrip, SCTailChase, SCDuck,   SCHuddle, SCPuff,   SCEat})
            for (int n = 0; n <= 17; ++n)
                envelope(m, c, n / 17.);
    }
    for (double t : {.51, .548, .74, .856})
        envelope(m, SCSpin, t);
    for (double t : {.08, .32, .615, .71})
        envelope(m, SCRoll, t);
    for (double t : {.07, .53, .92})
        envelope(m, SCBelly, t);
    envelope(m, SCCurl, .708);
    envelope(m, SCCoin, .566);
    envelope(m, SCTimber, .68);
    envelope(m, SCCopter, .43);
    envelope(m, SCTrip, .588);
    envelope(m, SCLeap, .4);
    envelope(m, SCTailChase, .294);
    if (forest::active(m) || river::active(m) || grove::active(m))
        for (int c : {SCPurr, SCRear, SCListen, SCGroom, SCKnead})
            for (double t : {.18, .32, .49, .66, .81})
                envelope(m, c, t);
}
} // namespace
int main(int argc, char **argv) {
    assert(argc > 1);
    auto first = SCModel::open(argv[1]);
    assert(first);
    const SCModel *shadow = std::strcmp(first->name, "Shadow") == 0 ? first.get() : nullptr;
    for (int i = 1; i < argc; ++i) {
        auto next = i == 1 ? nullptr : SCModel::open(argv[i]);
        const SCModel *m = i == 1 ? first.get() : next.get();
        assert(m);
        check(*m, shadow);
        std::printf("%s · %s\n", m->name,
                    m->speciesVersion ? "movement and fur clearance passed" : "unchanged");
    }
}
