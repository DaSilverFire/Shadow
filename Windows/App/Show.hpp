#pragma once
// Him on the pages of the app: on show, large, and in his room, where he is the pointer. Each of
// them is a cat of its own with an engine of its own, and follows the same rules as the one on the
// desktop. The counterpart of Playground.swift.
#include "Prefs.hpp"
#include "Dreams.hpp"
#include "PlayRounds.hpp"
#include "Voice.hpp"

namespace win {
/// What the rest of the app has to say about him.
struct Company {
    const Prefs &prefs;
    CatRef cat;
    SCGesture touch{}; // what the fingers on the touchpad do
};

/// A hand on him. What it touches follows his own bones: his face, or one of the two halves of his
/// back. A stroke, a tap and a hand that is held down all count, and one that only rests there after
/// a stroke does not. In pixels, and all of it belongs to one page. The counterpart of Petting.swift.
class Petting {
  public:
    struct Contact {
        double side, up, back; // as `sc_pet` wants them
    };
    struct Target { bool tail; double side; };
    struct NosePress {
        Spot start;
        double time;
        enum Next { Wait, Stroke, Sneeze };
        Next decide(Spot at, double now, double span, bool released) const {
            if (now - time >= .27 || std::hypot(at.x - start.x, at.y - start.y) > std::max(4., span * .055))
                return Stroke;
            return released ? Sneeze : Wait;
        }
    };
    static bool nose(const Cat &pet, Spot at, Spot root, const SCPortrait &pose) {
        const auto p = projectFace(pose, {root.x, root.y}, pet.nose);
        return p && std::hypot(p->x - at.x, p->y - at.y) <= std::max(6., pose.span * .125);
    }
    static std::optional<Target> target(Spot, Spot root, const SCPortrait &);
    static std::optional<Contact> contact(Spot, Spot root, const SCPortrait &);
    enum Hand { Moves, Presses, Drags, LetsGo };
    /// True if he has felt it.
    bool touch(Hand, Spot, Spot root, const SCPortrait &, double now);
    /// What there is to tell him in this picture.
    std::optional<Contact> take(Spot root, const SCPortrait &);
    void pat() { next = Contact{0, .7, 0}; } // without a mouse

  private:
    std::optional<Contact> next;
    std::optional<Spot> last, point;
    double touched = -1e9, pulsed = -1e9, travel = 0;
    int samples = 0;
    bool pressed = false;
};

/// He keeps his place, looks at the pointer, and does something of his own now and then.
class Performer {
  public:
    explicit Performer(Studio &);
    ~Performer();
    Performer(const Performer &) = delete;
    struct Style {
        double size = 108; // as the size setting counts it
        Spot paws;         // where his forepaws stand
        bool asleep = false;
        bool outline = true; // his line can be left out on a light page, if it is the pale one
        bool pettable = false;
    };
    // Use the stable torso bounds for keyboard access and click routing alike.
    static Box body(const Style &s) {
        return {s.paws.x - .30 * s.size, s.paws.y - .85 * s.size, .95 * s.size, .95 * s.size};
    }
    void show(Ui &, const Box &area, const Style &, const Company &, Voice &);
    void ask(int clip) { sc_request(engine, clip); }
    void trick(int kind, double side) { selectedTrick = queuedTrick = kind; trickSide = side; }
    int activeTrick() const { return sc_trick_active(engine); }
    void pat() { patted = true; }
    bool isPetted() const { return petted; }

  private:
    struct Leaver;
    void takeTheStage(const CatRef &old, const Box &, const Style &, const Ui &);
    void seeOff(Ui &, const Box &, const Style &, const Company &);
    SCCompanion *engine;
    Marks marks;
    CatRef cat;
    SCPortrait portrait{};
    std::unique_ptr<Leaver> leaver;
    std::shared_ptr<Studio::Canvas> spare;
    bool dozing = false, seen = false, tap = false, patted = false, petted = false;
    // Keep the point hit in the displayed pose. The head can turn before UI hit testing ends.
    struct Click {
        uint32_t button;
        Spot at;
        int count;
        double time;
        bool nose;
        std::optional<Petting::Target> part;
    };
    std::optional<Petting::NosePress> nosePress;
    int selectedTrick = 0, queuedTrick = 0;
    double trickSide = -1;
    int turn = 0;
    std::optional<Click> asked; // a click that something over him may still take
    double lastMoved = -10;
    Spot mouse;
    Petting petting;
    Spot root, hand; // where he stood in the picture before, and the mouse, in pixels
};

/// Play: he goes where the mouse goes, and there are things to play with.
class Room {
  public:
    explicit Room(Studio &);
    ~Room();
    Room(const Room &) = delete;
    void draw(Ui &, const Box &area, const Company &, Voice &, int pointerMode, double volume, bool outline);
    void ask(int clip);
    void volumeLevel(double level) { sc_volume_level(engine, level); }
    /// To anywhere in the room, or to this place on the page.
    void give(Item, const Spot *at = nullptr);
    void start(RoomGame);
    void assist(int i = 0) { rounds.assist(i); }
    const PlayRounds &games() const { return rounds; }
    bool saveResult(PlayRecords &records) { return rounds.saveResult(records); }
    void resetToys();
    void stop();
    void scenery(Ui &, const Box &, int scene);
    /// What there is to tell since the last time, or nothing.
    wstring news();
    bool isIn() const { return inside; } // the mouse, and the pointer is his

  private:
    SCCompanion *engine;
    Marks marks;
    CatRef cat;
    SCPortrait portrait{};
    std::shared_ptr<Studio::Canvas> spare;
    Dreams dreams;
    EdgePlay edges;
    Ball ball;
    Toys toys;
    PlayRounds rounds{ball, toys};
    bool guided = false;
    void leaveRoute();
    bool live = false, inside = false, onFloor = false;
    int mode = -1;
    double lastMoved = -10;
    Spot point; // from the top left of the room
    Box area;
};
} // namespace win
