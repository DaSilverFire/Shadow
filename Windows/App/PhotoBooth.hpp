#pragma once
#include "PhotoLens.hpp"

namespace win {
struct PhotoOutput {
    vector<uint8_t> png;
    wstring name;
    bool copy;
};

class PhotoBooth {
  public:
    bool draw(Ui &, Studio &, const CatRef &, const wstring &name, Box area, bool compact);
    std::optional<PhotoOutput> pending;
    void feedback(const wstring &status);

  private:
    photo::Shot shot;
    photo::Lens lens;
    photo::Image print;
    std::optional<photo::Shot> last;
    uint64_t subject = 0;
    wstring called, status;
    double until = 0;
    int tab = 0, group = 0;
    bool chooser = false, dragging = false;
    double startX = 0, startAngle = 0;
    // The animation clock is deliberately separate from the selected pose.
    std::optional<double> playingFrom;
    void reset();
    void animate(Ui &, Box controls);
    void stopFireworks() { playingFrom.reset(); }
    void preview(Ui &, Studio &, const CatRef &, Box area);
    void backdrops(Ui &, Box area);
    void framing(Ui &, Box area);
    void poses(Ui &, const Cat &, Box area);
    void caption(Ui &, Box area);
    void menu(Ui &, const Cat &, Box area);
    void actions(Ui &, Studio &, const CatRef &, Box area, bool compact);
};
} // namespace win
