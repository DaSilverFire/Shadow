#pragma once
#include "Acting.hpp"
#include "Ears.hpp"
#include "Transitions.hpp"
#include "WallpaperMotion.hpp"

// Rehearsals and the desktop share one traveller. Free Roam supplies the
// path in display space, this supplies the corresponding contacts in rig
// space. Nothing is integrated in a draw callback or tied to a refresh rate.
namespace shadow {
struct RoamMotion {
    Feet paws;
    Stride stride;
    Weight carry;
    EarFollow ears;
    Feet::Stance stance;
    SCRoamFrame previous{};
    double dt = 0, heading = 0, speed = 0, lean = 0, rise = 0;
    double stepOffset = 0, watch = 0, glance = 0, gazeLift = 0;
    bool known = false;

    bool holding(const SCRoamFrame &f) const {
        // AppKit may redraw the same instant after a resize or while
        // paused. Do not consume a footfall or relax the ears on repaint.
        return known && f.age>0 && previous.age==f.age && f.size==previous.size &&
               previous.clip==f.clip && previous.phase==f.phase && previous.yaw==f.yaw &&
               previous.anchor.x==f.anchor.x && previous.anchor.y==f.anchor.y && previous.direction==f.direction &&
               previous.meme==f.meme && previous.memePhase==f.memePhase &&
               previous.item==f.item && previous.move==f.move && previous.elapsed==f.elapsed;
    }

    static bool gait(int clip) { return clip == SCWalk || clip == SCTrot || clip == SCRun; }
    static bool swipe(int clip) { return clip == SCLeft || clip == SCRight || clip == SCBoth; }
    static double bell(double t,double start,double peak,double end) {
        return ramp(start,peak,t)*(1.-ramp(peak,end,t));
    }
    static double bridge(int before, int next) {
        if (gait(before) && gait(next)) return (before == SCRun) == (next == SCRun) ? 0. : .096;
        if (swipe(next)) return .092;
        if (next == SCPounce || next == SCLeap) return .136;
        if (next == SCSleep || next == SCLie || next == SCWake) return .29;
        if (gait(next) || gait(before)) return .13;
        return .192;
    }
    static void waveTail(Pose &p, double pitch, double wag, double delay) {
        // Rotate the links, preserving the length of each one. This works
        // on the plumes, the corkscrews and the short tails alike.
        V3 source{}, bent{};
        for (int i = 0; i < tailJoints; ++i) {
            const double along = (i+1.)/tailJoints;
            const V3 tip = p.tail[i];
            const double bend = (.28+.72*along);
            const auto m = matrix(turnBy(pitch*bend,0.,(wag+delay*along)*bend));
            bent = bent + m*(tip-source);
            source = tip;
            p.tail[i] = bent;
        }
    }

    Pose sample(const SCModel &m, const SCRoamFrame &f, double seconds, Easing &blend) {
        const double elapsed = f.age-previous.age;
        if (!known || elapsed < 0 || elapsed > .34 || f.size != previous.size ||
            distance(f.anchor,previous.anchor) > f.size*2.5) {
            *this = {};
            known = true;
            previous = f;
            dt = seconds;
        } else dt = f.age>0 ? std::clamp(elapsed,0.,.15) : seconds;
        const double unit = f.size/standardSize;
        const bool stepping = gait(f.clip) && f.move != SCRoamUnder;
        const bool running = f.clip == SCRun;
        const bool changing = f.move != previous.move || f.elapsed < previous.elapsed-.0001;
        if (changing && f.clip == previous.clip) blend.begin(.16);
        const Vec shift = floorOf(f.anchor)-floorOf(previous.anchor);
        const double turn = dt>0 ? std::clamp(wrap(f.yaw-previous.yaw)/dt,-9.,9.) : 0.;
        const bool travellingShelf = f.move == SCRoamPerch && previous.move == SCRoamPerch &&
                                     previous.ledge == f.ledge;
        if (travellingShelf) paws.carry(shift);
        const Vec velocity = dt>0 && stepping ? shift*(1./dt) : Vec{};
        heading += (turn-heading)*closing(dt,.052);
        const double pace = stepping ? std::min(f.pace/unit,668.) : 0.;
        const double acceleration = dt>0 ? (pace-speed)/dt : 0.;
        speed += (pace-speed)*closing(dt,.08);
        lean += (std::tanh(acceleration*.00048)-lean)*closing(dt,.067);
        const double vertical = dt>0 && (f.air>0 || previous.air>0) ?
            std::tanh((previous.anchor.y-f.anchor.y)/(f.size*dt*2.65)) : 0.;
        rise += (vertical-rise)*closing(dt,.035);
        stance = {};
        stance.root = floorOf(f.anchor);
        stance.yaw = f.yaw;
        stance.size = f.size;
        stance.velocity = velocity;
        stance.turning = heading;
        stance.still = !stepping;
        stance.running = running;
        stance.effort = pace;
        stance.hurry = ramp(460,630,pace);
        const bool support = stepping || f.clip == SCIdle || f.clip == SCSit || f.clip == SCListen ||
                             f.clip == SCLower || f.clip == SCRise || f.clip == SCPerk ||
                             f.clip == SCStalk || f.clip == SCEat || swipe(f.clip);
        stance.grounded = support && f.air < .001 && f.sink < .001 && !f.memePhase;
        if (swipe(f.clip)) stance.lifted = f.clip == SCBoth ? 3 : f.clip == SCLeft ? 1 : 2;
        if (f.clip == SCSit || f.clip == SCLower || f.clip == SCRise) stance.lifted |= 12;
        if (stepping && (!gait(previous.clip) || running != (previous.clip == SCRun))) {
            // Match a gait switch to the support foot, then retain the
            // distance clock. Never restart a walk on an arbitrary paw.
            double best = 1e9;
            stepOffset = 0;
            for (int n=0; n<16; ++n) {
                const double phase = n/16.;
                const double cost = paws.fit(m.at(running ? SCRun : SCWalk,phase),stance);
                if (cost < best) { best = cost; stepOffset = phase-f.phase; }
            }
        }
        stride.move(running,pace,dt);
        Vec effort = velocity*(1./unit);
        const double v = length(effort);
        if (v>500.) effort = effort*(500./v);
        carry.move(dt,effort,heading*.81,stance.grounded ? .83 : .20);
        track(f);
        previous = f;
        const double foot = f.phase+stepOffset;
        if (wallpaper::active(f)) return wallpaper::sample(m,f);
        if (!stepping) return m.at(f.clip,f.phase);
        // A hand-authored local gait takes priority over a procedural mix.
        if (m.edits && !m.edits->frames[f.clip].empty()) return m.at(f.clip,foot-std::floor(foot));
        return stride.sample(m,running,foot-std::floor(foot));
    }

    void track(const SCRoamFrame &f) {
        // Track a prop with the eyes first, then the neck. Its height is
        // relative to the head, never a change of heading on the floor.
        const double t = f.elapsed;
        const bool flying = f.item == SCRoamFeather || f.item == SCRoamButterfly || f.item == SCRoamBubbles;
        double down = 0, attention = 0, sideways = 0;
        if (f.item && f.play > 0 && f.item != SCRoamBox && f.clip != SCEat && f.clip != SCYum) {
            const double across = (f.toy.x-f.anchor.x)/f.size;
            const double high = (f.anchor.y-f.toy.y)/f.size;
            const double range = std::hypot(across,high-.42);
            attention = f.play*(f.clip == SCLeap || f.clip == SCPounce ? .54 : 1.);
            down = std::clamp((.37-high)/(.35+.41*range),-1.,1.);
            if (!flying) down *= .82;
            const double angle = std::atan2(across,.17+.21*std::abs(across));
            sideways = std::clamp(wrap(angle-f.yaw)*.88,-.64,.64);
        } else if (f.move == SCRoamPerch) {
            attention = bell(t,.19,.83,1.95);
            down = .89;
            sideways = .47*std::sin(3.8*t)*f.direction;
        } else if (f.item == SCRoamBox) {
            attention = bell(t,1.78,2.36,3.46);
            sideways = f.direction*.79*std::sin((t-1.76)*4.6);
            down = -.32;
        }
        watch += (sideways*attention-watch)*closing(dt,.095);
        glance += (sideways*attention-glance)*closing(dt,.031);
        gazeLift += (-down*attention-gazeLift)*closing(dt,.063);
    }

    void act(Pose &p,const SCModel &m,const SCRoamFrame &f) const {
        if (wallpaper::active(f) || (f.meme && f.memePhase > 0)) return;
        if (f.clip == SCSleep || f.clip == SCLie || f.clip == SCWake || f.move == SCRoamUnder) return;
        const double t = f.elapsed, side = f.direction;
        const bool tiny = m.species == SCSpeciesHamster || m.species == SCSpeciesGuineaPig;
        const bool heavy = m.species == SCSpeciesBear || m.species == SCSpeciesRedPanda;
        const bool canine = m.species == SCSpeciesDog || m.species == SCSpeciesWolf;
        const bool spring = m.species == SCSpeciesRabbit || m.species == SCSpeciesSquirrel;
        const double amplitude = tiny ? .64 : heavy ? .82 : 1.;
        const double yaw = std::tanh(heading*.213);
        const double active = f.meme ? 1.-ramp(.48,.83,t) : 1.;
        if (stance.grounded) {
            const double bank = yaw*amplitude*active;
            const double forward = lean*amplitude;
            p.shiftChest({.048*bank,-.073*forward,-.034*std::abs(forward)});
            p.shiftHip({-.019*bank,-.011*forward,-.026*std::max(0.,-forward)});
            p.bodyTwist += 4.7*bank;
            p.haunchTwist -= 3.3*bank;
            p.head = p.head + V3{.084*bank,-.085*forward,-.041*std::abs(forward)};
            p.face.x += 4.4*forward;
            p.face.y -= 6.2*bank;
            p.face.z += 12.6*bank;
            p.ears[yaw>0 ? 0:1].z += 7.3*bank;
            if (gait(f.clip)) {
                const double stretch = ramp(170.,425.,speed);
                p.ears[0].x -= 5.1*stretch;
                p.ears[1].x -= 5.4*stretch;
                p.face.x -= 3.1*stretch;
                if (canine) p.jaw = std::max(p.jaw,.16*stretch);
            }
        }
        p.face.x -= 11.1*gazeLift;
        p.face.z += 16.2*watch;
        p.face.y += 4.2*watch;
        p.gaze.x = std::clamp(p.gaze.x+.65*glance+.46*yaw*active,-1.,1.);
        p.gaze.y = std::clamp(p.gaze.y+.77*gazeLift,-1.,1.);
        p.head.z += .049*gazeLift;
        if (f.move == SCRoamPerch) {
            const double peer = bell(t,.34,.97,1.78);
            p.shiftChest({0,-.052*peer,-.036*peer});
            p.head.y -= .097*peer;
            p.face.y += side*4.6*peer;
            waveTail(p,-6*peer,5.1*peer,-9.2*peer);
        }
        if (f.clip == SCPounce || f.clip == SCLeap) {
            const double phase = f.phase;
            const double fall = f.clip == SCLeap ? .655:.68;
            const double load = bell(phase,0,.124,.222);
            const double fly = ramp(.181,.288,phase)*(1.-ramp(fall-.099,fall,phase));
            const double catchIt = bell(phase,fall-.054,fall+.035,.91);
            const double rebound = bell(phase,fall+.056,.853,.98);
            const double force = heavy ? 1.14 : tiny ? .73 : 1.;
            const double push = force*(.044*load+.077*catchIt-.027*rebound);
            p.shiftHip({0,.042*load,-push*.77});
            p.shiftChest({0,-.029*catchIt,-push});
            p.head = p.head + V3{0,-.039*fly,-1.17*push};
            p.face.x += -9.4*rise*fly + 5.4*catchIt - 3.2*rebound;
            p.squeeze += .031*catchIt + .021*load - .019*fly;
            for (int i=0; i<2; ++i) {
                const double leading = (i == ForeLeft) == (side>0) ? 1. : -1.;
                const double kick = bell(phase,.207,.33+.02*leading,.545);
                const double tuck = bell(phase,.37,.548+.014*leading,fall);
                if (f.clip == SCPounce) {
                    p.shiftPaw(i,{.018*leading*fly,-.063*leading*fly,.057*fly+.041*leading*kick});
                    p.shiftPaw(i+2,{0.,(.094*kick-.076*tuck)*amplitude,
                                     (spring ? .172:.11)*tuck+.021*leading*fly});
                }
                p.ears[i].x -= (canine ? 11. : 7.)*(fly+.49*load);
                p.blink[i] = std::max(p.blink[i],.50*catchIt);
            }
            waveTail(p,(-11.7*rise+6.4)*fly+10.5*catchIt,-4.4*side*fly,side*7.4*fly);
        }
        if (f.item == SCRoamFood) {
            const double sniff = bell(t,1.57,1.83,2.11);
            const double tick = std::sin((t-1.69)*35.);
            p.head.y -= (.076+.023*tick)*sniff;
            p.face.x += (7.+2.9*tick)*sniff;
            p.ears[0].x += 7.*sniff;
            if (f.clip == SCEat) {
                const double chew = bell(f.phase,.16,.46,.88);
                p.head.z += .032*chew;
                p.face.y -= 3.9*side*chew;
                p.blink[0] = std::max(p.blink[0],.33*chew);
                p.blink[1] = std::max(p.blink[1],.33*chew);
            }
        }
        if (f.item == SCRoamButterfly) {
            const double nose = bell(t,3.29,3.96,4.76);
            p.face.y += 10.3*side*nose;
            p.face.x -= 6.4*nose;
            p.gaze.z += .14*nose;
            p.blink[side>0 ? 0:1] = std::max(p.blink[side>0 ? 0:1],.74*bell(t,4.19,4.32,4.51));
        }
        if (f.clip == SCStalk && f.item) {
            const double wiggle = std::sin(t*(canine?14.2:18.4))*ramp(.0,.28,t)*amplitude;
            p.shiftHip({.047*wiggle,0,0});
            p.haunchTwist += 4.1*wiggle;
            waveTail(p,3.,-11.*wiggle,-8.*wiggle);
        }
        if (swipe(f.clip)) {
            if (f.item == SCRoamBubbles || f.item == SCRoamFeather) {
                const double open = bell(f.phase,.08,.273,.449);
                const double angle = bell(f.phase,.014,.20,.52);
                const bool across = (f.clip == SCLeft && side<0) || (f.clip == SCRight && side>0);
                for (int i=0; i<2; ++i) {
                    if (!(stance.lifted & (1u<<i))) continue;
                    const double lift = across ? .141 : .044;
                    p.shiftPaw(i,{.026*side*open,-.103*open,lift*open});
                }
                p.head.x -= .079*side*angle;
                p.head.y += .044*angle;
                p.face.y -= 6.3*side*angle;
            }
            const double prep = bell(f.phase,0,.215,.52);
            const double reach = bell(f.phase,.22,.42,.77);
            const double off = f.clip == SCBoth ? 0. : (f.clip == SCLeft ? 1. : -1.);
            p.shiftChest({.043*off*prep,-.043*reach,0});
            p.head.x += .066*off*prep;
            p.face.y -= 5.5*off*prep;
            p.ears[off>0 ? 0:1].z += 7.7*off*reach;
            waveTail(p,4.*prep,-6.1*off*reach,-6.7*off*reach);
        }
    }

    void finish(Pose &p, const SCModel &m, const SCRoamFrame &f, bool blending) {
        // The paper contact is sampled in clip space. A retained desk
        // foot lock or ear spring would fight the hook or lag on a seek.
        if (wallpaper::active(f)) {
            paws.reset();
            ears = {};
            Feet::keepAbove(p);
            return;
        }
        const bool sleeping = f.move == SCRoamNap;
        const bool absorbed = (f.meme && f.memePhase > 0) || sleeping || f.move == SCRoamUnder;
        if (absorbed) {
            paws.reset();
            ears = {};
            if (blending && !f.meme) Feet::keepAbove(p);
            return;
        }
        if (stance.grounded && !f.meme) carry.apply(p,f.yaw);
        ears.apply(p,m,dt,heading,p.gaze.x,false);
        paws.place(p,dt,stance);
        if (blending || stance.grounded) Feet::keepAbove(p);
    }
};
} // namespace shadow
