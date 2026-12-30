#pragma once
#include "Base.hpp"
#include "CreatorDesign.hpp"
#include <optional>

namespace win {
// The array order is private. File and preference values use stable names.
// An unset dye is independent of black; zero is a real RGB choice.
struct FurColors {
    enum Zone {
        Light,
        Dark,
        Head,
        Muzzle,
        Nose,
        Ears,
        InnerEars,
        Chest,
        Belly,
        Back,
        FrontLegs,
        BackLegs,
        FrontPaws,
        BackPaws,
        Tail,
        Count
    };
    static constexpr std::array<const char *, Count> keys{
        "light", "dark", "head",      "muzzle",   "nose",      "ears",     "innerEars", "chest",
        "belly", "back", "frontLegs", "backLegs", "frontPaws", "backPaws", "tail"};
    std::array<std::optional<uint32_t>, Count> colors{};
    auto &operator[](size_t n) { return colors[n]; }
    const auto &operator[](size_t n) const { return colors[n]; }
    bool operator==(const FurColors &) const = default;
    bool empty() const { return *this == FurColors{}; }
    bool valid() const {
        return std::all_of(colors.begin(), colors.end(), [](auto c) { return !c || *c <= 0xffffff; });
    }
    SCFurColors pigments(std::optional<uint32_t> coat) const {
        const auto rgb = [&](Zone zone) { return colors[zone] ? int32_t(*colors[zone]) : -1; };
        return {coat ? int32_t(*coat) : -1,
                rgb(Light),
                rgb(Dark),
                rgb(Head),
                rgb(Muzzle),
                rgb(Nose),
                rgb(Ears),
                rgb(InnerEars),
                rgb(Chest),
                rgb(Belly),
                rgb(Back),
                rgb(FrontLegs),
                rgb(BackLegs),
                rgb(FrontPaws),
                rgb(BackPaws),
                rgb(Tail)};
    }
};

struct BodyShape {
    enum Part { Build, Chest, Belly, Hips, Legs, Paws, Tail, Head, Ears, Count };
    static constexpr std::array<const char *, Count> keys{"build", "chest", "belly", "hips", "legs",
                                                          "paws",  "tail",  "head",  "ears"};
    std::array<int, Count> amounts{};
    auto &operator[](size_t n) { return amounts[n]; }
    const auto &operator[](size_t n) const { return amounts[n]; }
    bool operator==(const BodyShape &) const = default;
    bool empty() const { return *this == BodyShape{}; }
    bool valid() const {
        return std::all_of(amounts.begin(), amounts.end(), [](int v) { return v >= -100 && v <= 100; });
    }
    bool fitted() const {
        return std::any_of(amounts.begin(), amounts.begin() + Head, [](int v) { return v != 0; });
    }
    SCBodyShape form() const {
        return {amounts[Build], amounts[Chest], amounts[Belly], amounts[Hips],
                amounts[Legs],  amounts[Paws],  amounts[Tail]};
    }
    double headroom(bool longEars) const {
        return 1. + std::max(0, amounts[Head]) * .0007 +
               std::max(0, amounts[Ears]) * (longEars ? .0006 : .00025);
    }
};

struct GroomStyle {
    int head = 0, tail = 0, pattern = 0, fluff = 0;
    std::optional<uint32_t> pigment;
    bool operator==(const GroomStyle &) const = default;
    bool empty() const { return *this == GroomStyle{}; }
    bool valid() const {
        return head >= 0 && head <= 4 && tail >= 0 && tail <= 4 && pattern >= 0 && pattern <= 6 &&
               fluff >= 0 && fluff <= 100 && (!pigment || *pigment <= 0xffffff);
    }
    SCGroomStyle native() const { return {head, tail, pattern, pigment ? int(*pigment) : -1, fluff}; }
};

// These are all the inputs that can change the rest vertices. Keep the
// original mesh immutable and use the same recipe for a muzzle accessory.
struct BodyFit {
    int design = 0, dye = -1;
    FurColors regions;
    BodyShape proportions;
    bool alien = false;
    GroomStyle groom;
    FacePlan face;
    CreatorDetail detail; // geometry-only subset from CreatorDetail::fit()
    bool operator==(const BodyFit &) const = default;
    bool recolor() const { return !alien && (!regions.empty() || groom.pattern || (!design && dye >= 0)); }
    const SCVertex *apply(const SCModel *model, const SCMesh &mesh, vector<SCVertex> &copy) const {
        if (!design && !recolor() && !proportions.fitted() && groom.empty() && face.empty() && detail.empty())
            return mesh.vertices;
        if (design) {
            copy.resize(size_t(mesh.vertexCount));
            if (!sc_model_look(model, design, dye, copy.data(), mesh.vertexCount))
                return nullptr;
        } else {
            copy.assign(mesh.vertices, mesh.vertices + mesh.vertexCount);
        }
        if (recolor()) {
            std::optional<uint32_t> base;
            if (!design && dye >= 0)
                base = uint32_t(dye);
            if (!sc_fur_colors(model, regions.pigments(base), copy.data(), mesh.vertexCount))
                return nullptr;
        }
        if (proportions.fitted() &&
            !sc_shape_body(model, proportions.form(), copy.data(), mesh.vertexCount))
            return nullptr;
        if (!groom.empty() && !sc_groom(model, groom.native(), copy.data(), mesh.vertexCount))
            return nullptr;
        if (!face.empty() && !sc_creator_face(model, face.native(), copy.data(), mesh.vertexCount))
            return nullptr;
        if (!detail.empty() && !sc_detail_fit(model, detail.native(), copy.data(), mesh.vertexCount))
            return nullptr;
        return copy.data();
    }
};
} // namespace win
