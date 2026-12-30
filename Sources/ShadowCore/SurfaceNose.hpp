#pragma once
#include "Model.hpp"
#include <cstring>

namespace shadow {
// These sculpts have painted nostrils. Part 3 provides a hidden reference
// for the jaw solver, so the selectable nose belongs to the skin of part 2.
struct SurfaceNose {
    double height=0, halfWidth=0;
    explicit operator bool() const { return height>0; }
    static SurfaceNose forModel(const SCModel &m) {
        const double z=m.rig.rest[m.rig.head].at.z;
        if (m.species==SCSpeciesOtter && !std::strcmp(m.name,"Lotus")) return {z-.097,.16};
        if (m.species==SCSpeciesFerret && !std::strcmp(m.name,"Kiwi")) return {z-.118,.20};
        if (m.species==SCSpeciesGuineaPig) {
            if (!std::strcmp(m.name,"Shelly")) return {z-.143,.15};
            if (!std::strcmp(m.name,"Oat") || !std::strcmp(m.name,"Clove")) return {z+.027,.22};
        }
        return {};
    }
};
}
