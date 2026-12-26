#pragma once
// Short, authored bridges between the longer performances. These are sampled
// before the planted feet and inertia pass, just like the longer tracks.
#include "Follow.hpp"
#include "Model.hpp"

namespace shadow {

/// The short step uses the same sequence of contacts as the walk. The two
/// intermediate gaits carry the shoulders and hips, but their interpolated
/// footfalls alone can leave every paw above the floor. Keep the support
/// pattern of the current walk or gallop all the way through the change.
struct Stride {
    double shortStep = 0, middle = 0;
    void move(bool running, double pace, double dt) {
        const double small = running ? 0. : 1 - ramp(27., 73., pace);
        shortStep += (small - shortStep) * closing(dt, .062);
        if (running)
            shortStep = 0;
        const double amount = running ? 1 - ramp(210., 356., pace) : ramp(97., 169., pace);
        middle += (amount - middle) * closing(dt, .08);
    }
    double lengthScale() const { return 1. - .51 * shortStep; }
    Pose sample(const SCModel &model, bool running, double foot) const {
        Pose p = model.at(running ? SCRun : SCWalk, foot);
        if (shortStep > .002) {
            const auto small = model.at(SCTiptoe, foot);
            for (int i = 0; i < Pose::channels; ++i)
                p.values()[i] = mix(p.values()[i], small.values()[i], shortStep);
        }
        if (middle > .002) {
            const auto between = model.at(running ? SCCanter : SCTrot, foot);
            p.shiftChest((between.chest - p.chest) * middle);
            p.shiftHip((between.hip - p.hip) * middle);
            // Body landmarks up through the tail, without the four legs.
            p.head = p.head + (between.head - p.head) * middle;
            p.face = p.face + (between.face - p.face) * middle;
            p.back = p.back + (between.back - p.back) * middle;
            p.gaze = p.gaze + (between.gaze - p.gaze) * middle;
            p.bodyTwist = mix(p.bodyTwist, between.bodyTwist, middle);
            p.haunchTwist = mix(p.haunchTwist, between.haunchTwist, middle);
            p.squeeze = mix(p.squeeze, between.squeeze, middle);
            p.jaw = mix(p.jaw, between.jaw, middle);
            for (int i = 0; i < 2; ++i) {
                p.ears[i] = p.ears[i] + (between.ears[i] - p.ears[i]) * middle;
                p.blink[i] = mix(p.blink[i], between.blink[i], middle);
            }
            p.tailRoot = p.tailRoot + (between.tailRoot - p.tailRoot) * middle;
            for (int i = 0; i < tailJoints; ++i)
                p.tail[i] = p.tail[i] + (between.tail[i] - p.tail[i]) * middle;
        }
        return p;
    }
};

/// The first idle is always the pet's full performance. Between repeats, let
/// him breathe and notice one thing, with the ear leading the eyes and neck.
/// All offsets close at both ends so a change of pace never snaps a joint.
struct Attention {
    int quiet = 0;
    double rate = 1, side = 1, notice = 0, hold = 0, blink = 0, height = 0;

    template <typename Pick> void next(Pick pick) {
        if (quiet >= 2 || (quiet && pick() < .58)) {
            quiet = 0;
            rate = .87 + .17 * pick();
            return;
        }
        ++quiet;
        rate = .74 + .26 * pick();
        side = pick() < .5 ? -1 : 1;
        notice = .10 + .27 * pick();
        hold = .20 + .23 * pick();
        height = 1.55 * pick() - .52;
        blink = notice + hold + .024;
    }

    Pose pose(const SCModel &model, int clip, double phase) const {
        const Pose full = model.at(clip, phase);
        if (!quiet)
            return full;
        const double t = phase - std::floor(phase);
        Pose p = model.at(clip, 0);
        const double a = t - notice, b = a - hold;
        const double eye = ramp(-.020, .022, a) * (1 - ramp(-.045, .025, b));
        const double head = ramp(.002, .127, a) * (1 - ramp(.002, .155, b));
        const double twitch = ramp(-.072, -.027, a) * (1 - ramp(-.027, .059, a));
        const double close = ramp(blink - .032, blink, t) * (1 - ramp(blink + .016, blink + .065, t));
        const double breath = std::sin(tau * 2 * t + .41 * std::sin(tau * t));
        const double lean = head * side;
        p.shiftChest({.022 * lean, 0, .018 * breath});
        p.shiftHip({0, 0, .006 * breath});
        p.head = p.head + V3{.057 * lean, -.023 * head, .022 * breath + .049 * height * head};
        p.face = p.face + V3{-7.5 * height * head - breath + 2.1 * close, -5.3 * lean, 13.6 * lean};
        p.gaze = p.gaze + V3{.79 * side, .77 * height, .25} * eye;
        p.squeeze -= .005 * breath;
        auto &ear = p.ears[side > 0 ? 0 : 1];
        ear = ear + V3{8, 14 * side, -10 * side} * twitch;
        for (double &lid : p.blink)
            lid = std::max(lid, close);
        // Let a plume, a wag or a bobtail settle in its own shape.
        for (int i = 0; i < tailJoints; ++i)
            p.tail[i] = p.tail[i] + (full.tail[i] - p.tail[i]) * (.34 + .25 * head);
        return p;
    }
};

/// The underlying state changes at once. Knees and shoulders get a little
/// longer to follow, even when the next step has already begun.
struct Posture {
    int clip = -1;
    double t = 0;
    bool active() const { return clip >= 0; }
    void begin(int id) {
        clip = id;
        t = 0;
    }
    void advance(double elapsed, double speed, bool moving) {
        if (!active())
            return;
        const double seconds = clip == SCLower ? sc_clip(SCLower).seconds : moving ? .21 : sc_clip(SCRise).seconds;
        t += elapsed * (moving ? std::max(1., speed) : speed) / seconds;
        if (t >= 1)
            clip = -1;
    }
    void apply(Pose &p, const SCModel &model, bool moving) const {
        if (!active())
            return;
        const Pose via = model.at(clip, t);
        const double into = clip == SCLower ? .72 : moving ? .20 : .64;
        const double amount = 1 - ramp(into, 1., t);
        for (int i = 0; i < Pose::channels; ++i)
            p.values()[i] = mix(p.values()[i], via.values()[i], amount);
    }
};

/// Roll in either direction. The compact loop meets Curl at 15% and Uncurl
/// at 90% (motions.py). In reverse the last bridge becomes the first one.
/// Keep one public, continuous wheel phase through all three parts.
struct Wheel {
    static constexpr double tucked = .15, open = .90;
    enum Part { Tuck, Turn, Land };
    Part part = Tuck;
    int way = 1;
    double pace = 0, travel = 0, time = 0;

    void begin(int direction) {
        *this = {};
        way = direction;
    }

    /// A fresh notch during landing should fold him back in from his current
    /// pose. Easing in Companion holds the previous position and velocity.
    bool resumed(bool scroll) {
        if (part != Land || !scroll)
            return false;
        part = Turn;
        travel = 0;
        return true;
    }

    bool advance(double &phase, double dt, double speed, double wanted) {
        const bool scrolling = wanted != 0;
        const double release = std::copysign(std::max(2.8, std::abs(pace)), pace == 0 ? double(way) : pace);
        pace += ((scrolling ? wanted : release) - pace) * closing(dt, .07);
        double elapsed = speed * dt;
        if (part == Tuck) {
            const double length = way > 0 ? sc_clip(SCCurl).seconds : .17;
            const double drawn = std::min(elapsed, length - time);
            time += drawn;
            elapsed -= drawn;
            const double u = time / length;
            phase = way > 0 ? tucked * std::pow(u, 1.35) : -(1 - open) * ramp(.48, 1., u);
            travel = std::abs(phase);
            if (time < length)
                return false;
            part = Turn;
        }
        if (part == Turn) {
            const double from = phase;
            phase += pace * elapsed;
            travel += std::abs(pace) * elapsed;
            if (scrolling || travel < .58)
                return false;
            way = pace > 0 ? 1 : -1;
            const double seam = way > 0 ? open : tucked;
            // Carry the fraction of a frame past the seam into the landing.
            const double boundary = seam + (way > 0 ? std::ceil(from - seam) : std::floor(from - seam));
            if ((phase - boundary) * way < 0 || std::abs(pace) < 1e-6)
                return false;
            elapsed = (phase - boundary) / pace;
            part = Land;
            time = 0;
        }
        time += elapsed;
        const double length = way > 0 ? sc_clip(SCUncurl).seconds : .20;
        const double u = std::min(time / length, 1.);
        phase = way > 0 ? open + (1 - open) * ramp(0., .52, u) : tucked * std::pow(1 - u, 1.35);
        return u >= 1;
    }

    Pose pose(const SCModel &model, double phase) const {
        if (part == Tuck)
            return way > 0 ? model.at(SCCurl, time / sc_clip(SCCurl).seconds) : model.at(SCUncurl, 1 - time / .17);
        if (part == Land)
            return way > 0 ? model.at(SCUncurl, time / sc_clip(SCUncurl).seconds) : model.at(SCCurl, 1 - time / .20);
        return model.at(SCRoll, phase);
    }
};
} // namespace shadow
