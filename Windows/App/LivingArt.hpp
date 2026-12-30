#pragma once
#include "Ui.hpp"
#include "LivingScene.hpp"
namespace win {
// The same pre-rendered layers are used on the monitor, map and shelf.
// The alpha image already includes object shadows. Ground contact is drawn
// in front of the floor and stays behind the feet.
class LivingArt {
  public:
    enum Layer { Back, Front, Whole };
    void item(Ui &, int kind, Spot feet, double size, Layer, double angle = 0, double opacity = 1);
    void room(Ui &, const LivingScene &, const Box &clip);
    bool ready(Ui &);
    int uploaded() const { return uploads; }
    static const wchar_t *title(int);
    static const wchar_t *action(int);
    struct Accent {
        enum Kind { None, Heart, Stars, Ball, Pointer } kind = None;
        SCPoint position{};
        double diameter = 0, phase = 0, opacity = 0;
    };
    static Accent reaction(const LivingScene &, int index);
    static void paint(Ui &, const Accent &, Spot middle, double size);

  private:
    std::array<std::array<Art, 2>, 6> art;
    std::array<bool, 6> tried{};
    std::array<std::shared_ptr<Studio::Canvas>, SCLivePetLimit> fade;
    int uploads = 0;
    bool load(Ui &, int);
};
} // namespace win
