#pragma once
#include "Model.hpp"

// Two layers of ear motion. A pose can be sampled at any time, even when
// generating a cached sleep cycle. Only live movement adds spring follow-through.
namespace shadow {
struct EarCue {
    V3 angle[2]{};

    static EarCue take(int clip, double t, int action = 0, double sign = 1.) {
        EarCue out;
        if (!std::isfinite(t))
            return out;
        constexpr double tau = 6.283185307179586;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double delay = s * sign > 0 ? 0 : .047;
            const auto pulse = [&](double start, double peak, double end) {
                return detail::eased(start, peak, t) * (1 - detail::eased(peak, end, t));
            };
            const auto perk = [&](double start, double peak, double down, double end) {
                return detail::eased(start + delay, peak + delay, t) *
                       (1 - detail::eased(down + delay, end + delay, t));
            };
            V3 a{};
            if (action) {
                // The near ear finds the hand first. Follow the actual
                // release of each action, not the underlying idle clock.
                double alert = perk(.01, .118, .242, .44);
                double flick = pulse(.66 + delay, .74 + delay, .883 + delay);
                if (action == SCFlourishSneeze)
                    flick = pulse(.347 + delay, .447 + delay, .57 + delay)
                          - .65 * pulse(.474 + delay, .584 + delay, .719 + delay);
                if (action == SCFlourishKiss || action == SCFlourishSnuggle)
                    alert *= -.55;
                a = {6.3 * alert - 7 * flick, s * (8.1 * flick - 5 * alert), -s * (6 * alert + 7 * flick)};
            } else if (clip == SCIdle || clip == SCSit) {
                // Listen, hold the bearing for a moment, then let the tip
                // recoil. The opposite ear checks the other side much later.
                const double start = i ? .616 : .135;
                const double f = pulse(start, start+.040, start+.084)
                               - .37 * pulse(start+.064, start+.10, start+.167);
                const double on = perk(.22, .297, .398, .565);
                const double soft = pulse(.601, .777, .933);
                a = {7*on - 13*f - 3*soft, s * (12*f - 6*on + 4*soft),
                     s * (14*f + (i ? -5 : 11)*on)};
            } else if (clip == SCSleep || clip == SCDream) {
                const double start = clip == SCDream ? .48 : .698;
                const double flick = (i ? .18 : 1.) * (pulse(start, start+.037, start+.082)
                                   - .28 * pulse(start+.07, start+.104, start+.143));
                a = {-4*flick, s*4*flick, s*5*flick};
            } else if (clip == SCWalk || clip == SCTrot || clip == SCTiptoe ||
                       clip == SCRun || clip == SCCanter || clip == SCYarn) {
                const bool run = clip == SCRun || clip == SCCanter || clip == SCYarn;
                const double echo = std::sin(tau*(t - (i ? .054 : .012)));
                const double step = std::sin(tau*(2*t - .13) + .21*s);
                a = {run ? -9 + 6*step : 2.9*step, s*(run ? 6+4*echo : 2.6*echo),
                     s*(run ? 6+3*step : 2.4*step)};
            } else if (clip == SCPurr || clip == SCGroom || clip == SCKnead) {
                const double lean = pulse(.025+delay,.245+delay,.421+delay)
                                  - pulse(.513+delay,.739+delay,.94+delay);
                a = {-4*std::abs(lean), 4*lean, 7*lean};
            } else if (clip == SCLeft || clip == SCRight || clip == SCBoth || clip == SCBoop ||
                       clip == SCListen || clip == SCPeek || clip == SCPerk || clip == SCMeow ||
                       clip == SCWake || clip == SCQuick || clip == SCLoading || clip == SCPounce) {
                const double lock = perk(.003, .103, .339, .535);
                const double flick = pulse(.364+delay,.502+delay,.704+delay);
                a = {9*lock - 6*flick, s*(8*flick - 6*lock), s*(9*flick - 11*lock)};
            }
            out.angle[i] = a;
        }
        return out;
    }

    void follow(const EarCue &to, double mix) {
        for (int i = 0; i < 2; ++i)
            angle[i] = angle[i] + (to.angle[i] - angle[i]) * mix;
    }
    void apply(Pose &p, const SCModel &m) const {
        for (int i = 0; i < 2; ++i) {
            const V3 a = angle[i];
            const double reach = (m.dog ? .78 : 1.) * (1 - .39*m.earFold);
            const V3 lift{a.x*reach, a.y*reach, a.z*(reach+.28*m.earFold)};
            const V3 fall{-.67*a.x, -.68*a.y, -.39*a.z};
            // A half-folded ear still has one direction of flex. Blending
            // opposite rotations linearly would cancel a medium drop.
            const double tilt = m.earDrop;
            const double hinge = tilt < .5 ? .18*tilt : 1.-.18*(1.-tilt);
            p.ears[i] = p.ears[i] + lift*(1-hinge) + fall*hinge;
        }
    }
};

struct EarFollow {
    V3 face{}, head{}, offset[2]{}, speed[2]{};
    bool ready = false;
    void apply(Pose &p, const SCModel &m, double dt, double turning, double attention, bool quiet) {
        if (quiet || !ready || !(dt > 0 && dt < .13)) {
            *this = {};
            ready = !quiet;
            face = p.face;
            head = p.head;
            return;
        }
        const V3 pitch = (p.face - face) * (1 / dt);
        const double rise = (p.head.z - head.z) / dt;
        head = p.head;
        face = p.face;
        const double loose = m.earDrop, scale = 1 - .37*m.earFold;
        // The same head acceleration stores more energy in a long pinna or
        // a hanging tip. Upright small ears respond quickly and settle sooner.
        const bool longEar=m.species==SCSpeciesRabbit;
        const bool quick=m.species==SCSpeciesSquirrel||m.species==SCSpeciesHamster||
                         m.species==SCSpeciesFerret||m.species==SCSpeciesGuineaPig;
        const bool prick=m.species==SCSpeciesWolf||m.species==SCSpeciesFox;
        const double response=longEar?.74:quick?1.16:prick?1.07:m.species==SCSpeciesBear?.89:1.;
        const double turn = std::tanh(.005*pitch.z + .159*turning);
        const double bow = std::tanh(.0054*pitch.x + .50*rise);
        const double cant = std::tanh(.006*pitch.y);
        const int steps = std::max(1, int(std::ceil(dt * 150)));
        const double step = dt / steps;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1. : 1.;
            const double listen = attention * (s*attention > 0 ? 1. : .43);
            const V3 upright{-(longEar?8.3:5.4)*bow, -6*cant - 4*turn + 4*listen,
                             (prick?14.:11.)*listen - (longEar?7.3:9.)*turn};
            const V3 pendant{-14.5*bow + 3*s*turn, -12*cant - 8*turn, -13*turn - 4*listen};
            const auto target = upright * (scale*(1-loose)) + pendant * loose;
            const double rate = std::max(20.,(35 - 14*loose)*response) * (i ? .94 : 1.06);
            for (int k = 0; k < steps; ++k) {
                const V3 force = (target - offset[i])*(rate*rate) - speed[i]*((1.32 - .23*loose)*rate);
                speed[i] = speed[i] + force*step;
                offset[i] = offset[i] + speed[i]*step;
            }
            p.ears[i] = p.ears[i] + offset[i];
        }
    }
};
} // namespace shadow
