#pragma once
// Short, interruptible reactions layered on a standing performance. The clock
// belongs to the caller. Keep the chosen side for the duration of a reach.
#include "MemeActs.hpp"
#include "WildGreetings.hpp"

namespace shadow {
inline double flourishSeconds(int kind) {
    constexpr double times[] = {0, 1.62, 1.42, 1.68, 1.12, 2.08, 1.80};
    switch (kind) {
    case SCFlourishSneeze: return 1.86;
    case SCFlourishCatch: return 2.12;
    case SCFlourishKiss: return 2.04;
    case SCFlourishShow: return 2.32;
    default: return kind > SCFlourishNone && kind <= SCFlourishPlay ? times[kind] : memeSeconds(kind);
    }
}

inline bool fitsSpecies(const SCModel *model, int kind) {
    return !memeSeconds(kind) || (model && int(model->species) == memeSpecies(kind));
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

inline double flight(double t) {
    return arc(t, .304, .407, .521);
}
inline double placing(double t, bool leading) {
    return leading ? beat(t, .061, .198, .762, .896) : beat(t, .212, .349, .61, .746);
}
inline double pickup(double progress) {
    return progress * (1 - progress) * 4;
}

// The pad is free from the first frame of the lift to its last contact.
// Use the same curves for the mask and the pose, even when scrubbed.
inline double lift(int kind, double t, bool leading) {
    switch (kind) {
    case SCFlourishHook: return leading ? beat(t, .104, .359, .713, .927) : 0;
    case SCFlourishWave: return leading ? beat(t, .123, .371, .711, .907) : 0;
    case SCFlourishHop: return arc(t, .193, .335, .502) + arc(t, .571, .666, .782);
    case SCFlourishPlay: return leading ? arc(t, .357, .482, .582) : arc(t, .584, .658, .739);
    case SCFlourishSneeze: return leading ? beat(t, .535, .636, .757, .928) : 0;
    case SCFlourishCatch: return leading ? beat(t, .197, .363, .764, .908) : beat(t, .239, .392, .748, .873);
    case SCFlourishKiss: return leading ? beat(t, .163, .344, .737, .904) : 0;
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

    // A small false start, a bigger breath, then the nose pulls the
    // chest down. The ear tips take longer to stop than the muzzle.
    void sneeze() {
        const double tickle = arc(t, .02, .128, .218);
        const double breath = beat(t, .16, .344, .372, .461);
        const double snap = arc(t, .379, .454, .551);
        const double again = m.dog ? arc(t, .487, .591, .681) : 0;
        const double second = m.dog ? arc(t, .613, .675, .772) : 0;
        const double catchUp = arc(t, .45, .566, .699) + .57 * arc(t, .682, .809, .942);
        const double rattle = tickle + .71 * again;
        const double drop = snap + .76 * second;
        const double out = beat(t, .395, .428, .472, .534) + .74 * second;
        p.shiftHip({-.04 * sign * rattle, -.046 * breath + .067 * drop, -.108 * drop});
        p.shiftChest({.052 * sign * rattle, .086 * breath - .117 * drop, .075 * breath - .228 * drop});
        p.head = p.head + V3{sign * (.111 * rattle - .124 * snap + .107 * second),
                             .182 * breath + .111 * rattle - .192 * drop,
                             .127 * rattle + .177 * breath - .389 * drop + .068 * catchUp};
        p.face = p.face + V3{-15 * rattle - 24 * breath + 32 * drop - 6 * catchUp,
                             sign * (12 * tickle - 8 * breath + 11 * second), sign * (13 * tickle - 8 * drop)};
        p.back.z += .081 * drop;
        p.bodyTwist += sign * (5 * breath - 8 * drop);
        p.squeeze += .084 * drop - .044 * breath;
        p.gaze.y += .92 * (tickle + breath);
        p.jaw = std::max(p.jaw, std::max(.51 * breath + .16 * rattle, .93 * out));
        blink(std::max({.68 * tickle, beat(t, .285, .399, .489, .57),
                        m.dog ? beat(t, .597, .665, .714, .787) : 0.}));
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double when = t - (i == hand ? 0 : .021);
            const double lag = arc(when, .414, .498, .613) + (m.dog ? .76 * arc(when, .649, .72, .826) : 0);
            p.ears[i] = p.ears[i] + V3{(m.dog ? 38. : 23.) * (lag - .72 * drop) - 12 * breath,
                                       s * (21 * drop + 15 * lag - 11 * catchUp), s * (19 * lag - 14 * tickle)};
        }
        const double u = lift(SCFlourishSneeze, t, true);
        auto &arm = p.legs[hand];
        if (m.dog) {
            // A second, smaller sneeze catches the puppy mid-step.
            const double hop = arc(t, .539, .633, .737) + .52 * arc(t, .737, .806, .9);
            p.head.x += .068 * sign * hop;
            wrist(arm, arm.paw + V3{sign * .166, -.229, .27} * hop, {-19 * hop, 0, 8 * sign}, u);
        } else {
            // Catch the nose with the back of a mitten, rub across,
            // flick it away and check it with one eye.
            const double wipe = detail::eased(.618, .782, t);
            const double after = arc(t, .72, .822, .936);
            p.shiftChest(V3{-.083 * sign, -.099, -.062} * u);
            p.head = p.head + V3{-.086 * sign * wipe, -.078, -.114} * u;
            p.face.y += sign * (15 * u - 26 * after);
            p.blink[hand] = std::max(p.blink[hand], .94 * u * (1 - wipe));
            const V3 tip{sign * (.152 + .416 * wipe), -1.223 + .106 * wipe, 1.076 - .303 * wipe};
            const V3 arcOut{sign * .127, -.075, .025};
            wrist(arm, blend(arm.paw, tip, u) + arcOut * std::sin(.5 * cycle * u), {-56, 3, -16 * sign}, u);
        }
        tail(15 * sign * (breath - drop), 14 * catchUp, 3.1);
    }

    void catchFly() {
        // The eyes find the fly before the head. Both pets compress
        // before leaving the ground, but they catch it differently.
        const double track = arc(t, 0, .119, .217) - .68 * arc(t, .11, .23, .328);
        const double load = arc(t, .146, .248, .342);
        const double jump = flight(t);
        const double impact = arc(t, .462, .571, .67);
        const double escape = arc(t, .656, .767, .933);
        const double here = beat(t, .198, .362, .711, .923);
        const double high = arc(t, .194, .366, .51);
        const double grab = arc(t, .33, .437, .555);
        p.gaze = p.gaze + V3{sign * (.96 * track - .9 * escape), .92 * high + .76 * escape, .77 * weight};
        p.offset.z += (m.dog ? .208 : .157) * jump;
        p.shiftHip({-.062 * sign * track, .076 * load, -.17 * load - .128 * impact});
        p.shiftChest({.077 * sign * track, .041 * load, -.208 * load - .175 * impact});
        p.head = p.head + V3{sign * (.192 * track - .149 * escape), -.047 * track,
                             -.271 * load - .223 * impact};
        p.face = p.face + V3{8 * load - 13 * high + 11 * impact, sign * (10 * track - 14 * escape),
                              sign * (22 * track - 21 * escape)};
        p.squeeze += .056 * impact - .029 * high;
        if (m.dog) {
            const double snap = arc(t, .388, .445, .54);
            const double chew = arc(t, .566, .649, .746);
            p.shiftChest({0, -.112 * here, .092 * high});
            p.head = p.head + V3{sign * .08 * snap, -.231 * grab, .17 * high - .048 * snap + .118 * chew};
            p.face.x += -14 * high + 18 * snap - 13 * chew;
            p.jaw = std::max({p.jaw, .96 * beat(t, .246, .354, .395, .453), .44 * chew});
            blink(std::max(.93 * snap, .68 * chew));
        } else {
            const double inspect = beat(t, .451, .557, .655, .758);
            // Gather the thighs under the chest and lean over the
            // cupped paws. The fly escapes just as an eye opens.
            const double sit = beat(t, .413, .549, .747, .871);
            p.shiftHip({0, -.067 * here, -.105 * here - .101 * sit});
            p.shiftChest({0, .185 * here + .17 * sit, .131 * here + .087 * sit});
            p.head = p.head + V3{sign * .077 * inspect, .221 * here + .182 * sit,
                                 .142 * here + .055 * sit + .057 * escape};
            p.face.x += 11 * inspect - 8 * escape;
            p.face.y += 11 * sign * inspect;
            p.ears[hand].z += 16 * sign * inspect;
            p.jaw += .33 * escape;
            blink(arc(t, .375, .435, .523));
            p.blink[1 - hand] = std::max(p.blink[1 - hand], beat(t, .399, .467, .553, .641));
        }
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const bool lead = i == hand;
            // A pup needs its front feet back on the ground to brake.
            // The cat keeps its mittens closed over the fly for longer.
            const double land = m.dog ? 1 - detail::eased(.422, lead ? .53 : .569, t) : 1.;
            const double u = lift(SCFlourishCatch, t, lead) * land;
            const double lag = arc(t - (lead ? 0 : .027), .33, .461, .54);
            p.ears[i] = p.ears[i] + V3{17 * lag - 15 * jump, s * (12 * load - 19 * lag), s * 17 * escape};
            p.shiftPaw(i + 2, V3{.091 * s, .066, .147} * jump);
            p.legs[i + 2].toe.x += 21 * jump;
            auto &arm = p.legs[i];
            V3 tip, toe;
            if (m.dog) {
                const double pedal = lead ? high : lag;
                tip = arm.root + V3{.163 * s, -.202 - .22 * pedal, -.461 + .178 * pedal};
                toe = {-37 + 22 * pedal, 8 * s, 17 * s};
            } else {
                const double meet = beat(t, .302, .442, .661, .768);
                const double apart = arc(t, .655, .761, .875);
                tip = p.chest + V3{s * (.616 - .373 * meet + .122 * apart), -.585 - .163 * meet,
                                   .125 * high - .113 * meet + .084 * apart};
                toe = {-74 + 29 * meet, s * (21 + 16 * meet), -7 * s * meet + 11 * s * apart};
            }
            wrist(arm, blend(arm.paw, tip, u), toe, u);
        }
        p.tailRoot.z -= .067 * jump;
        tail(-18 * sign * track, (m.dog ? 24 : 12) * here, m.dog ? 4.2 : 2);
    }

    void kiss() {
        const double u = lift(SCFlourishKiss, t, true);
        const double dip = arc(t, .059, .204, .379);
        const double first = arc(t, .287, .474, .589);
        const double second = arc(t, .541, .704, .861);
        const double relax = arc(t, .676, .824, 1);
        const double close = beat(t, .176, .331, .701, .922);
        auto &arm = p.legs[hand];
        p.shiftHip({-.054 * sign * u, -.057 * u, -.086 * dip});
        p.gaze.x += side * .75 * (dip - relax);
        if (m.dog) {
            // Little wet-nose stamps. The second one comes from the
            // other cheek. The far foot carries the weight throughout.
            const double near = first + .86 * second;
            const double tip = sign * (first - second);
            p.shiftChest({-.136 * sign * u, -.201 * near, -.103 * dip - .056 * near});
            p.head = p.head + V3{.174 * tip - .099 * sign * u, -.358 * near, -.147 * dip - .054 * near};
            p.face = p.face + V3{-9 * near + 7 * relax, 17 * tip, -11 * tip};
            p.jaw = std::max(p.jaw, .91 * first + .79 * second);
            p.squeeze += .038 * near;
            blink(std::max(first, second));
            const V3 point = arm.paw + V3{.119 * sign, -.174, .208} * u + V3{0, -.158, .146} * near;
            wrist(arm, point, {-33, 0, 11 * sign}, u);
        } else {
            // Touch the curled paw to the lips, tip the chin up and
            // roll the pad open along a rising diagonal.
            const double send = beat(t, .489, .677, .73, .877);
            const double liftChin = arc(t, .462, .617, .806);
            p.shiftChest({-.077 * sign * u, -.089 * u, -.058 * dip + .056 * liftChin});
            p.head = p.head + V3{sign * (.097 * first - .139 * send), -.126 * first, -.087 * dip + .156 * liftChin};
            p.face = p.face + V3{9 * first - 14 * liftChin, sign * (12 * first - 17 * send), 9 * side * send};
            p.jaw = std::max(p.jaw, .282 * liftChin);
            blink(beat(t, .202, .379, .59, .799));
            const V3 touch{.182 * sign, -1.242, 1.092};
            const V3 open{.74 * sign, -1.02, 1.189};
            const V3 point = blend(arm.paw, blend(touch, open, send), u);
            const V3 curl{.113 * sign, -.109, .053};
            wrist(arm, point + curl * std::sin(.5 * cycle * u), {-57 - 31 * send, 8 * sign, sign * (27 * send - 14)}, u);
        }
        p.ears[hand].x += 12 * first - 11 * relax;
        p.ears[1 - hand].y += sign * (9 * close - 15 * second);
        tail(-11 * sign * close, (m.dog ? 23 : 14) * close, m.dog ? 4.5 : 1.36);
    }

    // Let each hock follow the heading of its grounded pad. The
    // knee points forward, even when the other side steps past it.
    static void knee(Leg &leg, double s, double turn, double amount) {
        const V3 heel = leg.paw + matrix(turnBy(0, 0, turn)) * V3{.014 * s, .105, .17};
        const V3 line = heel - leg.root;
        const double span = std::max(.01, length(line));
        const V3 along = line * (1 / span);
        const double slide = std::clamp(span - .746, 0., .101);
        const V3 pole{.285 * s, -.931, -.106};
        const V3 normal = pole - along * dot(along, pole);
        const double reach = .47 * (span - slide);
        const double bend = std::min(.281, std::sqrt(.009 + std::max(0., .368 * .368 - reach * reach)));
        const V3 joint = leg.root + along * (reach + slide) + normal * (bend / std::max(.01, length(normal)));
        leg.hock = blend(leg.hock, heel, amount);
        leg.root = leg.root + along * (amount * slide);
        leg.bend = blend(leg.bend, joint, amount);
    }

    // Two diagonal steps into the turn, then undo them in reverse.
    // Rotation of a supporting pad cancels the rotation of the body.
    void pivot(double degrees) {
        const double angle = degrees * beat(t, .087, .329, .64, .879);
        p.turn.z += angle;
        for (int i = 0; i < 4; ++i) {
            const bool front = i < 2;
            const bool leading = (i % 2 == hand) == front;
            const double progress = placing(t, leading);
            const double rise = pickup(progress);
            const double turn = degrees * progress - angle;
            auto &leg = p.legs[i];
            const double s = i % 2 == 0 ? 1 : -1;
            if (turn != 0 || rise != 0) {
                const V3 flat = matrix(turnBy(0, 0, turn)) * leg.paw;
                p.shiftPaw(i, flat - leg.paw + V3{.061 * s, 0, front ? .206 : .168} * rise);
                leg.toe = leg.toe + V3{(front ? -21 : 19) * rise, 0, turn};
            }
            if (!front)
                knee(leg, s, turn, beat(t, .012, .116, .851, .969));
        }
    }

    void bristle(double amount) {
        V3 from{}, point{};
        for (int i = 0; i < tailJoints; ++i) {
            const double u = (i + 1.) / tailJoints;
            const V3 original = p.tail[i], segment = original - from;
            const double hook = detail::eased(.36, 1, u);
            const double twitch = std::sin(6.3 * cycle * t - 2.3 * u);
            const double pitch = .373 + 1.21 * detail::eased(0, .577, u) + 1.15 * hook;
            const V3 high{.073 * sign * twitch, std::cos(pitch), std::sin(pitch)};
            const V3 aim = blend(segment * (1 / std::max(.001, length(segment))), high, amount);
            point = point + aim * (length(segment) / std::max(.001, length(aim)));
            p.tail[i] = point;
            from = original;
        }
    }

    void show() {
        const double notice = arc(t, .023, .108, .209);
        const double turn = beat(t, .097, .318, .673, .922);
        const double hold = beat(t, .226, .391, .602, .785);
        const double exhale = arc(t, .591, .759, .898);
        const double glance = arc(t, .721, .865, .985);
        const double sway = arc(t, .075, .214, .34) - arc(t, .622, .752, .879);
        if (m.dog) {
            // Plant the seat, fill the chest and sing one long note
            // with a soft wavering end. Let the ears settle last.
            const double sing = beat(t, .286, .409, .626, .731);
            const double trill = std::sin(cycle * (6.23 * t - .347)) * sing;
            const double breath = arc(t, .152, .268, .401);
            p.shiftHip({-.041 * sign * sway, -.072 * turn, -.212 * turn});
            p.shiftChest({.047 * sign * sway, .139 * turn, .064 * hold - .083 * breath});
            p.head = p.head + V3{sign * (.102 * notice + .094 * glance), .137 * turn + .112 * hold,
                                 .184 * hold - .112 * breath + .023 * trill};
            p.face = p.face + V3{11 * breath - 46 * hold - 3 * trill + 7 * exhale,
                                  sign * (7 * turn - 18 * glance), sign * (12 * notice - 8 * sing)};
            p.jaw = std::max(p.jaw, .28 * breath + .802 * sing + .1 * trill + .181 * exhale);
            p.squeeze -= .034 * sing;
            blink(beat(t, .304, .421, .651, .802));
            p.gaze.y += .81 * turn;
            for (int i = 0; i < 2; ++i) {
                const double s = i == 0 ? 1 : -1;
                const double wave = std::sin(cycle * 6.23 * t - 1.99 - .31 * s) * sing;
                p.ears[i] = p.ears[i] + V3{17 * sing + 6 * wave, s * (-17 * sing + 12 * wave), 15 * glance};
            }
            tail(11 * sign * hold, 19 * turn, 2.76);
            pivot(14 * sign);
        } else {
            // A sound behind him! Turn broadside, crest the spine
            // above the shoulders, check behind, try to look casual.
            const double spring = arc(t, .209, .318, .443);
            const double tremble = std::sin(cycle * 7.45 * t) * hold;
            const double check = arc(t, .399, .528, .701);
            p.shiftHip({.042 * sign * sway, -.117 * hold, .101 * hold + .027 * spring});
            p.shiftChest({-.039 * sign * sway, .122 * hold, .044 * hold - .087 * notice});
            p.head = p.head + V3{-.143 * sign * check, -.082 * spring,
                                  -.139 * notice - .162 * hold + .016 * tremble - .072 * exhale};
            p.face = p.face + V3{7 * hold - 13 * check, sign * (11 * spring - 12 * glance),
                                  sign * (16 * notice - 27 * hold - 16 * check)};
            p.back.z += .362 * hold + .056 * spring;
            p.bodyTwist += 7 * sign * sway;
            p.gaze = p.gaze + V3{sign * (notice - check), .45 * hold, 1.1 * hold};
            p.jaw += .384 * spring;
            blink(.97 * arc(t, .626, .711, .777));
            for (int i = 0; i < 2; ++i) {
                const double s = i == 0 ? 1 : -1;
                p.ears[i] = p.ears[i] + V3{-21 * hold + 14 * spring, 32 * s * hold + 4 * tremble,
                                             sign * (17 * check - 11 * glance)};
            }
            p.tailRoot.z -= .103 * hold;
            bristle(beat(t, .182, .354, .593, .822));
            pivot(63 * sign);
        }
    }
};
} // namespace flourish_detail

inline unsigned flourishLifted(int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1))
        return 0;
    if (memeSeconds(kind))
        return memeLifted(kind, phase, side);
    const unsigned leading = side < 0 ? 2u : 1u;
    if (kind == SCFlourishShow) {
        const bool first = flourish_detail::pickup(flourish_detail::placing(phase, true)) > 0;
        const bool last = flourish_detail::pickup(flourish_detail::placing(phase, false)) > 0;
        const unsigned diagonal = leading | ((3u ^ leading) << 2);
        return first ? diagonal : last ? (15u ^ diagonal) : 0u;
    }
    if (kind == SCFlourishCatch && flourish_detail::flight(phase) > 0)
        return 15u;
    if (kind == SCFlourishHop)
        return flourish_detail::lift(kind, phase, true) > 0 ? 15u : 0u;
    return (flourish_detail::lift(kind, phase, true) > 0 ? leading : 0u) |
           (flourish_detail::lift(kind, phase, false) > 0 ? (3u ^ leading) : 0u);
}

inline void flourish(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !flourishSeconds(kind))
        return;
    const double aim = std::isfinite(side) ? std::clamp(side, -1., 1.) : 0.;
    if (memeSeconds(kind)) {
        memeAct(p, m, kind, phase, aim);
        return;
    }
    if (wildGreeting(p, m, kind, phase, aim))
        return;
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
    case SCFlourishSneeze: act.sneeze(); break;
    case SCFlourishCatch: act.catchFly(); break;
    case SCFlourishKiss: act.kiss(); break;
    case SCFlourishShow: act.show(); break;
    }
    for (int i = 0; i < 2; ++i)
        flourish_detail::elbow(p.legs[i], i == 0 ? 1. : -1., act.weight);
}
} // namespace shadow
