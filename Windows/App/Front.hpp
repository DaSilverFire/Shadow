#pragma once
// The app on the screen: a window like any other when it is opened, and once that is closed a
// panel over the notification area. Both have the same pages, and there is only ever one of them.
// The counterpart of AppWindow.swift and MenuPanel.swift.
#include "Desktop.hpp"
#include "Pages.hpp"

namespace win {
class Front {
  public:
    /// `changed` is called when a setting has been, `closed` when the window is, and `quit` for
    /// the button in the panel.
    struct Program {
        std::function<void()> changed, closed, quit;
    };
    Front(Prefs &, Desktop &, Program);
    ~Front();
    /// As a window. False if there is no way to draw it on this computer.
    bool open();
    /// A click on his head in the notification area, which is there.
    bool fromTray(const RECT &head);
    bool isWindowOpen() const { return window.handle && IsWindowVisible(window.handle); }
    void close();
    /// The window, and in it what can be made of him.
    void customize(bool fresh = false);
    /// Another light, or something about the desktop that the pages show.
    void refresh();
    /// Draws what is due. Gives back how many seconds that is good for.
    double tick();
    HANDLE clock() const { return timer; } // set when the time has come

  private:
    struct Pane {
        HWND handle = nullptr;
        Where where = Where::Window;
        Ref<IDXGISwapChain1> chain;
        std::shared_ptr<Studio::Canvas> canvas;
        Size size;
        double k = 1;
        double due = 0;
    };
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    LRESULT event(Pane &, UINT, WPARAM, LPARAM);
    LRESULT touch(Pane &, LPARAM screen); // which part of the window is there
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
    int choose(const vector<wstring> &); // from a menu
    vector<std::pair<wstring, wstring>> choosePrograms();
    double frame(const Pane &) const; // of the window, in pixels, where it can be made larger

    Prefs &prefs;
    Desktop &desktop;
    Program program;
    std::unique_ptr<Studio> studio;
    std::unique_ptr<Pages> pages;
    Pane window, panel;
    Page page = Page::Cats; // the same in both of them
    RECT head{};
    bool dark = false, busy = false, painting = false, large = false;
    uint64_t pictures = 0;
    double closedAt = -10, dismissedAt = -10, lastTrail = 0;
    HANDLE timer = nullptr;
    HCURSOR dot = nullptr;
    UINT dotFor = 0;
    DotStyle dotLike;
    // For telling a double click.
    double pressedAt = -10;
    POINT pressedWhere{};
    uint32_t pressedButton = 0;
    int clicks = 1;
};
} // namespace win
