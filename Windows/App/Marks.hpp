#pragma once
// Everything about him that isn't himself: rings on the floor where a paw lands, the little
// keyboard he gets out when you type, and what he says out loud. The same shapes as in
// PointerMark.swift and Keyboard.swift.
#include "Studio.hpp"

namespace win {
/// Where a point of the engine's is on the page.
struct Place {
    double x = 0, y = 0;
    D2D1_POINT_2F operator()(SCPoint p) const { return {float(p.x - x), float(p.y - y)}; }
};
class Marks {
  public:
    explicit Marks(Studio &);
    bool hasRings(const SCOutput &) const;
    /// `scale` is 1 for 96 dots to the inch, and `which` has a bit for each ring.
    void rings(const SCOutput &, const Place &, double scale, uint32_t which = ~0u);
    void keyboard(const SCPortrait &, D2D1_POINT_2F root, double scale);
    /// Where his words go, inside `area`.
    D2D1_RECT_F bubbleAt(const SCOutput &, const Place &, double scale, const D2D1_RECT_F &area) const;
    static const wchar_t *call(SCSpecies);
    void bubble(const SCOutput &, const D2D1_RECT_F &, SCSpecies family = SCSpeciesCat);

  private:
    ID2D1SolidColorBrush *ink(Colour);
    Studio &studio;
    Ref<ID2D1SolidColorBrush> brush;
    Ref<ID2D1StrokeStyle> round;
};
/// The fonts of the app, which come with it.
struct Letters {
    static const Letters &all();
    Ref<IDWriteFactory> factory;
    Ref<IDWriteFontCollection> own, system;
    const wchar_t *emoji = nullptr;
    wstring family; // rounded, from thin to black
    Ref<IDWriteTextFormat> format(float size, int weight) const;
};
} // namespace win
