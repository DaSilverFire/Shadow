// What fingers on a trackpad mean by what they do. It is told where they are, a hundred
// times a second or so, and keeps nothing but where each of them came down. The system
// does with them whatever it always does. This only looks on.
#include "Follow.hpp"
#include <new>
using namespace shadow;

struct SCFingers {
    struct Finger {
        int id = -1;
        SCPoint from{}, at{};
    };
    static constexpr int most = 11;
    std::array<Finger, most> down{};
    int count = 0, peak = 0;
    double began = 0, changed = 0, latest = -10; // the first came down, the number changed, and now
    double strayed = 0;                          // the furthest any of them went, for a tap
    bool scrolling = false, spent = false;       // the system scrolls, or this one is over
    bool acted = false;                          // there was one since the first came down
    int landscape = 0;                           // a swipe goes across, or up and down
    double angle = 0, turned = 0;                // of the line between two of them, all told
    double tappedAt = -10;
    SCGesture out{};

    void start(int kind) {
        out = {};
        out.kind = kind;
        out.live = 1;
        out.serial = ++serials;
        out.at = latest;
        acted = true;
    }
    void end() {
        if (out.live) {
            out.live = 0;
            spent = true;
        }
    }
    uint32_t serials = 0;

    static SCPoint middle(const std::array<Finger, most> &f, int n, SCPoint Finger::*where) {
        SCPoint m{};
        for (int i = 0; i < n; i++)
            m = {m.x + (f[i].*where).x / n, m.y + (f[i].*where).y / n};
        return m;
    }
    double spread(SCPoint Finger::*where) const {
        const auto m = middle(down, count, where);
        double r = 0;
        for (int i = 0; i < count; i++)
            r += distance(down[i].*where, m) / count;
        return std::max(r, 1.);
    }
    double line() const { return std::atan2(down[1].at.y - down[0].at.y, down[1].at.x - down[0].at.x); }

    void frame(double now, const SCFinger *f, int n) {
        n = f ? std::clamp(n, 0, most) : 0;
        if (!std::isfinite(now) || now < latest)
            return;
        // Nothing was heard for a while, so nobody knows what happened to the ones before.
        if (now - latest > .5 && count) {
            end();
            count = peak = 0;
        }
        latest = now;
        bool same = n == count;
        std::array<Finger, most> next{};
        for (int i = 0; i < n; i++) {
            const SCPoint p{f[i].x, f[i].y};
            next[i] = {f[i].id, p, p};
            bool known = false;
            for (int k = 0; k < count; k++)
                if (down[k].id == f[i].id) {
                    next[i].from = down[k].from;
                    known = true;
                }
            same &= known;
        }
        if (n && !count) {
            began = now;
            peak = 0;
            strayed = 0;
            scrolling = spent = acted = false;
        }
        const int was = count;
        std::sort(next.begin(), next.begin() + n, [](const Finger &a, const Finger &b) { return a.id < b.id; });
        down = next;
        count = n;
        peak = std::max(peak, n);
        for (int i = 0; i < n; i++)
            strayed = std::max(strayed, distance(down[i].at, down[i].from));
        if (!same) {
            changed = now;
            if (n < was)
                end();
            if (n <= 1)
                spent = false; // one of them can stay down and the other come back
            if (!n)
                tap(now);
            for (int i = 0; i < n; i++)
                down[i].from = down[i].at;
            if (n > 1)
                angle = line();
            turned = 0;
            return;
        }
        if (n < 2)
            return;
        if (const double a = line(); true) {
            turned += wrap(a - angle);
            angle = a;
        }
        if (out.live)
            follow();
        else if (!spent && now - changed > .025)
            judge();
    }
    /// Where they are by now, from where they came down.
    struct Going {
        SCPoint slide;   // together
        double apart, zoom; // millimetres, and as a logarithm
        bool all;        // none of them just rests there
    };
    Going going() const {
        const auto a = middle(down, count, &Finger::from), b = middle(down, count, &Finger::at);
        const double r0 = spread(&Finger::from), r1 = spread(&Finger::at);
        Going g{{b.x - a.x, b.y - a.y}, r1 - r0, std::log(r1 / r0), true};
        const double far = std::hypot(g.slide.x, g.slide.y);
        for (int i = 0; i < count && far > 0; i++) {
            const auto &f = down[i];
            g.all &= ((f.at.x - f.from.x) * g.slide.x + (f.at.y - f.from.y) * g.slide.y) / far > .4 * far;
        }
        return g;
    }
    void judge() {
        const auto g = going();
        const double far = std::hypot(g.slide.x, g.slide.y), apart = std::abs(g.apart);
        if (count == 2) {
            // Up and down the page is the system's to tell. It decides in the same moment.
            if (scrolling)
                return;
            const double round = std::abs(turned) * spread(&Finger::at);
            if (apart > 2.2 && apart > .9 * far && apart > .8 * round)
                start(SCGesturePinch);
            else if (round > 2.4 && std::abs(turned) > .15 && round > .9 * far)
                start(SCGestureTwist);
            else
                return;
        } else if (count >= 4 && apart > 3.5 && std::abs(g.zoom) > .12 && apart > .9 * far) {
            start(SCGestureGather);
        } else if (far > 4.5 && g.all && far > 1.1 * apart) {
            landscape = std::abs(g.slide.x) > std::abs(g.slide.y);
            start(SCGestureSwipe);
        } else {
            return;
        }
        follow();
    }
    void follow() {
        const auto g = going();
        const auto beyond = [](double v, double enough) { return std::copysign(std::max(0., std::abs(v) - enough), v); };
        switch (out.kind) {
        case SCGesturePinch: // while they are at it, they can turn him as well
            out.zoom = g.zoom;
            out.turn = beyond(turned, .30);
            break;
        case SCGestureTwist:
            out.turn = turned;
            break;
        case SCGestureGather:
            out.zoom = g.zoom;
            break;
        case SCGestureSwipe:
            out.slide = landscape ? SCPoint{g.slide.x, 0} : SCPoint{0, g.slide.y};
            break;
        default:
            break;
        }
    }
    /// All of them are up again.
    void tap(double now) {
        const bool short_ = now - began < .26 && strayed < 2.5 && !acted && !scrolling;
        if (short_ && peak == 2) {
            if (now - tappedAt < .42) {
                start(SCGestureDoubleTap);
                out.live = 0;
                tappedAt = -10;
            } else {
                tappedAt = now;
            }
        } else {
            tappedAt = -10;
            if (short_ && peak == 3) {
                start(SCGestureTripleTap);
                out.live = 0;
            }
        }
    }
    void scrolled() {
        if (!count || out.live)
            return;
        scrolling = true;
    }
};

SCFingers *sc_fingers_create() {
    return new (std::nothrow) SCFingers;
}
void sc_fingers_destroy(SCFingers *f) {
    delete f;
}
void sc_fingers_frame(SCFingers *f, double now, const SCFinger *fingers, int32_t count) {
    if (f)
        f->frame(now, fingers, count);
}
void sc_fingers_scrolled(SCFingers *f) {
    if (f)
        f->scrolled();
}
SCGesture sc_fingers_read(const SCFingers *f) {
    return f ? f->out : SCGesture{};
}
