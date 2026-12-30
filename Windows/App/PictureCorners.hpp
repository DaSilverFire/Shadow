#pragma once
#include "Ui.hpp"

namespace win {
// Cover the square corners after both 2D art and the 3D pass.
inline void pictureCorners(Ui &u, Box b, double radius, Colour ground) {
    for (double dx : {-1., 1.})
        for (double dy : {-1., 1.}) {
            const Spot p{dx < 0 ? b.x : b.right(), dy < 0 ? b.y : b.bottom()};
            vector<Spot> points{p};
            for (int i = 0; i <= 12; ++i) {
                const double t = i * pi / 24;
                points.push_back(
                    {p.x - dx * radius * (1 - std::cos(t)), p.y - dy * radius * (1 - std::sin(t))});
            }
            u.shape(points, ground);
        }
}
} // namespace win
