#pragma once
#include "CreatorBook.hpp"
#include "Pages.hpp"

namespace win {
class FaceDesk;
// The workshop lives inside an ordinary pet draft. The pet on the desktop,
// the optional body file and the source design are read-only here.
class CreatorRoom {
    friend class FaceDesk;
  public:
    enum Tab { Paint, Face, Wearables };
    enum Result { Editing, Apply, Cancel, SaveCopy };
    CreatorRoom(CatRef, Profile, const wstring &id, const wstring &directory, Tab, const wstring &suggested);
    ~CreatorRoom();
    Result draw(Ui &, House &, Box, vector<Box> &, double desktopSize);
    const Finish &finish() const { return book.finish(); }
    const wstring &copyName() const { return proposed; }
    std::shared_ptr<CreatorStore> backup() const { return blocked ? nullptr : store; }
    Tab tab() const { return mode; }
  private:
    enum class Menu { None, Color, Restore, Leave, Name, Shelf, Item, Conflict, Replace, Remove, Clear,
                      FaceMove, FacePad, FaceReset };
    enum Tool { Hard, Soft, Erase, Sample, Heart, Star, Moon };
    enum Feature { Eyes, Ears, Cheeks, Muzzle, Nose };
    enum class Drag { None, Turn, Pan, Stroke, Stamp, Feature, Part };
    enum class Camera { Edit, Turn, Pan };
    CatRef source, current, bare;
    std::shared_ptr<SCModel> blink;
    Profile draft;
    CreatorBook book;
    std::unique_ptr<FaceDesk> editor;
    std::shared_ptr<CreatorStore> store;
    std::optional<Profile> restore;
    bool keepDraft = false, blocked = false, drawerError = false;
    double saveAt = -1;
    uint64_t observed = 0, saved = 0, topology = 0;
    vector<DrawerItem> drawer;
    vector<WearPart> requested;
    bool replace = false;
    int removing = -1;
    wstring proposed, itemName, message;
    double noticeUntil = 0;
    Menu menu = Menu::None;
    Tab mode = Paint;
    Tool tool = Hard;
    Feature feature = Eyes;
    Camera camera = Camera::Edit;
    bool compare = false, moving = false, playing = false, fullLook = false, actual = true;
    int act = 0, view = 0;
    double phase = 0, yaw = 0, zoom = 1;
    Spot pan{};
    Drag drag = Drag::None;
    Spot down{}, previous{}, startPan{};
    bool continuity = false;
    int hand = -1;
    double startYaw = 0;
    FacePlan initial;
    WearPart heldPart;
    BrushMark brush;
    double savedBrush = .068, savedStamp = .19;
    Tone hue{};
    Box well{};
    int paletteSession = 0;
    Id lastFocus = 0, drawerFocus = 0;
    std::array<double, 3> listSize{384, 342, 496};
    struct Stage {
        Box area, mini;
        Spot root;
        double side = 0;
        SCPortrait pose{};
        Studio::Contact hit;
        Spot at(SCPoint p) const { return root + Spot{p.x, p.y}; }
        bool pick(Spot p, SCPaintHit &h) const {
            return area.has(p) && !mini.has(p) && hit.surface &&
                   sc_paint_pick(hit.surface, &hit.pose, p.x - root.x, p.y - root.y, &h);
        }
    };
    void choose(Tab);
    void chooseCamera(int);
    void chooseMount(int);
    void chooseTool(Tool);
    void pickStamp(int);
    void updateStamp();
    void reset(Ui &);
    void history(Ui &, bool);
    void saveProgress();
    void autosave(Ui &);
    void notice(Ui &, wstring);
    void open(Ui &, Menu);
    void add(Ui &, vector<WearPart>, bool replace = false, bool confirmed = false);
    Result dialog(Ui &, Box);
    void motion(Ui &, Box);
    void tools(Ui &, Box);
    double paintTools(Ui &, Box);
    double faceTools(Ui &, Box);
    double wearTools(Ui &, Box);
    void swatches(Ui &, Box);
    void setColor(Ui &, int);
    void canvas(Ui &, Box, double);
    void preview(Ui &, Stage &, const CatRef &, bool);
    void actions(Ui &, Stage &);
    void faceDrag(Ui &, const Stage &);
    void drawStroke(Ui &, const Stage &);
    void paintDrag(Ui &, const Stage &);
    void pickup(Ui &, const Stage &);
    void wearDrag(Ui &, const Stage &);
    void changeView(Ui &, Box);
    bool mismatch() const { return book.design().topology && book.design().topology != topology; }
};
} // namespace win
