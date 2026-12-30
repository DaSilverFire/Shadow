#pragma once
// The app on the screen: a window like any other when it is opened, and once that is closed a
// panel over the notification area. Both have the same pages, and there is only ever one of them.
// The counterpart of AppWindow.swift and MenuPanel.swift.
#include "Desktop.hpp"
#include "Pages.hpp"
#include "SetAccess.hpp"
#include <future>

namespace win {
// The cursor can belong to another app while Shadow's pages are visible.
struct PageTiming {
    static bool quietForUpdate(const Desktop::State &state, bool importing, bool customizing,
                               bool showing) {
        return !importing && !customizing && !state.inGame && state.follower == GameMode::Away &&
               (state.reason == Desktop::Active || (showing && state.reason == Desktop::Disabled));
    }
    static bool covered(RECT page, RECT above) {
        return !IsRectEmpty(&page) && above.left <= page.left && above.top <= page.top &&
               above.right >= page.right && above.bottom >= page.bottom;
    }
    static double delay(double requested, Desktop::Reason reason, HRESULT shown, bool cloaked, bool covered) {
        if (shown == DXGI_STATUS_OCCLUDED || reason == Desktop::Screen || cloaked || covered)
            return std::max(requested, .5);
        return requested;
    }
};

class Front {
  public:
    /// `changed` is called when a setting has been, `closed` when the window is, and `quit` for
    /// the button in the panel.
    struct Program {
        std::function<void()> changed, closed, quit;
        updates::Manager *updates = nullptr;
        std::function<void()> badge;
        std::shared_ptr<LivingHost> live;
    };
    Front(Prefs &, Desktop &, Program);
    // A local room preview has no desktop service or update manager.
    Front(Prefs &, Program);
    ~Front();
    /// As a window. False if there is no way to draw it on this computer.
    bool open();
    /// A click on his head in the notification area, which is there.
    bool fromTray(const RECT &head);
    bool isWindowOpen() const { return window.handle && IsWindowVisible(window.handle); }
    void close();
    /// The window, and in it what can be made of him.
    void customize(bool fresh = false);
    void showUpdates(bool check);
    void showGames(int tab);
    void showStudio(Pages::Tool tool = Pages::Tool::Tricks, int trick = 0);
    void studioMenu(HMENU menu);
    bool studioCommand(UINT action);
    wstring timerLabel() const;
    bool followFromTray(HWND owner, bool installed);
    void petFile(bool save, wstring path = {}, bool geometryOnly = false, int visitor = -1, int minutes = 0);
    /// Another light, or something about the desktop that the pages show.
    void refresh();
    /// Draws what is due. Gives back how many seconds that is good for.
    double tick();
    HANDLE clock() const { return timer; } // set when the time has come

  private:
    friend struct PreviewWindowTests;
    struct Pane {
        HWND handle = nullptr;
        Where where = Where::Window;
        Ref<IDXGISwapChain1> chain;
        std::shared_ptr<Studio::Canvas> canvas;
        Size size;
        double k = 1;
        double due = 0, checkCoverAt = 0;
    };
    template <Where target> static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    LRESULT event(Pane &, UINT, WPARAM, LPARAM);
    bool pointTool(Pane &, Spot, bool held);
    LRESULT touch(Pane &, LPARAM screen); // which part of the window is there
    std::optional<updates::Action> pendingUpdate;
    void updateTick();
    std::future<PetDraft> importing;
    int guestSlot = -1, guestDuration = 0;
    std::shared_ptr<PetDownloads> downloads = std::make_shared<PetDownloads>();
    std::shared_ptr<StudioLife> life = std::make_shared<StudioLife>();
    std::optional<PhotoOutput> photo;
    void finishPhoto(HWND);
    double studioTick(double);
    bool focused = false;
    bool openedLiving = false;
    wstring lastBadge;
    void moreFiles(bool clips);
    void resumePet(PetDraft);
    bool copyPet = false;
    wstring issue;
    void finishImport();
    bool wake();
    void sleep();
    bool prepare(Pane &);
    void drop(Pane &);
    void paint(Pane &, bool hidden = false); // before anybody sees it
    void light(HWND);
    void makeWindow();
    void makePanel();
    void hang(); // the panel, by the tray
    void dismiss();
    void shown(Pane &, bool);
    void remember();
    void feedMouse(Pane &, Event::Kind, LPARAM client, uint32_t button = 0);
    int choose(const vector<wstring> &, bool redraw = true, HWND tray = nullptr); // from a menu
    vector<std::pair<wstring, wstring>> choosePrograms(HWND tray = nullptr, bool installed = false);
    double frame(const Pane &) const; // of the window, in pixels, where it can be made larger

    Prefs &prefs;
    Desktop *desktop = nullptr;
    Program program;
    std::unique_ptr<Studio> studio;
    std::unique_ptr<Pages> pages;
    std::shared_ptr<SetAccess> setAccess = std::make_shared<SetAccess>();
    Pane window, panel;
    Page page = Page::Cats; // the same in both of them
    RECT head{};
    bool dark = false, busy = false, painting = false, large = false;
    uint64_t pictures = 0;
    double closedAt = -10, dismissedAt = -10, lastTrail = 0;
    HANDLE timer = nullptr;
    HCURSOR dot = nullptr;
    UINT dotFor = 0;
    DWORD dotRole = 0;
    DotStyle dotLike;
    // For telling a double click.
    double pressedAt = -10;
    POINT pressedWhere{};
    uint32_t pressedButton = 0;
    int clicks = 1;
};
} // namespace win
