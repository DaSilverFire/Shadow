#pragma once
// Two more performances on the same foot clock. The panda rocks onto a
// supporting leg and carries its brush across the other side. The raccoon
// tests the floor with the wrists first and brings its nose down to follow.
#include "Sprint.hpp"

namespace shadow::forest {
using detail::eased;
using sprint_detail::arc;
using sprint_detail::beat;
using sprint_detail::direction;
using sprint_detail::mix;
using sprint_detail::tau;
inline bool active(const SCModel &m) {
    return m.species == SCSpeciesRedPanda || m.species == SCSpeciesRaccoon;
}
inline double wave(double turns) {
    return std::sin(tau * turns);
}
inline void shut(Pose &p, double amount) {
    for (double &lid : p.blink)
        lid += (1 - lid) * std::clamp(amount, 0., 1.);
}

// Turn the pad around a bend in the elbow, allowing just enough slide
// of the shoulder blade to keep an outstretched wrist connected.
inline void wrist(Pose &p, int i, double u, V3 target, V3 toe, double around = 0) {
    if (u <= 0)
        return;
    auto &arm = p.legs[i];
    const double s = i ? -1. : 1.;
    arm.paw = mix(arm.paw, target, u);
    arm.paw.x += 4 * s * around * u * (1 - u);
    arm.toe = mix(arm.toe, toe, u);
    const V3 d = arm.paw - arm.root, axis = direction(d), pole{.41 * s, .84, -.54};
    const double reach = std::max(.01, length(d));
    const double slide = std::clamp(reach - .754, 0., .131);
    const double span = reach - slide;
    const double a = std::clamp(.5 * span - .015 / span, .34 * span, .484 * span);
    const double b = std::min(.321, std::sqrt(.004 + std::max(0., .379 * .379 - a * a)));
    const auto elbow = arm.root + axis * (slide + a) + direction(pole - axis * dot(axis, pole)) * b;
    const double freedom = eased(0, .521, u);
    arm.root = arm.root + axis * (freedom * slide);
    arm.bend = mix(arm.bend, elbow, freedom);
}

inline void step(Pose &p, bool panda, int clip, double t) {
    const bool run = clip == SCRun || clip == SCCanter;
    const double effort = clip == SCTiptoe   ? .36
                          : clip == SCWalk   ? .68
                          : clip == SCTrot   ? .87
                          : clip == SCCanter ? .84
                                             : 1.;
    // Left hind support comes a little ahead of the left shoulder.
    const double haunch = wave(t + .198), shoulder = wave(t + .024);
    const double sway = run ? wave(t - .101) : haunch;
    const double landing = wave(2 * t + (run ? -.458 : -.38));
    const double reach = std::cos(tau * (t - .373));
    if (panda) {
        const double w = run ? .043 : .089;
        p.shiftHip({w * sway, .017 * reach, -.044 + .034 * landing});
        p.shiftChest({.065 * shoulder, .048, -.037 + .038 * landing});
        p.back.z += .061 - .037 * reach;
        p.bodyTwist += 9 * shoulder;
        p.haunchTwist += 13 * sway;
        p.head = p.head + V3{.051 * shoulder, .033, -.065 + .043 * wave(2 * t - .61)};
        p.face = {-3 + 3.6 * landing, 6.4 * shoulder, 5.7 * haunch};
    } else {
        const double find = run ? .44 : 1;
        p.shiftHip({.039 * sway, -.024, .024 * landing});
        p.shiftChest({-.026 * shoulder, -.058, -.109 - .036 * landing});
        p.back.z += .076 - .04 * reach;
        p.bodyTwist -= 6 * shoulder;
        p.head = p.head + V3{.097 * shoulder * find, -.067, -.161 - .035 * landing - .028 * find};
        p.face = {9 + 4 * landing, -4 * haunch, 11 * shoulder * find};
    }
    p.squeeze += .014 * landing;
    p.gaze = {.14 * shoulder, panda ? .173 : -.332, .54 + .26 * effort};
    for (int i = 0; i < 4; ++i) {
        const double s = i % 2 ? -1 : 1;
        const bool front = i < 2;
        const double up = eased(.204, .457, p.legs[i].paw.z) * effort;
        p.shiftPaw(i, {s * (panda ? .057 : -.019) * up, (front ? (panda ? .036 : -.091) : .027) * up,
                       (panda ? .052 : -.026) * up});
        p.legs[i].toe.x += (front ? (panda ? 16 : 28) : 7) * up;
        p.legs[i].toe.z += s * (panda ? 12 : -8) * up;
        if (front) {
            const double tap = wave(2 * t - .062 * s);
            p.ears[i] = {(run ? -12 : 1) + 5 * tap, s * (panda ? 10 : 2) + 5 * shoulder,
                         s * 5 * landing};
        }
    }
}

inline void listen(Pose &p, bool panda, int clip, double t) {
    const bool still = clip == SCIdle;
    const bool high = clip == SCLoading;
    const bool sudden = clip == SCListen;
    const double u = beat(t, 0, .144, .852, 1);
    const double left = beat(t, .084, .272, .344, .523);
    const double right = beat(t, .446, .626, .709, .898);
    const double tilt = panda ? left - .83 * right : .73 * left - right;
    const double pulse = arc(t, .277, .373, .485) + .71 * arc(t, .539, .61, .708);
    const double up = sudden ? beat(t, .054, .231, .718, .95) : left;
    const double smell = arc(t, .176, .293, .473) + .84 * arc(t, .486, .593, .751);
    const double eye = beat(t, .011, .117, .329, .416) - beat(t, .401, .491, .67, .834);
    const double nose = smell * (.81 + .19 * wave(t * (sudden ? 6. : 12.)));
    const double watch = high ? u : 0;
    if (panda) {
        p.shiftHip({.075 * tilt, .014 * up, (still || sudden ? -.041 : .007) * right});
        p.shiftChest({.104 * tilt, -.041 * right, .046 * up - .044 * right});
        p.head.x = p.head.x * (1 - u) + .153 * tilt;
        p.head.y -= .062 * right;
        p.head.z += .037 * up - .067 * right - .043 * pulse;
        p.face = mix(p.face, {-5 - 9 * up + 8 * right - 13 * watch, 14 * tilt, 17 * tilt}, u);
        p.bodyTwist += 6 * tilt;
        p.back.z += .039 * right;
    } else {
        const double low = (still ? .162 : .113) * nose * (high ? .4 : 1.);
        p.shiftHip({-.038 * tilt, .023 * up, .026 * smell});
        p.shiftChest({.056 * tilt, -.079 * smell, .049 * right - .52 * low});
        p.head.x = p.head.x * (1 - u) + .129 * tilt;
        p.head.y -= .142 * nose;
        p.head.z -= low - .078 * right;
        p.face = mix(p.face, {10 * nose - 14 * right - 20 * watch, -12 * tilt, 26 * tilt}, u);
        p.bodyTwist -= 5 * tilt;
    }
    p.gaze = mix(p.gaze,
                 {.91 * eye,
                  (high    ? .89
                   : panda ? .39 * up
                           : -.67 * nose) +
                      .19 * right,
                  .69 * up + .48 * right},
                 u);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        const double ring = arc(t, .074 + .393 * i, .132 + .393 * i, .221 + .393 * i);
        p.ears[i] = mix(
            p.ears[i],
            {7 * up - 13 * ring + 8 * s * tilt, s * (6 + 9 * ring) + 7 * tilt, 14 * eye - 9 * s * up},
            u);
        p.blink[i] *= 1 - u;
    }
    shut(p, .969 * arc(t, .747, .804, .888));
}

// A pair of rising whistles or three short, uneven chitters. This one is
// also applied as a difference to a moving pose, so keep all feet down.
inline void call(Pose &p, const SCModel &m, bool panda, double t) {
    p = m.standing;
    const double first = panda ? arc(t, .124, .26, .411) : arc(t, .107, .19, .288);
    const double next = panda ? arc(t, .371, .55, .747) : arc(t, .281, .37, .476);
    const double third = panda ? 0 : arc(t, .534, .66, .779);
    const double phrase = beat(t, .028, .161, .713, .979);
    const double note = first + .89 * next + .74 * third;
    const double after = arc(t, .271, .402, .524) + .62 * arc(t, .594, .727, .87);
    const double side = first - next + .5 * third;
    p.shiftChest({.026 * side, -.046 * note, .064 * note - .041 * after});
    p.head = p.head + V3{.062 * side, -.076 * note, (panda ? .149 : .087) * note - .053 * after};
    p.face = p.face + V3{(panda ? -19 : -10) * note + 6 * after, 10 * side, 8 * phrase - 6 * third};
    p.jaw = (panda ? .62 : .49) * note;
    p.gaze = {.43 * side, .51 * note, .74 * phrase};
    shut(p, (panda ? .96 : .44) * arc(t, .487, .592, .729));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        p.ears[i] =
            p.ears[i] + V3{10 * phrase - 17 * after, s * (14 * after - 8 * first), -11 * s * note};
    }
}

inline void hug(Pose &p, const SCModel &m, double t) {
    p = m.standing;
    const double load = arc(t, .007, .098, .251), up = beat(t, .089, .266, .742, .914);
    const double nestle = beat(t, .184, .286, .37, .491) + .91 * beat(t, .48, .648, .708, .847);
    const double sway = arc(t, .169, .314, .504) - arc(t, .478, .668, .854);
    const double release = arc(t, .697, .807, .881);
    const double down = arc(t, .851, .932, 1);
    p.shiftHip({.048 * sway, .068 * up, -.291 * up - .05 * load});
    p.shiftChest({.086 * sway, .588 * up, .259 * up - .14 * load - .078 * down});
    p.head = p.head + V3{.157 * sway, .698 * up - .071 * nestle,
                         .229 * up - .106 * nestle - .222 * load - .106 * down};
    p.face = p.face + V3{-13 * up + 15 * nestle, -22 * sway, 15 * sway};
    p.bodyTwist -= 8 * sway;
    p.back.z += .076 * up;
    p.squeeze = .057 * nestle;
    p.gaze = {.46 * sway, -.82 * load, .816 * up};
    shut(p, beat(t, .202, .282, .366, .488) + beat(t, .506, .596, .738, .879));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        const double u = beat(t, .064 + .019 * i, .223 + .029 * i, .744 + .043 * i, .937 + .022 * i);
        const double wrap = (1 - .84 * nestle) * up;
        wrist(p, i, u,
              {s * (.258 + .264 * wrap + .094 * release) + .05 * sway, -.509 - .069 * wrap,
               1.122 + .091 * s * sway + .106 * release},
              {18 - 32 * wrap, -s * (53 + 18 * nestle), s * (19 - 44 * nestle)}, .12);
        p.ears[i] = p.ears[i] + V3{-12 * nestle + 11 * release, s * 16 * nestle + 9 * sway, 13 * sway};
    }
}

inline void wash(Pose &p, const SCModel &m, double t) {
    p = m.standing;
    const double up = beat(t, .023, .191, .786, .972);
    const double rinse = beat(t, .139, .218, .721, .832);
    const double lift = arc(t, .648, .777, .896);
    const double turn = tau * (t - .26) / .14;
    const double rub = std::cos(turn) * rinse;
    const double circle = std::sin(turn) * rinse;
    const double think = arc(t, .677, .776, .933);
    p.shiftHip({-.036 * circle, .037 * up, -.358 * up});
    p.shiftChest({.044 * circle, .482 * up, .067 * up + .071 * lift});
    p.head = p.head + V3{.069 * circle + .073 * think, .533 * up - .072 * lift,
                         -.021 * up - .037 * rub + .135 * think};
    p.face = p.face + V3{14 * rinse - 17 * think, 6 * circle + 14 * think, -7 * circle - 17 * think};
    p.gaze = {.37 * circle, -.86 * rinse, .857 * think};
    p.bodyTwist += 6 * circle;
    shut(p, .92 * arc(t, .741, .806, .884));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        const double u = beat(t, .061 + .026 * i, .174 + .019 * i, .829 + .011 * i, .958 + .021 * i);
        const double kneel = wave((t - .225) / .14 + .22 * i) * rinse;
        wrist(p, i, u,
              {s * (.218 + .064 * lift) + .041 * circle, -.618 + s * .118 * circle - .126 * lift,
               .752 + .13 * s * rub + .362 * lift},
              {32 + 31 * kneel, -s * (32 + 21 * lift), -s * (16 + 14 * kneel)}, .048);
        p.ears[i].x += 9 * think - 11 * rinse;
        p.ears[i].y += s * 6 * rub;
    }
}

// Groom from the seated anchor. The panda combs behind one ear with a
// wrist. The raccoon cups both hands, then draws them down over its mask.
inline void groom(Pose &p, const SCModel &m, bool panda, double t) {
    p = m.at(SCSit, 0.);
    const double go = beat(t, .031, .197, .748, .944);
    const double a = arc(t, .154, .3, .454), b = arc(t, .446, .594, .761);
    const double comb = a + b;
    const double tip = panda ? comb : a - b;
    p.shiftChest({.074 * tip, -.069 * go, -.093 * go});
    p.head = p.head + V3{.107 * tip, -.102 * go, -.162 * go + .055 * comb};
    p.face = p.face + V3{14 * go, -16 * tip, panda ? -18 * comb : -7 * go};
    shut(p, beat(t, .129, .231, .667, .86));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        const double lift = beat(t, .057 + .033 * i, .231 + .03 * i, .695 + .04 * i, .89 + .052 * i);
        if (panda && i)
            continue;
        wrist(p, i, lift,
              panda ? V3{.726 + .033 * comb, -.646, 1.197 + .304 * comb}
                    : V3{s * (.222 + .177 * comb) + .062 * tip, -1.083, .955 + .372 * comb},
              {61, -s * (12 + 34 * comb), -12 * s}, .089);
        p.ears[i] = p.ears[i] + V3{-15 * go - 10 * comb, s * 24 * comb, 11 * tip};
    }
}

// Bring a found object to the mouth, nibble, look around, and stow it.
// The two wrists do different work rather than taking turns on the floor.
inline void treat(Pose &p, const SCModel &m, bool panda, double t) {
    p = m.at(SCSit, 0.);
    const double scoop = arc(t, .026, .146, .296);
    const double regard = beat(t, .181, .319, .651, .822);
    const double pause = arc(t, .445, .526, .612);
    const double nibble = beat(t, .273, .342, .619, .706) * (.5 + .5 * wave((panda ? 9 : 13) * t));
    const double save = arc(t, .718, .801, .938);
    const double work = scoop + save;
    p.shiftChest({.059 * pause, -.114 * work, -.166 * work + .038 * regard});
    p.head = p.head + V3{.081 * pause, -.177 * work - .105 * regard,
                         -.283 * work - .104 * regard + .054 * nibble};
    p.face = p.face + V3{12 * work + 9 * regard - 5 * nibble, -11 * pause, 26 * pause - 7 * regard};
    p.gaze = {.81 * pause, -.76 * work - .5 * regard, .79 * pause};
    p.jaw = (panda ? .39 : .24) * nibble;
    shut(p, .977 * arc(t, .601, .669, .761));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.,
                     lift = beat(t, .027 + .044 * i, .155 + .011 * i, .754 + .048 * i, .929 + .022 * i);
        const double hand = panda ? s * .115 : .076 * wave(6 * t + .27 * i);
        const double height = .336 + (.686 + hand + .051 * nibble) * regard + .039 * pause;
        wrist(p, i, lift,
              {s * (.234 + .083 * work), -.91 - .128 * regard, height + (panda ? .026 : .149) * scoop},
              {11 + 39 * regard, -s * (21 + 29 * regard), -14 * s}, .061);
        p.ears[i].z += s * 13 * pause;
        p.ears[i].x += 6 * nibble - 12 * work;
    }
}

inline void investigate(Pose &p, const SCModel &m, bool panda, double t) {
    p = m.at(SCSit, 0.);
    const double see = beat(t, .014, .144, .694, .86);
    const double a = arc(t, .153, .224, .321) + .86 * arc(t, .32, .396, .476);
    const double b = arc(t, .527, .581, .676) + .72 * arc(t, .673, .767, .866);
    const double pick = a + b;
    const double turn = panda ? see : a - b;
    const double own = beat(t, .264, .412, .628, .785);
    const double hold = panda ? own : pick;
    p.shiftChest({.09 * turn, -.109 * hold, -.117 * hold});
    p.head = p.head + V3{.147 * turn, -.135 * hold, -.249 * hold - .083 * see};
    p.face = p.face + V3{18 * hold, 13 * turn, (panda ? 45 : 22) * turn};
    p.gaze = {.72 * turn, -.88 * hold, .91 * see};
    p.bodyTwist += 13 * turn;
    shut(p, .95 * arc(t, .753, .824, .899));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        const double u = i ? b : a;
        const double reach = panda ? (i ? .31 * b : pick) : u;
        wrist(p, i, reach, {s * (panda ? .721 : .412), panda ? -.509 : -.996, .582 - .193 * u},
              {22 + 11 * u, -s * 15, 21 * s}, .082);
        p.ears[i].x += 11 * u - 9 * hold;
        p.ears[i].y += s * 16 * u;
    }
}

inline void rear(Pose &p, bool panda, double t) {
    // This clock is also scrubbed by the two-finger rise. Keep the hip
    // and grounded heel trajectories from the gesture, even in reverse.
    const double reveal = beat(t, .093, .214, .396, .526);
    const double quiver = wave(7 * t) * reveal;
    const double eye = arc(t, .374, .455, .54);
    p.head.z -= .044 * reveal;
    p.face = p.face + V3{5 * reveal, (panda ? 3 : 8) * quiver, (panda ? 5 : 15) * quiver};
    p.gaze = {.53 * quiver, .21 * reveal, .97 * reveal};
    p.jaw = (panda ? .31 : .154) * arc(t, .158, .254, .41);
    shut(p, .94 * eye);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        wrist(p, i, reveal,
              panda ? V3{s * (.704 + .04 * quiver), -.373, 1.897 + s * .039 * quiver}
                    : V3{s * (.276 + .114 * quiver * s), -.624, 1.493 + s * .081 * quiver},
              panda ? V3{-94, 19 * s, 12 * s} : V3{21, -55 * s, -11 * s});
        p.ears[i] = p.ears[i] + V3{-14 * reveal, s * (16 * reveal + 6 * quiver), 11 * quiver};
    }
}

inline void rest(Pose &p, bool panda, int clip, double t) {
    const double calm = clip == SCLie                           ? eased(.348, .974, t)
                        : clip == SCQuick                       ? 1 - eased(.0, .529, t)
                        : clip == SCWake                        ? 1 - eased(.021, .326, t)
                        : clip == SCResettle || clip == SCBelly ? 1 - beat(t, .009, .092, .884, .983)
                                                                : 1.;
    const double drowse = clip == SCSleep || clip == SCDream ? arc(t, .103, .438, .861) : 0;
    const double twitch = clip == SCDream ? arc(t, .249, .346, .447) + .7 * arc(t, .436, .503, .58) : 0;
    p.head = p.head + V3{(panda ? .046 : -.039) * calm, (panda ? .033 : -.039) * calm,
                         .049 * calm + .021 * drowse};
    p.face =
        p.face + V3{-3 * calm, panda ? -9 * calm : 3 * calm, (panda ? 14 : -13) * calm + 8 * twitch};
    p.shiftChest({0, 0, .016 * drowse});
    p.back.z += .026 * drowse;
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        p.ears[i] = p.ears[i] + V3{-(panda ? 26 : 13) * calm, s * (8 * calm + 13 * twitch), 11 * twitch};
    }
}

inline void hunt(Pose &p, bool panda, int clip, double t) {
    const bool look = clip == SCStalk;
    const double creep = look ? 1 : 1 - eased(.062, .226, t);
    const double find = look ? wave(t) : 0;
    const double sniff = look ? .5 - .5 * std::cos(2 * tau * t) : 0;
    const double lift = look ? 0 : arc(t, .133, .321, .569);
    const double tap = look ? 0 : arc(t, .445, .592, .766);
    p.offset.z += (panda ? .212 : .116) * lift;
    p.shiftHip({(panda ? .123 : -.071) * find, .022 * creep, .058 * lift});
    p.shiftChest({.064 * find, -.047 * sniff, .037 * creep - .068 * tap});
    p.head = p.head + V3{.097 * find, -.089 * sniff, .073 * creep - .12 * tap};
    p.face = p.face + V3{8 * creep + 11 * tap, (panda ? 10 : -7) * find, (panda ? 9 : 18) * find};
    p.gaze = {.79 * find, -.67 * tap - .31 * creep, .77 * creep + .43 * lift};
    shut(p, .85 * tap);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1. : 1.;
        const double free = eased(.211, .45, p.legs[i].paw.z);
        p.shiftPaw(i,
                   {(panda ? .11 : -.072) * s * lift * free, -.101 * free * lift, .061 * free * lift});
        p.ears[i].x += 11 * (s * find - lift);
    }
}

inline void accents(Pose &p, bool panda, int c, double t) {
    const double a = beat(t, .002, .174, .766, .999);
    const double b = wave(2 * t) * a;
    const double side = wave(t) * a;
    const double spring = arc(t, .23, .391, .61);
    if (c == SCLeft || c == SCRight || c == SCBoth || c == SCBoop) {
        const double sign = c == SCLeft ? 1 : c == SCRight ? -1 : 0;
        p.face = p.face + V3{(panda ? -5 : 8) * spring, sign * (panda ? 9 : -7) * a, sign * 11 * spring};
        p.head.y -= (panda ? .032 : .079) * spring;
        p.ears[sign < 0 ? 1 : 0].x -= 17 * spring;
        p.ears[sign > 0 ? 1 : 0].z += 9 * side;
    } else if (c == SCGrip || c == SCCarry || c == SCType || c == SCYarn || c == SCPeek) {
        p.face = p.face + V3{(panda ? -5 : 9) * a, (panda ? 8 : 4) * side, (panda ? 5 : 11) * b};
        p.head.x += .064 * side;
        p.head.z += .043 * b;
        p.ears[0].x += 9 * b;
        p.ears[1].y -= 10 * side;
    } else if (c == SCStretch || c == SCYawn || c == SCEat || c == SCYum || c == SCScratch) {
        p.face = p.face + V3{(panda ? -6 : 5) * a, 10 * side, 9 * b};
        p.head.y -= .068 * a;
        p.ears[1].x -= 17 * a;
        if (c == SCYum || c == SCEat) {
            const double chew = .5 + .5 * wave(t * (panda ? 3 : 4));
            p.jaw = .339 * chew * a;
            p.head.z -= .04 * chew * a;
        }
    } else if (c == SCGroove || c == SCWobble || c == SCPerk) {
        p.shiftChest({(panda ? .079 : .037) * side, 0, .046 * b});
        p.head = p.head + V3{.099 * side, 0, .072 * b};
        p.face.y += (panda ? 17 : 9) * side;
        p.ears[0].y += 13 * b;
        p.ears[1].x -= 11 * b;
    } else if (c == SCSpin || (c >= SCTrip && c <= SCTimber) || c == SCRoll || c == SCCurl ||
               c == SCUncurl) {
        const double wheel = c == SCRoll     ? 1
                             : c == SCCurl   ? eased(0, .878, t)
                             : c == SCUncurl ? 1 - eased(.021, 1, t)
                                             : 0;
        const double shake =
            c == SCRoll || c == SCCurl || c == SCUncurl ? wheel : arc(t, .516, .661, .887);
        p.face.y += (panda ? 6 : -4) * shake;
        p.ears[0].z += 11 * shake;
        p.ears[1].x -= 8 * shake;
        p.jaw *= .36;
    } else {
        // Slow bridges pick up the shoulder roll, while the held poses
        // look towards a hand without changing any of the control points.
        p.head.x += (panda ? .051 : .039) * side;
        p.face.y += (panda ? 8 : -11) * b;
        p.face.z += (panda ? 5 : -9) * side;
        p.ears[0].x -= 12 * a;
        p.ears[1].z += 14 * b;
    }
}

// Distribute a turn down the entire brush. During the gathered part of a
// tumble the pelvis must fit through a much smaller opening, so fold the
// free end towards the rump before turning it over.
inline void brush(Pose &p, bool panda, int c, double t) {
    double seat = 0, curl = 0, fold = 0;
    switch (c) {
    case SCSit:
    case SCLoading:
    case SCYawn:
    case SCScratch:
    case SCTailChase:
    case SCKnead:
    case SCGroom:
    case SCEat:
    case SCYum:
    case SCGroove:
    case SCType:
    case SCPeek:
        seat = 1;
        break;
    case SCStretch:
        seat = 1 - beat(t, .025, .24, .724, .971);
        break;
    case SCLower:
        seat = eased(.142, .863, t);
        break;
    case SCRise:
        seat = 1 - eased(.094, .806, t);
        break;
    case SCLie:
        seat = 1;
        curl = eased(.262, .968, t);
        break;
    case SCSleep:
    case SCDream:
        seat = curl = 1;
        break;
    case SCBelly:
        seat = curl = 1;
        fold = beat(t, .011, .077, .916, .979);
        break;
    case SCWake:
        seat = curl = 1 - eased(.03, .446, t);
        break;
    case SCQuick:
        seat = curl = 1 - eased(.024, .671, t);
        break;
    case SCResettle:
        seat = curl = 1 - beat(t, .041, .32, .707, .982);
        break;
    case SCPurr:
        seat = (panda ? .53 : .77) * beat(t, .031, .247, .752, .958);
        break;
    case SCRoll:
        fold = 1;
        break;
    case SCCurl:
        fold = eased(0, .961, t);
        break;
    case SCUncurl:
        fold = 1 - eased(.047, .918, t);
        break;
    case SCSpin:
        fold = beat(t, .358, .533, .823, .943);
        break;
    case SCCoin:
        fold = beat(t, .261, .434, .772, .953);
        break;
    case SCTimber:
        fold = beat(t, .392, .596, .779, .941);
        break;
    default:
        break;
    }
    if (c == SCTailChase && panda)
        curl = beat(t, .106, .228, .811, .964);
    const bool run = c == SCRun || c == SCCanter;
    const bool gait = run || c == SCWalk || c == SCTiptoe || c == SCTrot;
    const double ready = gait ? 1 : beat(t, .019, .174, .788, .989);
    const double wind = gait                           ? panda ? .31 : .2
                        : c == SCIdle || c == SCListen ? .52
                        : c == SCPurr                  ? .63
                                                       : .21;
    const double quick = run ? 1. : gait ? .42 : 0.;
    p.tailRoot = mix(V3{0, .313, .092 - .127 * seat}, p.tailRoot, fold);
    V3 curve{};
    const auto rotation = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
    const V3 up{rotation.x.z, rotation.y.z, rotation.z.z};
    const double base = p.offset.z + p.pivot.z + dot(up, p.hip + p.tailRoot - p.pivot);
    for (int j = 0; j < tailJoints; ++j) {
        const double u = (j + .5) / tailJoints;
        const double pulse = ready * wind * wave(t - (panda ? .096 : .158) - u * (panda ? .274 : .152));
        const double ripple = ready * wave(2 * t - .354 * u);
        const double guide = (panda ? .576 : .358) + (panda ? 1.65 : 1.84) * u;
        const double wrap = .597 + .37 * curl + (2.31 + .318 * curl) * eased(0, .94 - .274 * curl, u);
        const double yaw = (1 - seat) * guide + seat * wrap + pulse * (.42 + .45 * u);
        const double stream = (panda ? -.551 : -.186) + quick * .332 +
                              (panda ? 1.19 : .787) * eased(.36, .95, u) + .61 * pulse + .095 * ripple;
        const double rest = -.151 + .34 * eased(.51, .98, u) + .178 * pulse;
        const double rise = stream + (rest - stream) * seat;
        const double span = (panda ? .151 : .155) + .015 * seat + .036 * curl - .014 * quick;
        curve =
            curve +
            V3{std::sin(yaw) * std::cos(rise), std::cos(yaw) * std::cos(rise), std::sin(rise)} * span;
        V3 q = mix(curve, p.tail[j] * (1 - .041 * fold), fold);
        const double gap = (panda ? .359 : .319) - base - dot(up, q);
        if (gap > 0)
            q = q + up * (gap > .12 ? gap - .06 : gap * gap / .24);
        p.tail[j] = q;
    }
}

inline void play(Pose &p, const SCModel &m, int c, double t) {
    const bool panda = m.species == SCSpeciesRedPanda;
    // A canine head is the rig for these meshes, but neither animal pants.
    p.jaw = c == SCYawn ? p.jaw : .0;
    switch (c) {
    case SCIdle:
    case SCSit:
    case SCLoading:
    case SCListen:
        listen(p, panda, c, t);
        break;
    case SCWalk:
    case SCRun:
    case SCTiptoe:
    case SCTrot:
    case SCCanter:
        step(p, panda, c, t);
        break;
    case SCPurr:
        if (panda)
            hug(p, m, t);
        else
            wash(p, m, t);
        break;
    case SCMeow:
        call(p, m, panda, t);
        break;
    case SCGroom:
        groom(p, m, panda, t);
        break;
    case SCKnead:
        treat(p, m, panda, t);
        break;
    case SCTailChase:
        investigate(p, m, panda, t);
        break;
    case SCRear:
        rear(p, panda, t);
        break;
    case SCLie:
    case SCSleep:
    case SCWake:
    case SCQuick:
    case SCDream:
    case SCBelly:
    case SCResettle:
        rest(p, panda, c, t);
        break;
    case SCStalk:
    case SCPounce:
        hunt(p, panda, c, t);
        break;
    default:
        accents(p, panda, c, t);
    }
    const double tilt = std::abs(std::remainder(p.turn.y, 360.));
    if (c == SCRoll || c == SCCurl || c == SCUncurl)
        p.offset.z += .068 * eased(29, 81, tilt);
    if (c == SCSpin || c == SCCoin || c == SCTimber)
        p.offset.z += .038 * eased(49, 85, tilt);
    brush(p, panda, c, t);
}

inline const char *title(const SCModel &m, int c) {
    const bool panda = m.species == SCSpeciesRedPanda;
    switch (c) {
    case SCIdle:
        return panda ? "Balance" : "Snuffle";
    case SCWalk:
        return panda ? "Waddle" : "Soft steps";
    case SCRun:
        return panda ? "Loping run" : "Scurry";
    case SCSit:
        return panda ? "Sway" : "Keep watch";
    case SCLoading:
        return panda ? "Watch the leaves" : "Watch the glint";
    case SCSleep:
        return panda ? "Brush blanket" : "Tucked in";
    case SCWake:
        return panda ? "Stretch awake" : "Wake and sniff";
    case SCLeft:
        return panda ? "Left paw" : "Left tap";
    case SCRight:
        return panda ? "Right paw" : "Right tap";
    case SCBoth:
        return panda ? "Paw pat" : "Two hands";
    case SCPurr:
        return panda ? "Branch hug" : "Paw wash";
    case SCStretch:
        return panda ? "Branch stretch" : "Back stretch";
    case SCMeow:
        return panda ? "Twitter" : "Chitter";
    case SCListen:
        return panda ? "Listen for leaves" : "Hear a rustle";
    case SCGroom:
        return panda ? "Comb an ear" : "Wash cheeks";
    case SCTiptoe:
        return panda ? "Tiny steps" : "Sneak";
    case SCTrot:
        return panda ? "Brisk waddle" : "Quick steps";
    case SCCanter:
        return panda ? "Lope" : "Scamper";
    case SCGrip:
        return panda ? "Clasp" : "Pinch and pull";
    case SCTailChase:
        return panda ? "Catch the brush" : "Treasure hunt";
    case SCKnead:
        return panda ? "Bamboo snack" : "Stash a snack";
    case SCDream:
        return panda ? "Branch dream" : "Dream of treasure";
    case SCStalk:
        return panda ? "Study a leaf" : "Search";
    case SCPounce:
        return panda ? "Branch leap" : "Quick grab";
    case SCPerk:
        return panda ? "Startle" : "What's that?";
    case SCEat:
        return panda ? "Nibble" : "Taste";
    case SCYum:
        return panda ? "Chew" : "Munch";
    case SCRear:
        return panda ? "Paws up" : "Inspect";
    case SCStar:
        return panda ? "Leap for leaves" : "Spring up";
    case SCBoop:
        return "Nose tap";
    default:
        return nullptr;
    }
}
} // namespace shadow::forest
