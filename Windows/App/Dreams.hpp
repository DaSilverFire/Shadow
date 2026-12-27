#pragma once
#include "Marks.hpp"
#include <random>

namespace win {
enum class Dream { Fish, Yarn, Mouse, Butterfly, Bone, Ball, Disc, Carrot, Berry, Bamboo, Apple };
inline bool food(Dream d) { return d == Dream::Fish || d == Dream::Bone || d == Dream::Carrot || d == Dream::Berry || d == Dream::Bamboo || d == Dream::Apple; }

/// One of each subject before repeating, with a separate set for each family.
class DreamPicker {
    std::optional<Dream> previous;
    vector<Dream> bag;
    SCSpecies family = SCSpeciesCat;
  public:
    Dream next(SCSpecies, std::mt19937 &);
};

/// Geometry in physical pixels. The offsets from the head are y-up, like the Mac artwork.
struct DreamLayout {
    SCPoint center{}, direction{};
    double unit = 0, rise = 0, drop = 0, bead1 = 0, bead2 = 0;
    static std::optional<DreamLayout> fit(SCPoint head, SCPoint root, double tile, SCDisplay bounds, double scale);
};

class Dreams {
  public:
    explicit Dreams(uint32_t seed = GetTickCount()) : rng(seed) {}
    void stop();
    void update(const Cat &, SCPortrait &, const SCOutput &, SCDisplay, double scale, double time, bool allowed);
    void draw(Studio &, const Place &);
    bool active() const { return subject.has_value(); }
    std::optional<Dream> kind() const { return subject; }
    double due() const { return next; }
    double until() const { return end; }
    std::optional<SCPoint> droplet() const { return mouth; }
    SCDisplay bounds() const;
    static int frame(Dream, double phase);

  private:
    std::mt19937 rng;
    DreamPicker picker;
    std::optional<Dream> subject;
    DreamLayout layout;
    SCPoint head{};
    SCDisplay display{};
    std::array<double, 4> jaw{};
    uint64_t serial = 0;
    double next = -1, start = 0, end = 0, t = 0;
    std::optional<SCPoint> mouth;
    std::map<wstring, Ref<ID2D1Bitmap1>> pictures;
    ID2D1Bitmap1 *art(Studio &, const wstring &);
};
} // namespace win
