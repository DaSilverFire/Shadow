// Check every vertex, including inlaid contact pads. The low point of
// an upside-down turtle is on its shell. A rolling axolotl can rest on a gill.
#include "ShadowCore.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
struct Vertex {
    float a[4][4];
    int bone[4];
};
int main(int argc, char **argv) {
    if (argc < 3)
        return 2;
    int phases = std::atoi(argv[1]);
    assert(phases >= 1);
    int fail = 0, checked = 0;
    bool rapid = std::strcmp(argv[2], "--rapid") == 0;
    if (rapid && argc < 4)
        return 2;
    for (int a = rapid ? 3 : 2; a < argc; a++) {
        SCModel *m = sc_model_open(argv[a]);
        assert(m);
        auto mesh = sc_model_mesh(m);
        std::vector<Vertex> list[4];
        for (int i = 0; i < mesh.vertexCount; i++) {
            auto v = mesh.vertices[i];
            Vertex w{};
            int n = 0;
            for (int j = 0; j < 4; j++)
                if (v.weights[j]) {
                    float u = v.weights[j] / 255.f;
                    for (int q = 0; q < 3; q++)
                        w.a[n][q] = u * v.position[q];
                    w.a[n][3] = u;
                    w.bone[n++] = v.bones[j];
                }
            assert(n > 0);
            list[n - 1].push_back(w);
        }
        for (int c = 0; c < SCClipCount; c++) {
            if (rapid && c != SCSpin && c != SCCoin && c != SCTimber && c != SCRoll && c != SCBelly &&
                c != SCTeeter && c != SCTrip)
                continue;
            checked++;
            float lowest = 1000.f;
            printf("%s %d %s", argv[a], c, sc_clip(c).key);
            for (int s = 0; s <= phases; s++) {
                SCPortrait p{};
                sc_model_portrait(m, c, double(s) / phases, 0, 72, &p);
                float low = 1000.f;
                for (int n = 0; n < 4; n++)
                    for (const auto &v : list[n]) {
                        float z = 0.f;
                        for (int j = 0; j <= n; ++j) {
                            auto x = v.a[j];
                            auto y = p.skin[v.bone[j]] + 8;
                            z += x[0] * y[0] + x[1] * y[1] + x[2] * y[2] + x[3] * y[3];
                        }
                        assert(std::isfinite(z));
                        low = std::min(z, low);
                    }
                lowest = std::min(lowest, low);
                printf(" %.6f", low);
            }
            printf("\n");
            fflush(stdout);
            if (lowest < 0)
                ++fail;
        }
        sc_model_close(m);
    }
    fprintf(stderr, "%d clips, %d poses per clip, %d crossed the floor.\n", checked, phases + 1, fail);
    return fail ? 1 : 0;
}
