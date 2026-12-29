#pragma once
// The controls of the app, drawn and asked anew for every picture. They look and answer as in
// Look.swift. Everything is measured in points from the top left of the page. One of these belongs
// to one window at a time, and to its thread.
#include "Look.hpp"
#include "Letters.hpp"
#include "Marks.hpp"
#include <deque>
#include <optional>
#include <unordered_map>

namespace win {
struct Spot {
    double x = 0, y = 0;
};
inline Spot operator+(Spot a, Spot b) { return {a.x + b.x, a.y + b.y}; }
inline Spot operator-(Spot a, Spot b) { return {a.x - b.x, a.y - b.y}; }
struct Box {
    double x = 0, y = 0, w = 0, h = 0;
    double right() const { return x + w; }
    double bottom() const { return y + h; }
    Spot middle() const { return {x + w / 2, y + h / 2}; }
    Box in(double dx, double dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    Box in(double d) const { return in(d, d); }
    Box moved(double dx, double dy) const { return {x + dx, y + dy, w, h}; }
    bool has(Spot p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    static Box around(Spot p, double w, double h) { return {p.x - w / 2, p.y - h / 2, w, h}; }
    /// What both of them cover.
    Box shared(const Box &o) const {
        const double l = std::max(x, o.x), t = std::max(y, o.y);
        return {l, t, std::max(0., std::min(right(), o.right()) - l), std::max(0., std::min(bottom(), o.bottom()) - t)};
    }
};
/// How words are set.
struct Type {
    double size = 16;
    int weight = 600; // 500 to 900
    double tracking = 0;
};
enum class Side { Left, Middle, Right };
enum class Icon {
    None,
    Pause,
    Play,
    Check,
    Plus,
    Minus,
    Cross,
    Bin,
    Never,
    Grid,
    Up,
    Down,
    Flake,
    Sound,
    Mute,
    Half,
    Undo,
    Redo,
    Question,
    Paw,
    Sliders,
    CatHead,
    DogHead,
    FoxHead,
    RabbitHead,
    Hand,
    Sparkle,
    Arrow,
    Battery,
    Note,
    Wave,
    Screen,
    Scope,
    Heart,
    Edge,
    Keyboard,
    Gamepad,
    EyeOff,
    Ball,
    Cog,
    Pencil,
    Copy,
    Import,
    Export,
    Palette,
    Shirt,
    Layers,
    Motion,
    Film,
    Search,
    Smaller,
    Larger,
    Restore,
    Close,
    Previous,
    Next
};

/// What is under every control: what it is, so that it can be known again in the next picture.
using Id = uint64_t;
constexpr Id id(const char *name, int n = 0) {
    Id h = 1469598103934665603ull;
    for (; *name; name++)
        h = (h ^ Id(uint8_t(*name))) * 1099511628211ull;
    return (h ^ Id(uint32_t(n) + 1)) * 1099511628211ull;
}

/// Every button there is: strong, pale, or with nothing around it until it is pointed at.
struct Press {
    enum Kind { Strong, Pale, Bare };
    Kind kind = Pale;
    double height = 44, side = 20, size = 16.5;
    int weight = 700;
    bool circle = false; // as wide as it is high
    bool on = false;     // for those that stay down
    double corner = -1;  // round without one

    static Press strong(double h = 52) { return {Strong, h, h > 48 ? 26. : 20., h > 48 ? 18. : 16.5}; }
    static Press pale(double h = 44) { return {Pale, h}; }
    static Press pill(double side = 10.5, double size = 15) { return {Pale, 34, side, size, 600}; }
    static Press disc(double side = 52) { return {Pale, side, 0, 18, 700, true}; }
    static Press bare(double h, double size, bool circle = true) { return {Bare, h, 0, size, 700, circle}; }
};

/// What a hand and a keyboard have done since the last picture. Clicks come one at a time.
struct Input {
    Spot at{-1000, -1000};
    bool inside = false;
    uint32_t held = 0, pressed = 0, released = 0; // SCButtons
    int clicks = 0;
    double wheel = 0, across = 0; // points. Down the page and to the right is positive
    UINT key = 0;
    wchar_t letter = 0; // typed, and not one of the keys above
    bool shift = false, control = false;
    // A move and the button-up at the same point may share a picture. Preserve
    // their separate times so a pause before releasing a toy stays a pause.
    double mouseTime = -1, movedAt = -1;
    bool space = false; // held when this window received the pointer event
};
struct Event {
    enum Kind { Move, Leave, Down, Up, Wheel, Key, Letter } kind = Move;
    Spot at{};
    uint32_t button = 0;
    int clicks = 1;
    double wheel = 0, across = 0;
    UINT key = 0;
    bool shift = false, control = false;
    double time = -1;
    bool space = false;
};

/// A picture that is kept in several sizes, as drawing a large one small makes it flicker.
struct Art {
    struct Level {
        Ref<ID2D1Bitmap1> picture;
        double density; // pixels to a point
    };
    vector<Level> levels;
    double w = 0, h = 0;   // points
    double ax = 0, ay = 0; // the point it is put somewhere by, from its top left, 0 to 1
    explicit operator bool() const { return !levels.empty(); }
};

class Ui {
  public:
    explicit Ui(Studio &);

    // ---- One picture ----------------------------------------------------------------------------
    void feed(const Event &);
    static bool copyText(const wstring &);
    bool hasNews() const { return !events.empty(); }
    void begin(Studio::Canvas &, double scale, double now, const Look &);
    /// False if the graphics device is gone.
    bool end();
    /// While somebody else draws on the same page.
    void lift();
    void lower();
    /// For drawing that counts in pixels.
    void raw(const std::function<void()> &);
    /// Another picture is wanted this soon.
    void again(double after = 0) { wait = std::min(wait, std::max(0., after)); }
    void forget(); // focus, and whatever is held down. For another page, or another window
    void isolate(); // only the controls of the topmost sheet are reachable

    Studio &studio;
    std::shared_ptr<struct ToyArt> playArt; // tied to this drawing device
    Studio::Canvas *page = nullptr;
    Look look;
    double k = 1, now = 0, elapsed = 0, wait = 1e9;
    Input in;
    // The local sketch pad and surface brushes need intermediate window moves.
    bool keepPath = false;
    vector<Spot> path;
    vector<SCSample> trail; // where the mouse has been since the last picture, in pixels
    Spot anywhere;          // where it is, on the page or not
    bool enabled = true;
    bool reduced = false; // Windows is asked to move less
    /// What lies over the page has a higher number, and what is below doesn't notice the pointer.
    int level = 0;

    // ---- Drawing ----------------------------------------------------------------------------------
    void fill(const Box &, Colour, double corner = 0);
    void edge(const Box &, Colour, double width, double corner = 0); // inside of it
    void wash(const vector<Spot> &, double top, double bottom, Colour, Colour);
    void blend(const Box &, Colour from, Colour to, bool down);
    void disc(Spot, double radius, Colour);
    void ring(Spot, double radius, Colour, double width); // inside as well
    void dashes(Spot, double radius, Colour, double width, double on, double off); // the same, in pieces so long
    void oval(Spot, double rx, double ry, Colour);
    void ovalEdge(Spot, double rx, double ry, Colour, double width);
    void shadow(const Box &, double corner, double radius, double down, double opacity);
    void line(const vector<Spot> &, Colour, double width);
    void shape(const vector<Spot> &, Colour);
    void icon(Icon, Spot middle, double size, Colour);
    void words(const wstring &, const Box &, const Type &, Colour, Side = Side::Left);
    double wide(const wstring &, const Type &);
    double high(const wstring &, const Type &, double wide); // of a paragraph
    void paragraph(const wstring &, const Box &, const Type &, Colour);
    /// Smaller letters if it doesn't fit, but not below this part of the size.
    Type fitted(const wstring &, Type, double wide, double least);
    void picture(ID2D1Bitmap1 *, const Box &, double opacity = 1);
    void place(const Art &, Spot at, double scale = 1, double wide = 1, double turn = 0, double opacity = 1);
    Art art(const uint8_t *premultiplied, int wide, int high, int row, double density, double ax, double ay);
    void clip(const Box &);
    void unclip();
    /// Everything until it is set back is this much fainter.
    double fade = 1;

    // ---- Controls -----------------------------------------------------------------------------------
    /// Is the pointer on it, and nothing in between?
    bool over(const Box &);
    /// Pressed and let go on it, or by a key while the keyboard is on it.
    bool hit(Id, const Box &, bool tabStop = true);
    /// 0 to 1 while the pointer is on it. It goes there calmly.
    double lit(Id, bool on);
    bool isDown(Id one) const { return active == one; }
    /// Something took the last click.
    bool caught() const { return active != 0 || took; }
    /// Keyboard on it, and shown.
    bool focus(Id) const;
    bool selected(Id key) const { return enabled && focused == key; }
    void focusKey(Id key, bool show = true) { focused = key; keyed = show; again(); }
    // The Sets controls share their names, positions and actions with the
    // Windows accessibility client. No synthetic pointer event is needed.
    enum class Role { Button, Tab, Check, Option, Edit, Slider };
    struct Control {
        Id key, group;
        Box box;
        wstring name;
        Role role;
        bool checked, focused, enabled;
    };
    vector<Control> controls;
    static Id choiceKey(Id one, int i) { return one + Id(i + 1) * 0x9e3779b97f4a7c15ull; }
    void describe(Id, Box, wstring, Role = Role::Button, bool checked = false, Id group = 0);
    bool assist(Id key, bool invoke);
    void focusRing(const Box &, double corner, double gap = 3);
    void help(Id, const Box &, const wstring &);
    bool take(UINT key, bool control = false); // a key nobody else has wanted yet

    double widthOf(const Press &, const wstring &, Icon = Icon::None);
    bool press(Id, const Box &, const Press &, const wstring &, Icon = Icon::None, const wstring &help = {});
    /// The ground and behaviour of a button. The rest is up to whoever asks.
    bool press(Id, const Box &, const Press &, const std::function<void(const Box &, Colour)> &label);
    /// One of several, side by side. Gives back which.
    using Side_ = std::function<void(int, const Box &, bool chosen, double lit, bool focused)>;
    /// With `columns` they stand in rows of so many. -1 if none of them is chosen.
    int choice(Id, const vector<Box> &, int chosen, const Side_ &face, const vector<wstring> &helps = {}, int columns = 0);
    /// The same as words in one long pill.
    int segments(Id, const Box &, const vector<wstring> &, int chosen, const vector<Icon> &icons = {});
    struct Slid {
        bool changed = false, ended = false;
    };
    Slid slide(Id, const Box &, double &value, double from, double to, double step, double stride = 1, bool quiet = false);
    static constexpr double knob = 24;
    static double knobAt(double value, double from, double to, double wide) {
        return knob / 2 + (wide - knob) * std::clamp((value - from) / (to - from), 0., 1.);
    }
    /// A slider in a row of its own, with its name in front and its value behind it.
    static constexpr double barName = 136, barSaid = 50, barSide = 18, barGap = 12;
    bool bar(Id, const Box &, const wstring &name, const wstring &said, double &value, double from, double to, double step, const wstring &help = {});
    /// A switch that is a whole row. On, it is bright and has its mark.
    bool tile(Id, const Box &, const wstring &name, bool &on, const wstring &help);
    /// A small switch behind its name. Gives back whether it was pressed.
    bool toggle(Id, Spot at, const wstring &name, const Type &, bool &on);
    /// One line to write in. `empty` stands there while nothing does.
    struct Wrote {
        bool changed = false, done = false; // done: with the Enter key
    };
    Wrote field(Id, const Box &, wstring &text, const wstring &empty, const Type &, size_t longest,
                bool search = false, size_t budget = letters::byteLimit);
    /// Where the next letter goes, for as long as something is being written.
    std::optional<Spot> caret() const { return writing ? std::optional<Spot>(caretAt) : std::nullopt; }
    /// The pointer is over something to write in.
    bool overWords() const { return wordsBelow; }
    /// Any colour, on a card that hangs from `from`. It is done with once `open` is false. True when
    /// the colour has changed.
    bool palette(Id, const Box &from, Tone &, bool &open);
    /// How far a list is scrolled. `length` is all of it.
    double scroll(Id, const Box &, double length, bool across = false);
    void jump(Id one, double at) { rolls[one] = {at, at, false}; again(); }
    void reveal(Id, double from, double to, double room, bool middle = false); // that part of it can be seen
    /// Lies over the page until it is closed. Gives back where its contents go. Without `done` they
    /// have to bring their own buttons.
    Box card(const wstring &title, const Box &area, double wide, double high, bool &open, bool done = true);
    /// The pointer is on something that lies over the rest. Known from the picture before.
    void covers(const Box &);

  private:
    ID2D1SolidColorBrush *ink(Colour);
    struct Set {
        Ref<IDWriteTextLayout> layout;
        D2D1_DRAW_TEXT_OPTIONS draw = D2D1_DRAW_TEXT_OPTIONS_NONE;
        double wide = 0, high = 0;
        uint64_t used = 0;
    };
    const Set &set(const wstring &, const Type &, double wrap = 0);
    void transform();
    Ref<ID2D1SolidColorBrush> brush;
    Ref<ID2D1StrokeStyle> round;
    struct Glyph {
        Ref<ID2D1PathGeometry> solid, lines;
        double width = 2;
    };
    std::map<Icon, Glyph> glyphs;
    const Glyph &glyph(Icon);
    std::unordered_map<std::wstring, Set> sets;
    vector<Box> clips;
    uint64_t count = 0;
    std::deque<Event> events;
    Input ahead;

    Id active = 0, focused = 0, wanted = 0;
    Id invoked = 0;
    bool keyed = false, took = false;
    double grip = 0;
    vector<Id> stops, stopsBefore; // where the keyboard can go
    std::unordered_map<Id, double> lights;
    struct Roll {
        double at = 0, goal = 0;
        bool met = false;
    };
    std::unordered_map<Id, Roll> rolls;
    struct Cover {
        Box box;
        int level;
    };
    vector<Cover> covered, coveredBefore;
    Id tipFor = 0, tipNow = 0;
    bool pointerHints = true; // A parked pointer cannot explain a different keyboard selection.
    double tipSince = 0;
    wstring tip;
    Spot tipAt;
    void showTip();
    double zoom = 1;
    Spot zoomAt;
    // What is being written, and which of its letters are marked.
    Id editor = 0;
    size_t from = 0, to = 0;
    wchar_t highSurrogate = 0; // WM_CHAR may deliver the two halves on separate frames.
    double pushed = 0, wroteAt = -10; // how far a long line is moved, and when a key was pressed
    bool writing = false, writingBefore = false, wordsBelow = false;
    Spot caretAt;
    /// Of the colour that is being chosen, as its own numbers don't always tell them.
    double hue = 0, full = 0, bright = 0;
    Id huesOf = 0;
};
} // namespace win
