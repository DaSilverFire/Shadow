#pragma once
#include "PetFraming.hpp"

namespace win {
// Normalized, in-memory coordinates. Only pointer messages received inside
// our practice page feed this pad. A resize never edits the strokes.
struct DrawingPad {
    struct Stroke {
        bool brush;
        vector<Spot> points;
    };
    vector<Stroke> ink;
    bool brush = true, active = false;
    int facing = 0;
    double phase = .085;
    Framing camera;
    Box paper;
    static constexpr size_t marks = 48, samples = 1401;
    static constexpr std::array<double, 7> angles{-.24, .22, .67, 1.12, 0., -1.12, -.67};
    // Share the pad's camera with the offscreen checks. The muzzle and
    // handle rotate beyond a body-only square. Reserve space on the paper,
    // keeping a fixed center and size when the artist switches inks.
    static Box lens(Box paper) {
        const double side = std::min(paper.h * .96, paper.w * .59);
        return {paper.right() - 1.16 * side, paper.middle().y - side * .5, side, side};
    }
    struct Placement {
        Spot root;
        double yaw, size;
    };
    Placement placement(const Cat &cat) {
        const auto frame = lens(paper);
        const double yaw = angles[facing];
        camera.look(cat, SCIdle, yaw);
        return {{frame.x + camera.middle.x * frame.w, frame.y + camera.middle.y * frame.h},
                yaw, camera.scale * frame.w};
    }
    void point(Spot p, bool start = false) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || paper.w <= 0 || paper.h <= 0)
            return;
        if (start) {
            if (!paper.has(p))
                return;
            if (ink.size() >= marks)
                ink.erase(ink.begin());
            ink.push_back({brush, {}});
            active = true;
        }
        if (!active || ink.empty())
            return;
        const Spot q{std::clamp((p.x - paper.x) / paper.w, 0., 1.), std::clamp((p.y - paper.y) / paper.h, 0., 1.)};
        auto &points = ink.back().points;
        if (points.empty() || (points.size() < samples &&
            std::hypot((q.x - points.back().x) * paper.w, (q.y - points.back().y) * paper.h) > .8))
            points.push_back(q);
    }
    void undo() {
        active = false;
        if (!ink.empty())
            ink.pop_back();
    }
    void clear() { active = false; ink.clear(); }
};
} // namespace win
