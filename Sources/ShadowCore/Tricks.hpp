#pragma once
// A trick is a one-shot layer over the actor's own idle. Both the live
// companion and still-camera sampler evaluate precisely the same curves.
#include "Expressions.hpp"
#include "Flourishes.hpp"

namespace shadow::tricks {
struct Entry {
    const char *name;
    double seconds, peak;
};
inline constexpr Entry entries[] = {
    {"", 0, 0}, {"Peekaboo", 2.62, .525}, {"High five", 1.87, .461},
    {"Tiptoe", 2.81, .583}, {"Curtsy", 2.45, .477}, {"Star jump", 1.72, .483},
    {"Wiggle", 2.32, .455}, {"Balance", 2.94, .474}, {"Heart paws", 2.59, .573}
};
static_assert(std::size(entries) == SCTrickHeartPaws + 1);
inline bool valid(int id) { return id > 0 && id <= SCTrickHeartPaws; }
inline const Entry &entry(int id) { return entries[valid(id) ? id : 0]; }

using detail::eased;
using flourish_detail::arc;
using flourish_detail::beat;
using flourish_detail::blend;
using flourish_detail::cycle;

struct Style {
    double amplitude;   // rise and follow-through
    double wag;         // tail angle
    double tempo;       // cycles during a movement
    double listen;      // ear response
    double reach;      // how boldly to extend a paw
};
inline Style style(SCSpecies species) {
    switch (species) {
    case SCSpeciesCat:       return {1.00, 14, 1.8, 1.00, 1.00};
    case SCSpeciesDog:       return {1.08, 27, 4.1, 1.14, 1.00};
    case SCSpeciesFox:       return {1.13, 19, 2.6, 1.08,  .97};
    case SCSpeciesRabbit:    return {1.22, 17, 3.7,  .80,  .86};
    case SCSpeciesRedPanda:  return { .90, 12, 1.6,  .93, 1.05};
    case SCSpeciesRaccoon:   return { .95, 14, 2.1, 1.12, 1.06};
    case SCSpeciesOtter:     return {1.03, 12, 2.1,  .87, 1.05};
    case SCSpeciesFerret:    return {1.12, 22, 3.3, 1.09,  .97};
    case SCSpeciesSquirrel:  return {1.18, 16, 2.9, 1.13,  .96};
    case SCSpeciesSkunk:     return { .92, 13, 1.7,  .89,  .96};
    case SCSpeciesHamster:   return {1.04, 17, 3.7, 1.11,  .84};
    case SCSpeciesGuineaPig: return { .89,  9, 2.3, 1.08,  .86};
    case SCSpeciesWolf:      return {1.02, 18, 2.5,  .98, 1.00};
    case SCSpeciesBear:      return { .76, 13, 1.4,  .92, 1.04};
    default: return {1, 14, 1.8, 1, 1};
    }
}

struct Result {
    Expression face;
    unsigned lifted = 0;
};

struct Action {
    Pose &p;
    const SCModel &m;
    double t, s, weight;
    int lead;
    Style personality;
    Result &result;
    Expression face{};

    bool puppy() const { return m.species == SCSpeciesDog; }
    void close(double u) {
        for (auto &b : p.blink)
            b += (1 - b) * u;
    }
    void gaze(double x, double y, double attention) {
        p.gaze = blend(p.gaze, {s * x, y, attention}, weight);
    }
    // Shifts are relative to the actor's shoulders and haunches. The
    // front paws can leave the ground individually, without sliding.
    void paw(int i, double amount, V3 target, V3 toe, double arcHeight = .056) {
        if (amount <= 0) return;
        result.lifted |= 1u << i;
        auto &arm = p.legs[i];
        const double q = eased(.065, .975, amount);
        const auto initial = arm.paw;
        auto tip = blend(initial, target, q);
        tip.z = std::max(initial.z, initial.z + (target.z - initial.z) * amount) +
                arcHeight * 4 * amount * (1 - amount);
        p.shiftPaw(i, tip - initial);
        arm.toe = blend(arm.toe, toe, q);
    }
    void foot(int i, double amount, V3 delta, V3 toe) {
        if (amount <= 0) return;
        result.lifted |= 1u << i;
        const double travel = eased(.082, .97, amount);
        p.shiftPaw(i, {delta.x * travel, delta.y * travel, delta.z * amount});
        p.legs[i].toe = p.legs[i].toe + toe * travel;
    }
    // Wave a sequence of tangent vectors from base to tip. A long tail
    // carries the accent later than a bobtail. Keep each link's length.
    void tail(double swing, double flutter, double lift = 0) {
        V3 last{}, tip{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = std::min(1., (j + 1.) / std::max(1, m.tailLength));
            const double phase = personality.tempo * t - (puppy() ? .145 : .31) * u;
            const double angle = s * ((.44 + .56 * u) * swing +
                (.49 + .51 * u * u) * personality.wag * flutter * std::sin(cycle * phase));
            const V3 original = p.tail[j];
            const double roll = m.species == SCSpeciesRedPanda ? 0 : angle * .68;
            tip = tip + matrix(turnBy(lift * u, roll, -.77 * angle)) * (original - last);
            last = original;
            p.tail[j] = tip;
        }
    }
    void ears(double perk, double outward, double tilt) {
        for (int i = 0; i < 2; ++i) {
            const double sign = i ? -1. : 1.;
            // A floppy ear swings out under the same acceleration that
            // would fold an upright ear back. The far ear settles last.
            const double flex = 1. - m.earDrop * 1.58;
            const double delay = i == lead ? 1. : .72;
            p.ears[i] = p.ears[i] +
                V3{perk * delay, outward * sign * flex, tilt * s * delay} * personality.listen;
        }
    }

    // Draw both paws up, lower the nearer one to peek, then throw
    // both open. The second paw and the ears trail the reveal.
    void peekaboo() {
        const double duck = arc(t, .028, .156, .286);
        const double sit = beat(t, .094, .319, .695, .926);
        const double hide = beat(t, .176, .32, .587, .708);
        const double peek = beat(t, .403, .515, .568, .659);
        const double pop = arc(t, .586, .688, .817);
        const double flit = arc(t, .703, .787, .893);
        const double a = personality.amplitude;
        p.shiftHip({0, -.057 * sit, -.162 * sit});
        p.shiftChest({-.062 * s * peek, .162 * sit, .103 * sit - .101 * duck + .113 * pop});
        p.head = p.head + V3{s * (.118 * peek - .047 * pop), .228 * sit + .114 * hide,
                             .095 * sit - .188 * hide - .118 * duck + .18 * pop * a + .079 * peek};
        p.face = p.face + V3{16 * hide - 23 * peek - 10 * pop, s * (19 * peek - 8 * pop), 8 * s * peek};
        p.squeeze += .067 * hide - .042 * pop;
        p.back.z += .083 * hide;
        p.jaw += (1 - p.jaw) * (puppy() ? .66 : .35) * pop;
        close(hide * (1 - peek));
        face.wink[1 - lead] = hide;
        face.shine = face.widen = face.pupil = std::max(peek, pop);
        face.joy = .84 * sit;
        gaze(.33 * peek, .38 * pop, peek);
        for (int i = 0; i < 2; ++i) {
            const double sign = i ? -1. : 1.;
            const double clock = t - (i == lead ? 0. : .028);
            const double hand = beat(clock, .117, .283, .729, .877);
            const double open = beat(clock, .587, .69, .755, .862);
            const double side = i == lead ? peek : 0.;
            auto point = p.chest + V3{sign * (.269 + .278 * side), -.677,
                                       .119 - .37 * side};
            point = blend(point, p.chest + V3{sign * .868, -.39, .055}, open);
            paw(i, hand, point, {-101 + 32 * side + 21 * open, sign * 12, sign * 17 * open});
        }
        ears(-13 * hide + 17 * pop - 7 * flit, 18 * hide - 9 * pop, 23 * peek);
        tail(12 * hide - 19 * pop, .67 * sit, 6 * sit);
    }

    // The heel of the pad turns out just before contact. The supporting
    // shoulder absorbs the rebound while the head keeps looking up.
    void highFive() {
        const double bend = arc(t, .016, .167, .342);
        const double reach = beat(t, .129, .354, .674, .91);
        const double up = beat(t, .215, .41, .588, .815);
        const double touch = arc(t, .336, .45, .565);
        const double rebound = arc(t, .432, .566, .73);
        const double relax = arc(t, .687, .815, .961);
        p.shiftHip({-.086 * s * reach, .037 * up, -.082 * bend - .045 * reach});
        p.shiftChest({-.115 * s * reach, -.084 * touch, -.103 * bend + .097 * up - .04 * relax});
        p.head = p.head + V3{-.204 * s * up, -.057 * touch, .174 * up - .124 * bend - .07 * relax};
        p.face = p.face + V3{-11 * up + 9 * rebound, s * (-15 * up + 4 * rebound), 10 * s * reach};
        p.bodyTwist -= 8 * s * reach;
        p.jaw += (1 - p.jaw) * (puppy() ? .7 : .36) * up;
        p.squeeze += .039 * bend - .027 * up;
        auto point = p.legs[lead].root +
            V3{s * (.301 + .176 * up), -.401 - .18 * touch + .093 * rebound,
               -.282 + (.62 * up + .044 * rebound) * personality.reach};
        paw(lead, reach, point, {-45 - 66 * up + 22 * rebound, -9 * s, 16 * s * up});
        gaze(.73 * bend + .31 * up, .64 * up, reach);
        face.wink[1 - lead] = beat(t, .354, .423, .499, .664);
        face.widen = .88 * reach;
        face.joy = face.shine = up;
        face.pupil = .7 * up;
        ears(-16 * bend + 8 * rebound, 14 * touch, 15 * reach);
        tail(-15 * up + 11 * relax, reach);
    }

    // Three very deliberate diagonal steps. Each pair is back on the
    // floor before the opposite one lifts. The head freezes on "caught".
    void tiptoe() {
        const double sneak = beat(t, .028, .181, .691, .869);
        const double caught = beat(t, .488, .558, .633, .769);
        const double release = arc(t, .766, .858, .968);
        double sway = 0;
        for (int step = 0; step < 3; ++step) {
            const int hand = step == 1 ? 1 - lead : lead;
            const double sign = hand ? -1. : 1.;
            const double clock = t - .22 * step;
            const double stepUp = beat(clock, .057, .142, .158 + (step == 2 ? .092 : 0.),
                                       .259 + (step == 2 ? .092 : 0.));
            const double tread = stepUp * personality.amplitude;
            sway -= sign * stepUp;
            paw(hand, stepUp, p.legs[hand].paw + V3{.081 * sign, -.282, .224 + .119 * tread},
                {-43, 9 * sign, 12 * sign}, .029);
            foot(3 - hand, stepUp, {-.03 * sign, .083, .145}, {16, 0, -11 * sign});
        }
        p.shiftHip({-.066 * sway, -.032 * sneak, -.081 * sneak + .021 * caught});
        p.shiftChest({.097 * sway, -.051 * sneak, -.134 * sneak + .119 * caught});
        p.head = p.head + V3{.067 * sway + .086 * s * caught, -.104 * sneak,
                             -.185 * sneak + .238 * caught - .073 * release};
        p.face = p.face + V3{7 * sneak - 12 * caught, 11 * sway + 6 * s * release,
                             s * (24 * sneak - 36 * caught)};
        p.back.z += .154 * sneak;
        gaze(sneak - 1.78 * caught, -.51 * sneak + .91 * caught, caught);
        face.widen = face.shine = caught;
        face.squint = .31 * sneak * (1 - caught);
        face.tilt = .64 * sneak - 1.36 * caught;
        face.pupil = -.36 * sneak + 1.3 * caught;
        close(arc(t, .713, .775, .841));
        ears(-12 * sneak + 26 * caught, 17 * sneak - 24 * caught, 18 * sneak - 29 * caught);
        tail(15 * sway, .48 * sneak, 11 * caught);
    }

    // Lift a paw to the heart, sweep it out and lower the shoulders
    // in a courtly little bow. The hind paws do not leave the floor.
    void curtsy() {
        const double proud = arc(t, .012, .146, .332);
        const double reach = beat(t, .069, .246, .638, .845);
        const double sweep = beat(t, .213, .394, .598, .782);
        const double bow = beat(t, .242, .456, .538, .792);
        const double look = arc(t, .523, .641, .84);
        const double recover = arc(t, .679, .808, .994);
        const double nod = arc(t, .443, .499, .582);
        p.shiftHip({-.074 * s * reach, .046 * bow, -.044 * bow});
        p.shiftChest({-.125 * s * reach, -.133 * bow, .065 * proud - .302 * bow});
        p.head = p.head + V3{-.155 * s * reach, -.211 * bow, .11 * proud - .435 * bow + .103 * recover};
        p.face = p.face + V3{14 * bow + 4 * nod - 17 * look - 7 * proud,
                             s * (15 * bow - 8 * recover), -s * (11 * bow - 12 * proud)};
        p.back.z += .069 * bow;
        p.bodyTwist += 12 * s * bow;
        p.squeeze += .062 * bow;
        auto point = p.legs[lead].root +
            blend(V3{-.132 * s, -.439, -.237}, V3{.599 * s, -.407, -.292}, sweep);
        paw(lead, reach, point, {-59 + 44 * sweep, 14 * s, 52 * s * sweep});
        close(beat(t, .238, .376, .52, .633));
        gaze(.38 * proud, -.62 * bow + .92 * look, look);
        face.shine = look;
        face.pupil = .78 * proud;
        face.joy = .84 * bow + .65 * recover;
        face.wink[lead] = .93 * look;
        ears(13 * proud + 19 * bow - 13 * recover, 14 * bow, 18 * look);
        tail(-21 * bow + 12 * recover, (puppy() ? .93 : .39) * reach, 8 * bow);
    }

    // A crouch and push precede the ballistic interval. The haunches
    // compress first on landing, with the paws already at their marks.
    void jump() {
        const double load = arc(t, .026, .203, .324);
        const double push = arc(t, .203, .331, .448);
        const double landing = arc(t, .661, .746, .91);
        const double rebound = arc(t, .75, .876, .989);
        const double air = std::clamp((t - .305) / .356, 0., 1.);
        const double lift = 4 * air * (1 - air);
        const double open = beat(t, .314, .434, .517, .646);
        const double low = load + .81 * landing;
        const double a = personality.amplitude;
        p.shiftHip({0, -.068 * low, -.184 * low + .069 * push});
        p.shiftChest({0, .071 * load, -.207 * low + .091 * push + .041 * rebound});
        p.head = p.head + V3{.039 * s * open, .091 * lift,
                             -.23 * low + .14 * push + .056 * open + .08 * rebound};
        p.face = p.face + V3{9 * low + 4 * open + 4 * rebound, 9 * s * open, 8 * s * load};
        // Tuck at takeoff and tip the shoulders up at the apex to
        // reveal the back feet from the high desktop camera.
        p.turn.x -= 24 * open;
        p.offset.z += .389 * a * lift;
        p.back.z += .055 * load - .061 * open;
        p.squeeze += .111 * low - .055 * push;
        for (int i = 0; i < 2; ++i) {
            const double sign = i ? -1. : 1.;
            const double spread = open * personality.reach;
            auto point = p.legs[i].root + V3{(.14 + .527 * spread) * sign, -.253,
                                            -.469 + .559 * spread};
            paw(i, beat(t, .242, .416, .526, .684), point,
                {-63 - 33 * open, 11 * sign, 38 * sign * open});
            foot(2 + i, open, {sign * .307 * personality.reach, .081, .079}, {24, 0, sign * 27});
        }
        if (lift > 0) result.lifted = 15;
        close(std::max(arc(t, .108, .184, .273), arc(t, .627, .712, .797)));
        p.jaw += (1 - p.jaw) * (puppy() ? .78 : .49) * open;
        gaze(.21 * open, .86 * push - .58 * landing, lift);
        face.widen = face.shine = face.joy = open;
        face.pupil = .79 * lift;
        ears(-19 * low + 19 * lift, 21 * low + 15 * open, 7 * rebound);
        tail(18 * load - 19 * lift + 14 * landing, .73 * lift, -11 * lift);
    }

    // The wave travels from hips to shoulders to nose. A pup leads
    // with the tail, a hunter drops its chin almost to the floor.
    void wiggle() {
        const double settle = beat(t, .032, .206, .697, .908);
        const double crouch = (puppy() ? .97 : .84) * settle;
        const double go = beat(t, .114, .266, .651, .806);
        const double cock = arc(t, .66, .827, .986);
        const double tempo = 3.64 + .31 * personality.tempo;
        const double turn = (t - .455) * cycle * tempo;
        const double wag = std::cos(turn) * go;
        const double follow = std::cos(turn - .66) * go;
        const double nod = std::sin(turn + .51) * go;
        p.shiftHip({.218 * s * wag, -.013 * go, .059 * settle - .056 * nod * nod});
        p.shiftChest({-.115 * s * follow, -.143 * settle, -.289 * crouch + .029 * nod});
        p.head = p.head + V3{s * (-.134 * follow + .102 * cock), -.209 * settle,
                             -.345 * crouch + .057 * nod + .094 * cock};
        p.face = p.face + V3{-12 * settle + 4 * nod, s * (12 * follow + 20 * cock), -9 * s * wag};
        p.back.z += .048 * settle;
        p.bodyTwist -= 11 * s * follow;
        p.haunchTwist += 12 * s * wag;
        p.jaw += (1 - p.jaw) * (puppy() ? .55 + .18 * nod : .15) * settle;
        close(arc(t, .662, .746, .823));
        gaze(.6 * wag, .53 * settle, settle);
        face.joy = puppy() ? .98 * settle : .56 * cock;
        face.tilt = .52 * settle;
        face.widen = face.pupil = face.shine = settle;
        ears(-15 * settle + 9 * nod, 21 * settle - 16 * cock, 18 * follow);
        tail(27 * std::cos(turn - .84) * go - 14 * cock, settle, 13 * settle);
    }

    // A diagonal balance. Wait for the first paw to lift, counter with
    // the far leg, then briefly over-correct before returning each foot.
    void balance() {
        const double lean = beat(t, .033, .267, .779, .941);
        const double leadUp = beat(t, .097, .31, .706, .901);
        const double farUp = beat(t, .209, .399, .649, .808);
        const double extend = beat(t, .288, .431, .574, .691);
        const double slip = arc(t, .492, .577, .684) - .59 * arc(t, .583, .687, .778);
        const double focus = arc(t, .17, .377, .572);
        const double relief = arc(t, .683, .809, .957);
        p.shiftHip({s * (.102 * lean + .053 * slip), 0, .043 * farUp});
        p.shiftChest({s * (-.138 * lean + .061 * slip), -.094 * extend, -.042 * lean});
        p.head = p.head + V3{s * (-.18 * lean + .153 * slip), -.127 * extend,
                             -.072 * lean + .111 * slip + .061 * relief};
        p.face = p.face + V3{-6 * focus - 13 * slip - 6 * relief,
                             s * (-16 * lean + 37 * slip), 13 * s * lean};
        p.bodyTwist -= 8 * s * lean;
        p.haunchTwist += 7 * s * lean;
        auto point = p.legs[lead].root + V3{s * (.288 + .129 * slip),
                                            -.446 - .303 * personality.reach * extend,
                                            -.317 + .271 * extend + .06 * slip};
        paw(lead, leadUp, point, {-47 + 38 * extend, 13 * s, 11 * s});
        foot(3 - lead, farUp, {-.172 * s, .414, .271 + .131 * extend}, {34, 6 * s, -11 * s});
        gaze(.61 * focus - .77 * slip, -.66 * focus, farUp);
        face.wink[lead] = beat(t, .189, .33, .445, .54);
        face.widen = face.shine = farUp;
        face.pupil = .69 * focus - .65 * slip;
        face.joy = .84 * relief;
        close(arc(t, .69, .753, .827));
        ears(13 * slip, 16 * farUp, 17 * focus - 19 * slip);
        tail(28 * focus - 31 * slip, .56 * lean, 13 * farUp);
    }

    // Sit back, gather the two pads, squeeze once, and offer a heart.
    // Keep the paws below the muzzle even on low-slung bodies.
    void heart() {
        const double sit = beat(t, .04, .28, .694, .932);
        const double gather = beat(t, .221, .377, .647, .774);
        const double hug = arc(t, .283, .42, .579);
        const double offer = arc(t, .409, .589, .756);
        const double after = arc(t, .659, .783, .946);
        p.shiftHip({0, -.027 * sit, -.197 * sit});
        p.shiftChest({0, .241 * sit - .073 * offer, .169 * sit - .067 * hug});
        p.head = p.head + V3{.066 * s * hug, .315 * sit - .073 * offer,
                             .203 * sit - .085 * hug + .098 * offer};
        p.face = p.face + V3{6 * hug - 14 * offer, s * (15 * hug - 12 * offer), 9 * s * after};
        p.back.z += .035 * sit;
        p.squeeze += .065 * hug - .032 * offer;
        for (int i = 0; i < 2; ++i) {
            const double sign = i ? -1. : 1.;
            const double lift = beat(t - (i == lead ? 0 : .024), .079, .286, .706, .865);
            const V3 target = p.chest + V3{sign * (.58 - .361 * gather),
                -.454 - .077 * gather - .166 * offer, -.283 + .113 * gather + .073 * offer};
            paw(i, lift, target, {-62 - 31 * gather, -31 * sign * gather, sign * (18 - 24 * gather)});
        }
        p.jaw += (1 - p.jaw) * (puppy() ? .49 : .105) * offer;
        close(beat(t, .246, .375, .481, .583));
        gaze(-.16 * hug, .39 * offer, gather);
        face.joy = face.shine = sit;
        face.widen = face.pupil = offer;
        ears(-11 * hug + 9 * offer, 19 * hug, -15 * after);
        tail(17 * hug - 16 * offer, .67 * sit, 5 * sit);
    }
};

inline Result perform(Pose &p, const SCModel &model, int kind, double phase, double side, double idle) {
    Result result{Expression::take(p, model.dog, SCIdle, idle)};
    if (!valid(kind) || !(phase > 0 && phase < 1)) return result;
    side = side < 0 ? -1. : 1.;
    const int hand = side < 0 ? ForeRight : ForeLeft;
    const double weight = beat(phase, 0, .165, .801, 1);
    flourish_detail::Beat{p, model, phase, side, side, weight, hand}.focus();
    Action act{p, model, phase, side, weight, hand, style(model.species), result};
    switch (kind) {
    case SCTrickPeekaboo: act.peekaboo(); break;
    case SCTrickHighFive: act.highFive(); break;
    case SCTrickTiptoe: act.tiptoe(); break;
    case SCTrickCurtsy: act.curtsy(); break;
    case SCTrickStarJump: act.jump(); break;
    case SCTrickWiggle: act.wiggle(); break;
    case SCTrickBalance: act.balance(); break;
    case SCTrickHeartPaws: act.heart(); break;
    }
    for (int i = 0; i < 2; ++i) {
        const double sign = i ? -1. : 1.;
        flourish_detail::elbow(p.legs[i], sign, weight);
        flourish_detail::Beat::knee(p.legs[i + 2], sign, 0, weight);
    }
    result.face.follow(act.face, weight);
    return result;
}
} // namespace shadow::tricks
