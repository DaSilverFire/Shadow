#pragma once
#include "Model.hpp"

// Small, interruptible accents over the sampled idle. Nothing here owns
// a clock or changes the cursor anchor, and the gait remains untouched.
namespace shadow::idle_act {

inline double duration(const SCModel &m) {
    switch (m.species) {
    case SCSpeciesCat:
        return 2.36;
    case SCSpeciesDog:
        return 2.17;
    case SCSpeciesFox:
        return 2.04;
    case SCSpeciesRabbit:
        return 1.89;
    case SCSpeciesRedPanda:
        return 2.71;
    case SCSpeciesRaccoon:
        return 2.28;
    case SCSpeciesOtter:
        return 2.29;
    case SCSpeciesFerret:
        return 2.12;
    case SCSpeciesSquirrel:
        return 1.98;
    case SCSpeciesSkunk:
        return 2.47;
    case SCSpeciesHamster:
        return 1.83;
    case SCSpeciesGuineaPig:
        return 2.13;
    case SCSpeciesWolf:
        return 2.53;
    case SCSpeciesBear:
        return 2.85;
    default:
        return 0.;
    }
}

namespace beats {
using detail::eased;
inline double hold(double t, double a, double b, double c, double d) {
    return eased(a, b, t) * (1 - eased(c, d, t));
}
inline double arc(double t, double a, double b, double c) {
    return hold(t, a, b, b, c);
}

inline double raised(SCSpecies species, double t) {
    switch (species) {
    case SCSpeciesCat:
        return hold(t, .221, .364, .546, .724);
    case SCSpeciesRaccoon:
        return hold(t, .166, .385, .593, .787);
    case SCSpeciesBear:
        return hold(t, .238, .443, .536, .693);
    default:
        return 0.;
    }
}

struct Accent {
    Pose &p;
    const SCModel &m;
    const double t, s;
    const int lead, other;

    void look(double x, double y, double interest) {
        p.gaze.x = std::clamp(p.gaze.x + x, -1., 1.);
        p.gaze.y = std::clamp(p.gaze.y + y, -1., 1.);
        p.gaze.z += (1 - p.gaze.z) * interest;
    }
    void close(double u) {
        for (double &lid : p.blink)
            lid += (1 - lid) * u;
    }
    // Preserve the exact live length of every link, including the short
    // tails. The tip trails the base rather than changing direction at once.
    void tail(double bend, double reply, double lift = 0.) {
        V3 from{}, point{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const double swing = s * (bend + (reply - bend) * u);
            const V3 old = p.tail[j];
            const double roll = m.species == SCSpeciesRedPanda ? 0. : .68 * swing;
            const auto q = matrix(turnBy(lift * u, roll, -.78 * swing));
            point = point + q * (old - from);
            from = old;
            p.tail[j] = point;
        }
    }
    // Toes leave vertically, move only when clear, then settle exactly
    // over the original footprint. Fold the elbow as the wrist comes up.
    void paw(double width, double forward, double high, double angle) {
        const double lift = raised(m.species, t);
        if (lift <= 0.)
            return;
        const double clear = eased(.17, .96, lift);
        p.shiftPaw(lead, {s * width * clear, -forward * clear, high * lift});
        auto &arm = p.legs[lead];
        arm.toe = arm.toe + V3{angle, s * 16, s * 12} * clear;
        const auto line = arm.paw - arm.root;
        const double d = std::max(.01, length(line));
        const auto axis = line * (1 / d);
        const double upper = m.rig.length[m.rig.arm[lead]];
        const double lower = m.rig.length[m.rig.forearm[lead]];
        const double along = (upper * upper - lower * lower + d * d) / (2 * d);
        const double bend = std::sqrt(std::max(.004, upper * upper - along * along));
        const V3 pole{.34 * s, .78, -.36};
        const auto out = pole - axis * dot(axis, pole);
        const auto elbow = arm.root + axis * along + out * (bend / std::max(.001, length(out)));
        arm.bend = arm.bend + (elbow - arm.bend) * eased(0, .73, lift);
    }

    // The pupils lead the head, a curled toe considers a slow-moving
    // speck, and a second flick of the tail tip closes the thought.
    void cat() {
        const double focus = hold(t, .012, .156, .449, .672);
        const double see = hold(t, .093, .32, .481, .731);
        const double lean = hold(t, .131, .338, .581, .823);
        const double curl = arc(t, .314, .467, .643);
        const double lift = arc(t, .529, .711, .913);
        const double after = arc(t, .715, .836, .984);
        p.shiftHip({-.028 * s * lean, .009 * lean, -.021 * lean});
        p.shiftChest({-.061 * s * lean, -.026 * lean, -.036 * curl});
        p.head = p.head + V3{s * (.072 * see - .063 * lift), -.063 * see, -.083 * curl + .046 * lift};
        p.face = p.face + V3{7 * curl - 6 * lift, s * (13 * see - 8 * lift), s * (12 * see - 9 * lift)};
        p.ears[lead].z += 19 * s * focus;
        p.ears[other].x -= 14 * after;
        look(s * (.769 * focus - .591 * lift), -.433 * curl + .413 * lift, .751 * focus);
        close(.94 * arc(t, .673, .754, .827));
        paw(.183, .167, .246, -63 + 46 * curl);
        tail(3 * see, 21 * curl - 14 * lift + 12 * after);
    }

    // A quiet question. One ear catches up late on floppy-eared dogs.
    void dog() {
        const double listen = hold(t, .024, .186, .381, .611);
        const double first = arc(t, .105, .348, .584);
        const double second = arc(t, .431, .652, .916);
        const double wag = arc(t, .512, .729, .939);
        const double follow = arc(t, .248, .462, .688);
        const double turn = s * (first - .72 * second);
        const double flop = 1 - 1.73 * m.earDrop;
        p.shiftChest({.042 * turn, -.027 * listen, .016 * listen});
        p.head = p.head + V3{.114 * turn, -.056 * listen, .043 * first - .03 * second};
        p.face = p.face + V3{-6 * first + 4 * second, 21 * turn, -9 * turn};
        p.ears[lead].y += s * flop * (16 * listen - 11 * follow);
        p.ears[other].x += flop * (14 * follow - 11 * second);
        p.jaw = p.jaw * (1 - .792 * first);
        p.jaw += (1 - p.jaw) * .31 * second;
        look(s * (.63 * listen - .41 * second), .49 * first, .736 * listen);
        close(.781 * arc(t, .74, .81, .903));
        tail(9 * first - 14 * second + 11 * wag, 12 * follow - 12 * wag);
    }

    // A breeze turns the nose first. The ears flatten into it in turn.
    void fox() {
        const double wind = hold(t, .07, .306, .559, .893);
        const double sniff = arc(t, .176, .305, .407) + .72 * arc(t, .405, .517, .619);
        const double nearEar = arc(t, .021, .225, .461);
        const double farEar = arc(t, .274, .469, .697);
        const double turn = arc(t, .487, .687, .943);
        p.shiftChest({.028 * s * wind, -.036 * wind, .017 * wind});
        p.head = p.head + V3{.118 * s * turn, -.059 * wind, .063 * wind + .032 * sniff};
        p.face = p.face + V3{-12 * wind - 4 * sniff, 7 * s * turn, s * (18 * turn - 8 * nearEar)};
        p.ears[lead] = p.ears[lead] + V3{-19 * nearEar, 13 * s * nearEar, 17 * s * wind};
        p.ears[other] = p.ears[other] + V3{-16 * farEar, -9 * s * farEar, -18 * s * turn};
        look(.673 * s * turn, .456 * wind, .546 * sniff);
        close(.948 * arc(t, .198, .33, .44));
        tail(-7 * nearEar, 11 * farEar, 6 * turn);
    }

    // Listen first on the left, then on the right. A lop's free end
    // swings away from the cheek before settling under gravity.
    void rabbit() {
        const double tap = arc(t, .018, .152, .331);
        const double high = hold(t, .095, .275, .51, .784);
        const double echo = arc(t, .314, .514, .761);
        const double rest = arc(t, .587, .737, .971);
        const double bob = arc(t, .424, .503, .568) + arc(t, .574, .643, .717);
        const double tilt = s * (tap - echo + .49 * rest);
        const double loose = m.earDrop;
        p.shiftChest({.018 * tilt, 0, .018 * high});
        p.head = p.head + V3{.053 * tilt, -.042 * bob, .049 * high - .031 * rest};
        p.face = p.face + V3{-4 * high + 3 * bob, 9 * tilt, 11 * tilt};
        p.ears[lead] =
            p.ears[lead] + V3{(-33 + 57 * loose) * tap, s * (24 - 54 * loose) * high, 12 * s * rest};
        p.ears[other] =
            p.ears[other] + V3{(-26 + 46 * loose) * echo, -s * (21 - 46 * loose) * echo, 14 * s * rest};
        p.jaw = std::max(p.jaw, .036 * bob);
        look(.61 * tilt, .32 * high, .53 * high);
        close(.919 * arc(t, .681, .768, .856));
    }
    void panda() {
        const double lean = arc(t, .027, .329, .613);
        const double sway = arc(t, .396, .619, .917);
        const double tuck = arc(t, .205, .487, .802);
        const double trail = arc(t, .489, .744, .986);
        const double weight = s * (lean - .742 * sway);
        p.shiftHip({.077 * weight, -.021 * tuck, -.046 * tuck});
        p.shiftChest({.051 * weight, -.029 * tuck, -.047 * tuck});
        p.head = p.head + V3{.096 * weight, -.036 * tuck, -.103 * tuck + .043 * trail};
        p.bodyTwist += 6 * weight;
        p.face = p.face + V3{9 * tuck - 5 * trail, 12 * weight, -11 * weight};
        p.ears[lead].y += 14 * s * tuck;
        p.ears[other].x -= 12 * trail;
        look(-.538 * weight, -.629 * tuck, .424 * trail);
        close(hold(t, .29, .435, .527, .703));
        p.tailRoot.z += .034 * tuck;
        tail(-12 * lean + 9 * sway, -18 * tuck + 12 * trail, 3 * tuck);
    }

    void raccoon() {
        const double up = hold(t, .068, .306, .631, .884);
        const double check = arc(t, .205, .414, .731);
        const double roll = arc(t, .397, .537, .71);
        const double lookUp = arc(t, .638, .751, .972);
        const double sight = s * (check - .743 * lookUp);
        p.shiftHip({-.038 * s * up, .022 * up, -.061 * up});
        p.shiftChest({-.062 * s * up, .025 * up, -.019 * roll});
        p.head = p.head + V3{.062 * sight, -.047 * check, -.092 * roll + .067 * lookUp};
        p.face = p.face + V3{12 * check - 8 * lookUp, -11 * s * roll, 17 * sight};
        p.ears[other].z -= 17 * s * lookUp;
        look(.791 * sight, -.849 * check, .69 * lookUp);
        close(.832 * arc(t, .503, .567, .66));
        paw(.196, .219, .317, -76 - 46 * roll);
        tail(7 * up, -12 * roll, 6 * up);
    }

    // Two soft pulses travel from the ribs to the whiskers.
    void otter() {
        const double rise = hold(t, .074, .264, .643, .892);
        const double dip = arc(t, .021, .122, .242);
        const double a = arc(t, .198, .314, .459), b = arc(t, .389, .526, .678);
        const double settle = arc(t, .568, .765, .944);
        const double whistle = a + .728 * b;
        const double sideways = s * (a - b + .684 * settle);
        p.shiftChest({.026 * sideways, .019 * rise, .027 * rise - .041 * dip});
        p.head =
            p.head + V3{.091 * sideways, -.073 * whistle, .063 * rise + .021 * whistle - .076 * dip};
        p.face = p.face + V3{-14 * rise + 6 * dip + 9 * settle, 13 * sideways, 11 * sideways};
        p.ears[lead].y += 14 * s * a;
        p.ears[other].y -= 13 * s * b;
        p.squeeze += .038 * whistle;
        p.jaw += (1 - p.jaw) * .068 * whistle;
        look(.461 * sideways, .59 * rise, .347 * rise);
        close(.925 * arc(t, .29, .46, .599));
        tail(-4 * rise, 7 * settle, 6 * rise);
    }

    void ferret() {
        const double head = arc(t, .027, .208, .393);
        const double back = arc(t, .108, .311, .569);
        const double rise = hold(t, .226, .444, .568, .836);
        const double glance = arc(t, .331, .542, .749);
        const double settle = arc(t, .608, .779, .937);
        p.shiftHip({-.038 * s * back, .027 * rise, -.049 * back});
        p.shiftChest({.061 * s * glance, .058 * rise, .061 * rise - .042 * head});
        p.back.z += .047 * back - .026 * glance;
        p.head = p.head + V3{.139 * s * glance, .104 * rise - .079 * head,
                             .161 * rise - .12 * head - .052 * settle};
        p.face = p.face + V3{7 * head - 9 * rise, s * (11 * glance - 7 * settle), 26 * s * glance};
        p.ears[lead].z += s * (19 * rise - 12 * settle);
        p.ears[other].x -= 13 * head;
        look(s * (.919 * rise - .564 * settle), .501 * rise - .393 * head, .867 * rise);
        close(.947 * arc(t, .69, .761, .841));
        tail(7 * head - 6 * rise, 11 * back - 8 * settle, 6 * rise);
    }

    void squirrel() {
        const double alert = hold(t, .045, .19, .434, .688);
        const double freeze = hold(t, .169, .273, .427, .593);
        const double tip = arc(t, .147, .316, .463);
        const double reply = arc(t, .453, .619, .803);
        const double check = arc(t, .546, .733, .963);
        p.shiftHip({-.029 * s * alert, .023 * alert, -.038 * alert});
        p.shiftChest({.047 * s * alert, .034 * alert, .028 * alert});
        p.head = p.head + V3{.098 * s * (alert - check), .042 * freeze, .061 * alert - .079 * check};
        p.face = p.face +
                 V3{-7 * alert + 8 * check, s * (8 * alert - 11 * check), s * (19 * alert - 14 * check)};
        p.ears[lead].z += 24 * s * alert;
        p.ears[other].y -= 14 * s * reply;
        look(.909 * s * (alert - check), .321 * freeze - .538 * check, .921 * freeze);
        close(.818 * arc(t, .469, .532, .604));
        tail(6 * tip - 7 * reply, 18 * tip - 14 * check, 4 * tip);
    }

    // The shoulders stay quiet while the plume draws the eye round.
    void skunk() {
        const double swish = arc(t, .009, .281, .559);
        const double behind = hold(t, .182, .413, .562, .851);
        const double nose = arc(t, .383, .538, .686);
        const double late = arc(t, .619, .81, .983);
        p.shiftHip({-.043 * s * swish, .021 * swish, .012 * behind});
        p.shiftChest({.042 * s * behind, .017 * behind, -.035 * nose});
        p.head = p.head + V3{.126 * s * behind, .101 * behind, -.071 * nose + .028 * late};
        p.face = p.face + V3{6 * nose, s * (7 * behind - 12 * late), s * (28 * behind - 6 * late)};
        p.bodyTwist += 6 * s * behind;
        p.ears[lead].z += 18 * s * swish;
        p.ears[other].y -= 13 * s * late;
        look(.89 * s * (behind - .61 * late), .416 * swish, .573 * swish);
        close(.909 * arc(t, .57, .644, .737));
        tail(11 * swish - 7 * late, 18 * behind - 11 * late);
    }

    void hamster() {
        const double settle = hold(t, .023, .196, .625, .846);
        const double cheek = arc(t, .237, .501, .748);
        const double peek = arc(t, .59, .774, .957);
        const double crunch =
            arc(t, .109, .189, .262) + arc(t, .256, .342, .442) + .8 * arc(t, .441, .518, .597);
        const double swallow = arc(t, .49, .623, .78);
        p.shiftChest({-.013 * s * settle, .011 * settle, -.029 * settle + .016 * crunch});
        p.head = p.head + V3{s * (.051 * cheek - .062 * peek), -.031 * crunch,
                             -.069 * settle + .038 * crunch + .053 * peek};
        p.face = p.face +
                 V3{5 * settle - 8 * swallow, s * (8 * cheek - 11 * peek), s * (8 * cheek - 15 * peek)};
        p.squeeze += .063 * cheek + .024 * crunch;
        p.jaw += (1 - p.jaw) * .206 * crunch;
        p.ears[lead].x += 11 * crunch;
        p.ears[other].z -= 16 * s * peek;
        look(-.681 * s * peek, -.619 * settle, .795 * peek);
        close(.91 * swallow);
    }

    void guinea() {
        const double dip = hold(t, .052, .288, .533, .833);
        const double side = s * (arc(t, .052, .258, .487) - arc(t, .324, .548, .806));
        const double sniff =
            arc(t, .197, .28, .344) + .87 * arc(t, .347, .419, .485) + .63 * arc(t, .47, .573, .669);
        const double up = arc(t, .641, .796, .956);
        p.shiftHip({-.028 * side, -.015 * dip, -.011 * dip});
        p.shiftChest({.039 * side, -.052 * dip, -.042 * dip});
        p.head =
            p.head + V3{.12 * side, -.107 * dip - .046 * sniff, -.125 * dip - .026 * sniff + .052 * up};
        p.face = p.face + V3{7 * dip + 3 * sniff - 7 * up, 8 * side, 14 * side};
        p.ears[lead].y += s * 13 * up;
        p.ears[other].x -= 11 * sniff;
        p.jaw += (1 - p.jaw) * .043 * sniff;
        look(.535 * side, -.68 * dip, .651 * up);
        close(.81 * arc(t, .604, .703, .794));
    }

    void wolf() {
        const double still = hold(t, .089, .294, .486, .748);
        const double wind = arc(t, .011, .136, .326);
        const double echo = arc(t, .236, .44, .628);
        const double lookUp = arc(t, .453, .637, .886);
        const double last = arc(t, .677, .796, .963);
        const double turn = s * (still - .467 * last);
        p.shiftHip({-.017 * turn, 0, -.019 * still});
        p.shiftChest({.028 * turn, .016 * still, .017 * lookUp});
        p.head = p.head + V3{.111 * turn, .082 * still, .036 * still + .066 * lookUp - .027 * last};
        p.face = p.face + V3{-4 * wind - 12 * lookUp, 6 * turn, 27 * turn};
        p.ears[lead] = p.ears[lead] + V3{-13 * wind, 9 * s * still, 21 * s * wind};
        p.ears[other] = p.ears[other] + V3{-11 * echo, -7 * s * still, 19 * s * echo};
        p.jaw *= 1 - .96 * still;
        look(s * (.679 * wind + .572 * still - .471 * last), .64 * lookUp, .797 * still);
        close(.825 * arc(t, .697, .782, .864));
        tail(-4 * still, 9 * last, 5 * lookUp);
    }

    void bear() {
        const double drowse = hold(t, .043, .305, .552, .837);
        const double rock = arc(t, .171, .424, .73);
        const double heavy = arc(t, .27, .526, .752);
        const double check = arc(t, .598, .756, .965);
        const double lean = s * (rock - .48 * check);
        p.shiftHip({-.047 * lean, -.018 * rock, -.055 * drowse});
        p.shiftChest({-.073 * lean, -.031 * rock, -.063 * rock});
        p.head = p.head + V3{-.106 * lean, -.071 * rock, -.137 * heavy + .056 * check};
        p.face = p.face + V3{12 * heavy - 6 * check, -10 * lean, 8 * s * check};
        p.bodyTwist -= 5 * lean;
        p.squeeze += .047 * heavy;
        p.ears[lead].x -= 16 * drowse;
        p.ears[other].y -= 14 * s * check;
        look(.497 * s * check, -.443 * drowse, .539 * check);
        close(.976 * hold(t, .193, .371, .522, .699));
        paw(.179, .16, .196, 21 - 52 * heavy);
    }
};
} // namespace beats

inline unsigned lifted(const SCModel &m, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side) || beats::raised(m.species, phase) <= 0)
        return 0;
    return side < 0 ? 2u : 1u;
}

inline void play(Pose &p, const SCModel &m, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side))
        return;
    const int lead = side < 0 ? 1 : 0;
    const double w = beats::hold(phase, 0, .254, .692, 1.);
    if (!duration(m))
        return;
    // A new point of interest dampens the previous idle's glance.
    // The chest keeps its original breath throughout.
    p.gaze = p.gaze * (1 - .764 * w);
    p.face = p.face * (1 - .569 * w);
    p.head = p.head + (m.standing.head - p.head) * (.57 * w);
    beats::Accent accent{p, m, phase, side < 0 ? -1. : 1., lead, 1 - lead};
    switch (m.species) {
    case SCSpeciesCat:
        accent.cat();
        break;
    case SCSpeciesDog:
        accent.dog();
        break;
    case SCSpeciesFox:
        accent.fox();
        break;
    case SCSpeciesRabbit:
        accent.rabbit();
        break;
    case SCSpeciesRedPanda:
        accent.panda();
        break;
    case SCSpeciesRaccoon:
        accent.raccoon();
        break;
    case SCSpeciesOtter:
        accent.otter();
        break;
    case SCSpeciesFerret:
        accent.ferret();
        break;
    case SCSpeciesSquirrel:
        accent.squirrel();
        break;
    case SCSpeciesSkunk:
        accent.skunk();
        break;
    case SCSpeciesHamster:
        accent.hamster();
        break;
    case SCSpeciesGuineaPig:
        accent.guinea();
        break;
    case SCSpeciesWolf:
        accent.wolf();
        break;
    case SCSpeciesBear:
        accent.bear();
        break;
    default:
        break;
    }
}
} // namespace shadow::idle_act
