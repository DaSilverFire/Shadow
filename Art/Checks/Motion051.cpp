// Exercise the deployed sampler and live motion at refresh rates from 30 to 144 Hz.
// clang++ -std=c++17 -O2 -I Sources/ShadowCore/include -I Sources/ShadowCore Sources/ShadowCore/*.cpp Art/Checks/Motion051.cpp -o /tmp/motion051
// /tmp/motion051 Assets/Cats/{Shadow,Biscuit,Ember,Clover}.cat
#include "Acting.hpp"
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace shadow;

void keys(const SCModel &pet) {
    // Use the exact baked tracks, independent of later per-species layers.
    SCModel baked;
    baked.clips = pet.clips;
    baked.tracks = pet.tracks;
    int tracks = 0, keys = 0;
    double discontinuity = 0, overshoot = 0;
    constexpr int n = Pose::channels;
    for (int clip = 0; clip < SCClipCount; ++clip) {
        if (clip == SCPurr)
            continue; // live purr is authored procedurally
        const auto &c = baked.clips[clip];
        ++tracks;
        for (int i = 0; i + 1 < c.frames; ++i) {
            const auto *a = baked.tracks + size_t(c.first + i) * n, *b = a + n;
            const auto key = baked.at(clip, double(i) / (c.frames - 1));
            ++keys;
            for (int j = 0; j < n; ++j)
                assert(std::abs(key.values()[j] - a[j]) < 1.e-8);
            for (double f : {.2, .5, .8}) {
                const auto p = baked.at(clip, (i + f) / (c.frames - 1));
                for (int j = 0; j < n; ++j) {
                    const double v = p.values()[j];
                    assert(std::isfinite(v));
                    overshoot = std::max({overshoot, v - std::max(a[j], b[j]), std::min(a[j], b[j]) - v});
                }
            }
            if (!i && !c.loops)
                continue;
            const double epsilon = 1.e-5;
            const auto early = baked.at(clip, (i - epsilon) / (c.frames - 1));
            const auto late = baked.at(clip, (i + epsilon) / (c.frames - 1));
            // In a looping roll the last turn key is 360 degrees away.
            const auto *end = !i ? a + (c.frames - 1) * n : a;
            for (int j = 0; j < n; ++j) {
                const double left = end[j] - early.values()[j], right = late.values()[j] - a[j];
                discontinuity = std::max(discontinuity, std::abs(right - left) / epsilon);
            }
        }
    }
    std::printf("%s: %d tracks, %d keys, peak derivative error %.6f, overshoot %.9f\n", pet.name,
                tracks, keys, discontinuity, overshoot);
    assert(tracks == SCClipCount - 1 && keys > 4000);
    assert(overshoot < 1.e-7 && discontinuity < .01);
}

void gallop(const SCModel &pet, double speed, int hz) {
    SCCompanion *engine = sc_create(415);
    sc_use_model(engine, &pet);
    sc_cursor_mode(engine, 2);
    SCOptions opt = sc_defaults();
    opt.speed = speed;
    SCInput in{};
    in.scale = 1;
    in.screen = {-50000., -50000., 100000., 100000.};
    SCOutput last = sc_step(engine, opt, in);
    constexpr int seconds = 6;
    double cycles = 0, height = 0, peak = 0;
    for (int i = 1; i <= hz * (seconds + 1); ++i) {
        in.now = double(i) / hz;
        in.pointer.x = in.now * 1900;
        const auto now = sc_step(engine, opt, in);
        assert(now.hotspot.x == in.pointer.x && now.hotspot.y == in.pointer.y);
        if (i > hz) {
            assert(now.clip == SCRun && last.clip == SCRun);
            const double moved = std::remainder(now.phase - last.phase, 1.);
            assert(moved > 0 && moved < .5);
            cycles += moved;
            height += now.lift;
            peak = std::max(peak, now.lift);
        }
        last = now;
    }
    sc_destroy(engine);
    const double cadence = cycles / seconds / speed;
    // The .08 and .168 airborne intervals have a lower phase speed than
    // the rest of the run. Their combined duration must survive resampling.
    const double expected = 1 / (.248 / 2.7 + .752 / (4.7 * 1.45));
    const double average = height / (hz * seconds);
    std::printf("%s: %3d Hz x%.1f cadence %.4f/s, lift %.3f mean %.3f peak\n",
                pet.name, hz, speed, cadence, average, peak);
    assert(std::abs(cadence - expected) < .055 && average > 2.6 && average < 3.3 && peak < 10.41);
}

void turn(const SCModel &pet) {
    // A hand crossing the +/-pi seam must not snap the head or eyes.
    auto look = [&](double yaw) {
        Weight w;
        auto p = pet.standing;
        w.watch(.05, facing(yaw), 0, true, false);
        w.apply(p, 0);
        return p;
    };
    const auto a = look(pi - .0001), b = look(-pi + .0001);
    std::printf("%s: rear gaze gap %.7f, head gap %.7f degrees\n", pet.name, a.gaze.x-b.gaze.x, a.face.z-b.face.z);
    assert(std::abs(a.gaze.x - b.gaze.x) < .0001 && std::abs(a.face.z - b.face.z) < .0001);
    Weight w;
    double error = 0;
    for (int i = 0; i < 360; ++i) {
        w.move(1. / 120, {}, i < 30 ? 13 : i < 60 ? -13 : 0, 1);
        auto pose = pet.standing;
        w.apply(pose, 0);
        V3 prev{}, posed{};
        for (int j = 0; j < tailJoints; ++j) {
            const double l = length(pet.standing.tail[j] - prev);
            error = std::max(error, std::abs(l - length(pose.tail[j] - posed)));
            prev = pet.standing.tail[j];
            posed = pose.tail[j];
        }
    }
    std::printf("%s: tail link length error %.8f\n", pet.name, error);
    assert(error < .00001 && w.restlessness() < .05);
}

V3 joint(const SCPortrait &drawing, const Skeleton &rig, int bone) {
    const auto &v = rig.rest[bone].at;
    const auto *m = drawing.skin[bone];
    return {m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3],
            m[4] * v.x + m[5] * v.y + m[6] * v.z + m[7],
            m[8] * v.x + m[9] * v.y + m[10] * v.z + m[11]};
}

void performances(const SCModel &pet) {
    const auto &rig = pet.rig;
    SCPortrait p{};
    int frames = 0;
    const auto check = [&] {
        assert(p.boneCount == 48);
        for (int i = 0; i < p.boneCount; ++i)
            for (float v : p.skin[i])
                assert(std::isfinite(v));
        ++frames;
    };
    for (int clip = 0; clip < SCClipCount; ++clip)
        for (int i = 0; i <= 24; ++i) {
            const double t = i / 24.;
            sc_model_portrait(&pet, clip, t, tau * t, 108, &p);
            check();
        }
    for (int i = 0; i <= 24; ++i) {
        const double t = i / 24.;
        sc_model_beans(&pet, t, .61, 108, &p);
        check();
        if (i == 24)
            assert(joint(p, rig, rig.hand[0]).z > joint(p, rig, rig.hand[1]).z + .25);
        for (int trick = SCTrickPeekaboo; trick <= SCTrickHeartPaws; ++trick) {
            sc_model_trick(&pet, trick, t, -1, .2, -.43, 108, &p);
            check();
        }
    }
    if (pet.species == SCSpeciesCat)
        for (double t : {.28, .40, .52, .64, .76}) {
            sc_model_flourish(&pet, SCFlourishCheer, t, 1., .15, .25, 108, &p);
            check();
        }

    // Exercise both gaits, the three buttons and a full rest/wake cycle.
    SCCompanion *engine = sc_create(7);
    sc_use_model(engine, &pet);
    sc_cursor_mode(engine, 2);
    SCInput in{};
    in.scale = 1;
    in.screen = {-3000., -2000., 9000., 6000.};
    SCOptions opt = sc_defaults();
    int hits = 0;
    bool walked = false, ran = false, slept = false, resumed = false;
    for (int i = 0; i < 720; ++i) {
        in.now = i / 60.;
        in.pressed = i == 140 ? SCPrimary : i == 188 ? SCSecondary : i == 236 ? SCMiddle : 0;
        if (i < 110)
            in.pointer.x += i < 60 ? 1.4 : 7.2;
        if (i >= 640)
            in.pointer.x -= 2.8;
        const auto output = sc_step(engine, opt, in);
        sc_portrait(engine, &p);
        check();
        assert(distance(in.pointer, output.hotspot) < 1.e-6);
        walked |= output.clip == SCWalk;
        ran |= output.clip == SCRun;
        slept |= output.clip == SCSleep;
        resumed |= slept && output.clip == SCWalk;
        for (const auto &ring : output.rings)
            if (ring.age == 0) {
                ++hits;
                assert(distance(in.pointer, ring.at) < .01);
            }
    }
    sc_destroy(engine);
    assert(walked && ran && slept && resumed && hits == 3);

    // A custom idle follows the same skin and leaves the other actions alone.
    SCMotionKey keys[2]{};
    keys[0].clip = keys[1].clip = SCIdle;
    keys[0].channel[SCMotionTilt] = keys[1].channel[SCMotionTilt] = .5f;
    keys[1].phase = 1;
    std::unique_ptr<SCModel> edited(sc_motion_actor(&pet, keys, 2));
    assert(edited && sc_motion_key_count(edited.get(), SCIdle) == 2);
    for (int clip : {SCIdle, SCWalk, SCSleep}) {
        SCPortrait original{};
        sc_model_portrait(&pet, clip, .1, .32, 108., &original);
        sc_model_portrait(edited.get(), clip, .1, .32, 108., &p);
        check();
        const bool changed = std::memcmp(p.skin, original.skin, sizeof p.skin) != 0;
        assert(changed == (clip == SCIdle));
    }
    std::printf("%s: %d poses, 48 bones, 59 clips, 8 tricks, custom action isolated\n",
                pet.name, frames);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto pet = SCModel::open(argv[i]);
        assert(pet);
        performances(*pet);
        keys(*pet);
        turn(*pet);
        for (double speed : {1., 2.})
            for (int hz : {30, 60, 120, 144})
                gallop(*pet, speed, hz);
    }
}
