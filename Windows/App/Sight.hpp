#pragma once
// A still, click-through picture over the game's own client area. Placement is independent of
// which screen the user launched on, which cursor is active or where the pet was last standing.
#include "Studio.hpp"
#include "World.hpp"
#include "Wander.hpp"

namespace win {
// "Beside" and "Dot" are always attached to an exact application identity.
// They are never global defaults, even when loading a pre-3.8.4 profile.
enum class GameMode { Away, Beside, Dot, Crosshair };
struct FollowRule {
    wstring name;
    GameMode cursor = GameMode::Beside;
    bool operator==(const FollowRule &) const = default;
};
using FollowList = std::map<wstring, FollowRule>;
struct GameSight {
    RoamSettings roam;
    GameMode mode() const { return enabled ? GameMode::Crosshair : GameMode::Away; }
    void mode(GameMode value) { enabled = value == GameMode::Crosshair; }
    void resetDesign() {
        GameSight fresh;
        fresh.enabled = enabled;
        fresh.roam = roam;
        fresh.games = std::move(games);
        *this = std::move(fresh);
    }
    enum Kind { Pet, Paw, Cross, Ring, Dot } shape = Pet;
    static constexpr uint32_t mint = 0x51ffbc;
    bool enabled = false, right = false;
    std::optional<uint32_t> color;
    double size = 28, opacity = 95, x = .5, y = .5;
    std::map<wstring, wstring> games;
    bool operator==(const GameSight &) const = default;

    void place(double u, double v);
    void sanitize();
    bool sameArt(const GameSight &b) const { return shape == b.shape && right == b.right && size == b.size && color == b.color; }
    double radius() const { return std::ceil(std::max(20., size * (shape == Pet ? 2.1 : .62) + 6)); }
    struct Target {
        POINT point;
        RECT viewport;
        double scale;
    };
    std::optional<Target> target(const RECT &game, const vector<Display> &) const;
};

/// The same renderer for the preview and desktop. Changing position or opacity reuses the image.
class SightArt {
  public:
    std::shared_ptr<Studio::Canvas> picture(Studio &, const Cat &, const GameSight &, double scale);
    double radius() const { return style.radius(); }

  private:
    GameSight style;
    uint64_t serial = 0;
    std::shared_ptr<Studio::Canvas> image;
};
} // namespace win
