#pragma once
#include "Model.hpp"
#include "Follow.hpp"

namespace shadow {
// A real primary drag chooses one style. Ordinary note and ball carries
// continue to use the authored tracks and never consume a choice.
struct DragActing {
    int next = SCDragHangOn, active = -1;
    double time = 0, travel = 0, pace = 0, drive = 0, bank = 0, low = 0;
    double hang = 0, slide = 0;

    void follow(bool dragging) {
        if (!dragging) { active = -1; return; }
        if (active >= 0) return;
        active = next;
        next = (next + 1) % SCDragCount;
        if (hang == 0 && slide == 0 && low < .01)
            time = travel = pace = drive = bank = 0;
    }

    void step(double dt, double speed, double effort, double turning, double grip, double velocity, bool reached) {
        const auto h = std::min(.05, dt);
        if (active < 0 && grip == 0) {
            hang = slide = low = 0;
            return;
        }
        const auto change = [&](double &value, int which) {
            value = std::clamp(value + (active == which && reached ? h / .45 : -h / .31), 0., 1.);
        };
        change(hang, SCDragHangOn);
        change(slide, SCDragBellySlide);
        drive += (std::tanh(.0042 * velocity) - drive) * closing(h,.086);
        bank += (std::tanh(.155 * turning) - bank) * closing(h,.129);
        low += ((active == SCDragLowTug ? 1. : 0.) - low) * closing(h,.055);
        pace += (ramp(12.,285.,effort) - pace) * closing(h,.096);
        time += h * speed;
        travel += h * speed * (.64 + 1.4 * pace);
    }

    double suspended() const { return ramp(0.,1.,hang); }
    bool airborne() const { return hang > 0 || slide > 0; }

    // The wrists can be closer together than the shoulders. Solve the two
    // links in their bend plane so a fast turn cannot lengthen either link.
    static V3 joint(V3 start, V3 end, V3 pole, double a, double b) {
        const V3 delta = end - start;
        const double d = std::max(1.e-6, length(delta));
        const auto axis = delta * (1 / d);
        const auto side = pole - axis * dot(pole,axis);
        const double projected = (a*a + d*d - b*b) / (2*d);
        const double bend = std::sqrt(std::max(0.,a*a - projected*projected));
        return start + axis * projected + side * (bend / std::max(1.e-6,length(side)));
    }

    void hangOn(Pose &p, const SCModel &m, double w) const {
        const double sw = std::sin(tau*.79*time);
        const double sway = .215*sw + .19*bank;
        const double bob = .031*std::cos(tau*1.58*time);
        const double beat = tau*(1.24*time + .056*std::sin(3*time));
        const auto blend = [w](V3 &value, V3 goal) { value = value + (goal-value)*w; };
        const V3 chest{.17*sway, -.55, 1.414+bob};
        const V3 pelvis{sway, .036+.17*drive, .932+bob};
        p.shiftHip((pelvis-p.hip)*w);
        p.shiftChest((chest-p.chest)*w);
        blend(p.head,{.036*sway,-.488,1.980+bob});
        blend(p.face,{-15.-4.*drive,-9.*sw,-19.*bank+11.*sw});
        p.bodyTwist += 8*w*sw;
        const auto &r=m.rig;
        for (int i=0;i<2;++i) {
            const double side=i ? -1. : 1.;
            // A short, slightly bent grip. The panel follows the solved
            // wrist midpoint instead of pulling the forelegs to the dot.
            auto &arm=p.legs[i];
            const V3 shoulder=chest+V3{side*.286,-.133,.018};
            const V3 wrist{side*.179,-1.286,1.769+.011*side*sw};
            const auto elbow=joint(shoulder,wrist,{side,-.20,-.69},
                                   r.length[r.arm[i]],r.length[r.forearm[i]]);
            blend(arm.root,shoulder);
            blend(arm.bend,elbow);
            blend(arm.paw,wrist);
            arm.toe.x += (-71.-arm.toe.x)*w;

            // Each leg trails its own hip. Leave room for the knee, ankle
            // and foot even at the top of the small alternating kick.
            auto &leg=p.legs[2+i];
            const double kick=side*std::sin(beat);
            const V3 socket=pelvis+V3{side*.255,.016,-.012};
            const V3 ankle=socket+V3{side*.084+.144*sway,.151+.117*drive-.136*kick,
                                     -.655+.046*side*std::cos(beat)};
            const V3 knee=joint(socket,ankle,{side*.32,-1.,.05},
                                r.length[r.thigh[i]],r.length[r.shin[i]]);
            const double pitch=.49+.23*kick;
            const auto foot=ankle+V3{0.,-std::sin(pitch),-std::cos(pitch)}*r.length[r.hock[i]];
            blend(leg.root,socket);
            blend(leg.bend,knee);
            blend(leg.hock,ankle);
            blend(leg.paw,foot);
            leg.toe.x += (23.+11.*kick-leg.toe.x)*w;
            p.ears[i].x -= w*17;
            p.ears[i].y += w*14*side;
        }
        p.jaw += w*(.12+.10*drive);
        plume(p,m,w,.4*sw+.55*bank,1.55,-.32,1.04);
    }

    void bellySlide(Pose &p, const SCModel &m, double w) const {
        const double sw=std::sin(tau*.79*time), beat=tau*(1.86*time+.11*std::sin(3*time));
        const double wiggle=.095*std::sin(beat*.61)-.17*bank;
        const double glance=.5-.5*std::cos(tau*.68*time);
        auto set=[&](V3 &value,V3 goal){value=value+(goal-value)*w;};
        p.shiftHip((V3{wiggle,.49,.42+.04*glance}-p.hip)*w);
        p.shiftChest((V3{-.3*wiggle,-.45,.443}-p.chest)*w);
        set(p.head,{-.56*wiggle,-.76,.68+.092*glance});
        set(p.face,{-14.-6.*glance,6.*sw,15.*sw-15.*bank});
        for(int i=0;i<2;++i) {
            const double side=i?-1.:1.;
            const double pedal=std::max(0.,side*std::sin(beat*.7));
            auto &fore=p.legs[i], &rear=p.legs[2+i];
            p.shiftPaw(i,(V3{side*.26,-1.302-.035*side,.157}-fore.paw)*w);
            fore.toe.x += (7.-fore.toe.x)*w;
            p.shiftPaw(2+i,(V3{side*(.49+.104*pedal)+wiggle,1.029-.14*pedal,.17+.217*pedal}-rear.paw)*w);
            rear.toe.x += (49.+18*pedal-rear.toe.x)*w;
            set(rear.hock,{side*.45+wiggle,.86,.24+.172*pedal});
            p.ears[i].x-=w*(28.+13.*drive);
        }
        plume(p,m,w,.22*sw+.16,1.78,.13,1.44);
    }

    // Rebuild the curve from the pet's own segment lengths.
    void plume(Pose &p, const SCModel &m, double w, double yaw, double curl, double tilt, double hook) const {
        if (m.tailLength<=1) return;
        V3 before{},tip{};
        for(int j=0;j<tailJoints;++j) {
            const auto prev=p.tail[j];
            const double u=std::min(1.,(j+.5)/m.tailLength);
            const double swing=yaw+curl*u+.105*std::sin(4.1*time-4.*u);
            const double lift=tilt+hook*u+.11*std::sin(5*time+u*4.);
            V3 v{std::sin(swing)*std::cos(lift),std::cos(swing)*std::cos(lift),std::sin(lift)};
            tip=tip+v*length(prev-before);
            p.tail[j]=prev+(tip-prev)*w;
            before=prev;
        }
    }

    void tug(Pose &p,const SCModel &m,double w) const {
        const double pull=w*(.55+.27*(.5-.5*std::cos(tau*travel))+.18*pace);
        const double counter=bank*w;
        p.shiftChest({.04*counter,.126*pull,-.198*pull});
        p.shiftHip({0.,.042*pull,.023*pull});
        p.head=p.head+V3{.05*counter,.146*pull,-.207*pull};
        p.face=p.face+V3{11*pull,6*counter,-7*counter};
        for(int i=0;i<2;++i) {
            const double side=i?-1.:1.;
            p.ears[i].x-=17*pull;
            p.ears[i].y+=side*9*pull;
            p.shiftPaw(i,V3{side*.108,0,-.075}*w);
            p.legs[i].bend.x+=side*.045*w;
        }
        if (m.tailLength<=1) return;
        V3 before{},tip{};
        for(int i=0;i<tailJoints;++i) {
            const double k=std::min(1.,double(i+1)/m.tailLength);
            const auto v=p.tail[i]-before;
            before=p.tail[i];
            const double wave=std::sin(tau*time*.94-2.75*k);
            const double yaw=k*(-.32*counter+wave*.14*w);
            const double pitch=k*.13*pull;
            const double x=v.x*std::cos(yaw)+v.z*std::sin(yaw);
            const double z=v.z*std::cos(yaw)-v.x*std::sin(yaw);
            tip=tip+V3{x,v.y*std::cos(pitch)-z*std::sin(pitch),v.y*std::sin(pitch)+z*std::cos(pitch)};
            p.tail[i]=tip;
        }
    }

    void apply(Pose &p,const SCModel &m,double grasp) const {
        if (low*grasp>1.e-5) tug(p,m,low*grasp);
        if (slide>0) bellySlide(p,m,ramp(0.,1.,slide));
        if (hang>0) hangOn(p,m,suspended());
        // Two paws is SCGrip unmodified.
    }
};
} // namespace shadow
