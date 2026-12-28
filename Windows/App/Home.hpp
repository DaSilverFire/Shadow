#pragma once
#include "Ui.hpp"

namespace win {
/// A single cached illustration per open window. The live pet, gestures and
/// controls always stay on their own surfaces, in ordinary page coordinates.
class Home {
  public:
    enum Space { Seat, Panel, Fitting, Desk, Album, Wall };
    void paint(Ui &, Space, Box, int scene, Spot center = {}, double scale = 1, double radius = 0);
    void clear() { layer.reset(); }
    size_t paintings() const { return draws; }

  private:
    struct Key {
        Space space;
        Size pixels;
        int scene;
        bool night;
        double x, y, scale, radius, dpi;
        Tone eye;
        bool operator==(const Key &) const = default;
    } last{};
    std::shared_ptr<Studio::Canvas> layer;
    size_t draws = 0;
};
} // namespace win
