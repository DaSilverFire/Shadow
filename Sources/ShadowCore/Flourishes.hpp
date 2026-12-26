#pragma once
// Short, interruptible reactions layered on a standing performance. The clock
// belongs to the caller. Keep the chosen side for the duration of a reach.
#include "Model.hpp"

namespace shadow {
inline double flourishSeconds(int kind) {
    constexpr double times[] = {0, 1.62, 1.42, 1.68, 1.12, 2.08, 1.80};
    return kind > SCFlourishNone && kind <= SCFlourishPlay ? times[kind] : 0.;
}

namespace flourish_detail {
constexpr double cycle = 6.283185307179586;
inline double beat(double t, double a, double b, double c, double d) {
    return detail::eased(a, b, t) * (1 - detail::eased(c, d, t));
}
inline double arc(double t, double a, double b, double c) {
    return beat(t, a, b, b, c);
}
inline V3 blend(V3 a, V3 b, double u) {
    return a + (b - a) * u;
}

// The pad is free from the first frame of the lift to its last contact.
// Use the same curves for the mask and the pose, even when scrubbed.
inline double lift(int kind, double t, bool leading) {
    switch (kind) {
    case SCFlourishHook: return leading ? beat(t, .104, .359, .713, .927) : 0;
    case SCFlourishWave: return leading ? beat(t, .123, .371, .711, .907) : 0;
    case SCFlourishHop: return arc(t, .193, .335, .502) + arc(t, .571, .666, .782);
    case SCFlourishPlay: return leading ? arc(t, .357, .482, .582) : arc(t, .584, .658, .739);
    default: return 0;
    }
}

// Two-bone reach, with a little travel of the shoulder blade. The pole
// stays behind the pad, even when the paw turns to show its underside.
inline void elbow(Leg &arm, double sign, double u) {
    if (u <= 0)
        return;
    const V3 delta = arm.paw - arm.root;
    const double reach = std::max(1e-6, length(delta));
    const V3 along = delta * (1 / reach);
    const double slide = u * std::clamp(reach - .759, 0., .137);
    const double span = reach - slide;
    const V3 pole{.34 * sign, .84, -.62};
    const V3 outside = pole - along * dot(along, pole);
    // The upper and lower forelimbs measure .379 and .417 in rest space.
    // Allow a small bend even at full extension.
    const double half = std::clamp(.5 * span - .015 / span, .35 * span, .485 * span);
    const double curve = std::min(.288, std::sqrt(std::max(0., .379 * .379 - half * half) + .005));
    const V3 bend = arm.root + along * (slide + half) + outside * (curve / std::max(1e-6, length(outside)));
    arm.root = arm.root + along * slide;
    arm.bend = blend(arm.bend, bend, u);
}

inline void wrist(Leg &arm, V3 point, V3 toe, double u) {
    arm.paw = point;
    arm.toe = blend(arm.toe, toe, u);
}

struct Beat {
    Pose &p;
    const SCModel &m;
    double t, side, sign, weight;
    int hand;

    // Yield part of the idle glance to the new target, leaving a little
    // of the individual actor's breath, ears and head carriage underneath.
    void focus() {
        const auto &rest = m.standing;
        p.shiftChest((rest.chest - p.chest) * (.71 * weight));
        p.shiftHip((rest.hip - p.hip) * (.68 * weight));
        p.head = blend(p.head, rest.head, .78 * weight);
        p.face = p.face * (1 - .87 * weight);
        p.gaze = p.gaze * (1 - .9 * weight);
        p.jaw *= 1 - .91 * weight;
        for (int i = 0; i < 2; ++i) {
            p.ears[i] = blend(p.ears[i], rest.ears[i], .6 * weight);
            p.blink[i] *= 1 - weight;
        }
    }
    void blink(double close) {
        for (auto &b : p.blink)
            b += (1 - b) * close;
    }
    // Rotate successive tangents, not the tip position. This preserves
    // length, including through the hook of a curled tail. A bobtail
    // starts its wag close to the pelvis, a cat answers with the tip.
    void tail(double sweep, double wag, double turns) {
        const bool shortTail = m.tailLength <= 5;
        V3 from{}, rest{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + 1.) / std::max(1, m.tailLength));
            const double ripple = std::sin(cycle * turns * t - (m.dog ? 1.29 : 2.18) * u);
            const double start = m.dog ? (shortTail ? 1.1 : .69 + .31 * u) : .22 + .78 * u * u;
            const double a = start * (sweep + wag * ripple);
            const V3 original = p.tail[j];
            const V3 neutral = m.standing.tail[j];
            const V3 live = original - from;
            const V3 segment = blend(live, neutral - rest, weight * (m.dog ? .52 : .14));
            const double span = std::max(1e-6, length(segment));
            to = to + matrix(turnBy(0, .73 * a, -.79 * a)) * segment * (length(live) / span);
            rest = neutral;
            from = original;
            p.tail[j] = to;
        }
    }

    void peek() {
        const double shy = arc(t, 0, .109, .246);
        const double look = beat(t, .108, .347, .685, .932);
        const double sniff = arc(t, .339, .487, .601);
        const double curious = arc(t, .511, .687, .856);
        const double back = arc(t, .733, .878, 1);
        const double lean = side * (look - .29 * shy);
        p.shiftHip({-.062 * lean, .042 * shy, -.059 * look});
        p.shiftChest({.189 * lean, -.052 * look, -.114 * shy - .066 * look + .045 * curious});
        p.head = p.head + V3{.449 * lean, -.109 * look, -.193 * shy - .081 * look - .087 * sniff + .109 * curious};
        p.face = p.face + V3{10 * shy + 11 * sniff - 9 * curious, side * (21 * look - 10 * curious),
                              side * (24 * look - 13 * curious - 7 * back)};
        p.gaze = p.gaze + V3{side * beat(t, .027, .162, .58, .843), .8 * curious - .6 * sniff, .74 * look};
        p.bodyTwist += 9 * lean;
        p.ears[hand].z += 19 * sign * (shy - sniff);
        p.ears[1 - hand].y -= 15 * sign * (curious - back);
        blink(.93 * arc(t, .734, .785, .85));
        if (m.dog) {
            const double nose = sniff - .6 * arc(t, .483, .573, .656);
            p.face.y -= 15 * side * nose;
            p.head.y -= .061 * nose;
            p.jaw += .56 * curious;
        }
        tail(-21 * lean, (m.dog ? 21 : 11) * look, m.dog ? 3.4 : 1.7);
    }

    void offer(bool hook) {
        const double u = lift(hook ? SCFlourishHook : SCFlourishWave, t, true);
        const double prep = arc(t, 0, .118, .296);
        const double down = arc(t, .81, .912, 1);
        const double first = arc(t, .273, .394, .528);
        const double next = arc(t, .451, .624, .784);
        const double loading = beat(t, .043, .241, .781, .973);
        const double lean = hook ? .106 : -.127;
        const double greet = m.dog ? .145 : .089;
        p.shiftChest({sign * lean * loading, -.111 * u, -.119 * prep + .061 * u - .078 * down});
        p.shiftHip({-.067 * sign * loading, .037 * prep, -.086 * loading});
        p.head = p.head + V3{sign * (hook ? -.028 : -.207) * loading,
                              (hook ? -.057 : -.109) * u, -.151 * prep + greet * u - .09 * down};
        p.face = p.face + V3{8 * prep + (hook ? 9 : -8) * u - 6 * first,
                              sign * (hook ? 13 : -13) * u, side * (hook ? 21 : 9) * u};
        p.bodyTwist -= sign * 8 * u;
        p.gaze = p.gaze + V3{side * loading, (hook ? -.76 : .79) * u, .64 * u};
        p.ears[hand].x += 13 * prep - 11 * next;
        p.ears[1 - hand].z += sign * (17 * first - 13 * down);
        p.jaw += (m.dog ? .72 : .22) * beat(t, .21, .37, .609, .828);
        blink(.94 * arc(t, .842, .897, .956));
        auto &arm = p.legs[hand];
        V3 goal, toe;
        if (hook) {
            // Lift clear, fold the wrist over the lip, then bat past it.
            const double over = arc(t, .134, .281, .409);
            const double bat = next * (m.dog ? .62 : 1.);
            goal = {sign * (.867 + .177 * bat - .048 * over),
                    -.868 - .149 * bat, .934 + .199 * over - .107 * first + .084 * bat};
            toe = {26 + 21 * first - 56 * over - 45 * bat, sign * 8 * next, sign * 31};
            p.head.z -= .094 * first;
            p.face.y += sign * 9 * next;
        } else {
            // A cat curves the pad in a little wave. A dog offers it
            // straight out and gives a second, smaller high five.
            const double wave = first - 1.16 * arc(t, .374, .506, .63) + .88 * next;
            const double swing = m.dog ? .036 * wave : .122 * wave;
            goal = {sign * (.715 + swing), m.dog ? -.932 - .176 * first - .115 * next : -.928,
                    (m.dog ? 1.206 : 1.31) + .116 * first + .071 * next};
            toe = {(m.dog ? -84 : -96) + 9 * wave, sign * 24 * wave, sign * (15 + 11 * wave)};
            p.head.x -= sign * .054 * wave;
        }
        V3 point = blend(arm.paw, goal, u);
        point.x += .159 * sign * std::sin(3.141592653589793 * u);
        wrist(arm, point, toe, u);
        tail(-15 * sign * loading, (m.dog ? 24 : 15) * loading, m.dog ? 4 : 1.75);
    }

    void spring() {
        const double crouch = arc(t, 0, .135, .241);
        const double first = arc(t, .193, .335, .502);
        const double next = arc(t, .571, .666, .782);
        const double air = first + next;
        const double launch = first + (m.dog ? .97 : .44) * next;
        const double land = arc(t, .418, .523, .64) + .72 * arc(t, .708, .805, .963);
        const double tilt = sign * (first - next);
        p.offset.z += (m.dog ? .177 : .222) * launch;
        // The tail trails the rising hips. A long plume needs this
        // extra room near the top of the desktop tile.
        p.tailRoot.z -= (m.dog ? .046 : .094) * launch;
        p.shiftHip({.032 * tilt, .061 * crouch, -.15 * crouch - .117 * land});
        p.shiftChest({-.042 * tilt, -.065 * launch, -.224 * crouch - .18 * land + .056 * launch});
        p.head = p.head + V3{-.083 * tilt, -.093 * launch, -.292 * crouch - .232 * land + .045 * launch};
        p.face = p.face + V3{9 * crouch - 8 * launch + 8 * land, -11 * tilt, 6 * tilt};
        p.back.z += .064 * crouch;
        p.squeeze += .054 * land - .023 * air + .029 * crouch;
        p.gaze.y += .88 * launch;
        p.jaw += (m.dog ? .83 : .34) * launch;
        blink(.79 * arc(t, .444, .517, .596));
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double favor = i == hand ? first : next;
            auto &arm = p.legs[i];
            const V3 point = arm.paw + V3{.124 * s * launch, -.121 * launch - .068 * favor,
                                        (m.dog ? .166 : .256) * launch + .08 * favor};
            wrist(arm, point, {-34 * launch, 0, 9 * s}, air);
            p.shiftPaw(i + 2, {.066 * s * launch, .09 * launch, .129 * launch});
            p.legs[i + 2].toe.x += 17 * launch;
            const double flap = arc(t, .232, .446, .564) + .8 * arc(t, .605, .731, .893);
            p.ears[i] = p.ears[i] + V3{13 * land - 17 * flap, s * (19 * flap - 11 * crouch), -8 * tilt};
        }
        tail(-18 * tilt, (m.dog ? 18 : 10) * weight, m.dog ? 3 : 1.47);
    }

    void affection() {
        const double first = beat(t, .073, .265, .347, .548);
        const double answer = beat(t, .407, .584, .692, .913);
        if (m.dog) {
            const double tilt = sign * (first - .91 * answer);
            const double up = arc(t, .292, .464, .635);
            p.shiftChest({.084 * tilt, -.071 * weight, -.093 * first + .042 * answer});
            p.head = p.head + V3{.227 * tilt, -.111 * weight, -.123 * first + .092 * up};
            p.face = p.face + V3{6 * first - 8 * answer, 29 * tilt, side * 9 * weight};
            p.gaze = p.gaze + V3{.68 * side * weight, .66 * up, .74 * weight};
            p.jaw += .61 * answer;
            blink(.98 * arc(t, .381, .439, .512));
            for (int i = 0; i < 2; ++i) {
                const double delay = i == hand ? 0 : .047;
                const double flick = arc(t - delay, .319, .447, .56) - .61 * arc(t - delay, .479, .594, .726);
                p.ears[i] = p.ears[i] + V3{26 * flick, -22 * sign * flick, 21 * tilt};
            }
            tail(0, 22 * weight, 3.25);
        } else {
            // The eyes soften before the cheek presses in. Lift the
            // chin through the stroke, release, then open slowly.
            const double press = beat(t, .184, .413, .497, .788);
            const double chin = arc(t, .366, .59, .817);
            const double reply = arc(t, .669, .805, .912);
            const double close = beat(t, .112, .298, .597, .885);
            p.shiftChest({sign * .117 * press, -.105 * press, -.115 * first + .074 * chin});
            p.shiftHip({-.071 * sign * press, 0, -.065 * press});
            p.head = p.head + V3{sign * (.372 * press - .061 * reply), -.179 * press, -.177 * first + .155 * chin};
            p.face = p.face + V3{9 * first - 21 * chin, sign * (23 * press - 9 * reply), -sign * 16 * press};
            p.gaze.x += .74 * side * weight;
            p.squeeze += .039 * press - .017 * chin;
            blink(close);
            for (int i = 0; i < 2; ++i)
                p.ears[i].y += (i == 0 ? 13 : -13) * press;
            p.ears[hand].z += sign * 19 * reply;
            tail(-18 * sign * press, 14 * weight, 1.18);
        }
    }

    void play() {
        const double bow = beat(t, .073, .294, .687, .914);
        const double feint = arc(t, .406, .578, .731);
        const double follow = arc(t, .576, .714, .855);
        const double bob = feint - .72 * follow;
        const double wriggle = sign * std::sin(cycle * 2.48 * (t - .088)) * bow;
        const double drop = (m.dog ? .302 : .211) * bow;
        p.shiftHip({(m.dog ? .089 : .167) * wriggle, .046 * bow - .083 * feint, .041 * bow - .038 * follow});
        p.shiftChest({-.062 * sign * bob, -.128 * bow - .089 * feint, -drop + .071 * follow});
        p.head = p.head + V3{.15 * side * feint - .084 * sign * follow, -.177 * bow - .156 * feint,
                              (m.dog ? -.473 : -.354) * bow + .139 * follow};
        p.face = p.face + V3{(m.dog ? -7 : 8) * bow - 7 * feint, -9 * sign * bob, 11 * side * bow};
        p.haunchTwist += 11 * wriggle;
        p.bodyTwist -= 8 * sign * bob;
        p.back.z += (m.dog ? -.06 : .067) * bow;
        p.gaze = p.gaze + V3{.68 * side * bow, .684 * bow, .943 * bow};
        if (m.dog)
            p.jaw += .8 * bow;
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double liftBy = lift(SCFlourishPlay, t, i == hand);
            auto &arm = p.legs[i];
            const double step = i == hand ? 1. : (m.dog ? .93 : .42);
            const V3 point = arm.paw + V3{s * .147, m.dog ? -.353 : -.476, m.dog ? .237 : .172} * (step * liftBy);
            wrist(arm, point, {-21, 0, s * 13}, liftBy);
            p.ears[i] = p.ears[i] + V3{(m.dog ? 11 : -16) * bow, s * 12 * bow, -17 * s * bob};
        }
        tail(-14 * wriggle, (m.dog ? 29 : 17) * bow, m.dog ? 4.2 : 2.48);
    }
};
} // namespace flourish_detail

inline unsigned flourishLifted(int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1))
        return 0;
    const unsigned leading = side < 0 ? 2u : 1u;
    if (kind == SCFlourishHop)
        return flourish_detail::lift(kind, phase, true) > 0 ? 15u : 0u;
    return (flourish_detail::lift(kind, phase, true) > 0 ? leading : 0u) |
           (flourish_detail::lift(kind, phase, false) > 0 ? (3u ^ leading) : 0u);
}

inline void flourish(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !flourishSeconds(kind))
        return;
    const double aim = std::isfinite(side) ? std::clamp(side, -1., 1.) : 0.;
    flourish_detail::Beat act{p, m, phase, aim, aim < 0 ? -1. : 1.,
                              flourish_detail::beat(phase, 0, .206, .769, 1), aim < 0 ? 1 : 0};
    act.focus();
    switch (kind) {
    case SCFlourishPeek: act.peek(); break;
    case SCFlourishHook: act.offer(true); break;
    case SCFlourishWave: act.offer(false); break;
    case SCFlourishHop: act.spring(); break;
    case SCFlourishSnuggle: act.affection(); break;
    case SCFlourishPlay: act.play(); break;
    }
    for (int i = 0; i < 2; ++i)
        flourish_detail::elbow(p.legs[i], i == 0 ? 1. : -1., act.weight);
}
} // namespace shadow
