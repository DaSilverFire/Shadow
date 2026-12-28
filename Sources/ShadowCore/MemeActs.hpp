#pragma once
// One-shot reactions for the wearable sets. Sample these on top of the
// standing idle. No timers, events or screen coordinates live in this layer.
#include "Model.hpp"
#include "RoamActs.hpp"

namespace shadow {
// Standalone, wearable versions of the full-body performances. Keep
// portable costume IDs stable as the Free Roam catalog grows.
inline int encore(int kind) {
    switch (kind) {
    case SCFlourishCheer: return 17;
    case SCFlourishSolo:  return 19;
    case SCFlourishDiver: return 25;
    case SCFlourishSpa:   return 26;
    case SCFlourishDisco: return 27;
    case SCFlourishTwist: return 28;
    case SCFlourishScholar: return 29;
    case SCFlourishRanger: return 31;
    case SCFlourishEmber: return 33;
    case SCFlourishDaisy: return 35;
    case SCFlourishWire: return 37;
    case SCFlourishTrick: return 40;
    case SCFlourishFloat: return 41;
    case SCFlourishTropics: return 43;
    case SCFlourishForage: return 45;
    case SCFlourishRelay: return 46;
    case SCFlourishMarshal: return 47;
    case SCFlourishRose: return 48;
    case SCFlourishPicnic: return 49;
    case SCFlourishDash: return 50;
    case SCFlourishCinema: return 51;
    case SCFlourishParade: return 52;
    case SCFlourishMidnight: return 53;
    case SCFlourishWayfinder: return 54;
    case SCFlourishBeekeeper: return 55;
    case SCFlourishSnug: return 56;
    default: return 0;
    }
}

// Free Roam and a wearable use different ID spaces. Their sound cues
// follow the same paw and prop contacts even when no costume is worn.
inline int encoreSound(int act) {
    if (act > 0)
        for (int kind=SCFlourishCheer; kind<SCFlourishCount; ++kind)
            if (encore(kind)==act) return kind;
    return 0;
}

inline int memeSpecies(int kind) {
    if (const int act=encore(kind)) return roamActSpecies(act);
    if (kind >= SCFlourishGnarp && kind <= SCFlourishToast) return SCSpeciesCat;
    if (kind >= SCFlourishGeeble && kind <= SCFlourishSnoop) return SCSpeciesDog;
    if (kind == SCFlourishBongo || kind == SCFlourishHuh) return SCSpeciesCat;
    if (kind == SCFlourishSip || kind == SCFlourishBonk) return SCSpeciesDog;
    if (kind >= SCFlourishSong && kind <= SCFlourishLeaves) return SCSpeciesFox;
    if (kind >= SCFlourishStack && kind <= SCFlourishMoon) return SCSpeciesRabbit;
    if (kind >= SCFlourishBamboo && kind <= SCFlourishLantern) return SCSpeciesRedPanda;
    if (kind >= SCFlourishBin && kind <= SCFlourishSleuth) return SCSpeciesRaccoon;
    return -1;
}

inline double memeSeconds(int kind) {
    if (const int act=encore(kind)) return roamActSeconds(act);
    switch (kind) {
    case SCFlourishGnarp: return 2.18;
    case SCFlourishKeys: return 2.28;
    case SCFlourishBanana: return 2.46;
    case SCFlourishToast: return 1.82;
    case SCFlourishGeeble: return 2.26;
    case SCFlourishWow: return 2.24;
    case SCFlourishFetch: return 2.34;
    case SCFlourishSnoop: return 2.42;
    case SCFlourishBongo: return 2.42;
    case SCFlourishHuh: return 2.04;
    case SCFlourishSip: return 2.77;
    case SCFlourishBonk: return 2.08;
    case SCFlourishSong: return 2.49;
    case SCFlourishDive: return 2.54;
    case SCFlourishPhone: return 2.34;
    case SCFlourishLeaves: return 2.29;
    case SCFlourishStack: return 2.42;
    case SCFlourishCarrot: return 2.56;
    case SCFlourishMagic: return 2.45;
    case SCFlourishMoon: return 2.63;
    case SCFlourishBamboo: return 2.62;
    case SCFlourishBee: return 2.45;
    case SCFlourishSushi: return 2.51;
    case SCFlourishLantern: return 2.78;
    case SCFlourishBin: return 2.55;
    case SCFlourishCookie: return 2.39;
    case SCFlourishSplash: return 2.56;
    case SCFlourishSleuth: return 2.66;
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
// Keep visible contacts on the same keys as their props and sound cues.
constexpr double drumBeats[2][6] = {
    {.178, .303, .418, .543, .681, .826},
    {.238, .358, .473, .612, .731, .826}
};
inline double drum(int paw, double t) {
    double hit = 0;
    for (double when : drumBeats[paw])
        hit += beat(t-when,-.045,-.003,.006,.057);
    return hit;
}
inline double bite(double t) {
    return arc(t,.202,.278,.363) + arc(t,.37,.445,.533) + arc(t,.54,.612,.713);
}
inline double mallet(double t) {
    return arc(t,.241,.376,.496) + arc(t,.513,.646,.782);
}
inline double clap(double t) {
    return arc(t,.217,.283,.382) + arc(t,.41,.479,.567) + arc(t,.608,.674,.792);
}

// The prop, eyes and wrists use the same clock. Grounded props use root
// coordinates and stay under both paws when the camera moves to the other side.
inline double snap(double t) {
    return arc(t,.172,.253,.332) + arc(t,.355,.442,.537) + arc(t,.572,.651,.749);
}
inline double toss(double t) {
    const double u = std::clamp((t-.293)/.337,0.,1.);
    return 4*u*(1-u);
}
inline double swing(double t) {
    return std::sin(tau*(1.63*t-.097))*beat(t,.071,.221,.708,.907);
}
inline double hide(double t) {
    return beat(t,.086,.239,.341,.53) + .31*arc(t,.676,.765,.853);
}
inline double snatch(double t) {
    return beat(t,.38,.519,.684,.862);
}
inline double wash(int i, double t) {
    const double u=t-.092*i;
    return arc(u,.16,.225,.311) + arc(u,.353,.423,.512) + arc(u,.548,.622,.711);
}
inline double inspect(double t) {
    return beat(t,.166,.287,.336,.424) - beat(t,.349,.478,.612,.74);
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
    case SCFlourishBongo: return beat(t, .022, .142, .849, .975);
    case SCFlourishHuh: return first ? beat(t, .213, .313, .652, .844) : 0;
    case SCFlourishSip: return beat(t, .048, .241, .743, .937);
    case SCFlourishBonk: return first ? beat(t, .122, .298, .811, .943) : 0;
    case SCFlourishSong: return first ? beat(t, .112, .259, .786, .943) : 0;
    case SCFlourishDive: return beat(t, .18, .312, .628, .733);
    case SCFlourishPhone: return beat(t, .056, .28, .724, .926);
    case SCFlourishLeaves: return first ? beat(t, .105, .234, .704, .89) : 0;
    case SCFlourishStack: return first ? beat(t, .32, .452, .521, .712) : 0;
    case SCFlourishCarrot: return beat(t, .046, .22, .788, .943);
    case SCFlourishMagic: return beat(t, .263, .409, .612, .724);
    case SCFlourishMoon: return beat(t, .024, .162, .814, .968);
    case SCFlourishBamboo: return beat(t,.033,.182,.771,.944);
    case SCFlourishBee: return beat(t - (first ? 0 : .031),.252,.377,.594,.767);
    case SCFlourishSushi: return first ? beat(t,.216,.358,.592,.834) : beat(t,.308,.469,.635,.783);
    case SCFlourishLantern: return beat(t,.044,.225,.778,.958);
    case SCFlourishBin: return beat(t - (first ? 0 : .037),.006,.154,.798,.954);
    case SCFlourishCookie: return beat(t,.103,.299,.753,.931);
    case SCFlourishSplash: return beat(t,.012,.157,.775,.946);
    case SCFlourishSleuth: return first ? beat(t,.037,.238,.749,.947) : 0;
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

    // Fold the wrist to show the toe pads on the way up. The support planner
    // holds a planted foot until the corresponding contact window opens.
    void reach(int i, double up, V3 target, double pitch, double bank = 0) {
        auto &leg = p.legs[i];
        leg.paw = betweenPoints(leg.paw, target, up);
        leg.paw.z += .061 * std::sin(.5 * tau * up);
        leg.toe = betweenPoints(leg.toe, {pitch, bank, 0}, up);
    }

    void drums() {
        const double seat = beat(t,.022,.155,.82,.949);
        const double left = drum(0,t), right = drum(1,t);
        const double bob = std::max(left,right);
        const double roll = std::sin(tau*(t-.142)*3.31)*seat;
        const double stop = arc(t,.779,.826,.923);
        const double tailBeat = arc(t,.813,.91,1.);
        p.shiftHip({-.039*roll, -.115*seat, -.182*seat});
        p.shiftChest({.071*roll,.058*seat,.042*seat-.077*bob});
        p.head = p.head+V3{.141*roll,.082*seat,.081*seat-.073*bob-.104*stop+.042*tailBeat};
        p.face = p.face+V3{11*seat+4*bob-21*tailBeat, 13*roll, 10*(left-right)};
        p.gaze = p.gaze+V3{.81*(left-right),-.78*seat+.69*tailBeat,.87*seat};
        p.bodyTwist += 9*roll;
        p.squeeze += .059*stop;
        close(arc(t,.295,.361,.436)+arc(t,.777,.837,.913));
        mouth(.34*arc(t,.51,.628,.793)+.54*tailBeat);
        for (int i=0;i<2;++i) {
            const double side=i?-1.:1.;
            const double tap = i ? right : left;
            const double up = lift(kind,t,i==lead);
            // The leather head is at .284 and yields by .021 at contact.
            const double carry = (.227+.05*side*roll+.113*arc(t,.751,.788,.826))*(1-tap);
            reach(i,up,{side*(.371-.061*carry),-.979+.151*carry,.432+carry},-117*carry);
            p.ears[i]=p.ears[i]+V3{10*tap-14*stop,side*(7*seat+12*stop),10*roll};
        }
        tail(-12*roll,19*seat,3.17);
    }

    void huh() {
        // Hear it once, stop mid-step, then lean in much closer for a second look.
        const double first = arc(t,.027,.152,.274);
        const double freeze = beat(t,.194,.293,.382,.451);
        const double in = beat(t,.366,.487,.713,.918);
        const double snap = arc(t,.408,.484,.58);
        const double release = arc(t,.739,.865,.985);
        const double tilt = sign*(first-.47*freeze-1.21*in+.36*snap+.5*release);
        const double paw = lift(kind,t,true);
        p.shiftHip({-.058*tilt, .043*freeze-.115*in,-.134*in});
        p.shiftChest({.061*tilt,.058*freeze-.213*in,.048*snap-.052*in});
        p.head = p.head+V3{.173*tilt, .108*freeze-.366*in-.047*snap,.103*first+.087*snap-.081*in};
        p.face = p.face+V3{-13*first+6*freeze-8*in+11*release,29*tilt,12*tilt};
        p.gaze = p.gaze+V3{.92*sign*(first-freeze),.39*first,1.02*in};
        p.squeeze += .093*freeze-.063*snap;
        close(.99*arc(t,.161,.207,.267)+.84*arc(t,.702,.768,.846));
        mouth(.72*arc(t,.373,.515,.752));
        reach(lead,paw,{.354*sign,-.821,.426},-38,11*sign);
        p.ears[lead]=p.ears[lead]+V3{18*first-22*in,17*tilt,-21*tilt};
        p.ears[1-lead]=p.ears[1-lead]+V3{15*in-14*first,-7*tilt,21*tilt};
        tail(14*tilt,8*first,1.83);
    }

    void sip() {
        const double settle = beat(t,.018,.213,.738,.962);
        const double liftCup = beat(t,.241,.405,.54,.682);
        const double sip = arc(t,.343,.437,.518)+.63*arc(t,.478,.539,.606);
        const double glance = arc(t,.057,.172,.294)-arc(t,.64,.735,.863);
        const double sigh = arc(t,.729,.827,.958);
        p.shiftHip({0,-.139*settle,-.199*settle});
        p.shiftChest({-.026*glance,.047*settle,-.043*settle+.064*liftCup});
        p.head=p.head+V3{.044*glance,.067*settle-.047*sip,-.135*settle+.065*liftCup+.025*sip+.084*sigh};
        p.face=p.face+V3{9*settle-14*liftCup-4*sip,3*glance,15*glance};
        p.gaze=p.gaze+V3{.984*glance,-.65*settle+.54*sigh,.74*settle};
        p.squeeze+=.034*sip;
        close(beat(t,.306,.409,.56,.655)+.86*arc(t,.728,.798,.875));
        mouth(.137*sip+.52*sigh);
        for(int i=0;i<2;++i){
            const double side=i?-1.:1.;
            reach(i,lift(kind,t,true),{.284*side,-1.028-.053*liftCup,.582+.187*liftCup},-35,side*15);
            p.ears[i]=p.ears[i]+V3{-16*sigh+7*glance,side*17*settle,11*glance};
        }
        tail(-8*glance,11*sigh,2.16,8*settle);
    }

    void bonk() {
        const double load = arc(t,.022,.174,.317);
        const double wait = beat(t,.152,.274,.596,.751);
        const double bop = mallet(t);
        const double ring = arc(t,.377,.451,.53)+arc(t,.646,.728,.839);
        const double shake = std::sin(tau*(t-.381)*7.5)*ring;
        const double offer = arc(t,.76,.853,.986);
        p.shiftHip({-.095*sign*wait,.066*bop,-.089*wait});
        p.shiftChest({-.104*sign*wait,-.052*wait,.071*load-.124*bop});
        p.head=p.head+V3{.12*sign*offer-.089*sign*wait+.056*shake,.05*load-.085*wait,
                          .146*load-.211*bop+.096*ring};
        p.face=p.face+V3{-17*load+13*bop-11*ring,14*shake+11*sign*offer,11*sign*wait+8*shake};
        p.gaze=p.gaze+V3{.662*sign*wait,.92*wait-.78*bop,.87*wait};
        p.squeeze+=.082*bop-.046*ring;
        close(arc(t,.333,.393,.457)+arc(t,.616,.662,.759));
        mouth(.38*load+.524*offer);
        reach(lead,lift(kind,t,true),{.43*sign,-.905,.55+.147*load-.254*bop},-23+21*bop,13*sign);
        for(int i=0;i<2;++i) {
            const double side=i?-1.:1.;
            p.ears[i]=p.ears[i]+V3{-16*load+21*bop,side*(28*bop-14*ring),12*shake};
        }
        tail(-12*sign*wait,24*ring,3.87);
    }

    void song() {
        // Hold the first note, answer it twice and finish on a long high yip.
        const double up = lift(kind,t,true);
        const double bend = beat(t,.062,.212,.786,.949);
        const double a = arc(t,.132,.244,.355);
        const double b = arc(t,.319,.393,.465);
        const double c = arc(t,.449,.525,.602);
        const double d = beat(t,.6,.682,.753,.853);
        const double voice = a+.68*b+.84*c+d;
        const double sway = std::sin(tau*(2.16*t-.143))*bend;
        p.shiftHip({-.063*sway,.033*d,-.073*bend});
        p.shiftChest({.068*sway-.092*sign*up,-.052*bend,.112*voice-.05*bend});
        p.head = p.head+V3{.124*sway,.046*d-.044*bend,.151*voice+.034*d-.06*bend};
        p.face = p.face+V3{-17*voice-7*d, 14*sway, -8*sway};
        p.gaze = p.gaze+V3{.6*sway, .91*voice-.324*bend,.834*bend};
        p.bodyTwist += 7*sway;
        p.squeeze -= .032*voice;
        close(.86*arc(t,.192,.283,.364)+beat(t,.62,.687,.781,.86));
        mouth(.914*voice);
        reach(lead,up,{.449*sign,-.771,.558+.177*voice},-47+22*d,17*sign);
        for(int i=0;i<2;++i) {
            const double side=i?-1.:1.;
            p.ears[i]=p.ears[i]+V3{-14*voice,side*(16*voice-9*sway),12*sway};
        }
        tail(19*sway,16*bend,2.79);
    }

    void dive() {
        const double coil = arc(t,.029,.156,.269);
        const double rise = arc(t,.183,.299,.433);
        const double buried = beat(t,.279,.469,.589,.754);
        const double snow = arc(t,.378,.463,.554);
        const double shake = beat(t,.581,.666,.765,.878);
        const double toss = arc(t,.642,.741,.826);
        const double side = std::sin(tau*(t-.62)*7.)*shake;
        const double up = lift(kind,t,true);
        p.offset.z += .248*rise;
        p.shiftHip({-.043*side,.061*coil-.076*buried,-.159*coil+.125*buried});
        p.shiftChest({.054*side,-.072*rise-.142*buried,-.144*coil-.295*buried+.079*toss});
        p.head = p.head+V3{.132*side,.054*coil-.152*buried,-.192*coil+.044*rise-.632*buried+.12*toss};
        p.face=p.face+V3{7*coil+36*buried-16*toss,13*side,18*side};
        p.gaze=p.gaze+V3{.38*side,-.84*coil-.66*rise,.94*weight};
        p.squeeze += .089*coil-.052*rise+.073*snow;
        close(beat(t,.31,.384,.584,.68)+.79*arc(t,.684,.748,.825));
        mouth(.22*rise+.405*toss);
        for(int i=0;i<2;++i){
            const double s=i?-1.:1.;
            const double kick = up*arc(t-.062*i,.316,.465,.635);
            p.ears[i]=p.ears[i]+V3{-25*rise-22*buried+16*toss,s*15*buried,20*side};
            reach(i,up,{s*(.412+.147*snow),-.93-.132*rise,.181+.182*rise},-36*rise,s*19*snow);
            p.shiftPaw(i+2,V3{s*.104*up,.081*up+.09*kick,.077*up+.159*kick});
            p.legs[i+2].toe.x+=36*kick;
        }
        tail(6*side,15*buried,3.12,-27*buried);
    }

    void phone() {
        // A glance over each shoulder, a grabbed phone and a quick wink for the shutter.
        const double glance = arc(t,.014,.115,.21)-arc(t,.107,.22,.339);
        const double snap = arc(t,.518,.609,.673);
        const double pose = beat(t,.284,.461,.586,.692);
        const double lean = beat(t,.059,.214,.704,.883);
        const double smug = arc(t,.625,.781,.938);
        const double up = lift(kind,t,true);
        p.shiftHip({.038*glance,-.129*lean,-.168*lean});
        p.shiftChest({-.04*sign*pose,-.066*lean,.057*pose-.049*snap});
        p.head=p.head+V3{.1*glance+.072*sign*pose,.042*pose-.075*smug,.081*pose-.036*snap+.095*smug};
        p.face=p.face+V3{6*lean-13*pose-11*smug,16*sign*pose,32*glance-7*sign*pose};
        p.gaze=p.gaze+V3{.916*glance,-.811*pose,.773*lean};
        p.blink[lead]=std::max(p.blink[lead],beat(t,.453,.515,.602,.677));
        close(.932*arc(t,.606,.67,.728));
        mouth(.522*pose+.33*smug);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double arm = i==lead ? .082*pose : -.13*pose;
            reach(i,up,{s*.344,-1.151-.079*pose,.544+.112*pose+arm},-35,s*19);
            p.ears[i]=p.ears[i]+V3{-12*s*glance+15*snap,s*(9*pose+19*smug),12*glance};
        }
        tail(-19*glance+12*pose,21*smug,3.2,7*lean);
    }

    void leaves() {
        const double paw=lift(kind,t,true);
        const double brush=arc(t,.039,.235,.414);
        const double duck=beat(t,.208,.381,.604,.771);
        const double peek=arc(t,.392,.533,.661);
        const double pop=arc(t,.612,.761,.924);
        const double shake = std::sin(6.1*tau*t)*arc(t,.663,.773,.92);
        const double lean = sign*(.84*brush-peek)+.53*shake;
        p.shiftHip({.053*lean,.025*duck,-.156*duck});
        p.shiftChest({-.077*sign*paw,-.085*duck,-.186*duck+.075*pop});
        p.head=p.head+V3{.173*lean,-.145*brush-.106*peek,-.372*duck+.127*peek+.117*pop};
        p.face=p.face+V3{12*duck-9*peek-18*pop,14*lean,-21*lean};
        p.gaze=p.gaze+V3{.91*lean,.74*brush+.69*pop,.849*duck};
        p.squeeze+=.069*duck-.053*pop;
        close(arc(t,.235,.339,.424)+.92*arc(t,.563,.653,.721));
        mouth(.452*pop);
        reach(lead,paw,{(.382+.19*brush)*sign,-.786-.116*brush,.341+.4*brush},-12-35*brush,19*sign);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            p.ears[i]=p.ears[i]+V3{-38*duck+18*pop,s*(19*duck-9*peek),18*shake};
        }
        tail(-14*lean,13*duck+22*pop,3.4);
    }

    void stack() {
        const double first=arc(t,.038,.177,.258);
        const double second=arc(t,.142,.28,.432);
        const double dip=arc(t,.247,.338,.401);
        const double send=arc(t,.341,.411,.531);
        const double catchIt=arc(t,.504,.594,.696);
        const double balance=std::sin(tau*(t-.531)*4.7)*arc(t,.568,.708,.943);
        const double look=beat(t,.31,.411,.557,.712);
        const double tilt=sign*(first-1.68*second+.871*balance);
        p.shiftHip({-.057*tilt,.05*second,-.055*dip-.065*catchIt});
        p.shiftChest({.081*tilt,-.054*send,.096*send-.081*catchIt});
        p.head=p.head+V3{.136*tilt,.036*look,-.137*dip+.18*send-.14*catchIt+.039*balance};
        p.face=p.face+V3{7*dip-13*look+8*catchIt,14*tilt,8*tilt};
        p.gaze=p.gaze+V3{.687*tilt,.81*weight,.81*weight};
        p.squeeze+=.056*catchIt-.043*send;
        close(.965*arc(t,.542,.61,.674));
        mouth(.034*first+.224*look+.026*catchIt);
        reach(lead,lift(kind,t,true),{.365*sign,-.711,.528},-66,12*sign);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            p.ears[i]=p.ears[i]+V3{-16*send+12*catchIt,s*(14*weight+17*catchIt),11*tilt};
        }
        tail(-7*tilt,12*look,2.91);
    }

    void crunch() {
        const double nibble=bite(t);
        const double sit=beat(t,.012,.208,.718,.92);
        const double up=lift(kind,t,true);
        const double swallow=arc(t,.674,.744,.83);
        const double happy=arc(t,.708,.828,.954);
        const double sway=sign*std::sin(1.7*tau*t)*sit;
        p.shiftHip({-.024*sway,-.084*sit,-.123*sit});
        p.shiftChest({.034*sway,.083*sit,.096*sit-.035*nibble});
        p.head=p.head+V3{.053*sway,.089*sit-.07*nibble,.041*sit-.057*nibble+.127*swallow};
        p.face=p.face+V3{4*sit+6*nibble-18*swallow-8*happy,7*sway+14*sign*happy,-6*sway};
        p.gaze=p.gaze+V3{.5*sway,-.677*sit+.533*happy,.91*sit};
        p.squeeze+=.032*nibble;
        mouth(.041*up+.436*nibble+.123*swallow);
        close(.572*arc(t,.227,.306,.378)+.67*arc(t,.381,.462,.55)+beat(t,.577,.648,.806,.923));
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            reach(i,up,{s*.236+.042*sway,-.995-.064*nibble,.706-.068*nibble+.039*s*sway},-52,s*22);
            p.ears[i]=p.ears[i]+V3{-9*s*nibble-18*happy,s*(13*happy-5*sway),9*sway};
        }
        tail(11*sway,13*happy,2.64);
    }

    void magic() {
        // Crouch into the brim, ears first, before the leap and ribbon flourish.
        const double hide=beat(t,.06,.231,.312,.44);
        const double up=lift(kind,t,true);
        const double air=arc(t,.292,.46,.663);
        const double reveal=beat(t,.313,.432,.571,.72);
        const double land=arc(t,.619,.713,.819);
        const double salute=arc(t,.708,.849,.995);
        const double lean=sign*(.83*reveal-.58*salute);
        p.offset.z+=.286*air;
        p.shiftHip({.033*lean,.03*hide,-.093*hide-.087*land});
        p.shiftChest({-.052*lean,.037*hide,-.183*hide-.112*land+.067*reveal});
        p.head=p.head+V3{-.122*lean,-.096*salute,-.345*hide+.134*reveal-.172*land-.092*salute};
        p.face=p.face+V3{18*hide-11*reveal+13*salute,-13*lean,-11*lean};
        p.gaze=p.gaze+V3{.62*lean,.587*reveal,.97*weight};
        p.squeeze+=.084*hide-.04*reveal+.061*land;
        close(beat(t,.135,.209,.304,.398)+.933*arc(t,.652,.709,.761));
        mouth(.33*reveal+.033*salute);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double flutter=arc(t-.044*i,.341,.514,.648);
            reach(i,up,{s*(.422+.195*reveal),-.688,.421+.318*flutter},-45-24*flutter,17*s);
            p.shiftPaw(i+2,{.111*s*up,.048*up,.137*up});
            p.legs[i+2].toe.x+=15*up;
            p.ears[i]=p.ears[i]+V3{-59*hide-21*air+16*land,s*(13*hide+25*air),12*lean};
        }
        tail(-7*lean,14*air,1.68);
    }

    // A two-handed grip. Tip the stem towards the mouth, bite, then tug
    // the two ends apart. The eyes close a little after the last crunch.
    void buffet() {
        const double grip=lift(kind,t,true);
        const double down=snap(t);
        const double tug=arc(t,.443,.521,.624);
        const double swallow=arc(t,.681,.759,.875);
        const double happy=beat(t,.662,.761,.806,.944);
        const double tilt=.57*std::sin(tau*1.4*t)*grip+sign*happy;
        p.shiftHip({-.025*tilt,-.112*grip,-.162*grip});
        p.shiftChest({.023*tilt,.075*grip,.04*grip-.031*down});
        p.head=p.head+V3{.044*tilt,.064*grip-.068*down,-.068*grip-.082*down+.143*swallow};
        p.face=p.face+V3{9*grip+5*down-15*swallow,8*tilt,3*tilt};
        p.gaze=p.gaze+V3{-.45*tilt,-.82*grip+.71*happy,.73*grip};
        p.squeeze+=.025*down;
        close(.66*arc(t,.229,.274,.357)+.38*arc(t,.41,.451,.533)+beat(t,.602,.669,.781,.913));
        mouth(.38*snap(t+.039)+.09*swallow);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            reach(i,grip,{s*(.31+.091*tug),-1.013-.046*down,.612+.136*down+s*.033*tilt},-63-9*tug,14*s);
            p.ears[i]=p.ears[i]+V3{13*down-9*happy, s*(6*tug+11*happy), -8*tilt};
        }
        tail(-10*tilt,12*happy+4*grip,2.16);
    }

    void fierce() {
        // Follow the visitor, duck, then do the red panda's paws-up
        // threat display. Brace on two hind feet and lower one wrist first.
        const double track=beat(t,.009,.132,.264,.371);
        const double duck=arc(t,.143,.251,.376);
        const double up=beat(t,.248,.396,.588,.732);
        const double quiver=std::sin(tau*9.1*t)*up;
        const double settle=arc(t,.621,.734,.859);
        const double eek=arc(t,.301,.407,.547);
        const double look=sign*(.41*arc(t,.713,.85,.973))+.74*track-.41*up;
        p.shiftHip({-.041*look,-.061*duck,-.14*duck-.041*up-.084*settle});
        p.shiftChest({.054*look,.211*up,.19*up-.14*duck-.123*settle});
        p.head=p.head+V3{.128*look+.012*quiver,.26*up,.243*up-.204*duck-.182*settle+.037*eek};
        p.face=p.face+V3{11*duck-11*eek+8*settle,15*look+2*quiver,17*look};
        p.gaze=p.gaze+V3{1.2*look,.86*track+.49*up,.96*weight};
        p.squeeze+=.054*duck-.051*up+.062*settle;
        close(.862*duck+.888*settle);
        mouth(.15*up+.424*eek);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double high=lift(kind,t,i==lead);
            reach(i,high,{s*(.712+.075*eek+.023*quiver),-.73,.992+.12*eek+.059*s*quiver},-99,24*s);
            const double flop=arc(t-.025*i,.595,.728,.862);
            p.ears[i]=p.ears[i]+V3{21*duck-24*up+17*flop, s*(15*up+9*flop),-13*look};
        }
        tail(15*look,12*up,3.86,-5*up);
    }

    void sushi() {
        // A precarious stack tips, leaves the plate and lands. Each ankle
        // comes up a fraction later than the head it is trying to balance.
        const double crouch=arc(t,.082,.224,.315);
        const double flick=arc(t,.198,.294,.424);
        const double afloat=toss(t);
        const double catchIt=arc(t,.584,.664,.769);
        const double recoil=arc(t,.684,.773,.884);
        const double lean=sign*(.69*crouch-1.02*flick+.48*afloat-.57*catchIt+.39*recoil);
        p.shiftHip({-.093*lean,-.059*afloat,-.071*crouch-.09*catchIt});
        p.shiftChest({.067*lean,.036*afloat,.09*flick-.082*crouch-.12*catchIt});
        p.head=p.head+V3{.131*lean,.008*afloat,-.164*crouch+.117*flick-.172*catchIt+.084*recoil};
        p.face=p.face+V3{6*crouch-13*afloat+11*catchIt,13*lean,9*lean};
        p.gaze=p.gaze+V3{.91*lean,weight,.74*weight};
        p.bodyTwist+=6*lean;
        p.squeeze+=.067*catchIt-.025*flick;
        close(.53*crouch+.967*catchIt);
        mouth(.273*afloat+.093*recoil);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double rise=lift(kind,t,i==lead);
            reach(i,rise,{s*(.504+.163*afloat),-.797,.48+.32*afloat-.107*s*lean},-67+12*lean,19*s);
            p.ears[i]=p.ears[i]+V3{-17*flick+19*catchIt,14*s*afloat,18*lean};
        }
        tail(-21*lean,11*afloat,2.66);
    }

    void lantern() {
        const double up=lift(kind,t,true);
        const double pendulum=swing(t);
        const double follow=swing(t-.045);
        const double dip=arc(t,.743,.847,.967);
        const double glow=arc(t,.336,.499,.705);
        p.shiftHip({-.057*pendulum,-.118*up,-.169*up});
        p.shiftChest({.071*pendulum,.068*up,.065*up-.049*dip});
        p.head=p.head+V3{.096*follow,.063*up,.092*glow-.089*dip+.037*pendulum*pendulum};
        p.face=p.face+V3{6*up-14*glow+6*dip,9*follow,14*follow};
        p.gaze=p.gaze+V3{.86*pendulum,-.63*up+1.34*glow,.89*up};
        p.bodyTwist+=5*pendulum;
        close(.66*arc(t,.175,.226,.291));
        mouth(.19*glow);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            reach(i,up,{s*.265+.133*pendulum,-.946,.844+.059*s*pendulum},-64,s*23);
            p.ears[i]=p.ears[i]+V3{-12*glow-8*dip,s*(7*glow+7*up),-11*follow};
        }
        tail(-15*follow,9*up,2.8);
    }

    void bin() {
        // Lower behind the rim, let the lid rattle, then peer to either side.
        const double sink=hide(t);
        const double pop=arc(t,.353,.528,.634);
        const double jiggle=std::sin(tau*6.2*t)*beat(t,.17,.257,.371,.516);
        const double peek=sign*(arc(t,.373,.517,.656)-.81*arc(t,.571,.703,.87));
        const double up=lift(kind,t,true);
        p.shiftHip({-.053*peek,-.072*up,-.199*sink-.052*up});
        p.shiftChest({.073*peek,.049*up,-.239*sink+.073*pop});
        p.head=p.head+V3{.203*peek+.024*jiggle,.094*sink,-.443*sink+.157*pop+.032*jiggle};
        p.face=p.face+V3{19*sink-7*pop,14*peek+5*jiggle,17*peek};
        p.gaze=p.gaze+V3{1.18*peek,.74*pop,.88*up};
        p.squeeze+=.083*sink-.032*pop;
        close(beat(t,.17,.254,.325,.408)+.84*arc(t,.71,.767,.842));
        mouth(.29*pop+.111*arc(t,.591,.665,.731));
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            reach(i,lift(kind,t,i==lead),{s*.456,-1.022,.674+.024*pop-.063*sink},-21,8*s);
            p.ears[i]=p.ears[i]+V3{23*sink-17*pop,17*s*sink,12*peek};
        }
        tail(-16*peek,14*sink,3.54);
    }

    void heist() {
        const double scan=arc(t,.004,.101,.213)-.91*arc(t,.123,.216,.308);
        const double up=lift(kind,t,true);
        const double grab=snatch(t);
        const double catchIt=arc(t,.407,.523,.615);
        const double eat=arc(t,.591,.668,.746);
        const double gulp=arc(t,.674,.763,.872);
        const double tilt=sign*(scan+.567*gulp);
        p.shiftHip({-.067*tilt,-.091*up,-.122*up});
        p.shiftChest({.039*tilt,.084*up,.041*up-.051*eat});
        p.head=p.head+V3{.091*tilt,.082*up-.098*eat,-.044*scan+.071*catchIt-.142*eat+.101*gulp};
        p.face=p.face+V3{9*up-7*catchIt+8*eat-19*gulp,9*tilt,23*tilt};
        p.gaze=p.gaze+V3{1.24*tilt,-.77*up+.6*gulp,.94*weight};
        p.squeeze+=.043*eat-.025*catchIt;
        close(.76*arc(t,.195,.258,.32)+beat(t,.639,.692,.772,.882));
        mouth(.48*arc(t,.547,.632,.708)+.081*gulp);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            reach(i,up,{s*(.469-.202*grab),-1.014-.064*eat,.414+.276*grab+.103*eat},-34-34*grab,22*s);
            p.ears[i]=p.ears[i]+V3{-18*s*scan+11*gulp,15*s*eat,17*tilt};
        }
        tail(-21*tilt,7*up,2.52);
    }

    void suds() {
        const double up=lift(kind,t,true);
        const double a=wash(0,t),b=wash(1,t);
        const double scrub=a-b, press=a+b;
        const double snapBack=arc(t,.674,.76,.862);
        const double flick=arc(t,.764,.873,.973);
        p.shiftHip({-.042*scrub,-.064*up,-.102*up});
        p.shiftChest({.052*scrub,.058*up,-.054*press+.067*snapBack});
        p.head=p.head+V3{.068*scrub,.06*up+.056*snapBack,-.048*press+.122*snapBack-.075*flick};
        p.face=p.face+V3{9*up-19*snapBack+4*flick,8*scrub,10*scrub+11*sign*flick};
        p.gaze=p.gaze+V3{.49*scrub,-.67*up+1.43*snapBack,.71*up};
        p.bodyTwist+=5.4*scrub;
        p.squeeze+=.027*press;
        close(.76*arc(t,.289,.342,.417)+.981*arc(t,.721,.783,.892));
        mouth(.13*up+.19*snapBack);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.,hit=i?b:a;
            reach(i,up,{s*(.272+.082*hit),-.973-.071*hit,.658-.257*hit+.117*snapBack},-51+29*hit,14*s);
            p.ears[i]=p.ears[i]+V3{9*hit-15*snapBack,11*s*snapBack,-5*scrub+17*s*flick};
        }
        tail(-9*scrub,14*up,3.11);
    }

    void sleuth() {
        // The lens stays in the right paw on either entrance. The nod
        // turns toward the direction the visitor came from.
        const double up=lift(kind,t,true);
        const double search=inspect(t);
        const double lower=beat(t,.101,.234,.562,.741);
        const double find=arc(t,.529,.679,.829);
        const double nod=arc(t,.678,.785,.946);
        p.shiftHip({-.046*search,.031*lower,-.067*lower});
        p.shiftChest({.066*search,-.083*lower,-.145*lower+.082*find});
        p.head=p.head+V3{.112*search,-.106*lower,-.214*lower+.16*find-.087*nod};
        p.face=p.face+V3{11*lower-11*find+7*nod,9*search,18*search+7*sign*nod};
        p.gaze=p.gaze+V3{.88*search,-.73*lower+.47*find,.8*weight};
        p.squeeze+=.039*lower-.031*find;
        close(.81*nod);
        mouth(.261*find);
        reach(ForeRight,up,{-.49+.083*search,-.955,.738-.182*lower+.096*find},-48,-24);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            p.ears[i]=p.ears[i]+V3{13*s*search-16*find,14*s*find,-13*search};
        }
        tail(-16*search,11*find,1.91);
    }

    void moon() {
        const double tend=beat(t,.029,.154,.799,.965);
        const double down=clap(t);
        const double pop=arc(t,.698,.797,.89);
        const double rejoin=arc(t,.814,.902,.987);
        const double side=sign*std::sin(tau*2.41*t)*tend;
        p.shiftHip({.036*side,-.081*tend,-.094*tend});
        p.shiftChest({.066*side,-.017*tend,.057*tend-.079*down});
        p.head=p.head+V3{.1*side,.063*tend-.084*down,.025*tend-.134*down+.133*pop-.086*rejoin};
        p.face=p.face+V3{8*tend+8*down-23*pop+7*rejoin,9*side,10*side};
        p.gaze=p.gaze+V3{.39*side,-.7*tend+1.41*pop,.73*tend};
        p.squeeze+=.063*down-.041*pop;
        close(.563*down+.928*rejoin);
        mouth(.036*down+.432*pop);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double up=lift(kind,t,true);
            reach(i,up,{s*(.246+.107*pop),-.94-.061*down,.782-.282*down+.094*pop},-51+46*down,9*s);
            p.ears[i]=p.ears[i]+V3{-11*down-23*pop,s*(7*down+18*pop),-13*side};
        }
        tail(-9*side,14*tend,3.06);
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
    // Let the act place the pads during its contacts. Otherwise the
    // desktop foot locks can pull a clap or landing back into the floor.
    if (kind>=SCFlourishScholar && kind<SCFlourishCount) return 15u;
    if (kind==SCFlourishCheer || kind==SCFlourishDisco || kind==SCFlourishTwist) return 15u;
    if (kind==SCFlourishDiver || kind==SCFlourishSpa) return 3u;
    const bool first = meme_detail::lift(kind, phase, true) > 0;
    const bool other = meme_detail::lift(kind, phase, false) > 0;
    const unsigned leading = side < 0 ? 2u : 1u;
    if (kind == SCFlourishSleuth)
        return first ? 1u << ForeRight : 0u;
    if (kind == SCFlourishToast && !first) {
        const bool a = meme_detail::tuck(phase, true) > 0;
        const bool b = meme_detail::tuck(phase, false) > 0;
        return (a ? leading : 0u) | (b ? (3u ^ leading) : 0u);
    }
    if (kind == SCFlourishGnarp || kind == SCFlourishGeeble || kind == SCFlourishToast ||
        kind == SCFlourishDive || kind == SCFlourishMagic)
        return first ? 15u : 0u;
    return (first ? leading : 0u) | (other ? (3u ^ leading) : 0u);
}

inline void memeAct(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side) || !memeSeconds(kind) ||
        memeSpecies(kind) != int(m.species))
        return;
    if (const int act=encore(kind)) {
        roamAct(p,m,act,phase,side);
        return;
    }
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
    case SCFlourishBongo: act.drums(); break;
    case SCFlourishHuh: act.huh(); break;
    case SCFlourishSip: act.sip(); break;
    case SCFlourishBonk: act.bonk(); break;
    case SCFlourishSong: act.song(); break;
    case SCFlourishDive: act.dive(); break;
    case SCFlourishPhone: act.phone(); break;
    case SCFlourishLeaves: act.leaves(); break;
    case SCFlourishStack: act.stack(); break;
    case SCFlourishCarrot: act.crunch(); break;
    case SCFlourishMagic: act.magic(); break;
    case SCFlourishMoon: act.moon(); break;
    case SCFlourishBamboo: act.buffet(); break;
    case SCFlourishBee: act.fierce(); break;
    case SCFlourishSushi: act.sushi(); break;
    case SCFlourishLantern: act.lantern(); break;
    case SCFlourishBin: act.bin(); break;
    case SCFlourishCookie: act.heist(); break;
    case SCFlourishSplash: act.suds(); break;
    case SCFlourishSleuth: act.sleuth(); break;
    }
    act.finish();
}
} // namespace shadow
