#pragma once
// The see-through window he is in on the desktop. It is only as large as he needs, moves along
// with him, and lets every click through. Picture and place reach the screen in one step.
#include "Marks.hpp"
#include "Dreams.hpp"
#include "Sight.hpp"
#include "Loading.hpp"
#include "WanderArt.hpp"
#include "CursorArrows.hpp"
#include "CursorDecor.hpp"

namespace win {
/// One such window, with a picture of its own.
class Glass {
  public:
    Glass(Studio &, const wchar_t *kind);
    ~Glass();
    Glass(const Glass &) = delete;
    /// Somewhere to draw, at least so large.
    bool prepare(Size);
    /// What has been drawn, and where on the desktop it belongs.
    bool fetch(Size, POINT corner);
    /// Onto the screen with it.
    bool put(double opacity);
    /// Show a clipped part of the same bitmap, optionally shifted to the other edge.
    bool part(const Glass &source, const RECT &viewport, LONG shift, double opacity);
    void hide();

    HWND window = nullptr;
    std::shared_ptr<Studio::Canvas> canvas;
    uint8_t *bits = nullptr;
    Size size, used; // of the surfaces, and of the picture
    POINT at{};
    bool shown = false;

  private:
    void releaseBitmap();
    HWND createWindow() const;
    const wstring kind;
    Studio &studio;
    HDC memory = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ before = nullptr;
};
struct JumpSparks {
    SCPoint origin{};
    double phase = -1;
};

class Stage {
  public:
    explicit Stage(Studio &);
    Dreams dreams;
    LoadingChase chase;
    void protect(const vector<Display> &, const std::set<int> &);
    void marker(const Cat &, const GameSight &, HWND game, const vector<Display> &);
    void unmark();
    void showGrip(ArrowHint, POINT, UINT dpi, const DotStyle &);
    void clearGrip();
    void clearDecor();
    bool decorate(POINT, UINT dpi, const DotStyle &, bool click, double now);
    /// With `aside` he is only drawn, for the pointer to wear. The window stays as it is.
    bool show(const Cat &, const SCPortrait &, const SCOutput &, double scale, const SCDisplay &display, bool aside = false,
              bool confined = false, double repeatY = 0, const Wander::Frame *adventure = nullptr, int artTool = SCArtNone, JumpSparks sparkles = {});
    void hide();
    /// Only his window, as he can be seen elsewhere. A ring that is still spreading stays.
    void withdraw() { him.hide(); }
    bool visible() const { return him.shown; }
    /// To the top again, if something that has come up covers him.
    void raise();
    HWND handle() const { return him.window; }
    /// For tests that only want the pictures: everything as ever, but nothing on the screen.
    static bool offstage;
    /// And for the ones about a graphics chip that fails: so many pictures come to nothing.
    static int refuse;
    /// The last picture: BGRA, premultiplied, and where it was.
    const uint8_t *pixels(Size &, POINT &, size_t &row) const;

  private:
    bool paint(const Cat &, const SCPortrait &, const SCOutput &, double, const SCDisplay &,
               bool aside, bool confined, double repeatY, const Wander::Frame *, int artTool, JumpSparks sparkles);
    // Only a plain, unconfined pet can move on a repeated picture. Never
    // carry a pose to a different screen, pet, tool or protected route.
    struct LastPicture {
        uint64_t serial = 0;
        double scale = 0;
        SCDisplay screen{};
        SCPoint anchor{};
        POINT corner{};
    } last;
    vector<RECT> protectedScreens;
    bool protectedArea(RECT) const;
    void leaveBehind(const SCOutput &, double scale, double unit, uint32_t which);
    Studio &studio;
    Marks marks;
    LoadingArt runners;
    std::unique_ptr<Ui> paints;
    Glass him;
    std::unique_ptr<Glass> wrap;
    std::unique_ptr<Glass> markerGlass, gripGlass;
    CursorEffects effects;
    std::unique_ptr<Glass> accents;
    std::unique_ptr<Ui> accentInk;
    double accentScale = 0, accentTime = -1;
    ArrowHint grip;
    DotStyle gripStyle;
    UINT gripDpi = 0;
    SightArt artwork;
    const Studio::Canvas *lastStill = nullptr;
    RECT lastGame{};
    POINT lastAim{};
    double lastOpacity = -1;
    std::array<std::unique_ptr<Glass>, SCRingCount> rings; // around clicks he has run away from
    bool drawn = false;
    HWND above = nullptr; // the one that covers him, and since when
    double since = 0, tried = -10;
};
} // namespace win
