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

inline const Entry &entry(int k) {
    static constexpr Entry acts[] = {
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
    };
    return acts[k > 0 && k <= 16 ? k : 0];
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
    }
    a.finishPose();
}
} // namespace shadow
