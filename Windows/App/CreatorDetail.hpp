#pragma once
#include "Base.hpp"

namespace win {
// Opaque enamel is attached to a slot, independent of any particular part.
// Removing or temporarily covering the accessory keeps the editable marks.
struct EnamelMark {
    int mount = SCWearCollar, shape = 0, x = 0, y = 0, size = 100, color = 0xf8bc39;
    bool operator==(const EnamelMark &) const = default;
    SCDecal native() const { return {mount, shape, x, y, size, color}; }
};

// Left means the pet's left (+X). A color of -1 selects the original
// material. Black (0) is a real color, even on an otherwise neutral design.
struct CreatorDetail {
    int eyeL = 0, eyeR = 0, pupil = 0, brow = 0, lash = 0, browColor = -1;
    int earL = 0, earR = 0, lengthL = 0, lengthR = 0, tiltL = 0, tiltR = 0;
    int fur = 0, earTufts = 0, cheekTufts = 0, mane = 0, hair = 0;
    int furColor = -1, hairColor = -1, bounce = 0;
    vector<EnamelMark> decals;

    bool operator==(const CreatorDetail &) const = default;
    bool empty() const { return *this == CreatorDetail{}; }
    bool ears() const { return earL || earR || lengthL || lengthR || tiltL || tiltR; }
    bool furStyle() const { return fur || earTufts || cheekTufts || mane || hair; }
    bool faceStyle() const { return eyeL || eyeR || pupil || brow || lash; }
    SCStudioDetail native() const {
        return {eyeL,  eyeR,  pupil, brow,     lash,       browColor, earL, earR,     lengthL,   lengthR,
                tiltL, tiltR, fur,   earTufts, cheekTufts, mane,      hair, furColor, hairColor, bounce};
    }
    bool valid() const {
        if (decals.size() > SCDecalLimit)
            return false;
        std::array<SCDecal, SCDecalLimit> ink;
        for (size_t i = 0; i < decals.size(); ++i)
            ink[i] = decals[i].native();
        return sc_detail_valid(native(), decals.empty() ? nullptr : ink.data(), int(decals.size())) != 0;
    }
    // Only these fields can change the fitted coat. Accessory drags and
    // changes of dye must not invalidate the brush projection or muzzle.
    CreatorDetail fit() const {
        CreatorDetail d;
        d.earL = earL;
        d.earR = earR;
        d.lengthL = lengthL;
        d.lengthR = lengthR;
        d.tiltL = tiltL;
        d.tiltR = tiltR;
        d.fur = fur;
        return d;
    }
};
} // namespace win
