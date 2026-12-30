#pragma once
#include "LivingArt.hpp"
#include "LivingHost.hpp"
#include "CursorDecor.hpp"
#include "LivingInkPanel.hpp"

namespace win {
struct House;
class LivingPage {
  public:
    LivingPage(Prefs &, House &);
    using Portrait = std::function<const Art &(const wstring &)>;
    bool draw(Ui &, const CatRef &, Box, bool compact, const Portrait &);
    const LivingScene &state() const { return scene; }
    void message(const wstring &text);
    void joined();

  private:
    enum Tab { Friends, Place, Shows, Options, Ink };
    enum Card { Main, Invite, Character, Visit, Habits, ChooseSpot, ChooseRoutine };
    void room(Ui &, const CatRef &, Box);
    void roster(Ui &, Box, const Portrait &);
    void personality(Ui &, Box);
    void habits(Ui &, Box);
    void spots(Ui &, Box, const wstring &member);
    void routines(Ui &, Box, const wstring &member);
    void practice(Ui &, int event);
    void visit(Ui &, Box);
    void invite(Ui &, Box, const Portrait &);
    void furniture(Ui &, Box);
    void performances(Ui &, Box);
    void options(Ui &, Box);
    void simulate(Ui &, const CatRef &, Box);
    void perform(Ui &, int, const LivingPiece *item = nullptr);
    void liveToggle(Ui &);
    void changed(Ui &);
    wstring who(int i) const;
    wstring name(int i) const;
    void resetDemo();
    void beginInvite(int);
    void movePiece(Ui &, SCPoint, bool);
    void screen(Ui &, Box);

    Prefs &prefs;
    House &house;
    LivingScene scene;
    LivingArt art;
    CursorEffects trail;
    LivingInkPanel ink;
    LiveButtons buttons;
    Tab tab = Friends;
    Card card = Main;
    int chosen = 0, duration = 0, theater = 0, first = 0, screenIndex = 0, screens = 1;
    int selected = -1;
    double time = 0, checkAt = 0, feedbackUntil = 0, previous = 0;
    bool compact = false, shelf = true, editing = false;
    uintptr_t mockHandle = 1;
    wstring query, feedback, habitMember;
    Spot mouse{.45, .72}, mock{.22, .43}, offset{};
    enum Drag { None, Window, Furniture } drag = None;
    Box area{};
    std::optional<Prefs> trial;
    int example = 0, performer = 0, lead = 0, partner = -1;
    int hour = 0;
    bool acted = false;
    double started = 0, beganPlaying = -1;
    unsigned propKey = 0;
    bool confirm = false;
};
} // namespace win
