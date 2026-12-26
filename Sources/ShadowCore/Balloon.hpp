#pragma once
#include "Follow.hpp"
#include "Pose.hpp"

namespace shadow {
// A separate die, so a window closing never changes his choice of walk, trick or fall.
// Quitting an app can destroy several windows and deliver a quit a beat later.
struct CloseChance {
    static constexpr int odds = 36;
    uint64_t die;
    double last = -10, next = -1;

    bool offer(double now) {
        const bool fresh = now - last > 1.25;
        last = now;
        if (!fresh || now < next)
            return false;
        die = die * 6364136223846793005ULL + 1442695040888963407ULL;
        if (die > UINT64_MAX / odds)
            return false;
        next = now + 60;
        return true;
    }
};

// A live performance on top of the current stride. Nothing is fed back into the
// foot solver. Even when he is a puff of air the cat keeps following the pointer.
struct Balloon {
    static constexpr double burst = .38, back = .55, duration = 1.18;
    double time = -1, waitUntil = -1, release = 0;

    bool playing() const { return time >= 0; }
    bool busy() const { return playing() || waitUntil >= 0; }
    void ask(double now) {
        if (!busy())
            waitUntil = now + 1.15;
    }
    void start() {
        waitUntil = -1;
        time = 0;
    }
    // Input always wins. Ease the trick out, including its scale and the little
    // signs, while the new action gets going straight away underneath.
    void advance(double dt, double speed, bool interrupted) {
        if (!playing())
            return;
        if (interrupted || release > 0)
            release += dt / .085;
        else
            time += dt * speed;
        if (time >= duration || release >= 1)
            *this = {};
    }
    double strength() const { return 1 - ramp(0, 1, release); }
    double beat(double from, double top, double to) const {
        return ramp(from, top, time) * (1 - ramp(top, to, time)) * strength();
    }
    double pressure() const {
        return ramp(.092, .343, time) * (1 - ramp(burst, burst + .042, time)) * strength();
    }
    double scale() const {
        // Two frames to pop. Keep the transforms invertible even at the vanishing point.
        const double snap = ramp(burst, burst + .028, time);
        const double air = snap * (1 - ramp(back, .73, time));
        const double bloom = ramp(.213, .35, time) * (1 - snap);
        return 1 + (.105 * bloom - .99999 * air) * strength() + .045 * beat(.65, .725, .822);
    }

    void pose(Pose &p, const Pose &standing) const {
        // Gather a long running stride into the jump. The underlying gait clock
        // keeps going, ready for a soft handoff as soon as he comes down.
        const double gather = ramp(.185, .326, time) * (1 - ramp(.727, .994, time)) * strength();
        for (int i = 0; i < Pose::channels; ++i)
            p.values()[i] = mix(p.values()[i], standing.values()[i], gather);

        const double brace = beat(0, .092, .19);
        const double full = pressure(), lift = beat(.212, .37, .45);
        const double spring = beat(.535, .705, .842);
        const double land = beat(.749, .847, .948), bounce = beat(.862, .943, 1.055);
        const double press = brace + land, air = lift + spring;
        const double wobble = std::sin(2 * tau * (time - .296) / .155) * beat(.235, .346, .416);

        p.shiftHip({.018 * wobble, -.093 * full, .19 * full - .16 * press + .065 * bounce});
        p.shiftChest({.018 * wobble, .10 * full, .225 * full - .24 * press + .09 * bounce});
        p.back.z += .048 * full;
        p.head = p.head + V3{.046 * wobble, .17 * full, .19 * full - .258 * press + .13 * bounce};
        p.face = p.face + V3{10 * press - 14 * full - 9 * spring, 4 * wobble - 9 * bounce, 6 * full};
        p.squeeze += .14 * press + .064 * full - .082 * spring;
        p.gaze.z += 1.35 * full + .94 * spring;
        p.jaw = std::max(p.jaw, .69 * full + .67 * spring);
        p.offset.z += .25 * lift + .345 * spring;

        for (int i = 0; i < 2; ++i) {
            const double side = i ? -1 : 1;
            const double flick = beat(.92 + .07 * i, 1.007 + .064 * i, duration);
            p.ears[i] = p.ears[i] + V3{-27 * full - 18 * press + 11 * spring,
                                       side * (34 * full + 20 * press - 8 * spring + 17 * flick),
                                       side * 9 * flick};
            const double blink = beat(.02, .094, .167) + beat(.781, .846, .934);
            p.blink[i] = std::max(blink, p.blink[i] * (1 - std::max(full, spring)));
            p.shiftPaw(i,
                       {side * (.363 * lift + .528 * spring), -.205 * air, .45 * lift + .626 * spring});
            p.shiftPaw(i + 2, {side * (.229 * lift + .214 * spring), .035 * air, .25 * air});
            p.legs[i].root.x += side * (.125 * full + .088 * spring);
            p.legs[i].bend.x += side * (.111 * full + .116 * spring);
            p.legs[i].bend.z -= .105 * spring;
            p.legs[i + 2].root.x += side * .16 * full;
            p.legs[i + 2].bend.x += side * .147 * full;
            p.legs[i].toe = p.legs[i].toe + V3{-84 * air, -6 * side * air, 10 * side * air};
            p.legs[i + 2].toe.x += 32 * air;
        }
        // Drag at the root, then a wave that catches up at the tip after landing.
        const double curl = beat(.533, .711, .94);
        const double tuck = ramp(.025, .224, time) * (1 - ramp(.882, 1.154, time)) * strength();
        for (int i = 0; i < tailJoints; ++i) {
            const double u = (i + 1.) / tailJoints;
            const double lag = beat(.66 + .14 * u, .796 + .14 * u, 1.036 + .14 * u);
            // Curl over at the top of the hop, then unfurl after the paws have landed.
            p.tail[i] = p.tail[i] + (standing.tail[i] - p.tail[i]) * tuck;
            p.tail[i] = p.tail[i] + V3{u * u * (.39 * full - .67 * curl + .47 * lag),
                                       u * (.11 * press - .23 * full) + .113 * curl * u * u,
                                       -u * u * (.57 * full + .61 * curl + .49 * lag)};
        }
    }

    void shape(const Skeleton &rig, Bones &bones) const {
        // Expand around the ribs and around the face separately. Eyes, lids and
        // jaw must travel with the skull throughout the stretch.
        const double full = pressure();
        if (full > 0 && rig.pelvis >= 0) {
            const V3 body = (bones[rig.pelvis].at + bones[rig.chest].at) * .5;
            const auto face = bones[rig.head].at;
            const auto round = [full](V3 v) {
                return V3{v.x * (1 + .768 * full), v.y * (1 + .065 * full), v.z * (1 + .54 * full)};
            };
            for (int i : {rig.pelvis, rig.spine, rig.chest, rig.neck}) {
                if (i < 0)
                    continue;
                auto &b = bones[i];
                // Scale in common rib space. Aim down each bone afterwards so
                // the neck still reaches the skull and no key needs a shear.
                b.at = body + round(b.at - body);
                const V3 x = round(b.axes.x), z = round(b.axes.z);
                const V3 y =
                    i == rig.neck ? (face - b.at) * (1 / rig.length[i]) : round(b.axes.y) * b.stretch.y;
                const V3 up = cross(x, y);
                if (length(up) < 1e-7)
                    continue;
                b.axes.y = y * (1 / length(y));
                b.axes.z = up * (1 / length(up));
                b.axes.x = cross(b.axes.y, b.axes.z);
                b.stretch = {length(x) * b.stretch.x, length(y), length(z) * b.stretch.z};
            }
            const auto swell = [&](int i) {
                if (i < 0)
                    return;
                auto &b = bones[i];
                b.at = b.at + (b.at - face) * (.34 * full);
                b.stretch = b.stretch * (1 + .34 * full);
            };
            swell(rig.head);
            swell(rig.jaw);
            for (int i = 0; i < 2; ++i)
                for (int bone : {rig.eye[i], rig.lid[i], rig.gaze[i], rig.swirl[i], rig.ear[i]})
                    swell(bone);
        }
        const double k = scale();
        if (k != 1) {
            const V3 middle{0, 0, 1.28 - 1.05 * ramp(.425, back, time)};
            for (int i = 0; i < rig.count; ++i) {
                bones[i].at = middle + (bones[i].at - middle) * k;
                bones[i].stretch = bones[i].stretch * k;
            }
        }
    }
};
} // namespace shadow
