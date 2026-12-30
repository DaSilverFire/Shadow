#include "CreatorDesign.hpp"

namespace win {
bool WearPart::valid() const {
    const auto within = [](int i) { return i >= -100 && i <= 100; };
    return mount >= SCWearHat && mount <= SCWearBackpack && shape >= SCWearBase && shape <= SCWearBand &&
           color >= 0 && color <= 0xffffff && within(x) && within(y) && within(depth) && size >= 50 &&
           size <= 160 && tilt >= -180 && tilt <= 180;
}
bool BrushMark::valid() const {
    return triangle >= 0 && u >= 0 && u <= 1 && v >= 0 && v <= 1 && u + v <= 1.00001 &&
           radius >= .008 && radius <= .45 && softness >= 0 && softness <= 1 && opacity >= 0 && opacity <= 1 &&
           std::abs(angle) <= double(float(pi)) && color >= 0 && color <= 0xffffff && shape >= 0 && shape <= 3 &&
           layer >= 0 && layer < CreatorDesign::layers;
}
bool CreatorDesign::valid() const {
    if (!detail.valid() || !expressions.valid() || dabs.size() > markLimit ||
        (topology == 0) != dabs.empty() || parts.size() > SCWearLimit)
        return false;
    for (const int n : face.values)
        if (n < -100 || n > 100) return false;
    bool base[SCWearBackpack + 1]{};
    for (const auto &part : parts) {
        if (!part.valid() || (part.shape == SCWearBase && base[part.mount])) return false;
        if (part.shape == SCWearBase) base[part.mount] = true;
    }
    return std::all_of(dabs.begin(), dabs.end(), [](const auto &d) { return d.valid(); });
}
bool CreatorDesign::paint(SCPaintSurface *surface, vector<uint8_t> &pixels, int count) const {
    if (!surface || count <= 0 || dabs.size() > markLimit) return false;
    vector<SCDab> ink;
    ink.reserve(dabs.size());
    for (const auto &mark : dabs) ink.push_back(mark.native());
    pixels.resize(size_t(count) * 4);
    return sc_paint_apply(surface, ink.data(), int(ink.size()), pixels.data(), count) != 0;
}
} // namespace win
