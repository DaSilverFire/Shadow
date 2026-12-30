#pragma once
// Six animals, one contact clock. Make the shoulders and hips carry the
// character of each gait. Keep planted toes, grip targets and pivots intact.
#include "ForestMotion.hpp"
#include <cstring>

namespace shadow::grove {
using detail::eased;
using forest::shut;
using forest::wave;
using forest::wrist;
using sprint_detail::arc;
using sprint_detail::beat;
using sprint_detail::mix;

inline bool active(const SCModel &m) {
    return m.species >= SCSpeciesSquirrel && m.species <= SCSpeciesBear;
}
struct Build {
    // Low resting posture, lateral rock, foot lift, reach, separation of
    // shoulder and hip beats, head carriage and the ear follow-through.
    double low, sway, lift, reach, delay, nod, ear;
};
inline Build style(SCSpecies s) {
    switch (s) {
    case SCSpeciesSquirrel:
        return {.041, .037, .092, .018, .22, .112, 11.};
    case SCSpeciesSkunk:
        return {.082, .082, .022, -.023, .15, .043, 5.};
    case SCSpeciesHamster:
        return {.174, .044, .033, .078, .094, .052, 7.};
    case SCSpeciesGuineaPig:
        return {.147, .068, .046, .05, .12, .066, 4.};
    case SCSpeciesWolf:
        return {.008, .04, .069, -.068, .204, .054, 9.};
    default:
        return {.031, .109, .078, .003, .265, .052, 4.};
    }
}

// Poses keyed over the seated bind already have shortened legs.
inline bool seated(int clip) {
    return clip == SCSit || clip == SCLoading || clip == SCYawn || clip == SCScratch ||
           clip == SCGroove || clip == SCKnead || clip == SCTailChase || clip == SCGroom ||
           clip == SCEat || clip == SCYum || clip == SCType || clip == SCPeek;
}

inline void carriage(Pose &p, SCSpecies s, int c, double t) {
    const auto k = style(s);
    const bool run = c == SCRun || c == SCCanter;
    const bool moving = run || c == SCTiptoe || c == SCWalk || c == SCTrot;
    const bool pocket = s == SCSpeciesHamster || s == SCSpeciesGuineaPig;
    const bool upright = s == SCSpeciesSquirrel;
    const double effort = !moving ? 0 : run ? 1 : c == SCTiptoe ? .36 : c == SCWalk ? .64 : .84;
    // All non-cyclic variations vanish at the join to the next action.
    const double live = moving ? 1. : beat(t, .021, .194, .798, .978);
    const double weight = moving ? effort : .24 * live;
    const double bob = wave(2 * t - .334) * weight;
    const double step = wave(t + .133) * weight, lag = wave(t + .133 - k.delay) * weight;
    const double roll = step * k.sway;
    double stand = 1;
    if (c == SCLower)
        stand = 1 - eased(.05, .91, t);
    if (c == SCRise)
        stand = eased(.04, .94, t);
    if (seated(c))
        stand = 0;
    if (c == SCLie || c == SCSleep || c == SCBelly || c == SCDream || c == SCResettle)
        stand = 0;
    if (c == SCQuick || c == SCWake)
        stand = eased(.15, .92, t);
    if (c == SCRoll || c == SCCurl || c == SCUncurl || c == SCTimber || c == SCCoin || c == SCCopter)
        return;
    // Let all four legs absorb a crouch before adding the extra drop
    // for shorter breeds. The pads keep their exact points of contact.
    if (!moving && c != SCIdle && c != SCListen)
        stand *= eased(.535, .871, std::min(p.hip.z, p.chest.z));
    const double low = stand * k.low;
    const double adjust = pocket ? .026 * stand : 0.;
    p.shiftHip({roll, .012 * lag - adjust * .51, -low * .85 + (.026 + k.nod * .12) * bob});
    p.shiftChest(
        {k.sway * lag, .013 * step + adjust, -low + .039 * wave(2 * t - .334 - k.delay) * weight});
    p.haunchTwist += roll * 113;
    p.bodyTwist += k.sway * lag * 93;
    p.back.z += .32 * low + (upright ? .113 : .034) * lag;
    p.head = p.head +
             V3{k.sway * .64 * lag, adjust + stand * k.reach, -low * (pocket ? 1.29 : 1.) + k.nod * bob};
    p.face = p.face + V3{.12 * low - 3.5 * bob, -3.6 * lag, -4.6 * step};
    if (!moving)
        return;
    p.face = {s == SCSpeciesWolf ? 3.5 + 3. * bob : 1.3 - 4.7 * bob, 5. * lag, (pocket ? 9. : 6.) * lag};
    p.squeeze += .017 * bob;
    p.gaze = {.17 * lag, .093 - .12 * bob, .53 + .17 * effort};
    for (int i = 0; i < 4; i++) {
        const double side = (i & 1) ? -1. : 1.;
        const double free = eased(i < 2 ? .192 : .185, .414, p.legs[i].paw.z) * effort;
        // A bear rolls off a broad flat pad, the squirrel tucks its wrists.
        p.shiftPaw(i,
                   {side * (s == SCSpeciesBear ? .062 : .013) * free, free * (i < 2 ? k.reach : -.019),
                    free * k.lift * (i < 2 || !upright ? 1. : .46)});
        p.legs[i].toe.x += (upright ? 23. : s == SCSpeciesBear ? 6. : 12.) * free;
        p.legs[i].toe.z += side * (s == SCSpeciesBear ? 16. : 7.) * free;
        if (i < 2)
            p.ears[i] = {(run ? -10. : 0.) + k.ear * wave(2 * t - .23 - .055 * i) * effort,
                         4.7 * side + 7. * lag, side * 5.1 * bob};
    }
    if (s == SCSpeciesWolf && run)
        p.jaw = .116 + .058 * wave(2 * t - .44);
}

inline void plume(Pose &p, SCSpecies s, int c, double t) {
    const bool squirrel = s == SCSpeciesSquirrel;
    const bool pocket = s == SCSpeciesHamster || s == SCSpeciesGuineaPig;
    if (pocket || s == SCSpeciesBear) {
        if (s == SCSpeciesGuineaPig)
            p.tailRoot = {0, .056, .008};
        else if (s == SCSpeciesHamster)
            p.tailRoot = {0, .31, -.024};
        else
            p.tailRoot = {0, .325, -.007};
        V3 curve{};
        // Keep the curl and uncurl clock on the two wheel joins.
        const double phase = c == SCCurl ? .15 * t : c == SCUncurl ? .90 + .10 * t : t;
        for (int i = 0; i < tailJoints; ++i) {
            curve = curve + V3{.033 * wave(phase - .044 * i), .15, .015};
            p.tail[i] = curve;
        }
        return;
    }
    forest::brush(p, s != SCSpeciesWolf, c, t);
    const bool run = c == SCRun || c == SCCanter;
    const bool gait = run || c == SCTiptoe || c == SCWalk || c == SCTrot;
    const bool sleeping = c == SCSleep || c == SCDream || c == SCBelly || c == SCResettle;
    if (sleeping || c == SCRoll || c == SCCurl || c == SCUncurl || c == SCCoin || c == SCTimber ||
        c == SCCopter)
        return;
    const bool wolf = s == SCSpeciesWolf;
    const double wind = gait ? 1 : beat(t, .018, .257, .783, .982);
    double amount = 1;
    if (c == SCLie)
        amount = 1 - eased(.04, .77, t);
    if (c == SCWake || c == SCQuick)
        amount = eased(.23, .95, t);
    if (c == SCSpin || c == SCTrip || c == SCTeeter)
        amount = 1 - beat(t, .006, .184, .82, .994);
    if (wolf) {
        if (seated(c) || c == SCLie || c == SCWake || c == SCQuick)
            return;
        if (c == SCStretch)
            amount = beat(t, .025, .24, .724, .971);
        if (c == SCLower)
            amount = 1 - eased(.035, .927, t);
        if (c == SCRise)
            amount = eased(.072, .957, t);
    }
    // Each tangent follows the previous one, including through the fold
    // over the back. The tip takes an extra third of a beat to catch up.
    V3 prior{}, curve{};
    const double span = wolf || run ? .152 : .166;
    for (int i = 0; i < tailJoints; i++) {
        const double u = (i + .5) / tailJoints;
        const double flick = wave(t - .285 * u) * wind, follow = wave(2 * t - .372 * u) * wind;
        // The squirrel lifts at the root, fans over its back, then curls
        // the last third of the plume down. Unfurl the tip in a sprint.
        const double flag = squirrel ? 1.03 * eased(.04, .42, u) + (run ? 1.66 : 2.12) * eased(.37, .995, u)
                                     : .92 * eased(.12, .58, u) + .91 * eased(.50, .985, u);
        const double fan = squirrel ? .68 + .14 * u : .771;
        const double yaw = wolf ? .38 + 1.38 * u + .29 * flick : fan + .23 * flick + .086 * follow;
        const double angle =
            wolf ? -.64 + .948 * eased(.22, .97, u) + .125 * follow + .218 * (run ? 1. : 0.)
                 : (squirrel ? .255 : .31) + flag -
                       (run    ? .655
                        : gait ? .166
                               : 0.) +
                       .108 * flick + .086 * follow;
        V3 tangent{std::sin(yaw) * std::cos(angle), std::cos(yaw) * std::cos(angle), std::sin(angle)};
        const auto old = p.tail[i], line = old - prior;
        curve = curve + sprint_detail::direction(mix(line, tangent * span, amount)) *
                            ((1. - amount) * length(line) + amount * span);
        p.tail[i] = curve;
        prior = old;
    }
}
inline void glance(Pose &p, SCSpecies s, int c, double t) {
    const bool waiting = c == SCLoading;
    const double a = arc(t, .075, .204, .421), b = arc(t, .435, .618, .844);
    const double up = beat(t, .044, .271, .731, .971);
    const double inspect = a - .708 * b;
    const double twitch = arc(t, .13, .18, .248) - arc(t, .689, .761, .869);
    if (waiting) {
        const double turn = wave(t), tip = wave(t - .24);
        p.gaze = {.88 * turn, .73 * tip, .7};
        p.face = p.face + V3{6.2 * turn, 4.3 * tip, -12.9 * turn};
        p.ears[1].z += 6. * wave(t - .146);
        return;
    }
    const bool tiny = s == SCSpeciesHamster || s == SCSpeciesGuineaPig;
    const double sniff = wave((tiny ? 7. : 3.) * t) * up;
    const auto k = style(s);
    p.head.x += .046 * inspect;
    p.head.z += .090 * up * (s == SCSpeciesSquirrel ? 1 : .28) + .019 * sniff;
    p.face = p.face +
             V3{-.027 * sniff - 4.6 * up, k.ear * inspect, (s == SCSpeciesWolf ? 16. : 9.) * inspect};
    p.gaze = mix(p.gaze, {.67 * inspect, .21 * sniff, .65}, up);
    p.ears[0].y += k.ear * twitch;
    p.ears[1].z -= 1.56 * k.ear * arc(t, .325, .411, .526);
    if (s == SCSpeciesBear) {
        p.head.z -= .077 * b;
        shut(p, beat(t, .492, .586, .621, .742));
    }
}
// Each animal makes its own sound. Keep the feet down and start from
// standing, since the voice may be added over a stride or a seated pose.
inline void call(Pose &p, const SCModel &m, double t) {
    p = m.standing;
    const auto s = m.species;
    const double draw = arc(t, .006, .119, .236);
    double a = arc(t, .089, .27, .463), b = arc(t, .438, .607, .812), extra = 0;
    double jaw = .51, pitch = -10, rise = .084, cheek = .34;
    if (s == SCSpeciesSquirrel) {
        // Two staccato clicks, a wait, a last longer call.
        a = arc(t, .094, .218, .296);
        b = arc(t, .317, .422, .547);
        extra = arc(t, .605, .728, .908);
        rise = .126;
        p.ears[1].y += 12 * arc(t, .482, .574, .827);
    } else if (s == SCSpeciesSkunk) {
        // Breathe through the nose, lower the muzzle and sniff twice.
        a = arc(t, .118, .301, .449);
        b = arc(t, .398, .55, .732);
        rise = -.074;
        jaw = .064;
        pitch = 6;
        cheek = .68;
        p.head.y -= .112 * (a + b);
        p.face.z += 11 * arc(t, .578, .755, .921);
    } else if (s == SCSpeciesHamster) {
        a = arc(t, .116, .247, .389);
        b = arc(t, .377, .521, .756);
        p.squeeze += .071 * draw - .046 * a + .058 * arc(t, .249, .361, .497);
        p.head.x += .062 * arc(t, .423, .633, .856);
        p.face.y += 11 * b;
        cheek = .72;
    } else if (s == SCSpeciesGuineaPig) {
        // A wheek slides up and holds, ending with a quieter answer.
        a = beat(t, .071, .316, .502, .669);
        b = arc(t, .582, .731, .867);
        rise = .154;
        pitch = -22;
        p.face.z -= 14 * arc(t, .287, .513, .733);
        p.ears[1].z += 17 * b;
    } else if (s == SCSpeciesWolf) {
        a = beat(t, .094, .311, .686, .921);
        b = 0;
        jaw = .704;
        pitch = -37;
        rise = .179;
        cheek = .967;
        p.head.y += .064 * a;
        p.face.x -= 3 * wave(3 * t) * a;
        p.ears[0].y += 13 * arc(t, .214, .6, .937);
    } else {
        // A bear's weight drops into the grunt. Air travels back up
        // through the shoulders a little after the muzzle closes.
        a = arc(t, .099, .34, .556);
        b = .59 * arc(t, .445, .621, .829);
        const double breath = arc(t, .157, .453, .804);
        p.shiftHip({-.044 * breath, 0, -.084 * breath});
        p.shiftChest({.025 * breath, -.041 * breath, -.101 * breath});
        p.head.z -= .11 * breath;
        p.face.y -= 11 * breath;
        cheek = .89;
    }
    const double voice = a + .87 * b + .75 * extra;
    const double lead = a - .69 * b;
    const double reply = arc(t, .566, .788, .978);
    p.shiftChest({.02 * lead, .039 * voice, .071 * voice - .037 * draw});
    p.head = p.head + V3{.059 * lead, .046 * voice, rise * voice - .066 * draw + .018 * reply};
    p.face = p.face + V3{pitch * voice + 7. * draw, 5. * lead, 6. * lead};
    p.ears[0].x -= 19 * voice;
    p.ears[1].x -= 14 * voice - 8 * reply;
    p.jaw = jaw * voice;
    shut(p, cheek * voice + .52 * draw);
}

inline bool reaches(SCSpecies s) {
    return s == SCSpeciesSquirrel || s == SCSpeciesHamster || s == SCSpeciesBear;
}

// A soft rise over the hocks. The hands leave one at a time as the
// weight shifts back. They return before the shoulders settle.
inline void gather(Pose &p, SCSpecies s, double t, double a, double b) {
    const bool bear = s == SCSpeciesBear, squirrel = s == SCSpeciesSquirrel;
    const double load = arc(t, .006, .092, .217);
    const double up = beat(t, .058, .247, .726, .953);
    const double opening = arc(t, .061, .201, .399) + .54 * arc(t, .68, .819, .951);
    const double putDown = arc(t, .81, .909, .984);
    const double turn = a - b, press = a + b;
    const double rustle = wave(6 * t) * beat(t, .219, .314, .677, .792);
    const double rise = bear ? .296 : squirrel ? .278 : .209;
    const double back = bear ? .512 : squirrel ? .472 : .409;
    p.shiftHip({.043 * turn, .044 * up, -.053 * load - (bear ? .233 : squirrel ? .193 : .127) * up});
    p.shiftChest({.056 * turn, back * up, rise * up - .071 * load - .052 * putDown});
    p.head = p.head + V3{(bear ? .119 : .081) * turn, (back + .059) * up,
                         (rise + .052) * up - .092 * press - .087 * load - .078 * putDown};
    p.face = p.face + V3{8 * press - 6 * opening, (bear ? -15. : 12.) * turn, -13 * turn};
    p.bodyTwist += 8. * turn;
    p.squeeze += (bear ? .031 : squirrel ? .022 : .073) * press;
    p.gaze = mix(p.gaze, {.44 * turn, -.59, .816}, up);
    for (int i = 0; i < 2; ++i) {
        const double sign = i ? -1. : 1.;
        const double lift = beat(t, .051 + .018 * i, .199 + .047 * i, .754 - .029 * i, .912 - .011 * i);
        double width = .189 + .122 * opening, forward = .647, height = 1.221 + .044 * sign * rustle;
        double roll = 46.;
        if (bear) {
            width = .248 + .564 * opening;
            forward = .516 + .134 * press;
            height = 1.16 + .116 * opening + .068 * sign * turn;
            roll = 61. - 41. * opening;
        } else if (!squirrel) {
            const double rub = i ? b : a;
            width = .405 + .137 * opening;
            forward = .589 + .071 * opening;
            height = .967 + .202 * rub + .058 * rustle;
            roll = 26. + 29 * press;
        }
        wrist(p, i, lift, {sign * width + .052 * turn, -forward, height - .122 * putDown},
              {-21 - 19 * opening, sign * roll, -sign * (41 + 12 * press)}, .065);
    }
}

inline void happy(Pose &p, const SCModel &m, double t) {
    p = m.standing;
    const auto s = m.species;
    const double settle = beat(t, .027, .228, .761, .982);
    const double a = arc(t, .118, .338, .509), b = arc(t, .458, .663, .869);
    const double turn = a - b, press = a + b;
    if (reaches(s)) {
        gather(p, s, t, a, b);
    } else if (s == SCSpeciesWolf) {
        // An easy greeting with both ears laid back and a soft chin lift.
        const double approach = arc(t, .041, .222, .499);
        p.shiftChest({.057 * turn, -.087 * settle, -.114 * approach});
        p.shiftHip({-.047 * turn, .03 * approach, .023 * turn});
        p.head = p.head + V3{.118 * turn, -.151 * press, .061 * press - .146 * approach};
        p.face = p.face + V3{-16. * press + 7. * approach, -14. * turn, 13. * turn};
        p.ears[0].x -= 34 * settle;
        p.ears[1].x -= 25 * settle;
    } else if (s == SCSpeciesSkunk) {
        // Brush past one side, then swing the plume after the other.
        p.shiftHip({-.055 * turn, 0, -.026 * settle});
        p.shiftChest({.058 * turn, -.049 * settle, -.058 * press});
        p.head = p.head + V3{.199 * turn, -.137 * press, -.092 * press};
        p.face = p.face + V3{9. * press, -13. * turn, -19. * turn};
        p.bodyTwist -= 7 * turn;
    } else {
        const double scratch = wave(7 * t) * beat(t, .182, .316, .692, .81);
        p.shiftChest({.041 * turn, -.06 * settle, .04 * press});
        p.head = p.head + V3{.074 * turn, -.083 * settle, .127 * press + .022 * scratch};
        p.face = p.face + V3{-22. * settle + 2.4 * scratch, -11. * turn, 8. * turn};
        p.squeeze += .05 * press;
    }
    shut(p, .997 * (beat(t, .154, .292, .357, .493) + beat(t, .507, .619, .698, .866)));
    p.ears[0].y -= 16 * a;
    p.ears[1].z += 18 * b;
    p.jaw = 0;
    if (s == SCSpeciesSquirrel || s == SCSpeciesSkunk || s == SCSpeciesWolf) {
        // Carry the movement down the brush rather than shearing the tip.
        const double trail = arc(t, .218, .46, .643) - arc(t, .568, .771, .978);
        V3 last{}, tip{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = (j + .5) / tailJoints;
            const V3 before = p.tail[j];
            const double turnAtTip = turn + (trail - turn) * u;
            const double lift = s == SCSpeciesWolf ? 7. * settle : 0.;
            auto r = matrix(turnBy(lift, 0, (s == SCSpeciesWolf ? 9. : -16.) * turnAtTip));
            tip = tip + r * (before - last);
            p.tail[j] = tip;
            last = before;
        }
    }
}
// Stance stays on the rig's contact clock. When a broad back rolls
// onto its side, that back becomes the support for the whole body.
inline void settle(Pose &p, const SCModel &m, int c, double t) {
    const auto s = m.species;
    const bool bear = s == SCSpeciesBear;
    const bool little = s == SCSpeciesGuineaPig || s == SCSpeciesHamster;
    const double angle = std::abs(std::remainder(p.turn.y, 360.));
    if (c == SCRoll || c == SCCurl || c == SCUncurl)
        p.offset.z += (bear ? .153 : little ? .085 : .029) * beat(angle, 23., 68., 117., 149.);
    if (c == SCCoin || c == SCTimber)
        p.offset.z += (bear ? .118 : little ? .046 : .0) * eased(27., 77., angle);
    if (c == SCTrip) {
        p.back.z += .041 * beat(t, .491, .644, .854, .931);
        p.head.z += (bear ? .074 : .058) * beat(t, .312, .421, .797, .891);
    }
    if (c == SCBelly && bear)
        p.head.z -= .036 * eased(88, 137, angle);
    if (c == SCDuck)
        p.back.z += .074 * beat(t, .048, .19, .731, .914);
    if (c == SCTeeter && (little || bear))
        p.offset.z += .073 * beat(t, .691, .729, .754, .805);
    if (c == SCSpin && bear)
        p.offset.z += .032 * beat(t, .778, .828, .869, .894);

    // Broader flanks settle onto the coat during a roll. Carry the
    // squirrel's hips clear when the plume swings overhead, before
    // correcting the individual tail joints against the same plane.
    if (s == SCSpeciesSquirrel) {
        if (c == SCSpin)
            p.offset.z += .128 * beat(t, .493, .581, .835, .922);
        if (c == SCBelly)
            p.offset.z += .096 * beat(t, .035, .147, .851, .963);
    }
    if (little) {
        if (c == SCPuff) {
            const double rise = beat(t, .38, .503, .646, .79);
            p.back.z += .041 * rise;
            p.shiftChest({0, 0, .032 * rise});
        }
        if (c == SCCopter)
            p.offset.z += .036 * beat(t, .414, .553, .793, .947);
        if (c == SCBelly)
            p.back.z += .014 * (1 - beat(t, .0, .085, .915, 1.));
    }
    if (s == SCSpeciesGuineaPig) {
        // Tuck the long coat under the haunch. Keep each foot planted.
        // These three performances already begin with the fitted sit.
        const bool inherited = c == SCGroom || c == SCKnead || c == SCTailChase;
        const double sit = c == SCLower ? eased(.11, .92, t) : c == SCRise ? 1 - eased(.08, .89, t)
                         : !inherited && (seated(c) || c == SCStretch) ? 1. : 0.;
        p.shiftHip({0, 0, .062 * sit});
        if (c == SCTrip || c == SCTeeter || c == SCPounce)
            p.offset.z += .034 * beat(t, .406, .555, .754, .852);
        if (c == SCBelly)
            p.offset.z += .052 * beat(t, .007, .044, .958, .994);
        if (c == SCRoll || c == SCCurl || c == SCUncurl)
            p.offset.z += .042 * beat(angle, 9., 45., 132., 167.);
    }

    const bool wolf = s == SCSpeciesWolf;
    if (!wolf && s != SCSpeciesSkunk && s != SCSpeciesSquirrel)
        return;
    // Softly lay the brush on the ground. Project the local gravity
    // direction through the roll so it stays against the floor.
    const auto r = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
    const V3 up{r.x.z, r.y.z, r.z.z};
    if (wolf && c == SCBelly)
        p.head = p.head + up * (.024 * beat(angle, 31., 56., 81., 124.));
    const double root = p.offset.z + p.pivot.z + dot(up, p.hip + p.tailRoot - p.pivot);
    // The chinchilla brush has a deeper layer of flexible tufts.
    const bool chinchilla = s == SCSpeciesSquirrel &&
        (!std::strcmp(m.name, "Nimbus") || !std::strcmp(m.name, "Lilac"));
    const double height = wolf ? .293 : s == SCSpeciesSkunk ? .443 : chinchilla ? .425 : .383;
    const double tuck = c == SCBelly ? 1. - .066 * beat(t, .018, .083, .91, .98) : 1.;
    for (auto &joint : p.tail) {
        joint = joint * tuck;
        const double gap = height - root - dot(up, joint);
        if (gap > 0.)
            joint = joint + up * (gap > .072 ? gap - .036 : gap * gap / .144);
    }
}
inline void play(Pose &p, const SCModel &m, int c, double t) {
    if (c == SCPurr) {
        happy(p, m, t);
        return;
    }
    if (c == SCMeow) {
        call(p, m, t);
        return;
    }
    const auto s = m.species;
    const bool heavy = s == SCSpeciesBear || s == SCSpeciesSkunk;
    if (c != SCYawn && c != SCEat)
        p.jaw = 0;
    switch (c) {
    case SCIdle:
    case SCListen:
    case SCLoading:
    case SCSit:
        glance(p, s, c, t);
        break;
    case SCWalk:
    case SCRun:
    case SCTiptoe:
    case SCTrot:
    case SCCanter:
        break;
    case SCLie:
    case SCSleep:
    case SCDream:
    case SCResettle:
    case SCBelly:
    case SCWake:
    case SCQuick:
        forest::rest(p, heavy, c, t);
        break;
    case SCKnead:
        forest::treat(p, m, heavy, t);
        break;
    case SCGroom:
        forest::groom(p, m, heavy, t);
        break;
    case SCTailChase:
        forest::investigate(p, m, s == SCSpeciesSquirrel, t);
        break;
    case SCStalk:
    case SCPounce:
        forest::hunt(p, heavy, c, t);
        break;
    case SCRear:
        forest::rear(p, heavy, t);
        break;
    default:
        forest::accents(p, heavy, c, t);
    }
    carriage(p, s, c, t);
    if (c == SCScratch) {
        // The foot stays on the cheek. Fold the knee halfway between
        // the hock and hip instead of stretching just the thigh.
        auto &leg = p.legs[HindLeft];
        const auto mid = (leg.root + leg.hock) * .5;
        const double raised = eased(.274, .595, leg.paw.z);
        const V3 knee = mid + V3{-.03, -.122, -.07};
        leg.bend = mix(leg.bend, knee, .91 * raised);
    }
    plume(p, s, c, t);
    settle(p, m, c, t);
}
inline const char *title(const SCModel &m, int clip) {
    // Idle, walk, run, affection, call and sleep share the same slot IDs.
    static constexpr const char *names[][6] = {
        {"Listen for acorns", "Tree steps", "Branch bound", "Snack stash", "Chitter", "Nest nap"},
        {"Sniff the trail", "Plume walk", "Scurry", "Nose lean", "Sniff", "Burrow nap"},
        {"Cheek twitch", "Tiny steps", "Wheel dash", "Cheek rub", "Peep", "Nest snooze"},
        {"Whisker twitch", "Waddle", "Popcorn run", "Chin scritch", "Wheek", "Haystack nap"},
        {"Catch a scent", "Trail walk", "Loping run", "Pack greeting", "Howl", "Den sleep"},
        {"Sniff for honey", "Lumber", "Gallop", "Bear hug", "Grunt", "Winter nap"}};
    static_assert(std::size(names) == SCSpeciesCount - SCSpeciesSquirrel);
    const auto &row = names[m.species - SCSpeciesSquirrel];
    switch (clip) {
    case SCIdle:
        return row[0];
    case SCWalk:
        return row[1];
    case SCRun:
        return row[2];
    case SCPurr:
        return row[3];
    case SCMeow:
        return row[4];
    case SCSleep:
        return row[5];
    case SCGroom:
        return "Wash face";
    case SCLoading:
        return "Watch the circle";
    case SCTailChase:
        return "Follow a scent";
    case SCKnead:
        return "Gather a treat";
    case SCBoop:
        return "Nose tap";
    default:
        return nullptr;
    }
}
} // namespace shadow::grove
