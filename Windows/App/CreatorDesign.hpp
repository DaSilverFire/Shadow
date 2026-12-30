#pragma once
#include "Base.hpp"
#include "CreatorDetail.hpp"
#include "Expressions.hpp"

namespace win {
// Store editable values, never the fitted mesh. A completed drawing is shared
// by the desktop, editor snapshots and lookbook instead of copied every frame.
struct FacePlan {
    enum Index { Cheeks, Width, Length, Nose, Spacing, Scale, Height, Spread, Tilt, Count };
    static constexpr std::array<const char *, Count> keys{
        "cheeks", "muzzleWidth", "muzzleLength", "nose", "eyeSpacing", "eyeSize", "eyeHeight", "earSpread", "earTilt"};
    std::array<int, Count> values{};
    int &operator[](int n) { return values[n]; }
    int operator[](int n) const { return values[n]; }
    bool operator==(const FacePlan &) const = default;
    bool empty() const { return *this == FacePlan{}; }
    SCCreatorFace native() const {
        const auto &a = values;
        return {a[Cheeks], a[Width], a[Length], a[Nose], a[Spacing], a[Scale], a[Height], a[Spread], a[Tilt]};
    }
};
struct WearPart {
    int mount = SCWearCollar, shape = SCWearBase, color = 0x243d69;
    int x = 0, y = 0, depth = 0, size = 100, tilt = 0;
    bool operator==(const WearPart &) const = default;
    SCWearPart native() const { return {mount, shape, color, x, y, depth, size, tilt}; }
    bool valid() const;
};
struct BrushMark {
    static constexpr double pi = 3.141592653589793;
    int triangle = -1;
    // Keep the exact file coordinates through edits on a different platform.
    // Convert to the engine's float representation only for rendering.
    double u = 0, v = 0, radius = .07, softness = 0, opacity = 1, angle = 0;
    int color = 0xffefcf, shape = 0, layer = 0;
    bool mirror = false, erase = false;
    bool operator==(const BrushMark &) const = default;
    SCPaintHit hit() const { return {triangle, float(u), float(v)}; }
    void move(SCPaintHit h) { triangle = h.triangle; u = h.u; v = h.v; }
    SCDab native() const {
        return {hit(), float(radius), float(softness), float(opacity), float(angle), color, shape, mirror, erase, layer};
    }
    bool valid() const;
};
struct CreatorDesign {
    static constexpr int markLimit = 4096, layers = 4;
    uint64_t topology = 0;
    FacePlan face;
    vector<BrushMark> dabs;
    vector<WearPart> parts;
    FaceArt expressions;
    CreatorDetail detail;
    bool operator==(const CreatorDesign &) const = default;
    int recipeVersion() const {
        if (!detail.empty()) return 4;
        if (!expressions.empty()) return 3;
        return face.empty() && dabs.empty() && parts.empty() ? 1 : 2;
    }
    bool empty() const { return recipeVersion() == 1; }
    bool valid() const;
    bool has(int mount) const {
        return std::any_of(parts.begin(), parts.end(), [mount](const auto &p) { return p.mount == mount; });
    }
    bool matches(const SCModel *model) const { return dabs.empty() || (model && topology && sc_paint_topology(model) == topology); }
    bool paint(SCPaintSurface *, vector<uint8_t> &, int count) const;
};
class CreatorRef {
    std::shared_ptr<const CreatorDesign> value;
  public:
    CreatorRef() = default;
    explicit CreatorRef(CreatorDesign d) {
        if (!d.empty()) {
            if (d.dabs.empty()) d.topology = 0;
            value = std::make_shared<const CreatorDesign>(std::move(d));
        }
    }
    bool operator==(const CreatorRef &b) const { return value == b.value || (value && b.value && *value == *b.value); }
    explicit operator bool() const { return bool(value); }
    const CreatorDesign &get() const {
        static const CreatorDesign none;
        return value ? *value : none;
    }
    const CreatorDesign *operator->() const { return &get(); }
};
using PaintSurface = std::unique_ptr<SCPaintSurface, decltype(&sc_paint_free)>;
namespace exchange {
std::string encodeCreator(const CreatorDesign &);
CreatorRef decodeCreator(const std::string &);
}
} // namespace win
