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
    static constexpr double burst = .47, back = .76, duration = 1.43;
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
    // A happy little pause. The eyes catch on before the cheeks start to swell.
    double smile() const { return ramp(0, .074, time) * (1 - ramp(.168, .217, time)) * strength(); }
    double shock() const { return ramp(.167, .221, time) * (1 - ramp(burst, burst+.03, time)) * strength(); }
    double pressure() const {
        const double puff = .28 * ramp(.211, .329, time) + .72 * ramp(.302, .438, time);
        return puff * (1 - ramp(burst, burst+.024, time)) * strength();
    }
    double rebound() const { return beat(back, .91, 1.055); }
    double scale() const {
        // Keep the skin invertible even for the instant it is hidden.
        return 1 - .99999 * ramp(burst, burst+.012, time) * (1 - ramp(back, .892, time)) * strength();
    }

    void pose(Pose &p, const Pose &standing, bool longBrush = false, bool wolf = false, bool collie = false) const {
        // Gather the stride into a little crouch. The real feet keep their
        // place in the solver, ready for a soft handoff after the landing.
        const double gather = ramp(.08, .293, time) * (1 - ramp(.913, 1.222, time)) * strength();
        for (int i = 0; i < Pose::channels; ++i)
            p.values()[i] = mix(p.values()[i], standing.values()[i], gather);

        const double content = smile(), caught = shock(), full = pressure();
        const double spring = rebound(), jump = beat(.785, .936, 1.073);
        const double land = beat(.974, 1.063, 1.159), settle = beat(1.074, 1.162, 1.322);
        const double jolt = beat(.167, .247, .331);
        const double quiver = std::sin(62 * (time - .305)) * beat(.291, .425, burst+.009);
        p.shiftHip({0, .051 * full, -.046 * content - .134 * full - .149 * land + .05 * settle});
        p.shiftChest({.013 * quiver, .095 * full, -.086 * content - .153 * full - .232 * land + .1 * settle});
        p.head = p.head + V3{.026 * quiver, .175 * full, -.084 * content + .114 * jolt
                              - .075 * full - .234 * land + .091 * settle};
        p.face = p.face + V3{5 * content - 13 * caught - 7 * spring + 9 * land,
                              6 * content + 2.9 * quiver - 9 * settle, 4 * content - 3 * jolt};
        p.squeeze += .06 * content - .07 * jolt + .028 * full + .154 * land - .077 * spring;
        p.gaze.z += 1.3 * caught + .77 * spring;
        p.jaw = mix(p.jaw, .38, caught);
        p.jaw = std::max(p.jaw, .59 * spring);
        p.offset.z += .295 * jump;

        for (int i = 0; i < 2; ++i) {
            const double side = i ? -1 : 1;
            const double flick = beat(1.12+.073*i, 1.184+.078*i, duration-.025);
            const double lag = beat(.842+.018*i, .996+.017*i, 1.129);
            p.ears[i] = p.ears[i] + V3{12 * jolt - 26 * full - 16 * land + 9 * lag,
                                       side * (8 * content + 33 * full + 15 * land - 10 * lag + 16 * flick),
                                       side * (11 * flick - 7 * jolt)};
            const double blink = content + beat(1.001, 1.064, 1.138);
            p.blink[i] = std::max(blink, p.blink[i] * (1 - std::max(caught, spring)));
            p.shiftPaw(i, {side * (.096 * full + .45 * spring), -.153 * jump, .539 * spring});
            p.shiftPaw(i + 2, {side * .205 * jump, .03 * jump, .177 * jump});
            p.legs[i].bend.x += side * (.089 * full + .107 * spring);
            p.legs[i].bend.z -= .083 * spring;
            p.legs[i].toe = p.legs[i].toe + V3{-75 * spring, -7 * side * jump, 13 * side * jump};
            p.legs[i + 2].toe.x += 29 * jump;
        }
        // The tail stays behind as the pet springs up, then catches up tip last.
        for (int i = 0; i < tailJoints; ++i) {
            const double u = (i + 1.) / tailJoints;
            const double lag = beat(.903 + .147*u, 1.037 + .147*u, 1.254 + .147*u);
            p.tail[i] = p.tail[i] + V3{u*u*(.49*full - .65*jump + .47*lag),
                                        u*(.13*land - .22*full) + .12*jump*u*u,
                                        -u*u*(.901*full + .61*jump + .46*lag)};
            if (longBrush) p.tail[i].y -= .088 * u*u * beat(1.037, 1.212, 1.349);
            // Their full tails are already swept sideways. Fold the end
            // in toward the hip as the cheeks inflate. The wolf carries
            // its tip low, so let it float above the floor on landing.
            if (wolf || collie) p.tail[i].x -= .165*u*u*full;
            if (wolf) {
                const double tuck = beat(1.002, 1.175, 1.381);
                p.tail[i].x -= u*u*(.249*tuck+.098*lag);
                p.tail[i].z += u*u*(.746*full+.54*lag+.13*jump);
            }
        }
    }

    void shape(const Skeleton &rig, Bones &bones, double earCrown = 0) const {
        // Transform the entire face in one space after solving the skeleton.
        // The ears, gaze, lids, canine jaw and fitted accessories stay attached.
        const double full = pressure(), caught = shock();
        const auto transform = [](Placement &bone, V3 pivot, V3 factors) {
            const auto stretch = [=](V3 v) { return V3{v.x*factors.x, v.y*factors.y, v.z*factors.z}; };
            bone.at = pivot + stretch(bone.at - pivot);
            for (auto *axis : {&bone.axes.x, &bone.axes.y, &bone.axes.z})
                *axis = stretch(*axis);
        };
        const double tall = ramp(2.53, 2.711, earCrown);
        if (caught > 0 || full > 0) {
            const V3 center = bones[rig.head].at;
            // Keep the full ear tip inside the tile as the cheeks expand.
            // The original cat and dog proportions remain unchanged.
            const V3 size{1 + (.953-.233*tall)*full, 1 + (.398-.131*tall)*full, 1 + (.635-.189*tall)*full};
            const auto inflate = [&](int i) {
                if (i >= 0) transform(bones[i], center, size);
            };
            inflate(rig.head);
            inflate(rig.jaw);
            for (int i = 0; i < 2; ++i) {
                for (int bone : {rig.eye[i], rig.lid[i], rig.gaze[i], rig.swirl[i], rig.ear[i]})
                    inflate(bone);
                for (int bone : {rig.eye[i], rig.gaze[i]})
                    if (bone >= 0) {
                        bones[bone].stretch.x *= 1 + .093*caught;
                        bones[bone].stretch.y *= 1 + .112*caught;
                    }
            }
        }
        // A single sharp downstroke to the floor, then a tall elastic return.
        const double squash = beat(burst-.018, burst+.016, burst+.038);
        const double launch = beat(back+.045, back+.124, .967);
        const double k = scale();
        if (k != 1 || squash > 0 || launch > 0) {
            const double wide = std::max(k, ramp(back, back+.05, time));
            const double away = std::max(k, ramp(back, back+.112, time));
            const V3 stretch{wide*(1-.137*launch), away*(1-.08*launch),
                             k*(1-.86*squash+(.102-.065*tall)*launch)};
            for (int i = 0; i < rig.count; ++i)
                transform(bones[i], {}, stretch);
        }
    }
};
} // namespace shadow
