#pragma once
// The system pointer carries the click dot, the text mark and the other standard
// cursor roles. It stays at the real hot spot, including on menus above the pet overlay.
//
// Windows keeps the pictures of its cursors for as long as the session lasts, so they have to be
// put back by all means. A second Shadow.exe does nothing but wait for the first one to end,
// however that happens, and then has Windows load the pointers you have chosen again. It is on its
// own, so that ending the first one in the Task Manager doesn't end both. And should it be the one
// that is ended, the first one notices at once and gets another.
#include "CursorArrows.hpp"

namespace win {
class Pointer {
  public:
    ~Pointer();
    /// How the dot looks from now on, also if it is there already.
    void style(const DotStyle &, UINT dpi);
    /// Use the themed system cursors. False if that is not possible.
    bool take(UINT dpi);
    void giveBack();
    bool taken() const { return active && !alone; }
    /// Windows has loaded its own again, or the pointer is on another display now.
    void renew(UINT dpi);
    /// Him in the picture of the pointer, dot and all. That is above everything there is, also
    /// above the Start menu, where no program can put a window. `bits` are premultiplied BGRA, and
    /// `hand` is the place in them the pointer is at. False if a program shows a pointer of its own.
    bool wear(const uint8_t *bits, size_t row, Size, POINT hand, UINT dpi);
    /// Only the dot again.
    void takeOff(UINT dpi);
    bool worn() const { return !wearing.empty(); }
    /// Hollow while somebody writes, so that the letter under it can be read.
    void readable(TextMouse::Phase, bool typing, UINT dpi);
    // Animate only a visible ordinary pointer. The regular Windows cursor
    // still owns the hotspot, including when the pet rides with it.
    bool decorate(bool allow, double time, UINT dpi);
    struct Worn {
        int side = 0;
        POINT hot{};
        vector<uint8_t> pixels; // straight alpha, BGRA
    };
    /// How the two go together. For tests as well.
    static Worn together(const uint8_t *bits, size_t row, Size, POINT hand, const vector<uint8_t> &dot, int dotSide);

    /// A 32-pixel I-beam also needs room for its curved tips, thick ink and outline.
    static constexpr int beamCanvas = 42;
    static int toolSide(DWORD role, int base) {
        return role == 32651 ? std::min(256, (base * 48 + 16) / 32) : base;
    }
    static int textSide(int plainSide, const DotStyle &s) {
        return s.text.beam() ? std::min(256, (plainSide * beamCanvas + 16) / 32) : plainSide;
    }
    /// Use textSide for text phases. The returned pixels use straight alpha, BGRA.
    static vector<uint8_t> picture(int side, const DotStyle & = {}, bool hollow = false, TextMouse::Phase = TextMouse::Phase::Plain);
    static HCURSOR make(UINT dpi, const DotStyle &, bool hollow = false);
    static HCURSOR themed(UINT dpi, DWORD role, const DotStyle &);
    static HCURSOR tool(UINT dpi, Arrow, const DotStyle &);
    static POINT hotspot(DWORD role, int side, const DotStyle &);
    static vector<uint8_t> forRole(DWORD role, int side, const DotStyle &, bool typing = false,
                                   TextMouse::Phase = TextMouse::Phase::Plain);
    static int cursorSide(UINT dpi);
    /// Every standard role managed by Shadow.
    static bool isOrdinary(HCURSOR);
    static void restore();
    /// What the second one does. First it only starts the one that stays, and tells its number.
    static int guard(DWORD parent, bool stays);

  private:
    bool hire();
    void dismiss();
    bool dress(UINT dpi);
    static void CALLBACK gone(void *, BOOLEAN);
    static HCURSOR make(const vector<uint8_t> &pixels, int side, POINT hot, UINT dpi);
    HANDLE watcher = nullptr, armed = nullptr, ready = nullptr, vigil = nullptr;
    vector<DWORD> wearing; // the shapes that have him in them right now
    DotStyle how;
    vector<uint8_t> dot;
    int dotSide = 0;
    UINT dotFor = 0;
    DWORD wornRole = 0;
    int64_t tipTick = -1;
    bool movingTip = false;
    // Only the current cursor can briefly be hidden or shrunken during selection.
    DWORD changedShape = 0;
    TextMouse::Phase changedPhase = TextMouse::Phase::Plain;
    bool changedTyping = false;
    bool replace(DWORD, UINT, TextMouse::Phase, bool typing = false);
    void normal(DWORD, UINT);
    std::atomic<bool> active{false}, alone{false};
};
} // namespace win
