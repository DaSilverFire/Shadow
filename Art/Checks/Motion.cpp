// Exercise the deployed solver with an input trace. Measure the result after
// live turning, foot placement, reaching and easing have all been applied.
#include "Model.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {
using shadow::V3;

struct Motion {
    SCCompanion *engine;
    const SCModel &model;
    const int hz;
    SCOptions options = sc_defaults();
    SCInput input{};
    SCOutput frame{};
    SCPortrait picture{};
    int rolls = 0, paws = 0, falls = 0, runs = 0, walks = 0;
    double stretch = 0, angle = 0, distance = 0;
    bool lastRing = false;
    Motion(const SCModel &pet, int rate) : engine(sc_create(12)), model(pet), hz(rate) {
        options.idleDelay = 15;
        sc_nap_after(engine, 60);
        sc_use_model(engine, &model);
        sc_cursor_mode(engine, 2);
        input.scale = 1;
        input.pointer = {-720, -400};
        input.screen = {-1920, -1080, 1920, 1080};
        for (int i = 0; i < hz; i++)
            tick();
    }
    ~Motion() { sc_destroy(engine); }
    double extension(int bone) const {
        const V3 v = model.rig.rest[bone].axes.y;
        const auto *s = picture.skin[bone];
        auto row = [&](int n) { return s[n] * v.x + s[n + 1] * v.y + s[n + 2] * v.z; };
        return shadow::length(V3{row(0), row(4), row(8)});
    }
    void tick() {
        input.now += 1. / hz;
        const int previous = frame.clip;
        const double yaw = picture.yaw;
        const auto root = picture.anchor;
        frame = sc_step(engine, options, input);
        input.pressed = 0;
        input.scroll = 0;
        sc_portrait(engine, &picture);
        assert(frame.hotspot.x == input.pointer.x && frame.hotspot.y == input.pointer.y);
        assert(picture.anchor.x == frame.anchor.x && picture.anchor.y == frame.anchor.y);
        assert(picture.boneCount == 48);
        for (int i = 0; i < picture.boneCount; ++i)
            for (const auto value : picture.skin[i])
                assert(std::isfinite(value));
        const auto &r = model.rig;
        for (int bone : {r.arm[0], r.arm[1], r.forearm[0], r.forearm[1]})
            stretch = std::max(stretch, extension(bone));
        if (input.now > 1.1) {
            angle = std::max(angle, std::abs(std::remainder(picture.yaw - yaw, 6.283185307)) * hz);
            distance = std::max(distance,
                                std::hypot(picture.anchor.x - root.x, picture.anchor.y - root.y) * hz);
        }
        bool ring = false;
        for (const auto &mark : frame.rings)
            ring |= mark.age >= 0;
        paws += ring && !lastRing;
        lastRing = ring;
        rolls += previous != frame.clip && frame.clip == SCRoll;
        walks += frame.clip == SCWalk;
        runs += frame.clip == SCRun;
        falls += frame.clip == SCSpin || (frame.clip >= SCTrip && frame.clip <= SCTimber);
    }
    void rest(double seconds) {
        for (int i = 0; i < std::round(hz * seconds); ++i)
            tick();
    }
};

void verify(const SCModel &model, int hz) {
    Motion m(model, hz);
    for (int i = 0; i < 2 * hz; ++i) {
        m.input.pointer.x -= 72. / hz;
        m.tick();
    }
    for (int i = 0; i < 2 * hz; ++i) {
        m.input.pointer.x -= 430. / hz;
        m.input.pointer.y = -400 + 40 * std::sin(8.4 * i / hz);
        m.tick();
    }
    m.rest(.5);
    m.input.pointer.x += 1440;
    m.rest(1.5);
    // A sweep or a move to the far side of the display should never tumble.
    // Watch the actual bones. A planted arm used to stretch to over twice
    // its length here. A turn can cross ±π without a sudden change of yaw.
    assert(m.walks > hz && m.runs > hz && !m.falls);
    assert(m.angle < 18. && m.distance < 5000.);
    assert(m.stretch < 1.62);

    for (int key : {SCPrimary, SCSecondary, SCMiddle}) {
        m.input.pressed = key;
        m.rest(.75);
    }
    for (int sign : {1, -1}) {
        m.input.scroll = 30. * sign;
        m.rest(1.6);
    }
    assert(m.rolls == 2 && m.paws == 3 && m.frame.clip == SCIdle);
    for (int i = 0; i < hz; ++i) {
        m.input.held = 1;
        m.input.pointer.x -= 170. / hz;
        m.tick();
    }
    assert(m.frame.holding == SCHoldNote);
    m.input.held = 0;
    m.rest(1.1);
    assert(m.frame.holding == SCHoldNothing && !m.falls);
    // Change speed and direction repeatedly, starting where the drag ended.
    const double x = m.input.pointer.x;
    for (int i = 0; i < .82 * hz; ++i) {
        m.input.pointer.x = x + 90 * std::sin(28.90 * i / hz);
        m.tick();
    }
    m.rest(4);
    assert(m.falls > hz && m.frame.clip == SCIdle);
    assert(m.stretch < 1.86 && m.angle < 18.);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto pet = SCModel::open(argv[i]);
        assert(pet);
        for (int hz : {30, 60, 120})
            verify(*pet, hz);
        std::printf(
            "%s  ·  walk, turn, dash, paw taps, rolls, drag and tumble at 30, 60 and 120 Hz passed\n",
            pet->name);
    }
}
