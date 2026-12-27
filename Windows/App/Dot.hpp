#pragma once
// How the dot looks that marks where a click goes: a pale disc, on it a dark line, and gold in the
// middle, unless somebody has chosen other colours or another size. It belongs to the pointer, not
// to a pet. The counterpart of DotStyle in PointerMark.swift.
#include "Base.hpp"
#include <optional>

namespace win {
/// A choice of mouse marks over text. Windows and the editor still own the insertion caret.
struct TextPointer {
    enum Kind { Dot, Beam, Slim, Split, Ring } kind = Dot;
    std::optional<uint32_t> color;
    double height = 20, weight = 1.5;
    bool operator==(const TextPointer &) const = default;
    bool beam() const { return kind >= Beam && kind <= Split; }
    double length() const { return std::clamp(height, 14., 32.); }
    double width() const { return std::clamp(weight, 1., 3.); }
};

class TextMouse {
    POINT last{LONG_MIN, LONG_MIN};
    std::optional<uint32_t> count;
    bool selecting = false, hidden = false;

  public:
    enum class Phase { Plain, Hover, Selecting, Hidden };
    Phase sample(POINT p, bool text, std::optional<uint32_t> keys, uint32_t held, uint32_t pressed = 0, bool scrolled = false) {
        const bool moved = p.x != last.x || p.y != last.y || held || pressed || scrolled;
        const bool typed = count && keys && *count != *keys;
        last = p;
        count = keys;
        // Selection follows a held button across the boundary of a field, even across a monitor.
        selecting = (held & SCPrimary) && (selecting || text);
        hidden = !moved && keys && text && (typed || hidden);
        return selecting ? Phase::Selecting : !text ? Phase::Plain : hidden ? Phase::Hidden : Phase::Hover;
    }
};

struct ArrowStyle {
    double length = 24;
    bool open = false, titleBars = true;
    bool operator==(const ArrowStyle &) const = default;
    double span() const { return std::clamp(length, 20., 28.); }
};

struct DotStyle {
    using Dye = std::optional<uint32_t>;
    static constexpr uint32_t cream = 0xfff7e6, ink = 0x1a141f, gold = 0xffba40;
    static constexpr double least = 7, most = 18, leastInner = 55, mostInner = 90;
    Dye outer, outline, inner;
    double diameter = 9, innerPercent = 80; // at 96 dots to the inch

    TextPointer text;
    ArrowStyle arrows;
    double textScale(bool selecting) const {
        return std::clamp(1.44 * radius(), 6., 9.) * (selecting ? .68 : 1.) / (2 * radius());
    }
    bool operator==(const DotStyle &) const = default;
    double radius() const { return std::clamp(diameter, least, most) / 2; }
    double innerRadius() const { return radius() * std::clamp(innerPercent, leastInner, mostInner) / 100; }
    double line() const { return std::min(innerRadius() * .45, 1.2 * radius() / 4.5); }
    /// The pale one lets a little through, as long as it is that.
    double rim() const { return outer ? 1 : .95; }
};
} // namespace win
