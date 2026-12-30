// Behaviour of the shared motion engine. Everything is driven by pointer
// positions, buttons and the wheel, the way a person would, except where a menu
// request is the thing being tested. Groups are independent, so the script can
// run them side by side. Name one or more groups to run only those.
#include "Acting.hpp"
#include "Model.hpp"
#include "Packed.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
using namespace std;
static int failures = 0, checks = 0;
#define EXPECT(expr)                                                                                    \
    do {                                                                                                \
        ++checks;                                                                                       \
        if (!(expr)) {                                                                                  \
            if (failures < 25)                                                                          \
                cerr << __FILE__ << ":" << __LINE__ << "   failed " << #expr << endl;                   \
            ++failures;                                                                                 \
        }                                                                                               \
    } while (0)
using shadow::pi;
using shadow::V3;
using shadow::distance;
using shadow::wrap;
/// The cat himself. Everything is checked with him in place, as the app runs it.
static const SCModel *cat() {
    static SCModel *model = [] {
        const char *path = getenv("SHADOW_CAT");
        auto *m = sc_model_open(path ? path : "Assets/Cats/Shadow.cat");
        if (!m) {
            cerr << "No cat to test with" << endl;
            exit(2);
        }
        return m;
    }();
    return model;
}
static int turnBetween(int a, int b) {
    const int d = abs(a - b) % 32;
    return min(d, 32 - d);
}
/// Whichever way it goes wrong, he has been shaken too hard.
static const array<int, 6> falls{SCSpin, SCTrip, SCTeeter, SCCoin, SCCopter, SCTimber};
static bool falling(int c) {
    return find(falls.begin(), falls.end(), c) != falls.end();
}
static bool striding(int c) {
    return c == SCWalk || c == SCRun;
}
/// Where one of his bones is, in points for a cat of the standard size. On the floor
/// that is x to the right and z toward the viewer. y is up.
struct Look {
    SCPortrait p{};
    explicit Look(const SCCompanion *c) { sc_portrait(c, &p); }
    explicit Look(const SCPortrait &q) : p(q) {}
    V3 bone(int i) const {
        const auto at = cat()->rig.rest[i].at;
        const float *m = p.skin[i];
        const V3 q{m[0] * at.x + m[1] * at.y + m[2] * at.z + m[3], m[4] * at.x + m[5] * at.y + m[6] * at.z + m[7],
                   m[8] * at.x + m[9] * at.y + m[10] * at.z + m[11]};
        const double c = cos(p.yaw), s = sin(p.yaw);
        return {p.anchor.x + (q.x * c - q.y * s) * p.span, q.z * p.span,
                p.anchor.y / shadow::depth - (q.x * s + q.y * c) * p.span};
    }
    V3 paw(int i) const { return bone(i < 2 ? cat()->rig.hand[i] : cat()->rig.foot[i - 2]); }
    /// How far a paw is off the floor.
    double raised(int i) const { return paw(i).y - (i < 2 ? .169 : .164) * p.span; }
};
struct Sim {
    SCCompanion *ct;
    SCOptions settings = sc_defaults();
    SCInput in{};
    SCOutput out{};
    int hz;
    vector<int> history;
    vector<double> landed; // when paws came down
    double jump = 0;
    SCGesture touch{}; // what the fingers on the trackpad do
    explicit Sim(int mode = 2, int seed = 97, int rate = 60) : ct(sc_create(seed)), hz(rate) {
        sc_use_model(ct, cat());
        sc_cursor_mode(ct, mode);
        in.pointer = {700, 450};
        in.screen = {-3000, -2000, 9000, 6000};
        in.scale = 1;
        step(0);
    }
    ~Sim() { sc_destroy(ct); }
    Sim(const Sim &) = delete;
    void step(double dt = -1) {
        in.now += dt < 0 ? 1. / hz : dt;
        auto prev = out;
        sc_gesture(ct, touch);
        out = sc_step(ct, settings, in);
        const auto meta = sc_clip(out.clip);
        EXPECT(out.clip >= 0 && out.clip < SCClipCount);
        EXPECT(out.frame >= 0 && out.frame < meta.frames);
        EXPECT(out.sprite >= 0 && out.sprite < sc_sprite_count());
        EXPECT(out.heading >= 0 && out.heading < 32 && out.heading % (32 / meta.headings) == 0 &&
               out.sprite == sc_sprite(out.clip, out.heading, out.frame));
        EXPECT(out.phase >= 0 && out.phase <= 1. && isfinite(out.phase));
        EXPECT(out.mix >= 0 && out.mix <= 1 && out.opacity >= 0 && out.opacity <= 1);
        EXPECT(isfinite(out.anchor.x) && isfinite(out.anchor.y) && isfinite(out.velocity));
        EXPECT(isfinite(out.shear) && abs(out.shear) < .3 && out.stretch > .85 && out.stretch < 1.15);
        EXPECT(out.lift >= -1e-9 && out.lift < 36 * (isfinite(in.scale) ? in.scale : 1.));
        EXPECT(out.previous < 0 && out.mix == 1); // he is only ever one cat
        EXPECT(out.nextTick >= 1. / 60. - 1e-7 && out.nextTick <= .2011);
        EXPECT(distance(out.hotspot, in.pointer) < 1e-9 || !isfinite(in.pointer.x));
        if (!history.empty())
            jump = max(jump, distance(prev.anchor, out.anchor));
        for (const auto &r : out.rings)
            if (r.age == 0)
                landed.push_back(in.now);
        if (history.empty() || history.back() != out.clip)
            history.push_back(out.clip);
        in.pressed = 0;
        in.scroll = 0;
    }
    void wait(double seconds) {
        for (int i = 0, n = int(lround(seconds * hz)); i < n; i++)
            step();
    }
    /// A hand's own movement: gets going, then slows to a stop.
    void reach(SCPoint to, double seconds) {
        const auto from = in.pointer;
        const int n = max(1, int(lround(seconds * hz)));
        for (int i = 1; i <= n; i++) {
            double u = double(i) / n;
            u = u * u * u * (10 - 15 * u + 6 * u * u);
            in.pointer = {from.x + (to.x - from.x) * u, from.y + (to.y - from.y) * u};
            step();
        }
        in.pointer = to;
    }
    void sweep(SCPoint to, double seconds) {
        const auto from = in.pointer;
        const int n = max(1, int(lround(seconds * hz)));
        for (int i = 1; i <= n; i++) {
            in.pointer = {from.x + (to.x - from.x) * i / n, from.y + (to.y - from.y) * i / n};
            step();
        }
    }
    void shake(double width, double perSecond, double seconds, double tilt = 0) {
        const auto c = in.pointer;
        for (int i = 1, n = int(seconds * hz); i <= n; i++) {
            const double s = width * sin(2 * pi * perSecond * i / hz);
            in.pointer = {c.x + s * cos(tilt), c.y + s * sin(tilt)};
            step();
        }
    }
    void press(int mask) {
        in.pressed = mask;
        step();
    }
    bool until(int key, double limit) {
        for (int i = 0; i < limit * hz && out.clip != key; i++)
            step();
        return out.clip == key;
    }
    double gap() const { return distance(out.paws, in.pointer) / in.scale; }
    bool saw(int key) const { return find(history.begin(), history.end(), key) != history.end(); }
    bool fell() const { return any_of(history.begin(), history.end(), falling); }
    void forget() {
        history.clear();
        landed.clear();
        jump = 0;
    }
    void path(const string &label) const {
        cout << "  " << label << ": ";
        for (auto c : history)
            cout << sc_clip(c).key << " ";
        cout << endl;
    }
};

static void atlas() {
    set<int> ids;
    set<string> keys;
    for (int c = 0; c < sc_clip_count(); c++) {
        const auto info = sc_clip(c);
        EXPECT(info.frames > 1 && info.seconds > 0);
        EXPECT(info.headings == 8 || info.headings == 16 || info.headings == 32);
        keys.insert(info.key);
        if (c >= sc_sheet_count()) { // no sheet of its own, so another one stands in for it
            for (int f = 0; f < info.frames; f++) {
                const int id = sc_sprite(c, 7, f);
                EXPECT(id >= 0 && id < sc_sprite_count());
            }
            EXPECT(sc_sprite(c, 0, info.frames) == -1);
            continue;
        }
        for (int h = 0; h < 32; h += 32 / info.headings)
            for (int f = 0; f < info.frames; f++) {
                const int id = sc_sprite(c, h, f);
                EXPECT(id >= 0 && id < sc_sprite_count() && ids.insert(id).second);
            }
        EXPECT(sc_frame(c, 0.) == 0);
        EXPECT(sc_frame(c, 1.) == (info.loops ? 0 : info.frames - 1));
        EXPECT(sc_sprite(c, 0, -1) == -1 && sc_sprite(c, 0, info.frames) == -1);
        EXPECT(sc_sprite(c, 32, 0) == sc_sprite(c, 0, 0));
    }
    EXPECT(int(ids.size()) == sc_sprite_count() && ids.size() == 17216);
    EXPECT(int(keys.size()) == sc_clip_count() && sc_sheet_count() == 30);
    EXPECT(sc_frame(SCSit, nan("")) == 0 && sc_sprite(-123, 0, 0) == -1);
    cout << "  " << ids.size() << " unique frame addresses" << endl;
}

// His paws are the pointer. They stay on a very short lead however it moves.
static void follow() {
    for (int hz : {60, 90, 120, 144}) {
        for (double scale : {1., 2.}) {
            Sim s(2, 5, hz);
            s.in.scale = scale;
            s.in.pointer = {200 * scale, 400 * scale};
            s.in.screen = {-2000 * scale, -2000 * scale, 9000 * scale, 6000 * scale};
            sc_reset(s.ct);
            s.step();
            EXPECT(s.gap() < .01);
            double worst = 0;
            const auto home = s.in.pointer;
            for (double speed : {60., 300., 900., 1800., 3600.}) {
                s.wait(.3);
                const auto from = s.in.pointer;
                for (int i = 1; i <= hz / 2; i++) {
                    s.in.pointer = {from.x + speed * scale * i / hz, from.y};
                    s.step();
                    worst = max(worst, s.gap());
                    if (i > hz * .3 && speed > 600)
                        EXPECT(turnBetween(s.out.heading, 24) <= 1);
                }
                EXPECT(!s.fell() && !s.saw(SCPurr));
                s.wait(.2);
                EXPECT(s.gap() < 1.2);
            }
            EXPECT(worst < 47.);
            (void)home;
            if (scale == 1.)
                cout << "  " << hz << " Hz: paws never more than " << worst << " pt behind" << endl;
        }
    }
    // Ordinary reaching about the screen, at the speeds people really use.
    mt19937 rng(41);
    uniform_real_distribution<double> x(100, 1300), y(80, 820), u(0, 1);
    Sim d(2, 3, 120);
    double sum = 0, worst = 0;
    int n = 0;
    for (int i = 0; i < 60; i++) {
        const SCPoint to{x(rng), y(rng)};
        const double far = distance(to, d.in.pointer);
        const int steps = int(120 * (.16 + .11 * log2(far / 22 + 1)));
        const auto from = d.in.pointer;
        for (int k = 1; k <= steps; k++) {
            double t = double(k) / steps;
            t = t * t * t * (10 - 15 * t + 6 * t * t);
            const int was = d.out.heading, clip = d.out.clip;
            d.in.pointer = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
            d.step();
            sum += d.gap();
            worst = max(worst, d.gap());
            ++n;
            if (striding(clip) && striding(d.out.clip))
                EXPECT(turnBetween(was, d.out.heading) <= 1);
        }
        d.wait(.12 * u(rng));
    }
    EXPECT(sum / n < 18. && worst < 170.); // the worst is a full reversal, with his back to it
    EXPECT(!d.fell() && !d.saw(SCPurr));
    cout << "  60 ordinary moves: paws " << sum / n << " pt from the pointer on average, " << worst
         << " at the sharpest reversal" << endl;

    // A little movement around his paws is not worth turning round for.
    Sim t;
    t.wait(.2);
    const int before = t.out.heading;
    t.shake(3., 5., .3);
    EXPECT(turnBetween(before, t.out.heading) <= 1);
    // Push the pointer back into him and he makes room, then turns to follow.
    Sim p(2, 7, 120);
    p.sweep({900, 450}, .5);
    p.wait(.1);
    EXPECT(turnBetween(p.out.heading, 24) <= 1);
    p.sweep({770, 450}, 1.);
    p.wait(.25);
    EXPECT(p.gap() < 2. && turnBetween(p.out.heading, 8) <= 2);
    // The speed setting changes animation, never where he is.
    Sim fast, slow;
    fast.settings.speed = 2.;
    slow.settings.speed = .5;
    fast.reach({1250, 250}, .3);
    slow.reach({1250, 250}, .3);
    EXPECT(distance(fast.out.anchor, slow.out.anchor) < .001);
}

// The pointer can turn up somewhere else. He sprints there, he never teleports.
static void arrivals() {
    for (int hz : {60, 120}) {
        for (double far : {200., 420., 1100.}) {
            Sim s(2, 9, hz);
            s.wait(.4);
            s.jump = 0;
            const auto from = s.out.anchor;
            s.in.pointer.x += far;
            s.step();
            EXPECT(distance(from, s.out.anchor) < 30.);
            int k = 1;
            while (s.gap() > 8. && k < hz * 2) {
                s.step();
                ++k;
            }
            const double seconds = double(k) / hz;
            EXPECT(seconds > .2 && seconds < .55);
            EXPECT(s.saw(SCRun));
            EXPECT(s.jump < far * .22 * 60. / hz + 12);
            if (hz == 60)
                cout << "  " << far << " pt away: there in " << seconds << " s" << endl;
        }
    }
    Sim s;
    s.wait(.4);
    s.in.pointer = {1350, 640};
    s.step();
    s.wait(.05);
    EXPECT(s.out.marker > .3); // the dot shows where he is going
    s.wait(.6);
    EXPECT(s.out.marker == 0. && s.gap() < 1.);
    // Clicks made on the way land once he gets there, in order.
    Sim c;
    c.wait(.4);
    c.in.pointer = {1300, 450};
    c.step();
    c.press(SCPrimary);
    c.press(SCSecondary);
    c.wait(1.2);
    EXPECT(c.landed.size() == 2 && c.saw(SCLeft) && c.saw(SCRight));
}

// The owner's decision: match the reference. A straight sweep runs, at any
// speed. Only shaking back and forth knocks him over.
static void shakes() {
    for (int hz : {60, 120})
        for (double seconds : {.6, .3, .15, .1, .066})
            for (int way = 0; way < 8; way++) {
                Sim s(2, 11 + way, hz);
                s.wait(.5);
                const double a = way * pi / 4;
                s.sweep({s.in.pointer.x + 900 * cos(a), s.in.pointer.y + 900 * sin(a)}, seconds);
                s.wait(.4);
                EXPECT(!s.fell() && !s.saw(SCPurr) && s.saw(SCRun));
            }
    // There and back is a correction, not a shake.
    Sim back(2, 1, 120);
    back.wait(.4);
    back.sweep({1100, 450}, .14);
    back.sweep({700, 460}, .14);
    back.sweep({1050, 440}, .14);
    back.wait(.5);
    EXPECT(!back.fell() && !back.saw(SCPurr));
    // Circles and scribbles are not shakes either.
    Sim round(2, 1, 120);
    for (int i = 0; i < 480; i++) {
        const double a = i / 480. * 2 * pi * 6;
        round.in.pointer = {700 + 90 * sin(a), 450 - 90 * cos(a) + 90};
        round.step();
    }
    EXPECT(!round.fell() && !round.saw(SCPurr));

    for (int hz : {60, 120})
        for (double tilt : {0., pi / 2, pi / 4}) {
            Sim hard(2, 3, hz);
            hard.wait(.4);
            hard.shake(120, 4.6, 1., tilt);
            EXPECT(hard.fell() && !hard.saw(SCPurr));
            Sim soft(2, 3, hz);
            soft.wait(.4);
            soft.shake(22, 2.4, 1.6, tilt);
            EXPECT(soft.saw(SCPurr) && !soft.fell());
        }
    // The same shake reads the same however slowly the display refreshes, as long as
    // the mouse's own reports are passed along.
    double fell[3] = {-1, -1, -1};
    int which = 0;
    for (int rate : {30, 60, 120}) {
        Sim s(2, 3, rate);
        s.wait(.5);
        const double t0 = s.in.now;
        SCSample path[SCTrailCount];
        int sent = 0;
        for (int i = 1; i <= rate; i++) {
            int n = 0;
            for (; sent < 125 && double(sent + 1) / 125 <= double(i) / rate + 1e-9; ++sent) {
                const double t = double(sent + 1) / 125;
                path[n++] = {t0 + t, {700 + 120 * sin(2 * pi * 4.6 * t), 450}};
            }
            s.in.trail = path;
            s.in.trailCount = n;
            if (n)
                s.in.pointer = path[n - 1].p;
            s.step();
            s.in.trail = nullptr;
            s.in.trailCount = 0;
            if (fell[which] < 0 && falling(s.out.clip))
                fell[which] = s.in.now - t0;
        }
        ++which;
    }
    cout << "  a hard shake is read after " << fell[0] << ", " << fell[1] << " and " << fell[2]
         << " s at 30, 60 and 120 Hz" << endl;
    EXPECT(fell[0] > 0 && abs(fell[0] - fell[2]) < .075 && abs(fell[1] - fell[2]) < .035);
    // Flat out on the floor he stays put, then sprints back to the pointer.
    Sim h(2, 3, 120);
    h.wait(.4);
    h.shake(120, 4.6, .9);
    EXPECT(falling(h.out.clip));
    const auto floor = h.out.anchor;
    h.reach({1200, 560}, .4);
    h.press(SCPrimary);
    EXPECT(distance(h.out.anchor, floor) < .001 && h.out.marker > .9);
    EXPECT(falling(h.out.clip));
    while (falling(h.out.clip) && h.out.phase < .45)
        h.step();
    EXPECT(h.out.heading == 4); // always lands facing out
    EXPECT(h.landed.empty());
    h.until(SCRun, 4);
    h.wait(.6);
    EXPECT(h.gap() < 1. && h.out.marker == 0.);
    // He needs a breather before he will do it again.
    h.forget();
    h.shake(120, 4.6, .5);
    EXPECT(!h.fell());
    // Finish the purr on this spot. The pointer stays live while the
    // dot goes ahead. After the last press he runs to the latest target.
    Sim g(2, 3, 120);
    g.wait(.4);
    g.shake(22, 2.4, 1.3);
    EXPECT(g.until(SCPurr, .5));
    EXPECT(g.out.heading % 4 == 0);
    const auto pressed = g.out.anchor;
    g.reach({1250, 480}, .3);
    g.wait(.4);
    EXPECT(g.out.clip == SCPurr && distance(pressed, g.out.anchor) < .01 && g.out.marker > .9);
    g.in.pointer = {1150, 414};
    double previous = g.out.phase;
    for (int i = 0; i < 360 && g.out.clip == SCPurr; ++i) {
        previous = g.out.phase;
        g.step();
        EXPECT(distance(g.out.hotspot, g.in.pointer) < .001);
        if (g.out.clip == SCPurr) {
            EXPECT(g.out.phase >= previous && distance(pressed, g.out.anchor) < .01);
            EXPECT(g.out.cue != SCVoicePurr);
        }
    }
    EXPECT(previous > .99 && distance(g.out.anchor, pressed) < 15.);
    EXPECT(g.until(SCRun, .35));
    g.wait(.85);
    EXPECT(g.gap() < 1. && g.out.marker == 0.);
    // Back and forth over a long way never becomes a shake, however often. He used to wait for it
    // in the middle, up to 600 points away. Now he goes along.
    double left = 0;
    for (int hz : {60, 240})
        for (double wide : {300., 600., 1000., 1600.})
            for (double stroke : {.30, .36, .45, .60})
                for (double tilt : {0., pi / 3, pi / 2}) {
                    Sim s(2, 5, hz);
                    s.wait(.4);
                    const auto middle = s.in.pointer;
                    for (int i = 1; i <= 4 * hz; i++) {
                        const double way = wide / 2 * sin(pi * i / hz / stroke);
                        s.in.pointer = {middle.x + way * cos(tilt), middle.y + way * sin(tilt)};
                        s.step();
                        left = i > hz / 2 ? max(left, s.gap()) : left;
                    }
                    EXPECT(!s.fell() && !s.saw(SCPurr));
                }
    cout << "  on long ways back and forth his paws are at most " << left << " points from the pointer" << endl;
    EXPECT(left < 140);
    // More sensitive settings pick up a smaller shake.
    Sim meek(2, 3, 120);
    meek.settings.sensitivity = 2.;
    meek.wait(.4);
    meek.shake(86, 4.6, 1.);
    EXPECT(meek.fell());
}

// Left alone he turns to the front, sits, lies down and sleeps.
static void rest() {
    for (int hz : {60, 120}) {
        Sim s(2, 21, hz);
        s.sweep({1000, 460}, .5);
        s.forget();
        const double t0 = s.in.now;
        double sat = -1, lay = -1, slept = -1, turned = -1;
        for (int i = 0; i < 5 * hz; i++) {
            s.step();
            const double t = s.in.now - t0;
            if (turned < 0 && t > .3 && turnBetween(s.out.heading, 24) > 1)
                turned = t;
            if (sat < 0 && s.out.clip == SCSit)
                sat = t;
            if (lay < 0 && s.out.clip == SCLie)
                lay = t;
            if (slept < 0 && s.out.clip == SCSleep)
                slept = t;
        }
        EXPECT(turned > .5 && turned < .75);
        EXPECT(sat > 1.4 && sat < 1.75);
        EXPECT(lay > 2.15 && lay < 2.3);
        EXPECT(slept > 3.65 && slept < 3.85);
        EXPECT(s.out.heading == 4 && s.gap() < 1.);
        if (hz == 60)
            cout << "  turns at " << turned << " s, sits " << sat << ", lies down " << lay << ", asleep "
                 << slept << endl;
        const auto bed = s.out.anchor;
        s.in.pointer.x += 3; // a bumped desk
        s.wait(.5);
        EXPECT(s.out.clip == SCSleep && distance(bed, s.out.anchor) < .001);
        // A small nudge gets a slow stretch. He stays where he is for it.
        s.in.pointer.x += 5;
        s.step();
        EXPECT(s.out.clip == SCWake);
        s.wait(2.);
        EXPECT(s.out.clip == SCWake && distance(bed, s.out.anchor) < .001);
        s.wait(1.2);
        EXPECT(s.out.clip == SCIdle || striding(s.out.clip));
        s.wait(.3);
        EXPECT(s.gap() < 1.);
    }
    // A real movement has him up and running in about a quarter of a second.
    Sim q(2, 21, 120);
    q.wait(6);
    EXPECT(q.out.clip == SCSleep);
    q.forget();
    const double t0 = q.in.now;
    double up = -1;
    const auto from = q.in.pointer;
    for (int i = 1; i <= 60; i++) {
        q.in.pointer = {from.x + 8. * min(i, 48), from.y};
        q.step();
        if (up < 0 && striding(q.out.clip))
            up = q.in.now - t0;
    }
    EXPECT(up > .2 && up < .34 && q.saw(SCWake));
    // Interrupted at every moment of the routine, he always ends up at the paw.
    for (int i = 0; i < 90; i++) {
        Sim s(2, 100 + i, 60);
        s.settings.idleDelay = 1;
        s.wait(.3 + i * .07);
        if (i % 3 == 0)
            s.press(SCPrimary);
        else if (i % 3 == 1)
            s.reach({s.in.pointer.x + 300, 500}, .3);
        else {
            s.in.scroll = 40;
            s.step();
        }
        s.wait(1.05);
        EXPECT(s.gap() < 1.5);
        EXPECT(i % 3 != 0 || s.landed.size() == 1);
        EXPECT(!s.fell());
    }
    // The setting moves the whole routine, and gives him time to fidget.
    Sim late;
    late.settings.idleDelay = 12;
    late.wait(11.);
    EXPECT(!late.saw(SCSit));
    late.wait(24);
    EXPECT(late.out.clip == SCSleep);
    int fidgets = 0;
    for (int seed = 1; seed <= 24; seed++) {
        Sim f(2, seed * 7919);
        f.settings.idleDelay = 9;
        f.wait(8.6);
        fidgets += f.saw(SCListen) || f.saw(SCMeow);
    }
    EXPECT(fidgets > 8 && fidgets < 24);
    Sim loading;
    loading.wait(.3);
    sc_request(loading.ct, SCLoading);
    loading.step();
    loading.wait(1.2);
    EXPECT(loading.out.clip == SCLoading);
    loading.reach({900, 450}, .3);
    EXPECT(loading.out.clip != SCLoading);
}

// A click is a slap on the floor, exactly where the pointer is.
static void paws() {
    for (int hz : {60, 120})
        for (auto [button, clip] : {make_pair(SCPrimary, SCLeft), make_pair(SCSecondary, SCRight),
                                    make_pair(SCMiddle, SCBoth)}) {
            Sim s(2, 2, hz);
            s.wait(.3);
            s.forget();
            const double t0 = s.in.now;
            s.press(button);
            EXPECT(s.out.clip == clip);
            s.wait(.8);
            const double due = clip == SCBoth ? .208 : .168;
            EXPECT(s.landed.size() == 1);
            EXPECT(!s.landed.empty() && abs(s.landed[0] - t0 - due) < 1.5 / hz);
            EXPECT(s.out.clip == SCIdle);
        }
    // It is just as quick from any rest, and lands on the pointer.
    for (double after : {.2, 1.6, 2.4, 3.0, 3.6, 5.0}) {
        Sim s(2, 2, 120);
        s.wait(after);
        s.forget();
        const double t0 = s.in.now;
        s.press(SCPrimary);
        double at = -1, miss = 0;
        for (int i = 0; i < 60; i++) {
            s.step();
            if (at < 0 && !s.landed.empty()) {
                at = s.in.now - t0;
                miss = distance(s.out.rings[0].at, s.in.pointer);
                EXPECT(s.out.clip == SCLeft && s.gap() < 1.);
            }
        }
        EXPECT(at > .15 && at < .19 && miss < .001);
    }
    // Every click of a double or triple click is a separate slap.
    for (int clicks : {2, 3, 4})
        for (double apart : {.09, .14, .22}) {
            Sim s(2, 2, 120);
            s.wait(.3);
            s.forget();
            for (int i = 0; i < clicks; i++) {
                s.press(SCPrimary);
                s.wait(apart);
            }
            s.wait(1.2);
            EXPECT(int(s.landed.size()) == clicks);
        }
    Sim both;
    both.wait(.3);
    both.press(SCPrimary | SCSecondary);
    EXPECT(both.out.clip == SCBoth);
    // Clicking on the run does not slow him down.
    Sim run(2, 2, 120);
    for (int i = 0; i < 90; i++) {
        run.in.pointer.x += 7;
        if (i == 40)
            run.in.pressed = SCPrimary;
        run.step();
        EXPECT(i < 30 || run.gap() < 45.);
    }
    EXPECT(run.landed.size() == 1);
    int rings = 0;
    Sim ring;
    ring.wait(.3);
    ring.press(SCPrimary);
    for (int i = 0; i < 80; i++) {
        ring.step();
        rings += ring.out.rings[0].age >= 0;
    }
    EXPECT(rings >= 28 && rings <= 32); // half a second at 60 Hz
}

// While the wheel turns he is a ball. He does not stand up between notches.
static void wheel() {
    for (int way : {1, -1}) {
        Sim s(2, 4, 120);
        s.wait(.6);
        s.forget();
        int last = -1, backwards = 0, forwards = 0;
        for (int i = 0; i < 240; i++) {
            s.in.scroll = way * 22;
            s.step();
            if (i > 30) {
                EXPECT(s.out.clip == SCRoll);
                if (last >= 0) {
                    const int d = (s.out.frame - last + 32) % 32;
                    (d < 16 ? forwards : backwards) += d != 0;
                }
                last = s.out.frame;
            }
        }
        EXPECT(way > 0 ? forwards > 60 && !backwards : backwards > 60 && !forwards);
        EXPECT(s.out.heading == 6 || s.out.heading == 26); // seen from the side
        s.wait(.8);
        EXPECT(s.out.clip == SCIdle && s.saw(SCRoll) && s.gap() < 1.);
    }
    // One notch is one roll, and it is over quickly.
    Sim one(2, 4, 120);
    one.wait(.6);
    one.in.scroll = 40;
    one.step();
    EXPECT(one.out.clip == SCRoll);
    one.wait(.9);
    EXPECT(one.out.clip == SCIdle);
    // Faster scrolling rolls faster.
    const auto turns = [](double amount) {
        Sim s(2, 4, 120);
        s.wait(.6);
        double total = 0, last = 0;
        for (int i = 0; i < 180; i++) {
            s.in.scroll = amount;
            s.step();
            if (s.out.clip == SCRoll) {
                double d = s.out.phase - last;
                total += d < -.5 ? d + 1 : d;
                last = s.out.phase;
            }
        }
        return total;
    };
    const double gentle = turns(2), brisk = turns(60);
    EXPECT(gentle > 1.1 && brisk > gentle * 1.8);
    cout << "  1.5 s of scrolling: " << gentle << " rolls gently, " << brisk << " fast" << endl;

    const auto stars = [](const Sim &s) {
        const Look look(s.ct);
        int count = 0;
        for (int i = 0; i < look.p.markCount; ++i)
            count += look.p.marks[i].kind == SCMarkStar;
        return count;
    };
    // Equal points per second on a trackpad, then five wheel notches/s.
    for (int hz : {30, 60, 120, 240})
        for (int way : {-1, 1})
            for (int interval : {1, hz / 5}) {
                Sim q(2, 4, hz);
                q.settings.idleDelay = 8; // Wait for recovery without starting the ordinary sit.
                q.wait(.5);
                double early = 0, late = 0;
                for (int i = 0; i < hz * 4; ++i) {
                    if (i % interval == 0)
                        q.in.scroll = way * (interval == 1 ? 1080. / hz : 40.);
                    const double prev = q.out.phase;
                    q.step();
                    EXPECT(q.out.clip == SCRoll && !stars(q));
                    const double delta = way * remainder(q.out.phase - prev, 1.);
                    if (i >= hz / 2 && i < hz)
                        early += delta * 2;
                    if (i >= 3 * hz)
                        late += delta;
                }
                EXPECT(early > 1 && early < 2.25 && abs(late - 4.25) < .025);
                int bursts = 0, frames = 0;
                bool visible = false;
                double low = 1e6, high = -1e6;
                array<double, 4> raised{};
                for (int i = 0; i < 4 * hz; ++i) {
                    q.step();
                    const bool lit = stars(q) > 0;
                    bursts += lit && !visible;
                    visible = lit;
                    if (lit) {
                        ++frames;
                        const Look look(q.ct);
                        low = min(low, look.p.head.x);
                        high = max(high, look.p.head.x);
                        for (int paw = 0; paw < 4; ++paw)
                            raised[paw] = max(raised[paw], look.raised(paw));
                    }
                }
                EXPECT(bursts == 1 && frames > hz * 1.6 && frames < hz * 2.);
                EXPECT(high - low > q.settings.size * .20);
                for (double lift : raised)
                    EXPECT(lift > 1.5);
                EXPECT(q.out.clip == SCIdle && q.gap() < 1.);
            }
    // A huge flick does not count as sustained input. A fresh notch,
    // click or drag during recovery takes over without a second stumble.
    for (int action : {0, 1, 2, 3}) {
        Sim s;
        s.wait(.5);
        for (int i = 0; i < (action ? 180 : 18); ++i) {
            s.in.scroll = 600;
            s.step();
        }
        if (action) {
            s.wait(.9);
            EXPECT(stars(s) == 5);
            if (action == 1) s.in.pressed = SCPrimary;
            if (action == 2) s.in.hold = SCHoldNote;
            if (action == 3) s.in.scroll = -40;
            s.step();
            EXPECT(!stars(s));
            EXPECT(action == 1 ? s.out.clip == SCLeft : action == 2 ? s.out.holding == SCHoldNote : s.out.clip == SCRoll);
            s.in.hold = SCHoldNothing;
        }
        for (int i = 0; i < 180; ++i) {
            s.step();
            EXPECT(!stars(s));
        }
    }
}

static void drags() {
    // Unused costume slots must not accumulate camera motion, even after
    // repeated holds. A costume can be attached after the drag ends.
    {
        Sim s;
        s.wait(.5);
        const Look rest(s.ct);
        for (int style = 0; style < SCDragCount; ++style) {
            sc_drag_start_at(s.ct, style);
            s.in.hold = SCHoldDrag;
            s.wait(2.);
            EXPECT(sc_drag_style(s.ct) == style);
            const Look held(s.ct);
            s.in.hold = SCHoldNothing;
            s.wait(.75);
            const Look free(s.ct);
            for (int b = 43; b < rest.p.boneCount; ++b)
                for (int j : {3, 7, 11}) {
                    EXPECT(abs(held.p.skin[b][j] - rest.p.skin[b][j]) < 1.);
                    EXPECT(free.p.skin[b][j] == rest.p.skin[b][j]);
                }
        }
    }
    // Whatever is pulled along with the button down, a window, a file or the end of a marked text:
    // a tap, and then he holds on to it until it is let go.
    for (double pace : {30., 120., 240., 700.}) {
        Sim s(2, 6, 120);
        s.wait(.3);
        s.in.held = 1;
        s.press(SCPrimary);
        EXPECT(s.out.clip == SCLeft);
        int since = 0;
        for (int i = 0; i < 240; i++) {
            s.in.pointer.x += pace / 120;
            s.step();
            EXPECT(s.out.clip != SCCarry); // and there is never a ball
            since = s.out.holding == SCHoldNote ? since + 1 : 0;
            if (since > 40)
                EXPECT(s.out.clip == SCGrip && s.out.grasp > .9);
        }
        EXPECT(since > 200 - int(480 / pace));
        s.wait(1.2); // held still
        EXPECT(s.out.clip == SCGrip && s.gap() < 1.);
        s.in.held = 0;
        s.wait(.6);
        EXPECT(s.out.clip == SCIdle && s.out.holding == SCHoldNothing && s.gap() < 1.);
    }
    // A click is a click, with a hand that slips a little as well, and however long it takes.
    for (int long_ : {4, 9, 14, 90}) {
        Sim s(2, 6, 120);
        s.wait(.3);
        s.in.held = 1;
        s.press(SCPrimary);
        for (int i = 0; i < long_; i++) {
            s.in.pointer.x += long_ < 10 ? 1.4 : 3.6 / long_;
            s.step();
            EXPECT(s.out.holding == SCHoldNothing && s.out.clip != SCGrip);
        }
        s.in.held = 0;
        s.wait(.5);
        EXPECT(s.landed.size() == 1);
    }
    // The other buttons pull nothing.
    Sim r(2, 6, 120);
    r.wait(.3);
    r.in.held = SCSecondary;
    r.press(SCSecondary);
    r.sweep({900, 450}, .6);
    EXPECT(r.out.holding == SCHoldNothing);
    // Things in our own window say what they are.
    Sim n;
    n.wait(.3);
    n.in.hold = SCHoldNote;
    n.wait(.4);
    EXPECT(n.out.clip == SCGrip && n.out.grasp > .9 && n.gap() < 1.);
    n.in.hold = SCHoldBall;
    n.wait(.4);
    EXPECT(n.out.clip == SCCarry);
    n.wait(4.);
    EXPECT(n.out.clip == SCCarry); // no falling asleep on the job
    n.reach({1100, 600}, .6);
    n.wait(.3);
    EXPECT(n.gap() < 1.5 && n.out.clip == SCCarry);
    // Both forepaws have hold of it.
    const Look held(n.ct);
    for (int i : {0, 1})
        EXPECT(hypot(held.paw(i).x - n.in.pointer.x, 0.) < 26.);
    n.in.hold = 0;
    n.wait(.6);
    EXPECT(n.out.clip == SCIdle && n.out.holding == SCHoldNothing);

    // He takes hold in the middle of the tap that began it, whenever that is, without a jerk.
    const auto &rig = cat()->rig;
    double worst = 0;
    for (int late = 2; late <= 60; late += 2)
        for (double speed : {0., 90., 400., 900.}) {
            Sim d(2, late, 120);
            d.wait(.4);
            d.in.held = 1;
            d.press(SCPrimary);
            Look was(d.ct);
            bool gripped = false;
            for (int i = 0; i < 260; i++) {
                if (i == 170) // and lets go
                    d.in.held = 0;
                d.in.hold = i >= late && i < 170 ? SCHoldNote : SCHoldNothing;
                if (i < 150)
                    d.in.pointer.x += speed / 120;
                d.step();
                gripped |= d.out.clip == SCGrip;
                const Look now(d.ct);
                for (int b : {rig.pelvis, rig.chest, rig.head, rig.hand[0], rig.hand[1]}) {
                    const auto inBody = [&](const Look &l) {
                        const auto &at = rig.rest[b].at;
                        const float *m = l.p.skin[b];
                        return V3{m[0] * at.x + m[1] * at.y + m[2] * at.z + m[3], m[4] * at.x + m[5] * at.y + m[6] * at.z + m[7],
                                  m[8] * at.x + m[9] * at.y + m[10] * at.z + m[11]};
                    };
                    const double turned = abs(wrap(now.p.yaw - was.p.yaw)) * 40;
                    if (i > late - 2)
                        worst = max(worst, shadow::length(inBody(now) - inBody(was)) * 34.94 - turned);
                }
                was = now;
            }
            EXPECT(gripped && d.out.clip != SCGrip && d.out.holding == SCHoldNothing);
        }
    cout << "  takes hold in the middle of a swat with at most " << worst << " pt in 1/120 s" << endl;
    EXPECT(worst < 18.); // a swat by itself goes up to 26
}

// Long performances take exactly as long as they should, from beginning to end.
static void sequences() {
    for (int hz : {60, 120})
        for (int id : {SCSpin, SCPurr, SCSleep, SCRoll}) {
            Sim q(2, 7, hz);
            q.wait(.67);
            if (id != SCSleep)
                sc_request(q.ct, id);
            EXPECT(q.until(id, 8));
            double last = q.out.phase, seconds = 0;
            for (int i = 0; i < 600 && q.out.clip == id; i++) {
                q.step();
                if (q.out.clip != id)
                    break;
                double d = q.out.phase - last;
                if (id == SCSleep || id == SCRoll)
                    d -= floor(d);
                EXPECT(d >= 0 && d < 5. / (sc_clip(id).seconds * hz) + (id == SCRoll ? .05 : 0));
                last = q.out.phase;
                seconds += 1. / hz;
                if (id == SCSleep && seconds > 3.6)
                    break;
            }
            if (id == SCSpin || id == SCPurr)
                EXPECT(abs(seconds - sc_clip(id).seconds) < 2.5 / hz);
            if (id == SCSpin)
                cout << "  " << hz << " Hz: down and up again in " << seconds << " s" << endl;
        }
}
// Late callbacks neither slow him down nor make him lurch to catch up.
static void irregular() {
    const double cadence[] = {.016, .018, .016, .033, .016, .008, .013,
                              .021, .016, .028, .017, .016, .010, .016};
    for (int id : {SCTrip, SCCoin, SCSleep}) {
        Sim q;
        q.wait(.67);
        if (id != SCSleep)
            sc_request(q.ct, id);
        EXPECT(q.until(id, 8));
        double last = q.out.phase;
        const auto began = q.in.now;
        for (int i = 0; i < 600 && q.out.clip == id && q.out.phase >= last; i++) {
            last = q.out.phase;
            q.step(id == SCSleep ? q.out.nextTick + (i % 17 == 7 ? .09 : .001) : cadence[i % 14]);
        }
        EXPECT(q.in.now - began < sc_clip(id).seconds * 1.04);
    }
    // A stall of any length is caught up without a jump across the screen.
    for (double stall : {.1, .3, 2., 30.}) {
        Sim s(2, 5, 120);
        for (int i = 0; i < 40; i++) {
            s.in.pointer.x += 6;
            s.step();
        }
        s.in.pointer.x += 500;
        const auto was = s.out.anchor;
        s.step(stall);
        EXPECT(distance(was, s.out.anchor) < 330.);
        s.wait(.6);
        EXPECT(s.gap() < 1.);
    }
    // At rest it asks for far fewer refreshes, and never misses what is due.
    Sim idle;
    int ticks = 0;
    double slept = -1;
    const double t0 = idle.in.now;
    while (idle.in.now - t0 < 30) {
        idle.step(idle.out.nextTick);
        ++ticks;
        if (slept < 0 && idle.out.clip == SCSleep)
            slept = idle.in.now - t0;
    }
    EXPECT(slept > 3.4 && slept < 4.1);
    EXPECT(ticks < 30 * 60 * .40);
    cout << "  30 s of rest took " << ticks / 30. << " refreshes a second" << endl;
}

// What makes him look as if he is really there: a paw that is down stays down.
static void feet() {
    double slid = 0;
    for (double speed : {8., 14., 30., 60., 100., 150., 240., 330., 450., 700.})
        for (double way : {0., pi / 2, pi, 3 * pi / 2, .8}) {
            Sim s(2, 1, 120);
            s.wait(.2);
            array<int, 4> lifts{};
            array<bool, 4> up{};
            Look was(s.ct);
            for (int i = 0; i < 360; i++) {
                s.in.pointer.x += speed / 120 * cos(way);
                s.in.pointer.y += speed / 120 * sin(way);
                s.step();
                const Look now(s.ct);
                for (int k = 0; k < 4; k++) {
                    const bool down = was.raised(k) < .8 && now.raised(k) < .8;
                    const double moved = hypot(now.paw(k).x - was.paw(k).x, now.paw(k).z - was.paw(k).z);
                    // Past the fastest his legs can go he has to skim a little.
                    if (i > 60 && down && speed / (abs(sin(way)) > .5 ? shadow::depth : 1.) < 420.) {
                        EXPECT(moved < 2.2);
                        slid = max(slid, moved);
                    }
                    if (now.raised(k) > 1.6 && !up[k]) {
                        up[k] = true;
                        ++lifts[k];
                    } else if (now.raised(k) < .7)
                        up[k] = false;
                    // And none is ever left behind.
                    EXPECT(hypot(now.paw(k).x - now.p.anchor.x, now.paw(k).z - now.p.anchor.y / shadow::depth) < 100.);
                }
                was = now;
            }
            for (int k = 0; k < 4; k++)
                EXPECT(lifts[k] >= (speed * 3 > 45 ? 1 : 0)); // every one of them walks
        }
    cout << "  a paw on the floor never moved more than " << slid << " pt between two refreshes" << endl;
    // His legs are only so long. A pointer that jumps, or runs faster than any cat, does not
    // draw one out behind him.
    const auto behind = [](const SCCompanion *c) {
        const Look l(c);
        double most = 0;
        for (int k = 0; k < 4; k++)
            most = max(most, hypot(l.paw(k).x - l.p.anchor.x, l.paw(k).z * shadow::depth - l.p.anchor.y)); // as it is seen
        return most;
    };
    double longest = 0;
    for (int hz : {30, 60, 144})
        for (double way : {0., pi / 2, pi, 3 * pi / 2, .8}) {
            for (double far : {40., 60., 120., 250., 600., 1500., 4000.}) {
                Sim s(2, 1, hz);
                s.in.screen = {-90000, -90000, 180000, 180000};
                s.wait(1);
                s.in.pointer = {s.in.pointer.x + far * cos(way), s.in.pointer.y + far * sin(way)};
                for (int i = 0; i < hz; i++) {
                    s.step();
                    longest = max(longest, behind(s.ct));
                }
            }
            for (double speed : {1500., 3000., 5000., 8000.}) {
                Sim s(2, 1, hz);
                s.in.screen = {-90000, -90000, 180000, 180000};
                s.wait(1);
                for (int i = 0; i < 2 * hz; i++) {
                    if (i < hz)
                        s.in.pointer = {s.in.pointer.x + speed / hz * cos(way), s.in.pointer.y + speed / hz * sin(way)};
                    s.step();
                    longest = max(longest, behind(s.ct));
                }
            }
        }
    EXPECT(longest < 105);
    cout << "  jumps and very fast runs leave a paw " << longest << " pt behind at most" << endl;
    // Once he has stopped he turns to face out, and that takes steps too: one or two
    // paws at a time, with a third only in passing. Never a hop and never a slide.
    Sim t(2, 1, 120);
    t.wait(.3);
    t.sweep({t.in.pointer.x + 90, t.in.pointer.y - 10}, .12);
    t.wait(.62);
    int most = 0, steps = 0, before = 0, three = 0;
    const double from = Look(t.ct).p.yaw;
    for (int i = 0; i < 120; i++) {
        t.step();
        const Look l(t.ct);
        int air = 0;
        for (int k = 0; k < 4; k++)
            air += l.raised(k) > 1.2;
        most = max(most, air);
        three += air > 2;
        steps += air > before;
        before = air;
    }
    EXPECT(abs(wrap(Look(t.ct).p.yaw - from)) > 1. && steps >= 6);
    EXPECT(most > 0 && most < 4 && three < 12);
    // Weight: his head is late for a start and early for a stop, and then it settles.
    for (double yaw : {0., .9, -2.4}) {
        shadow::Weight w;
        const auto rest = cat()->at(SCIdle, 0);
        const auto lead = [&] {
            auto p = rest;
            w.apply(p, yaw);
            return (rest.head.y - p.head.y) * 34.94; // forward is down the y axis
        };
        double late = 0, early = 0;
        for (int i = 0; i < 480; i++) {
            w.move(1. / 120, shadow::facing(yaw) * (i < 240 ? 220. : 0.), 0, 1);
            late = min(late, lead());
            if (i == 239)
                EXPECT(abs(lead()) < .1);
            if (i >= 240)
                early = max(early, lead());
        }
        EXPECT(late < -3. && late > -12. && early > 3. && early < 12.);
        EXPECT(abs(lead()) < .1 && w.restlessness() < .1);
    }
}

// Nothing about him ever jumps, whatever he is asked to do and whenever.
static void smooth() {
    const auto &rig = cat()->rig;
    const vector<int> parts = {rig.pelvis,  rig.chest,   rig.head,    rig.hand[0],  rig.hand[1],
                               rig.foot[0], rig.foot[1], rig.tail[5], rig.tail[11], rig.ear[0]};
    double worst = 0, spun = 0;
    int where = 0;
    for (int seed = 1; seed <= 40; seed++) {
        Sim s(2, seed, 120);
        s.wait(.3);
        mt19937 rng(seed * 31);
        SCPoint to = s.in.pointer;
        Look was(s.ct);
        auto stood = s.out.anchor;
        int did = s.out.clip;
        for (int i = 0; i < 1500; i++) {
            const unsigned dice = rng() % 900;
            if (dice < 9)
                to = {200. + rng() % 1000, 200. + rng() % 600};
            else if (dice < 12)
                s.in.pressed = 1u << (rng() % 3);
            else if (dice < 14)
                s.in.scroll = double(int(rng() % 300)) - 150;
            else if (dice == 14)
                sc_request(s.ct, array<int, 5>{SCSpin, SCPurr, SCMeow, SCRoll, SCLoading}[rng() % 5]);
            else if (dice < 18 && seed % 2) // every other hand drags things about
                s.in.held ^= SCPrimary;
            // A hand's pace at most, so that whatever is quick here is his doing.
            const double dx = to.x - s.in.pointer.x, dy = to.y - s.in.pointer.y, far = hypot(dx, dy);
            if (far > .5) {
                const double go = min(far, 3.5);
                s.in.pointer.x += dx / far * go;
                s.in.pointer.y += dy / far * go;
            }
            s.step();
            const Look now(s.ct);
            for (int b : parts) {
                // Within his own body, so that running across the screen doesn't count.
                const auto inBody = [&](const Look &l) {
                    const auto &at = rig.rest[b].at;
                    const float *m = l.p.skin[b];
                    return V3{m[0] * at.x + m[1] * at.y + m[2] * at.z + m[3],
                              m[4] * at.x + m[5] * at.y + m[6] * at.z + m[7],
                              m[8] * at.x + m[9] * at.y + m[10] * at.z + m[11]};
                };
                const double moved = shadow::length(inBody(now) - inBody(was)) * 34.94;
                const double turned = abs(wrap(now.p.yaw - was.p.yaw)) * 40;
                if (moved > worst + turned) {
                    worst = moved;
                    where = s.out.clip;
                }
                // A whirl and a swat are meant to be this fast. Nothing else is. A paw he
                // leaves behind on the floor goes as fast as he does.
                const bool fall = falling(s.out.clip), quick = s.out.clip == SCRoll || s.out.clip == SCRight || s.out.clip == SCLeft || s.out.clip == SCBoth;
                const double gone = hypot(s.out.anchor.x - stood.x, (s.out.anchor.y - stood.y) / shadow::depth);
                EXPECT(moved < (fall ? 42. : quick ? 26. : 14.) + turned + gone * 1.1);
                // And whatever interrupts a roll, he never sinks into the floor. The tip
                // of his tail or an ear may brush it.
                EXPECT(inBody(now).z * 34.94 > (b == rig.tail[5] || b == rig.tail[11] || b == rig.ear[0] ? -8. : -.5));
            }
            spun = max(spun, abs(wrap(now.p.yaw - was.p.yaw)));
            // Out of a purr he catches up with a pointer that has long gone.
            EXPECT(distance(stood, s.out.anchor) < (did == SCPurr ? 120. : 60.));
            did = s.out.clip;
            stood = s.out.anchor;
            was = now;
        }
    }
    cout << "  no part of him moved more than " << worst << " pt in 1/120 s (" << sc_clip(where).key
         << "), and he never turned more than " << spun * 57.3 << " degrees" << endl;
    EXPECT(spun < 17. / 120 + .6); // and what the end of a performance hands over
}

// Turning has no steps in it. Follow a slow circle and every refresh turns him a bit.
static void turning() {
    for (double lap : {1.2, 3., 8.}) {
        Sim s(2, 5, 120);
        s.wait(.2);
        const auto c = s.in.pointer;
        double last = Look(s.ct).p.yaw, most = 0;
        int stuck = 0;
        for (int i = 1; i < 120 * 6; i++) {
            const double a = 2 * pi * i / (120 * lap);
            s.in.pointer = {c.x + 170 * sin(a), c.y + 90 * (1 - cos(a))};
            s.step();
            const double yaw = Look(s.ct).p.yaw, d = abs(wrap(yaw - last));
            if (i > 60) {
                most = max(most, d);
                stuck += d < 1e-5;
            }
            last = yaw;
        }
        // On average 360 degrees a lap. A step would be many times that in one go.
        EXPECT(most < 2 * pi / (120 * lap) * 4.5 + .004);
        EXPECT(stuck < 12);
    }
}

// The one in our window and the one on the desktop are the same cat.
static void handover() {
    for (int when : {10, 60, 130, 260, 700}) {
        Sim a(2, 9, 120), b(2, 4, 120);
        a.wait(.2);
        for (int i = 0; i < when; i++) {
            a.in.pointer.x += i < 90 ? 3 : 0;
            a.step();
        }
        const SCPoint shift{-431.5, 212.25};
        sc_take_over(b.ct, a.ct, shift);
        const Look x(a.ct), y(b.ct);
        EXPECT(distance({x.p.anchor.x + shift.x, x.p.anchor.y + shift.y}, y.p.anchor) < 1e-6);
        EXPECT(!memcmp(x.p.skin, y.p.skin, sizeof x.p.skin) && x.p.yaw == y.p.yaw);
        b.in = a.in;
        b.in.pointer = {a.in.pointer.x + shift.x, a.in.pointer.y + shift.y};
        b.in.screen = {-9000, -9000, 20000, 20000};
        b.out = a.out;
        b.history.clear();
        // From here on they do the same things.
        for (int i = 0; i < 60; i++) {
            a.in.pointer.x += 1;
            b.in.pointer.x += 1;
            a.in.screen = b.in.screen;
            a.step();
            b.step();
            EXPECT(a.out.clip == b.out.clip);
            EXPECT(distance({a.out.anchor.x + shift.x, a.out.anchor.y + shift.y}, b.out.anchor) < 1e-6);
        }
    }
    // Performances by name start from whatever he was doing, and never jump.
    Sim s(2, 9, 120);
    s.sweep({1000, 500}, .4);
    double now = s.in.now;
    V3 was = Look(s.ct).bone(cat()->rig.head) - V3{Look(s.ct).p.anchor.x, 0, Look(s.ct).p.anchor.y / shadow::depth};
    for (int id : {SCSit, SCLie, SCSleep, SCWake, SCIdle, SCPurr, SCSpin})
        for (int i = 0; i <= 90; i++) {
            const double t = min(1., i / 120. / sc_clip(id).seconds);
            const auto o = sc_act(s.ct, sc_defaults(), id, t, {600, 400}, -pi / 4, now += 1. / 120);
            EXPECT(o.clip == id && o.anchor.x == 600);
            const Look l(s.ct);
            const V3 head = l.bone(cat()->rig.head) - V3{l.p.anchor.x, 0, l.p.anchor.y / shadow::depth};
            if (id != SCSit || i > 0)
                EXPECT(shadow::length(head - was) < 9.);
            was = head;
        }
}

// Now and then he does something of his own accord. Never early on, never in the way, and
// never so often that it wears thin or keeps the Mac busy.
static void tricks() {
    map<int, int> done, antics;
    int rests = 0;
    double soonest = 1e9, longestGap = 0;
    for (int seed = 1; seed <= 12; seed++) {
        Sim s(2, seed, 60);
        double last = -1;
        // A hand that keeps stopping for six seconds or so, for six minutes.
        for (int k = 0; k < 40; k++) {
            s.sweep({700 + 200 * cos(k * 2.1), 450 + 120 * sin(k * 1.7)}, .5);
            const size_t before = s.history.size();
            s.wait(8.5);
            ++rests;
            for (size_t i = before; i < s.history.size(); i++) {
                const int c = s.history[i];
                if (c != SCGroom && c != SCStretch && (c < SCYawn || c > SCKnead))
                    continue;
                ++done[c];
                if (last < 0)
                    soonest = min(soonest, s.in.now);
                else
                    longestGap = max(longestGap, s.in.now - last);
                last = s.in.now;
            }
            // Whatever it was, he is a cursor again at once.
            s.in.pointer.x += 90;
            s.wait(.35);
            EXPECT(s.out.clip == SCWalk || s.out.clip == SCRun || s.out.clip == SCIdle);
            EXPECT(s.gap() < 4.);
        }
    }
    int all = 0;
    for (const auto &[c, n] : done)
        all += n;
    EXPECT(done.size() == 6 && soonest > 20);
    for (const auto &[c, n] : done)
        EXPECT(n > all / 14); // no favourites
    EXPECT(all > rests / 9 && all < rests / 3);
    // Woken in the middle of any of them, at any moment, he never jumps.
    double worst = 0;
    for (int clip = SCYawn; clip <= SCResettle; clip++)
        for (int part = 1; part < 12; part++) {
            Sim s(2, 5, 120);
            sc_tell(s.ct, {0, 0, 0, 0});
            const bool asleep = clip >= SCDream;
            if (asleep) {
                EXPECT(s.until(SCSleep, 12));
                s.wait(1.);
            } else {
                s.wait(1.7);
            }
            sc_request(s.ct, clip);
            s.wait(.05);
            EXPECT(s.out.clip == clip);
            s.wait(sc_clip(clip).seconds * part / 12.);
            EXPECT(s.out.clip == clip);
            for (int i = 0; i < 60; i++) {
                const Look a(s.ct);
                s.in.pointer.x += i < 20 ? 6 : 0;
                s.step();
                const Look b(s.ct);
                const V3 rootA{a.p.anchor.x, 0, a.p.anchor.y / shadow::depth}, rootB{b.p.anchor.x, 0, b.p.anchor.y / shadow::depth};
                for (int bone : {cat()->rig.head, cat()->rig.chest, cat()->rig.pelvis})
                    worst = max(worst, shadow::length((b.bone(bone) - rootB) - (a.bone(bone) - rootA)));
            }
            EXPECT(s.gap() < 6.);
        }
    // And left alone, he is asleep again after it, in the place where he was.
    for (int clip = SCYawn; clip <= SCResettle; clip++) {
        Sim s(2, 5, 60);
        sc_tell(s.ct, {0, 0, 0, 0});
        if (clip >= SCDream)
            EXPECT(s.until(SCSleep, 12));
        s.wait(1.7);
        const auto place = s.out.anchor;
        sc_request(s.ct, clip);
        s.wait(sc_clip(clip).seconds + 6.);
        EXPECT(s.out.clip == SCSleep && distance(place, s.out.anchor) < 1.);
    }
    // Asleep for an hour and a half: he stirs less and less.
    Sim night(2, 3, 60);
    double busy = 0;
    int stirred = 0, was = -1;
    while (night.in.now < 5400) {
        const double wait = night.out.breath > 0 ? .5 : night.out.nextTick;
        night.step(wait);
        if (night.out.clip >= SCDream && night.out.clip <= SCResettle) {
            busy += wait;
            if (night.out.clip != was)
                ++antics[night.out.clip], ++stirred;
        }
        was = night.out.clip;
        EXPECT(night.in.now < 5 || night.out.clip == SCSleep || (night.out.clip >= SCDream && night.out.clip <= SCResettle));
    }
    EXPECT(antics.size() == 3 && stirred > 6 && stirred < 24 && busy / 5400 < .02);
    cout << "  a trick in " << 100 * all / rests << "% of rests, the first after " << soonest << " s; stirs " << stirred
         << " times in 90 minutes of sleep, " << 100 * busy / 5400 << "% of the time; interrupted he moves at most "
         << worst << " pt in 1/120 s" << endl;
    EXPECT(worst < 12.);
}

// What goes on around him: a pointer that creeps, typing, music and the battery.
static void company() {
    // ---- Creeping. After a rest and a slow start he crouches, wiggles and pounces.
    int pounced = 0;
    double furthest = 0, longest = 0;
    for (int way = 0; way < 8; way++) {
        Sim s(2, 30 + way, 120);
        s.wait(55); // long enough for him to be in the mood
        s.in.pointer.x += 40;
        s.wait(2.2); // and awake
        const double t0 = s.in.now;
        s.landed.clear();
        bool stalked = false, leapt = false;
        for (int i = 0; i < 120 * 4; i++) {
            const double t = i / 120.;
            if (t < .9) {
                s.in.pointer.x += 55. / 120 * cos(way * pi / 4);
                s.in.pointer.y += 55. / 120 * sin(way * pi / 4);
            }
            s.step();
            stalked |= s.out.clip == SCStalk;
            if (s.out.clip == SCPounce && !leapt)
                leapt = true, longest = max(longest, s.in.now - t0);
            if (leapt)
                furthest = max(furthest, s.out.lift);
        }
        EXPECT(stalked == leapt);
        pounced += leapt;
        if (leapt)
            EXPECT(s.landed.size() == 1);
        EXPECT(s.gap() < 2.);
    }
    EXPECT(pounced == 8 && longest < 1.8 && furthest > 8.);
    // A real movement is never held up by it, however slowly the hand gets going.
    for (double far : {150., 400., 900.})
        for (double seconds : {.25, .5, .9}) {
            Sim s(2, 4, 120), calm(2, 4, 120);
            sc_tell(calm.ct, {0, 0, 0, 0});
            for (Sim *q : {&s, &calm}) {
                q->wait(55);
                q->in.pointer.x += 40;
                q->wait(1.4);
            }
            const SCPoint to{s.in.pointer.x + far, s.in.pointer.y + 60};
            const auto from = s.in.pointer;
            double held = 0;
            for (int i = 1; i <= int(seconds * 120); i++) {
                double u = i / (seconds * 120);
                u = u * u * u * (10 - 15 * u + 6 * u * u);
                for (Sim *q : {&s, &calm}) {
                    q->in.pointer = {from.x + (to.x - from.x) * u, from.y + (to.y - from.y) * u};
                    q->step();
                }
                held = max(held, distance(s.out.anchor, calm.out.anchor));
            }
            EXPECT(held < 1.);
        }
    // ---- Typing. A shortcut is nothing to him. A sentence is.
    uint32_t count = 0;
    const auto keys = [&](Sim &s, int n, double every) {
        for (int i = 0; i < n; i++) {
            sc_tell(s.ct, {1, 0, 0, ++count});
            s.wait(every);
        }
    };
    for (double rest : {1.2, 1.9, 3., 9.}) {
        Sim s(2, 8, 60);
        sc_tell(s.ct, {1, 0, 0, count += 5000}); // what was typed before he came is no concern of his
        s.wait(rest);
        keys(s, 1, .1);
        keys(s, 1, 1.2);
        EXPECT(s.out.clip != SCType);
        s.wait(3.);
        const size_t before = s.history.size();
        const double t0 = s.in.now;
        while (s.out.clip != SCType && s.in.now - t0 < 4)
            keys(s, 1, .13);
        EXPECT(s.out.clip == SCType && s.in.now - t0 < 1.3);
        keys(s, 8, .13);
        // Left, right, left, right, and each of them all the way up and down.
        double high[2] = {}, low[2] = {9, 9};
        int turns = 0, last = -1;
        for (int i = 0; i < 60; i++) {
            keys(s, i % 8 == 0, 0);
            s.step();
            const Look l(s.ct);
            EXPECT(l.p.desk > .9);
            for (int k = 0; k < 2; k++)
                high[k] = max(high[k], l.raised(k)), low[k] = min(low[k], l.raised(k));
            const int up = l.raised(0) > l.raised(1) + 6 ? 0 : l.raised(1) > l.raised(0) + 6 ? 1 : last;
            turns += up != last;
            last = up;
        }
        EXPECT(high[0] > 14 && high[1] > 14 && low[0] < 4 && low[1] < 4 && turns >= 5);
        EXPECT(s.gap() < 4. && abs(wrap(Look(s.ct).p.yaw + .24)) < .15);
        // He stops when you do, and sleeps in the end.
        s.wait(3.2);
        EXPECT(s.out.clip == SCSit && Look(s.ct).p.desk == 0);
        EXPECT(s.until(SCSleep, 60) || s.history.size() > before);
        // The mouse always comes first.
        keys(s, 14, .12);
        EXPECT(s.out.clip == SCType);
        s.in.pointer.x += 120;
        s.wait(.4);
        EXPECT(s.out.clip != SCType && s.gap() < 4.);
    }
    // ---- Music. He sits up to it, and the pictures of it can be played without him.
    Sim m(2, 8, 60);
    sc_tell(m.ct, {0, 1, 0, 0});
    m.wait(.1);
    EXPECT(m.until(SCGroove, 3));
    while (!(m.out.breath > 0) && m.in.now < 10)
        m.step();
    EXPECT(m.in.now < 5 && abs(m.out.breath - 1.16) < 1e-9 && m.out.beat < .05);
    double worst = 0;
    for (double ahead : {.31, 1.16, 4.4, 17.3}) {
        SCPortrait p, q;
        EXPECT(sc_foresee(m.ct, ahead, &p) && sc_foresee(m.ct, ahead + m.out.breath, &q));
        for (int i = 0; i < p.boneCount; i++)
            EXPECT(shadow::length(Look(p).bone(i) - Look(q).bone(i)) < .01);
        m.step(ahead);
        const Look live(m.ct);
        for (int i = 0; i < p.boneCount; i++)
            worst = max(worst, shadow::length(Look(p).bone(i) - live.bone(i)));
        EXPECT(live.p.markCount > 0 && live.p.markCount == p.markCount && live.p.marks[0].kind == SCMarkNote);
    }
    EXPECT(worst < .05);
    const double since = m.in.now;
    while (m.out.clip == SCGroove && m.in.now - since < 400)
        m.step(.5);
    EXPECT(m.in.now - since > 120 && m.in.now - since < 200); // then he has had enough
    EXPECT(m.until(SCSleep, 8));
    sc_tell(m.ct, {0, 0, 0, 0});
    m.wait(3);
    EXPECT(m.out.clip == SCSleep);
    sc_tell(m.ct, {0, 1, 0, 0}); // something new
    m.wait(1.);
    EXPECT(m.out.clip == SCGroove);
    sc_tell(m.ct, {0, 0, 0, 0});
    m.wait(.2);
    EXPECT(m.out.clip != SCGroove && m.until(SCSleep, 6));
    // The desktop supplies real sit and nap timers, even with tricks disabled.
    // A verified playback start gets a response without waiting out either timer.
    for (int rate : {30, 60, 120}) {
        for (int mode : {0, 1, 2}) {
            Sim day(mode, 9, rate);
            day.settings.idleDelay = 15;
            sc_nap_after(day.ct, 60);
            sc_tell(day.ct, {0, 0, 0, 0});
            day.wait(.5);
            sc_tell(day.ct, {0, 1, 0, 0});
            EXPECT(day.until(SCGroove, 1.4));
            day.wait(.45);
            EXPECT(day.out.clip == SCGroove);
            day.sweep({905, 450}, .24);
            EXPECT(day.out.clip != SCGroove);
            EXPECT(day.until(SCGroove, 2.0));
            sc_tell(day.ct, {0, 0, 0, 0});
            day.wait(.3);
            EXPECT(day.out.clip != SCGroove);
            EXPECT(day.until(SCSleep, 66));
            // A sleeping loop may be cached on the window server for half a second.
            day.step(.5);
            sc_tell(day.ct, {0, 1, 0, 0});
            day.step(.5);
            day.wait(2.);
            EXPECT(day.out.clip == SCGroove);
            // Even a long music session must eventually allow a scheduled nap.
            for (int i = 0; i < 150 && day.out.clip != SCSleep; ++i) day.step(.5);
            EXPECT(day.out.clip == SCSleep);
            sc_tell(day.ct, {0, 0, 0, 0});
            day.wait(.5);
            sc_tell(day.ct, {0, 1, 0, 0});
            day.wait(.75);
            EXPECT(day.out.clip == SCGroove);
        }
    }
    // Explicit timing keeps a real beat alive past the default nap deadline.
    Sim pulse(2, 8, 60);
    pulse.settings.idleDelay = 15;
    sc_nap_after(pulse.ct, 25);
    sc_tell(pulse.ct, {0, 2, 0, 0});
    EXPECT(pulse.until(SCGroove, 1.4));
    for (int i = 0; i < 420; ++i) pulse.step(.5);
    EXPECT(pulse.out.clip == SCGroove);
    sc_tell(pulse.ct, {0, 0, 0, 0});
    EXPECT(pulse.until(SCSleep, 6.));
    // ---- The charger, and a battery that runs low.
    for (double rest : {.6, 1.9, 9.}) {
        Sim s(2, 8, 60);
        sc_tell(s.ct, {0, 0, 0, 0});
        s.wait(rest);
        sc_request(s.ct, SCPerk);
        double up = 0;
        bool sparks = false;
        for (int i = 0; i < 90; i++) {
            s.step();
            const Look l(s.ct);
            up = max(up, min(l.raised(0), l.raised(2)));
            for (int k = 0; k < l.p.markCount; k++)
                sparks |= l.p.marks[k].kind == SCMarkBolt;
        }
        EXPECT(up > 15 && sparks);
        EXPECT(s.gap() < 3.);
        s.wait(8.);
        EXPECT(s.out.clip == SCSleep);
    }
    Sim t(2, 8, 60);
    sc_tell(t.ct, {1, 0, 1, 0});
    t.wait(.2);
    sc_request(t.ct, SCYawn);
    bool warned = false;
    for (int i = 0; i < 140; i++) {
        t.step();
        const Look l(t.ct);
        for (int k = 0; k < l.p.markCount; k++)
            warned |= l.p.marks[k].kind == SCMarkBattery;
    }
    EXPECT(warned);
    cout << "  pounces on " << pounced << " of 8 creeping pointers within " << longest << " s, " << furthest
         << " pt off the floor" << endl;
}

// In our own room there are things he would rather have than the pointer.
static void toys() {
    const auto roomy = [](Sim &s) { s.in.screen = {0, 0, 900, 560}, s.in.pointer = {450, 300}, sc_reset(s.ct), s.wait(.4); };
    const auto away = [](const Sim &s, SCPoint p) {
        const Look l(s.ct);
        return hypot(l.p.anchor.x - p.x, l.p.anchor.y - p.y);
    };
    double fastest = 0;
    const auto run = [&](Sim &s, double seconds, const function<bool()> &until) {
        for (int i = 0; i < int(seconds * 120); i++) {
            const auto was = s.out.anchor;
            s.step();
            fastest = max(fastest, distance(was, s.out.anchor) * 120);
            if (until())
                return true;
        }
        return false;
    };
    // ---- A fish. He runs over, eats until it is gone, and comes back.
    for (SCPoint at : {SCPoint{140, 420}, SCPoint{760, 180}, SCPoint{470, 320}, SCPoint{450, 90}}) {
        Sim s(2, 6, 120);
        roomy(s);
        s.wait(1.4);
        sc_lure(s.ct, {SCLureFood, at, 0});
        EXPECT(run(s, 2.6, [&] { return s.out.clip == SCEat; }));
        s.wait(.5);
        const Look l(s.ct);
        const auto mouth = l.bone(cat()->rig.head) + V3{sin(l.p.yaw), 0, cos(l.p.yaw)} * (.60 * l.p.span);
        EXPECT(hypot(mouth.x - at.x, mouth.z - at.y / shadow::depth) < 13.);
        // A twitch of the mouse won't get him away from it.
        s.in.pointer.x += 12;
        s.wait(1.2);
        EXPECT(s.out.clip == SCEat);
        sc_lure(s.ct, {});
        s.wait(.3);
        EXPECT(s.out.clip == SCYum);
        EXPECT(run(s, 2.6, [&] { return s.gap() < 2.; }));
        s.wait(5.);
        EXPECT(s.out.clip == SCSleep && s.gap() < 1.);
    }
    // ---- Something that runs. He creeps up on it and pounces, wherever it goes next.
    Sim p(2, 6, 120);
    roomy(p);
    SCPoint prey{200, 200};
    int caught = 0, crept = 0, was = -1;
    double miss = 0;
    mt19937 rng(4);
    for (int i = 0; i < 120 * 40; i++) {
        sc_lure(p.ct, {SCLurePrey, prey, 0});
        const auto last = p.out.anchor;
        p.step();
        fastest = max(fastest, distance(last, p.out.anchor) * 120);
        crept += p.out.clip == SCStalk && was != SCStalk;
        was = p.out.clip;
        if (p.out.rings[0].age == 0) {
            ++caught;
            miss = max(miss, distance(p.out.rings[0].at, prey));
            prey = {100. + rng() % 700, 120. + rng() % 380};
        }
    }
    EXPECT(caught >= 10 && crept >= caught && miss < .01);
    // The mouse moves, and he is back.
    for (int i = 0; i < 120; i++) {
        p.in.pointer.x += .8;
        p.step();
    }
    EXPECT(p.gap() < 8.);
    // ---- Something with wings. He watches from below, leaps now and then, and never far.
    Sim w(2, 6, 120);
    roomy(w);
    int leaps = 0;
    double strayed = 0;
    was = -1;
    for (int i = 0; i < 120 * 20; i++) {
        const double t = i / 120.;
        const SCPoint fly{450 + 210 * sin(t * .5), 330 + 70 * sin(t * .83)};
        sc_lure(w.ct, {SCLureWings, fly, 62});
        w.step();
        leaps += w.out.clip == SCLeap && was != SCLeap;
        was = w.out.clip;
        if (t > 3)
            strayed = max(strayed, away(w, fly));
    }
    EXPECT(leaps >= 4 && leaps < 16 && strayed < 150);
    // ---- A box. In he goes, has a look round, and falls asleep in it.
    Sim b(2, 6, 120);
    roomy(b);
    const SCPoint box{220, 380};
    sc_lure(b.ct, {SCLureBox, box, 0});
    EXPECT(run(b, 5, [&] { return b.out.clip == SCPeek; }));
    EXPECT(b.out.boxed && away(b, box) < 14.);
    b.wait(14.5);
    EXPECT(b.out.clip == SCSleep && b.out.boxed && away(b, box) < 14.);
    // Out again as soon as he is wanted, over the edge and not through it.
    b.in.pointer = {500, 300};
    b.step();
    EXPECT(b.out.clip == SCLeap);
    double high = 0;
    bool out = false;
    for (int i = 0; i < 100; i++) {
        b.step();
        out |= !b.out.boxed;
        high = max(high, min(Look(b.ct).raised(0), Look(b.ct).raised(2)));
    }
    EXPECT(out && high > 34 && b.gap() < 3.);
    // A click gets him out as well, and so does taking the box away.
    b.wait(4.);
    EXPECT(b.out.boxed);
    b.in.pressed = 1;
    b.in.held = 1;
    b.step();
    b.in.held = 0;
    b.wait(1.);
    EXPECT(!b.out.boxed && b.gap() < 3.);
    b.wait(4.);
    EXPECT(b.out.boxed);
    b.wait(1.);
    sc_lure(b.ct, {});
    b.wait(1.2);
    EXPECT(!b.out.boxed && b.gap() < 3.);
    // ---- Whatever happens in there, he never flies.
    cout << "  caught " << caught << " in 40 s, leapt " << leaps << " times at a butterfly in 20 s, never faster than "
         << fastest << " pt/s" << endl;
    EXPECT(fastest < 2600.);
}

// Asleep he is drawn ahead and played without being asked again. What is played has to be
// what he would have done, and he has to wake from the very breath that is showing.
/// What he can be up to when something else comes along.
static const vector<pair<string, function<void(Sim &)>>> moods = {
    {"standing", [](Sim &s) { s.wait(.6); }},
    {"sitting", [](Sim &s) { s.wait(1.9); }},
    {"lying down", [](Sim &s) { s.wait(3.); }},
    {"asleep", [](Sim &s) { s.wait(9.); }},
    {"running", [](Sim &s) { s.reach({1500, 640}, .5); }},
    {"purring", [](Sim &s) { sc_request(s.ct, SCPurr); s.wait(.8); }},
    {"falling", [](Sim &s) { sc_request(s.ct, SCSpin); s.wait(1.1); }},
    {"rolling", [](Sim &s) { for (int i = 0; i < 20; i++) s.in.scroll = 40, s.step(); }},
    {"striking", [](Sim &s) { s.wait(.4); s.press(SCPrimary); s.press(SCSecondary); s.wait(.1); }},
    {"yawning", [](Sim &s) { s.wait(.6); sc_request(s.ct, SCYawn); s.wait(1.); }},
    {"grooving", [](Sim &s) { sc_tell(s.ct, {1, 1, 0, 0}); s.wait(4.); }},
    {"dashing", [](Sim &s) { s.wait(.6); s.in.pointer = {1400, 300}; s.wait(.1); }},
    {"small, on a menu", [](Sim &s) { s.settings.size = 62; s.wait(.7); }},
};

/// The balloon, asked for by name. It comes before whatever he is doing of his own accord.
static void balloon() {
    auto all = moods;
    uint32_t keys = 0;
    all.push_back({"typing", [&](Sim &s) { for (int i = 0; i < 34; i++) sc_tell(s.ct, {1, 0, 0, ++keys}), s.wait(.12); }});
    all.push_back({"loading", [](Sim &s) { sc_request(s.ct, SCLoading); s.wait(2.); }});
    all.push_back({"tumbling", [](Sim &s) { s.wait(.6); sc_request(s.ct, SCRoll); s.wait(.5); }});
    all.push_back({"puffed up", [](Sim &s) { s.wait(.6); sc_request(s.ct, SCPuff); s.wait(.9); }});
    set<int> interrupted;
    double latest = 0;
    for (const auto &[name, prepare] : all)
        for (int hz : {30, 60, 120}) {
            Sim s(2, 6, hz);
            prepare(s);
            interrupted.insert(s.out.clip);
            sc_pop(s.ct);
            // For a moment nothing is left of him but stars. Then he is back, and as large as ever.
            double gone = -1;
            for (int i = 0; i < 2.4 * hz; i++) {
                s.step();
                if (gone < 0 && abs(Look(s.ct).p.skin[0][0]) < .01)
                    gone = double(i + 1) / hz;
            }
            EXPECT((gone > 0) == (name != "falling"));
            EXPECT(Look(s.ct).p.skin[0][0] > .8 && s.gap() < 40.);
            latest = max(latest, gone);
        }
    cout << "  gone within " << latest << " s, whatever he was doing" << endl;
    EXPECT(latest < 1.2);
    for (int c : {SCSit, SCSleep, SCRun, SCPurr, SCRoll, SCYawn, SCGroove, SCType, SCLoading, SCPuff})
        EXPECT(interrupted.count(c));
}

/// Another app has the pointer. He runs off, or watches from elsewhere, and comes back.
static void errands() {
    const auto leave = [](SCPoint at) { return SCErrand{SCErrandLeave, at, {}, {}, 0}; };
    double slowest = 0;
    for (const auto &[name, prepare] : moods)
        for (int hz : {30, 60, 120})
            for (int way : {-1, 1}) {
                Sim s(2, 5, hz), twin(2, 5, hz);
                prepare(s), prepare(twin);
                const SCPoint to{way < 0 ? -280. : 2200., s.out.anchor.y};
                sc_send(s.ct, leave(to)), sc_send(twin.ct, leave(to));
                const auto from = s.out.anchor;
                double at = -1, back = 0, step = 0, most = from.x * way;
                for (int i = 0; i < 2.4 * hz; i++) {
                    // Whatever the mouse does is none of his business.
                    s.in.pointer = {700 + 300 * sin(i * .3), 450 + 200 * cos(i * .2)};
                    s.in.held = i % 7 == 0, s.in.pressed = i % 11 == 0 ? 2 : 0, s.in.scroll = i % 13 == 0 ? 90 : 0;
                    const auto was = s.out.anchor;
                    s.step(), twin.step();
                    EXPECT(distance(s.out.anchor, twin.out.anchor) < 1e-9 && s.out.clip == twin.out.clip);
                    EXPECT(s.out.marker == 0 || i < .4 * hz);
                    step = max(step, distance(was, s.out.anchor) * hz);
                    most = max(most, s.out.anchor.x * way);
                    back = max(back, most - s.out.anchor.x * way);
                    if (at < 0 && (way < 0 ? s.out.anchor.x < -120 : s.out.anchor.x > 2040))
                        at = double(i + 1) / hz;
                }
                EXPECT(at > 0 && at < 1.75);
                EXPECT(back < 42. && step < 3600.);
                EXPECT(s.saw(SCRun));
                EXPECT(distance(s.out.hotspot, s.in.pointer) < 1e-9);
                slowest = max(slowest, at);
                // Called back, he runs up to the pointer, and all is as before.
                s.in.held = s.in.pressed = 0, s.in.pointer = {900, 500}, s.in.scroll = 0;
                sc_send(s.ct, {});
                double home = -1;
                for (int i = 0; i < 1.6 * hz; i++) {
                    s.step();
                    if (home < 0 && s.gap() < 14.)
                        home = double(i + 1) / hz;
                }
                EXPECT(home > 0 && home < .95);
                s.landed.clear();
                s.press(SCPrimary);
                s.wait(.4);
                EXPECT(s.landed.size() == 1 && s.gap() < 3.);
            }
    // He comes in from outside, and is never simply there. The edge doesn't hold him.
    for (int hz : {60, 120})
        for (SCPoint to : {SCPoint{60, 300}, SCPoint{500, 200}, SCPoint{860, 520}}) {
            Sim s(2, 8, hz);
            s.wait(1.);
            sc_reset(s.ct);
            s.in.screen = {0, 0, 900, 560};
            s.in.pointer = to;
            const SCPoint door{to.x < 450 ? -190. : 1090., to.y};
            sc_enter(s.ct, door);
            s.step();
            EXPECT(distance(s.out.anchor, door) < 110. && (s.out.anchor.x < -60 || s.out.anchor.x > 960));
            double there = -1, step = 0;
            for (int i = 0; i < 1.4 * hz; i++) {
                const auto was = s.out.anchor;
                s.step();
                step = max(step, distance(was, s.out.anchor) * hz);
                if (there < 0 && s.gap() < 16.)
                    there = double(i + 1) / hz;
            }
            EXPECT(there > 0 && there < .8 && step < 6200.);
            s.wait(.6);
            EXPECT(s.gap() < 90. && s.out.anchor.x > 0 && s.out.anchor.x < 900); // at an edge he keeps inside
        }
    // ---- Watching. Wherever the game is, he sits down on his spot and turns to it.
    const SCPoint spot{700, 450};
    const auto watch = [&](double angle, uint32_t pressed = 0) {
        const SCPoint look{spot.x + 1100 * sin(angle), spot.y - 80 + 800 * cos(angle)};
        return SCErrand{SCErrandWatch, spot, look, look, pressed};
    };
    for (int k = 0; k < 16; k++) {
        Sim s(2, 20 + k, 60);
        s.wait(.8);
        s.in.pointer = {2100, 300};
        s.wait(.8);
        const double angle = k * pi / 8;
        sc_send(s.ct, watch(angle));
        s.in.pointer = {2300, 340};
        s.wait(3.2);
        const Look l(s.ct);
        EXPECT(s.out.clip == SCSit && distance(s.out.paws, spot) < 4.);
        const double side = sin(angle), front = cos(l.p.yaw);
        if (abs(side) > .5)
            EXPECT(sin(l.p.yaw) * side > .1); // toward it
        if (abs(abs(wrap(angle)) - pi / 2) < .3)
            EXPECT(front > .5); // and his face to be seen
        if (cos(angle) < -.9)
            EXPECT(front < -.4); // or his back, when it is above
    }
    // A long evening. He keeps to his spot, and finds things to do.
    for (int busy : {0, 1})
        for (int seed = 1; seed <= 3; seed++) {
            Sim s(2, seed, 60);
            s.in.pointer = {1900, 300};
            s.wait(1.);
            uint32_t pressed = 0, typed = 0;
            double strayed = 0, typing = 0, longest = 0, asleep = 0, step = 0;
            s.forget();
            for (int i = 0; i < 60 * 60 * 14; i++) {
                if (busy && i % 11 == 0)
                    ++pressed, ++typed;
                sc_tell(s.ct, {1, 0, 0, typed});
                sc_send(s.ct, watch(pi / 2, pressed));
                const auto was = s.out.anchor;
                s.step();
                if (i > 180)
                    strayed = max(strayed, distance(s.out.anchor, spot)), step = max(step, distance(was, s.out.anchor));
                typing = s.out.clip == SCType ? typing + 1 / 60. : 0;
                longest = max(longest, typing);
                asleep += s.out.clip == SCSleep ? 1 / 60. : 0;
            }
            EXPECT(strayed < 66. && step < 16.);
            int tricks = 0;
            for (int c : {SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch})
                tricks += s.saw(c);
            EXPECT(tricks >= 5);
            EXPECT(busy ? asleep < 60 * 2. : asleep > 60 * 3. && asleep < 60 * 9.);
            EXPECT(s.saw(SCPerk) == bool(busy) && s.saw(SCType) == bool(busy));
            EXPECT((s.saw(SCLeft) || s.saw(SCRight)) == bool(busy));
            EXPECT(longest < 18.);
            if (seed == 1)
                cout << "  " << (busy ? "busy" : "calm") << ": " << tricks << " tricks, " << asleep / 60
                     << " min asleep of 14" << endl;
            // It is over. Even asleep he is there in a moment.
            sc_send(s.ct, {});
            s.wait(1.15);
            EXPECT(s.gap() < 14.);
        }
    // Without tricks he only watches. He still falls asleep.
    {
        Sim s(2, 3, 60);
        s.wait(1.);
        for (int i = 0; i < 60 * 60 * 6; i++) {
            sc_tell(s.ct, {0, 0, 0, 0});
            sc_send(s.ct, watch(pi / 2));
            s.step();
        }
        for (int c = SCYawn; c <= SCPeek; c++)
            EXPECT(!s.saw(c));
        EXPECT(s.saw(SCSleep));
    }
    // An arrow that comes over is hunted, and then he goes back to his place.
    {
        int caught = 0;
        for (int seed = 1; seed <= 6; seed++) {
            Sim s(2, seed, 120);
            s.wait(1.);
            for (int i = 0; i < 120 * 3; i++)
                sc_send(s.ct, watch(pi / 2)), s.step();
            s.landed.clear(), s.forget();
            for (int i = 0; i < 120 * 4; i++) {
                sc_send(s.ct, watch(pi / 2));
                sc_lure(s.ct, {SCLurePrey, {spot.x - 170 + 4 * sin(i * .02), spot.y + 20}, 0});
                s.step();
            }
            caught += s.saw(SCPounce);
            sc_lure(s.ct, {});
            for (int i = 0; i < 120 * 4; i++)
                sc_send(s.ct, watch(pi / 2)), s.step();
            EXPECT(distance(s.out.paws, spot) < 6. && s.out.clip == SCSit);
        }
        EXPECT(caught == 6);
    }
    // From one display to the other and back, with only the edges of one of them known.
    for (int hz : {60, 120}) {
        Sim s(2, 4, hz);
        s.in.screen = {900, 0, 900, 700}, s.in.pointer = {1450, 300};
        sc_reset(s.ct);
        s.wait(2.4);
        double step = 0;
        const auto go = [&](double seconds) {
            for (int i = 0; i < seconds * hz; i++) {
                const auto was = s.out.anchor;
                s.step();
                step = max(step, distance(was, s.out.anchor) * hz);
            }
        };
        s.in.screen = {0, 0, 900, 700};
        sc_send(s.ct, {SCErrandWatch, {833, 660}, {1350, 350}, {1350, 350}, 0});
        go(3.);
        EXPECT(step < 2600. && distance(s.out.paws, {833, 660}) < 3.);
        s.in.screen = {900, 0, 900, 700}, step = 0;
        sc_send(s.ct, {});
        go(2.);
        EXPECT(step < 5200. && s.gap() < 3.);
    }
    // Sent on to another display, he goes there.
    {
        Sim s(2, 4, 120);
        s.wait(1.);
        sc_send(s.ct, watch(pi / 2)), s.wait(4.);
        sc_send(s.ct, {SCErrandWatch, {2600, 900}, {1500, 500}, {1500, 500}, 0}), s.wait(4.);
        EXPECT(distance(s.out.paws, {2600, 900}) < 4. && s.out.clip == SCSit && sin(Look(s.ct).p.yaw) < 0);
    }
    // Nonsense is refused, and starting over ends any errand.
    {
        Sim s;
        s.wait(.5);
        sc_send(s.ct, {SCErrandLeave, {NAN, 0}, {}, {}, 0});
        sc_send(s.ct, {9, {}, {}, {}, 0});
        s.wait(.5);
        EXPECT(s.gap() < 3.);
        sc_send(s.ct, leave({-900, 450}));
        s.wait(.3);
        sc_reset(s.ct);
        s.wait(.5);
        EXPECT(s.gap() < 3.);
    }
    cout << "  off the screen after " << slowest << " s at most" << endl;
}
/// Large on a page of ours, he keeps his place and has an eye on the pointer in front of him.
static void onShow() {
    const auto eyes = [](const Sim &s) {
        const Look l(s.ct);
        const auto a = l.bone(cat()->rig.eye[0]), b = l.bone(cat()->rig.eye[1]), h = l.bone(cat()->rig.head);
        return V3{(a.x + b.x) / 2 - h.x, (a.y + b.y) / 2 - h.y, (a.z + b.z) / 2 - h.z};
    };
    for (double scale : {1., 3.5, 14.}) {
        Sim s(2, 6, 60);
        s.in.scale = scale;
        sc_show(s.ct, 1, {700, 300});
        s.wait(2.);
        const auto look = [&](double x, double y) {
            sc_show(s.ct, 1, {700 + x * scale, 450 + y * scale});
            s.wait(.8);
            return eyes(s);
        };
        const V3 left = look(-500, -60), right = look(500, -60), up = look(0, -420), down = look(0, 200);
        EXPECT(right.x - left.x > 12 * scale);
        EXPECT(up.y - down.y > 3 * scale);
    }
    set<int> done;
    for (int seed = 1; seed <= 3; seed++) {
        Sim s(2, seed, 60);
        sc_show(s.ct, 1, {600, 300});
        s.wait(1.);
        double away = 0, sat = 0, longest = 0;
        for (int i = 0; i < 60 * 60 * 6; i++) {
            sc_show(s.ct, 1, {600 + 300 * sin(i * .01), 300});
            s.step();
            away = max(away, distance(s.out.anchor, s.in.pointer));
            sat = s.out.clip == SCSit || s.out.clip == SCLie || s.out.clip == SCSleep ? sat + 1 / 60. : 0;
            longest = max(longest, sat);
        }
        EXPECT(away < 60. && longest < 2.5);
        for (int c : {SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch, SCListen})
            if (s.saw(c))
                done.insert(c);
        // A click, and he puts a paw down. Paused, he sleeps, and wakes when it goes on.
        s.landed.clear();
        s.wait(3.);
        s.press(SCPrimary), s.wait(.5);
        EXPECT(s.landed.size() == 1);
        sc_show(s.ct, 0, {600, 300});
        s.settings.idleDelay = 1;
        sc_request(s.ct, SCSleep);
        s.wait(3.);
        EXPECT(s.out.clip == SCSleep);
        s.wait(40.);
        EXPECT(s.out.clip == SCSleep || s.out.clip == SCDream || s.out.clip == SCBelly || s.out.clip == SCResettle);
        sc_show(s.ct, 1, {600, 300});
        sc_request(s.ct, SCPerk);
        s.wait(.5);
        EXPECT(s.out.clip == SCPerk);
        s.wait(4.);
        EXPECT(s.out.clip == SCIdle);
    }
    EXPECT(done.size() == 7);
    // Both paws and a nap can be asked for in his room as well.
    Sim s;
    s.wait(.8);
    s.landed.clear();
    sc_request(s.ct, SCBoth);
    s.wait(.6);
    EXPECT(s.landed.size() == 1);
    sc_request(s.ct, SCSleep);
    s.wait(2.6);
    EXPECT(s.out.clip == SCSleep);
    s.reach({1000, 450}, .3);
    s.wait(.5);
    EXPECT(s.gap() < 3.);
}
/// Six ways to fall. Each comes up before any comes again, and all are over in good time.
static void tumbles() {
    Sim s(2, 12, 120);
    vector<int> order;
    for (int i = 0; i < 18; i++) {
        s.wait(2.6);
        s.forget();
        s.shake(120, 4.6, .9);
        EXPECT(falling(s.out.clip));
        order.push_back(s.out.clip);
        const double t0 = s.in.now;
        while (falling(s.out.clip) && s.in.now < t0 + 5)
            s.step();
        EXPECT(s.in.now - t0 < 4.0);
        EXPECT(count_if(s.history.begin(), s.history.end(), falling) == 1);
    }
    for (size_t i = 1; i < order.size(); i++)
        EXPECT(order[i] != order[i - 1]);
    EXPECT(set<int>(order.begin(), order.begin() + 6).size() == 6);
    map<int, int> times;
    for (int c : order)
        times[c]++;
    for (int c : falls)
        EXPECT(times[c] >= 2);
    // Any of them can be asked for by name, and "spin" is a surprise.
    set<int> surprises;
    for (int seed = 1; seed < 20; seed++) {
        Sim q(2, seed, 60);
        q.wait(.8);
        sc_request(q.ct, SCSpin);
        q.wait(.3);
        surprises.insert(q.out.clip);
    }
    EXPECT(surprises.size() == 6);
    for (int id : falls)
        for (int hz : {60, 120}) {
            Sim q(2, 7, hz);
            q.wait(1.);
            if (id != SCSpin)
                sc_request(q.ct, id);
            else
                do {
                    while (falling(q.out.clip))
                        q.step();
                    q.wait(1.4);
                    sc_request(q.ct, id), q.wait(.1);
                } while (q.out.clip != id);
            q.step();
            EXPECT(q.out.clip == id);
            const auto spot = q.out.anchor;
            double lowest = 9, highest = 0, reach = 0, dust = 0, stars = 0, lines = 0;
            int marks = 0;
            while (q.out.clip == id) {
                q.step();
                const Look l(q.ct);
                EXPECT(distance(q.out.anchor, spot) < .01);
                // The middles of his bones, from his hip to the tip of his tail. On his side or his
                // back they are close to the floor. And he keeps inside his picture, or his tail
                // would be cut off: half of one is 2.38 wide.
                double under = 99;
                for (int i = 1; i <= cat()->rig.tail[shadow::tailJoints - 1]; i++) {
                    const auto b = l.bone(i);
                    under = min(under, b.y);
                    reach = max(reach, hypot(b.x - l.p.anchor.x, b.z - l.p.anchor.y / shadow::depth) / l.p.span);
                }
                lowest = min(lowest, under);
                highest = max(highest, under);
                marks = max(marks, l.p.markCount);
                bool here[SCMarkKindCount]{};
                for (int i = 0; i < l.p.markCount; i++)
                    here[l.p.marks[i].kind] = true;
                dust += here[SCMarkPuff], stars += here[SCMarkStar], lines += here[SCMarkStreak];
            }
            // Nothing of him goes into the floor, and only one of them leaves it for long.
            EXPECT(lowest > 1.5);
            EXPECT(reach < 2.24);
            EXPECT(id == SCCopter ? highest > 34. : highest < 20.);
            EXPECT(marks <= SCMarkLimit && dust / hz > .3 && stars / hz > .8 && lines / hz > .5);
            // Back on his feet, he faces the viewer and is ready for the next click.
            q.wait(.25);
            EXPECT(abs(wrap(Look(q.ct).p.yaw + pi / 4)) < .5);
            q.landed.clear();
            q.press(SCPrimary), q.wait(.4);
            EXPECT(q.landed.size() == 1);
        }
}
/// A hand on a trackpad of 125 by 77 millimetres, looked at 120 times a second.
struct Pad {
    SCFingers *f = sc_fingers_create();
    double now = 5;
    int next = 7;
    vector<SCFinger> down;
    uint64_t noise = 1;
    ~Pad() { sc_fingers_destroy(f); }
    SCGesture read() const { return sc_fingers_read(f); }
    double tremble() {
        noise = noise * 6364136223846793005u + 1442695040888963407u;
        return (double(noise >> 40) / double(1 << 24) - .5) * .12;
    }
    void frame() {
        now += 1 / 120.;
        auto seen = down;
        for (auto &p : seen)
            p.x += tremble(), p.y += tremble();
        reverse(seen.begin(), seen.end()); // in no particular order
        sc_fingers_frame(f, now, seen.data(), int(seen.size()));
    }
    void put(const vector<SCPoint> &at) { // one after the other, as fingers do
        for (const auto &p : at) {
            down.push_back({next++, p.x, p.y});
            frame();
        }
    }
    void lift() {
        while (!down.empty()) {
            down.pop_back();
            frame();
        }
    }
    void rest(double seconds) {
        for (int i = 0; i < seconds * 120; i++)
            frame();
    }
    /// Every finger to its own place, the way a hand moves. `each` runs after every report.
    void glide(const vector<SCPoint> &to, double seconds, const function<void(double)> &each = {}) {
        const auto from = down;
        const int n = max(1, int(lround(seconds * 120)));
        for (int i = 1; i <= n; i++) {
            double u = double(i) / n;
            u = u * u * (3 - 2 * u);
            for (size_t k = 0; k < down.size(); k++)
                down[k].x = from[k].x + (to[k].x - from[k].x) * u, down[k].y = from[k].y + (to[k].y - from[k].y) * u;
            frame();
            if (each)
                each(double(i) / n);
        }
    }
};
static vector<SCPoint> moved(vector<SCPoint> p, double x, double y) {
    for (auto &q : p)
        q = {q.x + x, q.y + y};
    return p;
}
/// Apart by a factor, and round their middle by an angle, clockwise.
static vector<SCPoint> opened(vector<SCPoint> p, double by, double turn = 0) {
    SCPoint m{};
    for (const auto &q : p)
        m = {m.x + q.x / p.size(), m.y + q.y / p.size()};
    for (auto &q : p) {
        const double x = (q.x - m.x) * by, y = (q.y - m.y) * by;
        q = {m.x + x * cos(turn) - y * sin(turn), m.y + x * sin(turn) + y * cos(turn)};
    }
    return p;
}
static const vector<SCPoint> two = {{58, 42}, {74, 34}}, three = {{44, 40}, {60, 34}, {77, 37}},
                             four = {{38, 44}, {53, 34}, {69, 33}, {84, 41}},
                             claw = {{46, 62}, {48, 34}, {62, 28}, {78, 33}};
static void fingers() {
    const auto play = [](const vector<SCPoint> &from, const vector<SCPoint> &to, double seconds, int kind) {
        Pad pad;
        pad.put(from);
        bool live = false;
        pad.glide(to, seconds, [&](double) { live |= pad.read().live != 0; });
        const auto held = pad.read();
        pad.lift();
        const auto after = pad.read();
        EXPECT(held.kind == kind && live == (kind != SCGestureNone));
        EXPECT(after.live == 0 && after.kind == kind && after.serial == (kind != SCGestureNone ? 1u : 0u));
        EXPECT(abs(after.zoom - held.zoom) < 1e-9 && abs(after.turn - held.turn) < 1e-9);
        return held;
    };
    for (double seconds : {.12, .3, 1.1}) {
        // The two ways to pinch, as far as people do.
        EXPECT(abs(play(two, opened(two, 2.4, -.2), seconds, SCGesturePinch).zoom - log(2.4)) < .05);
        EXPECT(abs(play(opened(two, 2.6), opened(two, .9), seconds, SCGesturePinch).zoom - log(.9 / 2.6)) < .05);
        // A little of it already counts.
        play(two, opened(two, 1.4), seconds, SCGesturePinch);
        for (double turn : {.5, 1.2, -1., 2.4}) { // round, and not straight across
            Pad pad;
            pad.put(opened(two, 1.8));
            for (int i = 1; i <= 6; i++)
                pad.glide(opened(two, 1.8 - .01 * i, turn * i / 6), seconds / 6);
            const auto g = pad.read();
            EXPECT(g.live && g.kind == SCGestureTwist && g.serial == 1 && abs(g.turn - turn) < .06 && g.zoom == 0);
        }
        // Up, down and across the page belongs to the system, even with a hand that isn't steady.
        for (SCPoint by : {SCPoint{0, 34}, SCPoint{0, -40}, SCPoint{45, 2}, SCPoint{-20, 16}})
            play(two, moved(opened(two, 1.12, .1), by.x, by.y), seconds, SCGestureNone);
        for (const auto &hand : {three, four}) {
            EXPECT(abs(play(hand, moved(opened(hand, 1.05), -38, 3), seconds, SCGestureSwipe).slide.x + 38) < .5);
            const auto up = play(hand, moved(hand, 4, -26), seconds, SCGestureSwipe);
            EXPECT(abs(up.slide.y + 26) < .5 && up.slide.x == 0);
            EXPECT(play(hand, moved(hand, 1, 22), seconds, SCGestureSwipe).slide.y > 21);
        }
        EXPECT(abs(play(claw, opened(claw, .45), seconds, SCGestureGather).zoom - log(.45)) < .05);
        EXPECT(play(opened(claw, .5), moved(opened(claw, 1.15), 2, 3), seconds, SCGestureGather).zoom > .7);
        // A thumb that rests at the edge, while two others scroll.
        const vector<SCPoint> lazy = {{60, 73}, two[0], two[1]}, on = {{60, 73}, {58, 12}, {74, 4}};
        play(lazy, on, seconds, SCGestureNone);
        // One finger points, five just lie there.
        play({{50, 40}}, {{90, 20}}, seconds, SCGestureNone);
        const vector<SCPoint> five = {{38, 44}, {53, 34}, {69, 33}, {84, 41}, {40, 66}};
        play(five, five, 1.2, SCGestureNone);
    }
    {
        // What the system scrolls with is no pinch, until the hand comes back.
        Pad pad;
        pad.put(two);
        sc_fingers_scrolled(pad.f);
        pad.glide(opened(two, 2.), .3);
        EXPECT(pad.read().kind == SCGestureNone);
        pad.lift(), pad.rest(.2);
        pad.put(two), pad.glide(opened(two, 2.), .3);
        EXPECT(pad.read().kind == SCGesturePinch && pad.read().serial == 1);
        // It has begun, so nothing can take it back.
        sc_fingers_scrolled(pad.f);
        pad.glide(opened(two, 2.4), .1);
        EXPECT(pad.read().live && pad.read().zoom > .8);
        // One finger stays, and the other comes back for more.
        pad.down.pop_back(), pad.frame();
        EXPECT(!pad.read().live);
        pad.rest(.05), pad.put({{80, 30}});
        const double far = hypot(pad.down[0].x - pad.down[1].x, pad.down[0].y - pad.down[1].y);
        pad.glide({{pad.down[0].x, pad.down[0].y}, {80 + 1.2 * far, 30}}, .3);
        EXPECT(pad.read().live && pad.read().serial == 2);
    }
    {
        // After a swipe two fingers may stay a little longer. That is nothing.
        Pad pad;
        pad.put(three), pad.glide(moved(three, 30, 0), .2);
        EXPECT(pad.read().serial == 1 && pad.read().live);
        pad.down.pop_back(), pad.frame();
        EXPECT(!pad.read().live);
        const vector<SCPoint> left = {{pad.down[0].x, pad.down[0].y}, {pad.down[1].x, pad.down[1].y}};
        pad.glide(opened(left, 1.9), .2);
        EXPECT(pad.read().serial == 1 && !pad.read().live);
    }
    const auto tap = [](Pad &pad, const vector<SCPoint> &at, double seconds = .06) {
        pad.put(at), pad.rest(seconds), pad.lift();
    };
    {
        Pad pad;
        tap(pad, two);
        EXPECT(pad.read().kind == SCGestureNone);
        pad.rest(.12), tap(pad, two);
        EXPECT(pad.read().kind == SCGestureDoubleTap && pad.read().serial == 1 && !pad.read().live);
        // Three in a row are not two pairs.
        pad.rest(.12), tap(pad, two);
        EXPECT(pad.read().serial == 1);
        pad.rest(1.), tap(pad, two), pad.rest(.7), tap(pad, two);
        EXPECT(pad.read().serial == 1);
        pad.rest(1.), tap(pad, three);
        EXPECT(pad.read().kind == SCGestureTripleTap && pad.read().serial == 2);
        pad.rest(1.), tap(pad, three, .5); // that is only resting them
        pad.rest(1.), tap(pad, {{50, 40}}), pad.rest(.1), tap(pad, {{50, 40}});
        pad.rest(1.), tap(pad, four);
        EXPECT(pad.read().serial == 2);
        pad.rest(1.), tap(pad, two), pad.rest(.1), pad.put(two), pad.glide(moved(two, 0, 20), .15), pad.lift();
        EXPECT(pad.read().serial == 2);
    }
    {
        // Nonsense, and a pad that falls silent.
        Pad pad;
        pad.put(two), pad.glide(opened(two, 2.), .3);
        EXPECT(pad.read().live);
        sc_fingers_frame(pad.f, NAN, nullptr, 3);
        sc_fingers_frame(pad.f, pad.now - 3, nullptr, 0);
        sc_fingers_frame(nullptr, 1, nullptr, 0), sc_fingers_scrolled(nullptr);
        EXPECT(pad.read().live && sc_fingers_read(nullptr).kind == SCGestureNone);
        pad.now += 2, pad.frame();
        EXPECT(!pad.read().live);
        mt19937 any(5);
        const auto pick = [&](double lo, double hi) { return uniform_real_distribution<double>(lo, hi)(any); };
        for (int i = 0; i < 30000; i++) {
            if (pick(0, 1) < .05 && pad.down.size() < 14)
                pad.down.push_back({int(pick(0, 9)), pick(-5, 130), pick(-5, 80)});
            if (pick(0, 1) < .06 && !pad.down.empty())
                pad.down.erase(pad.down.begin() + int(pick(0, double(pad.down.size()) - .01)));
            for (auto &p : pad.down)
                p.x += pick(-3, 3), p.y += pick(-3, 3);
            if (pick(0, 1) < .02)
                sc_fingers_scrolled(pad.f);
            pad.frame();
            const auto g = pad.read();
            EXPECT(isfinite(g.zoom) && abs(g.zoom) < 6 && isfinite(g.turn) && isfinite(g.slide.x) && isfinite(g.slide.y));
            EXPECT(g.kind >= SCGestureNone && g.kind <= SCGestureTripleTap && !(g.live && pad.down.size() < 2));
        }
    }
}
/// He goes along with whatever the fingers do, and finds his feet again afterwards.
static void gestures() {
    // Fingers and cat together. The pad is looked at twice as often as he is.
    struct Both {
        Sim s;
        Pad pad;
        double lurch = 0, head = 0, biggest = 0, smallest = 9;
        const double tile = sc_tile_for_size(108);
        explicit Both(int hz = 60, int seed = 3) : s(2, seed, hz) {}
        void look() {
            const Look was(s.ct);
            s.touch = pad.read();
            s.touch.at += s.in.now - pad.now; // each has a clock of its own here
            s.step();
            const Look is(s.ct);
            const auto &rig = cat()->rig;
            for (int b : {rig.head, rig.pelvis, rig.chest})
                lurch = max(lurch, shadow::length(is.bone(b) - was.bone(b)) * s.hz / 60);
            biggest = max(biggest, s.out.tile / tile), smallest = min(smallest, s.out.tile / tile);
        }
        void glide(const vector<SCPoint> &to, double seconds) {
            double owed = 0;
            pad.glide(to, seconds, [&](double) {
                for (owed += s.hz / 120.; owed >= 1; owed -= 1)
                    look();
            });
        }
        void wait(double seconds) {
            for (int i = 0; i < seconds * s.hz; i++) {
                if (!pad.down.empty())
                    pad.frame(), pad.frame();
                look();
            }
        }
        void forget() { s.forget(), lurch = biggest = 0, smallest = 9; }
    };
    const double front = -pi / 4;
    for (int hz : {60, 120}) {
        const auto play = [&](const vector<SCPoint> &from, const vector<SCPoint> &to, double seconds, int clip) {
            Both b(hz);
            b.wait(.7);
            const double yaw = Look(b.s.ct).p.yaw;
            b.forget();
            b.pad.put(from);
            b.glide(to, seconds), b.wait(.25);
            EXPECT(b.s.out.clip == clip);
            // His paws stay where the click goes, however large he gets.
            const double held = b.s.out.phase;
            b.wait(.3);
            EXPECT(b.s.out.clip == clip && abs(b.s.out.phase - held) < .02);
            EXPECT(b.s.gap() < 14 && b.s.out.marker < .2);
            b.pad.lift();
            b.wait(2.6);
            EXPECT(b.s.out.clip == SCIdle || b.s.out.clip == SCSit || b.s.out.clip == SCWalk || b.s.out.clip == SCLie);
            EXPECT(abs(b.s.out.tile - b.tile) < 1e-6 && b.s.gap() < 3);
            EXPECT(b.lurch < 26);
            EXPECT(abs(wrap(Look(b.s.ct).p.yaw - front)) < .8 && abs(wrap(yaw - front)) < .8);
            // And he hears the next click.
            b.s.landed.clear();
            b.s.press(SCPrimary), b.wait(.4);
            EXPECT(b.s.landed.size() == 1);
            return make_pair(b.smallest, b.biggest);
        };
        const auto [a0, a1] = play(two, opened(two, 2.6), .35, SCPuff);
        EXPECT(a1 > 1.30 && a1 < 1.55);
        const auto [b0, b1] = play(opened(two, 2.6), two, .35, SCTiny);
        EXPECT(b0 < .68 && b0 > .45 && b1 < 1.25);
        const auto [c0, c1] = play(claw, opened(claw, .45), .35, SCHuddle);
        EXPECT(c0 > .7 && c1 < 1.1);
        const auto [d0, d1] = play(opened(claw, .5), opened(claw, 1.2), .35, SCStar);
        EXPECT(d0 > .85 && d1 < 1.25);
        const auto [e0, e1] = play(three, moved(three, 0, -30), .3, SCRear);
        const auto [f0, f1] = play(four, moved(four, 0, 30), .3, SCDuck);
        EXPECT(e0 > .9 && e1 < 1.1 && f0 > .95 && f1 < 1.05);
        for (const auto &[hand, taps, clip] : {tuple{two, 2, int(SCBoop)}, tuple{three, 1, int(SCWonder)}}) {
            Both b(hz);
            b.wait(.8), b.forget();
            for (int i = 0; i < taps; i++) {
                b.pad.put(hand), b.pad.rest(.05), b.pad.lift();
                b.wait(.1);
            }
            EXPECT(b.s.out.clip == clip);
            b.wait(2.6);
            EXPECT(count(b.s.history.begin(), b.s.history.end(), clip) == 1 && b.s.out.clip != clip);
            EXPECT((clip == SCBoop) == (b.biggest > 1.3) && abs(b.s.out.tile - b.tile) < 1e-6 && b.lurch < 26);
        }
    }
    {
        // The further the fingers go, the larger he is, there and back and through the middle.
        Both b;
        b.wait(.6);
        b.pad.put(opened(two, 1.6));
        double last = 0;
        for (double by : {1.9, 2.4, 3.2, 4.2}) {
            b.glide(opened(two, by), .2), b.wait(.15);
            EXPECT(b.s.out.clip == SCPuff && b.s.out.tile > last + 6);
            last = b.s.out.tile;
        }
        for (double by : {2.6, 2.0}) {
            b.glide(opened(two, by), .2), b.wait(.15);
            EXPECT(b.s.out.clip == SCPuff && b.s.out.tile < last - 6);
            last = b.s.out.tile;
        }
        b.glide(opened(two, .7), .3), b.wait(.15);
        EXPECT(b.s.out.clip == SCTiny && b.s.out.tile < .75 * b.tile && b.lurch < 14);
        // A hand that only shifts a little gets no big answer.
        Both c;
        c.wait(.6), c.pad.put(opened(two, 2.)), c.glide(opened(two, 2.25), .15), c.wait(.1), c.forget(), c.pad.lift();
        c.wait(.5);
        EXPECT(c.s.out.clip == SCIdle && c.smallest > .93);
    }
    // Fingers that turn have him turn, the same way round, on his own feet.
    for (double turn : {1.3, -1.1}) {
        Both b;
        b.wait(1.);
        const double from = Look(b.s.ct).p.yaw;
        b.forget();
        b.pad.put(opened(two, 2.));
        b.glide(opened(two, 2., turn), .45), b.wait(.25);
        const double went = wrap(Look(b.s.ct).p.yaw - from);
        EXPECT(abs(wrap(went + 1.5 * turn)) < .15);
        EXPECT(b.s.gap() < 8 && b.lurch < 12 && b.s.out.tile == b.tile);
        b.pad.lift();
        b.wait(.35);
        EXPECT(abs(wrap(Look(b.s.ct).p.yaw - from - went)) < .12); // for a moment he stays that way
        b.wait(2.4);
        EXPECT(abs(wrap(Look(b.s.ct).p.yaw - front)) < .7);
    }
    // The desktop slides away under him, and he runs to stay where he is.
    for (int way : {-1, 1})
        for (int hz : {60, 120}) {
            Both b(hz);
            b.wait(.8), b.forget();
            const auto spot = b.s.in.pointer;
            b.pad.put(three);
            b.glide(moved(three, way * 40, 0), .22);
            EXPECT(b.s.out.clip == SCRun);
            b.pad.lift();
            b.wait(.12);
            EXPECT(b.s.out.clip == SCRun && std::sin(Look(b.s.ct).p.yaw) * way < -.8);
            EXPECT(b.s.gap() < 10 && distance(b.s.in.pointer, spot) < 1e-9);
            // A paw that is down goes along with the floor, so it moves the way the fingers went.
            double along = 0, most = 0;
            for (int i = 0; i < .2 * hz; i++) {
                const Look was(b.s.ct);
                b.look();
                const Look is(b.s.ct);
                for (int k = 0; k < 4; k++)
                    if (was.raised(k) < 1.2 && is.raised(k) < 1.2) {
                        const double v = (is.paw(k).x - was.paw(k).x) * hz * way;
                        along += v > 0, most += 1;
                    }
            }
            EXPECT(most > 4 && along / most > .8);
            b.wait(1.1);
            EXPECT(b.s.out.clip == SCIdle && b.lurch < 16);
            b.wait(1.6);
            EXPECT(abs(wrap(Look(b.s.ct).p.yaw - front)) < .7 && b.s.gap() < 3);
        }
    {
        // Quick as a flash, and he still sees it. Once he is reset, that is an old story.
        Both b;
        b.wait(.6);
        b.pad.put(two), b.pad.glide(opened(two, 2.5), .3), b.pad.lift();
        b.wait(.2);
        EXPECT(b.s.out.clip == SCPuff || b.s.out.clip == SCIdle);
        sc_reset(b.s.ct), b.forget();
        b.wait(.5);
        EXPECT(!b.s.saw(SCPuff) && !b.s.saw(SCTiny));
        // Nor does he answer to what he missed, if nobody asked him for a while.
        b.pad.put(two), b.pad.glide(opened(two, 2.5), .3), b.pad.lift(), b.pad.rest(1.);
        b.wait(.4);
        EXPECT(!b.s.saw(SCPuff) && !b.s.saw(SCTiny));
        // Fast asleep, he wakes up for it.
        b.wait(9.);
        EXPECT(b.s.out.clip == SCSleep);
        b.pad.put(two), b.glide(opened(two, 2.5), .3);
        EXPECT(b.s.out.clip == SCPuff);
        b.pad.lift(), b.wait(2.6);
        // On his back he has other worries.
        b.forget();
        sc_request(b.s.ct, SCSpin), b.wait(1.);
        b.pad.put(three), b.glide(moved(three, 0, -30), .3), b.pad.lift();
        EXPECT(b.s.fell() && !b.s.saw(SCRear));
        b.wait(5.);
        // So he has while he is away.
        sc_send(b.s.ct, {SCErrandLeave, {-900, 450}, {}, {}, 0});
        b.wait(1.), b.forget();
        b.pad.put(two), b.glide(opened(two, 2.5), .3), b.pad.lift(), b.wait(.5);
        EXPECT(!b.s.saw(SCPuff) && b.biggest <= 1);
    }
    {
        // The pointer comes first: he follows as soon as it moves, and strikes when it clicks.
        Both b;
        b.wait(.6), b.pad.put(two), b.glide(opened(two, 2.6), .3), b.pad.lift(), b.wait(.2);
        EXPECT(b.s.out.clip == SCPuff);
        for (int i = 0; i < 30; i++)
            b.s.in.pointer.x += 9, b.look();
        EXPECT((b.s.out.clip == SCRun || b.s.out.clip == SCWalk) && b.s.gap() < 30);
        b.wait(1.), b.pad.put(three), b.glide(moved(three, 0, -30), .3);
        EXPECT(b.s.out.clip == SCRear);
        b.s.press(SCPrimary);
        EXPECT(b.s.out.clip == SCLeft);
        b.pad.lift(), b.wait(1.);
        EXPECT(!b.s.saw(SCDuck));
        // Any of them can be asked for by name as well, and then all of it runs by itself.
        for (int id = SCPuff; id <= SCWonder; id++) {
            Both c;
            c.wait(.6), c.forget();
            sc_request(c.s.ct, id), c.wait(.3);
            EXPECT(c.s.out.clip == id);
            c.wait(sc_clip(id).seconds);
            EXPECT(c.s.out.clip != id && count(c.s.history.begin(), c.s.history.end(), id) == 1);
            EXPECT((c.biggest > 1.2) == (id == SCPuff || id == SCBoop) && (c.smallest < .7) == (id == SCTiny));
            EXPECT(c.lurch < 26);
        }
    }
}
static void dreams() {
    const auto apart = [](const SCPortrait &a, const SCPortrait &b) {
        double most = distance(a.anchor, b.anchor) + abs(a.yaw - b.yaw) * 50;
        for (int i = 0; i < a.boneCount; i++)
            most = max(most, shadow::length(Look(a).bone(i) - Look(b).bone(i)));
        return most;
    };
    const auto signsApart = [](const SCPortrait &a, const SCPortrait &b, bool onHead) {
        if (a.markCount != b.markCount)
            return 99.;
        double most = 0;
        for (int i = 0; i < a.markCount; i++) {
            const auto &m = a.marks[i], &n = b.marks[i];
            const SCPoint by = onHead ? SCPoint{b.head.x - a.head.x, b.head.y - a.head.y} : SCPoint{};
            most = max({most, distance({m.at.x + by.x, m.at.y + by.y}, n.at), abs(m.size - n.size),
                        20 * abs(m.alpha - n.alpha), m.kind == n.kind ? 0. : 99.});
        }
        return most;
    };
    double settled = 0, worst = 0, signs = 0, woken = 0;
    for (double speed : {.6, 1., 1.7})
        for (int way = 0; way < 8; way++) {
            Sim s(2, 20 + way, 60);
            s.settings.speed = speed;
            s.settings.size = way % 2 ? 108 : 64;
            const double unit = s.settings.size / 108;
            sc_tell(s.ct, {0, 0, 0, 0}); // he would stir now and then, which is for another test
            s.wait(.3);
            s.sweep({700 + 260 * cos(way * pi / 4), 450 + 260 * sin(way * pi / 4)}, .5);
            SCPortrait p;
            double lay = -1;
            while (!(s.out.breath > 0) && s.in.now < 30) {
                EXPECT(!sc_foresee(s.ct, 1, &p) && s.out.snore == 0);
                s.step();
                if (lay < 0 && s.out.clip == SCSleep)
                    lay = s.in.now;
            }
            EXPECT(lay > 0 && s.out.clip == SCSleep);
            settled = max(settled, s.in.now - lay);
            EXPECT(abs(s.out.breath - 3.6 / speed) < 1e-9 && s.out.snore == 4.4);
            // Look ahead, then live through it. Now and then nobody asks him for a while.
            const double t0 = s.in.now, breath = s.out.breath, snore = s.out.snore;
            vector<pair<double, SCPortrait>> seen;
            for (double ahead : {0., .11, .93, 2.2, 3.6, 5.17, 8.8, 14.03, 40.6}) {
                EXPECT(sc_foresee(s.ct, ahead, &p));
                seen.push_back({t0 + ahead, p});
                SCPortrait q;
                EXPECT(sc_foresee(s.ct, ahead + breath, &q));
                EXPECT(apart(p, q) < 1e-3 * unit);
                EXPECT(sc_foresee(s.ct, ahead + snore, &q));
                EXPECT(signsApart(p, q, true) < 1e-3);
            }
            for (const auto &[when, foreseen] : seen) {
                const double gap = way % 3 == 0 ? 1. / 12. : way % 3 == 1 ? .5 : 2.7;
                while (when - s.in.now > gap)
                    s.step(gap);
                s.step(when - s.in.now);
                EXPECT(s.out.clip == SCSleep && s.out.breath == breath);
                const Look live(s.ct);
                worst = max(worst, apart(foreseen, live.p) / unit);
                signs = max(signs, signsApart(foreseen, live.p, false) / unit);
            }
            // The mouse moves, long after he was last asked for anything.
            const double gap = way % 2 ? .5 : 2.9;
            EXPECT(sc_foresee(s.ct, gap, &p));
            s.in.pointer.x += 24;
            s.step(gap);
            SCPortrait none;
            EXPECT(s.out.breath == 0 && !sc_foresee(s.ct, 0, &none));
            const Look up(s.ct);
            SCPortrait still = p;
            still.anchor = up.p.anchor;
            woken = max(woken, apart(still, up.p) / unit);
        }
    cout << "  settled " << settled << " s after falling asleep, foreseen within " << worst << " pt, z's within "
         << signs << " pt, wakes within " << woken << " pt of what was showing" << endl;
    EXPECT(settled < 2.);
    EXPECT(worst < .12);
    EXPECT(signs < .2);
    EXPECT(woken < 1.);
}

// How he comes in the apps. script/pack.py packed him before, and SHADOW_PACKED says where.
static void packed() {
    using shadow::Inflate;
    using shadow::Packed;
    // ---- What zlib made of a few things, by hand: nothing at all, letters, and a row of the same.
    const auto opens = [](const vector<uint8_t> &small, const string &wanted) {
        string out(wanted.size(), '?');
        return Inflate::run(small.data(), small.size(), reinterpret_cast<uint8_t *>(&out[0]), out.size()) && out == wanted;
    };
    EXPECT(opens({0x03, 0x00}, ""));
    EXPECT(opens({0x01, 0x03, 0x00, 0xfc, 0xff, 'c', 'a', 't'}, "cat"));
    EXPECT(opens({0x4b, 0x4e, 0x2c, 0x01, 0x00}, "cat"));
    EXPECT(opens({0xcb, 0x4d, 0x4d, 0x4d, 0x4d, 0x04, 0x61, 0x00}, "meeeaeeea")); // the end is a look back
    EXPECT(!opens({0x4b, 0x4e, 0x2c, 0x01, 0x00}, "ca") && !opens({0x4b, 0x4e, 0x2c, 0x01, 0x00}, "cats"));
    EXPECT(!opens({}, "") && !opens({0x07}, "") && !opens({0x4b}, "cat") && !opens({0x01, 0x03, 0x00, 0xfc, 0xfe, 'c', 'a', 't'}, "cat"));
    // ---- Whatever is in there, it never reads or writes where it shouldn't, and always ends.
    mt19937 rng(11);
    vector<uint8_t> noise(4000), room(70000);
    for (int i = 0; i < 20000; i++) {
        const size_t n = 1 + rng() % (i % 7 ? 60 : noise.size());
        for (size_t k = 0; k < n; k++)
            noise[k] = uint8_t(rng());
        if (i % 3)
            noise[0] = uint8_t((noise[0] & ~6) | (i % 2 ? 2 : 4)); // one of the two kinds with codes
        vector<uint8_t> just(noise.begin(), noise.begin() + long(n));
        Inflate::run(just.data(), n, room.data(), rng() % room.size());
    }
    // ---- The real one, in both ways.
    const char *where = getenv("SHADOW_PACKED");
    const auto &good = cat()->file;
    for (const char *how : {"mac", "windows"}) {
        const string path = string(where ? where : "") + "/" + how + "/Shadow.cat";
        FILE *f = where ? fopen(path.c_str(), "rb") : nullptr;
        if (!f) {
            cout << "  no packed cat for " << how << endl;
#ifdef __APPLE__
            EXPECT(!where);
#else
            EXPECT(!where || how[0] == 'm'); // that one can only be made on a Mac
#endif
            continue;
        }
        vector<uint8_t> file(good.size());
        file.resize(fread(file.data(), 1, file.size(), f));
        fclose(f);
#ifndef __APPLE__
        if (how[0] == 'm') {
            EXPECT(!SCModel::load(file.data(), file.size())); // only macOS opens that one
            continue;
        }
#endif
        EXPECT(Packed::isOne(file.data(), file.size()) && file.size() < good.size() / 3);
        const auto a = SCModel::load(file.data(), file.size()), b = SCModel::open(path.c_str());
        EXPECT(a && a->file == good && b && b->file == good);
        float one[3] = {}, two[3] = {};
        EXPECT(sc_model_page_in(good.data(), good.size(), one) && sc_model_page_in(file.data(), file.size(), two));
        EXPECT(!memcmp(one, two, sizeof one));
        EXPECT(sc_model_page(path.c_str(), two) && !memcmp(one, two, sizeof one));
        // Whether he is a dog is said without opening him.
        const string dog = string(where) + "/" + how + "/Biscuit.cat";
        const auto third = SCModel::open(dog.c_str());
        EXPECT(sc_model_file_is_dog(path.c_str()) == 0 && sc_model_is_dog_in(file.data(), file.size()) == 0 && !sc_model_is_dog(a.get()));
        EXPECT(sc_model_file_is_dog(dog.c_str()) == 1 && third && sc_model_is_dog(third.get()) == 1);
        EXPECT(third && sc_model_is_dog_in(third->file.data(), third->file.size()) == 1);
        EXPECT(sc_model_is_dog_in(good.data(), good.size()) == 0 && sc_model_is_dog_in(good.data(), 100) == -1 && sc_model_is_dog_in(nullptr, 0) == -1);
        for (size_t keep : {size_t(0), size_t(7), size_t(63), size_t(64), size_t(65), size_t(200), file.size() / 2, file.size() - 12})
            EXPECT(!SCModel::load(file.data(), keep));
        int survived = 0;
        for (int i = 0; i < 160; i++) {
            auto bad = file;
            const size_t at = i < 64 ? size_t(i) : 64 + rng() % (file.size() - 64);
            bad[at] ^= uint8_t(1 << (rng() % 8));
            // It may not matter, as in the colour of his pages. But he is never somebody else.
            if (const auto m = SCModel::load(bad.data(), bad.size())) {
                survived++;
                EXPECT(m->file == good);
            }
        }
        EXPECT(survived < 30);
    }
}

// A cat's file is checked before a single number in it is used.
static void models() {
    const auto &good = cat()->file;
    EXPECT(sc_model_mesh(cat()).vertexCount > 10000 && string(cat()->name) == "Shadow");
    EXPECT(!sc_model_open("") && !sc_model_open(nullptr) && !sc_model_open("no such cat"));
    // A real Windows PC does not normally have /tmp. Keep the fixture in the test process's
    // temporary directory and use native paths when writing it, just like the UTF-8 loader.
    const char *folder = getenv("TMPDIR");
    const auto dir = folder && *folder ? filesystem::u8path(folder) : filesystem::temp_directory_path();
    const auto path = dir / ("shadow-test-" + to_string(random_device{}()) + ".cat");
    const auto opens = [&](const vector<uint8_t> &bytes) {
        ofstream out(path, ios::binary | ios::trunc);
        if (!bytes.empty())
            out.write(reinterpret_cast<const char *>(bytes.data()), streamsize(bytes.size()));
        out.close();
        if (!out) {
            cerr << "Unable to write the temporary model" << endl;
            ++failures;
            return false;
        }
        const auto utf8 = path.u8string();
        auto *m = sc_model_open(reinterpret_cast<const char *>(utf8.c_str()));
        sc_model_close(m);
        return m != nullptr;
    };
    EXPECT(opens(good));
    mt19937 rng(3);
    for (size_t keep : {size_t(0), size_t(7), size_t(127), size_t(128), good.size() / 2, good.size() - 1})
        EXPECT(!opens(vector<uint8_t>(good.begin(), good.begin() + long(keep))));
    for (int i = 0; i < 24; i++) {
        auto bad = good;
        bad[i < 12 ? size_t(i * 4) % 16 : 128 + rng() % (good.size() - 128)] ^= 1 << (rng() % 8);
        EXPECT(!opens(bad));
    }
    filesystem::remove(path);
    // Every performance is drawable from its first moment to its last.
    for (int id = 0; id < sc_clip_count(); id++)
        for (int i = 0; i <= 20; i++) {
            SCPortrait p;
            sc_model_portrait(cat(), id, i / 20., i * .3, 108, &p);
            EXPECT(p.boneCount > 40 && p.poolCount > 8);
            for (int b = 0; b < p.boneCount; b++)
                for (float v : p.skin[b])
                    EXPECT(isfinite(v) && abs(v) < 40);
        }
}

static void displays() {
    SCDisplay screens[] = {
        {0, 0, 1512, 982}, {-2560, -540, 2560, 1440}, {124, 982, 1080, 1920}, {1512, -1080, 1920, 1080}};
    EXPECT(sc_display_at({0, 0}, screens, 4) == 0);
    EXPECT(sc_display_at({-1, 0}, screens, 4) == 1);
    EXPECT(sc_display_at({-2010, 540}, screens, 4) == 1);
    EXPECT(sc_display_at({289, 987}, screens, 4) == 2);
    EXPECT(sc_display_at({1971, -634}, screens, 4) == 3);
    EXPECT(sc_display_at({-2569, -548}, screens, 4) == 1);
    EXPECT(sc_display_at({5, 4}, nullptr, 0) == -1);
    EXPECT(sc_cursor_bounds({2, 923}, screens[0], screens, 4).left == 0);
    EXPECT(sc_cursor_bounds({2, 422}, screens[0], screens, 4).left == -2560);
    EXPECT(sc_cursor_bounds({1500, 2}, screens[0], screens, 4).width == 4072);
    SCDisplay chain[] = {
        {1550, 0, 33, 900}, {0, 0, 1512, 900}, {1512, 0, 38, 900}, {1600, 0, 1200, 900}};
    EXPECT(sc_cursor_bounds({1499, 400}, chain[1], chain, 4).width == 1583);
    // Walking onto the next display is like walking anywhere else.
    for (int seam = 0; seam < 2; seam++)
        for (int mode : {1, 2}) {
            Sim s(mode, 3, 120);
            s.in.pointer = seam == 0 ? SCPoint{-240, 382.} : SCPoint{563., 742.};
            s.in.screen = sc_cursor_bounds(s.in.pointer, screens[seam ? 0 : 1], screens, 4);
            sc_reset(s.ct);
            s.step();
            auto last = s.out.anchor;
            for (int d = -240; d <= 240; d += 2) {
                const SCPoint p = seam == 0 ? SCPoint{double(d), 382.} : SCPoint{563., 982. + d};
                s.in.pointer = p;
                s.in.screen = sc_cursor_bounds(p, screens[sc_display_at(p, screens, 4)], screens, 4);
                s.step();
                if (d > -160 && d < 160) {
                    EXPECT(distance(s.out.anchor, last) < 6.);
                    EXPECT(s.out.marker == 0. && s.gap() < 12.);
                }
                last = s.out.anchor;
            }
        }
    // Different densities keep him the same size to the eye.
    for (double scale : {1., 1.25, 1.5, 2., 3.}) {
        Sim s(2, 3, 120);
        s.wait(.2);
        s.in.scale = scale;
        s.in.pointer = {-632, 179};
        s.wait(1.);
        EXPECT(abs(s.out.tile / scale - sc_tile_for_size(s.settings.size)) < .0001 && s.gap() < 1.);
        const auto pos = sc_tile_origin(s.out.anchor, s.out.tile);
        EXPECT(abs(pos.x + s.out.tile * .5 - s.out.anchor.x) < .0001);
        EXPECT(abs(pos.y + sc_pivot_y() * s.out.tile - s.out.anchor.y) < .0001);
    }
}

// At the outside edge of a screen the pointer can go where a cat will not fit.
// All of him stays in view, and a dot marks the pointer.
static void edges() {
    const array<double, 4> most = {.77, 1.06, .77, .32}; // furthest drawn pixels, in sizes
    for (int mode : {1, 2})
        for (double size : {38., 72., 108., 132.})
            for (double scale : {1., 1.5, 2.})
                for (int k = 0; k < 8; k++) {
                    Sim s(mode, 3, 120);
                    s.settings.size = size;
                    s.in.scale = scale;
                    s.in.screen = {-600 * scale, -280 * scale, 1460 * scale, 890 * scale};
                    const double x[] = {0, .5, 1, 1, 1, .5, 0, 0}, y[] = {0, 0, 0, .5, 1, 1, 1, .5};
                    s.in.pointer = {(100 + 1) * scale, 100 * scale};
                    sc_reset(s.ct);
                    s.step();
                    s.reach({(-600 + x[k] * 1459) * scale, (-280 + y[k] * 889) * scale}, .35);
                    const auto inside = [&] {
                        const auto r = s.in.screen;
                        const auto q = s.out.anchor;
                        const double u = size * scale;
                        // No clip and direction reaches this far on every side, so
                        // a correct result also has to use what is really drawn.
                        EXPECT(q.x + most[0] * u >= r.left && q.x - most[2] * u <= r.left + r.width);
                        EXPECT(q.x >= r.left + .2 * u && q.x <= r.left + r.width - .2 * u);
                        EXPECT(q.y - .70 * u >= r.top - 1e-6 || s.out.clip == SCSleep ||
                               s.out.clip == SCLie || s.out.clip == SCRoll || s.out.clip == SCWake ||
                               s.out.clip == SCQuick);
                        EXPECT(q.y <= r.top + r.height);
                    };
                    for (int i = 0; i < 60; i++) {
                        s.step();
                        inside();
                    }
                    s.press(SCSecondary);
                    for (int i = 0; i < 70; i++) {
                        s.step();
                        inside();
                    }
                    EXPECT(s.landed.size() == 1 && distance(s.out.hotspot, s.in.pointer) == 0.);
                    if (y[k] == 0 && size >= 72)
                        EXPECT(s.out.marker > .9);
                    EXPECT(s.until(SCSleep, 11));
                    inside();
                }
    // Along the top, which is where the menus are, he runs level beneath the dot.
    Sim top(2, 3, 120);
    top.in.screen = {0, 0, 1500, 900};
    top.in.pointer = {200, 8};
    sc_reset(top.ct);
    top.step();
    top.wait(.3);
    const double y = top.out.anchor.y;
    for (int i = 0; i < 120; i++) {
        top.in.pointer.x += 8;
        top.step();
        EXPECT(abs(top.out.anchor.y - y) < 26.);
        EXPECT(i < 30 || (top.out.marker > .9 && abs(top.out.anchor.x - top.in.pointer.x) < 100.));
    }
}

static void modes() {
    // Pinned: the paws are on the pointer on every single refresh.
    Sim pin(1, 3, 60);
    mt19937 rng(8);
    for (int i = 0; i < 600; i++) {
        pin.in.pointer = {700 + 500 * sin(i * .031), 450 + 300 * sin(i * .047)};
        if (i % 90 == 0)
            pin.in.pressed = 1 + rng() % 2;
        pin.step();
        EXPECT(pin.gap() < .001);
    }
    // Beside the arrow: he follows, and leaves it clear to use.
    Sim beside(0, 3, 60);
    beside.reach({1100, 500}, .5);
    beside.wait(.4);
    EXPECT(distance(beside.out.paws, beside.in.pointer) < 1.);
    EXPECT(distance(beside.out.anchor, beside.in.pointer) > 40.);
    EXPECT(beside.out.marker == 0.);
    // Losing and regaining the pointer mid-stride never restarts anything.
    Sim swap(2, 3, 60);
    swap.reach({900, 450}, .4);
    for (int i = 0; i < 85; i++) {
        const auto old = swap.out;
        if (i % 8 == 0)
            sc_retarget(swap.ct, i / 8 % 2 ? 2 : 0, swap.settings.size);
        swap.in.pointer.x += 4;
        swap.step();
        EXPECT(turnBetween(swap.out.heading, old.heading) <= 2);
        EXPECT(distance(swap.out.anchor, old.anchor) < 21.);
    }
    Sim fall(2, 3, 60);
    fall.wait(.4);
    fall.shake(120, 4.6, .9);
    EXPECT(falling(fall.out.clip));
    double previous = fall.out.phase;
    for (int i = 0; i < 150; i++) {
        if (i % 18 == 0)
            sc_retarget(fall.ct, i / 18 % 2 ? 0 : 2, fall.settings.size);
        fall.step();
        EXPECT(falling(fall.out.clip) && fall.out.phase > previous && fall.out.phase < previous + .01);
        previous = fall.out.phase;
    }
    Sim said(2, 3, 60);
    said.wait(.3);
    sc_request(said.ct, SCMeow);
    said.step();
    EXPECT(said.out.cue == SCMeow);
    double loud = 0;
    for (int i = 0; i < 80; i++) {
        said.step();
        EXPECT(said.out.cue < 0);
        loud = max(loud, said.out.speech);
    }
    EXPECT(loud == 1. && said.out.speech == 0. && said.saw(SCMeow));
    // Changing size keeps his paws where they were.
    Sim big;
    big.wait(.3);
    for (double size : {60., 132., 38., 108.}) {
        big.settings.size = size;
        big.step();
        EXPECT(big.gap() < 1.);
    }
    // On a menu he gets small, and big again after, without his paws leaving the spot.
    Sim menu(2, 1, 120);
    menu.wait(.4);
    double stature = 1;
    for (int i = 0; i < 160; i++) {
        stature += ((i < 80 ? .58 : 1.) - stature) * (1 - exp(-1. / 120 / .07));
        menu.settings.size = 108 * stature;
        menu.in.pointer.y += i < 80 ? .8 : 0;
        const auto was = menu.out;
        menu.step();
        EXPECT(menu.gap() < 41. && abs(menu.out.tile - was.tile) < 9.);
        const Look l(menu.ct);
        for (int k = 0; k < 4; k++)
            EXPECT(l.raised(k) > -.5 && hypot(l.paw(k).x - l.p.anchor.x, l.paw(k).z - l.p.anchor.y / shadow::depth) < 90. * stature + 8);
    }
    menu.wait(.4);
    EXPECT(menu.gap() < 1.);
    const auto safe = sc_sanitize({NAN, INFINITY, -100, 0});
    EXPECT(safe.size == sc_defaults().size && safe.speed == 1 && safe.sensitivity == .45 &&
           safe.idleDelay == .5);
    EXPECT(sc_defaults().size == 108 && sc_defaults().idleDelay == 1);
}

static void stress() {
    for (int mode : {0, 1, 2}) {
        Sim s(mode, 40 + mode, 60);
        mt19937 rng(19 + mode);
        for (int i = 0; i < 14000; i++) {
            if (i % 11 == 0)
                s.in.pointer = {double(rng() % 1440), double(rng() % 900)};
            if (i % 71 == 0)
                s.in.pressed = 1u << (rng() % 4);
            if (i % 99 == 0)
                s.in.scroll = double(int(rng() % 400)) - 200;
            if (i % 41 == 0)
                s.in.held = rng() % 5;
            if (i % 57 == 0)
                s.in.hold = int(rng() % 5) - 1;
            if (i % 401 == 0)
                sc_reset(s.ct);
            if (i % 233 == 0)
                sc_request(s.ct, int(rng() % 40) - 4);
            if (i % 301 == 0)
                s.settings.size = 30 + rng() % 120;
            if (i % 977 == 0)
                sc_retarget(s.ct, rng() % 3, 96);
            s.step(1. / (30 + rng() % 120));
        }
    }
    Sim bad;
    bad.in.pointer = {NAN, 4};
    bad.in.scroll = INFINITY;
    bad.in.screen = {0, 0, NAN, -4};
    bad.in.scale = NAN;
    const SCSample junk[] = {{NAN, {NAN, 3}}, {-5, {1, 2}}, {1e9, {9, 9}}, {.01, {INFINITY, 2}}};
    bad.in.trail = junk;
    bad.in.trailCount = 9000; // clamped, and never read past what a caller must supply
    bad.in.trailCount = 4;
    bad.step();
    bad.in.now = -50;
    bad.in.pointer = {600, 400};
    bad.step(0);
    EXPECT(isfinite(bad.out.anchor.x));
}

int main(int argc, char **argv) {
    const vector<pair<string, void (*)()>> groups = {
        {"atlas", atlas},         {"follow", follow}, {"arrivals", arrivals},
        {"shakes", shakes},       {"rest", rest},     {"paws", paws},
        {"wheel", wheel},         {"drags", drags},   {"sequences", sequences},
        {"irregular", irregular}, {"feet", feet},     {"displays", displays},
        {"edges", edges},         {"modes", modes},   {"stress", stress},
        {"smooth", smooth},       {"turning", turning}, {"handover", handover},
        {"dreams", dreams},       {"tricks", tricks},   {"company", company},
        {"toys", toys},           {"errands", errands}, {"on show", onShow}, {"tumbles", tumbles},
        {"fingers", fingers},     {"gestures", gestures}, {"models", models},
        {"balloon", balloon},     {"packed", packed},
    };
    if (argc > 1 && !strcmp(argv[1], "--list")) {
        for (const auto &g : groups)
            cout << g.first << endl;
        return 0;
    }
    int ran = 0;
    for (const auto &g : groups) {
        if (argc > 1 && find(argv + 1, argv + argc, g.first) == argv + argc)
            continue;
        cout << g.first << endl;
        g.second();
        ++ran;
    }
    cout << checks << " assertions, " << failures << " failures" << endl;
    return failures || !ran ? 1 : 0;
}
