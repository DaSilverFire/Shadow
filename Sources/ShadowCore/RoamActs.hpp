#pragma once
// Short, self-contained performances for a resting pet on a spare display.
// IDs here belong to roaming, independently of clip and wearable IDs.
#include "WildGreetings.hpp"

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
        const double air = arc(t, .263, .37, .479);
        const double hit = arc(t, .423, .495, .623);
        const double check = arc(t, .548, .69, .875);
        const double twitch = arc(t, .692, .753, .886);
        const double sway = sign * (.335 * air - .087 * wind);
        p.offset.z += .183 * air;
        p.tailRoot.z -= .144 * air;
        p.tailRoot.y -= .043 * air;
        p.shiftHip({sway, -.059 * shock, .134 * air - .148 * wind - .103 * hit});
        p.shiftChest({sway, .048 * shock, .107 * air - .188 * wind - .179 * hit});
        p.head = p.head + V3{sway - .116 * sign * check, .079 * shock,
                             .066 * shock - .23 * wind - .225 * hit - .081 * check};
        p.back.z += .191 * shock + .067 * air;
        p.face = p.face + V3{11 * hit - 8 * shock, -sign * (14 * air - 15 * check),
                             -sign * (21 * shock + 32 * check)};
        p.gaze = p.gaze + V3{-sign * (.94 * hold(t, .013, .085, .502, .624) + .69 * check), .47 * shock,
                             .946 * shock};
        p.bodyTwist += 12 * sign * air;
        p.haunchTwist -= 15 * sign * air;
        p.squeeze += .069 * hit - .039 * air;
        closeEyes(p, .93 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double lead = i == hand ? 1. : 0.;
            p.shiftPaw(i, {(.347 * sign + .167 * s) * air, -.122 * air, (.166 + .077 * lead) * air});
            p.shiftPaw(i + 2, {(.33 * sign + .136 * s) * air, .157 * air, (.227 - .071 * lead) * air});
            p.legs[i].toe.x -= 32 * air;
            p.legs[i + 2].toe.x += 18 * air;
            p.ears[i] =
                p.ears[i] + V3{-21 * shock + 13 * hit, s * (25 * shock - 11 * twitch), -17 * s * check};
        }
        tail(-24 * sign * shock, 14 * check, 3.2, -9 * air);
    }

    void biscuits() {
        const double settle = hold(t, .014, .164, .811, .972);
        const double last = arc(t, .719, .79, .898);
        const double proud = arc(t, .79, .889, .988);
        double press[2]{}, lift[2]{};
        for (int i = 0; i < 2; ++i) {
            const double start = i == hand ? .20 : .29;
            for (int j = 0; j < 3; ++j) {
                const double strike = start + .18 * j;
                press[i] += arc(t, strike - .054, strike, strike + .067);
                lift[i] += arc(t, strike - (j ? .151 : .114), strike - .081, strike);
            }
            lift[i] += arc(t, .657, .72, .79);
        }
        const double rock = press[0] - press[1];
        const double beat = press[0] + press[1] + 1.3 * last;
        p.shiftHip({-.039 * rock, -.047 * settle, -.167 * settle});
        p.shiftChest({.078 * rock, -.124 * settle, -.079 * settle - .072 * beat});
        p.head = p.head + V3{.081 * rock, -.107 * settle, -.061 * settle - .073 * beat + .135 * proud};
        p.face = p.face + V3{9 * settle + 4 * beat - 12 * proud, 8 * rock, -5 * rock};
        p.bodyTwist += 10 * rock;
        p.back.z += .082 * settle;
        p.squeeze += .035 * beat;
        p.gaze.y -= .74 * settle;
        p.gaze.z += .67 * proud;
        closeEyes(p, .94 * hold(t, .289, .377, .597, .731) + .83 * last);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            p.shiftPaw(i, {.168 * s * lift[i], -.319 * lift[i], .392 * lift[i]});
            p.legs[i].toe.x -= 29 * lift[i];
            p.ears[i].y += s * (11 * press[i] + 7 * last);
        }
        tail(11 * sign * proud, 14 * settle, 2.72);
    }

    void buffering() {
        const double pause = hold(t, .086, .19, .58, .648);
        const double crane = arc(t, .024, .118, .196);
        const double click = arc(t, .58, .64, .721);
        const double down = arc(t, .635, .719, .839);
        const double stare = hold(t, .08, .182, .663, .933);
        const double dial = arc(t, .221, .283, .37) - arc(t, .383, .458, .539);
        p.shiftChest({.046 * sign * pause, .033 * pause, .066 * stare - .096 * down});
        p.head = p.head + (m.standing.head - p.head) * pause +
                 V3{.11 * sign * pause, -.162 * click, .128 * pause + .077 * crane - .136 * down};
        p.face = p.face + V3{-12 * pause + 8 * down, sign * (23 * pause - 17 * click),
                             -sign * (14 * pause - 16 * click)};
        p.gaze = p.gaze + V3{sign * (.75 * crane - .83 * click), .72 * pause, .99 * stare};
        p.jaw += .404 * pause + .112 * click;
        p.ears[hand].z += 29 * sign * dial;
        p.ears[1 - hand].y -= sign * (14 * pause - 7 * click);
        p.squeeze += .071 * down;
        closeEyes(p, arc(t, .69, .75, .808) + .83 * arc(t, .803, .856, .917));
        tail(21 * sign * pause, 28 * click, 4.6);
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
        p.shiftChest({.139 * roll, -.091 * chin, -.281 * chin - .096 * ribs + .081 * up});
        p.shiftHip({.136 * sign * (ribs - seat), -.081 * seat, -.233 * seat + .039 * chin});
        p.back = p.back + V3{-.09 * roll, 0, .135 * chin - .139 * ribs + .092 * seat};
        p.head =
            p.head + V3{.233 * roll, -.189 * chin, -.479 * chin - .069 * ribs + .112 * up - .076 * flop};
        p.face = p.face + V3{8 * chin - 17 * up, 23 * roll - 8 * sign * flop, 12 * roll};
        p.bodyTwist += 17 * roll;
        p.haunchTwist -= 11 * roll;
        p.squeeze += .106 * chin - .046 * up;
        p.gaze.y += .62 * up;
        closeEyes(p, hold(t, .091, .214, .463, .665));
        p.ears[hand].x -= 21 * chin;
        p.ears[1 - hand].x -= 23 * ribs;
        tail(24 * roll, 17 * seat, 2.07, -7 * up);
    }

    void whoMe() {
        const double suspicion = hold(t, .042, .178, .283, .466);
        const double glance = arc(t, .108, .23, .367);
        const double handUp = hold(t, .247, .439, .577, .808);
        const double tap = arc(t, .343, .461, .551);
        const double smile = hold(t, .506, .671, .774, .933);
        const double think = sign * (suspicion - .85 * smile);
        p.shiftHip({-.071 * sign * handUp, .047 * suspicion, -.119 * handUp});
        p.shiftChest({-.117 * sign * handUp, .055 * suspicion, .045 * smile - .087 * tap});
        p.head = p.head + V3{.073 * think - .171 * sign * handUp, -.105 * smile,
                             .087 * glance + .024 * tap + .089 * smile};
        p.face = p.face + V3{12 * tap - 7 * smile, -17 * think, sign * (-8 * suspicion + 13 * smile)};
        p.gaze = p.gaze + V3{1.02 * sign * suspicion, -.83 * tap, .76 * smile};
        p.blink[1 - hand] += (1 - p.blink[1 - hand]) * .406 * suspicion;
        closeEyes(p, .916 * arc(t, .475, .559, .638));
        p.jaw += .825 * smile;
        p.ears[hand].z += sign * 24 * glance;
        p.ears[1 - hand].y -= sign * (14 * suspicion + 12 * smile);
        paw(hand, handUp, {sign * (.469 - .147 * tap), -.912 + .086 * tap, .799 - .031 * tap},
            {64, -32 * sign, -14 * sign}, .14);
        tail(-8 * think, 27 * smile, 5.56, 5 * smile);
    }

    void dance() {
        const double anticipation = arc(t, 0, .106, .194);
        const double jump = arc(t, .704, .781, .861);
        const double land = arc(t, .824, .873, .97);
        double feet[2]{}, hit[2]{};
        for (int j = 0; j < 4; ++j) {
            const int index = j % 2 ? 1 - hand : hand;
            const double when = .24 + .15 * j;
            feet[index] += arc(t, when - .146, when - .078, when);
            hit[index] += arc(t, when - .037, when, when + .071);
        }
        const double steps = feet[0] + feet[1];
        const double strut = feet[0] - feet[1];
        const double impact = hit[0] + hit[1] + 1.26 * land;
        p.offset.z += .163 * jump;
        p.shiftHip({.078 * strut, .046 * jump, .075 * jump - .069 * impact - .047 * steps});
        p.shiftChest({-.119 * strut, -.073 * steps,
                      .054 * steps + .069 * jump - .087 * impact - .104 * anticipation});
        p.head = p.head + V3{-.133 * strut, -.071 * steps,
                             .075 * steps - .094 * impact + .111 * jump - .117 * anticipation};
        p.face = p.face + V3{-8 * steps + 7 * impact, 12 * strut, 7 * strut};
        p.bodyTwist += 12 * strut;
        p.haunchTwist -= 9 * strut;
        p.gaze.z += .76 * weight;
        p.jaw += .618 * weight + .17 * steps;
        p.squeeze += .054 * impact;
        closeEyes(p, .916 * land);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {s * (.183 * feet[i] + .185 * jump), -.346 * feet[i] - .175 * jump,
                           .424 * feet[i] + .196 * jump});
            p.shiftPaw(i + 2, {s * .104 * jump, .123 * jump, .152 * jump});
            p.legs[i].toe.x -= 34 * feet[i] + 19 * jump;
            p.ears[i].y += s * (14 * feet[i] - 11 * hit[i]);
            p.ears[i].x += 13 * land - 17 * jump;
        }
        tail(13 * strut, 22 * weight, 4.08, 8 * weight);
    }

    void tailTrouble() {
        const double notice = hold(t, .049, .193, .322, .458);
        const double reach = hold(t, .19, .425, .478, .595);
        const double recoil = arc(t, .478, .602, .728);
        const double check = arc(t, .622, .775, .949);
        const double turn = sign * reach;
        const double tiptoe = hold(t, .234, .39, .5, .646);
        p.shiftHip({.093 * turn, -.116 * reach, -.069 * recoil});
        p.shiftChest({.187 * turn, .099 * reach, -.059 * reach + .067 * recoil});
        p.head = p.head + V3{.426 * turn - .157 * sign * recoil, .384 * reach,
                             -.114 * reach + .147 * recoil - .061 * check};
        p.face = p.face + V3{6 * reach - 9 * recoil, sign * (13 * notice - 18 * check),
                             sign * (18 * notice + 58 * reach - 13 * recoil)};
        p.gaze = p.gaze +
                 V3{sign * (.862 * notice + .68 * reach - .75 * recoil), -.373 * reach, .93 * recoil};
        p.back.x -= .112 * turn;
        p.bodyTwist += 13 * turn;
        p.haunchTwist -= 9 * turn;
        p.jaw += .49 * reach + .294 * recoil;
        p.ears[hand].z += 24 * sign * notice;
        p.ears[1 - hand].x -= 14 * recoil;
        closeEyes(p, .963 * arc(t, .467, .53, .606));
        paw(hand, tiptoe, {.714 * sign, -.351, .658 - .137 * recoil}, {38, 19 * sign, 24 * sign}, .074);
        tail(29 * turn - 19 * sign * recoil, 16 * (notice + check), 3.72, 14 * reach);
    }

    void fakeThrow() {
        const double search = hold(t, .014, .149, .329, .444);
        const double up = arc(t, .143, .312, .465);
        const double chase = arc(t, .249, .404, .542);
        const double catchIt = arc(t, .378, .467, .593);
        const double miss = hold(t, .468, .605, .646, .777);
        const double judged = hold(t, .661, .783, .862, .983);
        const double near = hold(t, .173, .352, .51, .697);
        const double lean = sign * (.138 * up - .101 * miss);
        p.shiftHip({-.046 * sign * near, .059 * up, -.115 * near});
        p.shiftChest({.51 * lean, -.19 * chase, .069 * up - .238 * miss});
        p.head = p.head + V3{lean, -.342 * chase - .141 * miss + .06 * judged,
                             .191 * up - .298 * miss - .066 * catchIt};
        p.face = p.face + V3{-23 * up + 11 * miss, sign * (-11 * up + 16 * judged),
                             sign * (21 * search - 19 * miss + 6 * judged)};
        p.gaze = p.gaze + V3{sign * (.85 * search - .51 * miss), .87 * up - .88 * miss, .89 * judged};
        p.jaw += .955 * hold(t, .214, .351, .383, .448);
        p.blink[hand] += (1 - p.blink[hand]) * .47 * judged;
        closeEyes(p, .98 * catchIt);
        p.ears[hand].x += 13 * search - 22 * miss;
        p.ears[1 - hand].y += sign * (9 * judged - 19 * chase);
        paw(hand, near, {.452 * sign, -.817 - .21 * chase, .667 + .109 * up - .219 * miss},
            {23, 0, 17 * sign}, .079);
        tail(9 * sign * search, 22 * search, 5.13, 14 * miss);
    }

    void signal() {
        const double first = arc(t, .027, .16, .304);
        const double echo = arc(t, .217, .321, .449);
        const double lock = hold(t, .341, .473, .625, .79);
        const double ping = arc(t, .553, .659, .742);
        const double answer = arc(t, .705, .795, .894);
        const double scan = sign * (first - echo);
        p.shiftChest({.068 * scan, -.087 * lock, .07 * ping - .082 * answer});
        p.head = p.head + V3{.139 * scan, -.187 * lock, .148 * ping - .109 * answer};
        p.face = p.face + V3{-13 * ping + 7 * answer, 12 * scan + 9 * sign * answer, 21 * scan};
        p.gaze = p.gaze + V3{.96 * scan, .83 * ping, .96 * lock};
        p.ears[hand] = p.ears[hand] + V3{8 * first - 21 * echo, sign * (21 * first - 11 * ping),
                                         sign * (26 * first - 14 * lock)};
        p.ears[1 - hand] = p.ears[1 - hand] + V3{-19 * first + 9 * echo, -sign * (24 * echo - 11 * ping),
                                                 -sign * (28 * echo - 14 * lock)};
        p.jaw += .364 * ping;
        closeEyes(p, .98 * arc(t, .681, .739, .815));
        const double u = hold(t, .338, .463, .678, .816);
        paw(hand, u, {.419 * sign, -.82, .493 + .146 * ping}, {39, 7 * sign, 9 * sign});
        follow(.38 * lock + .37 * ping, .765 * scan);
    }

    void sneak() {
        const double lower = hold(t, .042, .192, .548, .723);
        const double reach = hold(t, .17, .36, .544, .787);
        const double caught = arc(t, .535, .643, .746);
        const double shrug = arc(t, .698, .806, .964);
        const double open = hold(t, .554, .631, .726, .889);
        p.shiftHip({.057 * sign * lower, -.058 * lower, -.098 * lower});
        p.shiftChest({-.074 * sign * reach, -.108 * lower, -.235 * lower + .054 * caught});
        p.head = p.head +
                 V3{-.128 * sign * reach, -.235 * lower, -.314 * lower + .194 * caught - .064 * shrug};
        p.face = p.face + V3{6 * lower - 14 * caught, -sign * (11 * lower - 14 * caught),
                             sign * (9 * lower - 18 * open)};
        p.gaze = p.gaze + V3{sign * (.71 * lower - .821 * open), -.336 * lower, .968 * open};
        p.back.z += .083 * lower;
        p.ears[hand].x -= 21 * lower;
        p.ears[1 - hand].z += 18 * sign * caught;
        p.jaw += .233 * caught;
        closeEyes(p, .952 * shrug);
        paw(hand, reach, {.629 * sign, -1.05 + .156 * caught, .481 + .244 * caught},
            {29 - 42 * caught, -6 * sign, 9 * sign});
        follow(.29 * lower + .66 * caught, -.82 * sign * lower);
    }

    void drumroll() {
        const double listen = hold(t, .046, .168, .664, .85);
        const double both = arc(t, .67, .724, .77);
        const double finishBeat = arc(t, .734, .788, .862);
        double leg[2]{}, tap[2]{};
        for (int i = 0; i < 5; ++i) {
            const int j = i % 2 ? 1 - hand : hand;
            const double strike = .24 + .1 * i;
            leg[j] += arc(t, strike - .123, strike - .056, strike);
            tap[j] += arc(t, strike - .027, strike + .008, strike + .057);
        }
        const double roll = leg[0] - leg[1];
        const double lift = leg[0] + leg[1] + both;
        const double noise = tap[0] + tap[1] + finishBeat;
        p.shiftHip({-.139 * roll, -.054 * lift, .129 * lift - .067 * noise});
        p.shiftChest({-.062 * roll, -.093 * listen, -.108 * listen - .074 * finishBeat});
        p.head = p.head + V3{-.118 * roll, -.126 * listen, -.078 * listen - .081 * noise + .114 * both};
        p.face = p.face + V3{9 * noise - 7 * both, 14 * roll, -12 * sign * listen};
        p.haunchTwist += 13 * roll;
        p.gaze = p.gaze + V3{-.49 * sign * listen, .48 * both, .749 * noise};
        p.jaw += twitch(t * 2.18 - .201);
        p.squeeze += .043 * noise;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., up = leg[i] + both;
            p.shiftPaw(i + 2, {.223 * s * up, -.213 * up, .331 * up});
            p.legs[i + 2].toe.x -= 23 * up;
            p.ears[i] = p.ears[i] +
                        V3{-24 * leg[i] + 11 * tap[i], s * (10 * leg[i] + 13 * finishBeat), 9 * roll};
        }
        closeEyes(p, .934 * finishBeat);
        follow(.48 * lift, .79 * roll);
    }

    void spring() {
        const double coil = arc(t, .037, .262, .339);
        const double launch = arc(t, .291, .39, .531);
        const double hit = arc(t, .456, .542, .688);
        const double first = arc(t, .525, .61, .687);
        const double second = arc(t, .62, .713, .792);
        const double still = hold(t, .073, .164, .709, .921);
        p.shiftHip({.056 * sign * launch, -.087 * coil, -.217 * coil + .172 * launch - .172 * hit});
        p.shiftChest({0, .018 * coil, -.246 * coil + .151 * launch - .196 * hit});
        p.offset.z += .292 * launch;
        p.head = p.head + V3{-.047 * sign * launch, .108 * coil,
                             -.329 * coil + .187 * launch - .244 * hit + .067 * second};
        p.face = p.face + V3{11 * coil - 13 * launch + 12 * hit, sign * (9 * launch - 8 * second),
                             12 * sign * first};
        p.back.z += .078 * coil - .069 * launch;
        p.squeeze += .091 * coil - .052 * launch + .084 * hit;
        p.gaze = p.gaze + V3{.55 * sign * first, .86 * launch - .51 * hit, .87 * still};
        p.jaw += twitch(2.1 * t - 1.517);
        closeEyes(p, .958 * coil + .953 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., reply = i == hand ? first : second;
            p.shiftPaw(i, {s * .109 * launch, -.134 * launch, .243 * launch});
            p.shiftPaw(i + 2, {s * .131 * launch, .174 * launch, .179 * launch});
            p.legs[i].toe.x += 32 * launch;
            p.legs[i + 2].toe.x += 26 * launch;
            p.ears[i] = p.ears[i] + V3{-41 * coil - 33 * launch + 14 * reply,
                                       s * (17 * coil + 28 * reply), s * 9 * hit};
        }
        follow(.67 * launch, -.72 * sign * hit);
    }

    // Both hands move in front of the cheeks. A single eye can open
    // through the gap without a hand ever piercing the face.
    void peekaboo() {
        const double lift = hold(t, .084, .276, .774, .942);
        const double hide = hold(t, .132, .273, .627, .717);
        const double first = arc(t, .334, .418, .488);
        const double second = arc(t, .488, .557, .635);
        const double reveal = arc(t, .625, .721, .831);
        const double peek = sign * (first - second);
        const double settle = arc(t, .819, .919, .986);
        p.shiftHip({-.052 * peek, .096 * lift, -.247 * lift});
        p.shiftChest({.062 * peek, .572 * lift, .112 * lift + .087 * reveal - .081 * settle});
        p.head = p.head + V3{.098 * peek, .663 * lift, .019 * hide + .214 * reveal - .09 * settle};
        p.face = p.face + V3{7 * hide - 9 * reveal, -13 * peek, 7 * peek};
        p.gaze = p.gaze + V3{.68 * peek, .417 * reveal, .94 * reveal};
        p.jaw += .429 * reveal;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double peekThrough = i == hand ? first : second;
            const double open = detail::eased(.616, .723, t);
            const double eye = hide * (1 - peekThrough);
            p.blink[i] += (1 - p.blink[i]) * eye;
            const double spread = .383 * open + .239 * peekThrough;
            paw(i, lift,
                {s * (.273 + spread) + .063 * peek, -.762 + .328 * open,
                 1.461 + .146 * reveal - .207 * peekThrough},
                {58 - 137 * open, -s * 14 * eye, 17 * s * open}, .163);
            p.ears[i].y += s * (14 * hide - 11 * peekThrough);
        }
        follow(.19 * lift + .51 * reveal, .72 * lift - .443 * peek);
    }

    void clap() {
        const double ready = hold(t, .084, .227, .824, .968);
        const double first = arc(t, .221, .32, .403);
        const double next = arc(t, .415, .52, .599);
        const double last = arc(t, .629, .76, .861);
        const double meet = first + next + last;
        const double nod = arc(t, .294, .371, .471) + arc(t, .508, .579, .664) + arc(t, .744, .812, .91);
        p.shiftHip({.043 * sign * (first - next), .105 * ready, -.247 * ready});
        p.shiftChest({0, .526 * ready, .106 * ready - .062 * meet});
        p.head = p.head + V3{.038 * sign * (first - next), .569 * ready, .195 * ready - .063 * nod};
        p.face = p.face + V3{11 * nod, -8 * sign * (first - next), 5 * sign * ready};
        p.gaze.y -= .479 * meet;
        p.jaw += .246 * last;
        p.squeeze += .027 * meet;
        closeEyes(p, .87 * nod);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            paw(i, ready, {s * (.858 - .684 * meet), -.471 - .181 * meet, 1.198 - .175 * meet},
                {-68 + 74 * meet, s * (9 + 74 * meet), 13 * s * (1 - meet)}, .127);
            p.ears[i].x += 12 * meet - 11 * nod;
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
        const double glance = sign * (spy - hide);
        p.shiftHip({.047 * glance, .117 * up - .055 * scoop, -.245 * up});
        p.shiftChest({.129 * glance, .475 * up - .37 * scoop, -.157 * scoop + .109 * hug});
        p.head = p.head + V3{.173 * glance, .582 * up - .464 * scoop, -.241 * scoop + .098 * hug};
        p.face = p.face +
                 V3{14 * scoop - 11 * hug, sign * (11 * spy - 14 * hide), sign * (19 * spy + 31 * hide)};
        p.bodyTwist += 12 * glance;
        p.gaze = p.gaze + V3{.82 * sign * (spy + hide), -.68 * scoop, .83 * clasp};
        closeEyes(p, .914 * arc(t, .439, .521, .587));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, up,
                {s * (.397 - .196 * clasp) + sign * (.151 * scoop - .328 * hide),
                 -.584 - .51 * scoop + .124 * hug + .178 * hide,
                 .857 - .346 * scoop + .178 * hug - .208 * hide},
                {37 - 24 * hide, s * 52 * clasp, -sign * 37 * hide}, .059);
            p.ears[i].z += 13 * glance;
        }
        follow(.24 * clasp + .36 * hide, .55 * glance);
    }

    void scheme() {
        const double up = hold(t, .038, .276, .806, .946);
        const double rub = hold(t, .272, .34, .618, .704);
        const double beat = swing((t - .324) * 9) * rub;
        const double lean = sign * (arc(t, .078, .204, .313) - arc(t, .294, .412, .524));
        const double idea = arc(t, .641, .731, .829);
        const double grin = hold(t, .57, .694, .782, .921);
        p.shiftHip({-.044 * lean, .126 * up, -.25 * up});
        p.shiftChest({.039 * lean, .477 * up, .091 * up - .044 * rub});
        p.head = p.head + V3{.063 * lean, .563 * up, .069 * up - .093 * rub + .12 * idea};
        p.face = p.face + V3{14 * rub - 16 * idea, 9 * lean, 18 * lean + 8 * sign * grin};
        p.gaze = p.gaze + V3{.87 * lean, -.428 * rub, .96 * idea};
        p.squeeze += .047 * rub - .034 * idea;
        p.jaw += .41 * grin;
        const double reveal = hold(t, .634, .731, .784, .883);
        closeEyes(p, .436 * rub + .77 * idea);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double point = i == hand ? reveal : 0;
            paw(i, up,
                {s * (.217 + .444 * point), -.671 + .053 * s * beat + .104 * point,
                 .878 + .146 * s * beat + .497 * point},
                {36 + 13 * s * beat - 103 * point, s * (64 - 48 * point), -s * 14}, .138);
            p.ears[i].y += s * (17 * rub - 14 * idea);
        }
        follow(.183 * up + .437 * idea, .458 * up + .447 * lean);
    }

    // Raise the sternum over the heels. The arms open before each bounce,
    // the pads touch at the top, then the knees take the landing.
    void happyClaps() {
        const double rise = hold(t, .108, .247, .811, .941);
        const double ready = hold(t, .121, .236, .819, .939);
        const double dip = arc(t, .022, .107, .222);
        const double settle = arc(t, .87, .944, .998);
        double jump = 0, press = 0, nod = 0, land = 0, rock = 0, reach = 0;
        for (int k = 0; k < 5; ++k) {
            const double when = .28 + k * .12;
            const double u = t - when;
            const double size = k == 4 ? 1.21 : k == 0 ? 1.08 : k == 2 ? 1. : .87;
            const double up = arc(u, -.048, 0, .052);
            jump += up * size;
            press += hold(u, -.054, -.006, .006, .056);
            land += arc(u, .033, .062, .097) * size;
            nod += arc(u, -.012, .021, .058);
            rock += (k % 2 ? -sign : sign) * arc(u, -.059, 0, .061);
            reach += up * (k == 4 ? .084 : -.038 * (k % 2));
        }
        const double sink = .136 * land + .212 * dip + .081 * settle;
        const double curl = .383 * rise * (1 - rise);
        p.offset.z += .169 * jump;
        p.shiftHip({.026 * rock, .085 * rise, -.104 * rise - sink});
        p.shiftChest({.071 * rock, .724 * rise - curl, .538 * rise + curl - sink + .044 * jump});
        p.head = p.head + V3{.087 * rock, .766 * rise - curl,
                             .547 * rise + curl - sink + .056 * jump - .042 * nod};
        p.face = p.face + V3{9 * nod - 10 * jump + 8 * dip, 11 * rock, 5 * rock};
        p.back.y -= .052 * rise;
        p.bodyTwist += 6 * rock;
        p.squeeze += .067 * land + .068 * dip - .031 * jump;
        p.gaze = p.gaze + V3{.446 * rock, .56 * jump, .855 * rise};
        p.jaw += .103 * rise + .419 * jump;
        closeEyes(p, .93 * dip + .96 * arc(t, .333, .398, .453) + .94 * arc(t, .68, .751, .816) +
                         .73 * settle);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, ready,
                {s * (.838 - .6665 * press) + .047 * rock, -.192 - .236 * press,
                 1.383 - .165 * press - .139 * land + reach},
                {-109 + 113 * press, s * (9 + 74 * press), s * 19 * (1 - press)}, .099);
            p.shiftPaw(i + 2, {.063 * s * jump, .038 * jump, .074 * jump});
            p.legs[i + 2].toe.x += 13 * jump;
            p.ears[i].y += s * (9 * nod + 8 * land);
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
            const double lag = swing(t * 3.1 - .47 * u);
            const double pitch = .045 + 1.342 * eased(.13, .97, u) + .11 * lag;
            const double yaw = .66 + 1.24 * u - .193 * lag;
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
        p.shiftHip({.042 * lean, .047 * push, -.159 * push - .089 * skid});
        p.shiftChest({.038 * lean, .238 * push - .023 * skid,
                      .271 * rise - .117 * seek - .124 * skid - .087 * catchIt});
        p.head = p.head + V3{.101 * lean, .431 * push - .023 * splat,
                             .311 * rise - .114 * seek - .224 * skid - .114 * catchIt + .102 * peek};
        p.face =
            p.face + V3{-11 * rise + 7 * splat + 11 * catchIt, 16 * lean, 18 * sign * (seek - peek)};
        p.gaze = p.gaze + V3{.72 * sign * (seek - peek), .83 * push - .94 * catchIt, .93 * push};
        p.jaw += .367 * push + .113 * catchIt;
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
        tail(-19 * lean, 16 * push, 1.65, -9 * catchIt);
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
        p.shiftHip({-.066 * sway, .036 * note, -.194 * call - .079 * yip});
        p.shiftChest({.063 * sway, .171 * call, .092 * note - .171 * draw - .085 * breath});
        p.head = p.head + V3{.249 * sway - .073 * sign * proud, .335 * call + .083 * yip,
                             .214 * note - .231 * draw - .206 * breath + .027 * tremolo};
        p.face = p.face + V3{-39 * call + 14 * draw - 26 * yip + 7 * breath - 3 * tremolo,
                             12 * sway - 13 * sign * proud, 14 * sway + sign * (17 * yip - 9 * draw)};
        p.bodyTwist -= 7 * sway;
        p.gaze = p.gaze + V3{.61 * sign * proud, .87 * note, .87 * (draw + yip)};
        p.back.z += .107 * draw - .064 * call;
        p.jaw += .9 * call + .079 * tremolo + .816 * yip + .421 * proud;
        p.squeeze += .06 * draw - .061 * call + .051 * breath;
        closeEyes(p, .989 * hold(t, .263, .338, .522, .628) + .78 * yip);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.ears[i] = p.ears[i] + V3{-21 * note + 16 * breath, s * (15 * draw + 9 * call),
                                       s * (11 * yip - 14 * draw)};
        }
        tail(11 * sway, 26 * (proud + .53 * note), 4.31, 6 * note);
    }

    // A wet-dog shake starts at the nose. The ribs, haunches and
    // free ends of the ears follow successively later, then overshoot.
    void turboShake() {
        const auto shake = [&](double delay) {
            const double x = t - delay - .136;
            return sign * hold(x, -.012, .085, .384, .516) * swing(x * (6.1 + 3.28 * x));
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
        const double tilt = sign * (wind - echo);
        p.shiftHip({.088 * seat, -.026 * still, -.082 * still});
        p.shiftChest({.111 * ribs, .039 * still, -.079 * still + .047 * ribs * ribs});
        p.head = p.head + V3{.222 * shakeHead - .117 * tilt, -.136 * still,
                             -.121 * still + .096 * echo + .051 * shakeHead * shakeHead};
        p.face = p.face + V3{11 * wind - 12 * echo + 4 * ribs, 27 * shakeHead - 21 * tilt,
                             28 * shakeHead - 14 * tilt};
        p.bodyTwist += 17 * ribs;
        p.haunchTwist += 14 * seat;
        p.back.x -= .087 * seat;
        p.gaze = p.gaze + V3{-.78 * tilt, .49 * echo, .834 * echo};
        p.jaw += .161 * still + .646 * echo;
        p.squeeze += .063 * still;
        closeEyes(p, .98 * hold(t, .106, .179, .578, .664) + .935 * blink);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double recoil = i == hand ? echo : blink;
            p.ears[i] = p.ears[i] + V3{10 * s * ears - 13 * still,
                                       29 * ears + s * (17 * recoil + 9 * still), 21 * ears};
        }
        tail(29 * tip - 8 * tilt, 14 * echo, 4.4, 7 * still);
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
        double laugh = 0, drop = 0, cant = 0;
        for (int i = 0; i < 3; ++i) {
            const double u = t - (.36 + .12 * i);
            const double peak = arc(u, -.063, 0, .057);
            laugh += peak;
            drop += arc(u, 0, .053, .112);
            cant += peak * (i == 1 ? -.68 : 1.);
        }
        const double sway = sign * (.76 * spot - .56 * chuckle - pawUp);
        p.shiftHip({-.071 * sway, -.052 * chuckle, -.083 * smile + .033 * laugh});
        p.shiftChest({.089 * sway, -.131 * pawUp, -.069 * smile - .122 * drop});
        p.head = p.head + V3{.19 * sway, .063 * laugh - .086 * drop - .026 * pawUp,
                             .127 * laugh - .184 * drop - .052 * snort + .051 * look};
        p.face = p.face + V3{-16 * laugh + 12 * drop + 9 * snort,
                             sign * (17 * spot - 13 * cant - 15 * snort + 10 * look),
                             sign * (19 * spot - 13 * chuckle + 16 * pawUp)};
        p.gaze = p.gaze + V3{sign * (.94 * spot - .84 * look), -.526 * snort, .879 * spot + .932 * look};
        p.jaw += .343 * smile + .582 * laugh + .415 * snort;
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
        follow(.239 * smile + .411 * laugh + .225 * pawUp, .462 * sway + .24 * cant);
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
            step[i] += arc(u, -.104, -.018, .053);
            accent[i] += arc(u, -.112, 0, .134);
            after[i] += arc(u, -.031, .056, .106);
        }
        const double lead = accent[0] - accent[1];
        const double beat = step[0] - step[1];
        const double push = after[0] + after[1];
        const double turn = lead + sign * .872 * stop;
        p.shiftHip({.093 * beat, .036 * groove, -.089 * start + .034 * groove - .065 * push});
        p.shiftChest({-.126 * beat, .076 * groove, -.085 * start + .078 * groove - .083 * push});
        p.head = p.head + V3{-.227 * turn, .085 * groove,
                             -.136 * start + .138 * groove - .109 * push + .082 * stop - .086 * nod};
        p.face = p.face + V3{-8 * groove + 8 * push + 9 * nod, -17 * turn, 14 * turn};
        p.gaze = p.gaze + V3{.731 * turn, .56 * stop, .624 * groove + .861 * stop};
        p.bodyTwist -= 14 * beat;
        p.haunchTwist += 13 * beat;
        p.jaw += twitch(2.42 * t - .197) + twitch(2.42 * t - 1.78);
        p.squeeze += .063 * push;
        closeEyes(p, .961 * arc(t, .367, .471, .57) + .897 * nod);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., out = accent[i] + (i == hand ? stop : 0);
            p.shiftPaw(i, {s * .264 * step[i], -.167 * step[i], .327 * step[i]});
            p.legs[i].toe.x -= 54 * step[i];
            p.ears[i] = p.ears[i] + V3{-34 * out + 9 * after[i], s * (44 * out - 10 * accent[1 - i]),
                                       s * (14 * out - 18 * after[i])};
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
        const double sway = sign * (foot - .643 * recover);
        const double hands = hold(t, .158, .301, .788, .916);
        const double fold = hold(t, .59, .749, .782, .921);
        const double shy = arc(t, .648, .79, .908);
        const double curl = tower * (1 - tower) * .313;
        const double down = .196 * crouch + .184 * fold + .096 * recover;
        p.shiftHip({-.176 * sway, .087 * hands, -.094 * tower - down});
        p.shiftChest({-.193 * sway, .743 * tower + .381 * fold - curl,
                      .548 * tower + .065 * pop + .251 * fold + curl - down});
        p.head = p.head + V3{-.226 * sway + .077 * sign * peek, .797 * tower + .412 * fold - curl,
                             .514 * tower + .061 * pop + .32 * fold + curl - down - .061 * shy};
        p.face = p.face + V3{-13 * pop + 13 * shy, 18 * sign * (peek - shy) - 14 * sway,
                             18 * sign * (peek - shy) + 9 * sway};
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
            p.ears[i].y += s * (17 * fold - 12 * pop + 11 * flap);
        }
        p.shiftPaw(hand + 2, {.174 * sign * foot, .085 * foot, .234 * foot});
        p.legs[hand + 2].toe.x -= 21 * foot;
        follow(.191 * hands + .461 * foot + .396 * pop, .559 * hands - .686 * sway);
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
        double strum = 0, nod = 0, fret = 0;
        for (int i = 0; i < 4; ++i) {
            const double u = t - (.31 + .12 * i);
            strum += arc(u, -.043, .018, .071);
            nod += arc(u, -.023, .038, .092);
            fret += (i % 2 ? -1 : 1) * arc(u, -.064, 0, .084);
        }
        const double side = sign * (.45 * fret + .73 * play - .79 * solo);
        const double curl = .259 * up * (1 - up);
        p.shiftHip({.061 * side, .093 * up, -.224 * up - .084 * wind});
        p.shiftChest(
            {-.099 * side, .586 * up - curl, .361 * up + curl - .132 * wind + .127 * solo - .138 * bow});
        p.head = p.head + V3{-.163 * side, .673 * up - curl,
                             .351 * up + curl - .123 * wind - .139 * nod + .194 * solo - .201 * bow};
        p.bodyTwist -= 14 * side;
        p.face = p.face + V3{16 * nod + 11 * bow - 23 * solo, -13 * side - sign * 13 * solo,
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
            {-sign * (.163 + .243 * strum + .509 * solo), -.569 + .118 * strum + .157 * solo,
             1.103 - .533 * strum + .294 * solo},
            {49 * strum - 18 - 76 * solo, -29 * sign, -sign * 18 * strum}, .153);
        p.ears[hand].x -= 14 * strum;
        p.ears[1 - hand].y += sign * (11 * nod - 13 * solo);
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
        const double first = arc(t, .264, .309, .39);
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
        p.shiftHip({-.038 * look, .104 * up, -.219 * up - .044 * catchIt});
        p.shiftChest({.071 * look, .613 * up - curl, .39 * up + curl + .047 * lift - .086 * catchIt});
        p.head = p.head + V3{.169 * look, .709 * up - curl,
                             .401 * up + curl + .135 * arcUp - .094 * catchIt - .078 * wrap};
        p.face = p.face + V3{12 * up - 19 * arcUp + 6 * catchIt, -12 * look, 18 * look};
        p.gaze = p.gaze + V3{.819 * gaze, -.77 * up + 1.043 * arcUp, .894 * up};
        p.bodyTwist += 9 * look;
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
                 .867 + .129 * offer + .173 * send - .161 * land + .138 * wrap},
                {-146 + 37 * send + 83 * wrap, s * (6 + 43 * wrap), -s * (13 + 13 * send)}, .147);
            p.ears[i] = p.ears[i] + V3{13 * land - 18 * send, 11 * s * wrap, 13 * gaze};
        }
        lowSweep(up, .063 * arcUp + .107 * catchIt, -.791 * look);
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
        const double curl = .271 * sit * (1 - sit);
        p.shiftHip({-.053 * turn, .104 * sit, -.241 * sit + .064 * fan});
        p.shiftChest(
            {.053 * turn, .376 * sit - curl, .253 * sit + curl - .061 * pat + .111 * fan - .095 * bow});
        p.head = p.head + V3{.066 * turn, .597 * sit - curl + .05 * both,
                             .268 * sit + curl - .068 * pat + .189 * fan - .133 * bow};
        p.face = p.face + V3{7 * sit - 14 * fan + 8 * bow, 13 * turn - 12 * sign * fan, 11 * turn};
        p.gaze = p.gaze + V3{.79 * turn, .7 * fan - .566 * sit, .968 * fan};
        p.bodyTwist += 9 * turn;
        p.jaw += .22 * fan;
        p.squeeze += .034 * pat + .054 * both - .031 * fan;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., wash = i == hand ? first : next;
            const double touch = wash + both;
            const double flick = i == hand ? arc(t, .23, .319, .407) : arc(t, .418, .5, .586);
            const double sweep = touch + .114 * flick;
            p.blink[i] += (1 - p.blink[i]) * (.99 * touch + .754 * bow);
            paw(i, ready,
                {s * (.453 + .267 * sweep + .122 * flick + .504 * fan),
                 -.691 - .055 * touch + .188 * fan, .725 + .752 * sweep + .698 * fan},
                {24 + 39 * touch - 129 * fan, s * (27 + 23 * touch - 19 * fan), 16 * s * fan}, .144);
            p.ears[i] = p.ears[i] + V3{-16 * touch + 13 * fan, s * (23 * flick + 18 * both), -11 * turn};
        }
        lowSweep(.924 * sit, .376 * fan, .816 * turn);
    }

    // A ferret's invitation to play. The spine leads each crooked
    // skip, the heels kick out late, then everybody freezes.
    void warDance() {
        const double prowl = arc(t, .011, .115, .212);
        const double arch = hold(t, .076, .197, .646, .772);
        const double check = hold(t, .711, .794, .852, .968);
        const double twitch = arc(t, .814, .868, .936);
        double air = 0, bank = 0, heels = 0, hit = 0, sway = 0;
        for (int k = 0; k < 3; ++k) {
            const double u = t - (.25 + .19 * k);
            const double rise = arc(u, -.082, 0, .079);
            const double settle = arc(u, .042, .088, .128);
            const double s = k == 1 ? -sign : sign;
            air += rise * (k == 1 ? 1.15 : k == 2 ? .91 : 1.);
            bank += s * rise;
            heels += s * arc(u, -.054, .024, .078);
            hit += settle;
            sway += s * settle;
        }
        const double dip = .127 * hit + .173 * prowl;
        p.offset.z += .211 * air;
        p.shiftHip({.248 * bank + .115 * heels, -.071 * arch, .092 * air - dip});
        p.shiftChest({.361 * bank + .025 * sway, .074 * arch, -.038 * air - dip});
        p.head = p.head + V3{.509 * bank - .099 * sway - .106 * sign * check, .087 * arch,
                             -.037 * air - 1.24 * dip + .13 * check};
        p.back = p.back + V3{-.167 * bank, 0, .113 * arch + .094 * air};
        p.face = p.face + V3{-12 * air + 9 * hit, 24 * bank - 11 * sway - 18 * sign * check,
                             -29 * bank + 14 * sign * check};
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
            p.legs[i].toe.x -= 37 * air + 13 * s * bank;
            p.legs[i + 2].toe.x += 19 * air - 16 * s * heels;
            p.ears[i] = p.ears[i] + V3{-24 * air + 13 * hit, 18 * bank + 13 * s * arch, 9 * sway};
        }
        p.ears[hand].y += 21 * sign * twitch;
        lowSweep(.411 * arch, .677 * air, 1.116 * heels);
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
        const double turn = sign * curl;
        p.shiftHip({-.106 * turn, -.092 * curl, -.103 * curl + .072 * release});
        p.shiftChest({.137 * turn, .111 * curl, -.109 * curl + .087 * release});
        p.head = p.head + V3{.569 * turn - .161 * sign * release + .077 * sign * wobble,
                             .605 * curl - .127 * release, -.296 * curl + .139 * release - .071 * sniff};
        p.back = p.back + V3{-.214 * turn, 0, .117 * curl - .112 * release};
        p.face = p.face + V3{14 * sniff - 11 * release, sign * (14 * notice - 16 * curl + 17 * wobble),
                             sign * (21 * notice + 108 * curl - 21 * release + 10 * wobble)};
        p.bodyTwist += 15 * turn;
        p.haunchTwist -= 13 * turn;
        p.gaze = p.gaze + V3{sign * (.83 * notice + .458 * curl - .714 * release), -.617 * sniff,
                             .876 * release + .659 * notice};
        p.squeeze += .061 * sniff - .056 * release;
        p.jaw += .206 * release;
        p.ears[hand].x -= 23 * curl;
        p.ears[1 - hand].y += sign * (16 * release + 17 * wobble);
        closeEyes(p, .935 * arc(t, .521, .624, .681));
        paw(hand, reach, {sign * (.704 + .089 * sniff), -.589 + .029 * sniff, .298 + .039 * sniff},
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
    const double sweep = detail::eased(0, 1, u);
    const double arch = 4 * sweep * (1 - sweep);
    const double keep = detail::eased(.698, .798, phase);
    const double along = sweep + (.5 - sweep) * keep;
    return a + (b - a) * along +
           V3{0, -.091 - .492 * arch - .021 * keep, .241 + .638 * arch - .056 * keep};
}

inline void roamAct(Pose &p, const SCModel &m, int kind, double phase, double side) {
    if (!(phase > 0 && phase < 1) || !std::isfinite(side) || roamActSpecies(kind) < 0 ||
        roamActSpecies(kind) != static_cast<int>(m.species))
        return;
    const double aim = std::clamp(side, -1., 1.);
    roam_act_detail::Take a{{p, m, m.species == SCSpeciesFox, aim < 0 ? 1 : 0, phase, aim,
                             aim < 0 ? -1. : 1., wild_detail::hold(phase, 0, .163, .843, 1)}};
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
    }
    a.finishPose();
    if (kind == 17) {
        // These short ears still have room to stand on the top beats.
        for (auto &ear : p.ears)
            ear.x += .61 * std::max(0., -17. - ear.x) * a.weight;
    }
}
} // namespace shadow
