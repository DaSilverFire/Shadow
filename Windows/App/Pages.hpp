#pragma once
// The whole app: who is on the desktop, the room to play in, the settings, and where a pet gets his
// name, his colours and something to wear. A window shows it, and so does the panel over the
// notification area, with the same pages arranged for their size. The counterpart of Pages.swift,
// PlayField.swift, ControlRoom.swift and PetStudio.swift.
#include "Show.hpp"
#include "Home.hpp"
#include "Updates.hpp"
#include "PetFiles.hpp"
#include "PetSupply.hpp"
#include "CursorDecor.hpp"
#include "PalettePicker.hpp"
#include "LivingHost.hpp"
#include "PhotoBooth.hpp"
#include "DrawingPad.hpp"
#include "GameAudio.hpp"
#include "CursorArrows.hpp"

namespace win {
class LivingPage;
class SoundPage;
class ShortcutPage;
class MovePad;
namespace sounds { class Library; }
class LivingScene;
enum class Page { Cats, Play, Studio, Settings };
enum class Where { Window, Panel };

/// What the pages want from the app around them.
struct House {
    bool preview = false;
    std::shared_ptr<LivingHost> live;
    std::function<int()> livingDisplays = [] { return 1; };
    std::function<int()> livingHour = [] { return LivingHabit::localHour(); };
    std::function<int()> musicBpm = [] { return 0; };
    std::function<void(int, int)> inviteGuest = [](int, int) {};
    std::shared_ptr<StudioLife> life = std::make_shared<StudioLife>();
    std::function<void(PhotoOutput)> photo = [](PhotoOutput) {};
    std::function<updates::View()> updateView = [] { return updates::View{}; };
    std::function<void(updates::Action)> update = [](updates::Action) {};
    std::shared_ptr<PetDownloads> downloads = std::make_shared<PetDownloads>();
    std::function<void(PetDraft)> resume = [](PetDraft) {};
    std::function<void(bool)> pick = [](bool) {}; // true for animations, false for a pet pack
    std::function<void()> copy = [] {};
    std::function<void()> geometryOnly = [] {};
    std::function<void(bool)> petFile = [](bool) {};
    std::function<void(const wstring &)> issue = [](const wstring &) {};
    std::function<int(const vector<wstring> &)> audition = [](const vector<wstring> &) { return -1; };
    std::function<void()> changed = [] {};               // the settings
    std::function<void()> quit = [] {};
    std::function<const wchar_t *()> status = [] { return L"On your desktop"; };
    std::function<bool()> cursorAvailable = [] { return true; };
    std::function<SCGesture()> touch = [] { return SCGesture{}; };
    /// Programs to make way for: the .exe in small letters, and its name.
    std::function<vector<std::pair<wstring, wstring>>()> programs = [] { return vector<std::pair<wstring, wstring>>{}; };
    /// There is only room for it in the window. For the pet there is, or for a new one.
    std::function<void(bool)> customize = [](bool) {};
    std::function<wstring()> soundFile = [] { return wstring{}; };
    sounds::Library *soundTestDirectory = nullptr; // isolated page fixtures
};

class Pages {
  public:
    Pages(Studio &, Prefs &, House);
    ~Pages();
    /// One picture. Gives back how many seconds it can stay.
    double draw(Studio::Canvas &, double scale, double now, Where, bool dark);
    bool isFine() const { return fine; }
    void turn(Page);
    /// Give him a name, another look and an outfit, or make a new pet that has all of that. Nothing is
    /// kept before Done.
    void customize(bool fresh = false, bool copy = false);
    void browse(int family = -1, PetDraft pending = {});
    void importClips(const wstring &);
    bool animating() const;
    void animatePet();
    bool browsing = false;
    int libraryTab = 0;
    void imported(PetDraft);
    PetDraft portable() const;
    bool importing = false;
    bool isCustomizing() const { return draft != nullptr; }
    bool inPhoto() const { return booth != nullptr; }
    void photoFeedback(const wstring &text) { if (booth) booth->feedback(text); }
    bool visitSafe(double t) const;
    enum class Tool { Tricks, Looks, Focus, Desk, Living };
    bool inLiving() const { return bool(livingRoom); }
    const LivingScene *livingScene() const;
    bool acceptGuest(int index, int minutes, PetDraft);
    void openTool(Tool);
    void openPhoto();
    int activeTrick() const { return stage ? stage->activeTrick() : 0; }
    /// What they are painted in, where nothing else is.
    Tone ground(bool dark) const { return Look{eye, dark}.ground(); }
    /// Nobody can see them any more.
    void leave();
    /// Nothing to press there, in the top row of a window.
    bool choosingFamily() const { return familyAnchor.has_value(); }
    bool isFree(Spot p) const { return std::none_of(top.begin(), top.end(), [&](const Box &b) { return b.in(-2).has(p); }) && !help && !programs && !effectsOpen && !confirmAudio && !choosingFamily(); }
    /// In his room he is the pointer, and has its dot with him.
    bool wantsDot() const { return page == Page::Play && room && room->isIn() && pointerMode() != 0; }
    DWORD themeRole(Spot) const;

    /// Kept free at the top for the names of the pages, and in the panel at the bottom for Pause
    /// and Quit. The three buttons of the window are as wide as in other programs.
    static constexpr double head = 56, foot = 64, panelWide = 380, buttonWide = 46, buttonHigh = 32;
    /// The panel is as high as its page.
    static double height(Page);
    Page page = Page::Cats;
    struct Buttons {
        int lit = -1, down = -1; // smaller, larger, close
        bool large = false, active = true;
    } buttons;
    Ui ui;
    Home home;
    /// What can lie over a page. For tests as well.
    bool help = false, programs = false, editing = false;
    bool aiming = false, edging = false, zooming = false, updatesOpen = false;
    int sightPage = 0;
    int topic = -1;   // Motion (panel), Cursor, Reactions, Apps
    int gamesTab = 0; // Behavior, Free Roam, Follow apps, Game list
    void gamesPage(int tab);
    bool pickingInstalled = false;
    bool pickingFollow() const { return aiming && sightPage < 0 && gamesTab == 2; }
    void openDrawing();
    bool inDrawing() const { return pad.has_value(); }
    bool inRhythm() const { return rhythmOpen; }
    bool pickingPlayer() const { return rhythmOpen && musicTab; }
    bool inSounds() const { return bool(soundsPage); }
    void openSounds();
    void stopSounds();
    std::shared_ptr<ShortcutPage> keyPage;
    void openKeys();
    std::shared_ptr<MovePad> movePad;
    void openMoves();
    void stopMoves();
    bool inMoves() const { return bool(movePad); }
    void stopRhythmDemo() { liveDemo.reset(); demoWindow = nullptr; }
    void openRhythm();
    double pawPreview() const;
    const DrawingPad *practicePad() const { return pad ? &*pad : nullptr; }
    int spareDemo = -1;
    Wander::Frame previewRoam() const { return sparePreview ? sparePreview->plan.frame() : Wander::Frame{}; }
    Item previewToy() const { return sparePreview ? Item(sparePreview->plan.frame().item) : SCRoamNone; }
    int previewAct() const { return sparePreview ? sparePreview->plan.frame().meme : 0; }
    void textTab() { editing = true; cursorSheet = 1; }
    void arrowsTab() { editing = true; cursorSheet = 2; }
    void stylesTab() { editing = true; cursorSheet = 3; }
    Arrow toolAt(Spot, bool held) const;
    bool onDivider(Spot p) const {
        return page == Page::Settings && editing && cursorSheet == 2 && (divider.has(p) || ui.isDown(id("practice divider")));
    }
    /// For tests: which sheet, and a draft to begin with.
    enum class Sheet { Features, Colours, Details, Outfit, Memes, Personality, Looks, Model };
    enum class Rack { Sets, Neck, Hats, Clothes, Glasses, Back, Pieces };
    void sketch(Sheet, const Profile &, Rack = Rack::Neck, bool fresh = false);
    /// What the room has to tell just now, or nothing.
    const wstring &telling() const { return said; }
    const PlayRounds *rounds() const { return room ? &room->games() : nullptr; }
    /// So many seconds, in few letters.
    static wstring wait(double seconds);

  private:
    void tidy(); // whatever belongs to the page that was there
    void names();
    void frame();
    void cats();
    const wchar_t *petStatus() const;
    void kinds(const Box &);
    void petActions(Box copy, Box favorite);
    std::optional<Box> familyAnchor;
    void familyButton(const Box &);
    static Colour familyInk(int family);
    void familyPortrait(int family, Spot center, double size);
    void familyPicker();
    void collection();
    void libraryFooter(const Box &, const vector<wstring> &optional, size_t shown, bool modal);
    void activate(const wstring &name);
    void closeLibrary();
    void confirmLibrary();
    int libraryFamily = -1, selectionTab = 0;
    wstring query, removing;
    vector<wstring> requested;
    PetDraft pendingPet;
    bool resettingLibrary = true;
    void faces(const Box &room, double least, double most, double gap, bool twoRows);
    const Art &face(const wstring &pet);
    const Art &portrait(const wstring &as, const Resource &picture);
    void play();
    void roundControls(const Box &, const Round &);
    void strip(const Box &);
    void howTo();
    void studioPage();
    void showTime(Box, bool);
    void lookbook(Box, bool);
    void focusSession(Box, bool);
    void deskStyle(Box, bool);
    bool wearLook(const SavedLook &);
    Tool tool = Tool::Tricks;
    std::unique_ptr<PhotoBooth> booth;
    wstring lookName, workingPet, lookIssue;
    std::optional<SavedLook> lastLook;
    std::optional<DotStyle> lastStyle;
    std::array<Art, 6> cursorSamples{};
    uint64_t badgePet = 0;
    vector<photo::Image> trickBadges;
    double performedAt = -100, interactedAt = 0;
    DeskTricks occasional;
    void settings();
    std::shared_ptr<SoundPage> soundsPage;
    void soundSettings();
    void chooseSound();
    void keySettings();
    void moveSettings();
    void updateButton(const Box &);
    void updatePage();
    void motion(double x, double &y, double w, double h, double gap);
    void controlRoom();
    void desk(Box);
    void reactions(Box);
    void drawingTools();
    void drawingApps();
    void paper(Box);
    std::optional<DrawingPad> pad;
    void rhythmSettings();
    bool rhythmOpen = false, confirmAudio = false, demoRunning = true;
    bool musicTab = true;
    std::unique_ptr<GameAudio> liveDemo;
    HWND demoWindow = nullptr;
    double demoCheck = 0;
    Program demoGame;
    wstring rhythmApp;
    TempoTaps rhythmTaps;
    int demoBpm = 120;
    double demoStart = 0;
    void links(Box, bool apps);
    void pointers(const Box &);
    void pointerThemes(Box);
    std::array<Art, 2 * std::size(PointerTheme::choices)> themeCards;
    std::array<Art, 5> themeExamples;
    std::array<Box, 5> themeTargets;
    PointerTheme sampleTheme;
    void programCard();
    void pause(const Box &, double height, bool quiet = false);
    void changed();
    int pointerMode() const;
    void tell(const wstring &);
    CatRef cat();
    Company company() { return {prefs, cat(), house.touch()}; }
    // Customize.cpp
    struct Draft;
    bool isFor(const wstring &pet) const;
    std::array<float, 3> groundOf(const Cat &) const; // the colour of his pages, or the one he has been given for them
    void putAside(); // the draft, without keeping any of it
    void tailor();
    void preview(const Box &);
    void looks(const Box &);
    void confirmLook();
    void movement(const Box &);
    void fitModel(const Box &);
    bool applyFit(const Profile &);
    void features(const Box &);
    void colours(const Box &);
    void details(const Box &);
    void sets(const Box &);
    void wholeSets(const Box &, const vector<const Costume *> &);
    void setPieces(const Box &);
    void previewMeme(const Costume *);
    void outfit(const Box &);
    void neckwear(const Box &);
    void outfits(const Box &);
    void shelf(const Box &);
    /// A thing on a rack: his picture with it, and its name.
    void tile(const Box &, const std::shared_ptr<Studio::Canvas> &, int pixels, const wchar_t *name, bool on, double lit, bool focused, bool nothing = false);
    std::shared_ptr<Studio::Canvas> sample(const Cat &, int clip, double yaw, int side);
    void personality(const Box &);
    void farewell(); // asks before a cat that was made goes
    /// True if another colour was picked, or is about to be.
    enum Family { Coat, Eyes, Beans, Paper, Fabric, Mark, Cloth };
    bool dyes(int row, const Box &, const wchar_t *name, int family, Finish::Dye &, uint32_t original = 0);
    void done();
    /// The card with every colour there is, and the row it is open for.
    struct Mixing {
        int row = -1;
        Tone tone;
        Box well;
    } mixing;
    bool blend(); // true if it is another colour now
    // The dot, which is the same with every pet
    void editDot();
    void editSight();
    void gameModes();
    void gameScene(const Box &, GameMode);
    void exploreSettings(const Box &);
    void followApps(const Box &);
    wstring focusApp;
    std::mt19937 demoRandom{std::random_device{}()};
    std::map<wstring, ToyBag> demoBags;
    Item demoToy = SCRoamNone;
    void spareScene(const Box &);
    struct SparePreview {
        Wander plan{718};
        std::optional<int> request; // zero asks the preview route to cycle its family
        SCCompanion *engine = sc_create(274);
        CatRef pet;
        double clock = 0;
        ~SparePreview() { sc_destroy(engine); }
    };
    std::unique_ptr<SparePreview> sparePreview;
    std::shared_ptr<Studio::Canvas> followerPreview;
    uint64_t previewPet = 0;
    bool fromGames = false;
    void editEdges();
    void example(const Box &);
    struct EdgePreview {
        SCCompanion *engine = sc_create(111);
        EdgePlay player;
        EdgeHabits settings;
        CatRef pet;
        double time = 0;
        int round = 0;
        bool zoom = false, held = false;
        ~EdgePreview() { sc_destroy(engine); }
    };
    std::unique_ptr<EdgePreview> edgePreview;
    void sightMap(const Box &);
    void sightGames(const Box &);
    SightArt sightPreview;
    int cursorSheet = 0;
    std::array<Art, 5> arrows;
    std::array<Art, 15> tools;
    std::array<Box, 15> toolCells{};
    DotStyle toolStyle;
    Box gripArea{}, shelfArea{};
    void toolControls(const Box &);
    DotStyle arrowStyle;
    Box divider;
    double split = .38;
    void arrowControls(const Box &preview, double gap);
    wstring practice = L"Shadow is sleeping.";
    Art textPreview;
    DotStyle previewStyle;
    std::array<Art, 7> shapes;
    std::array<Art, std::size(tipColors)> palettes;
    DotStyle tipStyle;
    CursorEffects accents;
    PalettePicker picker;
    int previewBeat = -1;
    void styles(const Box &, double gap);
    const Art &sampleTip();
    void dotSample(Spot middle, double scale);

    Studio &studio;
    Prefs &prefs;
    House house;
    Where where = Where::Window;
    Box all;
    double k = 1, now = 0;
    bool fine = true;
    CatRef current;
    Tone eyeFrom, eyeTo, eye;
    double eyeAt = -10;
    Voice voice;
    std::unique_ptr<Performer> stage, small;
    std::shared_ptr<LivingPage> livingRoom;
    bool gameShelf = false, playVolume = false;
    std::unique_ptr<Room> room;
    std::map<wstring, Art> portraits; // everybody's face
    bool effectsOpen = false;
    vector<Box> top; // what there is to press in the top row
    bool known = false, choosing = false;
    // Play
    wstring said, playing; // and with whom
    double saidAt = -10;
    int dragged = -1; // a toy on its way into the room, and where it was taken
    Spot draggedFrom;
    bool dragging = false;
    std::unique_ptr<Draft> draft;
};
} // namespace win
