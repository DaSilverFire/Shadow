#pragma once
// Short, self-contained performances for a resting pet on a spare display.
// IDs here belong to roaming, independently of clip and wearable IDs.
#include "WildGreetings.hpp"
#include "RoamEnsemble.hpp"

namespace shadow {
namespace roam_act_detail {
struct Entry {
    int species;
    double seconds;
    const char *name;
};

inline constexpr Entry acts[] = {
    {-1, 0, ""},
    {SCSpeciesCat, 1.88, "Crab Jump"},
    {SCSpeciesCat, 2.34, "Biscuit Blitz"},
    {SCSpeciesCat, 2.42, "Buffering"},
    {SCSpeciesCat, 2.58, "Liquid Cat"},
    {SCSpeciesDog, 2.24, "Who, Me?"},
    {SCSpeciesDog, 2.16, "Dinner Dance"},
    {SCSpeciesDog, 2.46, "Tail Trouble"},
    {SCSpeciesDog, 2.51, "Fake Throw"},
    {SCSpeciesFox, 2.28, "Signal Found"},
    {SCSpeciesFox, 2.56, "Sneak Mode"},
    {SCSpeciesRabbit, 2.18, "Drumroll"},
    {SCSpeciesRabbit, 2.10, "Spring Loaded"},
    {SCSpeciesRedPanda, 2.62, "Peekaboo"},
    {SCSpeciesRedPanda, 2.72, "Slow Clap"},
    {SCSpeciesRaccoon, 2.48, "Mine Now"},
    {SCSpeciesRaccoon, 2.66, "Master Plan"},
    {SCSpeciesCat, 2.80, "Happy Claps"},
    {SCSpeciesCat, 2.45, "Invisible Wall"},
    {SCSpeciesDog, 2.65, "Power Howl"},
    {SCSpeciesDog, 2.12, "Turbo Shake"},
    {SCSpeciesFox, 2.50, "Fox Giggles"},
    {SCSpeciesRabbit, 2.42, "Ear Party"},
    {SCSpeciesRedPanda, 2.34, "Tiny Giant"},
    {SCSpeciesRaccoon, 2.78, "Air Guitar"},
    {SCSpeciesOtter, 2.68, "Pebble Toss"},
    {SCSpeciesOtter, 2.54, "Spa Day"},
    {SCSpeciesFerret, 2.52, "War Dance"},
    {SCSpeciesFerret, 2.60, "Pretzel Mode"},
    {SCSpeciesCat, 2.70, "Gravity Check"},
    {SCSpeciesCat, 2.18, "Wet Paw"},
    {SCSpeciesDog, 2.46, "Scratch Spot"},
    {SCSpeciesDog, 2.50, "Chin Please"},
    {SCSpeciesFox, 2.64, "Brush Blanket"},
    {SCSpeciesFox, 2.44, "Fox Trot"},
    {SCSpeciesRabbit, 2.74, "Bunny Flop"},
    {SCSpeciesRabbit, 2.31, "Whisker Wash"},
    {SCSpeciesRedPanda, 2.88, "Tightrope"},
    {SCSpeciesRedPanda, 2.52, "Paw Fan"},
    {SCSpeciesRaccoon, 2.61, "Night Vision"},
    {SCSpeciesRaccoon, 2.64, "Sleight of Paw"},
    {SCSpeciesOtter, 2.96, "Back Float"},
    {SCSpeciesOtter, 2.25, "Splash Zone"},
    {SCSpeciesFerret, 2.57, "Limbo"},
    {SCSpeciesFerret, 2.54, "Sleep Switch"},
    {SCSpeciesSquirrel, 2.44, "Acorn Count"},
    {SCSpeciesSquirrel, 2.51, "Flag Tail"},
    {SCSpeciesSkunk, 2.41, "Warning Stomp"},
    {SCSpeciesSkunk, 2.75, "Plume Parade"},
    {SCSpeciesHamster, 2.56, "Pocket Picnic"},
    {SCSpeciesHamster, 2.34, "Wheel Sprint"},
    {SCSpeciesGuineaPig, 2.45, "Popcorn"},
    {SCSpeciesGuineaPig, 2.52, "Wheek Parade"},
    {SCSpeciesWolf, 2.96, "Moon Call"},
    {SCSpeciesWolf, 2.66, "Trail Scout"},
    {SCSpeciesBear, 2.79, "Honey Dip"},
    {SCSpeciesBear, 2.84, "Big Hug"},
};
} // namespace roam_act_detail

inline int roamActCount() {
    return int(sizeof(roam_act_detail::acts) / sizeof(roam_act_detail::Entry)) - 1;
}

namespace roam_act_detail {
inline const Entry &entry(int k) {
    return acts[k > 0 && k <= roamActCount() ? k : 0];
}

using detail::eased;
using wild_detail::arc;
using wild_detail::closeEyes;
using wild_detail::hold;
using wild_detail::swing;
using wild_detail::twitch;

// The standing reactions already have wrist arcs, shoulder travel and
// hock and ear fitting. Reuse that solver after the new acting is complete.
struct Take : wild_greeting::Greeting {
    // Lead with the base, let the tip reply later. Keep both the original
    // curl and each live link length even on the shorter tails.
    void tail(double lean, double wag, double frequency, double lift = 0) {
        V3 original{}, neutral{}, to{};
        const double count = std::max(1, m.tailLength);
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / count);
            const double delay = u * (m.dog ? .237 : .352);
            const double bend = (lean + wag * swing(t * frequency - delay)) * (.42 + .58 * u);
            const auto was = p.tail[j], rest = m.standing.tail[j];
            const auto live = was - original;
            const auto link = live + (rest - neutral - live) * (.61 * weight);
            const auto rot = matrix(turnBy(lift * (.51 + .49 * u), .68 * bend, -.72 * bend));
            to = to + rot * link * (length(live) / std::max(.001, length(link)));
            original = was;
            neutral = rest;
            p.tail[j] = to;
        }
    }

    // An airborne body has an apex and a definite point of contact.
    // Round just the first and last few milliseconds to avoid a hard
    // break in velocity as the weight goes back through the legs.
    static double flight(double at, double leave, double high, double down) {
        if (at <= leave || at >= down)
            return 0.;
        const double q = (at - high) / (at < high ? high - leave : down - high);
        const double height = 1. - q * q;
        return height * eased(0, .18, height);
    }

    // During the first and last part of a step the pads travel vertically.
    // Only roll a wrist or sweep forward once the foot has cleared the floor.
    void footprints(const Pose &idle) {
        for (int i = 0; i < 4; ++i) {
            auto &leg = p.legs[i];
            const auto &base = idle.legs[i];
            const double lift = leg.paw.z - base.paw.z + (p.offset.z - idle.offset.z);
            if (lift <= 0 || lift >= .122)
                continue;
            const double free = eased(.022, .122, lift);
            const V3 d = base.paw - leg.paw;
            p.shiftPaw(i, {d.x * (1 - free), d.y * (1 - free), 0});
            leg.toe = base.toe + (leg.toe - base.toe) * free;
        }
    }

    void finishPose() {
        const auto line = p.head - p.chest;
        const double d = length(line);
        if (d > .694) {
            const double extra = d - .694;
            const auto give = line * (weight * (extra - .053 * std::tanh(extra / .053)) / d);
            p.shiftChest(give * .45);
            p.head = p.head - give * .55;
        }
        finish();
    }

    // Look, recoil, then leave the floor with all four feet. The paws
    // move sideways only in flight and return to their exact footprints.
    void crabJump() {
        const double shock = hold(t, .031, .145, .396, .56);
        const double wind = arc(t, .132, .238, .317);
        const double air = flight(t, .259, .37, .475);
        const double tuck = arc(t, .268, .344, .459);
        const double stretch = arc(t, .354, .428, .473);
        const double flinch = arc(t, .038, .114, .191);
        const double answer = arc(t, .752, .834, .974);
        const double hit = arc(t, .423, .495, .623);
        const double check = arc(t, .548, .69, .875);
        const double twitch = arc(t, .692, .753, .886);
        const double sway = sign * (.304 * air + .078 * tuck - .123 * wind + .083 * hit);
        p.offset.z += .183 * air;
        p.tailRoot.z -= .144 * air;
        p.tailRoot.y -= .043 * air;
        p.shiftHip({sway, -.059 * shock, .134 * air - .148 * wind - .103 * hit});
        p.shiftChest({sway - .057 * sign * stretch, .048 * shock,
                      .099 * air - .216 * wind - .186 * hit + .059 * flinch});
        p.head = p.head + V3{sway - sign * (.146 * check + .074 * stretch - .098 * answer), .079 * shock,
                             .066 * shock - .264 * wind - .225 * hit - .081 * check + .085 * flinch +
                                 .062 * answer};
        p.back.z += .191 * shock + .067 * air;
        p.face = p.face + V3{14 * hit - 8 * shock - 7 * answer,
                             -sign * (22 * tuck - 16 * check + 11 * answer),
                             -sign * (21 * shock + 32 * check)};
        p.gaze = p.gaze + V3{-sign * (.94 * hold(t, .013, .085, .502, .624) + .69 * check), .47 * shock,
                             .946 * shock};
        p.bodyTwist += sign * (17 * tuck - 9 * stretch);
        p.haunchTwist -= 15 * sign * air;
        p.squeeze += .069 * hit - .039 * air;
        closeEyes(p, .93 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double lead = i == hand ? 1. : 0.;
            const double fan = lead ? tuck : stretch;
            p.shiftPaw(i, {(.345 * sign + .164 * s) * air + .087 * s * fan, -.163 * air - .074 * stretch,
                           .102 * air + (.113 + .077 * lead) * tuck});
            p.shiftPaw(i + 2, {(.33 * sign + .121 * s) * air, .124 * air + .084 * stretch,
                               (.211 - .054 * lead) * air + .03 * stretch});
            p.legs[i].toe.x -= 49 * tuck - 17 * stretch;
            p.legs[i + 2].toe.x += 18 * air;
            p.ears[i] = p.ears[i] + V3{-21 * shock + 13 * hit - 17 * fan, s * (25 * shock - 18 * twitch),
                                       -17 * s * check + sign * 13 * answer};
        }
        tail(sign * (-22 * flinch - 26 * tuck + 14 * hit - 13 * check), 12 * check, 3.2, -9 * air);
    }

    // Six alternating presses, each with a slightly different weight.
    // One hand always supports the chest until the final two-paw tap.
    void biscuits() {
        const double ready = hold(t, .019, .149, .825, .982);
        const double plant = arc(t, .751, .799, .884);
        const double proud = arc(t, .791, .897, .994);
        const double crouch = arc(t, .008, .097, .213);
        const double scales[] = {.86, .98, .82, 1.03, .94, 1.08};
        double wrist[2]{}, sweep[2]{}, press[2]{}, bounce = 0., sway = 0.;
        for (int j = 0; j < 6; ++j) {
            const int i = j % 2 ? 1 - hand : hand;
            const double u = t - (.20 + .09 * j), reach = scales[j];
            const double lift = arc(u, -.089, -.052, 0.);
            wrist[i] += reach * lift;
            sweep[i] += reach * arc(u, -.076, -.037, 0.);
            press[i] += reach * arc(u, -.029, .006, .057);
            sway += (i ? -1. : 1.) * reach * arc(u, -.031, .019, .086);
            bounce += reach * arc(u, -.007, .023, .068);
        }
        const double lastLift = arc(t, .665, .72, .79);
        const double weightDown = press[0] + press[1] + 1.25 * plant;
        p.shiftHip({-.046 * sway, -.047 * ready, -.181 * ready - .047 * crouch});
        p.shiftChest({.108 * sway, -.097 * ready, -.066 * ready - .079 * weightDown - .063 * crouch});
        p.head =
            p.head + V3{.061 * sway, -.108 * ready,
                        .086 * lastLift - .077 * ready - .057 * bounce - .127 * plant + .154 * proud};
        p.face = p.face + V3{9 * ready + 4 * bounce - 14 * proud + 7 * plant,
                             8 * sway - 13 * sign * proud, -6 * sway + 13 * sign * proud};
        p.bodyTwist += 11 * sway;
        p.back.z += .086 * ready;
        p.squeeze += .046 * weightDown;
        p.gaze.y += -.74 * ready + .63 * proud;
        p.gaze.z += .78 * proud;
        closeEyes(p, .961 * hold(t, .267, .371, .564, .697) + .94 * plant);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., up = wrist[i] + lastLift;
            p.shiftPaw(i, {s * (.202 * up + .049 * lastLift), -.184 * sweep[i] - .248 * lastLift,
                           .304 * up + .102 * lastLift});
            p.legs[i].toe.x -= 34 * up + 14 * lastLift;
            p.legs[i].toe.z += s * 17 * up;
            p.ears[i].y += s * (11 * press[i] + 13 * plant);
            p.ears[i].x -= 13 * arc(t, .754 + .041 * i, .837 + .041 * i, .947 + .03 * i);
        }
        tail(sign * (12 * crouch - 9 * plant + 14 * proud), 12 * ready, 2.26);
    }

    void buffering() {
        const double pause = hold(t, .086, .19, .58, .648);
        const double crane = arc(t, .024, .118, .196);
        const double click = arc(t, .58, .64, .721);
        const double down = arc(t, .635, .719, .839);
        const double stare = hold(t, .08, .182, .663, .933);
        const double dial = arc(t, .221, .283, .37) - arc(t, .383, .458, .539);
        const double reset = arc(t, .707, .81, .946);
        const double scan = arc(t, .348, .407, .459);
        const double tip = arc(t, .259, .297, .386) - arc(t, .424, .49, .568);
        p.shiftHip({-.048 * sign * pause, .059 * pause, -.109 * pause - .054 * down});
        p.shiftChest({sign * (.067 * pause - .073 * click), .033 * pause, .066 * stare - .121 * down});
        p.head = p.head + (m.standing.head - p.head) * pause +
                 V3{sign * (.13 * pause - .117 * click + .069 * reset), -.17 * click + .067 * reset,
                    .128 * pause + .109 * crane - .149 * down + .076 * reset};
        p.face = p.face + V3{-12 * pause + 8 * down, sign * (28 * pause - 21 * click + 14 * reset),
                             -sign * (14 * pause - 16 * click)};
        p.gaze = p.gaze + V3{sign * (.75 * crane - .83 * click + .762 * scan), .72 * pause - .419 * scan,
                             .99 * stare};
        p.jaw += .404 * pause + .112 * click;
        p.ears[hand].z += 29 * sign * dial;
        p.ears[1 - hand].y -= sign * (14 * pause - 7 * click);
        p.squeeze += .071 * down;
        closeEyes(p, arc(t, .69, .75, .808) + .83 * arc(t, .803, .856, .917));
        p.ears[1 - hand].x -= 21 * arc(t, .517, .594, .675);
        p.ears[hand].x -= 19 * reset;
        tail(sign * (19 * pause + 7 * tip - 16 * down), 9 * reset, 3.1);
    }

    // A single soft wave travels from the chin through the ribs to
    // the haunches. Never scale the whole skeleton or drag a pad.
    void liquid() {
        const double chin = arc(t, .027, .23, .468);
        const double ribs = arc(t, .126, .371, .598);
        const double seat = arc(t, .303, .544, .731);
        const double up = arc(t, .578, .769, .937);
        const double flop = arc(t, .723, .865, .977);
        const double roll = sign * (chin - ribs + .77 * seat);
        const double sink = arc(t, .205, .344, .545);
        const double slow = arc(t, .384, .491, .627);
        const double stretch = arc(t, .592, .694, .813);
        const double lag = arc(t, .527, .664, .791);
        const double relax = arc(t, .794, .913, .996);
        p.shiftChest({.139 * roll, -.091 * chin, -.282 * chin - .097 * ribs + .089 * up - .056 * flop});
        p.shiftHip({.136 * sign * (ribs - seat), -.081 * seat,
                    -.257 * seat + .048 * chin + .041 * stretch - .042 * relax});
        p.back = p.back + V3{-.09 * roll, 0, .135 * chin - .139 * ribs + .092 * seat};
        p.head = p.head + V3{.238 * roll + .052 * sign * relax, -.181 * chin + .137 * slow,
                             -.474 * chin - .129 * sink + .159 * up - .103 * flop};
        p.face = p.face + V3{9 * chin - 20 * up + 6 * flop, 25 * roll - 13 * sign * flop,
                             17 * roll - 9 * sign * slow};
        p.bodyTwist += 17 * roll;
        p.haunchTwist -= 11 * roll;
        p.squeeze += .098 * chin + .053 * sink - .071 * stretch + .036 * flop;
        p.gaze.y += .62 * up;
        closeEyes(p, hold(t, .091, .214, .463, .665));
        p.ears[hand].x -= 21 * chin;
        p.ears[1 - hand].x -= 23 * ribs;
        p.ears[hand].z += sign * (24 * slow - 18 * flop);
        p.ears[1 - hand].y += sign * (18 * sink - 17 * lag);
        p.gaze.x += sign * (.658 * stretch - .397 * relax);
        tail(sign * (17 * chin - 23 * sink + 25 * seat - 17 * lag + 11 * relax), 8 * seat, 2.07,
             -8 * up);
    }

    void whoMe() {
        const double suspicion = hold(t, .042, .178, .283, .466);
        const double glance = arc(t, .108, .23, .367);
        const double handUp = hold(t, .247, .439, .577, .808);
        const double tap = arc(t, .343, .461, .551);
        const double smile = hold(t, .506, .671, .774, .933);
        const double cock = arc(t, .064, .168, .309);
        const double wait = arc(t, .349, .427, .597);
        const double reply = arc(t, .552, .684, .821);
        const double settle = arc(t, .739, .831, .946);
        const double think = sign * (suspicion - .85 * smile);
        p.shiftHip({-.071 * sign * handUp, .047 * suspicion, -.119 * handUp});
        p.shiftChest({-.117 * sign * handUp, .055 * suspicion,
                      .048 * smile - .061 * tap - .045 * settle + .067 * wait});
        p.head = p.head + V3{.095 * think - .201 * sign * handUp, -.105 * smile + .056 * wait,
                             .125 * glance + .086 * wait + .113 * smile - .067 * settle};
        p.face =
            p.face + V3{11 * tap - 9 * smile - 6 * cock, -22 * think + sign * (7 * wait - 10 * settle),
                        sign * (-14 * suspicion + 15 * reply)};
        p.gaze = p.gaze + V3{1.02 * sign * suspicion, -.83 * tap, .76 * smile};
        p.blink[1 - hand] += (1 - p.blink[1 - hand]) * .406 * suspicion;
        closeEyes(p, .916 * arc(t, .475, .559, .638));
        p.jaw += .79 * smile + .182 * reply;
        p.ears[hand].z += sign * 24 * glance;
        p.ears[1 - hand].y -= sign * (14 * suspicion + 12 * smile);
        p.ears[hand].x -= 18 * wait - 13 * settle;
        p.ears[1 - hand].z += 15 * sign * reply;
        const double fringe = hold(t, .274, .414, .556, .69) * m.earDrop;
        paw(hand, handUp,
            {sign * (.752 - .139 * tap - .067 * settle + .204 * fringe),
             -.739 + .098 * tap - .149 * reply - .237 * fringe,
             .823 - .052 * tap - .155 * reply - .037 * fringe},
            {39 + 21 * tap - 89 * reply, sign * (28 * reply - 47 * tap), -14 * sign}, .125);
        tail(-12 * think + sign * (9 * wait + 7 * settle), 24 * smile, 4.36, 8 * smile);
    }

    void dance() {
        const double anticipation = arc(t, 0, .106, .194);
        const double jump = flight(t, .70, .781, .857);
        const double tuck = arc(t, .71, .755, .845);
        const double gather = arc(t, .612, .695, .756);
        const double release = arc(t, .871, .931, .994);
        const double land = arc(t, .824, .873, .97);
        double feet[2]{}, hit[2]{}, wind[2]{}, ear[2]{}, nod = 0.;
        for (int j = 0; j < 4; ++j) {
            const int index = j % 2 ? 1 - hand : hand;
            const double when = .24 + .15 * j;
            const double u = t - when;
            const double loud = j == 0 ? .871 : j == 1 ? 1.09 : j == 2 ? .89 : 1.;
            feet[index] += loud * arc(u, -.147, -.082, 0.);
            wind[index] += loud * arc(u, -.13, -.057, 0.);
            hit[index] += loud * arc(u, -.021, .005, .052);
            ear[index] += loud * arc(u, -.073, -.009, .049);
            nod += loud * arc(u, -.016, .027, .087);
        }
        const double steps = feet[0] + feet[1];
        const double strut = feet[0] - feet[1];
        const double impact = hit[0] + hit[1] + 1.26 * land;
        p.offset.z += .163 * jump;
        p.shiftHip(
            {.078 * strut, .046 * jump, .077 * jump - .079 * impact - .052 * steps - .056 * gather});
        p.shiftChest({-.119 * strut, -.073 * steps,
                      .085 * steps + .069 * jump - .083 * impact - .111 * anticipation - .063 * gather});
        p.head = p.head + V3{-.133 * strut, -.071 * steps,
                             (.098 + .02 * m.earDrop) * steps - .061 * impact - .064 * nod +
                                 .132 * jump - .149 * anticipation - .052 * gather + .067 * release};
        p.face = p.face + V3{-8 * steps + 9 * nod + 7 * land, 14 * strut - 11 * sign * release,
                             7 * strut + 9 * sign * jump};
        p.bodyTwist += 12 * strut;
        p.haunchTwist -= 9 * strut;
        p.gaze.z += .76 * weight;
        p.jaw += .46 * weight + .296 * steps + .44 * jump;
        p.squeeze += .054 * impact;
        closeEyes(p, .916 * land + .913 * arc(t, .277, .337, .398));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {s * (.273 * feet[i] + .232 * jump), -.333 * wind[i] - .211 * jump,
                           (.411 - .045 * m.earDrop) * feet[i] + .213 * tuck + .061 * jump});
            p.shiftPaw(i + 2, {s * .104 * jump, .123 * jump, .152 * jump});
            p.legs[i].toe.x -= 44 * feet[i] + 42 * tuck - 12 * wind[i];
            p.legs[i].toe.z += s * 16 * wind[i];
            p.ears[i].y += s * (14 * feet[i] - 11 * hit[i]);
            p.ears[i].x += 13 * land - 17 * tuck - 19 * ear[i];
        }
        tail(12 * strut + 11 * sign * jump, 21 * weight, 3.91, 8 * weight);
    }

    void tailTrouble() {
        const double notice = hold(t, .049, .193, .322, .458);
        const double reach = hold(t, .19, .425, .478, .595);
        const double recoil = arc(t, .478, .602, .728);
        const double check = arc(t, .622, .775, .949);
        const double flash = arc(t, .068, .183, .29);
        const double snap = arc(t, .367, .481, .558);
        const double late = arc(t, .632, .719, .848);
        const double lag = arc(t, .75, .841, .964);
        const double turn = sign * reach;
        const double tiptoe = hold(t, .234, .39, .5, .646);
        p.shiftHip({.087 * turn - .044 * sign * recoil, -.119 * reach, -.088 * recoil - .042 * flash});
        p.shiftChest({.143 * turn, .125 * reach, -.012 * reach + .071 * recoil});
        p.head = p.head + V3{.409 * turn - .184 * sign * recoil, .411 * reach + .071 * snap,
                             -.063 * reach + .169 * recoil - .071 * check + .066 * flash};
        p.face = p.face + V3{6 * reach - 9 * recoil, sign * (13 * notice - 18 * check),
                             sign * (23 * notice + 69 * reach - 18 * recoil + 13 * late)};
        p.gaze = p.gaze +
                 V3{sign * (.862 * notice + .68 * reach - .75 * recoil), -.373 * reach, .93 * recoil};
        p.back.x -= .112 * turn;
        p.bodyTwist += 13 * turn;
        p.haunchTwist -= 9 * turn;
        p.jaw += .65 * reach * (1 - snap) + .39 * recoil + .37 * lag;
        p.ears[hand].z += 24 * sign * notice;
        p.ears[1 - hand].x -= 14 * recoil;
        closeEyes(p, .963 * arc(t, .467, .53, .606));
        p.ears[hand].x -= 22 * snap;
        p.ears[1 - hand].z -= 17 * sign * late;
        paw(hand, tiptoe,
            {sign * (.823 + .081 * snap), -.506 + .195 * snap, .519 - .096 * recoil + .037 * snap},
            {18 + 31 * snap, 19 * sign, 39 * sign}, .091);
        const double tease = arc(t, .102, .323, .524);
        tail(sign * (33 * tease + 21 * reach - 19 * recoil + 12 * lag), 13 * (notice + check), 3.16,
             18 * reach);
    }

    void fakeThrow() {
        const double search = hold(t, .014, .149, .329, .444);
        const double up = arc(t, .143, .312, .465);
        const double chase = arc(t, .249, .404, .542);
        const double catchIt = arc(t, .378, .467, .593);
        const double miss = hold(t, .468, .605, .646, .777);
        const double judged = hold(t, .661, .783, .862, .983);
        const double near = hold(t, .173, .352, .51, .697);
        const double load = arc(t, .042, .131, .254);
        const double brake = arc(t, .433, .532, .677);
        const double sniff = arc(t, .528, .593, .67) + .81 * arc(t, .642, .69, .743);
        const double lean = sign * (.164 * up - .126 * miss);
        p.shiftHip({-.046 * sign * near, .059 * up, -.115 * near - .069 * load + .044 * brake});
        p.shiftChest({.47 * lean - .067 * sign * near, -.19 * chase,
                      .078 * up - .212 * miss - .088 * load + .043 * brake});
        p.head = p.head + V3{lean, -.342 * chase - .141 * miss + .06 * judged,
                             .205 * up - .231 * miss - .044 * catchIt - .081 * load - .051 * sniff +
                                 .061 * judged};
        p.face = p.face + V3{-26 * up + 9 * miss + 5 * sniff, sign * (-13 * up + 22 * judged),
                             sign * (21 * search - 19 * miss + 6 * judged)};
        p.gaze = p.gaze + V3{sign * (.85 * search - .51 * miss), .87 * up - .88 * miss, .89 * judged};
        p.jaw += .955 * hold(t, .214, .351, .383, .448);
        p.blink[hand] += (1 - p.blink[hand]) * .47 * judged;
        closeEyes(p, .98 * catchIt);
        p.ears[hand].x += 13 * search - 22 * miss;
        p.ears[1 - hand].y += sign * (9 * judged - 19 * chase);
        p.ears[hand].z += sign * (14 * brake - 16 * judged);
        p.ears[1 - hand].x -= 18 * arc(t, .499, .568, .686);
        paw(hand, near,
            {sign * (.647 + .121 * chase), -.741 - .279 * chase,
             .592 + .121 * up - .226 * miss - .071 * brake},
            {41 * up - 26 * brake, 16 * sign * up, 17 * sign}, .083);
        tail(sign * (11 * search - 14 * brake + 11 * judged), 21 * search, 4.69, 14 * miss);
    }

    void signal() {
        const double first = arc(t, .027, .16, .304);
        const double echo = arc(t, .217, .321, .449);
        const double lock = hold(t, .341, .473, .625, .79);
        const double ping = arc(t, .553, .659, .742);
        const double answer = arc(t, .705, .795, .894);
        const double aim = arc(t, .011, .095, .197) - arc(t, .179, .267, .403);
        const double hush = arc(t, .301, .417, .563);
        const double release = arc(t, .792, .878, .978);
        const double scan = sign * (first - echo);
        p.shiftHip({-.042 * scan, -.026 * lock, -.087 * hush - .059 * answer});
        p.shiftChest(
            {.093 * scan - .046 * sign * lock, -.089 * lock, .086 * ping - .114 * answer - .062 * hush});
        p.head = p.head + V3{.183 * scan - .064 * sign * lock, -.197 * lock,
                             .176 * ping - .133 * answer - .088 * hush + .046 * release};
        p.face = p.face + V3{-17 * ping + 9 * answer, 15 * scan + sign * (15 * answer - 11 * release),
                             27 * scan + 11 * sign * release};
        p.gaze = p.gaze + V3{sign * .951 * aim, .88 * ping - .34 * hush, .96 * lock};
        p.ears[hand] = p.ears[hand] + V3{8 * first - 21 * echo, sign * (21 * first - 11 * ping),
                                         sign * (26 * first - 14 * lock)};
        p.ears[1 - hand] = p.ears[1 - hand] + V3{-19 * first + 9 * echo, -sign * (24 * echo - 11 * ping),
                                                 -sign * (28 * echo - 14 * lock)};
        p.jaw += .364 * ping;
        closeEyes(p, .98 * arc(t, .681, .739, .815));
        const double u = hold(t, .331, .457, .686, .828);
        paw(hand, u,
            {sign * (.548 + .092 * ping), -.797 - .147 * ping, .538 + .179 * ping - .124 * answer},
            {46 - 67 * ping, 15 * sign, 19 * sign});
        p.ears[hand].y += sign * (16 * aim - 17 * hush + 16 * release);
        p.ears[1 - hand].x -= 19 * arc(t, .623, .719, .807);
        p.ears[hand].x -= 16 * arc(t, .674, .779, .881);
        follow(.391 * lock + .416 * ping, .621 * scan - .306 * sign * hush);
    }

    void sneak() {
        const double lower = hold(t, .042, .192, .548, .723);
        const double reach = hold(t, .17, .36, .544, .787);
        const double caught = arc(t, .535, .643, .746);
        const double shrug = arc(t, .698, .806, .964);
        const double open = hold(t, .554, .631, .726, .889);
        const double set = arc(t, .031, .146, .284);
        const double listen = arc(t, .323, .426, .55);
        const double slip = arc(t, .541, .598, .692);
        const double settle = arc(t, .746, .852, .973);
        p.shiftHip({sign * (.059 * lower + .079 * slip), -.052 * lower,
                    -.106 * lower + .056 * listen - .055 * settle});
        p.shiftChest({-.104 * sign * reach, -.116 * lower,
                      -.232 * lower + .096 * caught + .062 * set - .043 * settle});
        p.head = p.head + V3{sign * (-.146 * reach + .08 * set), -.214 * lower - .034 * listen,
                             -.318 * lower + .194 * caught - .071 * shrug};
        p.face = p.face + V3{6 * lower - 14 * caught, -sign * (11 * lower - 14 * caught),
                             sign * (9 * lower - 26 * open + 12 * settle)};
        p.gaze = p.gaze + V3{sign * (.71 * lower - .821 * open), -.336 * lower, .968 * open};
        p.back.z += .083 * lower;
        p.ears[hand].x -= 21 * lower;
        p.ears[1 - hand].z += 18 * sign * caught;
        p.jaw += .379 * caught;
        p.ears[hand].y += sign * (18 * listen - 17 * slip);
        p.ears[1 - hand].x -= 21 * arc(t, .426, .553, .638) - 12 * shrug;
        closeEyes(p, .952 * shrug);
        paw(hand, reach,
            {sign * (.695 + .084 * slip), -1.09 + .151 * caught + .18 * set,
             .478 + .259 * caught + .083 * set},
            {38 - 58 * caught, sign * (-6 + 21 * slip), 13 * sign}, .142);
        follow(.306 * lower + .65 * caught, .93 * sign * (-lower + .66 * settle));
    }

    void drumroll() {
        const double listen = hold(t, .046, .168, .664, .85);
        const double both = arc(t, .67, .724, .77);
        const double finishBeat = arc(t, .734, .788, .862);
        double leg[2]{}, tap[2]{}, swingFoot[2]{}, answer[2]{}, rock = 0.;
        constexpr double size[] = {.84, 1.02, .918, 1.08, .99};
        for (int i = 0; i < 5; ++i) {
            const int j = i % 2 ? 1 - hand : hand;
            const double strike = .24 + .1 * i;
            const double u = t - strike;
            leg[j] += size[i] * arc(u, -.098, -.051, 0);
            swingFoot[j] += size[i] * arc(u, -.087, -.044, 0);
            tap[j] += size[i] * arc(u, -.027, .008, .057);
            answer[j] += size[i] * arc(u, -.057, .014, .086);
            rock += (j ? -1. : 1.) * arc(u, -.121, -.063, .032);
        }
        const double roll = leg[0] - leg[1];
        const double lift = leg[0] + leg[1] + both;
        const double noise = tap[0] + tap[1] + finishBeat;
        const double cock = arc(t, .047, .121, .195);
        const double question = arc(t, .796, .882, .978);
        p.shiftHip({-.113 * rock, -.054 * lift, .124 * lift - .083 * noise - .084 * cock});
        p.shiftChest({-.062 * roll, -.093 * listen, -.108 * listen - .074 * finishBeat});
        p.head = p.head + V3{-.077 * roll - .046 * rock, -.126 * listen,
                             -.078 * listen - .067 * noise + .114 * both + .091 * question};
        p.face = p.face + V3{7 * noise - 9 * both, 11 * roll + sign * (10 * cock - 14 * question),
                             sign * (-17 * listen + 21 * question)};
        p.haunchTwist += 13 * roll;
        p.gaze = p.gaze + V3{-.49 * sign * listen, .48 * both, .749 * noise};
        p.jaw += twitch(t * 2.18 - .201);
        p.squeeze += .043 * noise;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., up = leg[i] + both;
            p.shiftPaw(i + 2,
                       {s * (.179 * up + .064 * both), -.181 * swingFoot[i] - .214 * both, .324 * up});
            p.legs[i + 2].toe.x -= 23 * up;
            p.ears[i] = p.ears[i] + V3{-21 * leg[i] + 12 * answer[i],
                                       s * (16 * answer[i] + 21 * finishBeat - 12 * question),
                                       7 * rock - 9 * sign * question};
        }
        closeEyes(p, .934 * finishBeat);
        follow(.48 * lift, .79 * roll);
    }

    void spring() {
        const double coil = arc(t, .037, .262, .339);
        const double launch = flight(t, .288, .39, .528);
        const double tuck = arc(t, .29, .349, .448);
        const double kick = arc(t, .332, .429, .51);
        const double stretch = arc(t, .387, .462, .526);
        const double load = arc(t, .076, .154, .231);
        const double look = arc(t, .729, .844, .951);
        const double hit = arc(t, .456, .542, .688);
        const double first = arc(t, .525, .61, .687);
        const double second = arc(t, .62, .713, .792);
        const double still = hold(t, .073, .164, .709, .921);
        p.shiftHip({.056 * sign * launch, -.087 * coil,
                    -.217 * coil + .134 * launch + .062 * kick - .172 * hit});
        p.shiftChest({0, .018 * coil, -.246 * coil + .141 * launch - .064 * stretch - .196 * hit});
        p.offset.z += .292 * launch;
        p.head = p.head + V3{-.047 * sign * launch, .108 * coil,
                             -.337 * coil + .149 * launch - .064 * stretch - .252 * hit + .081 * second +
                                 .043 * look};
        p.face =
            p.face + V3{11 * coil - 13 * launch + 12 * hit, sign * (13 * tuck - 10 * second + 13 * look),
                        sign * (16 * first - 13 * load)};
        p.back.z += .078 * coil - .069 * launch;
        p.squeeze += .091 * coil - .052 * launch + .084 * hit;
        p.gaze = p.gaze + V3{.55 * sign * first, .86 * launch - .51 * hit, .87 * still};
        p.jaw += twitch(2.1 * t - 1.517);
        closeEyes(p, .958 * coil + .953 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., reply = i == hand ? first : second;
            p.shiftPaw(i, {s * (.143 * launch + .054 * stretch), -.08 * launch - .187 * stretch,
                           .138 * launch + .149 * tuck});
            p.shiftPaw(i + 2,
                       {s * .156 * launch, .118 * launch + .116 * kick, .127 * launch + .107 * kick});
            p.legs[i].toe.x += 46 * tuck - 21 * stretch;
            p.legs[i + 2].toe.x += 43 * kick;
            p.ears[i] =
                p.ears[i] + V3{-41 * coil - 36 * launch + 16 * reply - 14 * stretch,
                               s * (19 * coil + 33 * reply + 18 * tuck), s * (11 * hit + 13 * look)};
        }
        follow(.67 * launch, -.72 * sign * hit);
    }

    // Both hands move in front of the cheeks. A single eye can open
    // through the gap without a hand ever piercing the face.
    void peekaboo() {
        const double lift = hold(t, .073, .266, .753, .931);
        const double load = arc(t, .019, .107, .194);
        const double shiver = arc(t, .367, .478, .629);
        const double rebound = arc(t, .713, .801, .914);
        const double hide = hold(t, .132, .273, .627, .717);
        const double first = arc(t, .334, .418, .488);
        const double second = arc(t, .488, .557, .635);
        const double reveal = arc(t, .625, .721, .831);
        const double peek = sign * (first - second);
        const double settle = arc(t, .819, .919, .986);
        p.shiftHip({-.079 * peek, .101 * lift, -.249 * lift - .068 * load - .053 * rebound});
        p.shiftChest(
            {.086 * peek, .451 * lift, .161 * lift + .101 * reveal - .084 * settle - .091 * load});
        p.head = p.head + V3{.081 * peek, .839 * lift,
                             .129 * hide + .266 * reveal - .094 * settle - .106 * load + .053 * rebound};
        p.face = p.face + V3{9 * hide - 12 * reveal + 7 * load, -16 * peek + 11 * sign * rebound,
                             13 * peek - 11 * sign * load};
        p.gaze = p.gaze + V3{.68 * peek, .417 * reveal, .94 * reveal};
        p.jaw += .586 * reveal;
        p.squeeze += .047 * load - .039 * reveal + .058 * rebound;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double peekThrough = i == hand ? first : second;
            const double open = eased(.608, .708, t);
            const double eye = hide * (1 - peekThrough);
            p.blink[i] += (1 - p.blink[i]) * eye;
            const double spread = .552 * open + .249 * peekThrough;
            paw(i, lift,
                {s * (.252 + spread) + .059 * peek, -.791 + .289 * open - .029 * shiver,
                 1.474 + .118 * eye + .037 * reveal - .296 * peekThrough - .24 * rebound},
                {61 - 153 * open, -s * 14 * eye, 19 * s * open}, .289);
            p.ears[i].y += s * (19 * hide - 21 * peekThrough);
            p.ears[i].x += 14 * shiver - 19 * reveal + 11 * rebound;
        }
        follow(.213 * lift + .46 * reveal, .636 * lift - .51 * peek - .396 * sign * rebound);
    }

    void clap() {
        const double ready = hold(t, .084, .227, .824, .968);
        const double lean = arc(t, .029, .108, .213);
        const double first = hold(t, .229, .311, .329, .414);
        const double next = hold(t, .421, .509, .531, .608);
        const double last = hold(t, .651, .746, .778, .861);
        const double flourish = arc(t, .548, .652, .737);
        const double settle = arc(t, .777, .876, .974);
        const double sway = sign * (first - .873 * next + .726 * flourish - .487 * settle);
        const double meet = first + next + last;
        const double nod = arc(t, .294, .371, .471) + arc(t, .508, .579, .664) + arc(t, .744, .812, .91);
        p.shiftHip({.051 * sway, .105 * ready, -.249 * ready - .049 * lean - .057 * nod});
        p.shiftChest(
            {.063 * sway, .531 * ready, .159 * ready - .067 * meet + .073 * flourish - .047 * settle});
        p.head = p.head + V3{.096 * sway, .623 * ready,
                             .251 * ready - .074 * nod + .117 * flourish - .096 * lean};
        p.face = p.face + V3{13 * nod - 12 * flourish, -14 * sway, sign * (7 * ready - 12 * settle)};
        p.gaze.y += .514 * flourish - .582 * meet;
        p.jaw += .231 * flourish + .343 * last;
        p.squeeze += .027 * meet;
        closeEyes(p, .87 * nod);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double spread = (.728 + .094 * flourish + .038 * ready) * (1 - meet);
            paw(i, ready,
                {s * (.174 + spread) + .044 * sway, -.411 - .283 * meet - .041 * nod,
                 1.123 - .151 * meet + .119 * flourish - .042 * first + .05 * next - .081 * settle},
                {-68 + 74 * meet, s * (9 + 74 * meet), 13 * s * (1 - meet)}, .133);
            p.ears[i].x += 15 * meet - 16 * nod;
            p.ears[i].z -= s * (17 * flourish - 11 * settle);
        }
        follow(.341 * ready + .274 * nod, .728 * ready + .371 * sign * (first - next));
    }

    void mine() {
        const double spy = arc(t, .026, .142, .246);
        const double scoop = arc(t, .086, .217, .392);
        const double up = hold(t, .124, .263, .747, .938);
        const double clasp = hold(t, .213, .34, .686, .846);
        const double hug = arc(t, .347, .526, .694);
        const double hide = hold(t, .513, .69, .78, .939);
        const double investigate = arc(t, .198, .344, .49);
        const double glance = sign * (spy - hide);
        const double check = arc(t, .638, .758, .896);
        const double returnIt = arc(t, .783, .897, .98);
        p.shiftHip(
            {.061 * glance, .106 * up - .057 * scoop, -.25 * up - .076 * scoop + .04 * investigate});
        p.shiftChest({.132 * glance, .442 * up - .377 * scoop,
                      -.166 * scoop + .147 * hug + .073 * investigate - .063 * returnIt});
        p.head = p.head + V3{.193 * glance, .639 * up - .477 * scoop,
                             -.279 * scoop + .237 * hug + .129 * investigate - .082 * returnIt};
        p.face =
            p.face + V3{16 * scoop - 12 * hug + 8 * investigate,
                        sign * (13 * spy - 18 * hide + 9 * returnIt), sign * (24 * spy + 36 * check)};
        p.bodyTwist += 12 * glance;
        p.gaze = p.gaze + V3{.82 * sign * (spy + hide), -.68 * scoop, .83 * clasp};
        closeEyes(p, .914 * arc(t, .439, .521, .587));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, up,
                {s * (.397 - .196 * clasp) + sign * (.151 * scoop - .328 * hide),
                 -.616 - .451 * scoop + .045 * hug + .163 * hide,
                 .823 - .374 * scoop + .18 * hug - .161 * hide + .021 * investigate},
                {37 - 24 * hide, s * 52 * clasp, -sign * 37 * hide}, .059);
            p.ears[i].z += 19 * glance;
            p.ears[i].x -= 16 * investigate + 14 * check;
        }
        p.gaze.x -= sign * .691 * returnIt;
        p.jaw += .287 * investigate + .38 * check;
        follow(.242 * clasp + .374 * hide, .543 * glance + .378 * sign * investigate);
    }

    void scheme() {
        const double up = hold(t, .038, .276, .806, .946);
        const double rub = hold(t, .272, .34, .618, .704);
        const double q = t - .304;
        const double beat = swing(q * (7.1 + 4.5 * q)) * rub;
        const double circle = swing(q * (7.1 + 4.5 * q) + .25) * rub;
        const double recoil = arc(t, .627, .696, .804);
        const double after = arc(t, .776, .871, .963);
        const double lean = sign * (arc(t, .078, .204, .313) - arc(t, .294, .412, .524));
        const double idea = arc(t, .641, .731, .829);
        const double grin = hold(t, .57, .694, .782, .921);
        p.shiftHip({-.044 * lean, .126 * up, -.25 * up});
        p.shiftChest(
            {.061 * lean + .059 * sign * idea, .451 * up, .157 * up - .069 * rub + .071 * idea});
        p.head = p.head + V3{.096 * lean - .121 * sign * idea, .671 * up,
                             .198 * up - .018 * rub + .132 * idea - .088 * after};
        p.face = p.face + V3{12 * rub - 17 * idea + 9 * after, 14 * lean + 12 * sign * recoil,
                             24 * lean + 16 * sign * grin};
        p.gaze = p.gaze + V3{.87 * lean, -.428 * rub, .96 * idea};
        p.squeeze += .047 * rub - .034 * idea;
        p.jaw += .41 * grin;
        const double reveal = hold(t, .634, .731, .784, .883);
        closeEyes(p, .436 * rub + .77 * idea);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double point = i == hand ? reveal : 0;
            paw(i, up,
                {s * (.211 + .58 * point + .031 * circle), -.735 + .061 * s * circle + .217 * point,
                 .845 + .146 * s * beat + .568 * point - .08 * after - .04 * rub},
                {36 + 23 * s * beat - 123 * point, s * (64 - 48 * point), -s * 14}, .136);
            p.ears[i].y += s * (22 * rub - 18 * idea);
            p.ears[i].x -= 18 * after - 9 * s * beat;
        }
        follow(.258 * up + .403 * idea, .336 * up + .534 * lean - .436 * sign * recoil);
    }

    // Raise the sternum over the heels. The arms open before each bounce,
    // the pads touch at the top, then the knees take the landing.
    void happyClaps() {
        const double rise = hold(t, .108, .247, .811, .941);
        const double ready = hold(t, .121, .236, .819, .939);
        const double dip = arc(t, .022, .107, .222);
        const double settle = arc(t, .87, .944, .998);
        double jump = 0, press = 0, nod = 0, land = 0, rock = 0, reach = 0, after = 0, sweep = 0,
               last = 0;
        for (int k = 0; k < 5; ++k) {
            const double when = .28 + k * .12;
            const double u = t - when;
            const double size = k == 4 ? 1.21 : k == 0 ? 1.08 : k == 2 ? 1. : .87;
            const double up = flight(u, -.048, 0, .052);
            jump += up * size;
            press += hold(u, -.054, -.006, .006, .056);
            land += arc(u, .033, .062, .097) * size;
            nod += arc(u, -.012, .021, .058);
            rock += (k % 2 ? -sign : sign) * arc(u, -.059, 0, .061);
            reach += up * (k == 4 ? .11 : -.053 * (k % 2));
            after += (k % 2 ? -sign : sign) * arc(u, -.017, .033, .084);
            sweep += arc(u, -.061, -.034, -.006) - arc(u, .009, .034, .063);
            if (k == 4)
                last = arc(u, -.089, 0, .134);
        }
        const double sink = .136 * land + .212 * dip + .081 * settle;
        const double curl = .383 * rise * (1 - rise);
        p.offset.z += .169 * jump;
        p.shiftHip({.044 * rock - .019 * after, .085 * rise, -.104 * rise - sink});
        p.shiftChest({.071 * rock, .724 * rise - curl, .538 * rise + curl - sink + .044 * jump});
        p.head = p.head + V3{.095 * rock - .063 * after, .766 * rise - curl - .034 * nod,
                             .547 * rise + curl - sink + .056 * jump - .042 * nod};
        p.face = p.face + V3{12 * nod - 9 * jump + 8 * dip - 6 * last, 12 * rock - 5 * after,
                             8 * rock + 6 * after};
        p.back.y -= .052 * rise;
        p.bodyTwist += 6 * rock;
        p.squeeze += .067 * land + .068 * dip - .031 * jump;
        p.gaze = p.gaze + V3{.446 * rock + .223 * after, .42 * jump - .424 * land, .855 * rise};
        p.jaw += .103 * rise + .419 * jump;
        closeEyes(p, .93 * dip + .96 * arc(t, .333, .398, .453) + .94 * arc(t, .68, .751, .816) +
                         .73 * settle);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, ready,
                {s * (.838 - .6665 * press) + .047 * rock, -.192 - .236 * press - .113 * sweep,
                 1.383 - .165 * press - .139 * land + reach + .071 * sweep},
                {-109 + 113 * press, s * (9 + 74 * press), s * 19 * (1 - press)}, .099);
            p.shiftPaw(i + 2, {.063 * s * jump, .038 * jump, .074 * jump});
            p.legs[i + 2].toe.x += 13 * jump;
            p.ears[i].y += s * (16 * nod - 9 * land) + 8 * after;
            p.ears[i].z -= s * 8 * jump;
        }
        // Let the tail counterbalance the lift in a low J so the tip
        // stays clear of the ears in the front view.
        V3 previous{}, point{};
        const double direction = m.standing.tail[tailJoints - 1].x;
        const double outside = std::abs(direction) > .32 ? (direction < 0 ? -1. : 1.) : -sign;
        const double turn = hold(t, .053, .247, .827, .992);
        for (int j = 0; j < tailJoints; ++j) {
            const double u = (j + .5) / tailJoints;
            const double lag = swing(t * 2.27 - .47 * u);
            const double pitch = .045 + 1.342 * eased(.13, .97, u) + .11 * lag;
            const double yaw = .66 + 1.24 * u - .193 * lag + .132 * after * u;
            const V3 aim{outside * std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch),
                         std::sin(pitch)};
            const auto old = p.tail[j], link = old - previous;
            const double n = length(link);
            point = point + sprint_detail::direction(link * (1 - turn) + aim * (n * turn)) * n;
            previous = old;
            p.tail[j] = point;
        }
    }

    // Both pads plant on the same vertical plane. First one slips,
    // then both squeak down it while the eyes stay on the original spot.
    void invisibleWall() {
        const double seek = arc(t, .016, .113, .218);
        const double rise = hold(t, .118, .264, .378, .675);
        const double push = hold(t, .098, .257, .663, .847);
        const double splat = arc(t, .252, .309, .388);
        const double skid = hold(t, .398, .661, .731, .862);
        const double catchIt = arc(t, .592, .689, .828);
        const double peek = arc(t, .708, .815, .965);
        const double lean = sign * (seek - .78 * skid + peek);
        const double loss = arc(t, .369, .463, .571);
        const double recoil = arc(t, .315, .378, .476);
        const double gravity = eased(.485, .623, t) * (1 - eased(.663, .771, t));
        const double wobble = arc(t, .774, .842, .936);
        p.shiftHip({.042 * lean - .066 * sign * loss, .047 * push, -.159 * push - .089 * skid});
        p.shiftChest({.038 * lean, .238 * push - .023 * skid,
                      .271 * rise - .117 * seek - .124 * skid - .087 * catchIt});
        p.head =
            p.head + V3{.101 * lean + .093 * sign * loss, .431 * push - .047 * splat + .037 * recoil,
                        .311 * rise - .114 * seek - .224 * skid - .114 * catchIt + .102 * peek};
        p.face = p.face + V3{-14 * rise + 10 * splat + 13 * catchIt - 9 * recoil,
                             16 * lean + 12 * sign * loss, sign * (18 * seek - 19 * peek - 11 * loss)};
        p.gaze = p.gaze + V3{.72 * sign * (seek - peek), .83 * push - .94 * catchIt, .93 * push};
        p.jaw += .174 * push + .314 * loss + .477 * gravity;
        p.squeeze += .128 * splat + .115 * catchIt;
        p.bodyTwist += 11 * lean;
        closeEyes(p, .96 * splat + .984 * catchIt);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., delay = i == hand ? 0. : .035;
            const double pin = hold(t, .097 + delay, .265 + delay, .685 + delay, .786 + delay);
            const double slip =
                .31 * eased(.368 + delay, .467 + delay, t) + .69 * eased(.504 + delay, .635 + delay, t);
            paw(i, pin, {s * (.684 + .021 * slip), -.914, 1.398 - .859 * slip}, {-101, 0, 11 * s}, .169);
            p.ears[i] = p.ears[i] + V3{-19 * splat + 8 * peek, s * (16 * skid - 8 * seek), 11 * lean};
        }
        p.ears[hand].x -= 23 * loss;
        p.ears[1 - hand].y += 16 * sign * wobble;
        tail(-19 * lean + sign * (17 * loss - 19 * gravity + 14 * wobble), 9 * push, 1.65, -9 * catchIt);
    }

    // Fill the ribs on a breath, tip the muzzle up on the long note,
    // and let the ears hang back through the little answering yip.
    void powerHowl() {
        const double draw = arc(t, .018, .171, .285);
        const double call = hold(t, .173, .318, .535, .642);
        const double sway = sign * call * swing((t - .254) * 2.74);
        const double tremolo = call * swing((t - .318) * 8.91);
        const double breath = arc(t, .539, .644, .733);
        const double yip = arc(t, .658, .743, .837);
        const double proud = arc(t, .779, .876, .981);
        const double note = call + .686 * yip;
        const double inhale = arc(t, .049, .166, .319);
        const double ring = arc(t, .258, .418, .618);
        const double pop = arc(t, .717, .776, .839);
        const double puzzled = arc(t, .827, .918, .991);
        p.shiftHip({-.066 * sway, .036 * note, -.194 * call - .079 * yip});
        p.shiftChest(
            {.063 * sway, .201 * call, .102 * note - .191 * draw - .093 * breath + .042 * ring});
        p.head = p.head + V3{.249 * sway - .073 * sign * proud, .335 * call + .083 * yip,
                             .212 * note - .252 * draw - .214 * breath + .022 * tremolo + .033 * ring +
                                 .054 * pop};
        p.face = p.face + V3{-39 * call + 14 * draw - 26 * yip + 7 * breath - 3 * tremolo,
                             13 * sway - 16 * sign * proud,
                             15 * sway + sign * (19 * yip - 13 * draw - 9 * puzzled)};
        p.bodyTwist -= 7 * sway;
        p.gaze = p.gaze + V3{.61 * sign * proud, .87 * note, .87 * (draw + yip)};
        p.back.z += .107 * draw - .064 * call;
        p.jaw += .9 * call + .079 * tremolo + .816 * yip + .421 * proud;
        p.squeeze += .06 * draw - .061 * call + .051 * breath;
        closeEyes(p, .989 * hold(t, .263, .338, .522, .628) + .78 * yip);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.ears[i] = p.ears[i] + V3{-26 * note + 16 * breath + 9 * pop - 14 * puzzled,
                                       s * (19 * inhale + 11 * call) + 11 * sway,
                                       s * (14 * yip - 18 * draw + 9 * ring)};
        }
        tail(13 * sway - sign * (12 * inhale - 9 * pop), 23 * (proud + .47 * note), 3.87, 8 * note);
    }

    // A wet-dog shake starts at the nose. The ribs, haunches and
    // free ends of the ears follow successively later, then overshoot.
    void turboShake() {
        const auto shake = [&](double delay) {
            const double x = t - delay - .136;
            // The wet coat resists the first turn. Later shakes become
            // quicker and narrower as the animal runs out of momentum.
            const double muscle = hold(x, -.012, .084, .391, .535) * (1.04 - .38 * eased(.17, .452, x));
            return sign * muscle * swing(x * (5.81 + 4.03 * x));
        };
        const double wind = arc(t, .013, .135, .218);
        const double shakeHead = shake(0);
        const double ears = shake(.046);
        const double ribs = shake(.033);
        const double seat = shake(.069);
        const double tip = shake(.11);
        const double still = hold(t, .092, .223, .576, .737);
        const double echo = arc(t, .65, .761, .87);
        const double blink = arc(t, .773, .842, .909);
        const double tidy = arc(t, .768, .865, .965);
        const double tilt = sign * (wind - echo + .34 * tidy);
        p.shiftHip({.088 * seat, -.026 * still, -.082 * still});
        p.shiftChest({.111 * ribs, .039 * still, -.079 * still + .047 * ribs * ribs});
        p.head = p.head + V3{.217 * shakeHead - .124 * tilt, -.136 * still,
                             -.127 * still + .122 * echo + .051 * shakeHead * shakeHead - .078 * tidy};
        p.face = p.face + V3{11 * wind - 12 * echo + 4 * ribs, 27 * shakeHead - 21 * tilt,
                             28 * shakeHead - 14 * tilt};
        p.bodyTwist += 17 * ribs;
        p.haunchTwist += 14 * seat;
        p.back.x -= .087 * seat;
        p.gaze = p.gaze + V3{-.78 * tilt, .49 * echo, .834 * echo};
        p.jaw += .074 * still + .813 * echo + .315 * tidy;
        p.squeeze += .063 * still;
        closeEyes(p, .98 * hold(t, .106, .179, .578, .664) + .935 * blink);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double recoil = i == hand ? echo : blink;
            p.ears[i] = p.ears[i] + V3{10 * s * ears - 13 * still,
                                       29 * ears + s * (17 * recoil + 9 * still), 21 * ears};
        }
        p.ears[1 - hand].x -= 24 * tidy;
        p.ears[hand].y += 14 * sign * arc(t, .831, .895, .984);
        tail(21 * tip - 12 * tilt, 17 * echo, 3.97, 9 * still);
    }

    // A sideways grin breaks into three squeaks. The chest recoils
    // after the jaw opens, then a single paw tries to stifle the last one.
    void foxGiggles() {
        const double spot = arc(t, .017, .143, .288);
        const double smile = hold(t, .091, .22, .603, .742);
        const double chuckle = hold(t, .227, .334, .608, .704);
        const double pawUp = hold(t, .564, .708, .802, .929);
        const double snort = arc(t, .684, .776, .865);
        const double look = arc(t, .79, .892, .979);
        const double sniff = arc(t, .142, .234, .36);
        const double answer = arc(t, .655, .729, .865);
        const double wobble = arc(t, .841, .906, .983);
        double laugh = 0, drop = 0, cant = 0;
        for (int i = 0; i < 3; ++i) {
            const double u = t - (.36 + .12 * i);
            const double volume = i == 0 ? .98 : i == 1 ? .924 : 1.17;
            const double peak = arc(u, -.062, 0, .057) * volume;
            laugh += peak;
            drop += volume * arc(u, 0, .053, .112);
            cant += peak * (i == 1 ? -.68 : 1.);
        }
        const double sway = sign * (.76 * spot - .56 * chuckle - pawUp);
        p.shiftHip({-.071 * sway, -.052 * chuckle, -.093 * smile + .054 * laugh - .047 * sniff});
        p.shiftChest(
            {.089 * sway, -.131 * pawUp, -.069 * smile - .122 * drop - .073 * sniff + .035 * answer});
        p.head = p.head + V3{.19 * sway, .063 * laugh - .086 * drop - .026 * pawUp,
                             .137 * laugh - .191 * drop - .048 * snort + .078 * look - .091 * sniff};
        p.face = p.face + V3{-16 * laugh + 12 * drop + 9 * snort,
                             sign * (17 * spot - 13 * cant - 15 * snort + 10 * look),
                             sign * (24 * spot - 12 * chuckle + 15 * pawUp - 12 * wobble)};
        p.gaze = p.gaze + V3{sign * (.94 * spot - .84 * look), -.526 * snort, .879 * spot + .932 * look};
        p.jaw += .309 * smile + .641 * laugh + .415 * snort;
        p.squeeze += .057 * drop + .081 * snort;
        p.bodyTwist += 11 * sign * cant;
        closeEyes(p, .95 * chuckle + .966 * snort);
        paw(hand, pawUp, {sign * (.542 - .095 * snort), -1.202 - .121 * snort, .911 - .004 * snort},
            {37, 53 * sign, 12 * sign}, .18);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.ears[i] = p.ears[i] + V3{-19 * laugh + 10 * drop, s * (22 * smile + 12 * snort),
                                       18 * sway + 11 * s * look};
        }
        p.ears[hand].x -= 21 * answer;
        p.ears[1 - hand].z += 18 * sign * wobble;
        follow(.279 * smile + .327 * laugh + .187 * pawUp, .461 * sway + .192 * cant);
    }

    // The ears lead the dance. Each forefoot marks the off beat
    // and the hips counter-sway over the planted hind feet.
    void earParty() {
        const double start = arc(t, .016, .114, .234);
        const double groove = hold(t, .073, .212, .67, .812);
        const double stop = hold(t, .674, .769, .815, .913);
        const double nod = arc(t, .832, .908, .982);
        double step[2]{}, accent[2]{}, after[2]{};
        for (int k = 0; k < 4; ++k) {
            const int i = k % 2 ? 1 - hand : hand;
            const double u = t - (.24 + k * .14);
            const double size = k == 1 ? .921 : k == 3 ? 1.12 : 1.;
            step[i] += size * arc(u, -.094, -.011, .043);
            accent[i] += size * arc(u, -.105, 0, .121);
            after[i] += size * arc(u, -.019, .052, .12);
        }
        const double lead = accent[0] - accent[1];
        const double beat = step[0] - step[1];
        const double push = after[0] + after[1];
        const double turn = lead + sign * .872 * stop;
        const double catchUp = arc(t, .728, .799, .89);
        const double reply = arc(t, .84, .909, .962);
        p.shiftHip({.093 * beat, .036 * groove, -.089 * start + .034 * groove - .065 * push});
        p.shiftChest({-.126 * beat, .076 * groove, -.085 * start + .078 * groove - .083 * push});
        p.head = p.head + V3{-.207 * turn + .067 * sign * reply, .085 * groove,
                             -.157 * start + .119 * groove - .113 * push + .084 * stop - .096 * nod};
        p.face = p.face + V3{-8 * groove + 8 * push + 9 * nod, -17 * turn, 14 * turn};
        p.gaze = p.gaze + V3{.731 * turn, .56 * stop, .624 * groove + .861 * stop};
        p.bodyTwist -= 14 * beat;
        p.haunchTwist += 13 * beat;
        p.jaw += twitch(2.42 * t - .197) + twitch(2.42 * t - 1.78);
        p.squeeze += .063 * push;
        closeEyes(p, .961 * arc(t, .367, .471, .57) + .897 * nod);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., out = accent[i] + (i == hand ? stop : 0);
            const double late = i == hand ? 0. : catchUp;
            p.shiftPaw(i, {s * (.299 * step[i] + .137 * late), -.207 * step[i] - .137 * late,
                           .329 * step[i] + .158 * late});
            p.legs[i].toe.x -= 54 * step[i];
            p.ears[i] = p.ears[i] + V3{-34 * out + 9 * after[i], s * (44 * out - 10 * accent[1 - i]),
                                       s * (18 * out - 23 * after[i] + 14 * reply)};
        }
        follow(.349 * groove + .292 * push, -.911 * turn);
    }

    // A red panda makes the biggest shape it can. One foot starts to
    // topple, the brush counters, and both paws tuck in sheepishly.
    void tinyGiant() {
        const double peek = arc(t, .013, .132, .252);
        const double crouch = arc(t, .071, .181, .279);
        const double tower = hold(t, .171, .317, .621, .787);
        const double pop = arc(t, .237, .323, .444);
        const double recover = arc(t, .534, .611, .711);
        const double foot = arc(t, .385, .484, .574);
        const double wind = arc(t, .285, .376, .472);
        const double answer = arc(t, .422, .555, .68);
        const double bounce = arc(t, .761, .836, .927);
        const double sway = sign * (foot - .642 * recover - .348 * wind);
        const double hands = hold(t, .158, .301, .788, .916);
        const double fold = hold(t, .59, .749, .782, .921);
        const double shy = arc(t, .648, .79, .908);
        const double curl = tower * (1 - tower) * .313;
        const double down = .196 * crouch + .184 * fold + .096 * recover;
        p.shiftHip({-.197 * sway, .087 * hands, -.094 * tower - down + .034 * wind});
        p.shiftChest({-.193 * sway, .743 * tower + .381 * fold - curl,
                      .548 * tower + .065 * pop + .251 * fold + curl - down});
        p.head =
            p.head +
            V3{-.245 * sway + sign * (.093 * peek + .064 * bounce), .797 * tower + .412 * fold - curl,
               .514 * tower + .061 * pop + .32 * fold + curl - down - .083 * shy + .067 * bounce};
        p.face =
            p.face + V3{-13 * pop + 13 * shy, sign * (21 * peek - 18 * shy + 12 * bounce) - 19 * sway,
                        18 * sign * (peek - shy) + 13 * sway};
        p.bodyTwist += 13 * sway;
        p.gaze = p.gaze + V3{sign * (.826 * peek - .73 * fold), -.817 * foot, .958 * tower};
        p.jaw += .317 * pop + .293 * foot;
        p.squeeze += .069 * crouch + .063 * fold - .041 * pop;
        closeEyes(p, .924 * crouch + .973 * shy);
        const double around = 4 * fold * (1 - fold) * tower;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double flap = (i == hand ? foot : recover);
            paw(i, hands,
                {s * (1.036 - .718 * fold + .136 * around) - .171 * sway,
                 -.086 - .488 * fold - .084 * around,
                 1.781 + .137 * pop - .303 * flap - 1.077 * fold - .148 * around},
                {-112 + 154 * fold, s * (17 + 33 * fold), 19 * s * tower}, .152);
            p.ears[i].y += s * (19 * fold - 16 * pop + 15 * flap);
            p.ears[i].x -= 16 * answer + 11 * bounce;
        }
        p.shiftPaw(hand + 2, {.174 * sign * foot, .085 * foot, .234 * foot});
        p.legs[hand + 2].toe.x -= 21 * foot;
        follow(.238 * hands + .414 * answer + .396 * pop,
               .417 * hands - .718 * sway + .31 * sign * answer);
    }

    // One wrist frets along a rising diagonal while the other picks
    // across it. A delayed head toss accents the final chord.
    void airGuitar() {
        const double wind = arc(t, .024, .122, .251);
        const double up = hold(t, .078, .239, .826, .953);
        const double play = hold(t, .176, .263, .663, .767);
        const double ready = hold(t, .097, .249, .822, .929);
        const double solo = arc(t, .649, .779, .896);
        const double bow = arc(t, .819, .923, .993);
        double strum = 0, nod = 0, fret = 0, roll = 0, lag = 0;
        for (int i = 0; i < 4; ++i) {
            const double u = t - (.31 + .12 * i);
            const double hit = i == 1 ? .946 : i == 3 ? 1.09 : 1.;
            strum += hit * arc(u, -.043, .018, .071);
            nod += hit * arc(u, -.023, .038, .092);
            fret += (i % 2 ? -1 : 1) * arc(u, -.064, 0, .084);
            roll += arc(u, -.068, -.024, .012) - arc(u, .022, .054, .089);
            lag += hit * arc(u, .015, .051, .103);
        }
        const double side = sign * (.45 * fret + .73 * play - .79 * solo);
        const double curl = .259 * up * (1 - up);
        p.shiftHip({.085 * side, .093 * up, -.224 * up - .086 * wind - .031 * lag});
        p.shiftChest(
            {-.099 * side, .586 * up - curl, .361 * up + curl - .132 * wind + .127 * solo - .138 * bow});
        p.head = p.head + V3{-.183 * side + .042 * sign * lag, .692 * up - curl,
                             .351 * up + curl - .123 * wind - .139 * nod + .194 * solo - .201 * bow};
        p.bodyTwist -= 14 * side;
        p.face = p.face + V3{17 * nod + 13 * bow - 26 * solo, -14 * side - sign * (16 * solo - 7 * lag),
                             17 * sign * (play - wind) + 7 * side};
        p.gaze = p.gaze + V3{sign * .76 * play, -.584 * play + .754 * solo, .849 * up};
        p.jaw += .177 * play + .231 * strum + .57 * solo;
        p.squeeze += .047 * nod - .044 * solo;
        closeEyes(p, .951 * hold(t, .321, .405, .519, .603) + .99 * arc(t, .673, .773, .874));
        const double flourish = 4 * solo * (1 - solo);
        paw(hand, ready,
            {sign * (.673 + .147 * fret + .28 * solo + .103 * flourish),
             -.372 - .11 * fret + .189 * solo - .108 * flourish,
             1.177 + .127 * fret + .337 * solo - .088 * flourish},
            {18 - 116 * solo, sign * (47 - 39 * solo), sign * 24}, .154);
        paw(1 - hand, ready,
            {-sign * (.203 + .213 * strum + .537 * solo),
             -.602 + .099 * strum + .165 * solo + .078 * roll, 1.103 - .533 * strum + .294 * solo},
            {49 * strum - 18 - 76 * solo, -29 * sign, -sign * 18 * strum}, .153);
        p.ears[hand].x -= 14 * strum;
        p.ears[1 - hand].y += sign * (16 * lag - 17 * solo);
        follow(.167 * up + .208 * nod + .49 * solo, .426 * up + .356 * side);
    }

    // A low sweep behind the hocks. Let the narrow end turn upward
    // without lifting the full tail or changing any link length.
    void lowSweep(double down, double lift, double sweep) {
        V3 prior{}, point{};
        const double carry = hold(t, 0, .211, .793, 1);
        for (int j = 0; j < tailJoints; ++j) {
            const V3 old = p.tail[j], link = old - prior;
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const double echo = swing(2.41 * t - .443 * u), tip = eased(.41, .96, u);
            const double yaw = .748 + 1.982 * u + .331 * sweep * (.46 + .54 * u) + .086 * echo;
            const double rise = -.096 - .296 * down + .507 * tip + .109 * echo + lift * (1 - .41 * u);
            const V3 aim{std::sin(yaw) * std::cos(rise), std::cos(yaw) * std::cos(rise), std::sin(rise)};
            const double n = length(link);
            point = point + sprint_detail::direction(link * (1 - carry) + aim * (carry * n)) * n;
            prior = old;
            p.tail[j] = point;
        }
    }

    // Scoop, throw, catch. Each hand gives under the stone and winds
    // back up in its own time. The head tracks just behind the eyes.
    void pebbleToss() {
        const double up = hold(t, .052, .207, .822, .953);
        const double hands = hold(t, .061, .207, .837, .932);
        const double wrap = hold(t, .692, .791, .837, .937);
        const double lean = arc(t, .006, .083, .206);
        const double first = arc(t, .262, .307, .383);
        const double high = arc(t, .502, .629, .749);
        const double pride = arc(t, .798, .874, .971);
        const double second = arc(t, .47, .539, .632);
        const double wind = arc(t, .201, .25, .293);
        const double dip = arc(t, .401, .461, .514);
        const double last = arc(t, .643, .706, .769);
        const double look = sign * (1 - 2 * hold(t, .306, .45, .535, .671)) * (up - .86 * wrap);
        const double gaze = sign * (1 - 2 * hold(t, .279, .404, .512, .661)) * (up - .86 * wrap);
        const double arcUp = arc(t, .249, .37, .449) + arc(t, .479, .603, .711);
        const double catchIt = dip + last;
        const double lift = first + second;
        const double curl = .297 * up * (1 - up);
        p.shiftHip({-.056 * look, .116 * up, -.217 * up - .079 * catchIt - .036 * lean});
        p.shiftChest({.071 * look, .613 * up - curl,
                      .392 * up + curl + .077 * lift - .108 * catchIt - .083 * lean});
        p.head = p.head + V3{.169 * look, .709 * up - curl,
                             .418 * up + curl + .158 * arcUp - .101 * catchIt - .081 * wrap +
                                 .079 * pride - .093 * lean};
        p.face = p.face + V3{12 * up - 23 * arcUp + 8 * catchIt - 7 * pride,
                             -14 * look + 14 * sign * pride, 21 * look};
        p.gaze = p.gaze + V3{.819 * gaze, -.77 * up + 1.043 * arcUp, .894 * up};
        p.bodyTwist += 11 * look;
        p.haunchTwist -= 9 * look;
        p.squeeze += .053 * catchIt;
        p.jaw += .127 * arcUp + .231 * wrap;
        closeEyes(p, .984 * arc(t, .732, .807, .883));
        for (int i = 0; i < 2; ++i) {
            const bool lead = i == hand;
            const double s = i ? -1. : 1.;
            const double send = lead ? first : second, land = lead ? wind + last : dip;
            const double offer = lead ? hold(t, .073, .189, .331, .444) + hold(t, .524, .629, .687, .774)
                                      : hold(t, .267, .412, .563, .656);
            paw(i, hands,
                {s * (.479 + .127 * offer - .258 * wrap), -.492 - .114 * offer - .128 * wrap,
                 .865 + .143 * offer + .227 * send - .181 * land + .149 * wrap + .044 * pride},
                {-151 + 43 * send + 89 * wrap - 17 * land, s * (8 + 42 * wrap), -s * (11 + 21 * send)},
                .157);
            p.ears[i] = p.ears[i] + V3{13 * land - 18 * send, 11 * s * wrap, 13 * gaze};
        }
        p.ears[hand].y += 15 * sign * high;
        p.ears[1 - hand].z -= 21 * sign * pride;
        lowSweep(.94 * up, .067 * arcUp + .117 * catchIt, -.823 * look);
    }

    // Wipe one whisker pad at a time, pat the cheeks together,
    // then flick both paws out and show off the new hairdo.
    void spaDay() {
        const double sit = hold(t, .048, .221, .807, .963);
        const double ready = hold(t, .085, .223, .808, .934);
        const double first = arc(t, .129, .265, .398);
        const double next = arc(t, .318, .452, .586);
        const double both = arc(t, .537, .642, .746);
        const double fan = arc(t, .697, .789, .88);
        const double bow = arc(t, .805, .907, .976);
        const double turn = sign * (first - next);
        const double pat = first + next + both;
        const double load = arc(t, .016, .083, .191);
        const double wring = arc(t, .59, .682, .764);
        const double drop = arc(t, .773, .828, .913);
        const double curl = .271 * sit * (1 - sit);
        p.shiftHip({-.053 * turn, .104 * sit, -.241 * sit + .064 * fan});
        p.shiftChest({.053 * turn, .376 * sit - curl,
                      .277 * sit + curl - .079 * pat + .119 * fan - .109 * bow - .078 * load});
        p.head = p.head + V3{.039 * turn + .069 * sign * drop, .636 * sit - curl + .078 * both,
                             .302 * sit + curl - .063 * pat + .193 * fan - .143 * bow - .091 * load};
        p.face = p.face + V3{8 * sit - 19 * fan + 12 * bow, 17 * turn - sign * (16 * fan - 14 * drop),
                             15 * turn + 13 * sign * bow};
        p.gaze = p.gaze + V3{.79 * turn, .7 * fan - .566 * sit, .968 * fan};
        p.bodyTwist += 9 * turn;
        p.jaw += .22 * fan;
        p.squeeze += .034 * pat + .054 * both - .031 * fan;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., wash = i == hand ? first : next;
            const double touch = wash + both;
            const double flick = i == hand ? arc(t, .23, .319, .407) : arc(t, .418, .5, .586);
            const double sweep = touch + .129 * flick;
            p.blink[i] += (1 - p.blink[i]) * (.99 * touch + .754 * bow);
            paw(i, ready,
                {s * (.453 + .267 * sweep + .122 * flick + .504 * fan),
                 -.654 - .064 * touch + .176 * fan - .069 * wring,
                 .717 + .761 * sweep + .716 * fan - .091 * drop},
                {24 + 39 * touch - 129 * fan, s * (27 + 23 * touch - 19 * fan), 16 * s * fan}, .144);
            p.ears[i] = p.ears[i] + V3{-16 * touch + 13 * fan, s * (23 * flick + 18 * both), -11 * turn};
        }
        p.ears[hand].z += 18 * sign * wring;
        p.ears[1 - hand].x -= 22 * drop;
        lowSweep(.896 * sit, .393 * fan, .817 * turn - .378 * sign * drop);
    }

    // A ferret's invitation to play. The spine leads each crooked
    // skip, the heels kick out late, then everybody freezes.
    void warDance() {
        const double prowl = arc(t, .011, .115, .212);
        const double arch = hold(t, .076, .197, .646, .772);
        const double check = hold(t, .711, .794, .852, .968);
        const double twitch = arc(t, .814, .868, .936);
        double air = 0, bank = 0, heels = 0, hit = 0, sway = 0, lead = 0, trail = 0;
        for (int k = 0; k < 3; ++k) {
            const double u = t - (.25 + .19 * k);
            const double rise = flight(u, k == 1 ? -.087 : -.077, 0, k == 2 ? .072 : .079);
            const double settle = arc(u, .046, .091, .133);
            const double s = k == 1 ? -sign : sign;
            air += rise * (k == 1 ? 1.15 : k == 2 ? .91 : 1.);
            bank += s * rise * (k == 1 ? 1.062 : k == 2 ? .954 : 1.);
            heels += s * arc(u, -.054, .021, .069);
            lead += s * arc(u, -.068, -.017, .061);
            trail += s * arc(u, -.021, .037, .071);
            hit += settle;
            sway += s * settle;
        }
        const double dip = .145 * hit + .197 * prowl;
        p.offset.z += .211 * air;
        p.shiftHip({.248 * bank + .115 * heels, -.071 * arch, .092 * air - dip});
        p.shiftChest({.327 * bank + .054 * lead + .046 * sway, .073 * arch, -.023 * air - dip});
        p.head = p.head + V3{.449 * bank + .081 * lead - .111 * sway - .12 * sign * check, .085 * arch,
                             -.037 * air - 1.24 * dip + .13 * check};
        p.back = p.back + V3{-.167 * bank, 0, .113 * arch + .094 * air};
        p.face = p.face + V3{-12 * air + 9 * hit, 27 * lead - 12 * sway - 19 * sign * check,
                             -27 * bank + sign * (17 * check - 14 * twitch)};
        p.bodyTwist += 17 * bank;
        p.haunchTwist -= 16 * heels;
        p.gaze = p.gaze + V3{-.84 * bank, .52 * check - .42 * prowl, .839 * arch + .976 * check};
        p.jaw += .317 * air + .123 * twitch;
        p.squeeze += .058 * hit + .068 * prowl - .028 * air;
        closeEyes(p, .919 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {.354 * bank + .183 * s * air, -.122 * air + .137 * bank * s,
                           .183 * air + .073 * s * bank});
            p.shiftPaw(i + 2, {.311 * bank + .172 * s * air, .177 * air - .126 * s * heels,
                               .209 * air + .092 * s * heels});
            p.legs[i].toe.x -= 39 * air + 18 * s * lead;
            p.legs[i + 2].toe.x += 23 * air - 15 * s * heels + 11 * s * trail;
            p.ears[i] = p.ears[i] + V3{-24 * air + 13 * hit, 18 * bank + 13 * s * arch, 9 * sway};
        }
        p.ears[hand].y += 23 * sign * twitch;
        p.ears[1 - hand].x -= 21 * arc(t, .76, .805, .902);
        lowSweep(.367 * arch, .168 * air + .239 * std::abs(lead) + .119 * std::abs(trail),
                 .643 * heels + .354 * trail);
    }

    // The eyes lead a tight C bend. Turn toward the flicking tip,
    // pause just short of catching it, then unwind from the hips.
    void pretzel() {
        const double notice = arc(t, .017, .136, .256);
        const double curl = hold(t, .127, .441, .56, .711);
        const double reach = hold(t, .178, .374, .579, .718);
        const double sniff = arc(t, .389, .49, .563);
        const double release = arc(t, .572, .707, .817);
        const double wobble = swing((t - .731) * 6.3) * hold(t, .672, .749, .815, .933);
        const double second = arc(t, .482, .546, .614);
        const double tilt = arc(t, .681, .744, .848);
        const double check = arc(t, .83, .914, .987);
        const double load = arc(t, .063, .171, .289);
        const double turn = sign * curl;
        p.shiftHip({-.106 * turn, -.092 * curl, -.119 * curl + .082 * release - .064 * load});
        p.shiftChest({.137 * turn, .111 * curl, -.127 * curl + .109 * release - .073 * check});
        p.head = p.head + V3{.569 * turn - .161 * sign * release + .077 * sign * wobble,
                             .605 * curl - .127 * release,
                             -.279 * curl + .144 * release - .08 * sniff - .058 * second - .094 * check};
        p.back = p.back + V3{-.214 * turn, 0, .117 * curl - .112 * release};
        p.face = p.face + V3{16 * sniff - 14 * release + 11 * second,
                             sign * (17 * notice - 18 * curl + 21 * wobble - 14 * check),
                             sign * (21 * notice + 108 * curl - 21 * release + 10 * wobble)};
        p.bodyTwist += 15 * turn;
        p.haunchTwist -= 13 * turn;
        p.gaze = p.gaze + V3{sign * (.891 * notice + .497 * curl - .849 * release + .513 * check),
                             -.628 * sniff, .876 * release + .659 * notice};
        p.squeeze += .061 * sniff - .056 * release;
        p.jaw += .206 * release;
        p.ears[hand].x -= 23 * curl;
        p.ears[1 - hand].y += sign * (16 * release + 17 * wobble);
        closeEyes(p, .935 * arc(t, .521, .624, .681));
        p.ears[hand].z += sign * (17 * second - 15 * tilt);
        p.ears[1 - hand].x -= 18 * check;
        paw(hand, reach,
            {sign * (.732 + .132 * sniff), -.624 + .085 * second, .381 + .067 * sniff - .044 * second},
            {9, 13 * sign, 43 * sign}, .094);
        const double sweep = hold(t, .034, .362, .484, .697);
        V3 previous{}, point{};
        for (int j = 0; j < tailJoints; ++j) {
            const V3 old = p.tail[j], link = old - previous;
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const double flick = swing(t * 4.67 - .38 * u) * u * u;
            // On a mirrored take the tip has to cross behind the back.
            // Raise it during that change of side, starting at the base.
            // Blending opposite tangents directly would kink the tip.
            const double carry = hold(t, .031 * u, .242 + .054 * u, .655 + .063 * u, .956 + .044 * u);
            const double from = std::atan2(link.x, link.y);
            const double toward = sign * (.59 + 1.164 * u + (.933 * u - .018) * sweep);
            const double yaw = from + (toward - from) * carry;
            const double pitch = std::atan2(link.z, std::hypot(link.x, link.y));
            const double target = .147 + .231 * u - .318 * sweep + .26 * flick + .478 * release;
            const double level = pitch + (target - pitch) * carry;
            const double crossing = sign < 0 ? 4 * carry * (1 - carry) : 0;
            const double rise = level + (.733 + .547 * u - level) * crossing;
            const V3 tangent{std::sin(yaw) * std::cos(rise), std::cos(yaw) * std::cos(rise),
                             std::sin(rise)};
            point = point + tangent * length(link);
            previous = old;
            p.tail[j] = point;
        }
    }
};
} // namespace roam_act_detail

inline int roamActSpecies(int kind) {
    return roam_act_detail::entry(kind).species;
}
inline double roamActSeconds(int kind) {
    return roam_act_detail::entry(kind).seconds;
}
inline const char *roamActName(int kind) {
    return roam_act_detail::entry(kind).name;
}

// A point in rig space for a small, drawn pebble. Follow the solved wrists
// even during a transition. The stone is released only during the two arcs.
inline V3 roamPebble(const Skeleton &rig, const Bones &bones, double phase, double side) {
    if (!std::isfinite(phase) || !std::isfinite(side))
        return {};
    const int first = side < 0 ? 1 : 0;
    const auto a = bones[rig.hand[first]].at, b = bones[rig.hand[1 - first]].at;
    const double out = detail::held((phase - .30) / .135, 0, 1);
    const double back = detail::held((phase - .53) / .155, 0, 1);
    const double u = out - back;
    // Move horizontally at nearly constant speed in free flight. A
    // short handoff at either end eases the change in vertical speed.
    constexpr double handoff = .144;
    const double edge = std::min(u, 1. - u);
    const double travel =
        (edge < handoff ? edge * edge / (2 * handoff) : edge - .5 * handoff) / (1 - handoff);
    const double sweep = u < .5 ? travel : 1. - travel;
    const double arch = 4 * sweep * (1 - sweep);
    const double keep = detail::eased(.698, .798, phase);
    const double along = sweep + (.5 - sweep) * keep;
    return a + (b - a) * along +
           V3{0, -.091 - .492 * arch - .021 * keep, .241 + (.671 + .081 * back) * arch - .056 * keep};
}

inline void roamAct(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side) || roamActSpecies(kind) < 0 ||
        roamActSpecies(kind) != static_cast<int>(m.species))
        return;
    const double aim = std::clamp(side, -1., 1.);
    roam_act_detail::Take a{{p, m, m.species == SCSpeciesFox, aim < 0 ? 1 : 0, phase, aim,
                             aim < 0 ? -1. : 1., wild_detail::hold(phase, 0, .163, .843, 1)}};
    // A hand-off may start on a custom idle, partway through a toe lift.
    // Use the current pose as the contact reference for that frame.
    const Pose idle = p;
    a.attend();
    switch (kind) {
    case 1:
        a.crabJump();
        break;
    case 2:
        a.biscuits();
        break;
    case 3:
        a.buffering();
        break;
    case 4:
        a.liquid();
        break;
    case 5:
        a.whoMe();
        break;
    case 6:
        a.dance();
        break;
    case 7:
        a.tailTrouble();
        break;
    case 8:
        a.fakeThrow();
        break;
    case 9:
        a.signal();
        break;
    case 10:
        a.sneak();
        break;
    case 11:
        a.drumroll();
        break;
    case 12:
        a.spring();
        break;
    case 13:
        a.peekaboo();
        break;
    case 14:
        a.clap();
        break;
    case 15:
        a.mine();
        break;
    case 16:
        a.scheme();
        break;
    case 17:
        a.happyClaps();
        break;
    case 18:
        a.invisibleWall();
        break;
    case 19:
        a.powerHowl();
        break;
    case 20:
        a.turboShake();
        break;
    case 21:
        a.foxGiggles();
        break;
    case 22:
        a.earParty();
        break;
    case 23:
        a.tinyGiant();
        break;
    case 24:
        a.airGuitar();
        break;
    case 25:
        a.pebbleToss();
        break;
    case 26:
        a.spaDay();
        break;
    case 27:
        a.warDance();
        break;
    case 28:
        a.pretzel();
        break;
    default:
        roam_ensemble::Act{a}.play(kind);
        break;
    }
    if (kind <= 28)
        a.footprints(idle);
    a.finishPose();
    if (kind == 17) {
        // These short ears still have room to stand on the top beats.
        for (auto &ear : p.ears)
            ear.x += .61 * std::max(0., -17. - ear.x) * a.weight;
    }
}
} // namespace shadow
