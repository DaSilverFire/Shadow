// The renderer expands a drawing copy. The pet's authored clips and contact
// skeleton are also used by other clients and must stay byte-identical.
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using shadow::V3;
V3 at(const float *m, V3 v = {}) {
    const auto row = [&](int i) { return m[i]*v.x + m[i+1]*v.y + m[i+2]*v.z + m[i+3]; };
    return {row(0), row(4), row(8)};
}

void check(const SCModel &model, const SCVertex *vertices) {
    SCMuzzleMesh view{};
    const int count = model.mesh.vertexCount;
    assert(!sc_muzzle_make(&model, vertices, count-1, &view));
    auto *modelHead = sc_muzzle_make(&model, vertices, count, &view);
    if (!model.dog) {
        assert(!modelHead && !view.vertices && !view.indices);
        return;
    }
    assert(modelHead && view.vertices && view.indices);
    auto expected = !std::strcmp(model.name,"Lotus") ? SCMouthAxolotl :
                    !std::strcmp(model.name,"Kiwi") ? SCMouthGecko :
                    !std::strcmp(model.name,"Shelly") ? SCMouthTurtle :
                    (!std::strcmp(model.name,"Oat") || !std::strcmp(model.name,"Clove")) ?
                        SCMouthCapybara : SCMouthStandard;
    assert(view.fit.profile == expected);
    assert(view.headCount >= int(model.mesh.parts[2].count));
    assert(view.mouthCount > 0 && view.mouthCount % 3 == 0);
    bool chin = false, tip = false;
    for (int j = 0; j < view.headCount + view.mouthCount; ++j) {
        const auto index = view.indices[j];
        assert(index < uint32_t(view.vertexCount));
        const auto &v = view.vertices[index];
        int sum = 0;
        for (int k = 0; k < 4; ++k) {
            assert(v.bones[k] < SCBoneLimit);
            sum += v.weights[k];
            if (v.bones[k] == 48 && v.weights[k] > 240 && j < view.headCount)
                chin = true;
            if (v.bones[k] == SCBoneLimit - 1 && v.weights[k] > 240 && j >= view.headCount)
                tip = true;
        }
        assert(sum == 255);
        for (float x : v.position)
            assert(std::isfinite(x));
        for (float x : v.normal)
            assert(std::isfinite(x));
    }
    assert(chin && tip);
    auto sample = [&](float open, float articulation) {
        SCPortrait p{};
        p.boneCount = 48;
        p.skin[5][0] = p.skin[5][5] = p.skin[5][10] = 1;
        p.face.jaw = open;
        p.face.articulation = articulation;
        const auto source = p;
        sc_muzzle_pose(view.fit, &p);
        assert(p.boneCount == SCBoneLimit);
        assert(!std::memcmp(source.skin, p.skin, 48*12*sizeof(float)));
        assert(!std::memcmp(&source.face, &p.face, sizeof(SCFace)));
        for (int i = 48; i < SCBoneLimit; ++i)
            for (float x : p.skin[i])
                assert(std::isfinite(x));
        return p;
    };
    SCPortrait back{};
    back.boneCount = 48;
    back.skin[5][0] = back.skin[5][5] = back.skin[5][10] = 1;
    back.yaw = 3.141592653589793;
    back.face.jaw = .82f;
    back.face.joy = 1;
    sc_muzzle_pose(view.fit,&back);
    const auto hidden = sample(0,0);
    for (int j=48;j<SCBoneLimit;j++)
        for(int i=0;i<12;i++) assert(back.skin[j][i]==hidden.skin[j][i]);
    assert(back.face.jaw == .82f);
    const V3 chinPoint{0, view.fit.tipY+.025, 1.169};
    const auto rest = sample(0, 0), pant = sample(.82f, 0);
    assert(length(at(rest.skin[48], chinPoint) - chinPoint) < 1.e-5);
    if (view.fit.profile) {
            assert(at(pant.skin[48], chinPoint).z < chinPoint.z - .072);
            assert(at(pant.skin[63]).y > view.fit.tipY);
            assert(at(sample(.82f,1).skin[63]).y > view.fit.tipY);
            const bool flick = at(sample(.82f,-1).skin[63]).y < view.fit.tipY;
            assert(flick == (view.fit.profile==SCMouthGecko));
        } else {
        assert(at(pant.skin[48], chinPoint).z < chinPoint.z - .12);
        assert(at(rest.skin[63]).y > view.fit.tipY);
        assert(at(pant.skin[63]).y < view.fit.tipY - .04);
        assert(at(pant.skin[63]).z < at(pant.skin[48], chinPoint).z - .03);
        assert(at(sample(.82f, 1).skin[63]).y > view.fit.tipY);
        assert(at(sample(.82f, -1).skin[63]).z > at(pant.skin[63]).z + .09);
    }
    // Sweep the whole range including the point where the tongue emerges.
    for (float voice : {-1.f, 0.f, .53f, 1.f}) {
        auto previous = sample(0, voice);
        for (int i = 1; i <= 120; ++i) {
            const auto p = sample(i/120.f, voice);
            assert(at(p.skin[48], chinPoint).z <= at(previous.skin[48], chinPoint).z + 1.e-6);
            for (int b = 49; b < 64; ++b)
                assert(length(at(p.skin[b]) - at(previous.skin[b])) < .02);
            previous = p;
        }
    }
    sc_muzzle_free(modelHead);
}

void call(const SCModel &m) {
    check(m, m.mesh.vertices);
    if (!m.dog)
        return;
    for (int index = 1; index <= sc_look_count(); ++index) {
        if (std::strcmp(sc_look_info(index).base, m.name))
            continue;
        std::vector<SCVertex> changed(m.mesh.vertexCount);
        assert(sc_model_look(&m, index, 0x365d63, changed.data(), m.mesh.vertexCount));
        check(m, changed.data());
    }
    std::printf("%s and fitted looks, chin arc, pant, call, tongue sweep and original joints passed\n", m.name);
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        call(*m);
    }
}
