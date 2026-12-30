#pragma once
#include "Pets.hpp"

namespace win {
// Additional space in model units for the new geometry. Measure the full
// excursion of an accessory once, so a moving curl cannot pump the camera.
// Ordinary presets keep the camera used when those designs were saved.
struct StudioBounds {
    double crown = 0, sides = 0, back = 0;
    bool operator==(const StudioBounds &) const = default;

    static StudioBounds forPet(const Cat &cat) {
        StudioBounds extra;
        if (!cat.finish.creator || cat.imported)
            return extra;
        const auto &d = cat.finish.creator->detail;
        if (d.empty())
            return extra;
        // The two tips can have different lengths and folds. A laid-back
        // ear needs room to the side even though its top is lower.
        const auto ear = [&](int shape, int length, int tilt) {
            const double rise = (shape == 1 ? .114 : 0.) + std::max(0, length) * .00194;
            extra.crown = std::max(extra.crown, rise + d.earTufts * .00154);
            extra.sides = std::max(extra.sides, (shape == 4 ? .18 : 0.) + std::max(0, tilt) * .0013 +
                                                    d.earTufts * .0011);
        };
        ear(d.earL, d.lengthL, d.tiltL);
        ear(d.earR, d.lengthR, d.tiltR);
        const int hair = d.hair && !cat.finish.coversHair() ? d.hair : 0;
        if (hair)
            extra.crown = std::max(extra.crown, hair == 2 || hair == 4 ? .22 : .14);
        extra.sides = std::max({extra.sides, d.mane ? .21 : 0., hair == 3 ? .20 : 0.,
                                d.cheekTufts * .00125 + d.fur * .00078});
        // A decal by itself never changes framing. Only visible moving
        // mounts contribute, independently of their paint colors.
        if (d.bounce)
            for (const auto &part : cat.finish.creator->parts) {
                if (cat.finish.coversMount(part.mount))
                    continue;
                const double reach = d.bounce * .0008 + std::max(0, part.size - 100) * .002;
                if (part.mount == SCWearHat)
                    extra.crown = std::max(extra.crown, reach + std::max(0, part.y) * .0014);
                else if (part.mount == SCWearGlasses)
                    extra.sides = std::max(extra.sides, reach + std::abs(part.x) * .001);
                else if (part.mount == SCWearBackpack)
                    extra.back = std::max(extra.back, reach);
            }
        return extra;
    }
};
} // namespace win
