// Sample the same live trick the two desktops draw, including the little signs.
// Text output goes to bake.py. Nothing about the desktop is observed here.
#include "ShadowCore.h"
#include <cstdio>

int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    auto *model = sc_model_open(argv[1]);
    SCCompanion *c = sc_create(1234);
    if (!model || !c)
        return 2;
    sc_use_model(c, model);
    sc_cursor_mode(c, 2);
    SCInput input{};
    input.pointer = {640, 440};
    input.scale = 1;
    input.screen = {0, 0, 1400, 900};
    auto options = sc_defaults();
    options.idleDelay = 8;
    for (int i = -48; i <= 91; ++i) {
        input.now = (i + 48.) / 60;
        if (i == 0)
            sc_pop(c);
        sc_step(c, options, input);
        if (i < -18)
            continue;
        SCPortrait shot{};
        sc_portrait(c, &shot);
        const double width = sc_tile_for_size(options.size) / shot.span;
        std::printf("%d %d %d %.12g %.12g %.12g %.12g\n", i + 19, shot.boneCount, shot.markCount,
                    shot.yaw, shot.elevation, width, sc_pivot_y());
        for (int j = 0; j < shot.boneCount; ++j) {
            for (float x : shot.skin[j])
                std::printf("%.9g ", x);
            std::puts("");
        }
        for (int j = 0; j < shot.markCount; ++j) {
            const auto &s = shot.marks[j];
            const char *kind = s.kind == SCMarkStar ? "Star" : s.kind == SCMarkPuff ? "Puff" : "Quiver";
            std::printf("%s %.8g %.8g %.8g %.8g %.8g %d %.8g\n", kind, s.at.x / shot.span,
                        -s.at.y / shot.span, s.size / shot.span, -s.angle, s.alpha, s.behind, s.squash);
        }
    }
    sc_destroy(c);
    sc_model_close(model);
}
