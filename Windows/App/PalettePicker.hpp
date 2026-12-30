#pragma once
#include "SavedPalette.hpp"
#include "Ui.hpp"

namespace win {
// A picker lives with its window. Only the named sets are shared.
class PalettePicker {
  public:
    bool draw(Ui &, Id session, const Box &well, Tone &, bool &open, SavedPalette &,
              const std::function<void()> &changed, bool centered = false);
    static uint32_t rgb(Tone);
    static Tone tone(uint32_t);
    static wstring hex(uint32_t);
    static std::optional<uint32_t> parse(const wstring &);

  private:
    enum class Mode { Mix, New, Rename, Delete, Library };
    Mode mode = Mode::Mix;
    Id active = 0;
    double hue = 0, saturation = 0, value = 0;
    wstring code, name, target;
    void show(Ui &, Mode);
    void match(Tone);
    bool spectrum(Ui &, Box, Tone &);
    void library(Ui &, Box, SavedPalette &, Tone, const std::function<void()> &changed);
};
} // namespace win
