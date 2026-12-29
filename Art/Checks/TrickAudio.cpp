// Silent end-to-end checks for voluntary tricks. Link ShadowCore and pass
// one or more .cat paths. No audio device, OS input, or running app involved.
#include "ShadowCore.h"
#include <algorithm>
#include <iterator>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {
static_assert(SCFXPaw == 1 && SCFXPaws == 2 && SCFXHighPing == 11 && SCFXLowPing == 12);
static_assert(SCFXRustle == 37 && SCFXTwinkle == 38 && SCFXClap == 39 && SCFXCount == 40);
struct Beat {
    double phase;
    int effect;
};
const std::vector<Beat> expected[] = {
    {},
    {{.283, SCFXRustle}, {.489, SCFXLowPing}, {.670, SCFXHighPing}},
    {{.450, SCFXClap}, {.910, SCFXPaw}},
    {{.259, SCFXPaw}, {.479, SCFXPaw}, {.791, SCFXPaws}},
    {{.366, SCFXRustle}, {.845, SCFXPaw}},
    {{.305, SCFXLeap}, {.483, SCFXTwinkle}, {.661, SCFXLand}},
    {{.428, SCFXRustle}, {.803, SCFXBoop}},
    {{.537, SCFXQuestion}, {.808, SCFXPaws}},
    {{.377, SCFXThird}, {.589, SCFXChord}},
};
int runs = 0, beats = 0;
double smallestGap = 10;

struct Stage {
    SCCompanion *actor = sc_create(47);
    SCTrickSound listener{};
    SCOptions options = sc_defaults();
    SCInput input{};
    int hz;

    Stage(const SCModel *model, int rate, bool preview = false) : hz(rate) {
        assert(actor);
        sc_use_model(actor, model);
        sc_cursor_mode(actor, 2);
        if (preview) sc_show(actor, 1, {225, 140});
        options.idleDelay = 60;
        input.pointer = {250, 330};
        input.screen = {0, 0, 1800, 900};
        input.scale = preview ? 2 : 1;
        for (int i = 0; i < rate / 2; ++i) assert(tick() == SCFXNone);
    }
    Stage(const Stage &) = delete;
    ~Stage() { sc_destroy(actor); }

    int tick(bool audible = true) {
        input.now += 1. / hz;
        sc_step(actor, options, input);
        input.pressed = 0;
        input.scroll = 0;
        if (!audible) return SCFXNone;
        double before = -1, after = -1;
        const int action = sc_motion_progress(actor, &before);
        const int cue = sc_sound_trick(actor, &listener);
        assert(cue >= SCFXNone && cue < SCFXCount);
        assert(sc_sound_trick(actor, &listener) == SCFXNone); // reading twice never doubles a tap
        assert(sc_motion_progress(actor, &after) == action && before == after);
        if (listener.kind) {
            assert(listener.kind == sc_trick_active(actor) && action == 0 && before == 0);
            assert(listener.phase >= 0 && listener.phase < 1);
        } else {
            assert(listener.phase == 0 && cue == SCFXNone);
        }
        return cue;
    }
    void start(int kind, int side) {
        sc_trick(actor, kind, side);
        assert(tick() == SCFXNone);
        assert(listener.kind == kind);
    }
    void advance(double end) {
        while (listener.phase < end) {
            tick();
            assert(listener.kind != 0);
        }
    }
};

std::vector<int> play(const SCModel *model, int kind, int hz, double speed, int side) {
    Stage stage(model, hz, side < 0);
    const double duration = sc_trick_seconds(kind);
    std::vector<int> frames;
    const auto &score = expected[kind];
    sc_trick(stage.actor, kind, side);
    for (int i = 1; i < 8 * hz; ++i) {
        const double before = stage.listener.phase;
        // The zero-speed test case changes tempo midway through the action.
        stage.options.speed = speed ? speed : before < .29 ? .5 : before < .54 ? 2. : .875;
        const int cue = stage.tick();
        if (!stage.listener.kind) {
            assert(frames.size() == score.size());
            assert(stage.tick() == SCFXNone);
            ++runs;
            return frames;
        }
        const double now = stage.listener.phase;
        assert(now > before && now - before <= stage.options.speed / (duration * hz) + 1.e-9);
        if (cue) {
            assert(frames.size() < score.size());
            const auto &hit = score[frames.size()];
            assert(hit.effect == cue && before < hit.phase && now >= hit.phase);
            if (!frames.empty()) {
                const double gap = (i - frames.back()) / double(hz);
                assert(gap >= .110);
                smallestGap = std::min(smallestGap, gap);
            }
            frames.push_back(i);
            ++beats;
        }
    }
    assert(false && "trick did not end");
    return {};
}

void restart(const SCModel *model, int kind, int hz) {
    Stage stage(model, hz);
    stage.start(kind, 1);
    stage.advance(expected[kind].front().phase);
    const auto phase = stage.listener.phase;
    const auto saved = stage.input.now;
    // The clock can deliver the same or an older timestamp after suspension.
    stage.input.now -= .1;
    assert(stage.tick() == SCFXNone && stage.listener.phase == phase);
    stage.input.now = saved;
    stage.start(kind, -1);
    assert(stage.listener.phase < phase);
    size_t next = 0;
    while (stage.listener.kind) {
        if (const int cue = stage.tick()) {
            assert(next < expected[kind].size());
            assert(cue == expected[kind][next].effect);
            ++next;
        }
    }
    assert(next == expected[kind].size());
}

void interrupt(const SCModel *model, int kind, int hz) {
    Stage stage(model, hz);
    stage.start(kind, -1);
    stage.advance(expected[kind].front().phase);
    stage.input.pressed = SCPrimary;
    for (int frame = 0; frame < 3 * hz; ++frame)
        assert(stage.tick() == SCFXNone && stage.listener.kind == 0);
}

void cutLanding(const SCModel *model, int hz) {
    for (int event = 0; event < 8; ++event) {
        Stage scene(model, hz);
        scene.start(SCTrickStarJump, 1);
        scene.advance(.62);
        switch (event) {
        case 0: scene.input.held = SCPrimary; break;
        case 1: scene.input.scroll = 20; break;
        case 2: scene.input.pointer.x += 36; break;
        case 3: sc_loading(scene.actor, SCWaitSpinner); break;
        case 4: sc_reset(scene.actor); break;
        case 5: sc_use_model(scene.actor, nullptr); break;
        case 6: sc_flourish(scene.actor, SCFlourishWave, -1); break;
        case 7: sc_trick(scene.actor, SCTrickHighFive, -1); break;
        }
        for (int frame = 0; frame < hz; ++frame) {
            const int cue = scene.tick();
            assert(cue == SCFXNone || (event == 7 && cue == SCFXClap));
            assert(scene.listener.kind != SCTrickStarJump);
            if (event == 6) assert(sc_flourish_active(scene.actor) == SCFlourishWave);
        }
    }
}

void skip(const SCModel *model, int hz) {
    Stage muted(model, hz), audible(model, hz);
    muted.start(SCTrickStarJump, 1);
    audible.start(SCTrickStarJump, 1);
    // One adapter drops samples until after the apex, the other keeps listening.
    std::vector<int> a, b;
    while (audible.listener.kind) {
        const bool hear = audible.listener.phase >= .53;
        if (const int cue = muted.tick(hear)) a.push_back(cue);
        if (const int cue = audible.tick()) b.push_back(cue);
    }
    assert((a == std::vector<int>{SCFXLand}));
    assert((b == std::vector<int>{SCFXLeap, SCFXTwinkle, SCFXLand}));
}

void otherSources(const SCModel *model) {
    Stage scene(model, 60);
    scene.start(SCTrickHeartPaws, 1);
    scene.advance(.35);
    sc_act(scene.actor, scene.options, SCIdle, .36, {250,330}, 0, scene.input.now);
    assert(sc_sound_trick(scene.actor, &scene.listener) == SCFXNone && !scene.listener.kind);
    assert(sc_sound_trick(scene.actor, nullptr) == SCFXNone);
    scene.listener = {SCTrickHeartPaws, .63};
    assert(sc_sound_trick(nullptr, &scene.listener) == SCFXNone);
    assert(!scene.listener.kind && scene.listener.phase == 0);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1 && sc_trick_count() == int(std::size(expected)) - 1);
    for (int i = 1; i < argc; ++i) {
        const std::unique_ptr<SCModel, decltype(&sc_model_close)> model(sc_model_open(argv[i]), sc_model_close);
        assert(model);
        for (int hz : {30, 60, 120}) {
            for (int kind = 1; kind <= sc_trick_count(); ++kind) {
                for (double speed : {.5, 1., 2., 0.}) {
                    auto left = play(model.get(), kind, hz, speed, 1);
                    auto right = play(model.get(), kind, hz, speed, -1);
                    assert(left == right);
                }
                interrupt(model.get(), kind, hz);
                restart(model.get(), kind, hz);
            }
            cutLanding(model.get(), hz);
            skip(model.get(), hz);
        }
        otherSources(model.get());
    }
    std::printf("%d models, %d performances, %d cue crossings. Shortest interval %.1f ms.\n",
                argc-1, runs, beats, smallestGap*1000);
}
