#pragma once
// Exercise the actual Windows page, input routing and 3D compositor using
// private targets. The live start button is deliberately never activated.
#include "Pages.hpp"
#include "LivingLayers.hpp"
#include <filesystem>
#include <cstdio>
#include <set>
#include <stdexcept>

namespace win::living_tests {
struct Proof {
    int checks = 0;
    void check(bool condition, std::string what) {
        ++checks;
        if (!condition)
            throw std::runtime_error("Living Desktop: " + what);
    }
};
struct Room : Proof {
    Studio &s;
    std::filesystem::path out;
    int w, h;
    bool dark, panel, preview;
    double k;
    double time = win::now();
    Prefs prefs;
    std::shared_ptr<Studio::Canvas> canvas;
    std::shared_ptr<LivingHost> host = std::make_shared<LivingHost>();
    int saves = 0, slot = -1, duration = 0;
    Pages pages;
    House home() {
        House a;
        a.preview = preview;
        a.livingHour = [] { return 19; };
        if (preview)
            a.live = host;
        a.livingDisplays = [] { return 2; };
        a.changed = [this] { ++saves; };
        a.inviteGuest = [this](int index, int minutes) {
            slot = index;
            duration = minutes;
        };
        return a;
    }
    Room(Studio &g, const std::filesystem::path &root, int width, int height, double scale, bool night,
         bool rehearsal = true)
        : s(g), out(root / (std::to_wstring(width) + L"-" + std::to_wstring(height) +
                            (night ? L"-dark" : L"-light"))),
          w(width), h(height), dark(night), panel(w == 380), preview(rehearsal), k(scale),
          canvas(s.canvas({int(std::lround(w * k)), int(std::lround(h * k))})), pages(g, prefs, home()) {
        check(canvas && std::filesystem::create_directories(out), "new render target");
        prefs.modelDirectory = (out / L"Private").wstring();
        pages.ui.reduced = false;
        pages.turn(Page::Studio);
    }
    void frame(int n = 1, double dt = 1. / 30.) {
        for (int i = 0; i < n; ++i) {
            const double wait = pages.draw(*canvas, k, time, panel ? Where::Panel : Where::Window, dark);
            check(pages.isFine() && std::isfinite(wait), "frame");
            time += dt;
        }
    }
    // Model reads use real worker threads. A fast GPU can finish the
    // synthetic animation before a cold disk read completes. Give the
    // loader wall time, keeping the animation clock still throughout.
    void loaded(const char *step) {
        const auto *room = pages.livingScene();
        check(room != nullptr, "room open for model readiness");
        if (!room->waiting())
            return;
        const auto began = GetTickCount64();
        const int before = room->count();
        unsigned polls = 0;
        while (room->waiting()) {
            check(GetTickCount64() - began < 5000, std::string(step) + " model load timed out");
            Sleep(8);
            frame(1, 0.);
            ++polls;
            room = pages.livingScene();
            check(room != nullptr, "room retained during model load");
        }
        std::printf("LOAD %s: %d visible before wait, %u polls, %llu ms, no animation advance\n",
                    step, before, polls, static_cast<unsigned long long>(GetTickCount64() - began));
    }
    void shot(const wchar_t *name) {
        const auto size = canvas->size;
        vector<uint8_t> pixels(size_t(size.wide) * size.high * 4);
        check(s.read(*canvas, size, pixels.data(), size.wide * 4), "read frame");
        if (wstring(name) == L"14-Cursor") {
            // No stroke crosses the upper padding beneath Reset. Narrow
            // pages once sent an acute join outside the Ribbon choice.
            const auto box = control(Ui::choiceKey(id("living trail"), 4)).box;
            const int left = int(std::ceil((box.x + .25 * box.w) * k));
            const int right = int(std::floor((box.x + .75 * box.w) * k));
            int variation = 0;
            for (int y = int(std::ceil((box.y + 1) * k)); y < (box.y + 5) * k; ++y) {
                const auto row = pixels.data() + size_t(y) * size.wide * 4;
                for (int x = left; x < right; ++x)
                    for (int c = 0; c < 3; ++c)
                        variation =
                            std::max(variation, std::abs(int(row[4 * x + c]) - row[4 * left + c]));
            }
            check(variation <= 8,
                  "Ribbon icon overflow by Reset, channel difference " + std::to_string(variation));
        }
        const auto png = encode(pixels.data(), size.wide, size.high);
        check(!png.empty(), "encode frame");
        exchange::saveBytes((out / (wstring(name) + L".png")).wstring(), png.data(), png.size(), false);
        std::set<Id> seen;
        for (const auto &c : pages.ui.controls) {
            const auto b = c.box;
            check(b.w > 0 && b.h > 0 && b.x >= -.51 && b.y >= -.51 && b.right() <= w + .52 &&
                      b.bottom() <= h + .52,
                  "control outside " + narrow(name) + " " + narrow(c.name));
            check(!c.name.empty() && seen.insert(c.key).second,
                  "duplicate or unnamed control " + narrow(c.name));
        }
    }
    Ui::Control control(Id key) {
        for (const auto &c : pages.ui.controls)
            if (c.key == key && c.enabled)
                return c;
        throw std::runtime_error("Missing Living control " + std::to_string(key));
    }
    void input(Event::Kind kind, Spot p) {
        pages.ui.feed({kind, p, SCPrimary});
        frame();
    }
    void click(Id key) {
        const auto p = control(key).box.middle();
        input(Event::Move, p);
        input(Event::Down, p);
        input(Event::Up, p);
        frame();
    }
    void press(UINT value) {
        Event e{Event::Key};
        e.key = value;
        pages.ui.feed(e);
        frame(2);
    }
    void tab(const char *name, int index) { click(Ui::choiceKey(id(name), index)); }
    void run(const std::filesystem::path &samples) {
        prefs.living.residents[0] = L"Biscuit";
        frame(3);
        check(!host->enabled() && host->status() == LiveHold::Off, "real desktop starts off");
        shot(L"00-Studio");
        click(id("living room"));
        check(pages.inLiving() && !pages.visitSafe(time + 20), "in Living room");
        loaded("welcome");
        frame(8, .07);
        shot(L"01-Welcome");
        check(pages.livingScene()->count() == 2 && prefs.living.furniture.size() == 2,
              "default practice pair and two starting items");
        click(id("living toggle"));
        shot(L"02-Consent");
        check(!host->enabled(), "first click is not consent");
        click(id("living cancel"));
        click(id("living member", 0));
        click(id("living trait", SCLiveCurious));
        check(prefs.living.personality(prefs.cat) == SCLiveCurious, "personality switch");
        shot(L"03-Personality");
        click(id("living roster back"));
        click(id("living member", 1));
        click(id("living replace"));
        tab("living duration", 2);
        shot(L"04-Invite");
        click(id("living guest"));
        check(slot == 0 && duration == 15 && prefs.made().empty(),
              "guest import is explicit and temporary");
        auto nova = exchange::importPet(
            std::filesystem::absolute(samples / L"Details" / L"Nova.shadowpet").wstring(), prefs);
        check(pages.acceptGuest(slot, duration, nova), "open a real v4 guest in the room");
        frame(4);
        click(id("living member", 1));
        click(id("living visit"));
        tab("living length", 0);
        check(prefs.living.visitors[0].minutes == 5 && prefs.living.visitors[0].token.empty(),
              "change a one-time invitation without keeping a file");
        click(id("living returns"));
        check(prefs.living.visitors[0].repeats() && !prefs.living.visitors[0].token.empty(),
              "opt in to remembering a visitor");
        shot(L"04b-Return");
        time += 301;
        frame(3);
        check(prefs.living.occupant(0, time) == L"Biscuit", "regular pet returns during break");
        shot(L"04c-Away");
        click(id("living recall"));
        check(prefs.living.visitors[0].active(time), "recall a scheduled guest");
        click(id("living visit back"));
        click(id("living dismiss"));
        check(prefs.living.visitors[0].id.empty() && prefs.living.residents[0] == L"Biscuit" &&
                  std::filesystem::is_empty(std::filesystem::path(prefs.modelDirectory) / "Visitors"),
              "remove the private copy and give the seat back");
        click(id("living member", 1));
        click(id("living replace"));
        tab("living duration", 0);
        click(id("living invite item", 0));
        check(!prefs.living.residents[0].empty() && prefs.living.residents[0] != prefs.cat,
              "add first friend");
        click(id("living member", 2));
        click(id("living invite item", 0));
        check(!prefs.living.residents[1].empty() &&
                  prefs.living.residents[0] != prefs.living.residents[1],
              "add second friend");
        loaded("friends");
        frame(20, .055);
        check(pages.livingScene()->count() == 3, "three simultaneous pets");
        for (int i = 0; i < 3; ++i) {
            const auto &state = *pages.livingScene();
            const auto &expected = i ? prefs.living.residents[i - 1] : prefs.cat;
            check(state.visible(i) && state.identity(i) == expected && state.drawing(i).boneCount == 48,
                  "three distinct selected pets rendered with their own rigs");
        }
        shot(L"05-Friends");
        tab("living tabs", 1);
        shot(L"06-Furniture");
        click(id("living add", SCLiveTunnelItem));
        check(prefs.living.furniture.size() == 3, "add tunnel");
        frame(5, .07);
        shot(L"07-Move");
        const auto at = pages.livingScene()->props[2].anchor;
        const auto before = prefs.living.furniture[2];
        check(at.x > 0 && at.y > 0, "placed on stage");
        const Spot start{at.x / k, at.y / k - 6};
        input(Event::Move, start);
        input(Event::Down, start);
        input(Event::Move, start + Spot{35, -20});
        input(Event::Up, start + Spot{35, -20});
        check(prefs.living.furniture[2].u != before.u, "drag furniture");
        const auto target = prefs.living.furniture[2];
        click(id("living try"));
        frame(14, .07);
        check(pages.livingScene()->props[0].key == target.key && prefs.living.furniture[2] == target,
              "demonstrate the actual selected item");
        shot(L"07b-Try");
        click(id("living stop demo"));
        tab("living anchor", 1);
        check(prefs.living.furniture[2].perch, "snap to a ledge");
        click(id("living to display"));
        check(prefs.living.furniture[2].display == 1, "change display");
        frame(4, .06);
        shot(L"08-Display");
        click(id("living remove"));
        check(prefs.living.furniture.size() == 2, "put away");
        click(id("living map"));
        tab("living tabs", 2);
        check(!prefs.living.pointerPlay, "pointer games start off");
        for (int act = SCLiveHighFive; act <= SCLiveBoop; ++act)
            check(control(id("living act", act)).name == LivingArt::action(act), "new act visible");
        shot(L"09-Playroom");
        tab("living acts", 1);
        shot(L"09-Acts");
        auto configured = prefs.living;
        const auto companion = configured.residents[0];
        auto trained = configured.habit(companion);
        click(id("living performer", 1));
        click(id("living act", SCLiveCuddle));
        loaded("cuddle");
        frame(27, .08);
        check(pages.livingScene()->actors[1].lead &&
                  pages.livingScene()->actors[1].event == SCLiveCuddle,
              "selected companion leads the cuddle");
        shot(L"10-Cuddle");
        click(id("living stop demo"));
        check(trained.practice(SCLiveCuddle, 19) && configured.setHabit(companion,trained) &&
              configured.encode() == prefs.living.encode(), "only the explicit cuddle lesson changed");
        click(id("living act", SCLiveTag));
        loaded("tag");
        frame(30,.075);
        const auto &tag = pages.livingScene()->actors;
        check(tag[1].lead && tag[1].event==SCLiveTag && tag[0].event==SCLiveTag &&
              tag[0].partner==1 && tag[1].partner==0 && tag[0].eventPhase==tag[1].eventPhase,
              "two synchronized Tag players");
        shot(L"10a-Tag");
        click(id("living stop demo"));
        check(trained.practice(SCLiveTag,19) && configured.setHabit(companion,trained) &&
              configured.encode()==prefs.living.encode() && trained.mode(19)==SCLiveSocial &&
              trained.mode(9)==SCLiveAdaptive,"only the selected evening preference changed");
        tab("living tabs",0);
        click(id("living member",1));
        click(id("living habits"));
        shot(L"10a-Remembered");
        click(id("living favorite"));
        shot(L"10a-Furniture");
        click(id("living pick spot",1));
        click(id("living try favorite"));
        loaded("favorite");
        frame(16,.07);
        click(id("living stop demo"));
        trained.favorite=1;
        check(prefs.living.habit(companion)==trained, "try favorite never teaches a second category");
        click(id("living routine"));
        shot(L"10a-Routines");
        click(id("living pick routine",SCLiveClassic));
        check(prefs.living.habit(companion).mode(19)==SCLiveClassic, "manual override");
        click(id("living routine"));
        click(id("living pick routine",SCLiveAdaptive));
        check(prefs.living.habit(companion)==trained, "learned style restored");
        shot(L"10a-Favorite");
        click(id("living forget"));
        trained.periods={};
        check(prefs.living.habit(companion)==trained,"forget keeps the exact spot");
        tab("living tabs",2);
        click(id("living performer", 0));
        tab("living acts", 2);
        click(id("living act", SCLiveJump));
        loaded("jump");
        frame(20, .06);
        shot(L"10b-Jump");
        const auto red = control(id("living close window")).box.middle();
        const auto handle = red + Spot{42, 0};
        input(Event::Move, handle);
        input(Event::Down, handle);
        input(Event::Move, handle + Spot{24, 8});
        input(Event::Up, handle + Spot{24, 8});
        frame(2);
        check(control(id("living close window")).box.middle().x > red.x + 12, "slide a mock window");
        click(id("living close window"));
        frame(2, .055);
        shot(L"10c-Drop");
        click(id("living stop demo"));
        click(id("living window"));
        click(id("living act", SCLiveDizzy));
        loaded("spin");
        frame(18, .065);
        shot(L"11-Spin");
        check(pages.livingScene()->cat(0) && pages.livingScene()->cat(0)->movement() == SCSpeciesDog,
              "dog on the practice stage");
        click(id("living stop demo"));
        tab("living acts", 3);
        click(id("living act", SCLiveBoxNap));
        loaded("nap");
        frame(43, .08);
        shot(L"12-Nap");
        tab("living tabs", 3);
        tab("living button", 4);
        click(id("living pointer"));
        check(prefs.living.button == 4 && prefs.living.pointerPlay,
              "explicit pickup and pointer controls");
        shot(L"13-Options");
        tab("living tabs", 4);
        const auto old = prefs.dot;
        tab("living trail", 3);
        tab("living click", 3);
        tab("living swatches", 4);
        check(prefs.dot.decor.trail == TipTrail::PawPrints &&
                  prefs.dot.decor.click == TipClick::Hearts && prefs.dot.decor.ink,
              "shared cursor settings changed");
        const auto spot = control(id("living close window")).box.middle();
        for (int i = 0; i < 15; ++i)
            input(Event::Move, spot + Spot{4. * i + 5, 39. + 12 * std::sin(i * .4)});
        input(Event::Down, spot + Spot{73, 50});
        input(Event::Up, spot + Spot{73, 50});
        frame(2);
        shot(L"14-Cursor");
        click(id("living ink"));
        shot(L"15-Palette");
        press(VK_ESCAPE);
        check(pages.inLiving(), "escape dismissed only the color picker");
        click(id("living ink reset"));
        check(prefs.dot.decor == old.decor, "reset cursor effects");
        tab("living tabs", 0);
        click(id("living member", 2));
        click(id("living dismiss"));
        check(prefs.living.residents[1].empty(), "send second companion home");
        click(id("living back"));
        check(!pages.inLiving() && !host->enabled() && prefs.cat == L"Shadow" && saves > 4,
              "room closed cleanly");
        std::printf("PASS %dx%d %.0f%% %s %d UI checks\n", w, h, 100 * k, dark ? "dark" : "light",
                    checks);
    }
};
inline void ui(Studio &studio, const wstring &out, const std::filesystem::path &samples) {
    int checks = 0;
    for (const auto &sample :
         std::array<std::tuple<int, int, double, bool>, 5>{{{762, 500, 1., false},
                                                            {962, 626, 1.25, true},
                                                            {380, 636, 1., false},
                                                            {380, 636, 1.5, true},
                                                            {762, 500, 2., true}}}) {
        const auto [w, h, k, dark] = sample;
        Room room(studio, out, w, h, k, dark);
        room.run(samples);
        checks += room.checks;
    }
    std::printf("PASS %d Living Desktop checks across five surfaces\n", checks);
}
} // namespace win::living_tests
