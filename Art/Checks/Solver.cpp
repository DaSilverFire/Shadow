// Compare native poses with Blender's independent forward kinematics.
// The references come from live.py --check-all NAME-poses.bin.
#include "Model.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

namespace {
template <class T> void readValue(std::ifstream &input, T &value) {
    input.read(reinterpret_cast<char *>(&value), sizeof(value));
    assert(input);
}
void verify(const SCModel &model, const std::string &reference) {
    std::ifstream input(reference, std::ios::binary);
    assert(input);
    uint32_t poses, count;
    readValue(input, poses);
    readValue(input, count);
    assert(count == uint32_t(model.rig.count) && poses > 0);
    // The live mesh omits prop bones. AppKit handles yarn and the sparks.
    // Compare every joint with a nonzero weight on the shipped skin.
    bool used[SCBoneLimit]{};
    for (int i = 0; i < model.mesh.vertexCount; ++i) {
        const auto &vertex = model.mesh.vertices[i];
        for (int j = 0; j < 4; ++j)
            if (vertex.weights[j])
                used[vertex.bones[j]] = true;
    }
    unsigned active = 0;
    for (uint32_t i = 0; i < count; ++i)
        active += used[i];
    assert(active > 0);
    double worst = 0;
    int worstRow = -1, worstBone = -1;
    for (uint32_t i = 0; i < poses; ++i) {
        uint32_t sample;
        readValue(input, sample);
        int clip = 0;
        while (clip + 1 < SCClipCount && int(sample) >= model.clips[clip + 1].first)
            ++clip;
        const auto &c = model.clips[clip];
        const int index = int(sample) - c.first;
        assert(index >= 0 && index < c.frames);
        shadow::Bones bones;
        shadow::solve(model.rig, model.at(clip, double(index) / (c.frames - 1)), bones);
        for (uint32_t n = 0; n < count; ++n) {
            float blender[4][4];
            readValue(input, blender);
            if (!used[n])
                continue;
            const auto &b = bones[n];
            const shadow::V3 columns[] = {b.axes.x * b.stretch.x, b.axes.y * b.stretch.y,
                                          b.axes.z * b.stretch.z, b.at};
            for (int j = 0; j < 4; ++j) {
                const auto p = columns[j];
                const double actual[] = {p.x, p.y, p.z};
                for (int k = 0; k < 3; ++k) {
                    const double error = std::abs(blender[k][j] - actual[k]);
                    assert(std::isfinite(error));
                    if (error > worst) {
                        worst = error;
                        worstBone = int(n);
                        worstRow = int(sample);
                    }
                }
            }
        }
    }
    assert(input.peek() == std::ifstream::traits_type::eof());
    std::printf("%s  ·  %u poses, %u skinned bones, maximum error %.8f at row %d bone %d\n", model.name,
                poses, active, worst, worstRow, worstBone);
    std::fflush(stdout);
    assert(worst < .0015);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 2);
    for (int i = 2; i < argc; ++i) {
        auto pet = SCModel::open(argv[i]);
        assert(pet);
        verify(*pet, std::string(argv[1]) + "/" + pet->name + "-poses.bin");
    }
}
