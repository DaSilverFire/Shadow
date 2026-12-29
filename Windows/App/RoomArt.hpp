#pragma once
#include "Base.hpp"
#include <d2d1_1.h>

namespace win {
class Ui;
struct Box;

// One panorama and one transparent alcove per render device. The window,
// Play and Photo Studio can use the same picture at any size or DPI.
class RoomArt {
  public:
    enum Scene { Sunroom, Orchard, Coast, Alpine, Pond };
    static constexpr double panorama = 3.2, aspect = 1.6, paws = .76;
    static Box cover(const Box &, double ratio);
    static double startY(double width, double height) {
        return std::min(.88 * height, .5 * height + (paws - .5) * std::max(height, width / panorama));
    }
    static Box opening(const Box &);
    static Box outside(const Box &);
    bool view(Ui &, const Box &, int scene, bool night);
    bool alcove(Ui &, const Box &, int scene, bool night);
    size_t uploads() const { return loaded; }

  private:
    struct Surface {
        int key = -1;
        Ref<ID2D1Bitmap1> image;
    } landscape, frame;
    size_t loaded = 0;
    ID2D1Bitmap1 *get(Ui &, Surface &, int scene, bool night);
};
} // namespace win
