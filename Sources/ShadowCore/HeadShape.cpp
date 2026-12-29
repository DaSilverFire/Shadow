#include "Model.hpp"

// Scale the final skinned head around its own pivot. Eyes, lids and a hinged
// muzzle share the same transform. No change to the motion or attachment rig.
void sc_shape_head(const SCModel *model, int32_t head, int32_t ears, SCPortrait *p) {
    if (!p || !model || (!head && !ears) || p->boneCount < 17 || p->boneCount > SCBoneLimit)
        return;
    const auto &r = model->rig;
    const auto locate = [&](int bone, shadow::V3 rest) {
        const float *matrix = p->skin[bone];
        const auto at = [&](int i) { return matrix[i]*rest.x+matrix[i+1]*rest.y+matrix[i+2]*rest.z+matrix[i+3]; };
        return std::array<double,3>{at(0), at(4), at(8)};
    };
    const auto grow = [&](int first, int last, const std::array<double,3> &center, double scale) {
        if (scale == 1.) return;
        for (int bone=first; bone<=last && bone<p->boneCount; ++bone)
            for (int i=0; i<3; ++i) {
                auto *row = p->skin[bone] + i*4;
                for (int n=0;n<3;++n) row[n] = float(row[n]*scale);
                row[3] = float(center[i]+(row[3]-center[i])*scale);
            }
    };
    const auto origin = locate(r.head,r.rest[r.head].at);
    const double ratio = 1 + std::clamp(head,-100,100)*.001;
    grow(5,16,origin,ratio);
    if (model->dog && p->boneCount == SCBoneLimit)
        grow(48,SCBoneLimit-1,origin,ratio);
    if (ears)
        for (const int bone : r.ear)
            grow(bone,bone,locate(bone,r.rest[bone].at),1 + std::clamp(ears,-100,100)*.002);
}
