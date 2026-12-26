#pragma once
// How the dot looks that marks where a click goes: a pale disc, on it a dark line, and gold in the
// middle, unless somebody has chosen other colours or another size. It belongs to the pointer, not
// to a pet. The counterpart of DotStyle in PointerMark.swift.
#include "Base.hpp"
#include <optional>

namespace win {
struct DotStyle {
    using Dye = std::optional<uint32_t>;
    static constexpr uint32_t cream = 0xfff7e6, ink = 0x1a141f, gold = 0xffba40;
    static constexpr double least = 7, most = 18, leastInner = 55, mostInner = 90;
    Dye outer, outline, inner;
    double diameter = 9, innerPercent = 80; // at 96 dots to the inch

    bool operator==(const DotStyle &) const = default;
    double radius() const { return std::clamp(diameter, least, most) / 2; }
    double innerRadius() const { return radius() * std::clamp(innerPercent, leastInner, mostInner) / 100; }
    double line() const { return std::min(innerRadius() * .45, 1.2 * radius() / 4.5); }
    /// The pale one lets a little through, as long as it is that.
    double rim() const { return outer ? 1 : .95; }
};
} // namespace win
