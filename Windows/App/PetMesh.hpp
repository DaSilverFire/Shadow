#pragma once
#include "Base.hpp"
#include "PetActions.hpp"
#include <optional>
#include <stdexcept>
#include <memory>

namespace win {
// Source data remains immutable. A change of guide or fit starts from these
// points every time, so editing and exporting never accumulate distortion.
struct ModelFit {
    SCBindMode mode = SCBindAuto;
    int turns = 0;
    double scale = 1;
    bool zUp = false;
    bool valid() const {
        return mode >= SCBindAuto && mode <= SCBindSolid && turns >= 0 && turns <= 3 &&
               scale >= .65 && scale <= 1.25 && (mode != SCBindNamed || (!turns && scale == 1 && !zUp));
    }
    bool operator==(const ModelFit &) const = default;
};

struct PetMesh {
    static constexpr size_t maxVertices = 160000, maxIndices = 720000, maxPixels = 1572864;
    struct Image {
        int width, height;
        vector<uint8_t> rgba; // premultiplied sRGB
    };
    struct Section {
        uint32_t first, count;
        int image = -1;
        bool clampU = false, clampV = false;
    };
    vector<SCVertex> vertices;
    vector<uint32_t> triangles;
    vector<Image> images;
    vector<Section> sections;
    vector<std::array<float, 2>> uv;
    bool named = false;
    void validate();
};
using MeshRef = std::shared_ptr<const PetMesh>;
struct BoundMesh {
    MeshRef source;
    ModelFit fit;
    vector<SCVertex> vertices;
    int tail = 0;
    BoundMesh(const MeshRef &, const ModelFit &, SCModel *);
};
namespace exchange {
constexpr size_t limit = 24u * 1024 * 1024;
constexpr const char *format = "Choose a .shadowpet file, a binary GLB or a Wavefront OBJ.";
constexpr const char *large = "Use a file up to 24 MB with at most 160,000 vertices and 240,000 triangles.";
constexpr const char *geometry = "Check the model's triangles, coordinates, normals and joint weights.";
constexpr const char *rig = "This model doesn't fit the Shadow rig. Try Auto fit or Solid.";
constexpr const char *texture = "Use embedded PNG or JPEG textures up to 2048 pixels per side.";
constexpr const char *resources = "Use a self-contained GLB 2.0 with standard triangles and embedded images.";
constexpr const char *empty = "No visible triangles found. Export the model in a standing pose.";
constexpr const char *profile = "Check the template name, colors and pet settings.";
constexpr const char *storage = "Shadow couldn't save this pet. Choose a writable folder with enough space.";
inline void require(bool ok, const char *error = geometry) {
    if (!ok)
        throw std::runtime_error(error);
}
struct ClipOnly : std::runtime_error {
    Animations actions;
    explicit ClipOnly(Animations clips) : std::runtime_error("This GLB contains animations only. Use --check-clips to preview them."), actions(std::move(clips)) {}
};
MeshRef readObj(const std::string &);
MeshRef readGlb(const std::string &, Animations *clips = nullptr);
} // namespace exchange
} // namespace win
