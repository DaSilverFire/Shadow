#pragma once
#include "Ui.hpp"

namespace win::photo {
// The order, suggested instants and output dimensions are shared with PhotoLens.swift.
enum Scene { Moonrise, Meadow, Sundown, Cabin, Sticker, NewYear };
inline constexpr const wchar_t *scenes[]{L"Moonrise", L"Meadow", L"Sundown", L"Cabin", L"Sticker", L"New Year"};
inline constexpr const wchar_t *groups[]{L"Favorites", L"Tricks", L"Everyday", L"Reactions",
                                         L"Gestures",  L"Rest",   L"Play"};

struct Pose {
    int group, clip, trick = 0;
    double peak() const;
    wstring title(const Cat &) const;
};
const vector<Pose> &poses();

struct Shot {
    Scene scene = Moonrise;
    int pose = 0;
    double phase = poses().front().peak(), degrees = -18, size = .90;
    wstring caption;
    bool portrait = false;
    int year = 0; // local celebration year, frozen for the lifetime of this draft
    double fireworks = 0; // still and end frame share the zero-time drawing

    bool operator==(const Shot &) const = default;
    bool sticker() const { return scene == Sticker; }
    double aspect() const { return sticker() ? 1. : 4. / 3; }
    Size output() const { return {sticker() ? 1536 : 2048, 1536}; }
    const Pose &choice() const { return poses()[pose]; }
    void choose(int index);
    wstring inscription() const;
    wstring filename(const wstring &name) const;
};

// A single cached camera angle. The large bitmap for a save or copy lives
// only until the PNG is encoded. Nothing here has access to the companion.
using Image = std::shared_ptr<Studio::Canvas>;
/// Transparent, tightly cropped, longest side 112 px. Scale to fit the
/// circle and let the page cache one per trick for the current cat.
Image badge(Studio &, const Cat &, int trick);
struct Contact {
    double x, y, rx, ry, weight;
};
struct Cutout {
    Image actor;
    Spot head;
    double span = 0;
    Ref<ID2D1Bitmap1> border;
    vector<Contact> contacts;
};
class Lens {
    struct Sample {
        uint64_t serial = 0;
        int pose = 0;
        double phase = 0, degrees = 0;
        bool operator==(const Sample &) const = default;
    } sample;
    Cutout cutout;
    std::array<Image, std::size(scenes)> tiles;
    int tileYear = 0;
    Image picture(Studio &, const Cat &, const Shot &, bool large);

  public:
    Image preview(Studio &s, const Cat &c, const Shot &shot) { return picture(s, c, shot, false); }
    vector<uint8_t> png(Studio &, const Cat &, const Shot &);
    ID2D1Bitmap1 *tile(Ui &, Scene, int year);
};

// Each print uses the same 640 by 480 drawing, including the type and trim.
// The editor's checkerboard lives outside that drawing.
bool backdrop(RoomArt &, Ui &, Scene, const Box &);
void caption(Ui &, const wstring &);
void shadows(Ui &, Box subject, const vector<Contact> &);
} // namespace win::photo
