#pragma once
// A single long-backed runner. The cursor and the ordinary locomotion
// solver keep their own ground position throughout a turn.
#include "Acting.hpp"
#include "Model.hpp"

namespace shadow {
struct LongDogSpin {
    // Keep a continuous angle while winding up, then coast into the nearest
    // comfortable landing. Reopening a wait partway through keeps the phase.
    double rise = 0, angle = 0, stride = 0, turnRate = 0;
    double coast = 0, duration = 0, entry = 0, startRate = 0, departure = 0;
    bool inputReturn = false;

    bool active() const { return rise > 0; }
    static double ease(double a, double b, double t) {
        const double f = std::clamp((t-a)/(b-a),0.,1.);
        return f*f*(3-2*f);
    }
    void step(double delta, double speed, bool on, bool interrupted, double contact = -1., double windup = 0.) {
        if (!on && !active()) return;
        const double rate = std::clamp(speed, .72, 1.38);
        const double dt = std::min(.055,delta) * rate;
        if (on) {
            coast = duration = 0;
            inputReturn = false;
            rise = std::min(1., rise + dt/.46);
            const double push = ease(.13,.92,rise);
            const double next = 2*pi*(.92 + .044*std::sin(2*pi*stride))*push;
            angle = std::remainder(angle + dt*(turnRate+next)*.5,2*pi);
            turnRate = next;
        } else {
            // A quick press or wheel pulse can end before the spin does.
            // Finish the return by the landing, even after the button goes up.
            const double deadline = (contact >= 0 ? windup : .15) * rate / std::max(.5,speed);
            if ((interrupted || contact >= 0) && !inputReturn) {
                inputReturn = true;
                if (duration - coast > deadline) duration = coast = 0;
            }
            if (!duration) {
                entry = rise;
                startRate = turnRate;
                departure = std::remainder(angle, 2*pi);
                // Preserve forward momentum through a half-turn. A very
                // short wait can just bounce back from its wind-up.
                if (departure > (inputReturn ? pi - .12 : 1.86)) departure -= 2*pi;
                duration = .17*entry + .082*std::abs(departure) + .049;
                if (inputReturn) duration = std::min(duration, deadline);
            }
            coast += dt;
            // A queued second tap or a delayed display frame can advance the
            // strike faster than real time. Never cover a solved contact.
            if (contact >= 0) coast = std::max(coast, duration*contact);
            if (coast >= duration) { *this = {}; return; }
            const double u = coast/duration, v = 1-u;
            angle = departure*v*v*(1+2*u) + startRate*duration*u*v*v;
            turnRate = -6*departure*u*v/duration + startRate*v*(1-3*u);
            rise = entry*(1-ease(.06,1.,u));
        }
        stride = std::fmod(stride + dt*(1.8+1.25*rise),1.);
    }
    double strength() const { return ease(0.,.81,rise); }
    double view(double yaw) const {
        return yaw + angle - .18*std::sin(pi*rise)*strength();
    }
    double pitch() const { return .53*ease(.12,1.,rise); }
    double scale() const { return 1.-.137*ease(.03,.85,rise); }

    // Elongate the two flexible sections of the spine. Each shoulder,
    // thigh and paw follows its own end as a rigid group. The nose and
    // pads keep their shape, even with a costume on the same skeleton.
    void pose(Pose &p, const SCModel &m) const {
        const double w = strength();
        Pose q = m.at(SCTrot,stride);
        const double beat = std::sin(2*pi*stride), bounce = .5-.5*std::cos(4*pi*stride);
        const double extend = ease(.10,.84,rise);
        const double bend = (.23 + .026*beat)*extend;
        const double reach = (.56 + .036*beat)*extend + .074*std::sin(pi*rise);
        const auto hip = q.hip, chest = q.chest;
        const V3 front{-.026, -.395-reach, .942+.022*beat};
        const V3 back{-.026, .474+reach, .886-.026*beat};
        q.hip = back;
        q.chest = front;
        q.back = {-bend,.01,.032-.027*bounce};
        // Run paws trail the bend by a fraction of the stride.
        for (int j = 0; j < 4; ++j) {
            auto &leg = q.legs[j];
            const bool fore = j < 2;
            const auto from = fore ? chest : hip, to = fore ? front : back;
            const M3 r = matrix(turnBy(0,0,(fore ? 22. : -22.)*extend));
            for (auto *v : {&leg.root,&leg.bend,&leg.paw,&leg.hock}) *v = to + r*(*v-from);
            leg.toe.z += (fore ? 22. : -22.)*extend;
        }
        const auto lead = matrix(turnBy(0,0,39.*extend));
        q.head = front + lead*(q.head-chest) + V3{.07*extend,0,.069+.021*beat};
        q.face = {-21.-5.*extend+3.*beat, -9.*extend, 44.*extend+4.*beat};
        q.gaze = {.24,-.18,.7};
        q.jaw = .29+.085*bounce;
        q.squeeze = .028*beat;
        q.ears[0].x += 21.*extend+4.*beat;
        q.ears[1].x += 27.*extend-5.*beat;
        q.tailRoot = matrix(turnBy(0,0,-26.*extend))*q.tailRoot;
        V3 last{},tip{};
        for (int j=0; j<tailJoints; ++j) {
            const auto link = q.tail[j]-last;
            last = q.tail[j];
            const double t = (j+.5)/std::max(1,m.tailLength);
            const double a = .69 + 1.94*t + .151*std::sin(2*pi*(stride-.46*t)) + .089*beat;
            const double lift = .44*std::cos(3.1*t-.41*beat);
            const V3 direction{std::sin(a)*std::cos(lift),std::cos(a)*std::cos(lift),std::sin(lift)};
            tip = tip + direction*length(link);
            q.tail[j] = tip;
        }
        q.offset = {-.027,0,.154+.19*extend+.05*bounce};
        q.turn = {};
        for (int k=0;k<Pose::channels;++k) p.values()[k]+=w*(q.values()[k]-p.values()[k]);
    }
    void fitBack(const Skeleton &rig, Bones &bones) const {
        // The rear half of the coat is attached to Pelvis, including
        // vertices behind the tail joint. Stretching that whole bone
        // would leave a point poking out past the tail.
        const double w = strength()*ease(.10,.84,rise);
        if (w == 0) return;
        for (int j : {rig.pelvis,rig.spine}) {
            if (j < 0) continue;
            auto &b = bones[j];
            const bool back = j == rig.pelvis;
            const auto desired = matrix(turnBy(0,0,back ? -26. : 4.))*rig.rest[j].axes;
            b.axes.x = b.axes.x + (desired.x-b.axes.x)*w;
            b.axes.y = b.axes.y + (desired.y-b.axes.y)*w;
            // Keep an orthonormal frame through the blend. Its lengths
            // go in stretch, so the track is also editable in Blender.
            const auto unit=[](V3 v){return v*(1./std::max(.0001,length(v)));};
            b.axes.y = unit(b.axes.y);
            b.axes.z = unit(cross(b.axes.x,b.axes.y));
            b.axes.x = cross(b.axes.y,b.axes.z);
            const V3 volume = back ? V3{1.,1.,1.} : V3{.951,1.29,.953};
            b.stretch = b.stretch + (volume-b.stretch)*w;
        }
    }
};
} // namespace shadow
