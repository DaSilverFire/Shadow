#pragma once
// The species share a skeleton, floor units and cursor targets. Vary
// the performance here, before contact solving and the inertial hand-off.
#include "ForestMotion.hpp"
#include "RiverMotion.hpp"
#include "GroveMotion.hpp"
#include <cstring>

namespace shadow {
namespace wild_detail {
constexpr double cycle = 6.283185307179586;
using detail::eased;
inline double hold(double t, double a, double b, double c, double d) {
    return eased(a, b, t) * (1 - eased(c, d, t));
}
inline double arc(double t, double a, double b, double c) {
    return hold(t, a, b, b, c);
}
inline double circle(double t) {
    return t - std::floor(t);
}
inline double swing(double t) {
    return std::sin(cycle * t);
}
inline void closeEyes(Pose &p, double amount) {
    for (double &lid : p.blink)
        lid = std::max(lid, amount);
}

// The rabbit folds the lower leg under a rounded back. Its resting
// footprint is still exactly the footprint used by clicks and starts.
inline void crouch(Pose &p, int clip, double t) {
    double weight = 0;
    switch (clip) {
    case SCIdle:
    case SCListen:
    case SCWobble:
        weight = 1;
        break;
    case SCLower:
        weight = 1 - eased(.02, .487, t);
        break;
    case SCRise:
        weight = eased(.486, .944, t);
        break;
    case SCCurl:
        weight = 1 - eased(0, .653, t);
        break;
    case SCUncurl:
        weight = eased(.413, .986, t);
        break;
    case SCWake:
    case SCQuick:
    case SCPounce:
    case SCLeap:
        weight = eased(.741, 1, t);
        break;
    case SCLeft:
    case SCRight:
    case SCBoth:
    case SCPerk:
    case SCSpin:
    case SCTrip:
    case SCTeeter:
    case SCCoin:
    case SCCopter:
    case SCTimber:
    case SCPuff:
    case SCTiny:
    case SCRear:
    case SCDuck:
    case SCHuddle:
    case SCStar:
    case SCBoop:
    case SCWonder:
        weight = 1 - hold(t, 0, .139, .901, 1);
        break;
    default:
        return;
    }
    p.shiftHip(V3{0, -.073, -.131} * weight);
    p.shiftChest(V3{0, .036, -.126} * weight);
    p.head = p.head + V3{0, .018, -.123} * weight;
    p.back.z += .097 * weight;
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        p.legs[i].bend = p.legs[i].bend + V3{s * .017, .078, 0} * weight;
        p.legs[i + 2].bend = p.legs[i + 2].bend + V3{s * .038, -.042, -.016} * weight;
    }
}

// A rabbit pushes with both hind feet. The leading wrist lands just ahead
// of its mate. While the front feet bear weight the heels tuck outside the
// ribs, then the forepaws fold under the chin for the gathered suspension.
// The same two flights survive interpolation from short hops to long bounds.
inline void hop(Pose &p, const SCModel &m, int clip, double t) {
    const bool run = clip == SCRun || clip == SCCanter;
    const bool small = clip == SCTiptoe;
    const double span = m.clips[run ? SCRun : SCWalk].stride * (small ? .49 : 1.);
    const double strength = small              ? .23
                            : clip == SCWalk   ? .45
                            : clip == SCTrot   ? .60
                            : clip == SCCanter ? .80
                                               : 1.;
    const double reach = std::cos(cycle * (t - .376));
    const double lift = std::cos(2 * cycle * (t - .366));
    const double wheel = swing(t - .346);
    const double push = strength * reach;
    const double rise = strength * lift;
    const double gather = .5 - .5 * reach;
    // The shoulders leave the floor before the haunches. The back rounds
    // as the hind feet come through. Keep the eyes on the landing.
    p = m.standing;
    p.shiftHip(
        V3{0, .402 + .139 * push, .811 + .115 * strength + .078 * rise + .103 * strength * wheel} -
        p.hip);
    p.shiftChest(
        V3{0, -.456 - .115 * push, .841 + .107 * strength + .107 * rise - .114 * strength * wheel} -
        p.chest);
    p.back.z = .056 + .087 * strength - .139 * push;
    p.head = V3{.015 * wheel, -.685 - .156 * push,
                1.34 + .131 * strength + .091 * rise - .105 * strength * swing(t - .38)};
    p.face = {1 + 8 * strength * wheel + 3 * rise, 1.6 * wheel, -.8 * wheel};
    p.gaze = {0, .18 + .34 * strength, .39 + .37 * strength};
    p.squeeze = -.041 * rise - .017 * push;
    for (int i = 0; i < 4; ++i) {
        const bool fore = i < 2;
        const double s = i % 2 ? -1 : 1;
        const double footfall = fore ? .604 + s * (run ? .028 : .031) : .136;
        const double contact = fore ? (run ? .277 : .411) : (run ? .296 : .464);
        const double x = circle(t - footfall + .5 * contact);
        const double air = std::max(0., (x - contact) / (1 - contact));
        // Linear travel in contact, with the same tangent at lift and
        // set-down. The turn-around in the air is continuous in velocity.
        const double stride = span * (x - .5 * contact - eased(0, 1, air));
        const double fold = hold(air, 0, .247, .65, 1);
        const double sweep = arc(air, 0, fore ? .37 : .46, 1);
        Leg &leg = p.legs[i];
        if (fore) {
            leg.paw = {s * (.274 - .063 * gather * fold), -.578 + stride - .123 * gather * fold,
                       .169 + (.107 + .299 * strength) * sweep + .057 * fold};
            leg.toe = {(55 * gather - 19) * fold, s * 7 * fold, -s * 7 * fold};
            sprint_detail::foreleg(leg, s);
            p.ears[i] = {-10 - 26 * strength - 13 * strength * swing(t - .104 - .026 * s),
                         s * (5 + 4 * wheel), s * (4 + 4 * lift)};
        } else {
            const double pass = run ? strength * hold(t, .602, .787, .88, .955) : 0;
            leg.paw = {s * (.343 + .102 * fold + .217 * pass), .504 + stride - .05 * fold,
                       .164 + (.119 + .242 * strength) * sweep + .056 * fold};
            leg.toe = {(58 - 77 * air) * fold, s * 4 * fold, s * 9 * fold};
            sprint_detail::hindleg(leg, s, sweep);
        }
    }
}

inline void trot(Pose &p, int clip, double t) {
    const bool run = clip == SCRun || clip == SCCanter;
    const double light = clip == SCTiptoe ? .24 : clip == SCWalk ? .62 : 1.;
    const double line = std::cos(cycle * (t - .373));
    const double beat = std::cos(cycle * (2 * t - (run ? .736 : .637)));
    const double side = swing(t - .112);
    // A level, intent muzzle contrasts with the spring of the shoulders.
    const double lift = (run ? .051 : .025 * light) * beat;
    p.shiftChest({.017 * side, -.021, lift - .028});
    p.shiftHip({-.021 * side, .013 * line, lift - .01});
    p.head = p.head + V3{.018 * side, -.043, -.124 + .033 * line + .44 * lift};
    p.face = {2 - (run ? 7 : 3) * line, -3 * side, 3 * side};
    p.back.z -= (run ? .046 : .013) * line;
    p.gaze = {.095 * side, .28 + .24 * light, .54};
    p.jaw = run ? .096 + .072 * line : 0.;
    for (int i = 0; i < 4; ++i) {
        const double s = i % 2 ? -1 : 1;
        const bool fore = i < 2;
        // Gather the airborne wrist. Both pads and toe angles remain
        // untouched at every support sample of the original stride.
        const double up = eased(.215, .433, p.legs[i].paw.z);
        const double fold = up * (run ? 1 : light);
        p.shiftPaw(i, {s * (fore ? -.032 : .028) * fold, (fore ? -.064 : .044) * fold,
                       (fore ? .089 : .051) * fold});
        p.legs[i].toe.x += (fore ? 17 : 13) * fold;
        if (fore)
            p.ears[i] = {run ? -18 - 6 * line : 7 + 4 * side * s, s * (4 + 4 * beat),
                         -s * (10 + 8 * line)};
    }
}

// Two small intakes, the second shorter. The rabbit muzzle reserves this
// part of the jaw channel for nose motion with lips still closed.
inline double twitch(double time) {
    return .036 * arc(time, 0, .083, .176) + .028 * arc(time, .183, .248, .352);
}

// A pinna turns first, the eyes find the sound, then the nose follows.
// The second check is smaller and closer, with two distinct intake beats.
inline void notice(Pose &p, bool fox, int clip, double t) {
    const bool idle = clip == SCIdle || clip == SCSit;
    const double watch = hold(t, .197, .337, .427, .561);
    const double nearer = hold(t, .586, .68, .783, .936);
    const double scent = arc(t, .537, .625, .696) + .78 * arc(t, .684, .753, .834);
    const double peek = hold(t, .039, .147, .334, .486) - .77 * hold(t, .441, .568, .716, .947);
    const double aim = idle ? watch - .67 * nearer : peek;
    const double on = hold(t, 0, .14, .829, 1);
    const double soft = arc(t, .793, .84, .914);
    const double up = idle ? watch : hold(t, .076, .187, .608, .943);
    const double ear = hold(t, .062, .135, .349, .464) - hold(t, .395, .476, .659, .868);
    // Replace the previous turn in mid-phrase. Leave all neutral
    // endpoints untouched so the bridges can share this pose.
    const double reach = fox ? .113 : .072;
    const double drift = fox ? 26 : 19;
    p.shiftChest({.038 * aim, -.034 * scent, .034 * up - .035 * scent});
    p.head.x = p.head.x * (1 - on) + reach * aim;
    p.head.y -= (fox ? .109 : .079) * scent;
    p.head.z += (fox ? .031 : .072) * up - (fox ? .098 : .052) * scent;
    p.face = p.face * (1 - on) + V3{(-4 - 7 * up + 14 * scent) * on, (fox ? -11 : 7) * aim, drift * aim};
    p.gaze =
        p.gaze * (1 - on) + V3{.89 * (idle ? aim : ear), .57 * up - .49 * scent, .76 * up + .21 * on};
    if (!fox) {
        const double sniff = (watch + nearer) * swing((idle ? 13. : 6.) * t + .074 * swing(3 * t));
        p.face.x += 2.3 * sniff;
        p.head.z -= .012 * sniff;
        p.head.y -= .018 * sniff;
    }
    p.jaw = fox    ? 0
            : idle ? twitch(4 * t - .947) + twitch(4 * t - 2.441) + .73 * twitch(4 * t - 2.893)
                   : twitch(1.58 * t - .236);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        const double find = (idle ? aim : ear) * s;
        const double flick = arc(t, .49 + .036 * s, .54 + .036 * s, .635 + .036 * s);
        p.ears[i] = p.ears[i] * (1 - on) + V3{(fox ? 7 : -5) * on + 14 * find - 12 * flick,
                                              s * (6 * on - 10 * find + 13 * flick),
                                              s * (14 * find - 5 * scent)};
        p.blink[i] = p.blink[i] * (1 - on) + .962 * soft;
    }
}

// A fox calls in two high, separated notes. A rabbit samples the air
// quietly in short uneven bursts. This slot also layers over locomotion.
inline void call(Pose &p, const SCModel &m, bool fox, double t) {
    p = m.standing;
    const double cue = hold(t, .018, .19, .664, .976);
    const double first = arc(t, .124, .262, .398);
    const double next = arc(t, .418, .519, .681);
    const double last = arc(t, .664, .717, .802);
    const double voice = first + (fox ? .89 : .8) * next + (fox ? 0 : .57) * last;
    const double late = arc(t, .245, .38, .56) + .86 * arc(t, .529, .644, .858);
    p.shiftChest({.015 * cue, -.022 * voice, (fox ? .081 : .046) * voice - .024 * late});
    p.head =
        p.head + V3{.043 * cue, -.064 * voice, (fox ? .138 : .076) * voice + .026 * cue - .047 * late};
    p.face = p.face + V3{-(fox ? 21 : 10) * voice + 6 * late, 6 * first - 8 * next, 9 * cue};
    p.gaze = {.4 * cue, .57 * voice, .85 * cue};
    p.jaw = fox ? .045 * cue + .92 * voice : .032 * voice;
    closeEyes(p, (fox ? .93 : .56) * arc(t, .58, .68, .779));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        p.ears[i] = p.ears[i] + V3{12 * cue - 18 * late, s * (14 * late - 4 * voice), s * 13 * voice};
    }
}

// A forehead lowers into a hand. A fox nestles the other cheek underneath
// on the second pass. A rabbit holds still for the length of the stroke,
// closes its eyes and lets the ears lie down one after the other.
inline void trust(Pose &p, const SCModel &m, bool fox, double t) {
    p = m.standing;
    const double first = hold(t, .066, .259, .359, .536);
    const double second = hold(t, .471, .638, .75, .956);
    const double settle = hold(t, .047, .264, .744, .954);
    const double press = first + second;
    const double side = first - .87 * second;
    const double bow = fox ? .18 * settle : .93 * settle;
    const double rise = arc(t, .657, .79, .91);
    p.shiftHip({-.028 * side, .025 * settle, -.066 * settle});
    p.shiftChest({.046 * side, -.115 * settle, -.145 * bow + .033 * press});
    p.back.z += .062 * settle;
    p.head = p.head + V3{(fox ? .169 : .061) * side, -.119 * settle - .079 * press,
                         (fox ? .105 : .039) * press - .225 * bow + .047 * rise};
    p.face = p.face + V3{16 * bow - (fox ? 17 : 8) * press, (fox ? -22 : -9) * side, 12 * side};
    p.gaze = {.55 * side, .45 * press, .78 * settle};
    p.squeeze = .056 * press;
    p.jaw = fox ? .08 * press
                : .76 * twitch(2.6 * t - .273) + .9 * twitch(2.6 * t - 1.095) +
                      .68 * twitch(2.6 * t - 1.986);
    closeEyes(p, hold(t, .116, .207, .786, .918) - (fox ? .71 : .353) * arc(t, .381, .462, .563));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        const double fold = hold(t, .041 + .041 * i, .295 + .051 * i, .697 + .038 * i, .889 + .062 * i);
        p.ears[i] = p.ears[i] +
                    V3{-(fox ? 19 : 57) * fold + 8 * s * side, s * (13 * fold + 5 * side), 10 * side};
    }
}

// An excited rabbit jumps sideways and flicks its heels. Both jumps have
// a hind-foot push, free twist and fore-first landing. Lift each foot for
// the change from sitting to standing rather than dragging it into place.
inline void binky(Pose &p, const SCModel &m, double t) {
    const double stand = hold(t, .034, .148, .826, .953);
    p = m.at(SCSit, 0);
    for (int k = 0; k < Pose::channels; ++k)
        p.values()[k] += (m.standing.values()[k] - p.values()[k]) * stand;
    const double prepare = arc(t, .143, .212, .259) + .54 * arc(t, .422, .471, .51);
    const double burst = arc(t, .234, .294, .353);
    const double echo = arc(t, .492, .536, .592);
    const double air = burst + .65 * echo;
    const double land = arc(t, .327, .38, .466) + .63 * arc(t, .569, .61, .694);
    const double dip = prepare + land;
    const double fling = burst - .72 * echo;
    const double check = hold(t, .633, .713, .775, .852);
    p.offset.z += .393 * air;
    p.pivot = {0, 0, .78};
    p.turn = {9 * air, 14 * fling, 29 * fling};
    p.shiftHip({.065 * fling, -.043 * dip, -.183 * prepare + .14 * air - .097 * land});
    p.shiftChest({-.043 * fling, -.026 * land, -.152 * dip + .061 * air});
    p.back.z += .071 * prepare - .05 * air;
    p.head =
        p.head + V3{-.096 * fling + .08 * check, .053 * dip, .062 * air - .192 * dip + .048 * check};
    p.face = p.face + V3{10 * dip + 5 * air, -7 * fling + 11 * check, -20 * fling + 22 * check};
    p.gaze = {.68 * check - .76 * fling, .45 * prepare, .91 * air + .64 * check};
    p.squeeze = .075 * dip - .042 * air;
    closeEyes(p, .91 * land);
    for (int i = 0; i < 4; ++i) {
        const double s = i % 2 ? -1 : 1;
        const bool fore = i < 2;
        const double step = 4 * stand * (1 - stand);
        const double spring = fore ? arc(t, .211, .278, .353) + .64 * arc(t, .468, .524, .591)
                                   : arc(t, .239, .318, .389) + .64 * arc(t, .5, .551, .616);
        p.shiftPaw(i, {s * (fore ? .061 : .135) * spring, (fore ? -.219 : .254) * spring,
                       .127 * step + (fore ? .213 : .277) * spring});
        p.legs[i].toe = p.legs[i].toe + V3{(fore ? 34. : 52.) * spring, 0, 14 * s * spring};
        if (fore)
            p.ears[i] = p.ears[i] +
                        V3{-44 * air - 12 * prepare + 12 * land, 16 * fling + 7 * s * land, 12 * check};
    }
}

// Both palms rise and comb down the cheeks, with one side finishing last.
inline void wash(Pose &p, const SCModel &m, double t) {
    p = m.at(SCSit, 0);
    const double ready = hold(t, .025, .173, .761, .94);
    const double rub = arc(t, .151, .319, .477) + .88 * arc(t, .468, .574, .759);
    const double lean = arc(t, .09, .292, .457) - arc(t, .48, .625, .829);
    p.shiftChest({.026 * lean, -.053 * ready, -.067 * ready});
    p.head = p.head + V3{.048 * lean, -.113 * ready, -.171 * ready + .048 * rub};
    p.face = p.face + V3{15 * ready - 8 * rub, -12 * lean, -7 * ready};
    closeEyes(p, hold(t, .143, .25, .681, .86));
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        const double u = t - .025 * i;
        const double reach = hold(u, .022, .213, .687, .922);
        const double stroke = arc(u, .192, .293, .468) + .87 * arc(u, .446, .562, .734);
        auto &limb = p.legs[i];
        const V3 target{(.217 + .138 * stroke) * s + .042 * lean, -1.015 - .057 * stroke,
                        .96 + .418 * stroke};
        limb.paw = limb.paw + (target - limb.paw) * reach;
        limb.toe = limb.toe + V3{65, 18 * s, -12 * s} * reach;
        Leg bent = limb;
        sprint_detail::foreleg(bent, s);
        limb.root = limb.root + (bent.root - limb.root) * reach;
        limb.bend = limb.bend + (bent.bend - limb.bend) * reach;
        p.ears[i] = p.ears[i] + V3{-26 * ready - 16 * stroke, s * 11 * reach, s * 13 * stroke};
    }
}

// A rabbit listens, braces on three feet and gives a double warning thump.
inline void thump(Pose &p, const SCModel &m, double t) {
    p = m.at(SCSit, 0);
    const double wait = hold(t, .061, .14, .755, .954);
    const double ready = hold(t, .188, .26, .291, .338) + .85 * hold(t, .484, .552, .586, .631);
    const double strike = arc(t, .319, .354, .423) + .87 * arc(t, .614, .65, .723);
    const double check = hold(t, .026, .113, .367, .475) - .76 * hold(t, .436, .518, .77, .939);
    p.shiftHip({-.084 * ready, -.043 * ready, .109 * ready - .026 * strike});
    p.shiftChest({-.063 * ready, -.086 * ready, -.053 * ready - .051 * strike});
    p.head = p.head +
             V3{.083 * check - .058 * ready, -.087 * ready, .026 * wait - .087 * strike - .033 * ready};
    p.face = p.face + V3{8 * ready + 7 * strike, -9 * check, 23 * check};
    p.gaze = {.82 * check, .18 * wait, .79 * wait};
    p.squeeze = .08 * strike;
    closeEyes(p, .92 * strike);
    p.shiftPaw(HindLeft, {.106 * ready, -.11 * ready, .24 * ready});
    p.legs[HindLeft].toe.x -= 22 * ready;
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        p.ears[i] = p.ears[i] +
                    V3{7 * wait - 21 * strike - 8 * check * s, s * (9 * strike - 6 * wait), 21 * check};
    }
}

// Listening low, leaping almost vertically, then dropping the snout
// between the paws. Contact is on the same frame as the engine's hit.
inline void hunt(Pose &p, bool fox, int clip, double t) {
    const bool chase = clip != SCPounce;
    const double find = chase ? 1 : 1 - eased(.037, .216, t);
    const double nose = chase ? .5 - .5 * std::cos(cycle * 2 * t) : 0.;
    const double soar = chase ? 0 : arc(t, .149, .346, .568);
    const double dive = chase ? 0 : arc(t, .365, .555, .756);
    const double noseFirst = fox && !chase ? hold(t, .252, .413, .484, .625) : 0;
    const double catchIt = chase ? 0 : arc(t, .543, .629, .747);
    const double look = chase ? swing(t) : 0;
    const double weight = fox ? 1 : .52;
    p.offset.z += (fox ? .472 : .194) * soar;
    p.shiftHip({.037 * look, 0, .093 * soar + .163 * weight * dive + .099 * noseFirst - .043 * catchIt});
    p.shiftChest({-.029 * look, -.042 * dive, .057 * soar - .084 * dive - .076 * noseFirst});
    p.head = p.head + V3{-.066 * look, -.053 * nose - .091 * dive,
                         .096 * find - .052 * nose - .175 * weight * dive - .161 * noseFirst};
    p.face = p.face + V3{(fox ? 13 : -3) * find + 18 * weight * dive + 8 * soar + 17 * noseFirst,
                         5 * look, -8 * look};
    p.gaze = {.58 * look, -.61 * dive - .47 * soar, .85 * find + .66 * soar};
    p.jaw *= .32;
    closeEyes(p, .88 * catchIt);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        p.ears[i] = p.ears[i] + V3{(fox ? 11 : -15) * find + 8 * look * s - 23 * soar + 11 * catchIt,
                                   s * (9 * nose - 6 * find), s * (8 * soar - 4 * find) + 14 * look};
        const double free = eased(.213, .421, p.legs[i].paw.z);
        p.shiftPaw(i, {-.053 * s * free * soar, .066 * free * soar, .066 * free * soar});
    }
}

// Pose the brush as a chain of tangents. A travelling fox streams it low
// and far behind the heels. At rest the tip comes around beside the nose.
// Delay the tip when changing direction, and carry the curl through a fall.
inline void brush(Pose &p, int clip, double t) {
    const bool run = clip == SCRun || clip == SCCanter;
    const bool gait = run || clip == SCWalk || clip == SCTiptoe || clip == SCTrot;
    const bool rest = clip == SCIdle || clip == SCSit || clip == SCLoading;
    double seat = 0, low = 0;
    switch (clip) {
    case SCSit:
    case SCLoading:
    case SCScratch:
    case SCYawn:
    case SCType:
    case SCGroove:
    case SCEat:
    case SCYum:
    case SCPeek:
        seat = 1;
        break;
    case SCGroom:
    case SCKnead:
    case SCStretch:
    case SCTailChase:
        seat = 1 - hold(t, .019, .208, .748, .989);
        break;
    case SCLower:
        seat = eased(.187, .843, t);
        break;
    case SCRise:
        seat = 1 - eased(.095, .787, t);
        break;
    case SCLie:
        seat = 1;
        low = eased(.226, .942, t);
        break;
    case SCSleep:
    case SCDream:
    case SCBelly:
        low = seat = 1;
        break;
    case SCWake:
        low = seat = 1 - eased(.064, .414, t);
        break;
    case SCQuick:
        low = seat = 1 - eased(.023, .667, t);
        break;
    case SCResettle:
        low = seat = 1 - hold(t, .025, .291, .718, .972);
        break;
    default:
        break;
    }
    const double race = gait ? (run ? 1 : .54) : 0;
    const double spring = clip == SCPounce ? arc(t, .14, .361, .779) : 0;
    double fold = 0;
    switch (clip) {
    case SCRoll:
        fold = 1;
        break;
    case SCCurl:
        fold = eased(.022, .974, t);
        break;
    case SCUncurl:
        fold = 1 - eased(.036, .861, t);
        break;
    case SCBelly:
        fold = hold(t, 0, .071, .919, 1);
        break;
    case SCSpin:
        fold = hold(t, .344, .538, .812, .954);
        break;
    case SCCoin:
        fold = hold(t, .248, .451, .778, .954);
        break;
    case SCTimber:
        fold = hold(t, .384, .618, .766, .914);
        break;
    default:
        break;
    }
    const double hush = rest ? .67 : clip == SCPurr ? 1 : .29;
    const double attentive = hold(t, 0, .194, .749, 1);
    const double beat = clip == SCPurr ? 2 : clip == SCMeow ? 3 : 1;
    const double pace = gait ? .23 : hush * attentive * (1 - .76 * low);
    const double x = p.hip.x;
    const V3 start{.012 * seat, .311, .099 - .151 * seat};
    p.tailRoot = start + (p.tailRoot - start) * fold;
    const V3 root = p.hip + p.tailRoot;
    V3 point{};
    for (int j = 0; j < tailJoints; ++j) {
        const double u = (j + .5) / tailJoints;
        const double echo = swing(t * beat - .29 * u);
        const double trail = .54 + .45 * u;
        const double wind = pace * echo * trail;
        const double side = .28 + 1.484 * u + .428 * wind - .071 * race + .047 * x;
        const double wrap =
            .53 + .29 * low + (2.26 + .36 * low) * eased(0, .954 - .275 * low, u) + .26 * wind;
        const double yaw = side + (wrap - side) * seat;
        const double rise = -.375 - .341 * std::sin(.5 * cycle * u) + .989 * eased(.40, .987, u) +
                            .382 * race + .41 * wind + .693 * spring;
        const double pitch = rise + (-.174 + .278 * eased(.32, .91, u) + .24 * wind - rise) * seat;
        const double segment = (.147 + .027 * seat + .026 * low) * (1 - .043 * race);
        point = point +
                V3{std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch)} *
                    segment;
        const double floor = .264 - root.z;
        const double lift = std::clamp(.106 + floor - point.z, 0., .212);
        point.z += point.z < floor - .106 ? floor - point.z : lift * lift / .424;
        p.tail[j] = point + (p.tail[j] - point) * fold;
    }
}

// Rabbits carry the puff close against the rump. Little movements start at
// the base. A landing flicks it up once rather than wagging a long tail.
inline void puff(Pose &p) {
    const double tilt = std::clamp((p.hip.z - p.chest.z) * 1.4, -.61, .56);
    p.tailRoot = {0, .359, .126 + .068 * tilt};
    for (int j = 0; j < tailJoints; ++j) {
        const double z = .61 + .42 * tilt - .038 * j;
        const double y = std::sqrt(std::max(0., 1 - z * z));
        p.tail[j] = V3{0, y, z} * (.139 * (j + 1));
    }
    // The tuft compresses against the rump in a forward roll.
    if (std::abs(p.turn.x) > 1.) {
        const auto r = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
        const double top = p.pivot.z + p.offset.z + (r * (p.hip + p.tailRoot + p.tail[0] - p.pivot)).z;
        const double press = std::clamp(.354 - top, 0., .308);
        p.tailRoot = p.tailRoot + V3{r.x.z, r.y.z, r.z.z} * (press * eased(.0, .15, press));
    }
}

inline void tuck(Pose &p, bool rabbit, int clip, double t, double drop) {
    // The round rump, folded cheeks and thick brush take the weight at
    // different times. Reserve the original foot height on approach.
    if (rabbit && (clip == SCRoll || clip == SCCurl || clip == SCUncurl))
        p.offset.z += .076 * hold(std::remainder(p.turn.x, 360.), 2, 18, 41, 61);
    if (clip == SCTrip) {
        p.tailRoot.z += .051 * hold(t, .65, .713, .849, .91);
        p.head.z += .039 * hold(t, .372, .452, .68, .751) + .153 * drop * hold(t, .497, .549, .8, .871);
    }
    if (clip == SCCopter)
        p.head.z += (.028 + .065 * drop) * hold(t, .597, .684, .743, .816);
    const double tilt = std::abs(std::remainder(p.turn.y, 360.));
    const double cheek = eased(29, 81, tilt) * (1 - eased(109, 153, tilt));
    if (clip == SCSpin) {
        p.offset.z += (rabbit ? .119 : .074) * eased(124, 145, tilt) + .109 * cheek;
        p.face.y += 12 * arc(t, .449, .488, .541);
        p.head.y += .087 * arc(t, .449, .502, .549);
    }
    if (clip == SCTimber || clip == SCCoin)
        p.offset.z += (rabbit ? .077 : .071) * eased(51, 83, tilt);
    if (clip == SCBelly)
        p.offset.z += .019 * eased(67, 122, tilt) + (rabbit ? .102 : .096) * cheek;
    if (tilt > 1) {
        const auto r = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
        const double side = r.x.z;
        p.face.y += (rabbit ? 3 : 10) * side * cheek;
        double lift = (rabbit ? .019 : .055) * cheek;
        if (!rabbit && clip == SCRoll)
            lift += .152 * eased(78, 122, tilt) * (1 - eased(147, 180, tilt));
        if (clip == SCBelly)
            lift += .194 * drop * hold(tilt, 3, 22, 58, 118);
        p.head = p.head + V3{r.x.z, r.y.z, r.z.z} * lift;
    }
}

// A tall ear trails behind on a jump and folds onto the back in a roll.
// Lop ears pivot from above the tip and trail the same turn from below.
inline void ears(Pose &p, bool rabbit, double drop, int clip, double t) {
    const M3 world = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
    const M3 face = world * matrix(turnBy(p.face.x, p.face.y, p.face.z));
    const double high = p.pivot.z + p.offset.z + (world * (p.head - p.pivot)).z;
    const double loft = eased(1.562, 2.292, high);
    const bool wheel = clip == SCRoll || clip == SCCurl || clip == SCUncurl;
    const double roll = wheel            ? 0
                        : clip == SCSpin ? hold(t, .442, .535, .834, .932)
                                         : eased(.889, .22, face.z.z);
    for (int i = 0; i < 2; ++i) {
        const double s = i ? -1 : 1;
        auto &e = p.ears[i];
        const double folded = rabbit ? 71. : 66.;
        e.x = std::min(e.x, (1 - loft) * 17 - folded * loft);
        const V3 over{68, -s * 13, 0};
        if (wheel && rabbit) {
            const V3 across{-119 + 10 * world.z.z, -s * 7, -s * 54};
            e = e + (across - e) * eased(.994, .487, world.z.z);
        } else
            e = e + (over - e) * roll;
        if (drop > 0) {
            const V3 lop = V3{-e.x * .42, -.49 * e.y, -.46 * e.z} * eased(8, 18, length(e));
            e = e + (lop - e) * drop;
        }
        // Fold the lower ear in towards the skull before that cheek
        // takes the load. Keep the upper ear free to follow through.
        const double lower = eased(.16, .83, -s * world.x.z);
        if (clip == SCSpin)
            e.z -= s * 24 * arc(t, .461, .502, .546);
        if (wheel && !rabbit) {
            e.z += 29 * s * lower;
            e.x -= 34 * eased(.417, -.74, world.z.z);
        } else if (drop > 0) {
            e.y += 21 * s * lower;
            e.z -= 13 * s * lower;
        } else
            e.z -= 24 * s * lower;
    }
}

inline void accents(Pose &p, bool fox, int clip, double t) {
    const double a = hold(t, .024, .214, .746, .984);
    const double chill = clip == SCSleep || clip == SCDream      ? 1
                         : clip == SCLie                         ? eased(.297, .978, t)
                         : clip == SCWake                        ? 1 - eased(0, .367, t)
                         : clip == SCQuick                       ? 1 - eased(0, .59, t)
                         : clip == SCResettle || clip == SCBelly ? 1 - a
                                                                 : 0;
    if (chill > 0) {
        p.head.z += (fox ? .038 : .018) * chill;
        p.face.x -= 3 * chill;
        for (int i = 0; i < 2; ++i)
            p.ears[i].x -= (fox ? 29 : 62) * chill;
    }
    if (clip == SCLeft || clip == SCRight || clip == SCBoth || clip == SCBoop) {
        const double s = clip == SCLeft ? 1 : clip == SCRight ? -1 : 0;
        const double snap = arc(t, .12, .397, .682);
        p.face.z += s * (fox ? 8 : 5) * snap;
        p.head.y -= .035 * snap;
        p.ears[s < 0 ? 1 : 0].x -= (fox ? 12 : 28) * snap;
    }
    if (clip == SCYarn || clip == SCGrip || clip == SCCarry || clip == SCType || clip == SCGroove) {
        const double fall = swing(2 * t);
        p.face.y += (fox ? 5 : 3) * swing(t);
        p.head.z += .024 * fall;
        p.ears[0].x += (fox ? 8 : -13) * fall;
        p.ears[1].x += (fox ? 7 : -11) * swing(2 * t - .106);
    }
    if (clip == SCYawn || clip == SCStretch || clip == SCYum || clip == SCEat || clip == SCScratch) {
        const double chew = a * swing(clip == SCEat ? 4 * t : 2 * t);
        p.head.y -= (fox ? .067 : .029) * a;
        p.face.x += 3 * chew;
        p.ears[0].x -= a * (fox ? 14 : 26);
        p.ears[1].x -= (fox ? 8 : 15) * chew;
        if (!fox && (clip == SCEat || clip == SCYum))
            p.jaw = .224 * a + .147 * chew;
    }
    if (clip == SCPerk || clip == SCRear || clip == SCStar || clip == SCLeap || clip == SCPuff ||
        clip == SCWonder || clip == SCWobble || clip == SCTiny || clip == SCDuck || clip == SCHuddle ||
        clip == SCPeek) {
        p.ears[0].y += (fox ? 13 : 8) * a;
        p.ears[1].x -= (fox ? 12 : 25) * a;
        p.gaze.z += (1 - p.gaze.z) * .45 * a;
        p.face.y += (fox ? 5 : -7) * swing(t) * a;
    }
}

// The later dog coats have deeper haunches, longer ear tips and sometimes
// a full brush. Roll on the shoulder, then let the head come to rest on
// the fur. Adjust in world up, even when the character lies upside down.
inline void cushion(Pose &p, const SCModel &m, int clip, double t) {
    double body = 0, head = 0, fold = 0;
    const double angle = std::abs(std::remainder(p.turn.y, 360.));
    const double side = eased(36, 82, angle);
    const double over = eased(101, 149, angle);
    const double longEar = m.earDrop;
    const bool fringe = !std::strcmp(m.name,"Pretzel");
    const bool ruff = !std::strcmp(m.name, "Brie");
    if (ruff) {
        // Brie's full tail leads the turn. Gather the plume on a run
        // and when the shoulders roll from one side onto the other.
        const double gather =
            clip == SCWalk || clip == SCRun || clip == SCTrot || clip == SCTiptoe || clip == SCCanter
                ? 1.
            : clip == SCBelly  ? hold(t, .015, .078, .921, .985)
            : clip == SCPounce ? hold(t, .116, .27, .68, .916)
            : clip == SCPurr   ? .47 * hold(t, .133, .284, .664, .89)
                               : 0.;
        if (gather > 0)
            for (auto &joint : p.tail)
                joint = joint * (1. - .042 * gather);
    }
    const bool broad = !std::strcmp(m.name, "Kodiak");
    if (broad) {
        double seat = 0;
        switch (clip) {
        case SCGroom: case SCKnead: case SCTailChase: case SCSit: case SCLoading:
        case SCType: case SCGroove: case SCEat: case SCYum: seat=1.; break;
        case SCLower: seat=eased(.13,.79,t); break;
        case SCRise: seat=1-eased(.2,.84,t); break;
        case SCLie: seat=1-eased(.16,.75,t); break;
        default: break;
        }
        for (auto &q:p.tail) {
            const double depth = .324 - p.offset.z - p.hip.z - p.tailRoot.z - q.z;
            if (depth>0) q.z+=seat*depth*eased(0,.08,depth);
        }
    }
    switch (clip) {
    case SCSpin:
        body = .057 * over + .041 * longEar * arc(t, .831, .866, .906);
        head = (.078 + .021 * longEar) * side;
        if (fringe) head += .051*side+.042*arc(t,.41,.519,.64);
        if (broad) body += .045*side;
        fold = over;
        break;
    case SCBelly:
        head = .103 * eased(14, 71, angle) + .048 * longEar * hold(angle, 11, 36, 61, 92);
        if (fringe || broad) head += .086*eased(3,32,angle);
        fold = over;
        break;
    case SCRoll:
    case SCCurl:
    case SCUncurl:
        head = longEar * (.079 * eased(22, 57, angle) + .027 * over);
        if (fringe || broad) head += (fringe ? .112 : .073)*eased(5,34,angle);
        break;
    case SCTrip:
        head = (.034 + .058 * longEar) * hold(t, .378, .444, .794, .881);
        if (fringe || broad) head+=.116*hold(t,.378,.449,.766,.881);
        if (!std::strcmp(m.name,"Flynn")) head+=.017*hold(t,.387,.446,.631,.821);
        break;
    case SCHuddle:
        p.tailRoot.z += (.038 * longEar + (ruff ? .073 : 0.)) * hold(t, .297, .34, .42, .524);
        return;
    case SCTeeter:
        p.tailRoot.z += .025 * longEar * hold(t, .31, .383, .606, .75);
        if (ruff)
            p.tailRoot.z += .054 * hold(t, .743, .817, .892, .947);
        return;
    case SCCopter:
        body = .023 * longEar * hold(t, .518, .578, .661, .78) - .046 * hold(t, .278, .37, .481, .526);
        head = (.029 + .028 * longEar) * hold(t, .504, .583, .759, .842);
        break;
    case SCCoin:
    case SCTimber:
        body = (broad ? .105 : .057) * side;
        head = .027 * side;
        break;
    default:
        return;
    }
    const auto r = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
    const V3 up{r.x.z, r.y.z, r.z.z};
    p.offset.z += body;
    if (ruff) {
        // The weight of the ruff rests on the broad, rounded cheek
        // before the chin reaches the ground. Keep its own support
        // under the jaw without raising either planted forepaw.
        const auto face = r * matrix(turnBy(p.face.x, p.face.y, p.face.z));
        const double x = std::abs(face.x.z);
        const double rim = .657 + x * (.486 - .19 * x) + .066 * face.y.z;
        const double height = p.offset.z + p.pivot.z + dot(up, p.head - p.pivot) + head;
        const double gap = rim + .023 - height;
        if (gap > 0)
            head += gap > .03 ? gap - .015 : gap * gap / .06;
    }
    p.head = p.head + up * head;
    for (int i = 0; i < 2; ++i)
        p.ears[i].x += 14 * fold * (1 - longEar) * (1 - m.earFold);
    if (fold > 0) {
        const double base = p.offset.z + p.pivot.z + dot(up, p.hip + p.tailRoot - p.pivot);
        for (auto &tip : p.tail) {
            const double gap = .283 - base - dot(up, tip);
            if (gap > 0)
                tip = tip + up * ((gap > .134 ? gap - .067 : gap * gap / .268) * fold);
        }
    }
}

// Variations attached to an artist's model key, independent of the
// pet's user-facing name. These use the same beat as the family pose.
inline void individual(Pose &p, const SCModel &m, int c, double t) {
    const bool listen = c == SCIdle || c == SCSit || c == SCListen || c == SCLoading;
    const bool step = c == SCWalk || c == SCRun || c == SCTrot || c == SCCanter || c == SCTiptoe;
    if (m.species == SCSpeciesRabbit && !std::strcmp(m.name, "Thistle")) {
        // The long mane takes the weight of the head before a cheek
        // touches. Carry that extra depth through the rolled hand-off.
        const double angle = std::abs(std::remainder(p.turn.y, 360.));
        double lift = 0;
        if (c == SCTrip)
            lift = .159 * hold(t, .356, .44, .767, .858);
        if (c == SCCopter)
            lift = .124 * hold(t, .529, .611, .755, .835);
        if (c == SCBelly)
            lift = .127 * hold(angle, 16, 39, 93, 149);
        if (c == SCCoin || c == SCTimber || c == SCSpin)
            lift = .076 * eased(31, 81, angle);
        if (c == SCRoll || c == SCCurl)
            lift = .072 * hold(std::remainder(p.turn.x, 360.), 39, 86, 157, 179);
        if (lift > 0) {
            const auto rot = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
            p.head = p.head + V3{rot.x.z, rot.y.z, rot.z.z} * lift;
        }
    }
    if (m.species == SCSpeciesFox && c == SCHuddle && !std::strcmp(m.name, "Rowan"))
        p.tailRoot.z += .041 * hold(t, .23, .309, .416, .53);
    if (!listen && !step)
        return;
    const double a = arc(t, .084, .276, .514), b = arc(t, .433, .673, .914);
    const double shift = a - b;
    if (m.species == SCSpeciesFox) {
        if (!std::strcmp(m.name, "Radar")) {
            // One ear locks on the bearing. The second triangulates,
            // rebounds past it, then returns while the first is still.
            for (int i = 0; i < 2; ++i) {
                const double s = i ? -1. : 1.;
                const double early = i ? .254 : .068, late = i ? .633 : .481;
                const double bearing = hold(t, early, early + .062, early + .171, early + .281);
                const double check = arc(t, late, late + .094, late + .194) -
                                     .47 * arc(t, late + .134, late + .202, late + .31);
                const double sweep = step ? .28 * forest::wave(t + .11 * s) : bearing - check;
                p.ears[i] = p.ears[i] + V3{17 * sweep, s * (16 * sweep - 6 * check), s * 28 * sweep};
            }
            if (listen)
                p.face.y += 8 * shift;
        } else if (listen && !std::strcmp(m.name, "Sage")) {
            p.head.z -= .058 * b;
            p.face.z -= 9 * b;
            p.ears[1].z += 16 * b;
        } else if (listen && !std::strcmp(m.name, "Rowan")) {
            p.face.x += 5 * forest::wave(7 * t) * (a + b);
            p.head.y -= .043 * a;
            p.ears[0].x += 14 * shift;
        } else if (listen && !std::strcmp(m.name, "Birch")) {
            p.face.y -= 9 * a;
            forest::shut(p, .96 * arc(t, .48, .566, .653));
        }
    } else if (!std::strcmp(m.name, "Pip")) {
        const double hop = step ? .54 * forest::wave(2 * t) : a + b;
        p.head.z += .046 * hop;
        for (int i = 0; i < 2; ++i)
            p.ears[i].y += (i ? -15 : 15) * hop;
    } else if (listen && !std::strcmp(m.name, "Truffle")) {
        p.face.y += 7 * shift;
        p.ears[1].x -= 24 * a;
        p.ears[0].y += 17 * b;
    } else if (listen && !std::strcmp(m.name, "Freckles")) {
        p.ears[1].y -= 16 * b;
        p.head.y -= .021 * forest::wave(12 * t) * a;
        p.face.z += 8 * a;
    } else if (listen && !std::strcmp(m.name, "Thistle")) {
        p.ears[0].x -= 17 * a;
        p.face.y -= 11 * b;
    }
}

// Keep the timing of the shared gait and its paw contacts. The small
// motions between steps belong to each visible animal's own rig.
inline void pond(Pose &p, const SCModel &m, int clip, double t) {
    const bool lotus=m.species==SCSpeciesOtter && !std::strcmp(m.name,"Lotus");
    const bool kiwi=m.species==SCSpeciesFerret && !std::strcmp(m.name,"Kiwi");
    const bool shelly=m.species==SCSpeciesGuineaPig && !std::strcmp(m.name,"Shelly");
    if (!lotus && !kiwi && !shelly) return;
    // A pond animal rests on four feet, with the weight on the haunches.
    // Carry the same planted toes through the ease into and out of rest.
    if (clip==SCSit || clip==SCLoading || clip==SCLower || clip==SCRise) {
        const double settle=clip==SCLower?eased(0.,1.,t):clip==SCRise?1.-eased(0.,1.,t):1.;
        const double rest=(clip==SCLoading || clip==SCSit)?hold(t,0.,.16,.82,1.):0.;
        const double breathe=swing(t)*rest;
        const double turn=(arc(t,.075,.23,.40)-.71*arc(t,.49,.69,.92))*rest;
        const auto lid0=p.blink[0],lid1=p.blink[1];
        const auto jaw=p.jaw;
        p=m.standing;
        p.shiftHip({0.,.02*settle,-.041*settle});
        p.shiftChest({0.,.012*settle,.027*settle+.012*breathe});
        p.head.y+=.026*settle;
        p.head.z+=.102*settle+.013*breathe;
        p.face.x-=8.2*settle;
        p.face.z+=(kiwi?8.:4.)*turn;
        p.face.y+=turn*10.;
        p.gaze.x+=.32*turn;
        p.blink[0]=lid0;p.blink[1]=lid1;
        p.jaw=jaw;
        if (lotus) {
            for (int i=0;i<2;++i) {
                p.ears[i].x+=6.*swing(2*t-.12*i)*rest;
                p.ears[i].z+=(i?3.:-3.)*breathe;
            }
        }
        if (shelly) {
            p.head.y+=.091*rest*arc(t,.42,.57,.80);
            p.head.z-=.054*rest*arc(t,.42,.57,.80);
        }
        return;
    }
    const bool gait=clip==SCWalk || clip==SCRun || clip==SCTrot || clip==SCTiptoe || clip==SCCanter;
    const bool rest=clip==SCIdle || clip==SCListen || clip==SCSit;
    if (shelly) {
        // Keep the shell on its supports. Tip the chin out a little as each
        // foot takes weight, and duck back on hearing something unexpected.
        if (gait) {
            const double nod=swing(2*t-.08);
            p.head.y-=.043*nod;
            p.head.z+=.022*nod;
            p.face.x+=3.1*nod;
        } else if (rest) {
            const double hide=hold(t,.19,.28,.42,.71);
            const double peek=arc(t,.45,.74,.94);
            p.head.y+=.153*hide-.054*peek;
            p.head.z-=.051*hide-.036*peek;
            p.face.x+=7.*hide-4.*peek;
            p.face.y+=5.*peek;
            closeEyes(p,.83*arc(t,.22,.28,.354));
        }
        return;
    }
    if (lotus && (rest || gait || clip==SCPurr)) {
        const double alive=gait?1.:hold(t,.0,.105,.854,1.);
        for (int i=0;i<2;++i) {
            const double wave=swing((gait?1.:2.)*t-.12*i)*alive;
            p.ears[i].x+=7.*wave;
            p.ears[i].y+=(i?-5.:5.)*wave;
        }
        p.head.z+=.017*alive*swing(2*t-.2);
    }
    if (kiwi && rest) {
        const double glance=hold(t,.12,.17,.29,.35)-.79*hold(t,.47,.52,.64,.79);
        p.face.z+=11.*glance;
        p.face.y+=5.*glance;
        p.gaze.x=std::clamp(p.gaze.x+.62*glance,-1.,1.);
    }
    if (!rest && !gait) return;
    // Ripple the fin from the base, or sweep the spotted tip behind the
    // hips. Rotate each segment independently so the tail never stretches.
    V3 prev{},tip{};
    const bool seat=clip==SCSit;
    // The wider hind feet pass close to the inside of the tail on push-off.
    // Sweep the base aft and clear their arc before the foot rises. A
    // full-cycle envelope keeps the reset and repeated footsteps continuous.
    const double clear=gait ? .5+.5*swing(t-.178) : 0.;
    const auto rotation=matrix(turnBy(p.turn.x,p.turn.y,p.turn.z));
    const V3 up{rotation.x.z,rotation.y.z,rotation.z.z};
    const double base=p.offset.z+p.pivot.z+dot(up,p.hip+p.tailRoot-p.pivot);
    for (int j=0;j<tailJoints;++j) {
        const auto q=p.tail[j];
        const double u=(j+.5)/tailJoints;
        V3 d=q-prev;
        prev=q;
        const double span=length(d);
        const double wave=swing(t-(lotus?.43:.31)*u);
        if (seat) {
            const double yaw=.52+(lotus?2.5:3.2)*eased(.06,.96,u)+.085*wave;
            const double goal=(lotus?.228:.165)+.063*eased(.77,.99,u);
            const double z=std::clamp((goal-base-dot(up,tip))*.42,-.72*span,.55*span);
            const double horizontal=std::sqrt(std::max(0.,span*span-z*z));
            d={std::sin(yaw)*horizontal,std::cos(yaw)*horizontal,z};
        } else {
            const double baseTurn=clear*(1.-eased(.33,.89,u));
            const double a=(lotus?.28:.16)*wave*u*(gait?1.:hold(t,0,.15,.81,1.))
                -(lotus?.785:.671)*baseTurn;
            d={d.x*std::cos(a)+d.y*std::sin(a),d.y*std::cos(a)-d.x*std::sin(a),d.z};
            if (gait) {
                const double pitch=(lotus?.043+.45*clear:.275*clear)*(1.-eased(.28,.66,u));
                const double h=std::hypot(d.x,d.y);
                if (h>1.e-9) {
                    const double gain=std::cos(pitch)-std::sin(pitch)*d.z/h;
                    d={d.x*gain,d.y*gain,h*std::sin(pitch)+d.z*std::cos(pitch)};
                }
            }
        }
        tip=tip+d;
        p.tail[j]=tip;
    }
}

// Posture accents are evaluated on the visible animal, in the same
// contact clock as its movement family. Never move a planted foot here.
enum class Meadow { other, capybara, chinchilla, hedgehog };
inline Meadow meadowBody(const SCModel &m) {
    auto either=[&](const char *a,const char *b) {
        return !std::strcmp(m.name,a) || !std::strcmp(m.name,b);
    };
    if (m.species==SCSpeciesGuineaPig && either("Oat","Clove")) return Meadow::capybara;
    if (m.species==SCSpeciesSquirrel && either("Nimbus","Lilac")) return Meadow::chinchilla;
    if (m.species==SCSpeciesHamster && either("Burr","Posy")) return Meadow::hedgehog;
    return Meadow::other;
}
inline void meadow(Pose &p,const SCModel &m,int clip,double t) {
    // On the back and sides, the coat itself supports the animal.
    // Lift the quilled hood separately so the rump still rests on its feet.
    const auto animal=meadowBody(m);
    if (animal==Meadow::chinchilla && clip==SCCopter) p.head.z+=.012*hold(t,.52,.57,.76,.80);
    if (animal==Meadow::hedgehog) {
        const double a=std::abs(std::remainder(p.turn.y,360.));
        if (clip==SCBelly) {
            const double back=eased(133.,165.,a);
            const auto r=matrix(turnBy(p.turn.x,p.turn.y,p.turn.z));
            p.offset.z+=.038*back;
            p.head=p.head+V3{r.x.z,r.y.z,r.z.z}*(.212*back);
        } else if (clip==SCRoll || clip==SCCurl || clip==SCUncurl)
            p.offset.z+=.049*hold(a,34.,62.,101.,128.);
        else if (clip==SCTeeter)
            p.offset.z+=.106*hold(t,.605,.661,.737,.797);
        else if (clip==SCSpin)
            p.offset.z+=.031*hold(t,.646,.69,.742,.79);
        else if (clip==SCCoin || clip==SCTimber)
            p.offset.z+=.037*eased(65.,89.,a);
    } else if (animal==Meadow::capybara) {
        if (clip==SCEat) p.head.z+=.027*hold(t,.46,.55,.603,.667);
        if (clip==SCBelly) p.head.z-=.009*eased(125.,158.,std::abs(std::remainder(p.turn.y,360.)));
    }
    const bool rest=clip==SCIdle || clip==SCListen;
    if (!rest && clip!=SCWalk && clip!=SCRun && clip!=SCTiptoe && clip!=SCTrot && clip!=SCCanter) return;
    switch (animal) {
    case Meadow::capybara: {
        // A long breath, chin lifted, with a slow double blink.
        const double breath=rest?arc(t,.04,.45,.98):.39*swing(2*t-.18);
        const double turn=rest?hold(t,.13,.37,.68,.96):.32*swing(t);
        p.shiftChest({0.,-.013*breath,.023*breath});
        p.head.z+=.061*breath;
        p.face.x-=7.4*breath;
        p.face.y+=9.*turn;
        if (rest) {
            closeEyes(p,.94*hold(t,.31,.375,.48,.555)+.74*arc(t,.57,.60,.69));
            p.ears[0].z+=10.*arc(t,.5,.54,.64);
        }
        break;
    }
    case Meadow::chinchilla: {
        // Each ear catches a sound before the head tilts toward it.
        const double left=rest?arc(t,.06,.24,.40):swing(2*t);
        const double right=rest?arc(t,.39,.60,.76):swing(2*t-.17);
        const double glance=rest?arc(t,.14,.32,.57)-arc(t,.48,.73,.96):.22*swing(t);
        p.ears[0].z+=14.*left;
        p.ears[1].z-=14.*right;
        p.ears[0].x+=5.*right; p.ears[1].x+=5.*left;
        p.head.z+=.035*(left+right);
        p.face.y+=9.*glance;
        p.face.z-=12.*glance;
        p.gaze.x=std::clamp(p.gaze.x+.44*glance,-1.,1.);
        break;
    }
    case Meadow::hedgehog: {
        // Sniff twice, then tuck the nose slightly under the brow.
        const double sniff=rest?arc(t,.08,.18,.28)+.81*arc(t,.28,.35,.44):.31*swing(2*t);
        const double tuck=rest?hold(t,.53,.64,.75,.95):.23*swing(2*t+.18);
        p.head.y+=.094*tuck-.061*sniff;
        p.head.z+=.051*sniff-.037*tuck;
        p.face.x+=5.*tuck-6.*sniff;
        p.face.y+=rest?5.*sniff:2.7*swing(t);
        p.shiftChest({0.,.025*tuck,.012*sniff});
        if (rest) closeEyes(p,.83*arc(t,.56,.67,.77));
        break;
    }
    default:break;
    }
}

} // namespace wild_detail

inline void wildMotion(Pose &p, const SCModel &m, int clip, double phase) {
    using namespace wild_detail;
    if (clip < 0 || clip >= SCClipCount || !std::isfinite(phase))
        return;
    const bool fox = m.species == SCSpeciesFox;
    const double t = std::clamp(phase, 0., 1.);
    if (grove::active(m)) {
        grove::play(p,m,clip,t);
        if (clip != SCPurr && clip != SCMeow) {
            tuck(p,false,clip,t,m.earDrop);
            ears(p,false,m.earDrop,clip,t);
        }
        pond(p,m,clip,t);
        meadow(p,m,clip,t);
        return;
    }
    if (river::active(m)) {
        river::play(p,m,clip,t);
        if (clip != SCPurr && clip != SCMeow) {
            tuck(p,false,clip,t,m.earDrop);
            ears(p,false,m.earDrop,clip,t);
        }
        pond(p,m,clip,t);
        return;
    }
    if (forest::active(m)) {
        forest::play(p, m, clip, t);
        tuck(p, false, clip, t, m.earDrop);
        ears(p, false, m.earDrop, clip, t);
        return;
    }
    if (m.species == SCSpeciesDog && m.speciesVersion)
        cushion(p, m, clip, t);
    if (!fox && m.species != SCSpeciesRabbit)
        return;
    if (!fox)
        crouch(p, clip, t);
    switch (clip) {
    case SCWalk:
    case SCRun:
    case SCTiptoe:
    case SCTrot:
    case SCCanter:
        if (fox)
            trot(p, clip, t);
        else
            hop(p, m, clip, t);
        break;
    case SCIdle:
    case SCSit:
    case SCLoading:
    case SCListen:
        notice(p, fox, clip, t);
        break;
    case SCPurr:
        trust(p, m, fox, t);
        break;
    case SCMeow:
        call(p, m, fox, t);
        break;
    case SCTailChase:
        if (!fox)
            binky(p, m, t);
        break;
    case SCGroom:
        if (!fox)
            wash(p, m, t);
        break;
    case SCKnead:
        if (!fox)
            thump(p, m, t);
        break;
    case SCStalk:
    case SCPounce:
        hunt(p, fox, clip, t);
        break;
    default:
        accents(p, fox, clip, t);
    }
    // A custom long tail needs a curved path through the hop. The rabbit
    // tuft only animates its first links, projecting the rest in a straight line.
    if (fox || m.tailLength > 4)
        brush(p, clip, t);
    else
        puff(p);
    tuck(p, !fox, clip, t, m.earDrop);
    individual(p, m, clip, t);
    ears(p, !fox, m.earDrop, clip, t);
}

inline const char *wildTitle(const SCModel &m, int clip) {
    if (m.species==SCSpeciesOtter && !std::strcmp(m.name,"Lotus")) {
        if (clip==SCIdle) return "Gill flutter";
        if (clip==SCWalk) return "Fin swish";
    } else if (m.species==SCSpeciesFerret && !std::strcmp(m.name,"Kiwi")) {
        if (clip==SCIdle) return "Watch a fly";
        if (clip==SCWalk) return "Gecko steps";
    } else if (m.species==SCSpeciesGuineaPig && !std::strcmp(m.name,"Shelly")) {
        if (clip==SCIdle) return "Shell peek";
        if (clip==SCWalk) return "Turtle stroll";
    }
    if (clip==SCIdle || clip==SCWalk) {
        using wild_detail::Meadow;
        switch (wild_detail::meadowBody(m)) {
        case Meadow::capybara: return clip==SCIdle?"Sunbathe":"Easy amble";
        case Meadow::chinchilla: return clip==SCIdle?"Twitch both ears":"Springy steps";
        case Meadow::hedgehog: return clip==SCIdle?"Sniff and tuck":"Snuffle along";
        default: break;
        }
    }
    if (grove::active(m)) return grove::title(m,clip);
    if (river::active(m)) return river::title(m,clip);
    if (forest::active(m))
        return forest::title(m, clip);
    if (m.species == SCSpeciesFox) {
        switch (clip) {
        case SCIdle:
            return "Catch a scent";
        case SCWalk:
            return "Light trot";
        case SCRun:
            return "Dash";
        case SCSit:
            return "Sit and watch";
        case SCLoading:
            return "Wait and listen";
        case SCSleep:
            return "Curl in brush";
        case SCWake:
            return "Uncurl and stretch";
        case SCLeft:
            return "Left paw";
        case SCRight:
            return "Right paw";
        case SCBoth:
            return "Both paws";
        case SCPurr:
            return "Cheek nuzzle";
        case SCStretch:
            return "Long stretch";
        case SCMeow:
            return "Yip";
        case SCListen:
            return "Listen for rustling";
        case SCTiptoe:
            return "Soft steps";
        case SCStalk:
            return "Track a sound";
        case SCPounce:
            return "Snow pounce";
        case SCRear:
            return "Look over";
        case SCStar:
            return "Fox leap";
        case SCBoop:
            return "Nose tap";
        default:
            return nullptr;
        }
    }
    if (m.species == SCSpeciesRabbit) {
        switch (clip) {
        case SCIdle:
            return "Sniff the air";
        case SCWalk:
            return "Hop";
        case SCRun:
            return "Bound";
        case SCSit:
            return "Sit and listen";
        case SCSleep:
            return "Doze";
        case SCPurr:
            return "Forehead nudge";
        case SCMeow:
            return "Nose twitch";
        case SCYarn:
            return "Chase the toy";
        case SCListen:
            return "Turn an ear";
        case SCGroom:
            return "Wash cheeks";
        case SCTiptoe:
            return "Tiny hop";
        case SCTrot:
            return "Springy hop";
        case SCCanter:
            return "Skip";
        case SCTailChase:
            return "Binky";
        case SCKnead:
            return "Double thump";
        case SCStalk:
            return "Crouch";
        case SCPounce:
            return "Hop to it";
        case SCEat:
            return "Nibble";
        case SCYum:
            return "Chew";
        default:
            return nullptr;
        }
    }
    return nullptr;
}
} // namespace shadow
