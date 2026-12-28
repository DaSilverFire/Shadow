#pragma once
// A gallop across the desktop. The caller advances the stride and moves
// the root. The four support intervals come from the pet's own run cycle.
#include "Model.hpp"
#include <cstring>

namespace shadow {
namespace sprint_detail {
constexpr double tau = 6.283185307179586;
inline bool woodland(const SCModel &m) {
    return m.species >= SCSpeciesSquirrel && m.species <= SCSpeciesBear;
}
inline bool shortLegs(const SCModel &m) {
    return m.species == SCSpeciesHamster || m.species == SCSpeciesGuineaPig;
}
inline double unit(double x) {
    return std::isfinite(x) ? std::clamp(x, 0., 1.) : 0.;
}
inline V3 mix(V3 a, V3 b, double t) {
    return a + (b - a) * t;
}
inline V3 direction(V3 v) {
    return v * (1 / std::max(1e-7, length(v)));
}

// From above, a vertical tail vanishes into the silhouette. Carry it
// behind the heels, following the pelvis with a delay down the chain.
// Keep a husky's curl and drive a bobtail from its base.
inline void stream(Pose &p, const SCModel &m, double w, double speed) {
    const int count = std::clamp(m.tailLength, 1, tailJoints);
    const bool bob = count <= 5;
    const bool curl = m.dog && m.standing.tail[count - 1].y < -.1;
    const double sign = m.standing.tail[count - 1].x < -.3 ? -1 : 1;
    const bool panda = m.species == SCSpeciesRedPanda, raccoon = m.species == SCSpeciesRaccoon;
    const bool plume = m.species == SCSpeciesSquirrel || m.species == SCSpeciesSkunk;
    const bool wolf = m.species == SCSpeciesWolf;
    const double extent = panda ? .127 : raccoon ? .122 : bob ? .155 : m.dog ? .112 : .113;
    V3 from{}, point{};
    for (int j = 0; j < tailJoints; ++j) {
        const V3 old = p.tail[j];
        const double u = std::min(1., (j + 1.) / count);
        const double trail = w - (m.dog ? 1.51 : 2.48) * u;
        const double tip = detail::eased(.56, 1, u);
        const double sweep = wolf      ? .42 + .64 * u + .36 * std::sin(trail)
                             : plume   ? .27 + .42 * u + .46 * std::sin(trail - .36)
                             : panda   ? .34 + .91 * u + .39 * std::sin(trail - .31)
                             : raccoon ? .158 + .72 * u + .42 * std::sin(trail)
                             : m.dog   ? .31 + .13 * tip + (bob ? .67 : .48) * std::sin(trail)
                                       : .654 + .626 * tip + .249 * std::sin(trail - .47);
        const double rise =
            plume     ? .22 - .23 * std::sin(.5 * tau * u) + .59 * tip + .19 * std::cos(trail)
            : wolf    ? .12 - .19 * std::sin(.5 * tau * u) + .24 * tip + .19 * std::cos(trail - .9)
            : panda   ? .19 - .37 * std::sin(.5 * tau * u) + .31 * tip + .27 * std::cos(trail)
            : raccoon ? .24 + .35 * tip + .22 * std::sin(trail - 1.68)
                      : .265 - .27 * speed - .37 * std::sin(.5 * tau * u) + .34 * tip +
                            (m.dog ? .22 : .28) * std::cos(trail - 1.42) + (curl ? 1.83 * tip : 0);
        V3 tangent{sign * std::sin(sweep) * std::cos(rise), std::cos(sweep) * std::cos(rise), std::sin(rise)};
        tangent = direction(mix(tangent, direction(old - from), .21 - .092 * speed));
        point = point + tangent * (j < count ? extent : .074);
        p.tail[j] = point;
        from = old;
    }
}

// The shoulder blade moves forward on a long extension. Retain a bent
// elbow and let the forepaw fold in before it passes the hock.
inline void foreleg(Leg &arm, double sign) {
    const V3 line = arm.paw - arm.root;
    const double distance = length(line);
    const V3 axis = direction(line);
    const double reach = std::clamp(distance - .755, 0., .144);
    arm.root = arm.root + axis * reach;
    const double span = std::max(.01, distance - reach);
    const V3 pole{.23 * sign, -axis.z, axis.y};
    const V3 bend = direction(pole - axis * dot(axis, pole));
    const double along = std::clamp(.5 * span - .015 / span, .35 * span, .486 * span);
    const double depth = std::min(.289, std::sqrt(.005 + std::max(0., .379 * .379 - along * along)));
    arm.bend = arm.root + axis * along + bend * depth;
}
// A folded hock on the gather and a firm ankle on push-off. Solve
// the two hind joints after the foot and pelvis have moved.
inline void hindleg(Leg &leg, double sign, double kick) {
    const double back = detail::eased(-.18, .62, leg.paw.y - leg.root.y);
    leg.hock = leg.paw + V3{.016 * sign, .123 - .067 * back, .128 + .082 * back - .024 * kick};
    const V3 line = leg.hock - leg.root;
    const double span = length(line);
    const V3 axis = direction(line);
    const double draw = std::clamp(span - .747, 0., .103);
    leg.root = leg.root + axis * draw;
    const V3 pole{.29 * sign, -.91, -.09};
    const V3 forward = direction(pole - axis * dot(axis, pole));
    const double lengthToKnee = .466 * (span - draw);
    const double depth = std::min(.282, std::sqrt(.009 + std::max(0., .369 * .369 - lengthToKnee * lengthToKnee)));
    leg.bend = leg.root + axis * lengthToKnee + forward * depth;
}
} // namespace sprint_detail

inline double sprintElevation(double speed) {
    return (52. + 6. * sprint_detail::unit(speed)) * (sprint_detail::tau / 360.);
}

inline Pose sprintPose(const SCModel &m, double phase, double speed) {
    const double t = std::isfinite(phase) ? phase - std::floor(phase) : 0;
    const double fast = sprint_detail::unit(speed);
    const double w = sprint_detail::tau * t;
    Pose p = m.at(SCRun, t);
    // The trunk gathers above the haunches, then uncoils. Dogs lead
    // with the chest, cats lengthen the spine and keep the nose lower.
    const double stretch = std::cos(w - 2.338);
    const double bound = std::cos(2 * w - 4.713);
    const double drive = .47 + .53 * fast;
    const double swing = std::sin(w - .905) * drive;
    const double push = drive * stretch;
    const double spring = (.042 + .043 * fast) * bound;
    p.shiftHip({-.071 * swing, .031 * push, .032 * drive + .049 * push + .57 * spring});
    p.shiftChest({.045 * swing, -.029 * fast - .041 * push, spring - .067 * fast});
    p.head = p.head + V3{.086 * swing, -.064 * drive - .062 * push,
                           (m.dog ? -.105 : -.164) * drive + .063 * std::cos(2 * w - 5.18)};
    p.face = p.face + V3{(m.dog ? 5 : 12) * drive - 4 * push, 7 * swing, 6 * swing};
    p.haunchTwist -= 8 * swing;
    p.bodyTwist += 7 * swing;
    p.back.z -= (m.dog ? .041 : .102) * push;
    p.squeeze = std::clamp(p.squeeze - .032 * push, -.08, .128);
    p.gaze.y = .88;
    p.gaze.z = .95;
    if (!sprint_detail::woodland(m))
        p.jaw = m.dog ? .73 + .15 * std::sin(w - 1.467) : .118 * fast * (1 - stretch);
    if (m.species == SCSpeciesFox)
        p.jaw = .104 + .074 * std::sin(w - 1.41);
    if (m.species == SCSpeciesRabbit)
        p.jaw = .018 - .017 * std::cos(2 * w);
    const bool panda = m.species == SCSpeciesRedPanda;
    const bool raccoon = m.species == SCSpeciesRaccoon;
    if (sprint_detail::shortLegs(m)) {
        // The ribcage stays supported through a deep gather.
        const double recoil = .061 * fast * (.5 - .5 * bound);
        p.shiftChest({0, 0, recoil});
        p.head.z += .69 * recoil;
    } else if (m.species == SCSpeciesOtter || m.species == SCSpeciesFerret) {
        const bool otter = m.species == SCSpeciesOtter;
        p.jaw = 0;
        p.shiftHip({(otter ? -.052 : .017)*swing, .037*stretch, .026*bound});
        p.shiftChest({.023*swing,-.046*stretch,otter ? .026 : -.011});
        p.head = p.head+V3{.034*swing,-.048*stretch,.032*bound};
        p.bodyTwist += (otter ? 6 : -8)*swing;
    } else if (panda || raccoon) {
        // A heavy counter-swing of the pelvis, or a low quick skitter.
        // Neither species opens into the dog's pant.
        p.jaw = 0;
        p.shiftHip({(panda ? -.073 : .032) * swing, 0, .024 * bound});
        p.shiftChest({.021 * swing, 0, panda ? .031 : -.016});
        p.head = p.head + V3{(panda ? .038 : -.054) * swing, 0, panda ? .031 : -.027};
        p.face.z += (panda ? 6 : -9) * swing;
        p.bodyTwist += (panda ? 7 : -5) * swing;
    }
    for (int i = 0; i < 2; ++i) {
        const double s = i == 0 ? 1 : -1;
        const double flap = std::sin(w - 1.91 + .323 * s);
        const double late = std::sin(2 * w - 2.227 + .26 * s);
        if (m.species == SCSpeciesRabbit) {
            // Sweep the leaves behind the head in the air. Lop tips are
            // already below their hinges, so let them trail more lightly.
            const double longEar = 1 - .70 * m.earDrop;
            p.ears[i] = p.ears[i] + V3{-21 * drive + 7 * late, s * (12 * drive - 6 * late), 7 * swing} * longEar;
        } else p.ears[i] = p.ears[i] + (m.dog
            ? V3{10 * late - 15 * drive, s * (21 * flap - 10 * drive), s * (7 * late - 11 * swing)}
            : V3{8 + 6 * flap, s * (16 * drive + 5 * late), 13 * swing});
        // The airborne pads swing outside the ribs where they can be
        // seen in a rear view. Do not slide or retime a planted paw.
        auto &arm = p.legs[i];
        const double rise = detail::eased(.169, .389, arm.paw.z);
        // Fold forward before the corresponding heel comes through.
        const double gather = rise * detail::eased(-.508, -.126, arm.paw.y);
        const double fan = (.258 + .139 * fast + (raccoon ? .052 : 0.)) * rise - .081 * gather;
        V3 swingOut{s * fan, -.055 * rise * drive - .249 * gather, rise * (.083 * drive - .077 * push)};
        // These runs already carry the airborne paw farther forward.
        // Fold the wrist across the long reach without retiming contact.
        if (sprint_detail::woodland(m))
            swingOut.y += .099 * fast * rise * detail::eased(-.864, -1.308, arm.paw.y);
        p.shiftPaw(i, swingOut);
        arm.toe.x -= 21 * rise * drive;
        arm.toe.z += 14 * s * rise;
        sprint_detail::foreleg(arm, s);
        auto &hind = p.legs[i + 2];
        const double kick = detail::eased(.164, .421, hind.paw.z);
        const double out = (.089 + .113 * fast) * kick;
        p.shiftPaw(i + 2, {s * out, (.044 + .132 * stretch) * kick * drive, .099 * kick * drive});
        hind.toe.x += (m.dog ? 32 : 44) * kick;
        hind.toe.z += s * 13 * kick;
        sprint_detail::hindleg(hind, s, kick);
    }
    sprint_detail::stream(p, m, w, fast);
    return p;
}

namespace sprint_detail {
inline double beat(double t, double a, double b, double c, double d) {
    return detail::eased(a, b, t) * (1 - detail::eased(c, d, t));
}
inline double arc(double t, double a, double b, double c) {
    return beat(t, a, b, b, c);
}

inline void touch(Pose &p, double shut, double open) {
    for (auto &lid : p.blink)
        lid = std::max(lid, shut);
    p.jaw = std::max(p.jaw, open);
}

inline void settleTail(Pose &p, double t, double amount, double lateral, double down) {
    // Let the tip finish turning after the base. In the shorter coats
    // the first third of the same motion is visible.
    V3 from{}, aim{}, tip{};
    for (int i = 0; i < tailJoints; ++i) {
        const double u = (i + 1.) / tailJoints;
        const double lag = std::sin(tau * t - 2.41 * u);
        const V3 point = p.tail[i] + V3{1.43 * lateral * lag, -.162 * amount, -down + .074 * amount * lag} * u;
        // Let the curve flex, keeping the painted tip close to its
        // natural length, even when it sweeps across a tight hook.
        const double rest = length(p.tail[i] - from);
        const double span = std::clamp(length(point - aim), .65 * rest, 1.08 * rest);
        tip = tip + direction(point - aim) * span;
        from = p.tail[i];
        aim = point;
        p.tail[i] = tip;
    }
}

inline void brake(Pose &p, bool dog, double t) {
    const double stop = beat(t, .082, .268, .566, .824);
    const double dip = arc(t, .211, .384, .536);
    const double up = arc(t, .371, .539, .776);
    const double blink = arc(t, .25, .353, .461);
    const double check = arc(t, .613, .769, .905);
    const double shake = std::sin(tau * 3.1 * t) * arc(t, .176, .294, .619);
    p.shiftHip({.057 * shake, -.045 * stop, -.239 * stop - .062 * dip});
    p.shiftChest({-.058 * shake, .108 * stop - .081 * dip, -.111 * stop - .124 * dip});
    p.head = p.head + V3{-.113 * shake + .091 * check, .195 * stop - .138 * dip,
                           -.054 * stop - .198 * dip + .098 * up};
    p.face = p.face + V3{-17 * stop + 23 * dip, -14 * check + 7 * shake, 11 * shake + 9 * check};
    p.back.z += .081 * stop;
    p.squeeze += .054 * dip;
    p.gaze = p.gaze + V3{.66 * check, -.58 * stop, .87 * stop};
    touch(p, blink, (dog ? .82 : .37) * stop);
    for (int i = 0; i < 2; ++i) {
        const double s = i == 0 ? 1 : -1;
        const double local = t - .073 * i;
        const double skid = beat(local, .076, .258, .526, .701);
        const double lift = arc(local, .538, .602, .704);
        const double tap = arc(local, .618, .704, .801);
        p.ears[i] = p.ears[i] + V3{(dog ? 33. : 22.) * dip - 18 * up, s * (16 * dip - 12 * check), -11 * shake};
        p.shiftPaw(i, {s * (.241 * skid + .043 * lift), -.328 * skid, .178 * lift});
        p.legs[i].toe = p.legs[i].toe + V3{-26 * lift, 0, 19 * s * skid};
        p.shiftPaw(i + 2, {s * .142 * stop, -.063 * stop, .105 * tap});
        p.legs[i + 2].toe.z += 12 * s * stop;
    }
    settleTail(p, t * (dog ? 3.43 : 1.58), stop, (dog ? .37 : .26) * stop, .093 * dip + .085 * stop);
}

inline void slide(Pose &p, bool dog, double t) {
    const double low = beat(t, .116, .294, .732, .926);
    const double hit = arc(t, .242, .314, .395);
    const double peek = arc(t, .348, .457, .589);
    const double shake = beat(t, .495, .543, .677, .762);
    const double wave = tau * (dog ? 8.6 : 7.65) * (t - .502);
    const double nod = shake * std::sin(wave);
    const double delayed = shake * std::sin(wave - 1.28);
    const double push = arc(t, .715, .834, .967);
    p.shiftHip({-.044 * nod, -.073 * low, -.239 * low - .036 * hit + .077 * push});
    p.shiftChest({.042 * nod, .034 * low, -.277 * low - .037 * hit});
    p.head = p.head + V3{.096 * nod - .052 * peek, -.123 * low,
                         -.591 * low - .038 * hit + .076 * peek + .079 * shake};
    p.face = p.face + V3{3 * low - 10 * peek, 11 * nod + 8 * peek, (dog ? 20 : 15) * nod};
    p.squeeze += .077 * hit;
    p.back.z -= .017 * low;
    touch(p, std::max(shake, beat(t, .244, .301, .37, .459)), (dog ? .54 : .29) * peek);
    for (int i = 0; i < 2; ++i) {
        const double s = i == 0 ? 1 : -1;
        const double reach = beat(t, .123, .282, .679 + .055 * i, .864 + .055 * i);
        const double step = arc(t - .051 * i, .698, .764, .866);
        p.ears[i] = p.ears[i] + V3{17 * low + 12 * hit - 7 * shake, 15 * s * low - 22 * delayed, 16 * delayed};
        p.shiftPaw(i, {s * (.331 * reach + .058 * hit), -.374 * reach, .136 * step});
        p.legs[i].toe.z += s * 33 * reach;
        p.shiftPaw(i + 2, {s * .274 * low, .211 * low, .053 * push});
        p.legs[i + 2].toe.z += s * 53 * low;
    }
    settleTail(p, t * 3.12, low, .273 * low, .179 * low);
}

inline void bounce(Pose &p, bool dog, double t) {
    const double compress = arc(t, .063, .187, .309);
    const double jump = arc(t, .232, .392, .551);
    const double tuck = arc(t, .254, .36, .484);
    const double land = arc(t, .474, .587, .742);
    const double follow = arc(t, .598, .738, .899);
    const double glance = arc(t, .622, .813, .973);
    p.offset.z += (dog ? .312 : .378) * jump;
    p.shiftHip({.027 * tuck, .059 * jump, -.153 * compress - .154 * land});
    p.shiftChest({-.045 * tuck, -.043 * jump, -.208 * compress - .201 * land + .056 * follow});
    p.head = p.head + V3{-.101 * jump + .099 * glance, -.038 * jump, -.28 * compress - .257 * land + .107 * follow};
    p.face = p.face + V3{9 * compress - 11 * jump + 9 * land, -13 * jump + 12 * glance, 9 * glance};
    p.gaze = p.gaze + V3{.7 * glance, .8 * jump, .81 * jump};
    p.squeeze += .058 * land - .032 * jump;
    touch(p, arc(t, .493, .563, .638), (dog ? .82 : .39) * jump);
    for (int i = 0; i < 2; ++i) {
        const double s = i == 0 ? 1 : -1;
        const double flare = arc(t - .023 * i, .313, .456, .59);
        const double lift = tuck * (i == 0 ? 1 : .77);
        p.ears[i] = p.ears[i] + V3{-18 * flare + 18 * land, 18 * s * flare, s * 14 * glance};
        p.shiftPaw(i, {s * (.18 * jump + .107 * land), -.187 * jump, .354 * lift + .127 * jump});
        p.legs[i].toe.x -= 48 * lift;
        p.shiftPaw(i + 2, {s * .103 * jump, .076 * jump, .177 * jump});
        p.legs[i + 2].toe.x += 19 * jump;
    }
    settleTail(p, t * (dog ? 3.5 : 1.7), jump, .223 * jump, .341 * jump);
}
} // namespace sprint_detail

// Keep runningPhase advancing through the turn into the stop. Each
// landing hands the exact standing pose back to the idle clock.
inline Pose sprintFinish(const SCModel &m, int ending, double t, double runningPhase) {
    t = sprint_detail::unit(t);
    if (!t)
        return sprintPose(m, runningPhase, 0.);
    Pose p = m.at(SCIdle, 0.);
    if (t >= 1.)
        return p;
    if (ending == 2)
        sprint_detail::slide(p, m.dog, t);
    else if (ending == 3)
        sprint_detail::bounce(p, m.dog, t);
    else
        sprint_detail::brake(p, m.dog, t);
    if (sprint_detail::woodland(m)) {
        // Absorb the stop over the paws. Let the short legs fold only
        // through their available travel, keeping the original pad targets.
        const bool little = sprint_detail::shortLegs(m);
        const double slide = ending == 2 ? sprint_detail::beat(t, .116, .294, .732, .926) : 0.;
        const double stop = ending == 1 ? sprint_detail::beat(t, .082, .268, .566, .824) : 0.;
        const double support = little ? .145 : m.species == SCSpeciesSkunk ? .063 : .023;
        const double dip = little && ending == 1 ? sprint_detail::arc(t, .211, .384, .536) : 0.;
        const double recoil = support * slide + .064 * dip;
        p.shiftChest({0, 0, recoil});
        p.head.z += .79 * recoil;
        if (little)
            p.shiftHip({0, 0, .116 * slide + .069 * stop});
        if (m.species == SCSpeciesSkunk)
            p.shiftHip({0, 0, .025 * slide});
        p.jaw *= m.species == SCSpeciesWolf ? .24 : 0.;
    } else if (m.species == SCSpeciesRabbit) {
        const double low = ending == 2 ? sprint_detail::beat(t, .116, .294, .732, .926) : 0;
        p.shiftHip({0, .031 * low, .105 * low});
        p.shiftChest({0, 0, .07 * low});
        p.head.z += .074 * low;
        p.jaw *= .093;
        for (int i = 0; i < 2; ++i) {
            const double flick = sprint_detail::arc(t-.048*i, .55, .69, .845);
            p.ears[i].x += (-25 * low + 16 * flick) * (1 - .77 * m.earDrop);
        }
    } else if (m.species == SCSpeciesFox)
        p.jaw *= .33;
    else if (m.species == SCSpeciesRedPanda || m.species == SCSpeciesRaccoon ||
             m.species == SCSpeciesOtter || m.species == SCSpeciesFerret) {
        const bool panda = m.species == SCSpeciesRedPanda;
        const double check = sprint_detail::arc(t, .471, .617, .762);
        const double look = sprint_detail::arc(t, .665, .781, .943);
        const double tumble = sprint_detail::beat(t, .114, .29, .716, .942);
        p.jaw = 0;
        p.face = p.face + V3{-5 * look, (panda ? 16 : -7) * check, (panda ? -9 : 16) * look};
        p.head = p.head + V3{(panda ? .063 : -.05) * check, -.036 * look, .038 * check};
        p.ears[0].x += 12 * look;
        p.ears[1].y -= 13 * check;
        // The thick brush floats just above the floor on a skid.
        const double base = p.hip.z + p.tailRoot.z + p.offset.z;
        for (auto &v : p.tail) {
            const double gap = (panda ? .361 : .324) - base - v.z;
            if (gap > 0)
                v.z += tumble * (gap > .136 ? gap - .068 : gap * gap / .272);
        }
    }
    if (m.species == SCSpeciesWolf ||
        (m.species == SCSpeciesFox && (!std::strcmp(m.name, "Radar") || !std::strcmp(m.name, "Rowan") ||
                                       !std::strcmp(m.name, "Sage") || !std::strcmp(m.name, "Birch")))) {
        // The longer brushes of wolves and foxes trail the compressed
        // pelvis. Curl just the low links over the floor during braking.
        const double base = p.hip.z + p.tailRoot.z + p.offset.z;
        const double settle = sprint_detail::beat(t, .054, .203, .767, .974);
        V3 previous{}, out{};
        for (auto &q : p.tail) {
            const double gap = .341 - base - q.z;
            V3 step = q - previous;
            previous = q;
            if (gap > 0)
                q.z += settle * (gap > .134 ? gap - .067 : gap * gap / .268);
            // A link compressed against the floor bends outward. Keep
            // enough space between adjacent tufts for the next turn.
            const double dz = q.z - out.z;
            const double across = std::hypot(step.x, step.y);
            const double width = std::sqrt(std::max(0., .086 * .086 - dz * dz));
            const double spread = std::max(1., width / std::max(1.e-8, across));
            q = out = V3{out.x + step.x * spread, out.y + step.y * spread, q.z};
        }
    }
    const double stop = detail::eased(.017, .231, t);
    if (stop < 1) {
        const Pose run = sprintPose(m, runningPhase, 0.);
        V3 target[tailJoints];
        std::copy_n(p.tail, tailJoints, target);
        for (int i = 0; i < Pose::channels; ++i)
            p.values()[i] = run.values()[i] + stop * (p.values()[i] - run.values()[i]);
        // The first third of the tail turns before the tip. Carry
        // the curve through the rise even on a reversed hook.
        V3 a{}, b{}, out{};
        for (int i = 0; i < tailJoints; ++i) {
            const double u = (i + 1.) / tailJoints;
            const double turn = stop - .64 * u * stop * (1 - stop);
            const V3 line = sprint_detail::mix(run.tail[i] - a, target[i] - b, turn);
            const V3 rise = V3{0, .023, .117} * (turn * (1 - turn));
            const V3 tip = line + rise;
            const double span = length(tip);
            const double reach = std::max(span, .071);
            out = out + (span > .0001 ? tip * (reach / span) : V3{0, 0, reach});
            p.tail[i] = out;
            a = run.tail[i];
            b = target[i];
        }
    }
    const double settle = 1 - detail::eased(.841, 1, t);
    // As a low shoulder passes over the paw, an average of the two
    // elbow positions can collapse the forearm. Fold along the current
    // shoulder-to-pad line sooner, then blend back into the resting pose.
    const bool little = sprint_detail::shortLegs(m);
    const double bend = little ? detail::eased(.0, .37, stop) : stop;
    for (int i = 0; i < 2; ++i) {
        auto &arm = p.legs[i];
        const auto old = arm;
        sprint_detail::foreleg(arm, i == 0 ? 1 : -1);
        arm.bend = sprint_detail::mix(old.bend, arm.bend, bend * settle);
        arm.root = sprint_detail::mix(old.root, arm.root, stop * settle);
        if (m.species == SCSpeciesRabbit) {
            auto &leg = p.legs[i + 2];
            const auto before = leg;
            sprint_detail::hindleg(leg, i == 0 ? 1 : -1, 0);
            leg.bend = sprint_detail::mix(before.bend, leg.bend, stop * settle);
            leg.hock = sprint_detail::mix(before.hock, leg.hock, stop * settle);
            leg.root = sprint_detail::mix(before.root, leg.root, stop * settle);
        }
    }
    return p;
}
} // namespace shadow
