#pragma once
#include "Base.hpp"

namespace win {
// Inward distance and height are measured from the physical bottom corner
// in pet-size units. The fallback uses the same curve as the two GPU passes.
struct PaperArch {
    double width, lift, sink;
    double pulled() const { return ramp(.04, .38, width); }
    double tuck() const { return ramp(.134, .384, sink) * (1. - ramp(.482, .748, sink)); }
    double span() const {
        return std::min(2.26, 1.05 * width + lift * (.19 + .59 * pulled() + .27 * tuck()) -
                                  .31 * ramp(.46, .89, sink));
    }
    double depth() const { return .30 + .225 * ramp(0., .095, sink) + .966 * ramp(.119, .788, sink); }
    double shelter(double d) const {
        return ramp(.0005, .018, sink) * (1. - ramp(depth() - .08, depth() + .08, d));
    }
    struct Edge { double height, thickness; };
    Edge at(double d) const {
        const double peak = .065 + .287 * pulled() + .205 * ramp(.12, .62, sink);
        const double t = std::clamp((d - peak) / std::max(.002, span() - peak), 0., 1.);
        const double left = std::clamp((peak - d) / std::max(.01, peak), 0., 1.);
        const double crest = (1. - .118 * left * left) * (1. - t * t * (3. - 2. * t));
        const double lip = lift * crest * (.952 - .207 * ramp(.18, .99, lift) - .310 * ramp(.062, .56, sink));
        const double u = (d - .957) / .412;
        const double support = .249 * lift * tuck() * std::exp2(-u * u) * (1. - ramp(.63, 1., t));
        return {lip + support, lift * (.084 + .095 * left + .038 * (1. - t)) * (1. - t * t)};
    }
};
} // namespace win
