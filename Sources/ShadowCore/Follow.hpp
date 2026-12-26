#pragma once
// How Shadow moves over the desktop. The pointer is treated as something on the
// floor that he keeps his forepaws on. Everything here works on that floor:
// x runs to the right and z toward the viewer, both in desktop units.
//
// No OS calls, no files, and nothing older than about a second of movement is
// ever held. See Docs/Motion.md for the behaviour this implements.
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace shadow {
constexpr double pi = 3.14159265358979323846;
constexpr double tau = 2 * pi;
// Distances and speeds below are tuned in points for a cat of this height.
// They stretch with the size setting.
constexpr double standardSize = 108.;
// From the root to where a paw lands, in sizes. The striking paw, both holding
// poses and the pointer all share this one spot.
constexpr double reachInSizes = .4497;
// He is seen from 22° above, so depth is drawn at sin 22°.
constexpr double elevation = 22. * pi / 180.;
constexpr double depth = .37460659341591201;
constexpr double upright = .92718385456678740; // cos 22°

struct Vec {
    double x = 0, z = 0;
};
inline Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.z + b.z};
}
inline Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.z - b.z};
}
inline Vec operator*(Vec a, double s) {
    return {a.x * s, a.z * s};
}
inline double dot(Vec a, Vec b) {
    return a.x * b.x + a.z * b.z;
}
inline double length(Vec v) {
    return std::hypot(v.x, v.z);
}
inline double distance(SCPoint a, SCPoint b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
inline Vec floorOf(SCPoint p) {
    return {p.x, p.y / depth};
}
inline SCPoint screenOf(Vec v) {
    return {v.x, v.z * depth};
}
/// A yaw of zero faces the viewer. Positive turns toward screen right.
inline Vec facing(double yaw) {
    return {std::sin(yaw), std::cos(yaw)};
}
inline double bearing(Vec v) {
    return std::atan2(v.x, v.z);
}
inline double wrap(double angle) {
    return std::remainder(angle, tau);
}
inline double mix(double a, double b, double f) {
    return a + (b - a) * f;
}
inline double ramp(double from, double to, double v) {
    v = std::clamp((v - from) / (to - from), 0., 1.);
    return v * v * (3. - 2. * v);
}
/// Share of a gap that closes in dt when it decays with this time constant.
inline double closing(double dt, double seconds) {
    return seconds > 0 ? -std::expm1(-dt / seconds) : 1.;
}
inline double soften(double v, double limit) {
    return limit * std::tanh(v / limit);
}

/// Pointer velocity, averaged over the last twentieth of a second.
class Track {
    struct Sample {
        double at;
        SCPoint p;
    };
    std::array<Sample, 24> ring{};
    int first = 0, count = 0;
    static constexpr double window = .05;
    const Sample &nth(int i) const { return ring[(first + i) % ring.size()]; }

  public:
    void clear() { count = 0; }
    void shift(SCPoint by) {
        for (auto &s : ring)
            s.p = {s.p.x + by.x, s.p.y + by.y};
    }
    void add(double now, SCPoint p) {
        if (count == int(ring.size())) {
            first = (first + 1) % ring.size();
            --count;
        }
        ring[(first + count++) % ring.size()] = {now, p};
        while (count > 2 && nth(1).at < now - 3 * window) {
            first = (first + 1) % ring.size();
            --count;
        }
    }
    SCPoint velocity(double now) const {
        if (count < 2)
            return {};
        const auto &tip = nth(count - 1);
        const double edge = std::max(now, tip.at) - window;
        int i = count - 1;
        while (i > 0 && nth(i).at > edge)
            --i;
        auto from = nth(i).p;
        if (nth(i).at < edge && i + 1 < count) {
            // The window opens between two samples. After a real pause the older
            // one is stale, so begin at the first sample of the new movement.
            const auto &a = nth(i), &b = nth(i + 1);
            const double f = std::clamp((edge - a.at) / std::max(.001, b.at - a.at), 0., 1.);
            from = b.at - a.at > .12 ? b.p : SCPoint{mix(a.p.x, b.p.x, f), mix(a.p.y, b.p.y, f)};
        }
        return {(tip.p.x - from.x) / window, (tip.p.y - from.y) / window};
    }
};

enum class Shake { None, Gentle, Hard };

/// Reads shaking from strokes. A stroke runs one way and is finished once the
/// pointer has clearly come back. One long sweep is a single stroke however fast
/// it is, so it can never be mistaken for a shake.
class Strokes {
  public:
    struct Reading {
        Shake kind = Shake::None;
        int count = 0; // linked back-and-forth strokes, newest first
        SCPoint middle{};
        double span = 0, seconds = 0; // of the longer of the last two
        /// Whether it can still become one of the two. Four strokes within a second make a hard
        /// one, and those of a gentle one are short. Anything else just goes back and forth.
        bool building() const { return count >= 2 && (span <= 220. || seconds <= .27); }
    };

  private:
    struct Stroke {
        double span, seconds, travelled, x, y, began, ended;
        SCPoint middle;
        double pace() const { return span / seconds; }
    };
    std::array<Stroke, 12> done{};
    int count = 0;
    bool open = false;
    SCPoint last{}, start{}, tip{};
    double startAt = 0, tipAt = 0, travelled = 0, tipTravelled = 0;

    const Stroke &newest(int i) const { return done[count - 1 - i]; }
    void begin(SCPoint from, double at, SCPoint to, double now) {
        start = from;
        startAt = at;
        tip = to;
        tipAt = now;
        travelled = tipTravelled = distance(from, to);
    }
    static double pace(const Reading &, const std::array<Stroke, 12> &s, int from, int to) {
        double span = 0, time = 0;
        for (int i = from; i < to; i++) {
            span += s[i].span;
            time += s[i].seconds;
        }
        return time > 0 ? span / time : 0;
    }

  public:
    void clear() {
        count = 0;
        open = false;
    }
    void shift(SCPoint by) {
        for (SCPoint *p : {&last, &start, &tip})
            *p = {p->x + by.x, p->y + by.y};
        for (auto &s : done)
            s.middle = {s.middle.x + by.x, s.middle.y + by.y};
    }
    /// Coordinates are in logical points. Returns true as a stroke completes.
    bool add(double now, SCPoint p) {
        if (!open) {
            open = true;
            last = p;
            begin(p, now, p, now);
            return false;
        }
        const double step = distance(p, last);
        if (step < 2.5) {
            if (distance(tip, start) < 4.)
                startAt = now;
            return false;
        }
        last = p;
        travelled += step;
        const double span = distance(tip, start);
        const auto extend = [&] {
            tip = p;
            tipAt = now;
            tipTravelled = travelled;
        };
        if (span < 4.) {
            extend();
            return false;
        }
        const double ux = (tip.x - start.x) / span, uy = (tip.y - start.y) / span;
        const double onward = (p.x - tip.x) * ux + (p.y - tip.y) * uy;
        if (onward >= 0) {
            extend();
            return false;
        }
        if (-onward < std::max(5., .1 * span))
            return false;
        if (count == int(done.size())) {
            std::move(done.begin() + 1, done.end(), done.begin());
            --count;
        }
        done[count++] = {span,         std::max(.004, tipAt - startAt),
                         tipTravelled, ux,
                         uy,           startAt,
                         tipAt,        {(start.x + tip.x) / 2, (start.y + tip.y) / 2}};
        begin(tip, tipAt, p, now);
        return true;
    }
    /// gain above 1 recognises smaller and slower shakes.
    Reading read(double now, double gain = 1.) const {
        Reading r;
        if (!count || now - newest(0).ended > .42)
            return r;
        std::array<Stroke, 12> chain{};
        int n = 0;
        for (; n < count; n++) {
            const auto &s = newest(n);
            const double slack = (s.span < 32. ? 4.5 : 1.5) / s.span;
            if (s.span * gain < 7. || s.seconds > .6 || s.travelled / s.span > 1.27 + slack)
                break;
            if (n) {
                const auto &after = chain[n - 1];
                if (s.x * after.x + s.y * after.y > -.78 || after.began - s.ended > .06)
                    break;
            }
            chain[n] = s;
        }
        r.count = n;
        if (!n)
            return r;
        const int pair = std::min(2, n);
        for (int i = 0; i < pair; i++) {
            r.middle.x += chain[i].middle.x / pair;
            r.middle.y += chain[i].middle.y / pair;
            r.seconds = std::max(r.seconds, chain[i].seconds);
            r.span = std::max(r.span, chain[i].span);
        }
        const auto evenness = [&](int upto) {
            double lo = 1e9, hi = 0;
            for (int i = 0; i < upto; i++) {
                lo = std::min(lo, chain[i].span);
                hi = std::max(hi, chain[i].span);
            }
            return lo / hi;
        };
        if (n >= 4) {
            double span = 0, time = 0, slowest = 1e9;
            for (int i = 0; i < 4; i++) {
                span += chain[i].span;
                time += chain[i].seconds;
                slowest = std::min(slowest, chain[i].pace());
            }
            if (time <= 1. && span / 4 * gain >= 55. && span / time * gain >= 1100. &&
                slowest * gain >= 420. && evenness(4) >= .25) {
                r.kind = Shake::Hard;
                return r;
            }
        }
        // A gentle shake is slower, stays put, and is not building into anything.
        int m = 0;
        while (m < n && now - chain[m].began < 2.6 && chain[m].span <= 200. && chain[m].seconds >= .06)
            ++m;
        if (m < 3)
            return r;
        double span = 0, time = 0;
        for (int i = 0; i < m; i++) {
            span += chain[i].span;
            time += chain[i].seconds;
        }
        const double drift = distance(chain[0].middle, chain[2].middle);
        const double running = distance(tip, start) / std::max(.03, tipAt - startAt);
        const bool growing =
            (m > 2 && pace(r, chain, 0, 2) > 1.5 * pace(r, chain, 2, m)) ||
            (distance(tip, start) > .6 * chain[0].span && running > 1.875 * span / time);
        if (now - chain[m - 1].began >= .45 && time / m <= .36 && span / time * gain >= 40. &&
            span / time * gain < 1100. && pace(r, chain, 0, 2) * gain < 1100. && evenness(3) >= .3 &&
            drift < 1.1 * span / m && !growing)
            r.kind = Shake::Gentle;
        return r;
    }
};

/// The part of Shadow that has a place on the floor. His forepaws are on a very
/// short lead: whatever is out of reach is made up almost at once, and whatever
/// is within reach is settled with small steps while the feet stay put.
class Body {
  public:
    Vec root{}, velocity{};
    double yaw = -pi / 4, turning = 0; // radians and radians a second

    struct Orbit {
        double to = 0, rate = 0;
        bool active = false;
    };
    /// Walk round the pointer with the paws on it until he faces a chosen way.
    Orbit orbit;
    struct Dash {
        double speed = 0, top = 0;
        bool active = false;
        double least = .35; // seconds that a run takes, however long it is
    };
    /// A sprint of its own, for when the pointer turns up somewhere else.
    Dash dash;
    /// 1 for the ordinary cat cursor. 0 pins the paws to the pointer.
    double slack = 1;
    double grip = 1;  // above 1 follows more eagerly
    double extra = 0; // stand off a little further, when the arrow is showing

  private:
    double aim = -pi / 4, swing = 0;
    // Being backed into. It fills as the pointer pushes toward him.
    double pushed = 0, sidestep = 0;
    bool aboutFace = false;

  public:
    double reach(double size) const { return size * reachInSizes + extra * size; }
    Vec paws(double size) const { return root + facing(yaw) * reach(size); }
    void place(Vec hand, double size, double angle) {
        yaw = aim = angle;
        turning = swing = pushed = sidestep = 0;
        aboutFace = false;
        orbit = {};
        dash = {};
        velocity = {};
        root = hand - facing(yaw) * reach(size);
    }
    void face(double angle) { yaw = aim = wrap(angle); }
    void startDash(Vec hand, double size, double seconds = .3) {
        const double unit = size / standardSize;
        const double gap = length(hand - root) - reach(size);
        dash = {0., std::clamp(gap / seconds, 580. * unit, 10440. * unit), true, seconds + .05};
    }
    double arrival(Vec hand, double size) const {
        return dash.active ? (length(hand - root) - reach(size)) / std::max(dash.speed, 1.) : 0.;
    }
    void rest(double dt) {
        velocity = {};
        turning *= std::exp(-dt / .05);
    }

    /// Follow a hand that moves evenly from one place to another during dt.
    /// `held` is 0 to 1 while a shake keeps him where he is.
    void follow(double dt, Vec from, Vec to, Vec speed, double size, double held) {
        const int steps = std::max(1, int(std::ceil(dt / .006)));
        const double h = dt / steps;
        Vec moved{};
        for (int i = 1; i <= steps; i++) {
            step(h, from + (to - from) * (double(i) / steps), speed, size, held);
            moved = moved + velocity * (1. / steps);
        }
        velocity = moved;
    }

  private:
    void step(double dt, Vec hand, Vec speed, double size, double held) {
        const double unit = size / standardSize, arm = reach(size);
        // Depth counts for less, as it covers less of the screen.
        const double pace = std::hypot(speed.x, speed.z * .5441) / unit;
        auto toHand = hand - root;
        double away = std::max(1e-6, length(toHand));

        if (!aboutFace && pushed > 8.1 * unit && pace > 128. && held <= 0 && !orbit.active)
            aboutFace = true;
        if (aboutFace && (pace < 81. || held > 0 || dot(toHand, speed) > .3 * arm * length(speed)))
            aboutFace = false;

        // Look where the hand is going, further ahead the faster it goes.
        const double quick = ramp(174., 487., pace);
        Vec ahead = speed * (mix(.045, .115, quick) * (1 - held));
        if (const double far = length(ahead); far > 1.6 * arm)
            ahead = ahead * (1.6 * arm / far);
        const auto sight = toHand + ahead;
        if (orbit.active)
            aim = wrap(aim + std::clamp(wrap(orbit.to - aim), -orbit.rate * dt, orbit.rate * dt));
        else if (aboutFace)
            aim = bearing(speed);
        else if (held < .3 && length(sight) > mix(.45, .2, quick) * arm)
            aim = bearing(sight);

        // A critically damped turn. Near a half turn, commit to one way round,
        // through the front where there is a choice.
        double error = wrap(aim - yaw);
        if (std::abs(error) > 2.6 && swing == 0)
            swing = std::sin(yaw) > 0 ? -1 : 1;
        if (std::abs(error) > 2.4 && swing != 0 && error * swing < 0)
            error += tau * swing;
        else
            swing = std::abs(error) > .6 ? std::copysign(1., error) : 0;
        constexpr double stiffness = 21., fastest = 17.;
        turning = std::clamp(turning + (stiffness * stiffness * error - 2 * stiffness * turning) * dt,
                             -fastest, fastest);
        yaw = wrap(yaw + turning * dt);

        const auto before = root;
        const auto ahead1 = facing(yaw);
        if (slack <= 0) {
            root = hand - ahead1 * arm;
        } else if (orbit.active) {
            const auto gap = hand - ahead1 * arm - root;
            const double far = length(gap);
            root = root + gap * std::min(1., 812. * unit * dt / std::max(far, 1e-9));
        } else if (away > arm) {
            const double loose = away - arm;
            double left;
            if (dash.active) {
                dash.top = std::max(dash.top, loose / dash.least);
                dash.speed =
                    std::min({dash.speed + dash.top / .07 * dt, dash.top, loose / .055 + 46. * unit});
                left = std::max(0., loose - dash.speed * dt);
                if (left < 5.8 * unit)
                    dash.active = false;
            } else {
                left = std::min(loose * std::exp(-dt * grip / .026), 39.4 * unit * slack);
            }
            root = root + toHand * ((loose - left) / away);
        } else {
            dash.active = false;
        }

        if (slack > 0 && !orbit.active && !dash.active) {
            toHand = hand - root;
            away = std::max(1e-6, length(toHand));
            const auto miss = toHand - ahead1 * arm;
            const double off = length(miss);
            const double lined = away < .45 * arm ? 1. : ramp(-.1, .7, dot(toHand, ahead1) / away);
            const double along = dot(speed, ahead1) / unit;
            // Step round a pointer that keeps coming, rather than reversing.
            const double crowded = ramp(4.6, 15.1, pushed / unit) * (1 - ramp(110., 145., pace));
            if (off > 1e-6) {
                const double flat = std::hypot(miss.x, miss.z * .5441);
                const double limit = 232. * unit * off / std::max(flat, 1e-6) * lined *
                                     (1 - .92 * ramp(302., 812., pace)) *
                                     (away < arm + .6 * unit ? 1. : .4) * (aboutFace ? .15 : 1.) * grip;
                const double take = (1 - .85 * crowded * ramp(4.6, 29., -along)) *
                                    std::min(off * closing(dt, .06 / grip), limit * dt);
                root = root + miss * (take / off);
            }
            if (along < -4.6) {
                pushed = std::min(69.6 * unit,
                                  pushed - along * unit * dt * std::hypot(ahead1.x, ahead1.z * .5441));
                const double across = (speed.x * ahead1.z - speed.z * ahead1.x) / unit;
                const bool oblique = std::abs(across) > .3 * pace;
                if (oblique ? pushed < 11.6 * unit : sidestep == 0)
                    sidestep = oblique ? (across > 0 ? -1 : 1) : (ahead1.x > 0 ? 1 : -1);
                const double hop = std::min(5.5 * crowded * -along, 499.) * unit * dt * sidestep;
                root = root + Vec{ahead1.z, -ahead1.x} * hop;
            } else {
                pushed = std::max(0., pushed - (46.4 + std::max(0., along)) * unit * dt);
                if (pushed == 0)
                    sidestep = 0;
            }
        }
        velocity = (root - before) * (1 / dt);
    }
};
} // namespace shadow
