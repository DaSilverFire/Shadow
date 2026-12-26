#pragma once
// One-shot reactions for the wearable sets. Sample these on top of the
// standing idle. No timers, events or screen coordinates live in this layer.
#include "Model.hpp"

namespace shadow {
inline double memeSeconds(int kind) {
    switch (kind) {
    case SCFlourishGnarp: return 2.18;
    case SCFlourishKeys: return 2.28;
    case SCFlourishBanana: return 2.46;
    case SCFlourishToast: return 1.82;
    case SCFlourishGeeble: return 2.26;
    case SCFlourishWow: return 2.24;
    case SCFlourishFetch: return 2.34;
    case SCFlourishSnoop: return 2.42;
    default: return 0;
    }
}

namespace meme_detail {
constexpr double tau = 6.283185307179586;
inline double beat(double t, double a, double b, double c, double d) {
    return detail::eased(a, b, t) * (1 - detail::eased(c, d, t));
}
inline double arc(double t, double a, double b, double c) {
    return beat(t, a, b, b, c);
}
inline V3 betweenPoints(V3 a, V3 b, double u) {
    return a + (b - a) * u;
}

struct Note {
    double time;
    double x;
};
constexpr Note score[2][5] = {
    {{.188, .285}, {.352, .529}, {.516, .392}, {.680, .277}, {.846, .459}},
    {{.270, -.405}, {.434, -.279}, {.598, -.532}, {.762, -.391}, {.846, -.459}}
};
// Share the bottom of the keystroke between the skeleton and instrument.
// The short last pair in the right hand has a smaller rebound.
inline double key(int hand, double t) {
    double down = 0;
    for (const auto note : score[hand]) {
        const double u = t - note.time;
        down += beat(u, -.036, -.002, .006, .044);
    }
    return down;
}
// Gather the paws underneath the chest before the pop. The near
// and far paws pick up separately rather than sliding across the floor.
inline double tuck(double t, bool lead) {
    return beat(t - (lead ? 0 : .062), .032, .171, .33, .413);
}
inline double lift(int kind, double t, bool first) {
    switch (kind) {
    case SCFlourishGnarp: return beat(t, .252, .379, .654, .756);
    case SCFlourishKeys: return beat(t, .018, .136, .856, .989);
    case SCFlourishBanana: return first ? beat(t, .488, .644, .746, .91) : 0;
    case SCFlourishToast: return arc(t, .375, .504, .669) + .43 * arc(t, .729, .785, .858);
    case SCFlourishGeeble: return beat(t, .199, .351, .615, .724);
    case SCFlourishFetch:
        return first ? arc(t, .079, .16, .238) + arc(t, .516, .602, .744) : arc(t, .28, .375, .494);
    case SCFlourishSnoop: return first ? beat(t, .219, .412, .647, .814) : 0;
    default: return 0;
    }
}

// Two-bone reach with room to fold the elbow. A long stroke finishes
// by sliding the shoulder blade, leaving the pad exactly on its target.
inline void arm(Leg &leg, double sign, double amount) {
    const V3 ray = leg.paw - leg.root;
    const double span = std::max(.01, length(ray));
    const V3 along = ray * (1 / span);
    const double slide = amount * std::clamp(span - .751, 0., .123);
    leg.root = leg.root + along * slide;
    const double reach = span - slide;
    const double upper = std::clamp(.5 * reach - .015 / reach, .36 * reach, .485 * reach);
    const double curve = std::min(.281, std::sqrt(.006 + std::max(0., .379 * .379 - upper * upper)));
    const V3 pole{.32 * sign, .84, -.664};
    const V3 hinge = pole - along * dot(along, pole);
    const V3 bent = leg.root + along * upper + hinge * (curve / std::max(.01, length(hinge)));
    leg.bend = betweenPoints(leg.bend, bent, amount);
}

struct Act {
    Pose &p;
    const SCModel &m;
    int kind, lead;
    double t, sign, weight;

    void begin() {
        const auto &rest = m.standing;
        p.shiftHip((rest.hip - p.hip) * (.67 * weight));
        p.shiftChest((rest.chest - p.chest) * (.766 * weight));
        p.head = betweenPoints(p.head, rest.head, .811 * weight);
        p.face = p.face * (1 - .93 * weight);
        p.gaze = p.gaze * (1 - .965 * weight);
        p.jaw *= 1 - weight;
        for (int i = 0; i < 2; ++i) {
            p.blink[i] *= 1 - weight;
            p.ears[i] = betweenPoints(p.ears[i], rest.ears[i], .66 * weight);
        }
    }
    void close(double amount) {
        for (double &lid : p.blink)
            lid += (1 - lid) * std::clamp(amount, 0., 1.);
    }
    void mouth(double amount) {
        p.jaw = std::max(p.jaw, std::clamp(amount, 0., 1.));
    }
    // A wave travels out to the tip. Rotate successive tangents so a
    // plume can't stretch and a bobtail still moves from the base.
    void tail(double lean, double wag, double turns, double lower = 0) {
        const bool bob = m.tailLength < 6;
        V3 from{}, to{}, prior{};
        for (int i = 0; i < tailJoints; ++i) {
            const double u = std::min(1., (i + 1.) / std::max(1, m.tailLength));
            const V3 src = p.tail[i], base = m.standing.tail[i];
            const V3 live = src - from;
            const double phase = tau * turns * t - (m.dog ? 1.33 : 2.24) * u;
            const double swing = (lean + wag * std::sin(phase)) *
                                 (bob ? 1.08 : m.dog ? .71 + .29 * u : .21 + .79 * u * u);
            const V3 dir = betweenPoints(live, base - prior, (m.dog ? .53 : .21) * weight);
            const auto rotate = matrix(turnBy(-lower * (.45 + .55 * u), .73 * swing, -.78 * swing));
            to = to + rotate * dir * (length(live) / std::max(.001, length(dir)));
            p.tail[i] = to;
            prior = base;
            from = src;
        }
    }
    void finish() {
        // Keep a long sniff joined to the neck and shoulders. The heel
        // and wrist contacts are still fixed in their original space.
        const V3 neck = p.head - p.chest;
        const double reach = length(neck);
        if (reach > .697) {
            const double give = .054 * (1 - std::exp((.697 - reach) / .054));
            const V3 extra = neck * (weight * (reach - .697 - give) / reach);
            p.shiftChest(extra * .49);
            p.head = p.head - extra * .51;
        }
        for (int i = 0; i < 2; ++i)
            arm(p.legs[i], i == 0 ? 1 : -1, weight);
    }

    void gnarp() {
        // Catch a signal with each ear separately. The feet dangle
        // until both answers have gone out, then look for the floor.
        const double ping = arc(t, .014, .104, .198);
        const double echo = arc(t, .113, .191, .262);
        const double load = arc(t, .156, .246, .356);
        const double up = lift(kind, t, true);
        const double drift = std::sin(tau * (1.97 * t - .618)) * up;
        const double first = arc(t, .316, .39, .488);
        const double reply = arc(t, .505, .591, .68);
        const double look = sign * (ping - .77 * echo + first - reply);
        const double brace = arc(t, .625, .701, .782);
        const double land = arc(t, .698, .776, .876);
        const double pop = arc(t, .776, .856, .977);
        p.offset.z += (.251 + .051 * drift) * up;
        p.shiftHip({-.047 * look, .038 * brace, -.126 * load - .134 * land});
        p.shiftChest({.054 * look, -.05 * up, -.187 * load + .039 * drift - .209 * land});
        p.head = p.head + V3{.148 * look, -.102 * brace, -.244 * load + .106 * first +
                              .124 * reply - .263 * land + .093 * pop};
        p.face = p.face + V3{-11 * first + 8 * echo - 18 * reply + 18 * brace, 14 * look, 18 * look};
        p.gaze = p.gaze + V3{.91 * look, first - .83 * brace, .91 * up};
        p.bodyTwist += 8 * sign * drift;
        p.haunchTwist -= 6 * sign * drift;
        p.squeeze += .086 * land - .025 * up + .04 * load;
        p.tailRoot.z -= .206 * up;
        close(std::max(beat(t, .506, .574, .609, .678), .95 * land));
        mouth(.57 * first + .787 * reply);
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double scan = i == lead ? ping - echo * .53 : echo - ping * .49;
            const double pulse = arc(t - .018 * i, .705, .799, .929);
            p.ears[i] = p.ears[i] + V3{-14 * scan + 11 * pulse, s * (24 * scan - 5 * up + 16 * land),
                                       s * (-27 * scan + 15 * pulse) + 10 * look};
            const double lag = s * sign * std::cos(tau * (2.3 * t - .41)) * up;
            p.shiftPaw(i, {s * (.185 * up + .096 * brace * up), -.13 * up + .116 * lag,
                           (.21 + .131 * first + .084 * reply) * up + .086 * lag});
            p.legs[i].toe.x += -55 * up + 24 * lag;
            p.shiftPaw(i + 2, {s * .106 * up, .069 * up - .096 * lag, .126 * up - .063 * lag});
            p.legs[i + 2].toe.x += 18 * up - 11 * lag;
        }
        tail(-21 * look, 17 * up + 13 * pop, 1.4, 8 * up);
    }

    void keys() {
        // A pickup, two bars, then both wrists play a chord. Sink back
        // on the haunches so the hands can travel without dragging a key.
        const double seat = beat(t, .005, .155, .869, .988);
        const double run = beat(t, .078, .181, .771, .892);
        const double riff = tau * ((t - .188) / .164);
        const double bop = std::cos(riff - .26) * run;
        const double roll = std::cos(.5 * riff - .471) * run;
        const double chord = arc(t, .795, .846, .912);
        const double bow = arc(t, .842, .904, .995);
        const double proud = arc(t, .489, .581, .732);
        p.shiftHip({-.043 * roll, -.179 * seat, -.243 * seat});
        p.shiftChest({.084 * bop, .146 * seat, -.039 * run - .062 * chord + .036 * roll});
        p.head = p.head + V3{.118 * roll + .036 * bop, .127 * seat, .029 * run -
                               .062 * std::sin(riff - .414) * run - .136 * chord - .093 * bow + .079 * proud};
        p.face = p.face + V3{8 * seat + 4 * bop - 15 * proud + 10 * bow, 11 * roll, 10 * bop};
        p.gaze = p.gaze + V3{.91 * bop, -.85 * seat + .93 * proud, .54 * run};
        p.bodyTwist += 8 * bop;
        p.back.z += .058 * seat;
        p.squeeze += .035 * chord;
        close(std::max(beat(t, .437, .508, .603, .668), arc(t, .798, .84, .902)));
        mouth(.335 * proud + .517 * chord);
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const auto &notes = score[i];
            const double up = lift(kind, t, true);
            const double tap = key(i, t);
            double x = notes[0].x;
            for (int n = 1; n < 5; ++n) {
                const double step = detail::eased(notes[n - 1].time + .011, notes[n].time - .009, t);
                x += (notes[n].x - notes[n - 1].x) * step;
            }
            const double liftBy = .244 + .097 * std::cos(riff + (i ? 0 : .5 * tau)) * run;
            const double last = arc(t, .737, .803, .846);
            const double rise = (1 - tap) * (liftBy + (i ? -.074 : .095) * last);
            auto &arm = p.legs[i];
            p.ears[i] = p.ears[i] + V3{6 * s * bop, 7 * s * run + 9 * roll, 9 * bop};
            arm.root.y -= .089 * seat;
            const V3 target{x, -.977 + .172 * rise, .309 + rise};
            arm.paw = betweenPoints(arm.paw, target, up) + V3{0, 0, .179} * std::sin(.5 * tau * up);
            arm.toe = betweenPoints(arm.toe, {-81 * rise, 7 * s * rise, 0}, up);
        }
        tail(9 * roll, 18 * seat, 3.037, 0);
    }

    void banana() {
        // Lower lip first, then a tremble that travels through the
        // shoulders. A paw dabs one eye and the other opens to check.
        const double inhale = arc(t, .014, .166, .276);
        const double cry = beat(t, .173, .296, .463, .589);
        const double breath = std::sin(tau * (3.38 * t + .239)) * cry;
        const double quaver = std::sin(tau * (13.8 * t - .15)) * cry;
        const double sway = sign * std::sin(tau * 3.62 * t) * cry;
        const double sniff = arc(t, .534, .597, .666) + .78 * arc(t, .732, .802, .872);
        const double wipe = lift(kind, t, true);
        const double dab = arc(t, .584, .684, .787);
        const double look = arc(t, .732, .857, .985);
        p.shiftHip({.106 * sway - .037 * sign * wipe, -.055 * cry, -.148 * cry - .08 * wipe});
        p.shiftChest({-.064 * sway - .119 * sign * wipe, -.104 * wipe, -.078 * wipe + .046 * breath});
        p.head = p.head + V3{.083 * sign * wipe - .109 * sway + .023 * quaver, .086 * inhale + .053 * dab,
                              .141 * inhale + .086 * breath + .018 * quaver - .239 * wipe + .077 * sniff};
        p.face = p.face + V3{-13 * inhale - 19 * cry + 2 * quaver + 14 * wipe - 7 * sniff,
                              sign * (12 * inhale + 21 * dab - 19 * look) + 7 * sway, 11 * sway - sign * 11 * dab};
        p.bodyTwist += 6 * sway - 7 * sign * wipe;
        p.gaze = p.gaze + V3{sign * .754 * look, .776 * inhale - .47 * wipe, .93 * weight};
        p.squeeze += .042 * wipe - .051 * inhale;
        mouth((.833 + .104 * quaver) * cry + .217 * sniff);
        close(beat(t, .183, .278, .498, .608));
        p.blink[lead] = std::max(p.blink[lead], beat(t, .439, .559, .736, .855));
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            p.ears[i] = p.ears[i] + V3{-17 * cry + 7 * sniff, s * (24 * cry + 12 * dab), 9 * sway};
        }
        auto &arm = p.legs[lead];
        const double across = detail::eased(.618, .793, t);
        const V3 target{sign * (.182 + .367 * across), -1.213 + .149 * across, 1.102 - .184 * across};
        const V3 curve{.163 * sign, -.09, .122};
        arm.paw = betweenPoints(arm.paw, target, wipe) + curve * std::sin(.5 * tau * wipe);
        arm.toe = betweenPoints(arm.toe, {-72, -12 * sign, -8 * sign}, wipe);
        tail(-16 * sway, 11 * weight, 2.317);
    }

    void toast() {
        const double loaf = beat(t, .038, .246, .345, .466);
        const double sink = arc(t, .262, .346, .427);
        const double pop = arc(t, .375, .504, .669);
        const double air = lift(kind, t, true);
        const double rebound = arc(t, .729, .785, .858);
        const double land = arc(t, .599, .682, .785) + .57 * arc(t, .814, .875, .961);
        const double loose = arc(t, .482, .575, .704) - .48 * arc(t, .694, .777, .884);
        p.offset.z += .316 * pop + .079 * rebound;
        p.shiftHip({-.029 * sign * loose, -.183 * loaf, -.237 * loaf - .036 * sink - .115 * land});
        p.shiftChest({.043 * sign * loose, .077 * loaf, -.243 * loaf - .151 * land + .047 * pop});
        p.head = p.head + V3{.067 * sign * loose, .112 * loaf,
                              -.401 * loaf - .071 * sink + .097 * pop - .225 * land + .069 * rebound};
        const double rattle = sink * std::sin(12 * tau * t);
        p.face = p.face + V3{6 * loaf - 17 * pop + 13 * loose, sign * (12 * loose - 8 * rebound),
                              8 * sign * land + 2.1 * rattle};
        p.head.x += .019 * rattle;
        p.squeeze += .084 * loaf + .065 * land - .066 * pop;
        p.gaze = p.gaze + V3{0, .93 * pop, .96 * air};
        p.back.z += .063 * loaf;
        p.tailRoot.z -= .186 * pop;
        close(std::max(beat(t, .124, .254, .341, .415), .871 * land));
        mouth(.788 * pop);
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double flare = arc(t - .014 * i, .405, .514, .64);
            p.ears[i] = p.ears[i] + V3{-21 * loaf + 17 * loose, s * (27 * loaf + 19 * flare), 11 * s * land};
            const double fold = tuck(t, i == lead);
            const double step = 4 * fold * (1 - fold);
            p.shiftPaw(i, {s * (.198 * air + .07 * flare - .045 * fold),
                           -.231 * air + .17 * fold, .282 * air + .123 * flare + .104 * step});
            p.legs[i].toe.x -= 54 * air + 23 * step;
            p.shiftPaw(i + 2, {s * .176 * air, .183 * air, .172 * air});
            p.legs[i + 2].toe.x += 28 * air;
        }
        tail(14 * sign * loose, 16 * weight, 1.8, 9 * pop);
    }

    void geeble() {
        // An accidental takeoff. Chase gravity with four little paddles,
        // hang there for a beat, then fold the ears on the way down.
        const double wind = arc(t, 0, .145, .278);
        const double up = lift(kind, t, true);
        const double swim = beat(t, .246, .339, .565, .662);
        const double hold = arc(t, .515, .621, .716);
        const double wave = tau * (4.79 * t - .32);
        const double roll = sign * std::sin(.5 * wave) * up;
        const double land = arc(t, .679, .743, .857);
        const double wag = arc(t, .694, .822, .997);
        p.offset.z += (.242 + .042 * std::cos(.5 * wave)) * up;
        p.shiftHip({-.109 * roll + .071 * sign * wag, .063 * up, -.105 * wind - .17 * land});
        p.shiftChest({.084 * roll, -.04 * up, -.161 * wind + .048 * hold - .214 * land});
        p.head = p.head + V3{.148 * roll + .07 * sign * wag, -.086 * up, -.194 * wind + .086 * hold - .261 * land};
        p.face = p.face + V3{9 * wind + 13 * swim - 19 * hold + 9 * land, 19 * roll - 13 * sign * wag,
                              11 * sign * hold - 12 * roll};
        p.gaze = p.gaze + V3{.8 * roll, -.839 * swim + .92 * hold, .99 * up};
        p.bodyTwist -= 8 * roll;
        p.haunchTwist += 10 * roll;
        p.squeeze += .061 * land - .026 * hold;
        p.tailRoot.z -= .084 * up;
        close(.938 * land);
        mouth(.39 * up + .425 * hold + .737 * wag);
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double step = wave + (i == lead ? 0 : .5 * tau);
            const double late = t - (i == lead ? 0 : .049);
            const double flap = arc(late, .353, .454, .58) - .71 * arc(late, .578, .68, .782);
            const double loose = m.earDrop;
            p.ears[i] = p.ears[i] + V3{(loose * 39 - 17) * flap + 18 * land,
                                       s * ((15 - 38 * loose) * (up + .61 * flap)), -14 * roll};
            p.shiftPaw(i, {s * .152 * up, -.168 * up - .219 * swim * std::cos(step),
                           .247 * up + .137 * swim * std::sin(step) - .078 * hold * up});
            p.legs[i].toe.x += -27 * up + 21 * swim * std::cos(step + .49);
            p.shiftPaw(i + 2, {s * .103 * up, .081 * up - .123 * swim * std::sin(step),
                                .183 * up + .074 * swim * std::cos(step)});
            p.legs[i + 2].toe.x += 19 * up + 17 * swim * std::sin(step + .38);
        }
        tail(-14 * roll, 11 * swim + 29 * wag, 4.67, 11 * hold);
    }

    void wow() {
        // Hold the head still while the eyes travel. Delay the head
        // cock until the last moment, then let the ears overshoot it.
        const double glance = beat(t, .036, .141, .412, .593);
        const double wait = arc(t, .047, .269, .43);
        const double cock = beat(t, .307, .477, .552, .745);
        const double settle = arc(t, .475, .581, .758);
        const double smile = beat(t, .576, .742, .812, .977);
        const double lean = sign * (cock - .411 * smile);
        p.shiftHip({-.041 * lean, .052 * cock, -.116 * cock});
        p.shiftChest({.066 * lean, -.081 * smile, -.049 * wait + .038 * settle});
        p.head = p.head + V3{.207 * lean, -.184 * smile + .085 * wait, -.08 * wait - .061 * cock + .105 * smile};
        p.face = p.face + V3{6 * wait - 7 * cock - 7 * smile, sign * (32 * cock - 6 * settle - 11 * smile),
                              sign * (-12 * glance + 18 * cock - 5 * smile)};
        p.gaze = p.gaze + V3{sign * (1.59 * glance - .596 * settle), .642 * glance - .161 * smile,
                              -.54 * wait + .892 * cock};
        p.ears[lead] = p.ears[lead] + V3{11 * glance, -sign * 15 * glance, 16 * sign * settle};
        p.ears[1 - lead] = p.ears[1 - lead] + V3{-11 * settle, -17 * lean, -14 * sign * smile};
        close(std::max(.317 * wait, arc(t, .546, .594, .674)));
        mouth(.653 * smile);
        tail(-8 * lean, 22 * smile, 3.8);
    }

    void fetch() {
        // Keep the ball between the teeth. Offer it, whisk it back
        // before the hand arrives and test the hand one more time.
        const double guard = beat(t, .042, .224, .279, .401);
        const double give = beat(t, .291, .449, .493, .632);
        const double pull = beat(t, .492, .615, .66, .78);
        const double tease = arc(t, .698, .797, .906);
        const double away = arc(t, .809, .885, .992);
        const double offer = give + .724 * tease;
        const double turn = sign * (pull + .561 * away - .317 * guard);
        const double wag = std::sin(tau * (4.14 * t - .178)) * weight;
        p.shiftHip({-.083 * turn + .081 * wag, .044 * guard - .116 * offer, -.112 * pull + .047 * guard});
        p.shiftChest({.129 * turn, -.151 * guard - .211 * offer + .096 * pull, -.261 * guard - .071 * offer});
        p.head = p.head + V3{.291 * turn, -.249 * guard - .308 * offer + .194 * pull,
                              -.396 * guard - .127 * offer + .086 * pull};
        p.face = p.face + V3{-8 * guard + 4 * offer - 8 * pull, 14 * turn + 6 * sign * tease,
                              31 * turn - 8 * sign * offer};
        p.bodyTwist -= 8 * turn;
        p.back.z -= .071 * guard;
        p.gaze = p.gaze + V3{-.94 * turn, .893 * guard + .524 * offer, .933 * weight};
        close(.84 * arc(t, .497, .569, .628));
        mouth(.3 * weight);
        for (int i = 0; i < 2; ++i) {
            const double s = i == 0 ? 1 : -1;
            const double liftBy = lift(kind, t, i == lead);
            const double tip = arc(t - .038 * i, .487, .608, .778);
            p.ears[i] = p.ears[i] + V3{14 * guard + 8 * tip, -s * 14 * offer + sign * 19 * tip, -12 * turn};
            p.shiftPaw(i, V3{.117 * s, -.278 + .214 * tip, .187} * liftBy);
            p.legs[i].toe.x -= 26 * liftBy;
        }
        tail(-9 * turn, 27 * weight, 4.14, 5 * guard);
    }

    void snoop() {
        // Follow the scent down to the floor. The shoulder extends
        // first. Two short sniffs stop the reach, then the chin rises.
        const double sample = arc(t, .066, .158, .268);
        const double stretch = beat(t, .234, .473, .637, .789);
        const double sniff = arc(t, .467, .522, .568) + .823 * arc(t, .574, .632, .696);
        const double proud = arc(t, .65, .796, .965);
        const double pick = lift(kind, t, true);
        const double side = sign * (sample - .407 * stretch + .413 * proud);
        p.shiftHip({-.067 * side, -.156 * stretch + .066 * proud, -.046 * stretch - .102 * proud});
        p.shiftChest({.048 * side - .058 * sign * pick, -.22 * stretch - .047 * sniff, -.151 * stretch});
        p.head = p.head + V3{.168 * side, -.123 * sample - .342 * stretch - .061 * sniff + .075 * proud,
                              -.121 * sample - .281 * stretch - .035 * sniff + .063 * proud};
        p.face = p.face + V3{12 * sample + 16 * stretch + 7 * sniff - 22 * proud,
                              11 * side + 8 * sign * sniff, 12 * side - 7 * sign * proud};
        p.gaze = p.gaze + V3{.788 * side, -.78 * stretch + .671 * proud, .824 * stretch};
        p.back.z += .046 * proud;
        close(std::max(.62 * sniff, beat(t, .719, .78, .832, .947)));
        mouth(.506 * proud);
        auto &arm = p.legs[lead];
        p.shiftPaw(lead, V3{.122 * sign, -.307, .25} * pick);
        arm.toe.x -= 43 * pick;
        p.ears[lead] = p.ears[lead] + V3{16 * sniff, -sign * 13 * sample, 12 * sign * stretch};
        p.ears[1 - lead] = p.ears[1 - lead] + V3{14 * proud, sign * 17 * stretch, -8 * sign * sniff};
        tail(-11 * side, 14 * stretch + 18 * proud, 2.74);
    }
};
} // namespace meme_detail

inline double memeKey(int hand, double phase) {
    if ((hand != ForeLeft && hand != ForeRight) || !(phase > 0 && phase < 1))
        return 0;
    return meme_detail::key(hand, phase);
}

inline unsigned memeLifted(int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side))
        return 0;
    const bool first = meme_detail::lift(kind, phase, true) > 0;
    const bool other = meme_detail::lift(kind, phase, false) > 0;
    const unsigned leading = side < 0 ? 2u : 1u;
    if (kind == SCFlourishToast && !first) {
        const bool a = meme_detail::tuck(phase, true) > 0;
        const bool b = meme_detail::tuck(phase, false) > 0;
        return (a ? leading : 0u) | (b ? (3u ^ leading) : 0u);
    }
    if (kind == SCFlourishGnarp || kind == SCFlourishGeeble || kind == SCFlourishToast)
        return first ? 15u : 0u;
    return (first ? leading : 0u) | (other ? (3u ^ leading) : 0u);
}

inline void memeAct(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side) || !memeSeconds(kind) ||
        (kind >= SCFlourishGeeble) != m.dog)
        return;
    meme_detail::Act act{p, m, kind, side < 0 ? ForeRight : ForeLeft, phase, side < 0 ? -1. : 1.,
                          meme_detail::beat(phase, 0, .137, .882, 1)};
    act.begin();
    switch (kind) {
    case SCFlourishGnarp: act.gnarp(); break;
    case SCFlourishKeys: act.keys(); break;
    case SCFlourishBanana: act.banana(); break;
    case SCFlourishToast: act.toast(); break;
    case SCFlourishGeeble: act.geeble(); break;
    case SCFlourishWow: act.wow(); break;
    case SCFlourishFetch: act.fetch(); break;
    case SCFlourishSnoop: act.snoop(); break;
    }
    act.finish();
}
} // namespace shadow
