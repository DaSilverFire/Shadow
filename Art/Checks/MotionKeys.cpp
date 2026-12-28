// Optional pose tracks must not change any unassigned action or neutral pose.
#include "Model.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
using namespace shadow;
static void same(const Pose &a, const Pose &b, double eps = 0) {
    for (int i = 0; i < Pose::channels; ++i)
        assert(std::abs(a.values()[i] - b.values()[i]) <= eps);
}
static SCMotionKey key(int clip, float at, int lane = SCMotionTilt, float value = 0, int curve = 0) {
    SCMotionKey k{};
    k.clip = clip;
    k.phase = at;
    k.curve = curve;
    k.channel[lane] = value;
    return k;
}
static void one(const SCModel &source) {
    // Compare the composition path, not just preview samples. A jump
    // attached to a call must be visible over the standing animation.
    const SCMotionKey signal[] = {key(SCMeow, 0), key(SCMeow, .4f, SCMotionHop, .8f), key(SCMeow, 1)};
    std::unique_ptr<SCModel> edited(sc_motion_actor(&source, signal, 3));
    auto a = sc_create(794), b = sc_create(794);
    sc_use_model(a, &source);
    sc_use_model(b, edited.get());
    SCInput in{};
    in.pointer = {421, 276};
    in.screen = {0, 0, 820, 720};
    in.scale = 1;
    double rise = 0;
    for (int tick = 0; tick < 185; tick++) {
        if (tick == 60) {
            sc_request(a, SCMeow);
            sc_request(b, SCMeow);
        }
        in.now += 1. / 60.;
        auto x = sc_step(a, sc_defaults(), in), y = sc_step(b, sc_defaults(), in);
        assert(x.clip == y.clip && x.hotspot.x == y.hotspot.x && x.hotspot.y == y.hotspot.y);
        SCPortrait from{}, to{};
        sc_portrait(a, &from);
        sc_portrait(b, &to);
        const double difference = to.skin[5][11] - from.skin[5][11];
        if (tick < 60)
            assert(difference == 0);
        rise = std::max(rise, difference);
    }
    sc_destroy(a);
    sc_destroy(b);
    assert(rise > .21);
    std::vector<SCMotionKey> bank;
    for (int clip = 0; clip < SCClipCount; ++clip) {
        for (float phase : {0.f, .35f, .7f, 1.f})
            bank.push_back(key(clip, phase));
    }
    std::unique_ptr<SCModel> sample(sc_motion_actor(&source, bank.data(), int(bank.size())));
    assert(sample && sample->file.empty() && sample->data == source.data);
    for (int clip = 0; clip < SCClipCount; ++clip) {
        for (double t : {-.1, .04, .2, .31, .48, .6, .703, .94, 1., 1.05})
            same(source.at(clip, t), sample->at(clip, t));
    }
    for (int lane = 0; lane < SCMotionChannelCount; ++lane) {
        SCMotionKey keys[] = {key(SCIdle, 0),
                              key(SCIdle, .32f, lane, .75f),
                              key(SCIdle, .61f, lane, -.55f),
                              key(SCIdle, 1),
                              key(SCPurr, 0),
                              key(SCPurr, .4f),
                              key(SCPurr, 1)};
        sample.reset(sc_motion_actor(&source, keys, 7));
        assert(sample && sc_motion_key_count(sample.get(), SCIdle) == 4);
        assert(sc_motion_key_count(sample.get(), SCWalk) == 0);
        assert(sc_motion_key_count(sample.get(), -1) == 0);
        same(source.at(SCWalk, .47), sample->at(SCWalk, .47));
        same(source.at(SCPurr, .67), sample->at(SCPurr, .67));
        same(source.at(SCIdle, 0), sample->at(SCIdle, 1));
        double changed = 0;
        for (int i = 0; i <= 120; ++i) {
            double t = i / 120.;
            auto a = sample->at(SCIdle, t), b = source.at(SCIdle, t);
            for (int j = 0; j < Pose::channels; ++j) {
                assert(std::isfinite(a.values()[j]));
                changed = std::max(changed, std::abs(a.values()[j] - b.values()[j]));
            }
            assert(a.jaw >= 0 && a.jaw <= 1);
            for (int j = 0; j < tailJoints; ++j) {
                const auto v = length(a.tail[j] - (j ? a.tail[j - 1] : V3{}));
                const auto w = length(b.tail[j] - (j ? b.tail[j - 1] : V3{}));
                assert(std::abs(v - w) < 1e-7);
            }
        }
        assert(changed > 1.e-4 || source.tailLength == 0);
    }
    for (int curve = 0; curve <= 2; ++curve) {
        SCMotionKey k[] = {key(SCIdle, 0, SCMotionTilt, 0, curve), key(SCIdle, .5f, SCMotionTilt, 1),
                           key(SCIdle, 1, SCMotionTilt, -1), key(SCLeft, 0, SCMotionNod, 1),
                           key(SCLeft, 1, SCMotionNod, -1)};
        sample.reset(sc_motion_actor(&source, k, 5));
        assert(sample);
        for (int i = 0; i <= 50; ++i) {
            const auto x = i / 50.;
            const auto t = x * .5;
            const double val = (sample->at(SCIdle, t).face.y - source.at(SCIdle, t).face.y) / 31.;
            assert(std::abs(val - (curve == 0 ? x * x * (3 - 2 * x) : curve == 1 ? x : x == 1)) < 1.e-6);
        }
        same(source.at(SCLeft, 0), sample->at(SCLeft, 0));
        same(source.at(SCLeft, 1), sample->at(SCLeft, 1));
        same(source.at(SCIdle, .999999), sample->at(SCIdle, .999999), 1.e-6);
    }
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (const auto &bad : {key(-1, .5f), key(SCClipCount, .5f), key(0, 0), key(0, nan), key(0, .00001f),
                            key(0, .4f, SCMotionTilt, 1.002f), key(0, .4f, SCMotionTilt, nan),
                            key(1, .4f), key(0, .4f, SCMotionTilt, .2f, 3)}) {
        const SCMotionKey keys[] = {key(0, 0), bad, key(0, 1)};
        assert(!sc_motion_actor(&source, keys, 3));
    }
    assert(!sc_motion_actor(&source, bank.data(), 4097));
    assert(!sc_motion_actor(nullptr, bank.data(), 4));
    assert(!sc_motion_actor(&source, nullptr, 1));
}
int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto source = SCModel::open(argv[i]);
        assert(source);
        one(*source);
    }
    std::printf("Authored poses: %d pets, %d controls, %d slot fallbacks and 3 curves each.\n", argc - 1,
                SCMotionChannelCount, SCClipCount);
}
