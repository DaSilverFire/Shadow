#pragma once
// An expression follows the performance already playing. No additional timer,
// random-number stream, file channels or changes to the walking skeleton.
#include "Ears.hpp"

namespace shadow {
struct Expression {
    double widen = 0, tilt = 0, pupil = 0, shine = 0, joy = 0;
    double wink[2]{}, squint = 0, ears = 0, articulation = 0;
    EarCue listening;
    // Keep the fox's closed rest frame while the expression follows a sniff,
    // a cheek stroke or a pair of short yips. The canine hinge stays closed
    // below .11 and a large, sustained opening would read as a dog pant.
    double foxJaw = 0.;

    static Expression take(const Pose &p, bool dog, int clip, double at, int action = 0,
                           double phase = 0, double side = 1, bool petting = false,
                           bool tracking = false) {
        const auto ease = [](double t, double a, double b) { return detail::eased(a, b, t); };
        const auto pulse = [=](double t, double start, double in, double out, double end) {
            return ease(t, start, in) * (1 - ease(t, out, end));
        };
        const auto arc = [=](double t, double a, double b, double c) { return pulse(t, a, b, b, c); };
        const auto beat = [=](double a, double b, double c, double d) {
            return pulse(phase, a, b, c, d);
        };
        Expression e;
        if (clip == SCSleep || clip == SCDream)
            e.listening = EarCue::take(clip, at);
        if (clip == SCSleep || clip == SCDream || clip == SCLie || clip == SCResettle ||
            clip == SCBelly || p.spiral > .07 || !std::isfinite(at + phase))
            return e;
        at = std::clamp(at, 0., 1.);
        e.listening = EarCue::take(clip, at, 0, clip == SCRight ? -1. : 1.);
        // The authored third gaze channel carries attention. Let the pupil
        // react to it before the ears settle and the head finishes its turn.
        const double interest = std::clamp(p.gaze.z, 0., 1.);
        e.pupil = .72 * interest;
        e.widen = .52 * interest;
        e.shine = .52 * ease(interest, .12, .84);
        e.ears = .42 * interest;
        switch (clip) {
        case SCIdle:
        case SCSit: {
            // A thought passing over the face, with a slightly early outside ear.
            const double look = pulse(at, .255, .338, .426, .546);
            const double soft = pulse(at, .612, .716, .79, .902);
            e.widen += .38 * look;
            e.pupil += .31 * look;
            e.shine += .37 * look;
            e.ears += .41 * look - .18 * soft;
            e.tilt = -.31 * look;
            e.squint = .12 * soft;
            e.joy = (clip == SCSit ? .51 : .17) * soft;
            break;
        }
        case SCLeft:
        case SCRight:
        case SCBoth: {
            const double on = pulse(at, .01, .133, .289, .475), contact = arc(at, .243, .431, .732);
            e.widen = .84 * on;
            e.pupil = .81 * on - .55 * contact;
            e.shine = on;
            e.tilt = .52 * contact;
            e.ears = .74 * on - .63 * contact;
            e.squint = .25 * contact;
            e.joy = .73 * arc(at, .435, .694, .98);
            break;
        }
        case SCWalk:
        case SCTrot:
        case SCTiptoe:
            e.ears = .36 + .21 * std::sin(at * 6.2831853);
            e.pupil = .23 * interest;
            break;
        case SCCarry:
        case SCEat:
            if (dog) e.articulation = .75;
            break;
        case SCRun:
        case SCCanter:
        case SCStalk:
        case SCPounce:
        case SCYarn: {
            const double on = (clip == SCPounce ? 1 - ease(at, .58, .85) : 1.);
            e.pupil = (dog ? -.27 : -.84) * on;
            e.widen = 0;
            e.squint = (clip == SCStalk ? .32 : dog ? .09 : .165) * on;
            e.tilt = (dog ? .46 : .88) * on;
            e.shine = .35;
            e.joy = dog ? .68 : 0;
            break;
        }
        case SCStretch:
        case SCGroom:
        case SCKnead:
        case SCGroove:
        case SCYum:
        case SCYawn:
        case SCScratch:
        case SCPurr: {
            const double content = pulse(at, .015, .16, .811, .997);
            e.joy = (clip == SCGroom ? .46 : 1.) * content;
            if (clip == SCYawn)
                e.articulation = .78 * content;
            if (clip == SCYum || clip == SCGroom)
                e.articulation = -.84 * content;
            e.shine = .69 * content;
            e.pupil = .55 * content;
            e.ears = -.28 * content;
            e.squint = (clip == SCPurr ? .235 : .10) * content;
            break;
        }
        case SCWake:
        case SCQuick: {
            const double pop = arc(at, .23, .62, .974);
            e.widen = .84 * pop;
            e.pupil = .8 * pop;
            e.shine = pop;
            e.ears = pop;
            e.squint = .26 * pulse(at, .03, .25, .33, .61);
            break;
        }
        case SCListen:
        case SCPerk:
        case SCPeek:
        case SCMeow:
        case SCLeap:
        case SCLoading: {
            const double found = pulse(at, .024, .215, .607, .932);
            e.widen = found;
            e.tilt = -.65 * found;
            e.pupil = .92 * found;
            e.ears = .72 * found;
            e.shine = found;
            if (clip == SCMeow) {
                e.joy = found;
                e.articulation = (dog ? .53 : .62) * found;
            }
            break;
        }
        case SCWobble:
        case SCPuff:
        case SCRear:
        case SCTiny:
        case SCTrip:
        case SCTeeter:
        case SCCopter:
        case SCCoin:
        case SCTimber:
        case SCSpin: {
            const double shock = pulse(at, .015, .087, .188, .331);
            e.widen = shock;
            e.pupil = -.96 * shock;
            e.tilt = -.55 * shock;
            e.ears = -.78 * shock;
            break;
        }
        default:
            break;
        }
        if (dog && !action) {
            switch (clip) {
            case SCIdle:
            case SCSit:
            case SCListen:
            case SCLoading:
                // Two unequal breaths settle behind the nose dips.
                e.foxJaw = .427 * pulse(at, .527, .615, .646, .699)
                         + .376 * pulse(at, .686, .752, .778, .886);
                break;
            case SCPurr:
                // A quick, happy chuff when the cheek bears the hand's weight.
                e.foxJaw = .438 * pulse(at, .113, .286, .334, .487)
                         + .398 * pulse(at, .529, .666, .717, .895);
                break;
            case SCMeow:
                // Lift the leading and trailing edges of each note, keeping
                // the small silence in the middle and the original peaks.
                e.foxJaw = .486 * pulse(at, .092, .212, .295, .392)
                         + .423 * pulse(at, .419, .499, .564, .716);
                break;
            case SCRun:
            case SCCanter:
                e.foxJaw = .272 + .073 * std::cos(at * 6.2831853 - 2.58);
                break;
            case SCLeft:
            case SCRight:
            case SCBoth:
                e.foxJaw = .326 * arc(at, .342, .577, .929);
                break;
            }
        }
        if (tracking && !action && (clip == SCIdle || clip == SCWalk)) {
            e.widen = .84;
            e.pupil = .95;
            e.shine = 1;
            e.ears = .81;
            e.squint = 0;
        }
        if (petting && !action) {
            e.joy = 1;
            e.shine = .85;
            e.pupil = .89;
            e.ears = -.75;
            e.tilt = -.3;
        }
        if (action && phase > 0 && phase < 1) {
            Expression g;
            if (action < SCFlourishGnarp)
                g.listening = EarCue::take(clip, phase, action, side);
            const double weight = beat(0, .16, .811, 1);
            switch (action) {
            case SCFlourishGnarp:
            case SCFlourishGeeble: {
                const double lift = beat(.18, .32, .62, .79);
                const double send = arc(phase,.31,.39,.48) + arc(phase,.505,.59,.69);
                g.pupil = .88 - (dog ? .72 : 1.74)*send;
                g.widen = lift;
                g.articulation = dog ? .86*lift : send;
                g.tilt = dog ? -.55 : .28*send;
                g.shine = .64+.36*lift;
                g.joy = .53*beat(.744,.824,.89,.99);
                break;
            }
            case SCFlourishKeys:
                g.squint = .26 * beat(.14,.231,.69,.81);
                g.shine = .83;
                g.joy = .8;
                g.widen = beat(.693,.772,.87,.98);
                break;
            case SCFlourishBanana:
                g.widen = .8;
                g.pupil = g.shine = 1;
                g.tilt = -.96;
                g.articulation = beat(.2,.299,.574,.635);
                g.joy = .52 * beat(.69,.772,.89,1.);
                break;
            case SCFlourishToast:
                g.squint = .33*beat(.11,.188,.35,.41);
                g.widen = beat(.389,.428,.57,.664);
                g.pupil = .81 - 1.71*g.widen;
                g.shine = .78;
                g.articulation = g.widen;
                g.joy = beat(.631,.692,.85,.973);
                break;
            case SCFlourishWow:
                g.tilt = .84 * beat(.121,.244,.538,.704);
                g.squint = .23 * beat(.077,.16,.394,.54);
                g.widen = beat(.4,.492,.581,.631);
                g.joy = g.shine = beat(.562,.709,.879,.958);
                g.pupil = g.joy - .33;
                break;
            case SCFlourishFetch:
                g.widen = .93;
                g.articulation = 1;
                g.ears = .26;
                g.pupil = g.shine = .94;
                break;
            case SCFlourishSnoop:
                g.tilt = -.66;
                g.squint = .55*(arc(phase,.47,.522,.58)+arc(phase,.59,.632,.695));
                g.pupil = .75;
                g.widen = .63;
                g.joy = g.shine = beat(.71,.79,.836,.964);
                break;
            case SCFlourishBongo:
                g.widen = .59;
                g.joy = g.shine = beat(.085,.176,.834,.979);
                g.tilt = .36 * std::sin(21.17*phase);
                g.pupil = .71;
                break;
            case SCFlourishHuh:
                g.widen = g.shine = beat(.321,.479,.681,.806);
                g.tilt = .962 * (beat(.03,.135,.217,.296) - g.widen);
                g.squint = .31 * beat(.168,.26,.398,.471);
                g.pupil = 1.63*g.widen - .646;
                g.articulation = .54*g.widen;
                break;
            case SCFlourishSip:
                g.articulation = beat(.242,.35,.578,.692);
                g.widen = beat(.03,.12,.19,.244);
                g.tilt = -.48;
                g.squint = .21*beat(.092,.172,.696,.804);
                g.joy = g.shine = beat(.593,.739,.855,.93);
                break;
            case SCFlourishBonk:
                g.widen = g.shine = beat(.138,.243,.651,.893);
                g.tilt = -.73 + .7 * beat(.277,.338,.63,.801);
                g.pupil = .68 - 1.42 * beat(.323,.36,.664,.758);
                g.joy = beat(.712,.824,.92,1);
                break;
            case SCFlourishSong:
                g.articulation = .944;
                g.tilt = -.3;
                g.pupil = .65;
                g.joy = g.shine = .94;
                break;
            case SCFlourishDive:
                g.widen = .89;
                g.pupil = .85*beat(.035,.12,.301,.437);
                g.tilt = -.72;
                g.joy = g.shine = beat(.574,.731,.855,.956);
                break;
            case SCFlourishPhone:
                g.widen = g.shine = beat(.201,.387,.611,.698);
                g.pupil = .83;
                g.joy = .968 * beat(.329,.429,.74,.949);
                g.tilt = .66;
                g.articulation = .547;
                break;
            case SCFlourishLeaves:
                g.widen = g.pupil = .916;
                g.tilt = .82 * beat(.31,.435,.579,.683);
                g.joy = g.shine = beat(.567,.694,.803,.984);
                break;
            case SCFlourishStack:
                g.widen = g.pupil = beat(.234,.366,.557,.652);
                g.tilt = -.68;
                g.joy = g.shine = beat(.612,.693,.821,.954);
                break;
            case SCFlourishCarrot:
                g.squint = .116;
                g.widen = .95 * beat(.018,.111,.185,.4);
                g.joy = g.shine = beat(.155,.247,.872,.991);
                g.pupil = .862;
                g.articulation = -.56;
                break;
            case SCFlourishMagic:
                g.widen = g.pupil = .86;
                g.shine = g.joy = beat(.191,.342,.711,.903);
                g.wink[side < 0 ? 1 : 0] = beat(.673,.762,.852,.956);
                break;
            case SCFlourishMoon:
                g.widen = g.shine = beat(.372,.66,.805,.967);
                g.pupil = 1.37*g.widen - .42;
                g.joy = beat(.698,.781,.87,.963);
                break;
            case SCFlourishBamboo:
                g.tilt = -.45;
                g.joy = g.shine = beat(.158,.256,.835,.946);
                g.pupil = .69;
                g.articulation = -.39;
                break;
            case SCFlourishBee:
                g.widen = beat(.164,.289,.617,.761);
                g.pupil = .86 - 1.69*g.widen;
                g.ears = -.55*g.widen;
                g.shine = g.joy = beat(.651,.751,.851,.961);
                break;
            case SCFlourishSushi:
                g.widen = beat(.274,.357,.555,.683);
                g.pupil = -.41 + .91*g.widen;
                g.tilt = .86*g.widen;
                g.joy = g.shine = beat(.629,.742,.827,.966);
                break;
            case SCFlourishLantern:
                g.tilt = .37;
                g.shine = g.pupil = beat(.166,.257,.874,.971);
                g.joy = .76*g.shine;
                g.wink[side<0 ? 1 : 0] = beat(.66,.74,.78,.887);
                break;
            case SCFlourishBin:
                g.pupil = g.widen = beat(.315,.44,.621,.732);
                g.tilt = .81;
                g.shine = g.joy = beat(.477,.563,.899,.967);
                break;
            case SCFlourishCookie:
                g.squint = .32*beat(.024,.107,.215,.326);
                g.pupil = g.shine = beat(.233,.328,.771,.892);
                g.widen = beat(.226,.405,.537,.65);
                g.joy = beat(.51,.603,.75,.927);
                break;
            case SCFlourishSplash:
                g.joy = g.shine = .88;
                g.widen = beat(.499,.642,.702,.768);
                g.pupil = .89 - .79*g.widen;
                break;
            case SCFlourishSleuth:
                g.wink[0] = beat(.18,.244,.584,.725);
                g.widen = g.pupil = beat(.43,.531,.729,.839);
                g.joy = g.shine = beat(.61,.765,.855,.951);
                break;
            case SCFlourishCheer:
                g.joy = g.shine = beat(.09,.21,.83,.95);
                g.pupil = .82;
                break;
            case SCFlourishSolo:
                g.articulation = .91*(beat(.22,.31,.55,.63)+beat(.66,.73,.77,.83));
                g.squint = .39*g.articulation;
                g.shine = .7;
                break;
            case SCFlourishDiver:
                g.pupil = g.widen = .75;
                g.joy = beat(.64,.747,.86,.98);
                break;
            case SCFlourishSpa:
                g.joy = .83;
                g.squint = beat(.19,.312,.63,.74);
                break;
            case SCFlourishDisco:
                g.widen = g.shine = .97;
                g.joy = beat(.14,.21,.698,.775);
                break;
            case SCFlourishTwist:
                g.widen = beat(.521,.67,.79,.84);
                g.pupil = .63+.29*g.widen;
                g.shine = .83;
                break;
            case SCFlourishMidnight:
                g.articulation = .91*(beat(.174,.25,.311,.37)+beat(.386,.448,.694,.786));
                g.squint = .44*g.articulation;
                break;
            case SCFlourishParade:
                g.articulation = .92*(beat(.209,.266,.319,.374)+beat(.555,.613,.688,.736));
                break;
            case SCFlourishBeekeeper:
                g.articulation = -beat(.397,.458,.619,.681);
                break;
            case SCFlourishPeek:
            case SCFlourishHook:
                g.widen = .91;
                g.pupil = .92;
                g.shine = .97;
                g.ears = 1;
                g.tilt = -.79;
                break;
            case SCFlourishWave:
                g.joy = 1;
                g.widen = .52;
                g.pupil = .81;
                g.shine = .97;
                g.wink[side < 0 ? 1 : 0] = beat(.293, .396, .505, .634);
                g.ears = .45;
                break;
            case SCFlourishHop:
            case SCFlourishPlay:
                g.tilt = .53;
                g.pupil = dog ? .82 : -.29;
                g.shine = .87;
                g.squint = .18 * beat(.17, .291, .38, .57);
                g.joy = .9;
                g.ears = .52;
                break;
            case SCFlourishSnuggle:
                g.joy = 1;
                g.shine = .94;
                g.pupil = 1;
                g.tilt = -.55;
                g.ears = dog ? .42 : -.68;
                if (!dog)
                    g.squint = .35;
                break;
            case SCFlourishSneeze: {
                const double hitch = beat(.02, .16, .245, .395);
                const double exhale =
                    beat(.359, .427, .492, .548) + (dog ? .93 * beat(.601, .654, .699, .744) : 0.);
                const double relief = beat(dog ? .703 : .516, dog ? .78 : .60, .849, .99);
                g.tilt = -.84 * hitch + .52 * exhale;
                g.pupil = .92 * hitch - .69 * relief;
                g.squint = .24 * hitch + .76 * exhale;
                g.widen = relief;
                g.ears = -exhale;
                g.shine = relief;
                g.joy = .56 * relief;
                g.articulation = .77 * hitch + .46 * exhale;
                break;
            }
            case SCFlourishCatch: {
                const double hunt = beat(.07, .166, .29, .416);
                if (dog) g.articulation = .85 * beat(.15, .28, .49, .61);
                const double lost = beat(.608, .74, .871, .986);
                g.tilt = .84 * hunt - .77 * lost;
                g.widen = .75 * hunt + lost;
                g.pupil = .97 * hunt + (dog ? .33 : -.96) * lost;
                g.shine = std::max(hunt, lost);
                g.ears = hunt + lost;
                g.joy = dog ? .96 * lost : .4 * beat(.447, .545, .642, .723);
                break;
            }
            case SCFlourishKiss:
                // Lift the tip on the two puppy kisses. The cat makes a
                // single little rounded breath as the paw moves away.
                g.articulation = dog ? -std::max(arc(phase, .287, .474, .589), arc(phase, .541, .704, .861))
                                     : beat(.465, .588, .69, .81);
                g.ears = -.52;
                g.pupil = 1;
                g.joy = 1;
                g.tilt = -.32;
                g.shine = 1;
                g.squint = .135;
                g.wink[side > 0 ? 1 : 0] = dog ? .0 : beat(.557, .671, .830, .926);
                break;
            case SCFlourishShow:
                g.articulation = dog ? beat(.26, .378, .655, .765) : 0;
                g.widen = dog ? .44 : 1;
                g.ears = -.61;
                g.pupil = dog ? .61 : -1;
                g.shine = dog ? .65 : .36;
                g.tilt = dog ? -.41 : -.85;
                g.joy = dog ? .78 : 0;
                break;
            default:
                return e;
            }
            e.follow(g, weight);
        }
        e.pupil = std::clamp(e.pupil, -1., 1.);
        e.widen = std::clamp(e.widen, 0., 1.);
        e.shine = std::clamp(e.shine, 0., 1.);
        return e;
    }
    static Expression sprint(const Pose &p, bool dog, int finish, double t) {
        auto e = take(p, dog, SCRun, 0);
        if (finish)
            e.follow(Expression{}, detail::eased(.06, .53, t));
        return e;
    }
    void follow(const Expression &target, double k) {
        const auto go = [k](double &a, double b) { a += (b - a) * k; };
        go(widen, target.widen);
        go(tilt, target.tilt);
        go(pupil, target.pupil);
        go(shine, target.shine);
        go(joy, target.joy);
        go(articulation, target.articulation);
        go(foxJaw, target.foxJaw);
        listening.follow(target.listening, k);
        go(squint, target.squint);
        go(ears, target.ears);
        go(wink[0], target.wink[0]);
        go(wink[1], target.wink[1]);
    }
    void perform(Pose &p, const SCModel &m) const {
        const bool dog = m.dog;
        listening.apply(p, m);
        for (int i = 0; i < 2; ++i) {
            const double side = i ? -1. : 1.;
            const double shut = std::max(squint, wink[i]);
            p.blink[i] = std::clamp(p.blink[i] + (1 - p.blink[i]) * shut, 0., 1.);
            p.ears[i].z += side * (dog ? 6. : 9.) * ears;
            p.ears[i].x += 3.4 * wink[i] - 3.7 * ears;
        }
        // The dog opens into a pant. Cats keep the original, much simpler muzzle.
        if (m.species == SCSpeciesDog)
            p.jaw = std::clamp(p.jaw + .26 * joy * (1 - p.jaw), 0., 1.);
        else if (m.species == SCSpeciesFox)
            p.jaw = std::clamp(p.jaw + foxJaw * (1 - p.jaw), 0., 1.);
        else if (m.species == SCSpeciesCat && joy > .18)
            p.jaw *= 1 - detail::eased(.18,.74,joy) * (1 - detail::eased(.305,.52,p.jaw)) *
                             (1 - std::abs(articulation));
    }
    void finish(const Skeleton &rig, const Pose &p, Bones &b) const {
        const M3 world = b[rig.head].axes * transposed(rig.rest[rig.head].axes);
        for (int i = 0; i < 2; ++i) {
            const double side = i ? -1. : 1.;
            const double open = 1 - detail::eased(.19, .65, p.blink[i]);
            const double bright = widen * open;
            const auto turn =
                world * matrix(turnBy(0, -side * 9.25 * tilt * open, 0)) * transposed(world);
            for (const int bone : {rig.eye[i], rig.gaze[i]}) {
                if (bone < 0)
                    continue;
                auto &spot = b[bone];
                spot.axes = turn * spot.axes;
                spot.stretch.x *= 1 + .103 * bright;
                spot.stretch.y *= 1 + .141 * bright;
                const double depth = .013 * bright + .007 * std::abs(tilt) * open;
                spot.at = spot.at + world * V3{0, -depth, .009 * bright};
            }
            if (rig.lid[i] >= 0) {
                auto &lid = b[rig.lid[i]];
                const double smile = joy * detail::eased(.78, .946, p.blink[i]);
                lid.stretch.x *= 1 + .082 * smile;
                lid.stretch.y *= 1 + .35 * smile;
                lid.at = lid.at + world * V3{0, -.012 * smile, .007 * smile};
            }
        }
        if (rig.jaw >= 0)
            b[rig.jaw].stretch.x *= 1 + .16 * joy;
    }
    SCFace material(const Pose &p) const {
        const double dim = 1 - detail::eased(.02, .49, p.spiral);
        return {float(pupil * dim), float(shine * dim), float(joy * dim),
                float(std::clamp(p.jaw, 0., 1.)), float(articulation * dim)};
    }
};
} // namespace shadow
