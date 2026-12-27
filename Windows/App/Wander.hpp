#pragma once
#include "ToyBag.hpp"
#include <optional>

namespace win {
struct RoamSettings {
    bool enabled = true, windows = true, play = true, wallpaper = true, fullscreen = true, memes = true;
    bool allowsMemes(bool tricks) const { return enabled && memes && tricks; }
    bool operator==(const RoamSettings &) const = default;
};
using Surface = SCRoamSurface;
vector<Surface> surfaces(SCDisplay work, HWND game);

// ShadowCore owns movement and geometry. Keep the next toy and the last
// visible frame here with the Windows renderer, separately for each pet.
class Wander {
  public:
    enum Move {
        Watch = SCRoamWatch,
        Walk = SCRoamWalk,
        Jump = SCRoamJump,
        Perch = SCRoamPerch,
        Chase = SCRoamChase,
        Toss = SCRoamToss,
        Dive = SCRoamDive,
        Under = SCRoamUnder,
        Emerge = SCRoamEmerge,
        Nap = SCRoamNap
    };
    struct Frame : SCRoamFrame {
        std::shared_ptr<const vector<SCDisplay>> cover;
        Frame() : SCRoamFrame{} { direction = 1; }
        bool resting() const { return !meme && (move == Watch || move == Perch || move == Nap); }
        bool underground() const { return move == Dive || move == Under || move == Emerge; }
    };
    explicit Wander(uint32_t seed = GetTickCount())
        : route(sc_roam_create(seed), sc_roam_destroy), rng(seed ^ 0x4f19u) {}
    void setPet(const wstring &name) { pet = name; }
    void start(SCDisplay, double size, SCPoint origin, double heading, const SCModel *motion = nullptr,
               const RoamSettings &settings = {}, bool tricks = true);
    void stop();
    bool active() const { return result.size > 0; }
    bool fits(SCDisplay b, double size) const { return sc_roam_fits(route.get(), b, size) != 0; }
    const Frame &frame() const { return result; }
    bool asks(double t) const { return sc_roam_asks(route.get(), t) != 0; }
    void observe(const vector<Surface> &frontToBack, double now);
    void tryMove(Move, Item toy = SCRoamNone);
    bool tryMeme(int kind = 0);
    Frame advance(double dt, double tempo, SCPoint attention, const RoamSettings &, bool littleTricks,
                  std::optional<SCPoint> visiting = {});
    static bool enough(SCDisplay work, double size) {
        return size > 0 && sc_roam_fit(work, size) == size;
    }
    static double fitSize(SCDisplay work, double height) { return sc_roam_fit(work, height); }

  private:
    std::unique_ptr<SCRoam, decltype(&sc_roam_destroy)> route;
    std::mt19937 rng;
    wstring pet;
    std::map<wstring, ToyBag> bags;
    // Roaming acts have their own IDs. A costume is never a movement model.
    int family = -1;
    Item requested = SCRoamNone;
    Frame result;
    std::shared_ptr<const vector<SCDisplay>> cover;
};
} // namespace win
