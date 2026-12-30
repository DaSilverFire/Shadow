#pragma once
#include "CreatorBook.hpp"
#include "Pages.hpp"
#include "PalettePicker.hpp"

namespace win {
class FaceDesk;
// The workshop lives inside an ordinary pet draft. The pet on the desktop,
// the optional body file and the source design are read-only here.
class CreatorRoom {
    friend class FaceDesk;
  public:
    enum Tab { Paint, Face, Wearables };
    enum Result { Editing, Apply, Cancel, SaveCopy };
    CreatorRoom(CatRef, Profile, const wstring &id, const wstring &directory, Tab, const wstring &suggested,
                SavedPalette *swatches = nullptr);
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
    enum class Drag { None, Turn, Pan, Stroke, Stamp, Feature, Part, Decal };
    enum class Camera { Edit, Turn, Pan };
    enum class DetailTab { Eyes, Brows, Ears, Fur, Hair };
    enum class AccessoryTab { Build, Paint, Motion };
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
    std::optional<vector<EnamelMark>> requestedPaint;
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
    bool detailing = false;
    DetailTab detailPage = DetailTab::Eyes;
    AccessoryTab accessory = AccessoryTab::Build;
    int eyeSide = 0, earSide = 0;
    int decalTool = 0, decalSize = 100, decalColor = 0xf8bc39;
    bool placing = true;
    bool grabbedMark = false;
    SCPoint markOffset{};
    double detailHeight = 344, enamelHeight = 420, motionHeight = 258;
    Id detailFocus = 0, enamelFocus = 0, motionFocus = 0;
    PalettePicker picker;
    SavedPalette localPalette;
    SavedPalette *palette;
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
    void add(Ui &, vector<WearPart>, bool replace = false, bool confirmed = false,
             std::optional<vector<EnamelMark>> paint = {});
    Result dialog(Ui &, Box, House &);
    void motion(Ui &, Box);
    void tools(Ui &, Box);
    double paintTools(Ui &, Box);
    double faceTools(Ui &, Box);
    double wearTools(Ui &, Box);
    void detailTools(Ui &, Box);
    double detailContent(Ui &, Box);
    void resetDetail(Ui &);
    int detailColor() const;
    void tintDetail(Ui &, std::optional<int>);
    void wearPages(Ui &, Box);
    double enamelTools(Ui &, Box);
    double motionTools(Ui &, Box);
    void decalDrag(Ui &, const Stage &);
    void editDecal(int);
    bool editingDetail() const { return mode == Face && detailing; }
    bool paintingItem() const { return mode == Wearables && accessory == AccessoryTab::Paint; }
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
