#pragma once
#include "LivingArt.hpp"
#include "Stage.hpp"

namespace win {
void scanLedges(LivingFrame &, const vector<Display> &, const std::set<int> &, HWND,
                double, double &surveyAt, bool &movingWindow);
// Each movable item has a small transparent backing surface. A second
// foreground surface is needed only while a pet passes into that item.
class LivingLayers {
  public:
    explicit LivingLayers(Studio &);
    bool show(const LivingScene &, const LivingFrame &, const vector<Display> &,
              const std::set<int> &excluded, const DotStyle *effects = nullptr, bool click = false,
              Stage *lead = nullptr);
    void hide();
    size_t furnitureDraws() const { return drawn; }
    size_t windowsShown() const { return previous.size(); }
    const Stage *actor(int index) const { return pets.at(index).get(); }

  private:
    struct Tile {
        std::unique_ptr<Glass> glass;
        double size = 0, angle = 0, opacity = -1;
        int kind = 0, layer = 0;
        RECT viewport{};
        void hide() {
            if (glass)
                glass->hide();
        }
    };
    Studio &studio;
    Ui paint;
    LivingArt art;
    std::array<std::unique_ptr<Stage>, SCLivePetLimit> pets;
    std::array<Tile, SCLivePropLimit> below, above;
    std::array<Tile, SCLivePetLimit> accents;
    vector<HWND> ordered, previous;
    size_t drawn = 0;
    bool furniture(Tile &, const SCLivingProp &, LivingArt::Layer, SCDisplay);
    bool effect(Tile &, const LivingArt::Accent &, SCDisplay);
    void sortWindows();
};
} // namespace win
