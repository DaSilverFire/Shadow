#pragma once
#include "Prefs.hpp"

namespace win {
// Positions and sizes are in the same pixel space for the engine and renderer.
// The sandbox supplies its own displays, windows, clock and pointer.
struct LivingFrame {
    LivingScreens screens;
    std::array<double, SCLiveScreenLimit> scale{};
    vector<SCRoamSurface> windows;
    SCPoint pointer{};
    std::optional<SCPoint> practiceTarget; // the room keeps space above the pet
    LiveButtons::Sample touch{};
    double now = 0, size = 78;
    bool paused = false, reduced = false, pointerActive = true;
    bool dragging = false;
    // Synthetic cursor positions and blocked input must never become gestures.
    bool allowPointerPlay = true;
    int defaultDisplay = 0;
    // The room can supply a deterministic hour. Real sessions use local time.
    std::optional<int> hour;
    int screen(int index) const;
    void add(SCDisplay bounds, int index, double dpi, bool blocked = false);
};
class LivingScene {
  public:
    explicit LivingScene(uint64_t seed);
    LivingScene(const LivingScene &) = delete;
    ~LivingScene();
    void reset();
    // The caller may pass an already resolved primary model in the editor.
    // The desktop supplies its already stepped follower so gestures, the
    // pointer hotspot and the primary clock have one owner.
    struct Follower {
        const SCOutput &output;
        const SCPortrait &portrait;
    };
    double step(const Prefs &, const LivingFrame &, const CatRef &main = {},
                const Follower *desktop = nullptr);
    void request(int event, int actor, int partner = -1, uintptr_t prop = 0);
    void cue(int clip);
    void petsReady(bool wait) { synchronous = wait; }
    const CatRef &cat(int i) const { return cast.at(i).pet; }
    const wstring &identity(int i) const { return cast.at(i).id; }
    const SCOutput &pose(int i) const { return cast.at(i).output; }
    const SCPortrait &drawing(int i) const { return cast.at(i).portrait; }
    std::optional<double> lowerEdge(int i) const { return cast.at(i).boxEdge; }
    bool visible(int i) const {
        return cat(i) && actors[i].visible && drawing(i).boneCount > 0 && pose(i).opacity > .001;
    }
    bool moving() const;
    bool waiting() const { return pending; }
    int count() const;
    double followerClock() const { return nextPrimary; }
    std::array<SCLivingActor, SCLivePetLimit> actors{};
    std::array<SCLivingProp, SCLivePropLimit> props{};
    std::array<SCLivingItem, SCLivePropLimit> items{};
    std::array<SCLivingPet, SCLivePetLimit> pets{};
    const SCOutput &follower() const { return primary; }

  private:
    struct Player {
        CatRef pet;
        wstring id;
        SCCompanion *engine = nullptr;
        SCOutput output{};
        SCPortrait portrait{};
        std::optional<double> boxEdge;
        uintptr_t key = 0;
        ~Player() { sc_destroy(engine); }
    };
    std::array<Player, SCLivePetLimit> cast;
    std::array<LivingPiece, SCLivePropLimit> placed{};
    SCLivingWorld *world = nullptr;
    SCCompanion *follow = nullptr;
    SCOutput primary{};
    SCPortrait primaryPose{};
    bool synchronous = false, pending = false, tracking = false, halted = true;
    double nextPrimary = 0;
    void bind(const Prefs &, int index, double t, const CatRef &primary);
    void furnish(const LivingSetup &, const LivingFrame &);
    struct Request {
        int event, actor, partner;
        uintptr_t prop;
    };
    std::optional<Request> demonstration;
};
} // namespace win
