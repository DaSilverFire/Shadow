#pragma once
// Greetings are played over a moving idle. Keep the existing foot-release
// windows, sound cues and prop contacts, including during a change of pet.
#include "WildMotion.hpp"

namespace shadow {
namespace wild_greeting {
using wild_detail::arc;
using wild_detail::closeEyes;
using wild_detail::cycle;
using wild_detail::hold;
using wild_detail::swing;
using wild_detail::twitch;

struct Greeting {
    Pose &p;
    const SCModel &m;
    const bool fox;
    const int hand;
    const double t, aim, sign, weight;

    void attend() {
        // Give the new target the eyes before the head follows.
        const auto &rest = m.standing;
        p.shiftHip((rest.hip - p.hip) * (.67 * weight));
        p.shiftChest((rest.chest - p.chest) * (.85 * weight));
        p.head = p.head + (rest.head - p.head) * (.84 * weight);
        p.face = p.face * (1 - .97 * weight);
        p.gaze = p.gaze * (1 - weight);
        p.jaw *= 1 - weight;
        for (int i = 0; i < 2; ++i) {
            p.ears[i] = p.ears[i] + (rest.ears[i] - p.ears[i]) * (.84 * weight);
            p.blink[i] *= 1 - weight;
        }
    }

    // Offset a lifted paw along an arc around the face, then solve the
    // elbow after all the shoulder and ribcage motion is known.
    void paw(int i, double u, V3 goal, V3 toe, double around = .08) {
        auto &arm = p.legs[i];
        const double s = i ? -1 : 1;
        arm.paw = arm.paw + (goal - arm.paw) * u;
        arm.paw.x += s * around * 4 * u * (1 - u);
        arm.toe = arm.toe + (toe - arm.toe) * u;
    }

    void finish() {
        p.jaw = std::clamp(p.jaw, 0., 1.);
        const double loft = detail::eased(1.564, 2.057, p.head.z + p.offset.z);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            auto &ear = p.ears[i];
            if (m.earDrop > .5) {
                // The free end of a lop hangs below its pivot. It flies
                // out from a nod before it settles against the cheek.
                const double bob = std::clamp(.12 * (p.face.x + 4), -1., 1.);
                V3 flop{-.52 * ear.x + 7 * bob, -.64 * ear.y - 4 * s * bob, -.57 * ear.z};
                ear = ear + (flop - ear) * weight;
            } else {
                const double high = std::min(ear.x, 11 - 71 * loft);
                ear.x += (high - ear.x) * weight;
            }
            auto &arm = p.legs[i];
            const V3 delta = arm.paw - arm.root;
            const double span = std::max(.001, length(delta));
            const V3 axis = delta * (1 / span);
            const double slide = std::clamp(span - .762, 0., .139);
            const double d = span - slide;
            const double along = std::clamp(.5 * d - .015 / d, .33 * d, .487 * d);
            const double out =
                std::min(.313, std::sqrt(.005 + std::max(0., .379 * .379 - along * along)));
            const V3 pole{.39 * s, .83, -.54};
            const auto normal = sprint_detail::direction(pole - axis * dot(axis, pole));
            const auto elbow = arm.root + axis * (slide + along) + normal * out;
            arm.root = arm.root + axis * (slide * weight);
            arm.bend = arm.bend + (elbow - arm.bend) * weight;
            auto &leg = p.legs[i + 2];
            auto fitted = leg;
            sprint_detail::hindleg(fitted, s, detail::eased(.164, .419, leg.paw.z));
            leg.hock = leg.hock + (fitted.hock - leg.hock) * weight;
            leg.bend = leg.bend + (fitted.bend - leg.bend) * weight;
            leg.root = leg.root + (fitted.root - leg.root) * weight;
        }
    }

    // Set the angle of each link, keeping its live length. The brush
    // answers a turn in a broad arc. The puff flicks once at its base.
    void follow(double lift, double sweep) {
        V3 from{}, point{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const V3 was = p.tail[j], segment = was - from;
            const double wave = swing(2 * t - .27 * u);
            const bool longBrush = fox || m.tailLength > 4;
            const double yaw =
                longBrush ? .54 + 1.03 * u + .57 * sweep * (.48 + .52 * u) + .146 * wave : .29 * sweep;
            const double rise = longBrush ? -.19 + .69 * lift + .28 * detail::eased(.39, .95, u) + .14 * wave
                                    : .65 + .29 * lift + .055 * wave - .042 * u;
            const V3 dir{std::sin(yaw) * std::cos(rise), std::cos(yaw) * std::cos(rise), std::sin(rise)};
            const double span = length(segment);
            point =
                point + sprint_detail::direction(segment * (1 - weight) + dir * (span * weight)) * span;
            p.tail[j] = point;
            from = was;
        }
    }

    // At the edge the eye must look out before the nose crosses the lip.
    void peek() {
        const double shy = arc(t, 0, .094, .209);
        const double reveal = hold(t, .122, .344, .682, .948);
        const double test = arc(t, .344, .442, .531) + .73 * arc(t, .493, .582, .71);
        const double heard = arc(t, .579, .71, .856);
        const double look = aim * (reveal - .24 * shy);
        p.gaze =
            p.gaze + V3{aim * hold(t, .014, .122, .629, .82), .64 * heard - .44 * test, .82 * reveal};
        p.shiftHip({-.051 * look, .041 * shy, -.033 * reveal});
        p.shiftChest({.211 * look, -.049 * reveal, -.11 * shy - .058 * test});
        p.head = p.head +
                 V3{.439 * look, -(fox ? .108 : .053) * test, -.132 * shy - .093 * test + .119 * heard};
        p.face = p.face + V3{11 * test - 12 * heard, aim * ((fox ? 14 : 21) * reveal - 17 * heard),
                             aim * (27 * reveal - 8 * test)};
        p.bodyTwist += 11 * look;
        p.ears[hand].z += 20 * sign * reveal;
        p.ears[1 - hand].x -= (fox ? 16 : 31) * reveal - 16 * heard;
        if (!fox)
            p.jaw += twitch(1.62 * t - .499);
        closeEyes(p, .98 * arc(t, .719, .796, .86));
        follow(.28 * reveal, .59 * look);
    }
    void hook() {
        const double reach = hold(t, .104, .359, .713, .927);
        const double ready = arc(t, .01, .123, .32);
        const double curl = arc(t, .309, .397, .508);
        const double high = arc(t, .168, .298, .398);
        const double bat = arc(t, .501, .624, .738);
        const double back = arc(t, .716, .808, .951);
        p.shiftChest({.114 * sign * reach, -.107 * reach, -.083 * ready + .072 * high - .058 * curl});
        p.shiftHip({-.051 * sign * reach, 0, -.062 * reach});
        p.head = p.head + V3{.06 * sign * bat, -.101 * bat, .109 * high - .143 * curl - .108 * ready};
        p.face = p.face + V3{13 * curl + 10 * bat, sign * (16 * reach - 14 * back),
                             aim * (26 * reach - 9 * curl)};
        p.gaze = p.gaze + V3{aim * weight, -.67 * reach, .61 * reach};
        p.ears[hand].y -= 16 * sign * bat;
        p.ears[1 - hand].x -= (fox ? 18 : 35) * curl;
        p.jaw += fox ? .163 * back : twitch(1.42 * t - .502);
        paw(hand, reach,
            {sign * (.87 + .136 * bat - .054 * high), -.872 - .133 * bat,
             .947 + .252 * high - .109 * curl + .057 * bat},
            {23 + 26 * curl - 59 * high - 31 * bat, sign * 14 * bat, sign * 28}, .16);
        closeEyes(p, .93 * arc(t, .749, .819, .897));
        follow(.28 * high + .39 * bat, -.37 * sign * reach);
    }

    // A high pad salutes. A fox repeats the gesture with its brush,
    // a rabbit with the opposite ear, a fraction of a beat later.
    void wave() {
        const double up = hold(t, .123, .371, .711, .907);
        const double prep = arc(t, 0, .123, .326);
        const double down = arc(t, .784, .899, 1);
        const double hello = arc(t, .288, .394, .511);
        const double reply = arc(t, .513, .631, .775);
        const double tap = hello + reply;
        const double echo = arc(t, .32, .473, .624) + .8 * arc(t, .586, .729, .853);
        p.shiftHip({-.061 * sign * weight, 0, -.091 * weight});
        p.shiftChest(
            {-.091 * sign * weight, -.124 * up, (fox ? .061 : .153) * up - .098 * prep - .069 * down});
        p.head = p.head + V3{-.185 * sign * weight, -.093 * up,
                             (fox ? .094 : .152) * up - .123 * prep - .117 * down};
        p.face =
            p.face + V3{-8 * up + 4 * echo, -sign * (15 * hello + 7 * reply), aim * (13 * up - 7 * tap)};
        p.gaze = p.gaze + V3{aim * .61 * up, .48 * up, .89 * up};
        p.bodyTwist -= 11 * sign * up;
        p.ears[hand].x += 12 * prep - 14 * hello + 8 * reply;
        p.ears[1 - hand].y -= sign * (fox ? 11 : 27) * echo;
        p.ears[1 - hand].x -= (fox ? 9 : 23) * echo;
        p.jaw += fox ? .19 * tap : twitch(1.68 * t - .67);
        const double turn = tap - .85 * arc(t, .384, .509, .629);
        paw(hand, up,
            {sign * ((fox ? .737 : .629) + (fox ? .045 : .101) * turn), -.947 - .079 * hello,
             1.227 + .119 * tap},
            {-83 + 9 * turn, sign * 20 * turn, sign * (12 + 11 * turn)}, .141);
        closeEyes(p, .89 * arc(t, .807, .883, .949));
        follow(.11 + 1.06 * echo - .22 * down, sign * (.95 * turn - .063 * up));
    }

    void jump() {
        const double load = arc(t, 0, .135, .245);
        const double first = arc(t, .193, .335, .502), second = arc(t, .571, .666, .782);
        const double air = first + second;
        const double launch = first + (fox ? .94 : .624) * second;
        const double land = arc(t, .429, .523, .621) + .73 * arc(t, .715, .805, .941);
        const double bank = sign * (first - .79 * second);
        const double nose = fox ? arc(t, .324, .469, .59) + .68 * arc(t, .65, .739, .851) : 0;
        const double tuck = load + .81 * land;
        p.shiftHip(
            {(fox ? .049 : .122) * bank, -.053 * load, .194 * launch - .138 * tuck + .069 * nose});
        p.shiftChest(
            {-(fox ? .05 : .096) * bank, -.059 * launch, .116 * launch - .212 * tuck - .042 * nose});
        p.offset.z += (fox ? .193 : .206) * launch;
        p.head = p.head + V3{-.121 * bank, -.092 * launch, .111 * launch - .259 * tuck - .088 * nose};
        p.face =
            p.face + V3{8 * tuck - 11 * launch + 21 * nose, -13 * bank, fox ? 6 * bank : -14 * bank};
        p.haunchTwist += 18 * bank;
        p.bodyTwist -= 14 * bank;
        p.back.z += .056 * load - .038 * launch;
        p.squeeze += .073 * land - .037 * launch;
        p.gaze = p.gaze + V3{.43 * bank, .64 * launch - .78 * nose, .83 * launch};
        p.jaw += fox ? .21 * launch : twitch(1.12 * t - .748);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double kick = i == hand ? first : second;
            const double out = fox ? .047 : .117;
            p.shiftPaw(i, {.049 * s * air, (fox ? -.272 : -.125) * launch, .239 * launch + .072 * kick});
            p.shiftPaw(i + 2,
                       {out * s * air, .179 * launch, (fox ? .212 : .264) * launch + .074 * kick});
            p.legs[i].toe.x += (fox ? -22 : 33) * air;
            p.legs[i + 2].toe.x += 29 * air;
            p.ears[i] =
                p.ears[i] + V3{12 * land - (fox ? 19 : 38) * air, s * 9 * air + 16 * bank, -11 * bank};
        }
        closeEyes(p, .94 * land);
        follow(.19 + .57 * nose + .12 * bank, -.66 * bank);
    }

    void nestle() {
        const double lower = arc(t, .012, .103, .211);
        const double first = hold(t, .067, .269, .334, .493);
        const double other = hold(t, .408, .583, .689, .875);
        const double soft = hold(t, .085, .26, .599, .815);
        const double nudge = hold(t, .129, .396, .518, .799);
        const double lift = arc(t, .393, .601, .786);
        const double release = arc(t, .683, .809, .973);
        const double lean = sign * (fox ? first - other : nudge);
        const double press = fox ? first + other : soft;
        p.shiftHip({-.044 * lean, .038 * lower, -.095 * soft});
        p.shiftChest(
            {(fox ? .126 : .177) * lean, -.086 * press, -.083 * lower - .092 * soft + .042 * lift});
        p.head = p.head + V3{(fox ? .266 : .361) * lean, -.197 * press,
                             -.141 * lower - .126 * soft + .094 * lift};
        p.face = p.face + V3{9 * lower - 9 * press - 13 * lift, (fox ? 25 : -16) * lean,
                             8 * lean + 7 * sign * release};
        p.bodyTwist += (fox ? 12 : -12) * lean;
        p.gaze = p.gaze + V3{.36 * lean, .27 * release, .43 * press};
        p.squeeze += .055 * press;
        if (fox) {
            closeEyes(p, hold(t, .106, .225, .358, .458) + hold(t, .461, .546, .724, .872));
            p.jaw += .55 * arc(t, .571, .659, .744);
        } else {
            closeEyes(p, hold(t, .118, .252, .656, .842));
            p.jaw += twitch(2.08 * t - .337) + .78 * twitch(2.08 * t - 1.211);
        }
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double ear = i == hand ? soft : hold(t, .162, .361, .691, .868);
            p.ears[i] = p.ears[i] +
                        V3{-(fox ? 17 : 57) * ear + 13 * release, s * (12 * ear + 5 * lean), -11 * lean};
        }
        follow(.31 + .42 * lift, .62 * lean);
    }

    void dig() {
        const double focus = hold(t, .031, .227, .741, .943);
        const double left = arc(t, .357, .482, .582);
        const double right = arc(t, .584, .658, .739);
        const double shift = sign * (arc(t, .239, .392, .48) - arc(t, .487, .59, .699));
        const double press = arc(t, .469, .569, .651) + .84 * arc(t, .674, .754, .851);
        const double look = arc(t, .714, .836, .974);
        const double scratch = left + right;
        p.shiftHip({(fox ? .064 : .146) * shift, -.057 * focus, .112 * focus - .034 * press});
        p.shiftChest({-.069 * shift, -.141 * focus,
                      -(fox ? .266 : .183) * focus + .067 * scratch - .048 * press});
        p.head = p.head + V3{-.076 * shift - .139 * sign * (left - right), -.13 * focus,
                             -(fox ? .314 : .253) * focus + .113 * scratch - .066 * press + .054 * look};
        p.face =
            p.face + V3{8 * focus + 9 * press - 11 * look, 13 * shift, -12 * shift + 9 * sign * look};
        p.bodyTwist += 10 * shift;
        p.haunchTwist -= 12 * shift;
        p.gaze = p.gaze + V3{.67 * sign * (left - right), -.78 * focus, .7 * look};
        p.back.z += .084 * focus;
        p.jaw += fox ? .189 * press : twitch(1.8 * t - .399) + twitch(1.8 * t - 1.24);
        closeEyes(p, .942 * arc(t, .693, .762, .821));
        for (int i = 0; i < 2; ++i) {
            const bool lead = i == hand;
            const double s = i ? -1 : 1;
            const double u = lead ? left : right;
            const double rake = lead ? detail::eased(.433, .561, t) : detail::eased(.62, .713, t);
            const double reach = fox ? .664 : .572;
            p.shiftPaw(i, {s * .173 * u, (-reach + .577 * rake) * u, (.318 - .095 * rake) * u});
            p.legs[i].toe.x += (47 * rake - 15) * u;
            p.ears[i] =
                p.ears[i] + V3{(fox ? 9 : -26) * focus + 14 * u, s * (9 * press - 11 * u), 9 * shift};
        }
        follow(.46 + .24 * scratch, -.67 * shift);
    }

    void sneeze() {
        const double tickle = arc(t, .012, .091, .184);
        const double catchBreath = arc(t, .115, .209, .289);
        const double inhale = arc(t, .212, .343, .441);
        const double first = arc(t, .376, .452, .549);
        const double next = fox ? .81 * arc(t, .592, .671, .751) : 0;
        const double snap = first + next;
        const double rebound = arc(t, .467, .568, .689);
        const double dab = hold(t, .535, .636, .757, .928);
        const double tremor = hold(t, .091, .198, .334, .428) * swing(t * 13.39);
        const double touch = fox ? 0 : dab;
        p.shiftHip({-.044 * sign * dab, .028 * inhale, -.093 * snap});
        p.shiftChest({-.078 * sign * dab, -.093 * snap, .098 * inhale - .207 * snap});
        p.head =
            p.head + V3{-.089 * sign * dab, -.18 * snap + .062 * inhale,
                        .093 * catchBreath + .195 * inhale - .323 * snap + .017 * tremor - .082 * touch};
        p.face = p.face + V3{-13 * catchBreath - 21 * inhale + 19 * snap + 8 * tickle,
                             sign * (8 * tickle - 9 * snap + 11 * touch), 10 * sign * rebound};
        p.squeeze += .114 * snap - .054 * inhale;
        p.back.z += .07 * snap;
        p.gaze = p.gaze + V3{-.42 * sign * tickle, .78 * inhale, .81 * tickle};
        p.jaw += .91 * snap + (fox ? .154 * catchBreath : .032 * tickle);
        closeEyes(p, hold(t, .341, .423, .47, .558));
        if (fox)
            closeEyes(p, hold(t, .59, .654, .688, .749));
        else
            p.blink[hand] = std::max(p.blink[hand], .863 * dab);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            p.ears[i] =
                p.ears[i] + V3{9 * inhale - 26 * snap + 19 * rebound,
                               s * (13 * snap - (fox ? 11 : 5) * inhale + (fox ? 6 : 3) * tremor),
                               s * 14 * catchBreath};
        }
        paw(hand, dab,
            fox ? V3{.433 * sign, -.783, .498 + .14 * next}
                : V3{.27 * sign, -1.164, 1.09 + .104 * rebound},
            fox ? V3{33, 0, 9 * sign} : V3{63, 17 * sign, -12 * sign}, .14);
        follow(.35 + .41 * snap, .37 * sign * (inhale - rebound));
    }

    // The glint meets a fox's nose or the space between two rabbit
    // paws at .43. It escapes only once they have landed and looked.
    void catchLight() {
        const double trace = hold(t, .015, .109, .236, .369);
        const double crouch = arc(t, .084, .202, .325);
        const double jump = arc(t, .304, .407, .521);
        const double up = hold(t, .215, .36, .46, .572);
        const double land = arc(t, .458, .552, .683);
        const double followUp = hold(t, .592, .711, .817, .98);
        const double close = arc(t, .359, .452, .562);
        const double nose = fox ? arc(t, .302, .394, .49) : 0;
        const double flick = sign * (arc(t, 0, .107, .218) - arc(t, .138, .233, .343));
        p.shiftHip({-.043 * flick, -.061 * crouch, -.128 * crouch + .113 * jump - .121 * land});
        p.shiftChest({.071 * flick, -.086 * up, -.192 * crouch + .119 * up - .158 * land});
        p.offset.z += (fox ? .188 : .217) * jump;
        p.head = p.head + V3{.144 * flick - .145 * sign * followUp, -.132 * nose + .051 * close,
                             -.231 * crouch + .187 * up - .201 * land + .056 * followUp};
        p.face = p.face + V3{-9 * trace - (fox ? 21 : 8) * up + 11 * land - 12 * followUp,
                             11 * flick + 8 * sign * close, 23 * flick - 19 * sign * followUp};
        p.gaze = p.gaze + V3{.96 * flick - .91 * sign * followUp, .76 * trace + .86 * up - .67 * land,
                             .89 * followUp};
        p.squeeze += .068 * land - .039 * jump;
        p.jaw +=
            fox ? .979 * hold(t, .289, .361, .394, .451) + .223 * followUp : twitch(2.12 * t - 1.267);
        closeEyes(p, .98 * arc(t, .424, .494, .592));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double lift =
                i == hand ? hold(t, .197, .363, .764, .908) : hold(t, .239, .392, .748, .873);
            const double u = fox ? lift * (1 - detail::eased(.457, .571, t)) : lift;
            const double open = detail::eased(.595, .753, t);
            const V3 reach = fox ? V3{.342 * s, -.742, .527 + .19 * jump}
                                 : V3{s * (.245 + .412 * open), -1.168 + .084 * open,
                                      1.041 + .183 * open - .138 * land};
            paw(i, u, reach, fox ? V3{28, 0, -7 * s} : V3{24 - 87 * open, -28 * s, 9 * s}, .076);
            p.shiftPaw(i + 2, {s * .109 * jump, .172 * jump, .224 * jump});
            p.legs[i + 2].toe.x += 22 * jump;
            p.ears[i] = p.ears[i] + V3{(fox ? -19 : -37) * jump + 14 * land,
                                       s * (13 * followUp - 7 * close), -15 * flick};
        }
        follow(.24 + .42 * land, -.57 * sign * followUp + .33 * flick);
    }

    void kiss() {
        const double u = hold(t, .163, .344, .737, .904);
        const double expect = arc(t, .012, .177, .418);
        const double first = arc(t, .284, .459, .57);
        const double second = arc(t, .564, .694, .834);
        const double close = hold(t, .174, .34, .64, .822);
        const double send = detail::eased(.487, .683, t);
        const double press = fox ? first + .8 * second : first;
        p.shiftHip({-.054 * sign * close, .024 * expect, -.066 * close});
        p.shiftChest({-.048 * sign * close, -(fox ? .179 : .093) * close, .083 * close - .06 * expect});
        p.head = p.head + V3{(fox ? .078 : -.086) * sign * press, -(fox ? .352 : .158) * press,
                             .107 * close - .047 * expect - .021 * press};
        p.face = p.face + V3{-13 * press + 6 * expect, sign * (11 * first - 12 * second),
                             sign * (9 * second - 6 * expect)};
        p.gaze = p.gaze + V3{.48 * sign * close, .45 * press, .67 * close};
        p.squeeze += .052 * press;
        if (fox) {
            p.jaw += .068 * first + .047 * second;
            closeEyes(p, hold(t, .296, .421, .492, .574) + hold(t, .568, .658, .723, .828));
            paw(hand, u, {.424 * sign, -.821 - .171 * press, .603 + .132 * first},
                {22, 16 * sign, 7 * sign});
        } else {
            p.jaw += twitch(2.04 * t - .698) + .76 * twitch(2.04 * t - 1.331);
            closeEyes(p, hold(t, .229, .379, .558, .776));
            paw(hand, u, {(.209 + .544 * send) * sign, -1.204 + .24 * send, 1.028 + .166 * send},
                {42 - 113 * send, -19 * sign, (27 * send - 17) * sign}, .108);
        }
        p.ears[hand].x -= (fox ? 16 : 34) * first;
        p.ears[1 - hand].x -= (fox ? 14 : 29) * second;
        p.ears[1 - hand].z += 17 * sign * close;
        follow(.079 + .41 * first + .34 * second, .34 * sign * (first - second));
    }

    // Two diagonal foot placements change the heading. A supporting pad
    // counter-rotates by the exact body angle until its next actual step.
    void show() {
        const double turn = hold(t, .087, .329, .64, .879);
        const double angle = (fox ? 46 : 52) * sign;
        const double hear = arc(t, .018, .149, .306);
        const double first = arc(t, .236, .381, .485);
        const double next = arc(t, .441, .557, .703);
        const double echo = arc(t, .602, .731, .851);
        const double song = first + .87 * next;
        const double up = hold(t, .148, .306, .604, .813);
        p.turn.z += turn * angle;
        p.shiftHip({.054 * sign * turn, -.079 * up, -(fox ? .121 : .068) * up});
        p.shiftChest({-.048 * sign * turn, .039 * up, (fox ? .109 : .143) * up - .049 * hear});
        p.head = p.head + V3{-.067 * sign * turn, -.044 * up, .132 * up + .059 * song - .079 * echo};
        p.face =
            p.face + V3{-(fox ? 12 : 7) * up - (fox ? 19 : 5) * song, sign * (13 * hear - 12 * echo),
                        -sign * ((fox ? 17 : 29) * turn - 9 * echo)};
        p.gaze = p.gaze + V3{-sign * .78 * turn, .76 * up, .92 * echo};
        p.back.z += .092 * up;
        if (fox) {
            p.jaw += .84 * first + .69 * next;
            closeEyes(p, .89 * first + .79 * next);
        } else {
            p.jaw += twitch(2.32 * t - .772) + twitch(2.32 * t - 1.241);
            closeEyes(p, .99 * arc(t, .704, .776, .845));
        }
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double wave = i == hand ? first : next;
            p.ears[i] = p.ears[i] + V3{9 * hear - (fox ? 13 : 32) * wave + 8 * echo,
                                       s * ((fox ? 11 : 42) * wave - 4 * up), s * 13 * echo};
        }
        place(angle, turn);
        follow(.34 + .47 * song, .62 * turn - .41 * sign * echo);
    }
    void place(double angle, double turn) {
        for (int i = 0; i < 4; ++i) {
            const bool lead = (i % 2 == hand) == (i < 2);
            const double u = lead ? hold(t, .061, .198, .762, .896) : hold(t, .212, .349, .61, .746);
            const double step = 4 * u * (1 - u);
            const double delta = angle * (u - turn);
            const double s = i % 2 ? -1 : 1;
            const auto pad = p.legs[i].paw;
            p.shiftPaw(i, matrix(turnBy(0, 0, delta)) * pad - pad +
                              V3{.073 * s * step, 0, (i < 2 ? .19 : .138) * step});
            p.legs[i].toe.z += delta;
            p.legs[i].toe.x += (i < 2 ? -18 : 18) * step;
        }
    }
};

// The red panda and raccoon signal with both the wrists and the brush.
// Share the limb solver and support clock, while the performances stay
// separate from those for the shorter paws and ears above.
struct Woodland : Greeting {
    bool panda() const { return m.species == SCSpeciesRedPanda; }

    void brush(double up, double sweep, double wrap = 0) {
        V3 prior{}, point{};
        for (int j = 0; j < tailJoints; ++j) {
            const V3 old = p.tail[j], line = old - prior;
            const double u = (j + .5) / tailJoints;
            const double echo = swing(t * 1.8 - u * .33);
            const double yaw = .57 + 1.49 * u + .31 * sweep * (.48 + .52 * u) + .087 * echo;
            const double rest = .87 + 2.79 * detail::eased(0, .693, u);
            const double angle = yaw + (rest - yaw) * wrap;
            const double pitch = (panda() ? -.37 : -.07) + .889 * up + .399 * u + .129 * echo;
            const double q = pitch + (-.19 + .317 * u - pitch) * wrap;
            const V3 tangent{std::sin(angle) * std::cos(q), std::cos(angle) * std::cos(q), std::sin(q)};
            const double span = length(line);
            point =
                point + sprint_detail::direction(line * (1 - weight) + tangent * (weight * span)) * span;
            p.tail[j] = point;
            prior = old;
        }
    }

    void reveal() {
        const double shy = arc(t, 0, .121, .216);
        const double look = hold(t, .118, .334, .697, .946);
        const double sniff = arc(t, .323, .41, .542) + .77 * arc(t, .529, .609, .716);
        const double ear = arc(t, .547, .68, .806);
        const double lean = aim * (look - .18 * shy);
        p.shiftHip({-.093 * lean, .027 * shy, -.091 * look});
        p.shiftChest({.209 * lean, -.064 * look, -.111 * shy - .063 * sniff});
        p.head = p.head + V3{.454 * lean, -(panda() ? .061 : .154) * sniff,
                             -.143 * shy - .092 * sniff + .089 * ear};
        p.face = p.face + V3{9 * shy + 12 * sniff - 11 * ear,
                             aim * ((panda() ? 23 : 12) * look - 13 * ear), aim * (21 * look + 8 * ear)};
        p.bodyTwist += 11 * lean;
        p.gaze = p.gaze + V3{aim * hold(t, .031, .127, .617, .887), .68 * ear - .64 * sniff, .76 * look};
        p.ears[hand].x -= 12 * shy;
        p.ears[1 - hand].y += sign * (panda() ? 17 : 23) * ear;
        closeEyes(p, .936 * arc(t, .712, .778, .849));
        brush(.34 * look, .82 * lean);
    }

    void handSign(bool hook) {
        const double u = hook ? hold(t, .104, .359, .713, .927) : hold(t, .123, .371, .711, .907);
        const double load = arc(t, .007, .114, .278);
        const double first = arc(t, .26, .394, .532);
        const double next = arc(t, .506, .624, .786);
        const double turn = first - arc(t, .364, .505, .639) + .81 * next;
        const double deep = arc(t, .714, .832, .987);
        const double side = sign * (hook ? .091 : -.101);
        p.shiftHip({-.073 * sign * weight, .032 * load, -.127 * weight});
        p.shiftChest({side * weight, -.123 * u, -.132 * load + .072 * u - .078 * deep});
        p.head = p.head + V3{sign * (hook ? .037 : -.189) * weight, -.124 * u,
                             -.167 * load + (hook ? -.032 : .116) * u - .083 * deep};
        p.face = p.face + V3{(hook ? 9 : -8) * u - 7 * next, sign * ((hook ? 12 : -16) * u + 7 * turn),
                             aim * (hook ? 19 : 12) * u};
        p.bodyTwist -= sign * 8 * u;
        p.gaze = p.gaze + V3{aim * weight, (hook ? -.74 : .62) * u, .81 * u};
        p.ears[hand].y += sign * 13 * next;
        p.ears[1 - hand].x += 14 * first - 11 * deep;
        if (hook) {
            // A broad palm hooks the lip. The raccoon's wrist rolls
            // under to scoop a second time on the way back.
            const double over = arc(t, .183, .291, .397);
            const double reach = panda() ? .124 : .169;
            paw(hand, u,
                {sign * (.871 + reach * next - .086 * over), -.912 - .074 * next,
                 .919 + .261 * over - .143 * first + .084 * next},
                {27 + 23 * first - 54 * over - (panda() ? 26 : 68) * next,
                 sign * (panda() ? 4 : 36) * next, sign * 31},
                .156);
        } else {
            const double flutter = waveFinger();
            paw(hand, u,
                {sign * ((panda() ? .732 : .656) + (panda() ? .109 : .065) * turn), -.921 - .075 * first,
                 1.219 + .128 * first + .09 * next + .049 * flutter},
                {-89 + (panda() ? 12 * turn : 18 * flutter), sign * (panda() ? 31 * turn : 20 * flutter),
                 sign * (10 + 9 * turn)},
                .116);
            p.head.x -= sign * .052 * turn;
            p.jaw += panda() ? .161 * next : 0.;
        }
        closeEyes(p, .91 * arc(t, .777, .875, .934));
        brush(.25 + .53 * next + .32 * first, .83 * turn * sign);
    }

    double waveFinger() const { return panda() ? 0. : swing(t * 6.1) * hold(t, .231, .342, .718, .821); }

    void bound() {
        const double prep = arc(t, 0, .138, .24);
        const double first = arc(t, .193, .335, .502), other = arc(t, .571, .666, .782);
        const double spring = first + (panda() ? .76 : .568) * other;
        const double turn = sign * (first - other);
        const double land = arc(t, .418, .523, .653) + .72 * arc(t, .724, .808, .951);
        const double squash = prep + .82 * land;
        p.offset.z += (panda() ? .222 : .178) * spring;
        p.shiftHip({-.105 * turn, .033 * spring, .174 * spring - .124 * squash});
        p.shiftChest({.063 * turn, -.068 * spring, .102 * spring - .216 * squash});
        p.head = p.head + V3{.106 * turn, -.081 * spring, .157 * spring - .261 * squash};
        p.face = p.face + V3{11 * land - 12 * spring, (panda() ? 16 : -13) * turn, 12 * turn};
        p.bodyTwist += 14 * turn;
        p.haunchTwist -= 16 * turn;
        p.squeeze += .074 * land - .033 * spring;
        p.gaze = p.gaze + V3{.71 * turn, .57 * spring, .89 * first};
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double lead = i == hand ? first : other;
            p.shiftPaw(i, {(panda() ? .17 : .041) * s * spring, -.124 * spring - .163 * lead,
                           .257 * spring + .071 * lead});
            p.shiftPaw(i + 2, {.121 * s * spring, .133 * spring, .179 * spring + .044 * lead});
            p.legs[i].toe.x += (panda() ? -44 : 32) * spring;
            p.legs[i + 2].toe.x += 21 * spring;
            p.ears[i] = p.ears[i] + V3{14 * land - 21 * spring, s * 13 * spring, 15 * turn};
        }
        closeEyes(p, .96 * land);
        brush(.25 + .366 * land, -.83 * turn);
    }

    void curl() {
        const double first = hold(t, .046, .259, .339, .512);
        const double second = hold(t, .423, .582, .741, .917);
        const double low = hold(t, .088, .317, .672, .916);
        const double yaw = panda() ? first + .34 * second : sign * (first - .72 * second);
        const double lift = arc(t, .636, .758, .887);
        const double rub = first + second;
        p.shiftHip({-.047 * yaw, .018 * low, -.169 * low});
        p.shiftChest({.121 * yaw, -.096 * low, -.12 * low + .067 * lift});
        p.head = p.head + V3{.253 * yaw, -(panda() ? .15 : .248) * low, -.207 * low + .141 * lift};
        p.face =
            p.face + V3{10 * first - 16 * second, (panda() ? 20 : -17) * yaw, (panda() ? 29 : 12) * yaw};
        p.bodyTwist += 11 * yaw;
        p.squeeze += .048 * rub;
        p.gaze = p.gaze + V3{.54 * yaw, -.31 * first, .67 * lift};
        closeEyes(p, hold(t, .116, .247, .722, .871) - .41 * arc(t, .439, .509, .618));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            p.ears[i] = p.ears[i] + V3{-16 * rub + 9 * lift, s * 14 * low + 5 * yaw, 9 * yaw};
        }
        brush(.27 * lift, .31 * yaw, panda() ? low : 0.);
    }

    void search() {
        const double look = hold(t, .033, .189, .738, .953);
        const double left = arc(t, .357, .482, .582), right = arc(t, .584, .658, .739);
        const double see = arc(t, .716, .832, .953);
        const double advance = sign * (left - right);
        const double sway = sign * (arc(t, .111, .363, .536) - arc(t, .461, .611, .748));
        const double scoop = left + right;
        p.shiftHip({(panda() ? .146 : .068) * sway, .026 * look, -.061 * look + .099 * scoop});
        p.shiftChest({-.077 * advance, -.141 * look, -.188 * look + .079 * scoop});
        p.head = p.head + V3{-.134 * advance, -.161 * look, -.261 * look + .121 * scoop + .072 * see};
        p.face =
            p.face + V3{9 * look - 11 * see, (panda() ? 13 : 7) * sway, -11 * sway + 9 * sign * see};
        p.gaze = p.gaze + V3{.77 * advance, -.84 * look, .84 * see};
        p.ears[hand].x += 17 * left;
        p.ears[1 - hand].z -= 14 * sign * right;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const bool lead = i == hand;
            const double draw = lead ? detail::eased(.47, .57, t) : detail::eased(.643, .727, t);
            const double u = lead ? left : right;
            p.shiftPaw(i, {s * (panda() ? .171 : .079) * u, (-.61 + (panda() ? .223 : .541) * draw) * u,
                           ((panda() ? .383 : .291) - .138 * draw) * u});
            p.legs[i].toe =
                p.legs[i].toe + V3{(panda() ? -33 : 47) * u, s * (panda() ? 9 : -36) * u, 14 * s * u};
        }
        closeEyes(p, .804 * arc(t, .741, .802, .899));
        brush(.39 + .28 * see, .67 * sway);
    }

    void sneeze() {
        const double wait = arc(t, .037, .13, .241);
        const double breath = arc(t, .21, .347, .431);
        const double sneeze =
            arc(t, .376, .45, .539) + (panda() ? .741 : .543) * arc(t, .605, .674, .751);
        const double back = arc(t, .471, .558, .643);
        const double u = hold(t, .535, .636, .757, .928);
        const double tick = waveFinger() * wait;
        p.shiftHip({-.043 * sign * u, .035 * breath, -.091 * sneeze});
        p.shiftChest({-.059 * sign * u, -.094 * sneeze, .093 * breath - .181 * sneeze});
        p.head =
            p.head + V3{-.068 * sign * u, -.117 * sneeze, .197 * breath - .282 * sneeze + .047 * back};
        p.face = p.face + V3{-18 * breath + 20 * sneeze, sign * (11 * wait - 14 * back),
                             13 * sign * back + 4 * tick};
        p.squeeze += .084 * sneeze - .047 * breath;
        p.gaze = p.gaze + V3{.46 * sign * wait, .71 * breath, .87 * wait};
        p.jaw += .691 * sneeze;
        closeEyes(p, hold(t, .371, .413, .488, .557) + .96 * hold(t, .623, .667, .705, .757));
        paw(hand, u,
            panda() ? V3{.557 * sign, -.837, .748} : V3{.326 * sign, -1.19, 1.065 - .14 * sneeze},
            {panda() ? -18. : 57., -33 * sign, 15 * sign}, .136);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            p.ears[i] = p.ears[i] + V3{9 * breath - 23 * sneeze + 12 * back,
                                       s * (18 * sneeze - 6 * wait), s * 11 * back};
        }
        brush(.235 + .453 * back, .53 * sign * (breath - sneeze));
    }

    // A glint startles a panda onto its hind feet, pads out and very
    // still for one beat. A raccoon cups it, turns it over and opens
    // both hands on discovering it has gone.
    void catchLight() {
        const double track = sign * (arc(t, .044, .128, .217) - arc(t, .144, .229, .317));
        const double squat = arc(t, .058, .203, .312);
        const double air = arc(t, .304, .407, .521);
        const double up = hold(t, .209, .384, .592, .834);
        const double steady = arc(t, .499, .567, .65);
        const double landed = arc(t, .71, .87, .979);
        const double look = arc(t, .531, .675, .863);
        const double upright = panda() ? up : .37 * up;
        const double catchIt = arc(t, .194, .397, .541);
        const double beat = waveFinger() * look;
        p.shiftHip({.037 * track, -.035 * up, -.151 * up - .101 * squat + .034 * air});
        p.shiftChest({.04 * track, .406 * upright - .099 * catchIt,
                      .259 * upright - .14 * squat - .105 * landed - .061 * steady});
        p.offset.z += (panda() ? .195 : .173) * air;
        p.head = p.head + V3{.093 * track - .076 * sign * look, .457 * upright - .108 * catchIt,
                             .267 * upright - .203 * squat - .176 * landed - .081 * steady};
        p.face = p.face + V3{-12 * catchIt + 8 * look, 9 * track - 11 * sign * look,
                             23 * track - 16 * sign * look};
        p.squeeze += .054 * landed - .044 * air + .029 * steady;
        p.gaze = p.gaze + V3{.88 * track - .77 * sign * look, .79 * catchIt - .57 * steady, .933 * up};
        p.jaw += panda() ? .294 * catchIt : .083 * look;
        closeEyes(p, .95 * arc(t, .755, .839, .933));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double u =
                i == hand ? hold(t, .197, .363, .764, .908) : hold(t, .239, .392, .748, .873);
            const double open = detail::eased(.605, .759, t);
            const V3 hands = panda() ? V3{s * (.692 + .073 * air), -.511 - .074 * catchIt,
                                          1.711 + .076 * air - .089 * steady}
                                     : V3{s * (.245 + .413 * open), -1.075 + .11 * open,
                                          1.236 - .191 * steady + .053 * s * beat};
            const V3 toe = panda() ? V3{-92, 17 * s, 19 * s} : V3{19 - 102 * open, -39 * s, 12 * s};
            paw(i, u, hands, toe, .139);
            p.shiftPaw(i + 2, {s * .083 * air, .101 * air, .188 * air});
            p.legs[i + 2].toe.x += 22 * air;
            p.ears[i] = p.ears[i] + V3{-13 * air + 11 * steady,
                                       s * ((panda() ? 19 : 7) * up - 9 * steady), s * 14 * look};
        }
        brush(.128 + .53 * air - .134 * landed, -.69 * sign * look);
    }

    void kiss() {
        const double u = hold(t, .163, .344, .737, .904);
        const double near = hold(t, .112, .302, .53, .846);
        const double press = arc(t, .297, .468, .608);
        const double send = detail::eased(.478, .692, t);
        const double reach = arc(t, .472, .666, .894);
        p.shiftHip({-.064 * sign * near, .024 * press, -.143 * near});
        p.shiftChest({-.057 * sign * near, -.119 * near, .064 * near - .051 * press});
        p.head = p.head + V3{sign * (panda() ? .113 : -.089) * press, -.153 * press,
                             .052 * near - .11 * press + .071 * reach};
        p.face = p.face + V3{9 * press - 14 * reach, -sign * (panda() ? 21 : 9) * press,
                             sign * (12 * reach - 8 * press)};
        p.gaze = p.gaze + V3{.6 * sign * reach, .447 * near, .81 * reach};
        p.squeeze += .051 * press;
        closeEyes(p, hold(t, .241, .366, .513, .712));
        const V3 nearCheek{(panda() ? .661 : .239) * sign, panda() ? -.993 : -1.203, 1.158};
        const V3 away{(panda() ? .734 : .776) * sign, -.989, 1.249};
        paw(hand, u, forest::mix(nearCheek, away, send),
            {48 - 122 * send, -21 * sign, sign * (22 * send - 18)}, .116);
        p.ears[hand].x -= 19 * press;
        p.ears[1 - hand].y -= 11 * sign * reach;
        brush(.23 + .44 * reach, -.61 * sign * press);
    }

    void display() {
        const double turn = hold(t, .087, .329, .64, .879);
        const double angle = (panda() ? 56 : 39) * sign;
        const double find = arc(t, .019, .116, .28);
        const double a = arc(t, .237, .381, .499), b = arc(t, .433, .563, .701);
        const double up = hold(t, .173, .315, .62, .786);
        const double spring = arc(t, .642, .785, .926);
        const double side = sign * (a - b);
        p.turn.z += angle * turn;
        p.shiftHip({-.061 * side, -.042 * up, -.065 * up});
        p.shiftChest({.046 * side, .044 * up, .088 * up - .046 * find});
        p.head = p.head + V3{.079 * side, -.074 * find, .136 * up + .061 * b - .088 * spring};
        p.face = p.face +
                 V3{(panda() ? -13 : -6) * up, -13 * side, -sign * (panda() ? 18 : 32) * up + 11 * side};
        p.gaze = p.gaze + V3{.73 * side, .76 * b, .86 * turn};
        p.jaw += (panda() ? .44 : .29) * (a + .8 * b);
        p.ears[hand].x += (panda() ? 8 : 17) * a - 13 * b;
        p.ears[1 - hand].z -= sign * (16 * b + 13 * spring);
        closeEyes(p, .96 * arc(t, .638, .714, .796));
        place(angle, turn);
        brush((panda() ? .966 : .41) * up + .084 * a, .92 * sign * (b - a));
    }
    void perform(int kind) {
        attend();
        switch (kind) {
        case SCFlourishPeek:
            reveal();
            break;
        case SCFlourishHook:
            handSign(true);
            break;
        case SCFlourishWave:
            handSign(false);
            break;
        case SCFlourishHop:
            bound();
            break;
        case SCFlourishSnuggle:
            curl();
            break;
        case SCFlourishPlay:
            search();
            break;
        case SCFlourishSneeze:
            sneeze();
            break;
        case SCFlourishCatch:
            catchLight();
            break;
        case SCFlourishKiss:
            kiss();
            break;
        case SCFlourishShow:
            display();
            break;
        }
        if (grove::active(m)) {
            const double a=arc(t,.043,.224,.439), b=arc(t,.387,.661,.94);
            const auto k=grove::style(m.species);
            const double sway=sign*(a-b);
            p.face.z+=(4.+k.ear)*sway;
            p.head.x+=k.sway*sway;
            p.ears[hand].y+=k.ear*1.34*b;
            p.ears[1-hand].z-=k.ear*1.58*a;
            if (m.species==SCSpeciesBear) p.bodyTwist+=9.7*sway;
            if (m.species==SCSpeciesGuineaPig && kind==SCFlourishHop)
                p.face.x-=7.1*arc(t,.3,.45,.691);
            if (m.species==SCSpeciesSkunk || m.species==SCSpeciesSquirrel) {
                const auto roll=matrix(turnBy(0.,7.*sway,-11.*sway));
                for(auto &point:p.tail) point=roll*point;
            }
            if (m.species==SCSpeciesWolf) p.gaze.x+=.21*sway;
        }
        if (river::active(m)) {
            const bool otter = m.species == SCSpeciesOtter;
            const double arcLeft = arc(t,.131,.321,.546);
            const double arcRight = arc(t,.444,.632,.853);
            const double lead = sign*(arcLeft-arcRight);
            const double both = arcLeft+arcRight;
            // Keep the contact windows, with a low paddle roll for otters
            // and a gathering spine and nose-first follow for ferrets.
            p.bodyTwist += (otter ? 6.5 : -4.)*lead;
            p.back.z += (otter ? -.019 : .061)*both;
            p.head.x += (otter ? .033 : .048)*lead;
            p.face.y += (otter ? 6. : -7.)*lead;
            p.ears[hand].x += (otter ? -9. : 12.)*arcLeft;
            p.ears[1-hand].z += (otter ? 11. : -14.)*sign*arcRight;
            if (kind == SCFlourishHop) {
                // Bank around the support pads. Ground coordinates must
                // stay invariant even when the head swings across them.
                p.shiftChest({(otter ? .015 : .042)*lead,0,0});
                p.haunchTwist += (otter ? -5. : 8.)*lead;
            }
        }
        finish();
    }
};

} // namespace wild_greeting

// True when this species owns the whole greeting. Leave costume acts,
// sprint finishes and the original cat and dog reactions to their callers.
inline bool wildGreeting(Pose &p, const SCModel &m, int kind, double t, double side) {
    if ((!forest::active(m) && !river::active(m) && !grove::active(m) && m.species != SCSpeciesFox && m.species != SCSpeciesRabbit) ||
        !(t > 0 && t < 1) || !std::isfinite(side) ||
        !((kind >= SCFlourishPeek && kind <= SCFlourishPlay) ||
          (kind >= SCFlourishSneeze && kind <= SCFlourishShow)))
        return false;
    const double aim = std::clamp(side, -1., 1.);
    wild_greeting::Greeting a{p, m,   m.species == SCSpeciesFox, aim < 0 ? 1 : 0,
                              t, aim, aim < 0 ? -1. : 1.,        wild_detail::hold(t, 0, .184, .818, 1)};
    if (forest::active(m) || river::active(m) || grove::active(m)) {
        wild_greeting::Woodland{a}.perform(kind);
        return true;
    }
    a.attend();
    switch (kind) {
    case SCFlourishPeek:
        a.peek();
        break;
    case SCFlourishHook:
        a.hook();
        break;
    case SCFlourishWave:
        a.wave();
        break;
    case SCFlourishHop:
        a.jump();
        break;
    case SCFlourishSnuggle:
        a.nestle();
        break;
    case SCFlourishPlay:
        a.dig();
        break;
    case SCFlourishSneeze:
        a.sneeze();
        break;
    case SCFlourishCatch:
        a.catchLight();
        break;
    case SCFlourishKiss:
        a.kiss();
        break;
    case SCFlourishShow:
        a.show();
        break;
    }
    a.finish();
    return true;
}
} // namespace shadow
