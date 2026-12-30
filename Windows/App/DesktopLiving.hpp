#pragma once
#include "LivingLayers.hpp"
#include "ScreenSurvey.hpp"

namespace win {
// Lives on Desktop's existing render thread, sharing its device, screen
// protection, input sample and primary Stage. There is no second cursor.
class DesktopLiving {
  public:
    explicit DesktopLiving(Studio &s, uint64_t seed) : scene(seed), layers(s) {}
    struct Sample {
        SCPoint pointer;
        double time;
        HWND foreground;
        unsigned buttons;
        bool reduced, onBattery, real;
        bool suppressPlay = false;
    };
    bool step(const Prefs &, const CatRef &, const vector<Display> &, const std::set<int> &,
              const ScreenMap &, const LivingScene::Follower &, Sample);
    bool show(Stage &, const vector<Display> &);
    void pause(const Prefs &, double);
    double next() const { return delay; }
    bool active() const { return running; }
    const LivingScene &actors() const { return scene; }
    size_t windows() const { return layers.windowsShown(); }
    const Stage *actorLayer(int i) const { return layers.actor(i); }
    bool driving() const { return running && scene.actors[0].driven; }

  private:
    LivingScene scene;
    LivingLayers layers;
    LivingFrame frame;
    LiveButtons press;
    std::set<int> omitted;
    int pointerScreen = -1;
    HWND front = nullptr;
    bool running = false;
    double surveyAt = -1, delay = .12;
};
} // namespace win
