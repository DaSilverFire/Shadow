// One deterministic take from the live engine. Use the same impact clock
// and the same coat swatch as Metal. A rehearsal never observes a window.
#include "ShadowCore.h"
#include <cstdio>

int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    auto *model = sc_model_open(argv[1]);
    if (!model)
        return 2;
    SCCompanion *c = sc_create(1234);
    if (!c) {
        sc_model_close(model);
        return 3;
    }
    sc_use_model(c, model);
    sc_cursor_mode(c, 2);
    SCInput input{};
    input.pointer = {640, 440};
    input.scale = 1;
    input.screen = {0, 0, 1400, 900};
    auto options = sc_defaults();
    options.idleDelay = 8;
    std::printf("%u\n", sc_model_ink(model));
    for (int i = -48; i <= 102; ++i) {
        input.now = (i + 48.) / 60;
        if (i == 0)
            sc_pop(c);
        sc_step(c, options, input);
        if (i < -18)
            continue;
        SCPortrait shot{};
        sc_portrait(c, &shot);
        std::printf("%d %d %.9g %.9g %.9g\n", i + 19, shot.boneCount, shot.yaw, shot.impactAge, shot.impactAlpha);
        for (int j = 0; j < shot.boneCount; ++j) {
            for (float x : shot.skin[j])
                std::printf("%.9g ", x);
            std::puts("");
        }
    }
    sc_destroy(c);
    sc_model_close(model);
}
