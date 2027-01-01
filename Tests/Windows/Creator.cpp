// Offscreen input tests. Feed the app's own controls without a desktop window, SendInput,
// screenshots, or access to anyone's profile. The regular bitmap tests are in Features.
#include "Front.hpp"
#include "NewYearLooks.hpp"
#include "StudioPresets.hpp"
#include "Encode.hpp"
#include <cstdarg>
#include <set>
#include <stdexcept>

namespace win {
extern bool preloadTestLibrary;
const updates::Path &testLibraryFolder();
// An in-memory replacement for Base.cpp's optional file logger. Only observe this test thread.
bool taking_notes = true;
thread_local int reactionSeen = 0, strokes = 0, previewSeen = 0;
void note(const char *format, ...) {
    if (!std::strcmp(format, "pet reaction %d") || !std::strcmp(format, "costume preview %d")) {
        va_list args;
        va_start(args, format);
        auto &observed = format[0] == 'p' ? reactionSeen : previewSeen;
        observed = va_arg(args, int);
        va_end(args);
    } else if (std::strcmp(format, "he is stroked on his page") == 0)
        strokes++;
}
} // namespace win
using namespace win;
#include "PhotoChecks.hpp"

namespace {
int checks = 0;
void expect(bool ok, const char *name) {
    if (!ok)
        throw std::runtime_error(name);
    ++checks;
}

class Scene {
    Studio &studio;
    const Where where;
    const bool dark;
    const double scale;
    std::shared_ptr<Studio::Canvas> canvas;
    double t = 100;
    std::vector<uint8_t> bytes;
    House house() {
        House h;
        h.life = life;
        h.photo = [this](PhotoOutput output) { photo = std::move(output); };
        h.downloads = downloads;
        h.customize = [&](bool fresh) {
            if (fresh)
                ++createRequests;
            pages.customize(fresh);
        };
        h.copy = [&] { pages.customize(true, true); };
        h.resume = [&](PetDraft pending) { pages.imported(exchange::complete(std::move(pending))); };
        h.updateView = [&] { return update; };
        h.programs = [&] {
            ++picks;
            return vector<std::pair<wstring, wstring>>{{pickedId, pickedName}};
        };
        h.audition = [&](const auto &rows) {
            acts = rows;
            return selectedAct;
        };
        h.update = [&](updates::Action action) { actions.push_back(action); };
        return h;
    }

  public:
    Prefs prefs;
    std::shared_ptr<StudioLife> life = std::make_shared<StudioLife>();
    std::optional<PhotoOutput> photo;
    std::shared_ptr<PetDownloads> downloads = std::make_shared<PetDownloads>();
    int picks = 0, selectedAct = -1, createRequests = 0;
    vector<wstring> acts;
    wstring pickedId, pickedName;
    updates::View update;
    vector<updates::Action> actions;
    Pages pages;
    Scene(Studio &s, bool dog, Where place = Where::Window, bool night = false, double k = 1,
          Page page = Page::Cats, Size window = {862, 541})
        : studio(s), where(place), dark(night), scale(k),
          canvas(s.canvas({int(std::lround((place == Where::Window ? window.wide : Pages::panelWide) * k)),
                           int(std::lround((place == Where::Window ? window.high : Pages::height(page)) * k))})),
          pages(s, prefs, house()) {
        if (!canvas)
            throw std::runtime_error("test canvas");
        prefs.choose(dog ? L"Biscuit" : L"Shadow");
        bytes.resize(size_t(canvas->size.wide) * canvas->size.high * 4);
        pages.ui.reduced = false;
    }
    double frame(double dt = 1. / 60) {
        const double requested = pages.draw(*canvas, scale, t, where, dark);
        t += dt;
        if (!pages.isFine())
            throw std::runtime_error("drawing a page");
        // Bound the outstanding GPU work when the toolkit runs without a display clock.
        if (!studio.read(*canvas, canvas->size, bytes.data(), size_t(canvas->size.wide) * 4))
            throw std::runtime_error("reading an offscreen page");
        return requested;
    }
    void skip(double dt) { t += dt; }
    bool save(const wstring &path) const {
        return encode(path, bytes.data(), canvas->size.wide, canvas->size.high);
    }
    const auto &pixels() const { return bytes; }
    int width() const { return canvas->size.wide; }
    void settle() {
        for (int i = 0; i < 37; ++i)
            frame();
    }
    void event(Event::Kind kind, Spot at, int count = 1) {
        Event e;
        e.kind = kind;
        e.at = at;
        e.button = SCPrimary;
        e.clicks = count;
        if (kind == Event::Move)
            pages.ui.anywhere = at;
        pages.ui.feed(e);
        frame();
    }
    void click(Spot at, int count = 1) {
        event(Event::Move, at);
        event(Event::Down, at, count);
        event(Event::Up, at, count);
        frame();
    }
    void context(Spot at) {
        event(Event::Move, at);
        for (const auto kind : {Event::Down, Event::Up}) {
            Event e;
            e.kind = kind;
            e.at = at;
            e.button = SCSecondary;
            pages.ui.feed(e);
            frame();
        }
        frame();
    }
    Spot center(Id key) const {
        for (const auto &control : pages.ui.controls)
            if (control.key == key && control.enabled) return control.box.middle();
        throw std::runtime_error("missing clickable control " + std::to_string(key));
    }
    void gridClick(Id key) {
        // Ask the actual keyboard scroller to reveal the item, then click
        // its on-screen rectangle. Never substitute a hand-coded position.
        const bool reduced = std::exchange(pages.ui.reduced, true);
        pages.ui.focusKey(key);
        frame();
        pages.ui.reduced = reduced;
        click(center(key));
    }
    void sheet(const wstring &title) {
        for (const auto &c : pages.ui.controls)
            if (c.group == id("sheets") && c.name == title) {
                const auto at = c.box.middle();
                click(at);
                return;
            }
        throw std::runtime_error("missing sheet " + narrow(title));
    }
    void type(const wstring &text) {
        for (auto c : text) {
            Event e;
            e.kind = Event::Letter;
            e.key = c;
            pages.ui.feed(e);
            frame();
        }
    }
    void key(UINT k, bool shift = false, bool control = false) {
        Event e;
        e.kind = Event::Key;
        e.key = k;
        e.shift = shift;
        e.control = control;
        pages.ui.feed(e);
        frame();
        frame();
    }
};

#include "PlayChecks.hpp"
#include "StudioChecks.hpp"
#include "CollectionChecks.hpp"
#include "RiversideUi.hpp"
#include "SetChecks.hpp"
#include "GroveUi.hpp"
#include "LibraryUi.hpp"
#include "CreatorGridUi.hpp"
#include "HomeUi.hpp"
#include "RoomChecks.hpp"

// Replay the same preview requests with a synthetic display clock. No HWND,
// real mouse events, monitor changes or game process are needed.
void pageTiming(Studio &studio) {
    Desktop::State state;
    const auto quiet = [&](bool showing = false) {
        return PageTiming::quietForUpdate(state, false, false, showing);
    };
    expect(!quiet() && quiet(true), "paused app can restart only from the visible updater");
    state.reason = Desktop::Active;
    expect(quiet() && !PageTiming::quietForUpdate(state, true, false, true) &&
               !PageTiming::quietForUpdate(state, false, true, false),
           "no automatic lookup during imports or editing");
    state.inGame = true;
    expect(!quiet() && !quiet(true), "full-screen activity takes priority over the updater");
    state.inGame = false;
    for (auto mode : {GameMode::Beside, GameMode::Dot}) {
        state.follower = mode;
        expect(!quiet(), "respect game following");
    }
    state.follower = GameMode::Away;
    for (auto reason : {Desktop::Game, Desktop::Screen, Desktop::Excluded, Desktop::OwnCursor,
                        Desktop::Crosshair, Desktop::FullScreen, Desktop::Video, Desktop::Snipping}) {
        state.reason = reason;
        expect(!quiet() && !quiet(true), "no timer check during protected activity");
    }
    const RECT game{0, 0, 3840, 2160}, left{-1700, 50, -838, 591}, right{3870, 150, 4500, 820};
    const RECT inside{130, 100, 992, 641}, partial{-2, 50, 860, 591};
    const auto rate = [&](Desktop::Reason reason, RECT page, bool cloaked, HRESULT status) {
        Scene s(studio, false);
        int drawn = 0;
        double due = 0;
        for (int tick = 0; tick < 60; ++tick) {
            const double t = tick / 60.;
            if (t + 1.e-7 < due) {
                s.skip(1. / 60);
                continue;
            }
            s.pages.ui.anywhere = {1100. + tick * 4., 260};
            const double requested = s.frame();
            due = t + PageTiming::delay(requested, reason, status, cloaked, PageTiming::covered(page, game));
            ++drawn;
        }
        return drawn;
    };
    const int normal = rate(Desktop::Active, left, false, S_OK);
    const int visible = rate(Desktop::Game, left, false, S_OK);
    const int hidden = rate(Desktop::Game, inside, false, S_OK);
    std::printf("Pets page, 60 simulated refreshes: normal %d, visible beside game %d, covered %d\n", normal, visible, hidden);
    expect(normal == 60 && visible == normal, "a game on the other monitor must not slow the visible Pets page");
    expect(hidden == 2, "keep the half-second check when fully covered");
    // Games can lock the pointer at their centre. This still has to animate,
    // even without any pointer events to wake the page.
    Scene locked(studio, false);
    locked.pages.ui.anywhere = {1920, 1080};
    bool matched = true;
    for (int i = 0; i < 60; ++i) {
        const auto request = locked.frame();
        matched &= PageTiming::delay(request, Desktop::Game, S_OK, false, false) == request && request <= .05;
    }
    expect(matched, "no artificial delay on a stationary game cursor");
    expect(PageTiming::covered(inside, game) && PageTiming::covered(game, game), "completely covered window");
    expect(!PageTiming::covered(partial, game) && !PageTiming::covered(right, game) &&
           !PageTiming::covered(left, game), "both spare monitors and partial visibility");
    expect(!PageTiming::covered({}, game) && !PageTiming::covered(inside, {}), "unknown bounds never prove occlusion");
    for (auto reason : {Desktop::Game, Desktop::Crosshair, Desktop::OwnCursor, Desktop::Excluded, Desktop::Active, Desktop::Disabled}) {
        for (double requested : {0., 1. / 240, 1. / 165, 1. / 60, .05, 1.5}) {
            expect(PageTiming::delay(requested, reason, S_OK, false, false) == requested, "visible page keeps its animation deadline");
            const double idle = std::max(requested, .5);
            expect(PageTiming::delay(requested, reason, DXGI_STATUS_OCCLUDED, false, false) == idle, "presentation reported occlusion");
            expect(PageTiming::delay(requested, reason, S_OK, true, false) == idle, "cloaked page");
            expect(PageTiming::delay(requested, reason, S_OK, false, true) == idle, "covered page preserves longer waits");
        }
    }
    expect(PageTiming::delay(0, Desktop::Screen, S_OK, false, false) == .5, "asleep or locked display");
    expect(PageTiming::delay(0, Desktop::Game, S_OK, false, true) == .5 &&
           PageTiming::delay(0, Desktop::Game, S_OK, false, false) == 0, "uncover without leaving the game");
}

void nose(Studio &studio, bool dog) {
    const Spot nose = dog ? Spot{548, 339} : Spot{564, 327};
    for (int action = 0; action < 3; action++) {
        Scene s(studio, dog);
        s.settle();
        reactionSeen = strokes = 0;
        s.event(Event::Move, nose);
        s.event(Event::Down, nose);
        if (action == 1)
            for (int i = 0; i < 20; ++i)
                s.frame();
        if (action == 2)
            s.event(Event::Move, {nose.x + 16, nose.y - 10});
        s.event(Event::Up, nose);
        for (int i = 0; i < 6; ++i)
            s.frame();
        std::printf("  nose %d reaction %d strokes %d\n", action, reactionSeen, strokes);
        if (action == 0)
            expect(reactionSeen == SCFlourishSneeze && !strokes, "a brief nose tap sneezes");
        else
            expect(!reactionSeen && strokes > 0, action == 1 ? "a hold pets the face" : "dragging pets the face");
    }
}

void greetingsOn(Studio &studio, bool dog, Where place) {
    Scene s(studio, dog, place, dog);
    s.settle();
    const Spot pet = s.center(id("pat"));
    for (size_t i = 1; i < std::size(welcome); i++) {
        const auto choice = welcome[i];
        if (place == Where::Window) {
            s.click(s.center(id("customize")));
            expect(s.pages.isCustomizing(), "Customize opens");
            s.sheet(L"Details");
            s.click(s.center(Ui::choiceKey(id("favorite"), int(i))));
            s.click(s.center(id("try greeting")));
            expect(s.prefs.profile().favorite != choice, "preview leaves the saved pet unchanged");
            s.click(s.center(win::id("done tailoring")));
            expect(!s.pages.isCustomizing() && s.prefs.profile().favorite == choice, "selected greeting saved by Done");
        } else {
            auto p = s.prefs.profile();
            p.favorite = choice;
            s.prefs.keep(s.prefs.cat, p);
        }
        reactionSeen = 0;
        s.click(pet, 2);
        expect(reactionSeen == reaction(choice, 0), "the double click requests the saved reaction");
    }
    s.pages.ui.reduced = true;
    reactionSeen = 0;
    s.click(pet, 2);
    expect(reactionSeen == 0, "reduced motion suppresses double-click tricks");
}

void gameChooser(Studio &studio) {
    for (const auto place : {Where::Window, Where::Panel}) {
        const bool panel = place == Where::Panel;
        Scene s(studio, false, place, panel);
        s.pages.turn(Page::Settings);
        s.pages.gamesPage(0);
        s.frame();
        const auto tab = [&](int i) {
            s.click({(panel ? 16. : 28.) + (i + .5) * (panel ? 87. : 201.5), panel ? 125. : 149.});
            expect(s.pages.gamesTab == i, "switch Games & Apps section");
        };
        const double right = panel ? 180 : 650;
        s.click({right, panel ? 358. : 280.});
        expect(s.prefs.sight.enabled && s.prefs.mode() == 2, "crosshair leaves desktop alone");
        s.click({right, panel ? 412. : 342.});
        expect(s.pages.sightPage == 0 && s.pages.aiming, "edit crosshair from Behavior");
        s.key(VK_ESCAPE);
        expect(s.pages.sightPage == -1 && s.pages.aiming, "back returns to Games & Apps");
        s.click({right, panel ? 299. : 209.});
        expect(!s.prefs.sight.enabled, "switch back to Free Roam");
        tab(2);
        const wstring a = L"file:c:\\games\\player.exe", b = L"app:example_abc!studio";
        s.pickedId = a;
        s.pickedName = L"Cloud Climber";
        s.click({panel ? 100. : 588., panel ? 314. : 201.});
        expect(s.picks == 1 && s.prefs.followed.at(a).cursor == GameMode::Beside,
               "installed app defaults to App cursor");
        s.pickedId = b;
        s.pickedName = L"Star Garden";
        s.click({panel ? 300. : 765., panel ? 314. : 201.});
        expect(s.picks == 2 && s.prefs.followed.size() == 2 &&
                   s.prefs.followed.at(b).cursor == GameMode::Beside,
               "open apps picker");
        s.click({panel ? 290. : 729., panel ? 397. : 284.});
        expect(s.prefs.followed.at(a).cursor == GameMode::Dot &&
                   s.prefs.followed.at(b).cursor == GameMode::Beside,
               "per-row change is isolated");
        tab(3);
        s.pickedId = L"flight.exe";
        s.pickedName = L"Mountain Flight";
        s.click({panel ? 80. : 250., panel ? 508. : 490.});
        expect(s.prefs.sight.games.count(L"flight.exe") && s.prefs.followed.size() == 2,
               "game list is independent");
        tab(2);
        s.click({panel ? 342. : 813., panel ? 361. : 247.});
        expect(!s.prefs.followed.contains(a) && s.prefs.followed.contains(b), "remove one rule");
        s.key(VK_ESCAPE);
        expect(!s.pages.aiming && s.prefs.mode() == 2, "return to settings");
    }
}

void arrows(Studio &studio) {
    for (const auto place : {Where::Window, Where::Panel}) {
        const bool panel = place == Where::Panel;
        Scene s(studio, false, place, panel);
        s.pages.page = Page::Settings;
        s.pages.editing = true;
        auto &mark = s.prefs.dot;
        mark.inner = 0x478bcc;
        mark.text.kind = TextPointer::Slim;
        s.frame();
        const double x = panel ? 149 : 373, y = panel ? 424 : 425;
        const Spot grip{x,y};
        expect(!s.pages.onDivider(grip), "no invisible divider in the main dot tab");
        // Use the real segment, including the fifth (Tools) tab. The
        // previous hard-coded four-tab center now falls over Styles.
        const auto arrowsTab = s.center(Ui::choiceKey(id("cursor type"), 2));
        expect(arrowsTab.x > 0 && arrowsTab.x < s.width(), "Arrows tab visible");
        s.click(arrowsTab);
        expect(s.pages.onDivider(grip), "arrows tab exposes a real divider");
        s.click({panel ? 280. : 535.,panel ? 277. : 284.});
        expect(mark.arrows.open, "open tips");
        s.click({panel ? 197. : 393.,panel ? 320. : 326.});
        expect(mark.arrows.length < 24 && mark.arrows.length >= 20, "resize the arrows");
        s.click({panel ? 113. : 333.,panel ? 367. : 370.});
        expect(!mark.arrows.titleBars, "disable movement over captions");
        const Spot next{x+67,y};
        s.event(Event::Move,grip);
        s.event(Event::Down,grip);
        s.event(Event::Move,next);
        expect(s.pages.onDivider({0,0}), "divider drag retains capture");
        s.event(Event::Up,next);
        s.frame();
        expect(!s.pages.onDivider(grip) && s.pages.onDivider(next), "sample panes follow a real drag");
        s.click({panel ? 231. : 550.,panel ? 87. : 112.});
        expect(mark.arrows == ArrowStyle{} && mark.inner == 0x478bcc && mark.text.kind == TextPointer::Slim,
               "reset just the arrows");
        s.click({panel ? 313. : 629.,panel ? 87. : 112.});
        expect(!s.pages.editing && !s.pages.onDivider(next), "leave the demo with no stale cursor");
    }
    std::puts("Directional arrow preview, size, title bars, divider and reset passed in both layouts");
}
void spareControls(Studio &studio) {
    for (const auto place : {Where::Window, Where::Panel}) {
        const bool panel = place == Where::Panel;
        Scene s(studio, false, place, panel);
        s.pages.page = Page::Settings;
        s.pages.aiming = true;
        s.pages.sightPage = -1;
        auto &game = s.prefs.sight;
        s.frame();
        s.click({panel ? 141. : 336., panel ? 126. : 148.});
        expect(s.pages.gamesTab == 1 && game.mode() == GameMode::Away, "open free roam");
        auto &options = game.roam;
        const auto toggle = [&](int n) {
            s.click({panel ? 135. : 650., (panel ? 341. : 205.) + (panel ? 28. : 37.) * n});
        };
        const RoamSettings prior = options;
        expect(prior.enabled && prior.play && prior.windows && prior.wallpaper && prior.memes, "activities default on");
        const int demos[]{Wander::Jump, Wander::Chase, Wander::Toss, Wander::Dive};
        for (int i = 0; i < 4; ++i) {
            s.click({(panel ? 48. : 74.) + i * (panel ? 70.8 : 97.6), panel ? 301. : 401.});
            expect((s.pages.spareDemo == demos[i] || (i == 1 && s.pages.spareDemo == Wander::Toss)) &&
                       options == prior && s.prefs.cat == L"Shadow",
                   "preview independent of desktop settings");
        }
        const Spot cycle{panel ? 326. : 462., panel ? 299. : 402.};
        s.click(cycle);
        expect(s.pages.previewAct() == 1, "first family preview on a separate route");
        s.click(cycle);
        expect(s.pages.previewAct() == 2, "second request cycles without restarting the deck");
        s.selectedAct = 3;
        s.context(cycle);
        expect(s.acts.size() == 8 && s.acts.front().starts_with(L"Crab Jump") && s.pages.previewAct() == 4,
               "right-click selects only cat performances");
        s.selectedAct = 2;
        s.click({panel ? 352. : 499., cycle.y});
        expect(s.pages.previewAct() == 3 && options == prior, "menu arrow plays a named act");
        toggle(5);
        s.click(cycle);
        expect(!options.memes && !s.pages.previewAct(), "disabled performances stop and ignore clicks");
        toggle(5);
        s.prefs.tricks = false;
        s.click(cycle);
        expect(!s.pages.previewAct() && options.memes, "Little tricks temporarily suspends acts");
        s.prefs.tricks = true;
        s.pages.ui.reduced = true;
        s.click(cycle);
        expect(!s.pages.previewAct(), "reduce motion keeps the preview still");
        s.pages.ui.reduced = false;
        toggle(0);
        expect(!options.fullscreen && options.enabled, "full screen independent of roaming");
        toggle(1);
        toggle(3);
        expect(!options.enabled && options.play, "watch preserves disabled choices");
        toggle(1);
        toggle(2);
        expect(!options.windows && options.play && options.wallpaper, "disable jumps only");
        toggle(3);
        toggle(4);
        expect(options.enabled && !options.play && !options.wallpaper, "roam with quiet activities");
        game.resetDesign();
        expect(!options.fullscreen && !options.windows && !options.play && !options.wallpaper,
               "crosshair reset leaves spare settings alone");
        s.key(VK_ESCAPE);
        expect(!s.pages.aiming && s.pages.page == Page::Settings, "return to normal settings");
    }
    std::puts("Spare screen previews, controls, opt-outs and navigation passed on both pages");
}
void updateControls(Studio &studio) {
    using namespace updates;
    for (const auto place : {Where::Window, Where::Panel}) {
        const bool panel = place == Where::Panel;
        Scene s(studio, false, place, panel);
        s.pages.page = Page::Settings;
        s.frame();
        const Spot open = s.center(id("open updates"));
        const Spot main{panel ? 180. : 245., panel ? 296. : 316.};
        const Spot second{panel ? 180. : 536., panel ? 338. : 316.};
        const Spot daily{panel ? 86. : 168., panel ? 394. : 386.};
        s.click(open);
        expect(s.pages.updatesOpen && s.actions.empty(), "opening Updates does not contact GitHub");
        const auto clicked = [&](Spot point, Action expected) {
            s.actions.clear();
            s.frame();
            s.click(point);
            expect(s.actions.size() == 1 && s.actions.front() == expected, "update action fired once");
        };
        clicked(daily, Action::Daily);
        clicked(main, Action::Check);
        clicked(second, Action::Local);
        s.update.phase = Phase::Checking;
        clicked(main, Action::Cancel);
        s.update.phase = Phase::Available;
        s.update.latest = L"3.8.3";
        s.update.bytes = 159000000;
        clicked(main, Action::Download);
        clicked(second, Action::Cancel);
        s.update.phase = Phase::Downloading;
        clicked(main, Action::Cancel);
        s.update.phase = Phase::Ready;
        clicked(main, Action::Install);
        clicked(second, Action::Cancel);
        s.key(VK_ESCAPE);
        expect(!s.pages.updatesOpen && s.prefs.cat == L"Shadow" && !s.prefs.sound, "leave Updates without changing a pet");
        s.click(open);
        expect(s.pages.updatesOpen, "open from availability badge");
        s.pages.turn(Page::Cats);
        expect(!s.pages.updatesOpen, "page change closes updates");
    }
    std::puts("Updates controls passed in the main window and tray panel");
}

void wearAndRemove(Studio &studio, SCSpecies family) {
    const bool dog = canine(family);
    Scene s(studio, dog, Where::Window, !dog);
    s.prefs.chooseKind(family);
    const auto id = s.prefs.cat;
    Profile original;
    original.finish.hat = Hat::crown;
    original.finish.wear = Wear::bandana;
    original.finish.coat = 0x202a51;
    original.finish.eyes = 0xa4d5fe;
    original.favorite = Greeting::Hop;
    s.prefs.keep(id, original);
    s.settle();
    auto open = [&](const wchar_t *tab) {
        s.pages.customize();
        s.frame();
        s.sheet(tab);
    };
    const auto save = [&] {
        s.click(s.center(win::id("done tailoring")));
        expect(!s.pages.isCustomizing(), "Done closes the draft");
    };
    const auto gesture = [&](int kind) {
        reactionSeen = 0;
        s.click(s.center(win::id("pat")), 2);
        if (reactionSeen != kind)
            std::fprintf(stderr, "Pet %s expected %d, received %d\n", narrow(id).c_str(), kind,
                         reactionSeen);
        expect(reactionSeen == kind, "window double-click follows Details");
    };
    open(L"Sets");
    s.click(s.center(Ui::choiceKey(win::id("full sets"), 0)));
    s.key(VK_ESCAPE);
    expect(s.prefs.profile() == original && !s.pages.isCustomizing(), "Escape discards a costume");
    vector<const Costume *> choices;
    for (const auto &choice : costumes)
        if (choice.family == family)
            choices.push_back(&choice);
    const int count = family >= SCSpeciesSquirrel ? 2 : family >= SCSpeciesOtter ? 3 : woodland(family) ? 5 : 8;
    expect(int(choices.size()) == count, "complete costume grid for this family");
    for (int i = 0; i < int(choices.size()); ++i) {
        const auto &style = *choices[size_t(i)];
        const auto before = s.prefs.profile();
        open(L"Sets");
        previewSeen = 0;
        s.click(s.center(Ui::choiceKey(win::id("full sets"), i)));
        expect(previewSeen == style.kind, "a card previews the right costume");
        previewSeen = 0;
        s.click(s.center(win::id("replay costume")));
        expect(previewSeen == style.kind, "Replay repeats the current preview");
        if (!i)
            s.click(s.center(win::id("my colors")));
        expect(s.prefs.profile() == before, "trying a costume leaves the original alone");
        save();
        const auto &profile = s.prefs.profile();
        expect(profile.finish.meme == style.kind && profile.finish.ownMemeCoat && !profile.finish.regularReaction,
               "save the selected look and personal colours");
        expect(profile.favorite == original.favorite && profile.finish.hat == original.finish.hat &&
               profile.finish.coat == original.finish.coat && !profile.face.empty(), "saved outfit, greeting and thumbnail");
        gesture(style.kind);
        Scene panel(studio, dog, Where::Panel, dog);
        panel.prefs.chooseKind(family);
        panel.prefs.keep(id, profile);
        panel.settle();
        reactionSeen = 0;
        panel.click(panel.center(win::id("pat")), 2);
        expect(reactionSeen == style.kind, "tray panel uses the same double-click");
    }
    open(L"Details");
    s.click(s.center(win::id("costume reaction")));
    save();
    expect(s.prefs.profile().finish.regularReaction, "Details restores the normal greeting");
    gesture(SCFlourishHop);
    const auto saved = s.prefs.profile();
    open(L"Sets");
    s.click(s.center(win::id("remove costume")));
    s.key(VK_ESCAPE);
    expect(s.prefs.profile() == saved && saved.face == s.prefs.profile().face, "cancel Take off");
    open(L"Sets");
    s.click(s.center(win::id("remove costume")));
    save();
    expect(s.prefs.profile() == original, "Take off restores the underlying outfit and greeting");
    gesture(SCFlourishHop);

    s.pages.ui.reduced = true;
    open(L"Sets");
    previewSeen = 0;
    s.click(s.center(Ui::choiceKey(win::id("full sets"), 0)));
    expect(!s.pages.ui.assist(win::id("replay costume"), true),
           "replay stays disabled with reduced motion");
    expect(!previewSeen, "reduced motion suppresses costume previews");
    save();
    gesture(0);
    s.pages.ui.reduced = false;
    s.pages.customize();
    s.frame();
    s.click(s.center(Ui::choiceKey(win::id("dye", 0), 3))); // A different coat
    save();
    expect(s.prefs.profile().finish.ownMemeCoat && s.prefs.profile().finish.coat == 0x8c533e, "editing a covered colour reveals it");
    open(L"Outfit");
    s.click(s.center(Ui::choiceKey(win::id("rack"), 2))); // Neck
    s.click(s.center(Ui::choiceKey(win::id("wear"), 1))); // Collar, the second neckwear button
    save();
    expect(!s.prefs.profile().finish.meme && s.prefs.profile().finish.wear == Wear::collar,
           "editing a covered outfit reveals it");
}

void createInCostume(Studio &studio, bool dog) {
    Scene s(studio, dog);
    s.pages.customize(true);
    s.frame();
    s.gridClick(win::id("coat", dog ? 9 : 1));
    s.sheet(L"Sets");
    previewSeen = 0;
    s.click(s.center(Ui::choiceKey(win::id("full sets"), 0)));
    expect(previewSeen == (dog ? SCFlourishGeeble : SCFlourishGnarp), "pointer selects the first costume");
    s.key(VK_RIGHT);
    expect(previewSeen == (dog ? SCFlourishWow : SCFlourishKeys), "arrow after click selects the next costume");
    s.key(VK_DOWN);
    expect(previewSeen == (dog ? SCFlourishBonk : SCFlourishHuh), "down moves a row");
    s.key(VK_UP);
    expect(previewSeen == (dog ? SCFlourishWow : SCFlourishKeys), "up moves back a row");
    s.click(s.center(win::id("done tailoring")));
    const auto &p = s.prefs.profile();
    expect(p.isMade() && p.finish.lookKey == (dog ? L"shiba" : L"snowshoe"), "creator retains the new base");
    expect(p.finish.meme == (dog ? SCFlourishWow : SCFlourishKeys) && !p.finish.ownMemeCoat &&
           !p.face.empty(), "create and keyboard-select a costume");
    s.pages.customize();
    s.frame();
    s.sheet(L"Sets");
    s.click(s.center(win::id("remove costume")));
    s.click(s.center(win::id("done tailoring")));
    expect(!s.prefs.profile().finish.meme && s.prefs.profile().finish.lookKey == (dog ? L"shiba" : L"snowshoe"),
           "removing a saved costume retains the creator design");
}

void wildCreator(Studio &studio, SCSpecies species) {
    const auto templates = CatFile::kind(species);
    vector<int> sets;
    for (const auto &style : costumes)
        if (style.family == species) sets.push_back(style.kind);
    const int first = sets.front(), last = sets.back();
    const int columns = templates.size() > 6 ? 4 : templates.size() > 4 ? 3 : 2;
    Scene s(studio, false, Where::Window, templates.size() > 6);
    s.frame();
    s.click(s.center(win::id("kinds")));
    s.click(s.center(win::id("family tile", species)));
    expect(s.prefs.family() == species && s.prefs.cat == speciesInfo(species).favorite, "picker opens on the default pet");
    s.settle();
    s.click(s.center(win::id("create")));
    expect(s.pages.isCustomizing(), "plus on the rail opens the creator");
    s.gridClick(Ui::choiceKey(win::id("base"), columns));
    s.sheet(L"Sets");
    previewSeen = 0;
    s.click(s.center(Ui::choiceKey(win::id("full sets"), 0)));
    expect(previewSeen == first, "first wild card");
    for (size_t i = 1; i < sets.size(); ++i)
        s.key(VK_RIGHT);
    expect(previewSeen == last, "keyboard reaches the last available card");
    s.click(s.center(win::id("done tailoring")));
    const auto id = s.prefs.cat;
    const auto saved = s.prefs.profile();
    expect(saved.isMade() && saved.base == templates[columns]->name && saved.finish.lookKey.empty(), "unique wild breed retained");
    expect(s.prefs.family() == species && s.prefs.called() == (wstring(L"My ") + speciesInfo(species).noun) && saved.finish.meme == last && !saved.face.empty(),
           "wild name, costume and portrait saved");
    s.click(s.center(win::id("kinds")));
    s.click(s.center(win::id("family tile", SCSpeciesCat)));
    expect(s.prefs.cat == L"Shadow" && !s.prefs.profile().finish.meme, "switching back leaves the original cat intact");
    s.click(s.center(win::id("kinds")));
    s.click(s.center(win::id("family tile", species)));
    expect(s.prefs.cat == id && s.prefs.profile() == saved, "last custom wild pet remembered");
    s.settle();
    reactionSeen = 0;
    s.click(s.center(win::id("pat")), 2);
    expect(reactionSeen == last, "custom wild pet plays the saved action");
    s.pages.customize();
    s.frame();
    s.click(s.center(win::id("remove")));
    s.click(s.center(win::id("go")));
    expect(s.prefs.cat == saved.base && !s.prefs.pets.count(id) && s.prefs.everyone(species).size() == CatFile::kind(species).size(), "remove one wild design only");
}

void make(Studio &studio, bool dog) {
    Scene s(studio, dog, Where::Window, !dog);
    s.frame();
    const auto original = s.prefs.cat;
    const auto originalCount = s.prefs.everyone(dog ? SCSpeciesDog : SCSpeciesCat).size();
    s.click(s.center(id("create")));
    expect(s.pages.isCustomizing(), "the plus opens the creator");
    s.gridClick(win::id("coat", dog ? 9 : 1));
    s.click(s.center(win::id("cancel")));
    expect(!s.pages.isCustomizing() && s.prefs.cat == original && s.prefs.pets.empty(), "cancel a new pet");
    vector<wstring> made;
    for (int copy = 0; copy < 2; copy++) {
        s.pages.customize(true);
        s.frame();
        s.gridClick(win::id("coat", dog ? 9 : 1));
        s.key(VK_RIGHT);
        s.key(VK_LEFT);
        s.click(s.center(win::id("done tailoring")));
        const auto &p = s.prefs.profile();
        expect(p.isMade() && p.finish.lookKey == (dog ? L"shiba" : L"snowshoe"), "select a style with pointer and keyboard");
        expect(p.base == (dog ? L"Koda" : L"Latte") && !p.face.empty(), "the correct base and custom face were saved");
        expect(s.prefs.everyone(dog ? SCSpeciesDog : SCSpeciesCat).size() == originalCount + copy + 1, "only Create adds to the rail");
        made.push_back(s.prefs.cat);
    }
    expect(made[0] != made[1] && s.prefs.called(made[0]) != s.prefs.called(made[1]), "duplicates have separate IDs and default names");
    const auto before = s.prefs.profile();
    s.pages.customize();
    s.frame();
    s.sheet(L"Looks");
    s.gridClick(win::id("coat", dog ? 10 : 2));
    s.key(VK_ESCAPE);
    expect(!s.pages.isCustomizing() && s.prefs.profile() == before && s.prefs.profile().face == before.face, "cancel preserves saved design and face");
    s.pages.customize();
    s.frame();
    s.click(s.center(win::id("remove")));
    s.click(s.center(win::id("go")));
    expect(!s.pages.isCustomizing() && s.prefs.cat == before.base && !s.prefs.pets.count(made[1]), "remove just one duplicate");
    expect(s.prefs.pets.count(made[0]) && !s.prefs.pets.count(original), "other design and original unaffected");
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        auto studio = Studio::open(argc > 1 && !std::wcscmp(argv[1], L"--warp"));
        if (argc == 4 && !std::wcscmp(argv[1], L"--refresh-library")) {
            preloadTestLibrary = false;
            expect(bool(studio), "private library UI device");
            refreshUI(*studio, argv[2], argv[3]);
            return 0;
        }
        expect(bool(studio), "graphics device");
        if (argc >= 2 && !std::wcscmp(argv[1], L"--outfits")) {
            for (auto family : families) {
                if (argc > 2 && _wtoi(argv[2]) != int(family))
                    continue;
                std::printf("Testing %s\n", narrow(speciesInfo(family).title).c_str());
                std::fflush(stdout);
                if (woodland(family))
                    wildCreator(*studio, family);
                else {
                    createInCostume(*studio, canine(family));
                    make(*studio, canine(family));
                }
                wearAndRemove(*studio, family);
            }
            std::printf("PASS %d saved outfit and gesture checks\n", checks);
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[1], L"--rooms")) {
            roomArtChecks(*studio, argc > 2 ? argv[2] : L"");
            return 0;
        }
        if (argc == 2 && !std::wcscmp(argv[1], L"--home")) {
            roomControls(*studio);
            return 0;
        }
        if (argc == 2 && !std::wcscmp(argv[1], L"--gestures")) {
            for (bool dog : {false, true}) {
                nose(*studio, dog);
                for (Where w : {Where::Window, Where::Panel})
                    greetingsOn(*studio, dog, w);
            }
            std::printf("PASS %d nose, petting and greeting checks\n", checks);
            return 0;
        }
        if (argc > 1 && (!std::wcscmp(argv[1], L"--wardrobe") || !std::wcscmp(argv[1], L"--look-downloads"))) {
            const bool starter = !std::wcscmp(argv[1], L"--look-downloads");
            preloadTestLibrary = !starter;
            creatorGrids(*studio, starter, argc > 2 ? argv[2] : L"");
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[1], L"--library")) {
            preloadTestLibrary = false;
            libraryUI(*studio, argc > 2 ? argv[2] : L"");
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--grove")) {
            preloadTestLibrary = false;
            groveUI(*studio);
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--sets")) {
            setChecks(*studio);
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--riverside")) {
            riversideUI(*studio);
            return 0;
        }
        if (argc == 3 && !std::wcscmp(argv[1], L"--gala-clock")) {
            galaClockChecks(*studio, argv[2]);
            return 0;
        }
        if (argc > 1 && (!std::wcscmp(argv[1], L"--collections") || !std::wcscmp(argv[argc - 1], L"--collections"))) {
            collectionChecks(*studio, argc > 2 && !std::wcscmp(argv[1], L"--collections") ? argv[2] : L"");
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--divider")) {
            arrows(*studio);
            std::printf("PASS %d divider controls\n", checks);
            return 0;
        }
        const int first = argc > 1 && !std::wcscmp(argv[1], L"--warp") ? 2 : 1;
        if (argc > first && !std::wcscmp(argv[first], L"--studio")) {
            studioChecks(*studio, argc > first + 1 ? argv[first + 1] : L"");
            return 0;
        }
        if (argc > first && !std::wcscmp(argv[first], L"--photo")) {
            photoChecks(*studio, argc > first + 1 ? argv[first + 1] : L"",
                        argc > first + 2 ? argv[first + 2] : L"");
            return 0;
        }
        if (argc > first && !std::wcscmp(argv[first], L"--play")) {
            playChecks(*studio, argc > first + 1 ? argv[first + 1] : L"");
            return 0;
        }
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--games")) {
            gameChooser(*studio);
            spareControls(*studio);
            std::printf("PASS %d Games & Apps controls\n", checks);
            return 0;
        }
        pageTiming(*studio);
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--timing")) {
            std::printf("PASS %d page timing checks\n", checks);
            return 0;
        }
        updateControls(*studio);
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--updates")) {
            std::printf("PASS %d updates controls\n", checks);
            return 0;
        }
        spareControls(*studio);
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--spare")) {
            std::printf("PASS %d spare, updates and timing checks\n", checks);
            return 0;
        }
        arrows(*studio);
        if (argc > 1 && !std::wcscmp(argv[argc - 1], L"--arrows")) {
            std::printf("PASS %d arrow, spare, update and timing checks\n", checks);
            return 0;
        }
        playChecks(*studio);
        gameChooser(*studio);
        collectionChecks(*studio);
        riversideUI(*studio);
        expect(CatFile::all().size() == 118 && CatFile::named(L"Looks") && CatFile::named(L"Looks")->name != L"Looks", "32 styles do not add premade pets");
        const auto atlas = Resource::find(L"LOOKS", L"FACE");
        int width = 0, height = 0;
        expect(atlas && !decode(atlas, width, height).empty() && width == 576 && height == 1152, "all 32 thumbnails embedded");
        for (bool dog : {false, true}) {
            std::printf("Testing %s\n", dog ? "dogs" : "cats");
            std::printf("Costumes\n");
            std::fflush(stdout);
            createInCostume(*studio, dog);
            wearAndRemove(*studio, dog ? SCSpeciesDog : SCSpeciesCat);
            std::puts("Gestures and original designs");
            nose(*studio, dog);
            make(*studio, dog);
            for (Where w : {Where::Window, Where::Panel})
                greetingsOn(*studio, dog, w);
        }
        for (auto family : families) {
            if (!woodland(family)) continue;
            std::printf("Testing %s\n", narrow(speciesInfo(family).title).c_str());
            std::fflush(stdout);
            wildCreator(*studio, family);
            wearAndRemove(*studio, family);
        }
        std::printf("PASS %d creator, gesture and cancellation checks\n", checks);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, e.what());
        return 1;
    }
    return 0;
}
