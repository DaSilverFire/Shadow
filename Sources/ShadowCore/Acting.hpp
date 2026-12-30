#pragma once
// What turns a performance into a cat that is somewhere and weighs something. Each of
// these takes the pose that is due and adjusts it: Easing hands one performance over
// to the next, Weight lets the body trail the feet and the eyes lead them, and Feet
// keeps every paw where it was put down until he has a reason to lift it.
#include "Follow.hpp"
#include "Pose.hpp"

namespace shadow {
constexpr double degrees = 180 / pi;
/// Desktop units for one unit of the model, for a cat of this size.
inline double spanFor(double size) {
    return size * (1.54 / 4.76);
}
/// From rig space to the floor he stands on, relative to his root, and back.
struct Facing {
    double c = 1, s = 0, span = 1;
    Facing(double yaw, double span) : c(std::cos(yaw)), s(std::sin(yaw)), span(span) {}
    Vec floor(V3 v) const { return {(v.x * c - v.y * s) * span, -(v.x * s + v.y * c) * span}; }
    V3 rig(Vec v) const { return {(v.x * c - v.z * s) / span, (-v.x * s - v.z * c) / span, 0}; }
};

/// Hands one performance over to the next. Whatever still separates what he was
/// showing from what is now due is kept, together with its speed, and allowed to run
/// out smoothly. Nothing is ever shown twice, dropped, or stopped dead.
class Easing {
    static constexpr int n = Pose::channels;
    Pose shown{}, before{};
    std::array<double, n> gap{}, pace{};
    double seconds = 0, at = 0, step = 1. / 60;
    V3 middle; // what he turns about for as long as this lasts
    bool known = false, fresh = false, running = false;

    static constexpr int turnFrom = n - 3, tailFrom = 31, tailTo = 34 + 3 * tailJoints;
    /// What is left of a gap, and of its speed, once a share s of the time has gone.
    static std::array<double, 2> left(double s, double seconds) {
        s = std::min(1., s);
        const double s3 = s * s * s, s4 = s3 * s, s5 = s4 * s;
        return {1 - 10 * s3 + 15 * s4 - 6 * s5, (s - 6 * s3 + 8 * s4 - 3 * s5) * seconds};
    }
    /// The same pose, told as a turn about some other point. Without this, he would
    /// drop through the floor whenever something interrupts him upside down.
    static void turnAbout(Pose &p, V3 point) {
        const V3 by = p.pivot - point;
        p.offset = p.offset + by - matrix(turnBy(p.turn.x, p.turn.y, p.turn.z)) * by;
        p.pivot = point;
    }

  public:
    void reset() { *this = {}; }
    void begin(double over) {
        if (!known)
            return;
        seconds = std::max(.01, over);
        at = 0;
        fresh = running = true;
    }
    /// The turn drawn into a performance becomes the way he faces from here on.
    double takeTurn() {
        const double degreesLeft = shown.turn.z;
        before.turn.z -= degreesLeft;
        shown.turn.z = 0;
        return degreesLeft / degrees;
    }
    const Pose &showing() const { return shown; }
    bool busy() const { return running; }
    void apply(Pose &p, double dt) {
        double *v = p.values();
        if (running) {
            if (fresh) {
                fresh = false;
                middle = length(shown.turn) > 1. ? shown.pivot : p.pivot;
                turnAbout(shown, middle);
                turnAbout(before, middle);
                turnAbout(p, middle);
                const double *was = shown.values(), *old = before.values();
                for (int i = 0; i < n; i++) {
                    double g = was[i] - v[i], r = was[i] - old[i];
                    if (i >= turnFrom) {
                        g = std::remainder(g, 360.);
                        r = std::remainder(r, 360.);
                    }
                    r /= step;
                    // Never fast enough to overshoot the pose he is heading for.
                    const double most = 3 * std::abs(g) / seconds * (r * g > 0 ? .5 : 1.);
                    gap[i] = g;
                    pace[i] = std::clamp(r, -most, most);
                }
            }
            turnAbout(p, middle);
            at += dt;
            const auto body = left(at / seconds, seconds), tail = left(at / (seconds * 1.6), seconds * 1.6);
            for (int i = 0; i < n; i++) {
                const auto &w = i >= tailFrom && i < tailTo ? tail : body;
                v[i] += gap[i] * w[0] + pace[i] * w[1];
            }
            for (double &b : p.blink)
                b = std::clamp(b, 0., 1.);
            p.jaw = std::clamp(p.jaw, 0., 1.);
            p.spiral = std::clamp(p.spiral, 0., 1.);
            running = at < seconds * 1.6;
        }
        if (dt > 0) {
            before = known ? shown : p;
            step = std::max(dt, 1e-3);
        }
        shown = p;
        known = true;
    }
};

/// The body trails its feet and tips over a stop. The tail trails the body. The head
/// and eyes are the only things that are ever early.
class Weight {
    Vec carried{}, swaying{}, rate{};
    double tail = 0, tailRate = 0, tailMiddle = 0, tailEnd = 0;
    double lively = 1, headYaw = 0, eyeX = 0, eyeY = 0, turning = 0;
    static constexpr double toMiddle = .033, toEnd = .043;

  public:
    void reset() { *this = {}; }
    /// How fast any of this is still changing, in points a second or thereabouts.
    double restlessness() const {
        return std::max({length(rate) * .02, 30 * std::abs(tailRate), 20 * std::abs(turning),
                         30 * std::abs(tail - tailMiddle) / toMiddle,
                         30 * std::abs(tailMiddle - tailEnd) / toEnd});
    }
    /// Velocity in points for a cat of the standard size.
    void move(double dt, Vec v, double turning, double wanted) {
        lively += (wanted - lively) * closing(dt, .09);
        const double budget = std::min(dt, .05);
        const int steps = std::max(1, int(std::ceil(budget / .0042)));
        const double h = budget / steps;
        const double mid = closing(h, toMiddle), tip = closing(h, toEnd);
        for (int i = 0; i < steps && h > 0; i++) {
            carried = carried + (v - carried) * closing(h, .03);
            rate = rate + ((carried - swaying) * 300. - rate * 17.) * h;
            swaying = swaying + rate * h;
            tailRate += ((std::clamp(turning, -9., 9.) * .075 - tail) * 210. - tailRate * 13.) * h;
            tail += tailRate * h;
            // The base follows a turn first, then the centre and finally
            // the tip. Even a sudden reversal travels along the tail.
            tailMiddle += (tail - tailMiddle) * mid;
            tailEnd += (tailMiddle - tailEnd) * tip;
        }
    }
    /// `gaze` is where the thing he is watching lies from his root, in reaches.
    void watch(double dt, Vec gaze, double yaw, bool attentive, bool striking) {
        double turn = 0, x = 0, y = 0;
        const double away = length(gaze);
        if (attentive && away > .35) {
            // A hand passing behind the pet crosses the angle seam. Relax
            // the neck first, then the eyes, before picking it up again.
            const double off = wrap(bearing(gaze) - yaw);
            const double attention = ramp(.35, .65, away);
            turn = std::clamp(off, -.85, .85) * attention * (1 - ramp(2.13, pi, std::abs(off)));
            x = std::clamp(off * 1.4, -1., 1.) * attention * (1 - ramp(2.52, pi, std::abs(off)));
            y = -(std::clamp(1 - away, 0., .6) + (striking ? .35 : 0.)) * attention;
        }
        const double neck = closing(dt,.072), eyes = closing(dt,.032);
        turning = (std::abs(turn * .8 - headYaw) + .3 * std::abs(x - eyeX) + .3 * std::abs(y - eyeY)) / .055;
        headYaw += (turn * .8 - headYaw) * neck;
        eyeX += (x - eyeX) * eyes;
        eyeY += (y - eyeY) * eyes;
    }
    void apply(Pose &p, double yaw) const {
        const auto ahead = facing(yaw);
        const auto lag = swaying - carried;
        const double fore = soften(dot(lag, ahead) * .0172, 7.) * lively;
        const double side = soften((lag.x * ahead.z - lag.z * ahead.x) * .0138, 4.6) * lively;
        constexpr double unit = 1 / 34.94; // points to model units, at the standard size
        p.shiftHip(V3{side * .3, -fore * .4, 0} * unit);
        p.shiftChest(V3{side * .6, -fore * .8, -std::abs(fore) * .15} * unit);
        p.head = p.head + V3{side * 1.1, -fore * 1.35, -std::abs(fore) * .3} * unit;
        p.face.x += fore * 1.087;
        p.face.y += side * .988 + headYaw * .12 * lively * degrees;
        p.face.z += headYaw * lively * degrees;
        for (auto &ear : p.ears)
            ear.x -= std::max(0., -fore) * .988;
        p.gaze.x = std::clamp(p.gaze.x + eyeX * lively, -1., 1.);
        p.gaze.y = std::clamp(p.gaze.y + eyeY * lively, -1., 1.);
        const double base = soften(tail, .75) * lively, mid = soften(tailMiddle, .75) * lively;
        const double tip = soften(tailEnd, .75) * lively, curl = soften(fore * .043, .3);
        // Bend the links, not their absolute endpoints. This preserves
        // their horizontal lengths, even when a ringed tail doubles back.
        V3 source{}, posed{};
        for (int i = 0; i < tailJoints; i++) {
            const double k = (i + 1.) / tailJoints;
            const double lag = mix(mix(base, mid, k), mix(mid, tip, k), k);
            const double a = lag * (.60 + 1.22 * k);
            const double c = std::cos(a), s = std::sin(a);
            const V3 link = p.tail[i] - source;
            source = p.tail[i];
            posed.x += link.x * c + link.y * s;
            posed.y += link.y * c - link.x * s;
            posed.z = source.z + .5 * curl * k * k;
            p.tail[i] = posed;
        }
    }
};

/// Four paws on the floor. One that is down stays exactly where it is while he leans,
/// turns or creeps over it. Once it is too far out of place he picks it up and puts it
/// where it will be wanted, one or two at a time and never both of a pair.
class Feet {
  public:
    struct Stance {
        Vec root;             // desktop units
        double yaw = 0;       // of what is drawn
        double size = 108;    //
        Vec velocity;         // desktop units a second
        double turning = 0;   // radians a second
        bool grounded = true; // standing, walking or sitting, and not in mid-air
        bool still = true;    // no gait is running
        bool running = false;
        double effort = 0;   // how fast he is going, points a second at the standard size
        double hurry = 0;    // 0 to 1 as his legs run out of speed
        unsigned lifted = 0; // paws that have something else to do
    };

  private:
    struct Paw {
        Vec at, off, from, to; // on the floor, and how far that is from where the pose has it
        Vec reach;             // and how much of that is him reaching for something
        double rise = 0, high = 0, u = 0, seconds = 0, lift = 0, yaw = 0, twist = 0, liftedTwist = 0;
        bool known = false, down = false, stepping = false, aimed = false;
    };
    std::array<Paw, 4> paws{};
    static constexpr double sole[4] = {.169, .169, .164, .164};

  public:
    void reset() { paws = {}; }
    void carry(Vec by) { // he was picked up and put down somewhere else
        for (auto &p : paws) {
            p.at = p.at + by;
            p.from = p.from + by;
            p.to = p.to + by;
        }
    }
    void scale(Vec was, Vec root, double by) { // he has grown or shrunk about his forepaws
        for (auto &p : paws)
            for (Vec *v : {&p.at, &p.from, &p.to})
                *v = root + (*v - was) * by;
    }
    bool stepping() const {
        return std::any_of(paws.begin(), paws.end(), [](const Paw &p) { return p.stepping; });
    }
    /// How well a pose fits the paws as they are. Lower is better.
    double fit(const Pose &p, const Stance &s) const {
        const Facing f(s.yaw, spanFor(s.size));
        double sum = 0;
        for (int i = 0; i < 4; i++) {
            if (!paws[i].known)
                return 0;
            const V3 here = f.rig(paws[i].at - s.root);
            const double along = here.y - p.legs[i].paw.y;
            const double high = paws[i].high - (p.legs[i].paw.z - sole[i]);
            sum += along * along + 2 * high * high;
        }
        return sum;
    }
    void place(Pose &p, double dt, const Stance &s) {
        const double span = spanFor(s.size), unit = s.size / standardSize;
        const double yaw = s.yaw + p.turn.z / degrees;
        const Facing f(yaw, span);
        const double speed = std::hypot(s.velocity.x, s.velocity.z * .5441) / unit + std::abs(s.turning) * 23.2;
        const double quick = std::clamp(.17 - speed * 1.724e-4, .09, .17);
        int busy = 0;
        std::array<int, 4> order{};
        int waiting = 0;
        std::array<Vec, 4> home{};
        std::array<double, 4> far{};
        const auto across = [&](Vec v) { return std::hypot(v.x, v.z * .5441) / unit; };
        // The outside foot of a fast turn travels much further than the
        // inside foot. Limit it on the actual floor, before foreshortening.
        const double turn = ramp(.64, 5.4, std::abs(s.turning));
        const auto within = [&](Vec v) {
            const double easy = mix(20.6, s.still?9.6:13.8, turn), give = mix(7.5, s.still?5.2:7.2, turn);
            const double d = length(v) / unit;
            return d > easy ? v * ((easy + give * (1 - std::exp((easy - d) / give))) / d) : v;
        };
        // Nobody stands on his feet while he is still coming round from a roll.
        const bool upsideDown = std::hypot(std::remainder(p.turn.x, 360.), std::remainder(p.turn.y, 360.)) > 8;
        for (int i = 0; i < 4; i++)
            busy += paws[i].stepping;
        for (int i = 0; i < 4; i++) {
            auto &w = paws[i];
            home[i] = s.root + f.floor(p.legs[i].paw);
            const double raised = p.legs[i].paw.z - sole[i];
            if (!w.known) {
                w = {};
                w.at = home[i];
                w.yaw = yaw;
                w.known = true;
            }
            const bool elsewhere = s.lifted >> i & 1;
            if (!elsewhere) { // let go of from where it really is
                w.off = w.off + w.reach;
                w.reach = {};
            }
            // Pick up a descending pad just before contact. Release it on
            // toe-off without toggling between support and swing on a
            // shallow grazing step. Keep quick flourishes independent.
            const double touch=(!s.still&&!w.down&&raised<w.high) ? .031 : .030;
            if (!s.grounded || upsideDown || raised > touch || elsewhere) {
                // The pose has this one. Let go of the floor over a moment.
                w.stepping = w.down = false;
                const double keep = std::exp(-dt / (elsewhere ? .03 : !s.grounded ? .05 : .04));
                w.off = w.off * keep;
                w.rise *= keep;
                w.twist *= keep;
            } else if (w.stepping) {
                w.u = std::min(1., w.u + dt / w.seconds);
                const double e = ramp(0, 1, w.u);
                // Aim for where he will be, and settle on a spot as the paw comes down.
                const double ahead = w.seconds * .54;
                const Facing turned(yaw + std::clamp(s.turning * ahead, -.56, .56), span);
                Vec lead = s.root + s.velocity * ahead + turned.floor(p.legs[i].paw) - home[i];
                if (const double d = length(lead); d > 14 * unit)
                    lead = lead * (14 * unit / d);
                const Vec aim = home[i] + lead;
                const double open = w.aimed ? 1 - ramp(.35, .7, w.u) : 1;
                // Use elapsed time for the correction, not one pull per
                // refresh. Once landing begins the target stays locked.
                const double correction = open == 1 ? 1 : 1 - std::pow(1 - open, dt * 60);
                w.to = w.aimed ? w.to + (aim - w.to) * correction : aim;
                w.aimed = true;
                w.off = within(w.from + (w.to - w.from) * e - home[i]);
                const double lift = std::sin(pi * w.u);
                w.rise = w.lift * lift * lift * (2 - lift);
                w.twist = w.liftedTwist * (1 - e);
                if (w.u >= 1) {
                    w.stepping = false;
                    w.down = true;
                    w.rise = 0;
                    w.yaw = yaw;
                }
            } else {
                if (w.down) {
                    w.off = within(w.at - home[i]);
                    w.twist = std::clamp(wrap(w.yaw - yaw), -.7, .7);
                } else {
                    w.down = true;
                    w.yaw = yaw + w.twist;
                }
                w.rise *= std::exp(-dt / .03);
                if (s.hurry > 0 && !s.still)
                    w.off = w.off * std::exp(-dt / .05 * s.hurry);
                far[i] = across(w.off);
                order[waiting++] = i;
            }
        }
        for (int k = 1; k < waiting; k++) // the farthest first
            for (int j = k; j > 0 && far[order[j]] > far[order[j - 1]]; j--)
                std::swap(order[j], order[j - 1]);
        const bool settling = s.still && s.effort < 16.2 && std::abs(s.turning) < .6;
        const double enough = settling ? 2.55 : s.still ? mix(10.44,6.7,turn) : mix(8.7,5.75,turn);
        const double most = s.still ? mix(19.72,12.7,turn) : mix(17.8,10.7,turn);
        for (int k = 0; k < waiting; k++) {
            const int i = order[k], other = i ^ 1;
            if (far[i] > most || (far[i] > enough && busy < 2 && !paws[other].stepping)) {
                auto &w = paws[i];
                w.stepping = true;
                w.aimed = false;
                w.u = 0;
                w.seconds = far[i] > most ? quick * .75 : quick;
                w.from = home[i] + w.off;
                w.liftedTwist = w.twist;
                w.lift = std::clamp(3.48 + far[i] * .35, 3.48, 10.44) / 34.94;
                ++busy;
            }
        }
        for (int i = 0; i < 4; i++) {
            auto &w = paws[i];
            w.at = home[i] + w.off;
            V3 by = f.rig(w.off);
            by.z = w.rise;
            w.high = p.legs[i].paw.z - sole[i] + w.rise;
            p.shiftPaw(i, by);
            p.legs[i].toe.z += w.twist * degrees;
        }
    }
    /// He can be interrupted any way up, and then his legs may be out before he is
    /// the right way round. They bend rather than go through the floor.
    static void keepAbove(Pose &p) {
        const M3 whole = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
        const V3 moved = p.offset + p.pivot - whole * p.pivot;
        for (int i = 0; i < 4; i++) {
            const double under = sole[i] - .012 - (whole * p.legs[i].paw + moved).z;
            if (under > 0)
                p.shiftPaw(i, transposed(whole) * V3{0, 0, under});
        }
        // A straight tail can still be trailing the previous pose when a
        // roll or a paw strike is interrupted. Fold it over the floor in
        // world space, with a soft bend just before the fur touches.
        const double base = (whole * (p.hip + p.tailRoot) + moved).z;
        const V3 up{whole.x.z, whole.y.z, whole.z.z};
        for (V3 &tip : p.tail) {
            const double gap = base + dot(tip, up) - .084;
            if (gap < .08) {
                const double lift = gap < -.08 ? -gap : (.08 - gap) * (.08 - gap) / .32;
                tip = tip + up * lift;
            }
        }
    }
    /// He is reaching this much further with a paw than the pose does.
    void reaching(int i, Vec by) {
        paws[i].reach = by;
        paws[i].at = paws[i].at + by;
    }
    /// The next strike starts before this one is over. What he reached runs out softly.
    void letGo(unsigned which) {
        for (int i = 0; i < 4; i++)
            if (which >> i & 1) {
                paws[i].off = paws[i].off + paws[i].reach;
                paws[i].reach = {};
            }
    }
    Vec where(int i) const { return paws[i].at; }
};
} // namespace shadow
