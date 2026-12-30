#pragma once
#include "PalettePicker.hpp"

namespace win {
struct Prefs;

// A compact view onto the same effect settings and saved colors as Cursor
// Styles. The room owns the preview and its input. This panel never samples
// the desktop or updates the native pointer.
class LivingInkPanel {
  public:
    bool open() const { return choosing; }
    // True while the picker covers the page. Defer room-level shortcuts and
    // any foreground status strip until the picker has handled its events.
    bool draw(Ui &, Prefs &, Box area, bool compact, const std::function<void()> &changed);

  private:
    PalettePicker picker;
    Tone color{};
    bool choosing = false;
};
} // namespace win
