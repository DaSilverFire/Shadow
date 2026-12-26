#pragma once
// What a pet can be given of one's own: colours for his coat, his eyes and his toe beans, something
// to wear around his neck, on his head, before his eyes and on his back, clothes, and another shape
// for his ears, his face, his tail and his markings. Colours are 0xRRGGBB. Whatever isn't chosen stays the way he was made. The
// counterpart of PetFinish and PetWardrobe.swift.
#include "Racks.hpp"
#include <optional>

namespace win {
struct Finish {
    enum Ears : uint32_t { OwnEars, Short, Tall, Tilted };
    enum Tail : uint32_t { OwnTail, Slim, Plume, Brush };
    enum Face : uint32_t { OwnFace, Round, Narrow };
    enum Marks : uint32_t { OwnMarks, Socks, Blaze, Spots };
    using Dye = std::optional<uint32_t>;
    static constexpr uint32_t red = 0xe84850;

    Dye coat, eyes, otherEye, beans;
    Wear wear = Wear::none;
    Pattern pattern = Pattern::edge;
    Charm charm = Charm::disc;
    uint32_t fabric = red;
    Hat hat = Hat::none;
    Clothes clothes = Clothes::none;
    Eyewear glasses = Eyewear::none;
    Back back = Back::none;
    Dye hatDye, clothDye, glassDye, backDye; // or the colour it comes in
    Ears ears = OwnEars;
    Tail tail = OwnTail;
    Face face = OwnFace;
    Marks marks = OwnMarks;
    Dye markDye;

    bool operator==(const Finish &) const = default;
    /// Nothing of all this can be seen.
    bool plain() const {
        return !coat && !eyes && !otherEye && !beans && wear == Wear::none && hat == Hat::none && clothes == Clothes::none && glasses == Eyewear::none &&
               back == Back::none && ears == OwnEars && tail == OwnTail && face == OwnFace && marks == OwnMarks;
    }
    /// He reaches higher than others.
    bool tall() const { return hat != Hat::none || ears == Tall; }
    /// The colours of what he has on, which come along with it as long as nobody has chosen others.
    uint32_t hatColour() const { return hatDye.value_or(racks::hats[size_t(hat)].dye); }
    uint32_t clothColour() const { return clothDye.value_or(racks::clothes[size_t(clothes)].dye); }
    uint32_t glassColour() const { return glassDye.value_or(racks::glasses[size_t(glasses)].dye); }
    uint32_t backColour() const { return backDye.value_or(racks::backs[size_t(back)].dye); }
    static constexpr uint32_t cream = 0xffefcf; // of markings
    static Finish christmas(ChristmasLook);
    /// The same one in these clothes. His colours, ears and markings stay as they are.
    Finish in(const Finish &outfit) const {
        Finish f = *this;
        f.wear = outfit.wear, f.pattern = outfit.pattern, f.charm = outfit.charm, f.fabric = outfit.fabric;
        f.hat = outfit.hat, f.clothes = outfit.clothes, f.glasses = outfit.glasses, f.back = outfit.back;
        f.hatDye = outfit.hatDye, f.clothDye = outfit.clothDye, f.glassDye = outfit.glassDye, f.backDye = outfit.backDye;
        return f;
    }
    static std::array<float, 3> rgb(uint32_t v) { return {float(v >> 16 & 255) / 255, float(v >> 8 & 255) / 255, float(v & 255) / 255}; }
};

/// Whatever doesn't lie flat on him: a bow, a tag, a hat, glasses, a backpack, the hood of a coat. Each
/// piece sits on one of his bones, so it needs no movements of its own.
struct Trim {
    vector<SCVertex> vertices;
    vector<uint32_t> indices;
    /// Cut to this one, as each has a chest of another depth, a head of another height and eyes in
    /// another place. Empty if there is none.
    static Trim make(const Finish &, const SCMesh &, const wstring &who);
    /// For these he needs another one.
    static bool same(const Finish &a, const Finish &b) {
        return a.wear == b.wear && a.charm == b.charm && a.hat == b.hat && a.clothes == b.clothes && a.glasses == b.glasses && a.back == b.back;
    }

    struct Point {
        float x, y, z;
        constexpr Point(float x, float y, float z) : x(x), y(y), z(z) {}
        constexpr explicit Point(float all) : x(all), y(all), z(all) {}
        Point operator+(Point o) const { return {x + o.x, y + o.y, z + o.z}; }
        Point operator-(Point o) const { return {x - o.x, y - o.y, z - o.z}; }
        Point operator*(Point o) const { return {x * o.x, y * o.y, z * o.z}; }
        Point operator*(float f) const { return {x * f, y * f, z * f}; }
        friend Point operator*(float f, Point p) { return p * f; }
        Point cross(Point o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
        float length() const { return std::sqrt(x * x + y * y + z * z); }
        Point normal() const { return *this * (1 / std::max(1e-12f, length())); }
    };

  protected:
    using Shape = std::function<Point(float, float, float)>;
    /// Where a piece is put: a place on one bone, how large it is there, and how it leans. Before him is
    /// negative y.
    struct Mount {
        uint8_t bone;
        Point at;
        float scale = 1, tilt = 0, pitch = 0;
        Point point(Point) const;
    };
    /// More of what a round piece can be: turned to the side and about its upright, and towards a box.
    struct Turned {
        float tilt = 0, yaw = 0, box = 1;
        int steps = 18;
    };
    static float raised(float v, float power);
    void loft(uint8_t bone, int steps, int rings, Ink, const Shape &);
    void oval(const Mount &, Ink, Point middle, Point radius, Turned);
    void oval(const Mount &m, Ink i, Point middle, Point radius) { oval(m, i, middle, radius, {}); }
    void bead(const Mount &, Ink, Point middle, float radius, int steps = 14);
    void rod(const Mount &, Ink, Point from, Point to, float radius);
    /// A thin tube along a line that ends where it begins. What is inside of it can still be seen.
    void loop(const Mount &, Ink, float radius, int steps, bool flat, const std::function<Point(float)> &line);
    /// A star or a heart of enamel, which looks ahead.
    void pin(const Mount &, Ink, Point middle, float radius, bool heart = false);
};
} // namespace win
