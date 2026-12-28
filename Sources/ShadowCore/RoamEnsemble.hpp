#pragma once
#include "WildGreetings.hpp"

namespace shadow::roam_ensemble {
using detail::eased;
using wild_detail::arc;
using wild_detail::closeEyes;
using wild_detail::hold;
using wild_detail::swing;
using wild_detail::twitch;

// The four pads start at the live idle locations. Only raised paws receive
// targets. Shoulder, elbow and hock fitting happens once in finishPose().
struct Act : wild_greeting::Greeting {
    // A small answer to a glance or footfall, travelling base to tip.
    // Rotate live links so short tails and curled coats keep their own shape.
    void ripple(double lean, double wag, double beats, double lift = 0) {
        V3 from{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const V3 old = p.tail[j], link = old - from;
            const double bend = (lean + wag * swing(beats * t - .32 * u)) * (.41 + .59 * u);
            to = to + matrix(turnBy(lift * (.65 + .35 * u), .63 * bend, -.77 * bend)) * link;
            p.tail[j] = to;
            from = old;
        }
    }
    // Preserve a generous arc in a thick brush. Articulate from the root
    // instead of accelerating the entire tip on a change of balance.
    void sweep(double dip, double lift, double sway) {
        V3 from{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const double wave = swing(2.17 * t - .34 * u);
            const double lead = hold(t, .023 * u, .208 + .042 * u, .748 + .04 * u, .976 + .024 * u);
            const double yaw = .659 + 1.917 * u + .301 * sway * (.51 + .49 * u) + .089 * wave;
            const double pitch =
                -.092 - .279 * dip + .522 * eased(.39, .959, u) + .084 * wave + lift * (.71 + .29 * u);
            const V3 goal{std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch),
                          std::sin(pitch)};
            const V3 old = p.tail[j], link = old - from;
            const double span = length(link);
            to = to + sprint_detail::direction(link * (1 - lead) + goal * (span * lead)) * span;
            from = old;
            p.tail[j] = to;
        }
    }

    // Test a loose object with one toe. The gaze drops after the second
    // pass, the body cranes over the ledge, then plays innocent.
    void gravity() {
        const double study = arc(t, .023, .142, .281);
        const double toe = hold(t, .078, .206, .548, .699);
        const double tap = arc(t, .188, .261, .322);
        const double wind = arc(t, .289, .368, .436);
        const double shove = hold(t, .373, .465, .503, .604);
        const double tip = hold(t, .378, .533, .667, .824);
        const double fall = hold(t, .467, .579, .68, .798);
        const double caught = hold(t, .675, .807, .864, .987);
        const double away = sign * (.46 * study - .73 * toe + tip + .41 * fall);
        p.shiftHip({-.061 * sign * toe, .037 * study, -.146 * caught + .071 * tip});
        p.shiftChest({.098 * away, -.067 * tip, -.159 * tip - .056 * tap + .066 * caught});
        p.head = p.head + V3{.182 * away, -.165 * tip + .059 * wind,
                             -.096 * study - .193 * tip - .108 * fall + .092 * caught};
        p.back.z += .053 * tip;
        p.face =
            p.face + V3{11 * study + 9 * tip + 13 * fall - 8 * caught,
                        sign * (19 * study - 11 * toe - 18 * caught), sign * (17 * tip - 16 * caught)};
        p.gaze = p.gaze + V3{sign * (.72 * study + .846 * tip - .703 * caught), -.913 * fall - .39 * tap,
                             .934 * caught + .671 * study};
        p.ears[hand].z += 19 * sign * (tap + shove);
        p.ears[1 - hand].x -= 26 * tip;
        p.jaw += .261 * fall;
        closeEyes(p, .993 * arc(t, .674, .726, .786));
        paw(hand, toe,
            {sign * (.327 + .246 * tap + .606 * shove), -.84 - .267 * tip + .086 * wind,
             .517 - .151 * tap + .102 * wind - .201 * shove - .066 * fall},
            {38 - 47 * shove - 16 * tap, -21 * sign * shove, sign * (39 * shove - 22 * wind)}, .151);
        ripple(18 * away, 14 * wind + 8 * caught, 2.7);
    }

    // A careful dip, a late recoil and three diminishing flicks.
    void rain() {
        const double nose = arc(t, .018, .225, .332);
        const double test = hold(t, .036, .18, .642, .821);
        const double jerk = arc(t, .236, .343, .487);
        const double wait = hold(t, .315, .43, .61, .79);
        const double place = arc(t, .684, .803, .932);
        double wrist = 0, shoulder = 0, ear = 0;
        for (int k = 0; k < 3; ++k) {
            const double u = t - (.38 + .12 * k), size = 1. - .132 * k;
            shoulder += size * arc(u, -.071, -.023, .04);
            wrist += size * arc(u, -.053, 0, .058);
            ear += size * arc(u, -.025, .033, .089);
        }
        const double sting = arc(t, .156, .237, .311);
        p.shiftHip({-.083 * sign * test, .069 * jerk, -.092 * jerk + .036 * nose});
        p.shiftChest({-.151 * sign * test, .063 * wait - .119 * nose,
                      -.176 * nose + .111 * jerk + .039 * shoulder - .11 * place});
        p.head = p.head + V3{sign * (.076 * nose - .243 * test + .084 * place),
                             .141 * jerk - .166 * nose, -.193 * nose + .198 * jerk - .137 * place};
        p.bodyTwist -= 11 * sign * shoulder;
        p.face = p.face + V3{13 * nose - 14 * jerk + 8 * wait + 8 * place,
                             sign * (13 * wrist - 18 * jerk), sign * (27 * wait + 11 * place)};
        p.gaze =
            p.gaze + V3{sign * (.817 * wait + .463 * nose), -.853 * nose - .697 * place, .97 * jerk};
        p.ears[hand].y += 26 * sign * (jerk + .38 * ear);
        p.ears[1 - hand].x -= 24 * jerk + 8 * ear;
        p.jaw += .368 * jerk;
        closeEyes(p, .968 * arc(t, .24, .287, .354) + .816 * arc(t, .581, .645, .727));
        paw(hand, test,
            {sign * (.46 + .393 * wrist), -.772 + .278 * wrist - .121 * nose,
             .511 - .284 * sting + .347 * shoulder + .093 * wrist},
            {28 - 91 * wrist - 29 * sting, 19 * sign * shoulder, 58 * sign * wrist}, .11);
        ripple(-21 * sign * jerk, 17 * wait, 3.47);
    }

    // The outside hip sits before the rear foot comes around the flank.
    // Four short scratches, then a single loose shake through both ears.
    void itch() {
        const double hear = arc(t, .021, .115, .233);
        const double sit = hold(t, .075, .265, .649, .891);
        const double pawUp = hold(t, .153, .302, .654, .809);
        const double turn = hold(t, .161, .291, .64, .766);
        const double shake = swing((t - .704) * 6.35) * hold(t, .676, .726, .812, .928);
        const double flap = swing((t - .736) * 6.35) * hold(t, .701, .75, .835, .934);
        double hit = 0, nod = 0;
        for (int i = 0; i < 4; ++i) {
            const double u = t - (.33 + .1 * i);
            hit += arc(u, -.044, 0, .051);
            nod += arc(u, -.032, .022, .066);
        }
        p.shiftHip({-.056 * sign * sit, -.052 * sit, -.272 * sit + .046 * hit});
        p.shiftChest({-.043 * sign * turn, .115 * sit, -.086 * sit - .033 * nod});
        p.head = p.head + V3{sign * (.053 * turn + .127 * shake), .213 * sit,
                             -.206 * turn + .04 * hit + .058 * hear};
        p.face = p.face + V3{-8 * sit + 7 * nod, sign * (18 * hear + 21 * turn - 8 * hit + 18 * shake),
                             sign * (-22 * turn + 23 * shake)};
        p.gaze.x += sign * (.89 * hear - .69 * turn);
        p.back.z += .091 * sit;
        p.jaw += .626 * turn + .194 * hit;
        p.bodyTwist -= 7 * sign * sit;
        closeEyes(p, .97 * hold(t, .273, .357, .621, .729) + .796 * arc(t, .743, .804, .88));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.ears[i] = p.ears[i] + V3{(i == hand ? 18 * nod - 17 * hear : 0), s * 13 * sit + 26 * flap,
                                       17 * sign * flap};
        }
        paw(hand + 2, pawUp, {sign * (.807 - .016 * hit), .016 - .123 * hit, .604 + .288 * hit},
            {-23 - 31 * hit, sign * 24, sign * 18}, -.173 * sign);
        ripple(13 * sign * sit, 23 * turn + 14 * hear, 3.63, 6 * sit);
    }

    // Cup the chin in two front paws and slowly go heavy. One ear perks
    // first, then the eyes open for a hopeful look.
    void shelf() {
        const double ask = arc(t, .017, .141, .241);
        const double up = hold(t, .087, .316, .764, .943);
        const double hands = hold(t, .14, .346, .761, .917);
        const double nest = hold(t, .321, .434, .645, .781);
        const double sag = arc(t, .399, .557, .708);
        const double perk = arc(t, .63, .747, .857);
        const double seat = arc(t, .821, .923, .978);
        const double low = eased(1.49, 1.384, m.standing.head.z);
        const double curl = up * (1 - up) * .262;
        const double tilt = sign * (ask - sag + .643 * perk);
        p.shiftHip({.05 * tilt, .077 * up, -.253 * up - .068 * seat});
        p.shiftChest({.044 * tilt, .495 * up - curl, .317 * up - .071 * nest + curl - .073 * seat});
        p.head = p.head + V3{.088 * tilt, .598 * up - curl,
                             .323 * up - .119 * nest - .066 * sag + .062 * perk + curl - .111 * seat};
        p.face = p.face + V3{-13 * ask - 8 * perk + 8 * nest, 15 * tilt, -8 * sign * nest};
        p.gaze = p.gaze + V3{.49 * tilt, .738 * up, .95 * perk + .583 * ask};
        p.squeeze += .069 * nest;
        p.ears[hand].x += 17 * perk;
        p.ears[1 - hand].y -= 15 * sign * sag;
        closeEyes(p, .934 * arc(t, .363, .566, .716));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, hands,
                {s * (.362 - .111 * nest) + .041 * tilt, -.557 + .034 * nest - .045 * low,
                 1.006 - .117 * nest - .042 * sag + .032 * s * tilt - .146 * low},
                {-145 + 43 * nest, 24 * s, -23 * s}, .285);
        }
        ripple(-11 * tilt, 11 * nest + 25 * perk, 4.18, 8 * up);
    }

    // Tuck the nose into the broad part of the brush. The tip continues
    // round the cheek while one eye peeks out to see if anyone noticed.
    void blanket() {
        const double check = arc(t, .02, .126, .267);
        const double down = hold(t, .118, .373, .622, .877);
        const double snuggle = arc(t, .292, .452, .582);
        const double peek = arc(t, .51, .631, .751);
        const double stretch = arc(t, .696, .817, .945);
        const double curl = hold(t, .113, .353, .59, .838);
        const double side = sign * down;
        p.shiftHip({-.104 * side, -.077 * down, -.238 * down});
        p.shiftChest({.158 * side, .157 * down, -.157 * down + .066 * stretch});
        p.head = p.head + V3{sign * (.47 * down + .048 * snuggle - .044 * peek), .551 * down,
                             -.424 * down - .061 * snuggle + .096 * peek + .067 * stretch};
        p.face = p.face + V3{12 * snuggle - 11 * stretch, sign * (11 * down - 18 * peek),
                             sign * (21 * check + 78 * curl - 21 * peek)};
        p.back.x -= .139 * side;
        p.bodyTwist += 12 * side;
        p.gaze = p.gaze + V3{sign * (.84 * check - .914 * peek), .499 * peek, .735 * peek};
        const double asleep = hold(t, .211, .342, .691, .757);
        p.blink[hand] += (1 - p.blink[hand]) * asleep;
        p.blink[1 - hand] += (1 - p.blink[1 - hand]) * asleep * (1 - peek);
        p.ears[hand].x -= 27 * snuggle;
        p.ears[1 - hand].z += 24 * sign * peek;
        paw(hand, down, {sign * .624, -.43, .293}, {12, 11 * sign, 41 * sign}, .1);
        V3 from{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const V3 old = p.tail[j], link = old - from;
            const double holdTip = hold(t, .026 * u, .241 + .082 * u, .621 + .049 * u, .939 + .061 * u);
            const double turn = sign * (.833 + 1.152 * u + curl * (.21 + .762 * u));
            const double start = std::atan2(link.x, link.y);
            const double yaw = start + (turn - start) * holdTip;
            const double rest = std::atan2(link.z, std::hypot(link.x, link.y));
            const double y = -.197 + .612 * u + .194 * peek * u + .078 * swing(2.6 * t - .49 * u);
            const double crossing = sign < 0 ? 4 * holdTip * (1 - holdTip) : 0;
            const double rise = rest + (y - rest) * holdTip + crossing * (.84 + .19 * u);
            to =
                to + V3{std::sin(yaw) * std::cos(rise), std::cos(yaw) * std::cos(rise), std::sin(rise)} *
                         length(link);
            p.tail[j] = to;
            from = old;
        }
    }

    // Prance on diagonal pairs, then offer a low, extremely formal bow.
    void trot() {
        const double pre = arc(t, .011, .094, .197);
        const double holdHead = hold(t, .091, .232, .52, .687);
        const double bow = arc(t, .599, .754, .933);
        const double answer = arc(t, .763, .863, .971);
        double step[2]{}, beat[2]{};
        for (int k = 0; k < 3; ++k) {
            const int i = k % 2 ? 1 - hand : hand;
            const double u = t - (.26 + .16 * k);
            step[i] += arc(u, -.151, -.067, 0);
            beat[i] += arc(u, -.028, .008, .065);
        }
        const double diagonal = step[0] - step[1], height = step[0] + step[1];
        const double footfall = beat[0] + beat[1];
        p.shiftHip({.084 * diagonal, -.059 * bow, .058 * height - .072 * footfall + .042 * bow});
        p.shiftChest({-.099 * diagonal, -.127 * bow, .061 * holdHead - .094 * footfall - .243 * bow});
        p.head =
            p.head + V3{-.175 * diagonal + .131 * sign * answer, -.17 * bow,
                        .099 * holdHead + .049 * height - .101 * footfall - .347 * bow - .073 * pre};
        p.face =
            p.face + V3{-12 * holdHead + 16 * bow, -14 * diagonal + sign * 18 * answer, 18 * diagonal};
        p.bodyTwist -= 13 * diagonal;
        p.haunchTwist += 11 * diagonal;
        p.gaze = p.gaze + V3{-.661 * diagonal, .584 * holdHead, .822 * answer};
        closeEyes(p, .96 * arc(t, .61, .748, .829));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {s * .219 * step[i], -.457 * step[i], .419 * step[i]});
            p.shiftPaw(3 - i, {-s * .118 * step[i], .251 * step[i], .194 * step[i]});
            p.legs[i].toe.x += 37 * step[i];
            p.legs[3 - i].toe.x += 26 * step[i];
            p.ears[i] =
                p.ears[i] + V3{9 * footfall - 21 * bow, s * (16 * beat[i] + 9 * pre), 11 * diagonal};
        }
        sweep(.56 * pre, .523 * bow + .097 * height, .774 * diagonal);
    }

    // A rabbit tips onto a shoulder and stretches the upper hind foot
    // after touching down. Keep the underside ear folded along the back.
    void flop() {
        const double lean = arc(t, .023, .168, .313);
        const double roll = hold(t, .164, .417, .691, .879);
        const double curl = hold(t, .117, .304, .778, .925);
        const double toe = arc(t, .457, .593, .72);
        const double land = arc(t, .356, .444, .526);
        const double perk = arc(t, .692, .797, .909);
        const double blink = hold(t, .269, .408, .656, .766);
        const double raise = hold(t, .053, .169, .904, .984);
        p.pivot.z = .702 * raise;
        p.turn.y += sign * (76 * roll + 3 * land - 3 * toe);
        p.offset.z += .048 * curl + .034 * roll;
        p.shiftHip({-.035 * sign * lean, .052 * toe, -.133 * curl});
        p.shiftChest({-.118 * sign * lean, -.047 * toe, -.104 * curl});
        p.head =
            p.head + V3{sign * (-.143 * lean - .128 * roll), -.142 * curl, -.163 * curl + .07 * perk};
        p.face = p.face +
                 V3{7 * lean - 9 * perk, sign * (-16 * lean - 29 * roll), sign * (8 * toe + 9 * roll)};
        p.back.z += .063 * lean;
        p.squeeze += .089 * land;
        p.gaze = p.gaze + V3{-.643 * sign * lean, .561 * perk, .889 * perk};
        p.jaw += twitch(2.74 * t - 1.481);
        closeEyes(p, blink);
        for (int i = 0; i < 2; ++i) {
            const bool lower = i == hand;
            const double s = i ? -1. : 1., reach = lower ? 0 : toe;
            p.shiftPaw(i, {-s * .082 * curl, -.077 * curl - .13 * reach, .113 * curl});
            p.shiftPaw(i + 2,
                       {-s * .054 * curl, .124 * curl + .293 * reach, .137 * curl - .082 * reach});
            p.legs[i].toe.x -= 26 * curl;
            p.legs[i + 2].toe.x += 24 * curl + 12 * reach;
            p.ears[i] = p.ears[i] + V3{-(lower ? 47 : 21) * curl + 9 * perk,
                                       s * ((lower ? -19 : 11) * roll + 11 * perk), -11 * sign * roll};
        }
        follow(.071 * roll, -.513 * sign * roll);
    }

    // The wrists meet below the nose, comb up along both cheeks, then
    // part at the temples. The second pass is quicker on one side.
    void wash() {
        const double up = hold(t, .074, .259, .754, .942);
        const double hands = hold(t, .083, .26, .757, .929);
        const double first = arc(t, .154, .30, .446);
        const double next = arc(t, .425, .573, .71);
        const double chin = first + next;
        const double look = arc(t, .711, .861, .969);
        const double curl = .254 * up * (1 - up);
        p.shiftHip({-.048 * sign * next, .095 * up, -.152 * up});
        p.shiftChest({.024 * sign * next, .346 * up - curl, .303 * up + curl - .062 * chin});
        p.head = p.head +
                 V3{.044 * sign * next, .571 * up - curl, .353 * up + curl - .098 * chin + .072 * look};
        p.face = p.face + V3{9 * chin - 11 * look, sign * (8 * next - 13 * look), 9 * sign * look};
        p.gaze = p.gaze + V3{.51 * sign * look, -.787 * chin, .858 * look};
        p.jaw += twitch(2.31 * t - .604) + twitch(2.31 * t - 1.783);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., late = i == hand ? 0. : .033;
            const double part = arc(t, .294, .424, .551) + arc(t, .564, .704 + late, .837);
            const double lid = arc(t, .258, .402, .508) + arc(t, .54, .671 + late, .811);
            p.blink[i] += (1 - p.blink[i]) * lid;
            p.ears[i] = p.ears[i] + V3{-26 * chin + 9 * part, s * (21 * part - 7 * chin), s * 13 * part};
            paw(i, hands, {s * (.261 + .497 * part), -.862 + .119 * part, .915 + .515 * part},
                {34 + 17 * part, s * (44 - 19 * part), 17 * s * part}, .137);
        }
        follow(.192 * chin, .349 * sign * next);
    }

    // Two diagonal pads stay on the line. The other two swing out wide
    // like a balance pole, and the heavy brush follows the wrong way.
    void wire() {
        const double test = arc(t, .017, .108, .255);
        const double balance = hold(t, .126, .318, .534, .738);
        const double right = arc(t, .154, .329, .476);
        const double left = arc(t, .374, .516, .667);
        const double fall = arc(t, .538, .637, .747);
        const double catchIt = arc(t, .686, .763, .87);
        const double sigh = arc(t, .743, .878, .975);
        const double rock = sign * (right - left + .59 * fall);
        p.shiftHip({.123 * rock, .082 * balance, .079 * balance - .139 * catchIt});
        p.shiftChest({-.144 * rock, -.059 * balance, .05 * balance - .153 * catchIt - .089 * test});
        p.head = p.head + V3{-.296 * rock, -.105 * test, .083 * balance - .216 * catchIt - .133 * test};
        p.face =
            p.face + V3{11 * test + 13 * catchIt - 14 * sigh, -22 * rock + 9 * sign * sigh, 16 * rock};
        p.bodyTwist -= 13 * rock;
        p.haunchTwist += 13 * rock;
        p.back.z += .077 * balance;
        p.gaze = p.gaze + V3{.87 * rock, -.84 * test - .46 * balance, .94 * balance};
        p.jaw += .279 * fall + .147 * sigh;
        p.squeeze += .067 * catchIt;
        closeEyes(p, .894 * catchIt + .728 * arc(t, .866, .907, .959));
        paw(hand, balance,
            {sign * (.935 + .068 * left), -.618 + .233 * right, .752 + .317 * right - .146 * left},
            {-83, 17 * sign, 16 * sign}, .088);
        const double heel = hold(t, .211, .369, .553, .658);
        p.shiftPaw(3 - hand, {-sign * .332 * heel, .372 * heel, .314 * heel + .105 * left});
        p.legs[3 - hand].toe.x += 26 * heel;
        p.ears[hand].y += sign * 16 * right;
        p.ears[1 - hand].y -= sign * 19 * left;
        sweep(.361 * test, .298 * balance + .179 * sigh, -1.18 * rock);
    }

    // Sit in the shade and fan the cheeks. Each paw trails its elbow,
    // and the ear directly above it reacts a beat later.
    void fan() {
        const double seated = hold(t, .024, .194, .816, .961);
        const double lift = hold(t, .062, .22, .786, .918);
        const double relief = arc(t, .638, .759, .893);
        const double curl = .246 * seated * (1 - seated);
        double beat[2]{}, tip[2]{};
        for (int k = 0; k < 3; ++k) {
            const int i = k % 2 ? 1 - hand : hand;
            const double u = t - (.26 + .16 * k);
            beat[i] += arc(u, -.096, 0, .112);
            tip[i] += arc(u, -.047, .046, .151);
        }
        const double lean = beat[0] - beat[1];
        const double puff = tip[0] + tip[1];
        p.shiftHip({-.062 * lean, .094 * seated, -.221 * seated});
        p.shiftChest({.057 * lean, .564 * seated - curl, .304 * seated + .104 * relief + curl});
        p.head = p.head + V3{.151 * lean, .646 * seated - curl,
                             .336 * seated + curl + .149 * relief - .066 * puff};
        p.face = p.face + V3{-8 * seated - 16 * relief, 14 * lean, -18 * lean};
        p.gaze = p.gaze + V3{.527 * lean, .391 * lift, .652 * puff};
        p.jaw += .16 * puff + .239 * relief;
        closeEyes(p, .847 * relief);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double wipe = beat[i];
            paw(i, lift,
                {s * (.847 - .093 * wipe + .177 * relief), -.502 - .23 * wipe + .173 * relief,
                 .806 + .568 * wipe + .645 * relief},
                {-42 + 83 * wipe - 63 * relief, s * (24 + 27 * wipe), 22 * s * tip[i]}, .103);
            p.blink[i] += (1 - p.blink[i]) * .865 * tip[i];
            p.ears[i] = p.ears[i] + V3{-16 * tip[i], s * (16 * tip[i] + 8 * relief), 17 * s * tip[i]};
        }
        sweep(.743 * seated, .323 * relief, .53 * lean);
    }

    // Shade the eyes with both paws. The eyes settle on a point just
    // before the whole head turns to it. The hands fly apart on discovery.
    void scout() {
        const double lower = arc(t, .017, .124, .233);
        const double sit = hold(t, .081, .281, .778, .956);
        const double spy = hold(t, .097, .285, .623, .759);
        const double first = arc(t, .264, .398, .52), next = arc(t, .465, .568, .689);
        const double found = arc(t, .638, .741, .871);
        const double sink = arc(t, .808, .897, .983);
        const double turn = sign * (first - next);
        const double curl = .285 * sit * (1 - sit);
        p.shiftHip({-.067 * turn, .113 * sit, -.198 * sit});
        p.shiftChest({.118 * turn, .338 * sit - curl, .371 * sit + .109 * found + curl - .119 * lower});
        p.head = p.head + V3{.167 * turn, .659 * sit - curl,
                             .268 * sit + .067 * spy + .164 * found - .129 * lower - .071 * sink + curl};
        p.face = p.face + V3{8 * lower - 11 * found, 9 * turn - 13 * sign * sink, 14 * turn};
        p.gaze = p.gaze + V3{sign * (arc(t, .199, .32, .45) - arc(t, .397, .51, .634)), .713 * found,
                             .944 * found};
        p.ears[hand].z += 23 * turn;
        p.ears[1 - hand].y -= sign * (16 * first + 21 * next);
        p.jaw += .414 * found;
        closeEyes(p, .881 * arc(t, .581, .643, .706));
        const double hands = hold(t, .072, .275, .765, .935);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, hands,
                {s * (.761 + .147 * spy + .189 * found) + .121 * turn,
                 -.447 - .116 * spy + .163 * found + .041 * s * turn - .278 * 4 * hands * (1 - hands),
                 1.123 + .675 * spy - .048 * s * turn + .208 * found},
                {-53 + 68 * spy - 44 * found, 21 * s, -s * 67 * spy}, .263);
        }
        sweep(.428 * sit, .584 * found, .691 * turn);
    }

    // Hide the prize between two cupped paws. The lead hand and gaze
    // disagree on the second pass, then one pad appears beside the ear.
    void trick() {
        const double up = hold(t, .042, .211, .831, .971);
        const double hands = hold(t, .098, .224, .818, .951);
        const double one = arc(t, .212, .309, .399), two = arc(t, .398, .492, .592);
        const double handoff = one + two;
        const double high = hold(t, .318, .417, .496, .62);
        const double empty = arc(t, .525, .678, .792);
        const double behind = arc(t, .686, .821, .923);
        const double gaze = sign * (1 - 2 * high);
        const double curl = .284 * up * (1 - up);
        p.shiftHip({.044 * gaze * hands, .095 * up, -.224 * up});
        p.shiftChest(
            {-.048 * gaze * hands, .551 * up - curl, .288 * up + curl - .067 * handoff + .089 * empty});
        p.head = p.head + V3{.111 * gaze * hands - .211 * sign * behind, .651 * up - curl,
                             .282 * up + curl - .088 * handoff + .119 * empty};
        p.face = p.face + V3{11 * handoff - 13 * empty, -14 * gaze * hands + 18 * sign * behind,
                             13 * gaze * hands + 12 * sign * behind};
        p.gaze = p.gaze + V3{.94 * gaze * hands, -.881 * hands + .946 * behind, .978 * empty};
        p.jaw += .276 * empty + .201 * behind;
        closeEyes(p, .896 * arc(t, .433, .492, .541) + .744 * arc(t, .748, .798, .853));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., lifted = i == hand ? behind : 0;
            const double palm = s * gaze;
            paw(i, hands,
                {s * (.663 - .472 * handoff + .224 * empty + .206 * lifted),
                 -.508 - .084 * handoff + .257 * lifted,
                 .877 + .157 * palm * (1 - handoff) + .083 * handoff + .204 * empty + .635 * lifted},
                {-131 + 141 * handoff + 107 * lifted, s * (18 + 57 * handoff), -19 * s * (1 - handoff)},
                .144);
            p.ears[i].x -= 13 * handoff + 26 * lifted;
        }
        sweep(.438 * up, .362 * empty + .173 * behind, .616 * gaze * up);
    }

    // Roll over a shoulder, float with paddling hind feet and rock
    // back the way we came. The tail streams under the surface.
    void floatOnBack() {
        const double coil = arc(t, .027, .137, .248);
        const double roll = hold(t, .114, .362, .662, .891);
        const double curl = hold(t, .074, .241, .774, .928);
        const double justThere = hold(t, .263, .374, .646, .768);
        const double kicks = swing((t - .395) * 4.1) * hold(t, .317, .417, .597, .718);
        const double breath = arc(t, .39, .524, .66);
        const double rise = arc(t, .697, .825, .93);
        const double land = arc(t, .833, .912, .977);
        const double up = hold(t, .017, .113, .894, .994);
        p.turn.y += sign * (145 * roll + 7 * kicks);
        p.pivot.z += .807 * up;
        p.offset.z += .043 * curl + .055 * justThere - .055 * roll * roll;
        p.shiftHip({-.063 * sign * coil, .059 * justThere, -.027 * curl + .227 * justThere});
        p.shiftChest(
            {-.087 * sign * coil, -.053 * justThere, -.092 * curl + .21 * justThere - .061 * land});
        p.head = p.head + V3{-sign * (.186 * curl + .086 * justThere), -.38 * curl,
                             -.471 * curl - .109 * justThere + .038 * breath - .089 * land};
        p.face = p.face + V3{11 * coil + 41 * justThere + 8 * rise, -sign * (34 * roll - 8 * breath),
                             sign * (16 * roll - 11 * rise)};
        p.gaze = p.gaze + V3{.63 * sign * rise, .591 * justThere, .736 * rise};
        p.squeeze += .081 * coil + .051 * land;
        closeEyes(p, .879 * arc(t, .082, .177, .298) + .971 * arc(t, .427, .53, .66));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., k = s * sign * kicks;
            p.shiftPaw(i, {-s * .093 * curl, .182 * curl, .18 * curl + .035 * breath});
            p.shiftPaw(i + 2, {-.061 * s * curl, .117 * curl + .176 * k, .183 * curl - .094 * k});
            p.legs[i].toe.x += 46 * curl;
            p.legs[i + 2].toe.x += 19 * curl + 27 * k;
            p.ears[i] = p.ears[i] + V3{-21 * curl, -11 * s * curl, -12 * sign * kicks};
        }
        V3 from{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const auto old = p.tail[j], link = old - from;
            const double n = length(link);
            const double yaw = sign * (-.43 - 1.86 * u + .117 * kicks);
            const double pitch = -.118 + .127 * swing(2.65 * t - .22 * u);
            const double toward = hold(t, .013, .226, .765, .994);
            const double start = std::atan2(link.x, link.y);
            const double x = start + (yaw - start) * toward;
            const double rest = std::atan2(link.z, std::hypot(link.x, link.y));
            const double cross = sign > 0 ? 4 * toward * (1 - toward) : 0;
            const double z = rest + (pitch - rest) * toward + .974 * cross;
            to = to + V3{std::sin(x) * std::cos(z), std::cos(x) * std::cos(z), std::sin(z)} * n;
            from = old;
            p.tail[j] = to;
        }
    }

    // Two shallow scoops, then a toss of both palms. Eyes shut a
    // fraction after the paws reach their highest point.
    void splash() {
        const double study = arc(t, .024, .14, .256);
        const double down = hold(t, .063, .21, .482, .639);
        const double high = arc(t, .488, .641, .816);
        const double settle = arc(t, .718, .831, .946);
        const double recoil = arc(t, .628, .733, .874);
        const double scoop[2] = {arc(t, .128, .26, .378), arc(t, .302, .436, .539)};
        const double lean = sign * (scoop[0] - scoop[1]);
        p.shiftHip({.094 * lean, -.086 * down + .049 * high, -.117 * down - .184 * high});
        p.shiftChest(
            {-.107 * lean, -.123 * down + .302 * high, -.219 * down + .19 * high - .085 * settle});
        p.head = p.head + V3{-.154 * lean, -.211 * down + .423 * high,
                             -.264 * down + .231 * high - .148 * settle};
        p.face = p.face + V3{13 * down - 23 * high + 12 * settle, 16 * lean + 11 * sign * recoil,
                             9 * lean - 12 * sign * recoil};
        p.gaze = p.gaze + V3{.613 * lean, -.792 * down + .858 * high, .673 * high + .627 * study};
        p.bodyTwist += 16 * lean;
        p.jaw += .184 * high;
        p.squeeze += .061 * recoil;
        closeEyes(p, .978 * recoil + .67 * arc(t, .858, .895, .963));
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., draw = scoop[i == hand ? 0 : 1];
            const double lift = std::max(draw, high);
            const double reach =
                arc(t, i == hand ? .117 : .295, i == hand ? .18 : .356, i == hand ? .29 : .462);
            p.shiftPaw(i, {s * (.307 * draw + .576 * high), -.297 * draw - .179 * high - .284 * reach,
                           .221 * draw + .094 * reach + 1.074 * high});
            p.legs[i].toe.x -= 71 * draw + 97 * high;
            p.legs[i].toe.y += 16 * s * lift;
            p.ears[i].y += 16 * s * recoil;
        }
        sweep(.312 * down, .297 * high, .69 * lean);
    }

    // Duck under a low gap. The head threads through first, followed
    // by the spine and the tail. The nose pops up on the other side.
    void limbo() {
        const double inspect = arc(t, .012, .102, .219);
        const double head = hold(t, .087, .238, .523, .711);
        const double ribs = hold(t, .143, .319, .548, .726);
        const double hips = hold(t, .24, .418, .607, .796);
        const double wiggle = swing((t - .342) * 3.72) * hold(t, .229, .386, .608, .716);
        const double answer = swing((t - .442) * 3.72) * hold(t, .304, .486, .667, .815);
        const double pop = arc(t, .581, .718, .869);
        const double miss = arc(t, .741, .853, .966);
        const double s = sign * (inspect - .73 * head + .727 * wiggle);
        p.shiftHip({.178 * sign * answer, -.116 * hips, -.232 * hips});
        p.shiftChest({.153 * sign * wiggle, -.106 * ribs, -.299 * ribs + .072 * pop});
        p.head = p.head + V3{.211 * s, -.332 * head, -.493 * head + .243 * pop - .127 * miss};
        p.back = p.back + V3{-.078 * sign * answer, 0, -.064 * hips + .041 * pop};
        p.bodyTwist += 12 * sign * wiggle;
        p.haunchTwist -= 13 * sign * answer;
        p.face = p.face + V3{6 * head - 21 * pop + 13 * miss, 21 * s - 16 * sign * pop,
                             17 * s - 13 * sign * miss};
        p.gaze = p.gaze + V3{.85 * s, .696 * head + .665 * pop, .915 * pop};
        p.squeeze += .122 * head - .061 * pop;
        p.jaw += .247 * pop;
        closeEyes(p, .939 * miss);
        for (int i = 0; i < 2; ++i) {
            const double d = i ? -1. : 1.;
            p.ears[i] = p.ears[i] + V3{-29 * head + 12 * miss, 17 * d * head, -13 * s};
        }
        sweep(.358 * hips, .506 * inspect + .451 * miss, 1.428 * sign * answer);
    }

    // Try twice to stay awake, sink into the forepaws, then snap
    // entirely alert. The head bobs once more on returning to idle.
    void snooze() {
        const double first = arc(t, .048, .219, .293);
        const double second = arc(t, .302, .397, .466);
        const double drop = hold(t, .429, .568, .648, .761);
        const double nod = .741 * first + second;
        const double doze = hold(t, .144, .454, .651, .754);
        const double jolt = arc(t, .668, .767, .89);
        const double sway = sign * (first - second - drop + .681 * jolt);
        const double settle = arc(t, .789, .858, .974);
        p.shiftHip({-.046 * sway, -.126 * doze, -.192 * doze + .052 * jolt});
        p.shiftChest({.063 * sway, -.087 * drop, -.105 * nod - .323 * drop + .1 * jolt - .114 * settle});
        p.head = p.head +
                 V3{.131 * sway, -.273 * drop, -.219 * nod - .642 * drop + .154 * jolt - .144 * settle};
        p.face = p.face + V3{21 * nod + 14 * drop - 17 * jolt + 8 * settle, 12 * sway, 17 * sign * jolt};
        p.gaze = p.gaze + V3{-.613 * sign * jolt, -.782 * nod, .966 * jolt};
        p.squeeze += .113 * drop - .042 * jolt + .046 * settle;
        p.jaw += .226 * jolt;
        p.ears[hand].y += sign * (23 * drop - 13 * jolt);
        p.ears[1 - hand].x -= 13 * nod + 24 * drop;
        p.back.z -= .057 * doze;
        closeEyes(p, std::max(.962 * nod, hold(t, .438, .497, .694, .748)));
        sweep(.54 * doze, .486 * jolt, .429 * sway);
    }

    // The base of a plume rises first. A delayed sideways ripple reaches
    // the broad part when the paws have already touched the floor.
    void plume(double height, double lean, double frequency) {
        const bool squirrel = m.species == SCSpeciesSquirrel;
        V3 from{}, to{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + .5) / std::max(1, m.tailLength));
            const double wave = swing(frequency * t - .37 * u);
            const double lead = hold(t, .043 * u, .241 + .054 * u, .692 + .078 * u, .949 + .051 * u);
            const double pitch =
                .093 + (squirrel ? 2.94 : 2.339) * u + .517 * height * (1 - u) + .144 * wave * u;
            const double bank = lean * (.297 + .188 * u) + .148 * wave;
            const V3 goal{std::sin(bank), std::cos(pitch) * std::cos(bank),
                          std::sin(pitch) * std::cos(bank)};
            const auto old = p.tail[j], link = old - from;
            const double n = length(link);
            to = to + sprint_detail::direction(link * (1 - lead) + goal * (n * lead)) * n;
            p.tail[j] = to;
            from = old;
        }
    }

    // Turn one imaginary nut in the receiving paw with the other,
    // tuck it into a cheek and check both pockets just to make sure.
    void count() {
        const double upright = hold(t, .018, .182, .792, .941);
        const double lift = hold(t, .057, .174, .799, .9);
        const double tuck = arc(t, .448, .59, .676);
        const double huh = arc(t, .617, .714, .815) - .83 * arc(t, .743, .828, .929);
        double tap = 0, nod = 0;
        for (int k = 0; k < 3; ++k) {
            const double dt = t - (.21 + .11 * k);
            tap += arc(dt, -.053, 0, .055);
            nod += arc(dt, -.029, .02, .08);
        }
        const double lean = sign * (tuck - .51 * nod - huh);
        const double coil = .239 * upright * (1 - upright);
        p.shiftHip({.046 * lean, .084 * upright, -.182 * upright});
        p.shiftChest({-.059 * lean, .572 * upright - coil, .364 * upright + coil - .071 * nod});
        p.head = p.head +
                 V3{-.104 * lean, .651 * upright - coil, .39 * upright + coil - .11 * nod + .073 * huh};
        p.face =
            p.face + V3{8 * upright + 5 * nod - 16 * tuck, 16 * lean, sign * (21 * huh + 13 * tuck)};
        p.gaze = p.gaze + V3{.81 * sign * huh, -.783 * upright + .72 * tuck, .91 * std::abs(huh)};
        p.squeeze += .124 * tuck + .048 * nod;
        p.jaw += .204 * tuck;
        closeEyes(p, .97 * tuck);
        const double show = hold(t, .61, .72, .772, .856);
        paw(hand, lift,
            {sign * (.438 - .239 * tap + .241 * tuck + .293 * show), -.539 - .093 * tuck,
             1.122 - .186 * tap + .219 * tuck},
            {51 - 136 * show, sign * (29 + 22 * tap), -13 * sign}, .123);
        paw(1 - hand, lift, {-sign * (.218 + .493 * show), -.583, .804 + .124 * tap + .066 * show},
            {-149 + 23 * tap + 39 * show, -23 * sign, 8 * sign}, .131);
        p.ears[hand].y += sign * (16 * tuck + 11 * nod);
        p.ears[1 - hand].z += 27 * sign * huh;
        plume(.333 * nod + .522 * tuck, -.628 * lean, 3.18);
    }

    // Recognise a distant sound, freeze high on the toes, signal twice
    // with the tail, then spring back down into a wide stance.
    void flag() {
        const double hear = arc(t, .018, .128, .204);
        const double alert = hold(t, .103, .203, .503, .651);
        const double first = arc(t, .257, .355, .456), next = arc(t, .417, .53, .625);
        const double wind = arc(t, .558, .628, .692);
        const double spring = arc(t, .639, .718, .812);
        const double land = arc(t, .759, .824, .928);
        const double turn = sign * (first - next);
        p.shiftHip({-.073 * turn, .026 * alert, -.151 * alert - .134 * wind - .116 * land});
        p.shiftChest(
            {.096 * turn, .453 * alert, .341 * alert - .19 * wind + .083 * spring - .166 * land});
        p.head = p.head +
                 V3{.114 * turn, .548 * alert, .39 * alert - .194 * wind + .069 * spring - .181 * land};
        p.face = p.face + V3{-9 * alert + 12 * wind - 8 * spring, 9 * turn + sign * 14 * hear,
                             sign * (21 * hear + 18 * alert) - 8 * turn};
        p.gaze = p.gaze + V3{.86 * sign * alert, .68 * spring, .928 * alert};
        p.offset.z += .203 * spring;
        p.squeeze += .087 * land - .032 * spring;
        closeEyes(p, .915 * land);
        const double up = hold(t, .089, .201, .516, .629);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, up, {s * .266, -.437, .873 + .062 * turn * s}, {44, 16 * s, -14 * s}, .119);
            p.shiftPaw(i, {.147 * s * spring, -.209 * spring, .243 * spring});
            p.shiftPaw(i + 2, {.14 * s * spring, .128 * spring, .199 * spring});
            p.legs[i].toe.x -= 47 * spring;
            p.legs[i + 2].toe.x += 26 * spring;
            p.ears[i].y += s * (19 * (i == hand ? first : next) + 9 * wind);
        }
        plume(.78 * alert - .557 * spring, sign * (1.311 * first - 1.328 * next + .48 * spring), 4.32);
    }

    // Skunks stamp the front feet. The head stays on the intruder
    // through two quick warnings, then the whole chest gives an accent.
    void stomp() {
        const double watch = hold(t, .027, .138, .666, .926);
        const double strong = arc(t, .448, .566, .622);
        const double extra = arc(t, .592, .639, .762);
        const double check = arc(t, .654, .788, .965);
        double foot[2]{}, beat = 0;
        for (int i = 0; i < 2; ++i) {
            const double u = t - (i == hand ? .25 : .39);
            foot[i] = arc(u, -.126, -.052, 0);
            beat += arc(u, -.026, .012, .074);
        }
        const double rock = foot[0] - foot[1];
        p.shiftHip({.081 * rock, -.037 * watch, .087 * watch - .177 * strong});
        p.shiftChest(
            {-.125 * rock, .131 * strong, -.124 * watch + .209 * strong - .139 * beat - .164 * extra});
        p.head = p.head + V3{-.116 * rock, -.117 * watch + .192 * strong,
                             -.173 * watch + .297 * strong - .108 * beat - .176 * extra + .095 * check};
        p.face = p.face + V3{-7 * watch + 11 * extra - 8 * strong, -12 * rock - 11 * sign * check,
                             24 * sign * check};
        p.bodyTwist -= 14 * rock;
        p.back.z += .102 * watch;
        p.gaze = p.gaze + V3{.832 * sign * check, .503 * watch, .81 * watch};
        p.squeeze += .063 * beat + .09 * extra;
        closeEyes(p, .88 * extra);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., step = foot[i] + strong;
            p.shiftPaw(
                i, {.148 * s * step, -.16 * foot[i] - .228 * strong, .336 * foot[i] + .504 * strong});
            p.legs[i].toe.x += 37 * step;
            p.ears[i] =
                p.ears[i] + V3{-16 * watch + 11 * beat, s * (12 * extra + 10 * step), 14 * sign * check};
        }
        plume(1.053 * watch + .416 * extra, -.257 * sign * watch + .562 * rock, 2.71);
    }

    // Two long steps like a miniature parade. Let the plume carry on
    // after stopping, then nod with one front paw curled under.
    void parade() {
        const double headHigh = hold(t, .039, .168, .573, .708);
        const double still = hold(t, .458, .553, .642, .742);
        const double bow = arc(t, .589, .763, .919);
        const double reply = arc(t, .774, .889, .972);
        const double longFoot = arc(t, .098, .208, .278);
        const double shortFoot = arc(t, .278, .383, .448);
        const double lean = sign * (longFoot - shortFoot + .93 * bow);
        p.shiftHip({.088 * lean, -.027 * bow, .048 * headHigh + .052 * bow});
        p.shiftChest({-.127 * lean, -.08 * bow, .051 * headHigh - .237 * bow});
        p.head = p.head + V3{-.182 * lean, -.103 * bow, .132 * headHigh - .352 * bow + .126 * reply};
        p.face = p.face + V3{-17 * headHigh + 14 * bow, -9 * lean + 16 * sign * still,
                             sign * (25 * still - 21 * bow)};
        p.bodyTwist -= 12 * lean;
        p.haunchTwist += 9 * lean;
        p.gaze = p.gaze + V3{.826 * sign * still, .602 * headHigh, .91 * reply};
        closeEyes(p, .973 * bow);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., step = i == hand ? longFoot : shortFoot;
            p.shiftPaw(i, {.147 * s * step, -.486 * step, .413 * step});
            p.shiftPaw(3 - i, {-.134 * s * step, .13 * step, .188 * step});
            p.legs[i].toe.x -= 28 * step;
            p.legs[3 - i].toe.x += 17 * step;
            p.ears[i].y += s * (11 * step + 17 * bow);
        }
        paw(hand, bow, {sign * .546, -.831, .516}, {61, 19 * sign, 29 * sign});
        plume(.783 * headHigh + .472 * bow, -1.21 * lean + .764 * sign * still, 2.38);
    }

    // A tiny two-handed nibble. Count the mouth beats separately from
    // the inward wrist turns, then tuck the last crumb into one cheek.
    void picnic() {
        const double lift = hold(t, .062, .241, .84, .935);
        const double sit = hold(t, .033, .247, .825, .954);
        const double eat = hold(t, .133, .245, .536, .665);
        const double hear = arc(t, .558, .691, .798);
        const double stash = arc(t, .702, .832, .937);
        double nibble = 0, chew = 0, turn = 0;
        for (int i = 0; i < 4; ++i) {
            const double u = t - (.27 + .09 * i);
            const double open = arc(u, -.037, 0, .038);
            nibble += open;
            chew += arc(u, -.01, .031, .069);
            turn += (i % 2 ? -1 : 1) * open;
        }
        const double gaze = sign * (hear - .61 * stash);
        const double curl = .244 * sit * (1 - sit);
        p.shiftHip({-.044 * gaze, .103 * sit, -.201 * sit});
        p.shiftChest({.061 * gaze, .408 * sit - curl, .306 * sit + curl - .057 * eat});
        p.head = p.head + V3{.177 * gaze + .025 * turn, .571 * sit - curl,
                             .302 * sit + curl - .068 * eat - .046 * chew + .079 * hear};
        p.face = p.face + V3{6 * eat + 5 * chew - 9 * hear, 16 * gaze + 4 * turn, 26 * gaze};
        p.gaze = p.gaze + V3{.916 * gaze, -.809 * eat, .972 * hear};
        p.jaw += .346 * nibble + .173 * stash;
        p.squeeze += .029 * chew + .112 * stash;
        closeEyes(p, .906 * arc(t, .316, .417, .511) + .953 * stash);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., pocket = i == hand ? stash : 0;
            paw(i, lift,
                {s * (.218 + .284 * pocket) + .023 * turn, -.593 - .122 * eat - .044 * s * turn,
                 .79 + .067 * eat + .047 * nibble + .227 * pocket},
                {-71 + 31 * chew + 87 * pocket, s * (49 + 18 * nibble), -s * 28 * eat}, .139);
            p.ears[i].z += s * (21 * hear + 12 * turn);
        }
        ripple(-12 * gaze, 13 * eat, 2.66);
    }

    // Lean into an imaginary wheel. The forepaws pull as the opposite
    // hock comes up, with a short, stationary contact on each half turn.
    void wheel() {
        const double start = arc(t, .018, .121, .236);
        const double up = hold(t, .08, .24, .717, .882);
        const double run = hold(t, .153, .257, .655, .757);
        const double stop = arc(t, .69, .792, .883);
        const double late = arc(t, .786, .887, .978);
        const double cycle = (t - .25) * (4 / .46);
        const double feet = run * swing(cycle) * sign;
        const double hands = run * swing(cycle + .209) * sign;
        const double bob = run * swing(cycle * 2 + .12);
        const double lift = hold(t, .093, .222, .729, .867);
        const double coil = .254 * up * (1 - up);
        p.shiftHip({.056 * feet, .049 * up, -.067 * up - .107 * start + .03 * bob - .121 * stop});
        p.shiftChest(
            {-.057 * feet, .352 * up - coil, .35 * up + coil + .037 * bob - .217 * stop - .113 * start});
        p.head = p.head + V3{-.078 * feet, .418 * up - coil,
                             .374 * up + coil + .041 * bob - .289 * stop - .137 * start + .081 * late};
        p.face = p.face + V3{9 * run + 11 * stop - 9 * late, -7 * feet + 18 * sign * late, -9 * hands};
        p.gaze = p.gaze + V3{.743 * sign * late, -.509 * run, .916 * up};
        p.bodyTwist -= 9 * feet;
        p.haunchTwist += 8 * feet;
        p.squeeze += .086 * stop;
        closeEyes(p, .98 * stop);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1., free = std::max(0., s * feet);
            const double swingFoot = free * free;
            paw(i, lift,
                {s * (.486 + .217 * stop), -.719 - .151 * s * hands,
                 .83 + .186 * s * feet - .301 * stop},
                {-78 - 16 * hands * s, 11 * s, s * 12}, .129);
            p.shiftPaw(i + 2, {s * .067 * swingFoot, -.246 * hands * s * swingFoot, .259 * swingFoot});
            p.legs[i + 2].toe.x += 31 * swingFoot;
            p.ears[i].x -= 19 * run + 8 * s * hands;
        }
        ripple(11 * feet, 13 * run, 4.68);
    }

    // Small popcorn hops finish in a higher corkscrew. Twist in the
    // air only, preserving all four landing places.
    void popcorn() {
        const double airTimes[] = {.22, .39, .65};
        const double grin = arc(t, .734, .867, .957);
        double air = 0, kick = 0, lean = 0, hit = 0, wind = 0;
        for (int i = 0; i < 3; ++i) {
            const double u = t - airTimes[i];
            const double scale = i == 0 ? .8 : i == 1 ? .62 : 1.;
            const double lead = i == 1 ? -sign : sign;
            const double pop = scale * arc(u, i == 2 ? -.096 : -.071, 0, i == 2 ? .096 : .075);
            air += pop;
            lean += lead * pop;
            kick += i == 2 ? pop : 0;
            wind += scale * arc(u, i == 2 ? -.176 : -.146, -.09, -.035);
            hit += scale * arc(u, .042, i == 2 ? .103 : .078, .144);
        }
        const double flex = hit + .868 * wind;
        p.offset.z += .271 * air;
        p.turn.z += 27 * sign * kick;
        p.shiftHip({-.124 * lean, -.052 * air, .104 * air - .108 * flex});
        p.shiftChest({.122 * lean, .053 * air, .065 * air - .146 * flex});
        p.head = p.head + V3{.172 * lean, .079 * air, .112 * air - .191 * flex + .076 * grin};
        p.face = p.face + V3{-12 * air + 9 * flex, 24 * lean - 13 * sign * grin, -21 * lean};
        p.bodyTwist += 17 * lean;
        p.haunchTwist -= 13 * lean;
        p.gaze = p.gaze + V3{.719 * lean, .741 * air, .894 * grin};
        p.squeeze += .083 * flex - .046 * air;
        p.jaw += .195 * air;
        closeEyes(p, .981 * hit);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {s * .132 * air, -.167 * air, .217 * air + .092 * s * lean});
            p.shiftPaw(i + 2, {s * .146 * air, .173 * air, .233 * air - .106 * s * lean});
            p.legs[i].toe.x -= 31 * air;
            p.legs[i + 2].toe.x += 26 * air;
            p.ears[i].y += 16 * lean + 12 * s * hit;
        }
        ripple(-18 * lean, 13 * grin, 3.04);
    }

    // Tiny marching strides, with the second whistle a little higher
    // and longer. The chin reaches for the sound before the ears follow.
    void wheek() {
        const double inhale = arc(t, .019, .131, .248);
        const double first = arc(t, .197, .288, .398);
        const double second = hold(t, .516, .633, .679, .778);
        const double note = .831 * first + second;
        const double pause = arc(t, .341, .455, .549);
        const double look = arc(t, .714, .844, .966);
        double tap[2]{}, heel[2]{};
        for (int i = 0; i < 4; ++i) {
            const int j = i % 2 ? hand : 1 - hand;
            const double u = t - (.20 + .17 * i);
            tap[j] += arc(u, -.119, -.051, 0);
            heel[j] += arc(u, -.017, .028, .073);
        }
        const double lean = tap[0] - tap[1];
        const double down = .792 * inhale + .618 * pause + .571 * (heel[0] + heel[1]);
        p.shiftHip({.084 * lean, -.017 * note, -.108 * note - .046 * down});
        p.shiftChest({-.096 * lean, .054 * note, .082 * note - .121 * down});
        p.head = p.head + V3{-.169 * lean + .102 * sign * look, .073 * note,
                             .181 * note - .161 * down + .049 * look};
        p.face = p.face + V3{-24 * note + 11 * down, -12 * lean + 17 * sign * look,
                             sign * (14 * first - 16 * second)};
        p.bodyTwist -= 11 * lean;
        p.gaze = p.gaze + V3{sign * (.716 * first - .609 * second), .714 * note, .893 * look};
        p.jaw += .627 * note;
        p.squeeze += .039 * down;
        closeEyes(p, .784 * first + .911 * second);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            p.shiftPaw(i, {s * .149 * tap[i], -.251 * tap[i], .314 * tap[i]});
            p.legs[i].toe.x -= 35 * tap[i];
            p.shiftPaw(3 - i, {-.099 * s * tap[i], .102 * tap[i], .133 * tap[i]});
            p.ears[i].y += s * (17 * note + 11 * heel[i]);
        }
        ripple(9 * lean, 8 * note, 3.06);
    }

    // A short call sets the pitch. The wolf sits into a second, held
    // note. Head and nose climb in succession, then turn to hear the echo.
    void moon() {
        const double hear = arc(t, .018, .107, .223);
        const double sit = hold(t, .062, .365, .694, .933);
        const double high = arc(t, .177, .294, .389);
        const double draw = arc(t, .27, .379, .459);
        const double call = hold(t, .367, .488, .657, .765);
        const double finish = arc(t, .612, .709, .806);
        const double settle = arc(t, .73, .82, .941);
        const double drift = call * swing(1.807 * (t - .432));
        const double throat = call * swing(7.014 * (t - .44));
        const double note = .526 * high + call;
        p.shiftHip({-.061 * sign * sit, .088 * sit, -.256 * sit});
        p.shiftChest({.052 * sign * drift, .128 * sit, .082 * note - .096 * hear - .067 * draw});
        p.head =
            p.head + V3{sign * (.121 * hear + .087 * drift - .141 * settle), .166 * sit + .209 * note,
                        .222 * note - .172 * hear - .096 * draw + .021 * throat};
        p.face = p.face + V3{-46 * call - 25 * high + 8 * draw - 8 * finish + 2 * throat,
                             sign * (12 * hear - 13 * settle + 6 * drift),
                             sign * (16 * high + 8 * drift - 23 * settle)};
        p.gaze = p.gaze + V3{sign * (.74 * hear - .891 * settle), .79 * note, .765 * settle};
        p.jaw += .569 * high + .859 * call + .043 * throat;
        p.squeeze -= .052 * note;
        closeEyes(p, .916 * call + .513 * high);
        p.ears[hand].x += 11 * hear - 19 * note;
        p.ears[1 - hand].x += 14 * settle - 21 * note;
        p.ears[1 - hand].z -= 23 * sign * settle;
        sweep(.656 * sit, .131 * note, sign * (.567 * settle - .311 * high));
    }

    // Nose down, two short sniffs on the ground, then nose and wrist
    // align on one faraway trail. A raised ear breaks the stillness.
    void trail() {
        const double track = hold(t, .012, .18, .372, .576);
        const double sniff = arc(t, .138, .221, .291) + arc(t, .298, .359, .419);
        const double scent = arc(t, .113, .247, .391) - arc(t, .252, .396, .551);
        const double point = hold(t, .423, .572, .753, .943);
        const double pawUp = hold(t, .376, .552, .749, .887);
        const double head = arc(t, .737, .834, .947);
        const double dir = sign * (.68 * scent + point);
        p.shiftHip({-.06 * dir, -.091 * track, .053 * track - .057 * point});
        p.shiftChest({.123 * sign * scent - .083 * sign * point, -.191 * track - .07 * point,
                      -.259 * track + .031 * point});
        p.head = p.head + V3{.317 * sign * scent + .129 * sign * point, -.323 * track - .183 * point,
                             -.47 * track - .096 * sniff + .082 * point - .066 * head};
        p.face = p.face + V3{18 * track + 9 * sniff - 11 * point, 11 * sign * scent - 12 * sign * head,
                             31 * sign * scent + 21 * sign * point};
        p.bodyTwist += 13 * sign * scent - 7 * sign * point;
        p.back.z += .068 * track;
        p.gaze = p.gaze + V3{.81 * dir, -.692 * track + .39 * point, .97 * point};
        p.squeeze += .057 * sniff;
        p.jaw += .14 * sniff;
        closeEyes(p, .751 * arc(t, .379, .426, .473));
        paw(hand, pawUp, {sign * .472, -.91 - .207 * point, .541 + .111 * point},
            {57, 13 * sign, 14 * sign}, .131);
        p.ears[hand].x -= 14 * track + 31 * head;
        p.ears[1 - hand].z += 26 * dir;
        sweep(.227 * track, .311 * point, -.866 * dir);
    }

    // Reach into a hollow, roll the loaded wrist toward the snout and
    // taste twice. Turn the pad out for a final, slightly sticky offer.
    void honey() {
        const double see = arc(t, .013, .122, .217);
        const double arm = hold(t, .087, .233, .793, .946);
        const double scoop = arc(t, .146, .269, .404);
        const double taste = hold(t, .276, .406, .587, .722);
        const double lick = arc(t, .409, .479, .535) + arc(t, .545, .606, .68);
        const double show = arc(t, .629, .783, .904);
        const double nod = arc(t, .796, .883, .983);
        const double shift = sign * (scoop - taste + .816 * show);
        p.shiftHip({-.077 * sign * arm, -.058 * scoop, -.156 * arm + .047 * scoop});
        p.shiftChest({-.104 * sign * arm, -.207 * scoop + .104 * taste,
                      -.213 * scoop + .036 * taste - .072 * nod});
        p.head = p.head + V3{.138 * sign * scoop - .094 * sign * show, -.151 * scoop + .121 * taste,
                             -.277 * scoop + .131 * taste - .037 * lick - .108 * nod - .074 * see};
        p.face = p.face +
                 V3{11 * scoop + 9 * lick - 13 * show, 13 * shift, 16 * sign * arm - 16 * sign * show};
        p.gaze = p.gaze + V3{.762 * sign * arm, -.76 * arm + .789 * show, .878 * show};
        p.bodyTwist -= 11 * shift;
        p.jaw += .248 * taste + .487 * lick;
        closeEyes(p, .919 * lick);
        paw(hand, arm,
            {sign * (.61 + .034 * scoop - .209 * taste + .228 * show),
             -.714 - .409 * scoop - .463 * taste - .274 * show,
             .756 - .428 * scoop + .081 * taste - .053 * lick + .188 * show},
            {14 - 142 * taste - 117 * show, sign * (19 - 22 * scoop), sign * (16 * show - 31 * taste)},
            .161);
        p.ears[hand].y += 17 * sign * lick;
        p.ears[1 - hand].z -= 18 * sign * show;
        ripple(-13 * shift, 11 * show, 3.42);
    }

    // Open slowly to full span, press the forearms around a soft bundle
    // at the chest, and rock twice before setting the paws down.
    void hug() {
        const double prep = arc(t, .018, .104, .218);
        const double sit = hold(t, .081, .245, .786, .951);
        const double reach = hold(t, .092, .243, .782, .926);
        const double wide = arc(t, .136, .257, .382) + .669 * arc(t, .667, .809, .919);
        const double keep = hold(t, .281, .419, .64, .79);
        const double squeeze = arc(t, .31, .438, .555);
        const double first = arc(t, .395, .501, .609), next = arc(t, .535, .649, .738);
        const double sway = sign * (first - next);
        const double curl = .327 * sit * (1 - sit);
        p.shiftHip({-.074 * sway, .094 * sit, -.197 * sit - .096 * prep});
        p.shiftChest({.103 * sway, .654 * sit - curl, .439 * sit + curl - .085 * squeeze - .106 * prep});
        p.head = p.head + V3{.227 * sway, .738 * sit - curl,
                             .425 * sit + curl + .084 * wide - .074 * squeeze - .156 * prep};
        p.face = p.face + V3{-14 * wide + 12 * keep, 18 * sway - 8 * sign * wide, 14 * sway};
        p.gaze = p.gaze + V3{.587 * sway, .687 * wide, .911 * wide};
        p.bodyTwist += 12 * sway;
        p.squeeze += .085 * squeeze;
        p.jaw += .186 * wide;
        closeEyes(p, .979 * keep);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            paw(i, reach,
                {s * (.707 + .38 * wide - .468 * keep) + .069 * sway, -.356 + .243 * wide + .038 * keep,
                 1.142 + .308 * wide - .119 * keep + .063 * s * sway},
                {-41 - 52 * wide + 81 * keep, s * (14 + 39 * keep), s * (17 * wide - 21 * keep)}, .211);
            p.ears[i].y += s * (13 * wide + 18 * squeeze);
            p.ears[i].x -= 13 * s * sway;
        }
        ripple(16 * sway, 12 * wide, 2.39);
    }

    void play(int kind) {
        switch (kind) {
        case 29:
            gravity();
            break;
        case 30:
            rain();
            break;
        case 31:
            itch();
            break;
        case 32:
            shelf();
            break;
        case 33:
            blanket();
            break;
        case 34:
            trot();
            break;
        case 35:
            flop();
            break;
        case 36:
            wash();
            break;
        case 37:
            wire();
            break;
        case 38:
            fan();
            break;
        case 39:
            scout();
            break;
        case 40:
            trick();
            break;
        case 41:
            floatOnBack();
            break;
        case 42:
            splash();
            break;
        case 43:
            limbo();
            break;
        case 44:
            snooze();
            break;
        case 45:
            count();
            break;
        case 46:
            flag();
            break;
        case 47:
            stomp();
            break;
        case 48:
            parade();
            break;
        case 49:
            picnic();
            break;
        case 50:
            wheel();
            break;
        case 51:
            popcorn();
            break;
        case 52:
            wheek();
            break;
        case 53:
            moon();
            break;
        case 54:
            trail();
            break;
        case 55:
            honey();
            break;
        case 56:
            hug();
            break;
        }
    }
};
} // namespace shadow::roam_ensemble
