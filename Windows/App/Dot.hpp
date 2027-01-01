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

enum class TipShape { Dot, Diamond, Square, Spark, Bloom, Heart, Paw };
enum class TipMotion { Still, Pulse, Orbit, Spin };
// Preserve the first four stored IDs and the names used by older presets.
enum class TipTrail { Off, Glow, Stardust, PawPrints, Ribbon, ShootingStar, Comet = Glow, Stars = Stardust, Tracks = PawPrints };
enum class TipClick { Off, Ripple, Stars, Hearts, Paw, Spark = Stars };
struct CursorDecor {
    TipShape shape = TipShape::Dot;
    TipMotion motion = TipMotion::Still;
    TipTrail trail = TipTrail::Off;
    TipClick click = TipClick::Off;
    std::optional<uint32_t> ink;
    int intensity = 75;
    double strength() const { return std::clamp(intensity, 25, 100) / 100.; }
    void load(HKEY root);
    void save(HKEY root) const;
    bool operator==(const CursorDecor &) const = default;
    bool animated() const { return motion != TipMotion::Still || trail != TipTrail::Off || click != TipClick::Off; }
    bool orbit() const { return motion == TipMotion::Orbit || (shape == TipShape::Dot && motion == TipMotion::Spin); }
    bool movesTip() const { return motion == TipMotion::Pulse || (motion == TipMotion::Spin && !orbit()); }
    double pulse(double time) const {
        return time >= 0 && motion == TipMotion::Pulse ? .89 + .11 * std::cos(time * 2 * pi / 2.48) : 1.;
    }
    double turn(double time) const {
        return time >= 0 && motion == TipMotion::Spin && !orbit() ? std::fmod(time, 4.9) * 2 * pi / 4.9 : 0.;
    }
};
struct CursorPalette {
    const wchar_t *name;
    std::optional<uint32_t> rim, ink, core;
};
inline constexpr CursorPalette tipColors[] = {
    {L"Honey", {}, {}, {}}, {L"Frost", 0xf5fbff, 0x102350, 0x53dfff},
    {L"Matcha", 0xfaffec, 0x163935, 0x8aeda2}, {L"Bubblegum", 0xfff5ea, 0x6a193d, 0xff82ba},
    {L"Twilight", 0xffd672, 0x28173b, 0xf4784f}, {L"Plum", 0xede8ff, 0x361849, 0xc799ff},
    {L"Ink", 0x100c1e, 0xfffdf6, 0x211c2e}, {L"Beacon", 0x111121, 0xe8ff29, 0xffffff}
};

struct DotStyle {
    using Dye = std::optional<uint32_t>;
    static constexpr uint32_t cream = 0xfff7e6, ink = 0x1a141f, gold = 0xffba40;
    static constexpr double least = 7, most = 18, leastInner = 55, mostInner = 90;
    Dye outer, outline, inner;
    double diameter = 9, innerPercent = 80; // at 96 dots to the inch

    TextPointer text;
    ArrowStyle arrows;
    CursorDecor decor;
    // Only set on a derived desktop theme. The saved pet dot stays separate.
    int theme = -1;
    void apply(const CursorPalette &p) { outer = p.rim; outline = p.ink; inner = p.core; }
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
struct PointerTheme {
    bool enabled = false;
    int index = 0;
    double size = 10;
    bool operator==(const PointerTheme &) const = default;
    static constexpr CursorPalette choices[]{
        {L"Inkwell", 0xffffff, 0x171b26, 0x333c53}, {L"Honey", 0xfff9eb, 0x40232c, 0xffbf42},
        {L"Lagoon", 0xf2ffff, 0x093450, 0x4ae2ef},  {L"Orchid", 0xfff1ff, 0x391c4a, 0xe0a0ff},
        {L"Fern", 0xf5ffe8, 0x0e3d31, 0x90e4a2},    {L"Ember", 0xfff6df, 0x4f1827, 0xff7764}};
    DotStyle style() const {
        DotStyle s;
        const int n = s.theme = std::clamp(index, 0, int(std::size(choices)) - 1);
        s.apply(choices[n]);
        s.diameter = std::clamp(size, 8., 14.);
        s.arrows.length = std::clamp(15. + s.diameter, 20., 28.);
        s.arrows.open = n == 2 || n == 5;
        s.text.kind = n == 0 || n == 4 ? TextPointer::Beam : n == 2 ? TextPointer::Slim : TextPointer::Split;
        s.text.color = n ? s.inner : s.outline;
        s.text.height = s.arrows.length - 3;
        s.text.weight = n ? 2. : 1.65;
        return s;
    }
};
// Straight BGRA. The click point is the middle pixel at every angle.
vector<uint8_t> tipPixels(const DotStyle &, int side, double scale, double time = -1);
} // namespace win
