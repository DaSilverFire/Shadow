// Real monitor bounds, synthetic shelves. No desktop capture, system input,
// settings, external windows, or application launches.
#include "Desktop.hpp"
#include "PetFiles.hpp"
#include "Encode.hpp"
#include <filesystem>
#include <set>
using namespace win;
namespace {
namespace fs = std::filesystem;
int assertions = 0, frames = 0;
void test(bool ok, const char *description) {
    if (!ok)
        throw std::runtime_error(description);
    ++assertions;
}
double gap(SCPoint a, SCPoint b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool inside(SCPoint p, SCDisplay b) {
    return p.x >= b.left && p.y >= b.top && p.x < b.left + b.width && p.y < b.top + b.height;
}
vector<Surface> fakeWindows(SCDisplay d) {
    return {{1, {d.left + .035 * d.width, d.top + .67 * d.height, .43 * d.width, .28 * d.height}, true},
            {2, {d.left + .53 * d.width, d.top + .45 * d.height, .43 * d.width, .49 * d.height}, true}};
}
#include "SpareJourney.hpp"
#include "RoamChecks.hpp"
void geometry() {
    const SCDisplay area{-1400, 0, 1400, 1000};
    // Check the actual shared planner rather than duplicating its interval operations.
    const vector<Surface> stack{{1, {-960, 180, 330, 480}, false},
                                {2, {-1360, 265, 1230, 530}, true},
                                {3, {-1190, 90, 260, 460}, true},
                                {4, {-2000, 200, 440, 650}, true},
                                {5, {-850, 220, 170, 150}, true}};
    bool left = false, right = false;
    const auto land = [&](unsigned seed, const vector<Surface> &view) {
        Wander pet(seed);
        pet.start(area, 100, {-710, 717}, 1);
        pet.observe(view, 0);
        pet.tryMove(Wander::Jump);
        for (int i = 0; i < 180; ++i) {
            auto f = pet.advance(1. / 60, 1, {1200, 0}, {}, true);
            if (f.move == Wander::Perch)
                return f;
        }
        return Wander::Frame{};
    };
    for (int seed = 0; seed < 32; ++seed) {
        auto f = land(seed, stack);
        test(f.ledge == 2, "accept only exposed window tops");
        test(f.anchor.x <= -1025 || f.anchor.x >= -565, "respect higher occluder");
        left |= f.anchor.x <= -1025;
        right |= f.anchor.x >= -565;
    }
    test(left && right, "both exposed intervals are usable");
    test(!land(33, {{1, area, true}}).ledge, "no perch above a maximized window");
    test(!land(34, {{1, {10, 1100, 10, 10}, true}}).ledge, "no perch off the screen");
    test(!Wander::enough({0, 0, 0, 0}, 90), "missing display");
    test(!Wander::enough({0, 0, 2048, 165}, 108), "too little vertical room");
    Wander w(1);
    w.start(area, 72, {-1100, 870}, 0);
    w.observe(fakeWindows(area), 0);
    w.tryMove(Wander::Jump);
    for (int i = 0; i < 300; ++i) {
        const auto f = w.advance(1. / 120, 1, {990, 626}, {}, true);
        if (f.move == Wander::Perch)
            break;
    }
    test(w.frame().move == Wander::Perch, "land on visible window");
    const auto p = w.frame().anchor;
    const auto moved = [&] {
        auto list_ = fakeWindows(area);
        for (auto &v : list_) v.box.top += 32;
        return list_;
    }();
    w.observe(moved, 3);
    for (int i = 0; i < 32; ++i)
        w.advance(1. / 60, 1, {990, 626}, {}, true);
    test(w.frame().move == Wander::Perch && std::abs(w.frame().anchor.y - p.y - 32) < 1, "follow moving window with feet");
    const auto from = w.frame().anchor;
    w.observe({}, 3.6);
    auto f = w.advance(.01, 1, {990, 626}, {}, true);
    test(f.move == Wander::Jump && !f.ledge && gap(from, f.anchor) < 1., "release a vanished window smoothly");
    w.stop();
    test(!w.active() && !w.asks(1e9) && !w.fits(area, 72), "stop after a display change");
}
void folds() {
    const SCDisplay area{-1200, 145, 1200, 720};
    const SCPoint initial{-976, 704};
    for (int pass = 0; pass < 4; ++pass) {
        Wander w(1207);
        w.start(area, 112, initial, 0);
        vector<Surface> view;
        if (pass == 1)
            view.push_back({1, {-920,145,875,720}, true});
        if (pass == 2)
            view.push_back({1,area,true});
        w.observe(view,0);
        w.tryMove(Wander::Dive);
        bool enter = false, hidden = false, lift = false, reappear = false, left = false, right = false;
        std::optional<double> tuckedAt;
        // The walk is distance-driven. Allow the approach, both corner
        // poses and the full length of the walk even on a wide display.
        for (int i = 0; i < 1800; ++i) {
            if (pass == 3 && i == 12)
                w.observe({{1,area,true}},.2);
            const auto f = w.advance(1. / 90,1,{125,200},{},true);
            if (f.move == Wander::Dive || f.move == Wander::Emerge) {
                const auto x = f.anchor.x + f.direction * f.size * .94;
                if (std::min(std::abs(x + 1200), std::abs(x)) > .01 ||
                    std::abs(f.anchor.y + .38 * f.size - (area.top + area.height)) > .01)
                    throw std::runtime_error("fold must touch a lower work-area corner");
                if (f.direction < 0) left = true;
                if (f.direction > 0) right = true;
                if (pass == 1 && f.direction > 0 && f.fold * 1.1 * f.size > 43.01)
                    throw std::runtime_error("fold crosses an occupied window");
                lift |= f.fold > .28;
                enter |= f.move == Wander::Dive && f.sink > .60;
                reappear |= f.move == Wander::Emerge && f.sink < .35;
            }
            if (f.move == Wander::Under) {
                if (f.sink != 1 || f.fold || f.play)
                    throw std::runtime_error("only a travelling bump under the paper");
                if (!tuckedAt)
                    tuckedAt = f.anchor.x;
                if (f.ripple > .3 && std::abs(f.anchor.x - *tuckedAt) > .3 * f.size)
                    hidden = true;
            }
        }
        test(pass < 2 ? enter && lift && reappear && left && right : !enter && !lift && !reappear && !left && !right,
             "fold, tuck and emerge at opposite work edges");
        test((pass < 2) == hidden, "moving under the paper only when an edge is visible");
    }
}
void tour(SCDisplay area, double height, int hz, int seed, bool expectHops, bool tricks = true,
          bool uncoverCorners = false) {
    Wander w(seed);
    const double size = Wander::fitSize(area, height);
    test(Wander::enough(area, size), "usable monitor");
    const SCPoint start{area.left + 1.12 * size, area.top + area.height - .55 * size};
    w.start(area, size, start, .3);
    const RoamSettings options{true, expectHops, tricks, tricks};
    std::set<int> seen;
    std::set<uintptr_t> landings;
    int scans = 0, contact = 0;
    std::set<int> bag;
    int previous = 0, playing = 0, cycles = 0;
    double left = 1, top = 1, right = 0, bottom = 0;
    bool covered = false, opened = false;
    SCPoint prev = start;
    for (int i = 0; i < hz * (tricks ? 578 : 154); ++i) {
        const double t = double(i) / hz;
        if (w.asks(t)) {
            auto panes = expectHops ? fakeWindows(area) : vector<Surface>{};
            // On the narrow portrait display both windows leave less than
            // 28 pixels at the side. Verify avoidance first, then shorten
            // them without moving either walkable ledge.
            if (uncoverCorners && t >= 180.) {
                opened = true;
                for (auto &pane : panes)
                    pane.box.height = area.top + area.height - 1.8 * size - pane.box.top;
            }
            w.observe(panes, t);
            ++scans;
        }
        const auto f = w.advance(1. / hz, 1, {area.left - 730, area.top + 126}, options, tricks);
        if (!inside(f.anchor, area) || !std::isfinite(f.yaw + f.phase + f.age) || f.phase < 0 || f.phase > 1)
            throw std::runtime_error("pet escaped display bounds");
        if (f.play && !inside(f.toy, area))
            throw std::runtime_error("toy outside display");
        if (uncoverCorners && !opened && f.underground())
            throw std::runtime_error("occupied lower corners used before windows moved");
        if (f.underground() && f.sink >= .999 && f.ripple > .5)
            covered = true;
        if (f.contact > 0)
            ++contact;
        if (i && gap(f.anchor, prev) > std::hypot(area.width, area.height) * (.03 + 3.2 / hz))
            throw std::runtime_error("discontinuous anchor");
        prev = f.anchor;
        if (f.item && f.item != playing) {
            test(f.item != previous && bag.insert(f.item).second,
                 "no repeated toy until the bag is empty");
            previous = f.item;
            if (bag.size() == shelfItems.size()) {
                ++cycles;
                bag.clear();
            }
        }
        playing = f.item;
        seen.insert(int(f.move));
        if (f.move == Wander::Perch)
            landings.insert(f.ledge);
        if (f.sink == 0 && f.move != Wander::Jump) {
            const auto x = (f.anchor.x - area.left - .94 * size) / (area.width - 1.88 * size);
            const auto y = (f.anchor.y - area.top - 1.25 * size) / (area.height - 1.63 * size);
            left = std::min(left, x); right = std::max(right, x);
            top = std::min(top, y); bottom = std::max(bottom, y);
        }
        ++frames;
    }
    std::printf("%.0fx%.0f at %dHz height %.0f: visible travel %.1f%% x %.1f%%, ledges %zu, scans %d\n",
                area.width, area.height, hz, size, (right - left) * 100, (bottom - top) * 100, landings.size(), scans);
    test(right - left > .77 && bottom - top > .73, "roam across both axes");
    test(scans <= (tricks ? 2750 : 740) && scans > 0, "geometry polling has a bounded cadence");
    test(tricks ? cycles >= 1 : cycles == 0 && previous == 0,
         "complete shuffled shelf and solo opt-out");
    test(seen.count(Wander::Walk) && seen.count(Wander::Watch), "travel and rest");
    if (uncoverCorners)
        test(opened && seen.count(Wander::Dive) && seen.count(Wander::Under) && seen.count(Wander::Emerge),
             "resume all three phases after both corners become available");
    test(tricks == covered && tricks == bool(seen.count(Wander::Chase)) && tricks == bool(seen.count(Wander::Toss)),
         "autonomous play, wallpaper and opt-out");
    if (expectHops) {
        test(landings.size() == 2 && contact > 0, "jump between two distinct windows");
    } else
        test(landings.empty(), "no window activity without ledges");
}
void exercise() {
    geometry();
    folds();
    const SCDisplay left{-2560, 0, 2560, 1400}, right{3840, 0, 682, 2520};
    for (int hz : {30, 60, 120, 165, 240}) {
        tour(left, 108, hz, 204, true);
        tour(right, 108, hz, 111, true, true, true);
    }
    tour({0, -1580, 2560, 1560}, 138, 60, 89, true);
    tour({-780, 2160, 1600, 840}, 76, 120, 121, false, false);
    tour(right, 396, 60, 19, false);
    tour({-80, -900, 3840, 2118}, 38, 60, 11, true);
    auto screens = Display::all();
    size_t trips = 0;
    for (int g = 0; g < int(screens.size()); ++g) {
        const auto &area = screens[size_t(g)].open;
        for (double side : {.07, .93}) {
            const auto route = Retreat::plan({area.left + side * area.width, area.top + area.height * .47}, 108 * screens[size_t(g)].scale, g, screens);
            if (route.seat < 0)
                continue;
            test(route.seat != g && route.seat < int(screens.size()), "never choose the game monitor");
            const auto &to = screens[size_t(route.seat)];
            tour(to.open, 108 * to.scale, 60, 91 + int(trips++), false);
        }
    }
    std::printf("Current layout: %zu displays and %zu simulated retreats, all bounded\n", screens.size(), trips);
}
void sheets(Studio &s, const fs::path &out, const wstring &name) {
    const auto pet = CatFile::named(name)->open();
    test(bool(pet), "pet with embedded model");
    constexpr int side = 228, h = 192, cols = 5, rows = 3, width = side * cols, height = h * rows;
    auto canvas = s.canvas({width, height});
    test(bool(canvas), "pose canvas");
    Ui ui(s);
    vector<uint8_t> bytes(width * height * 4);
    const SCDisplay room{0, 0, 700, 450};
    for (const auto move : {Wander::Jump, Wander::Chase, Wander::Toss, Wander::Dive}) {
        Wander w(927);
        const auto watch = SCPoint{240, 386};
        w.start(room, 96, watch, .89, pet->motion());
        test(inside(w.frame().anchor, room), "bounded frame zero");
        w.observe(fakeWindows(room), 0);
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(152), sc_destroy);
        sc_use_model(engine.get(), pet->motion());
        w.tryMove(move, move == Wander::Chase ? SCRoamButterfly : SCRoamNone);
        s.clear(*canvas, {.17f, .19f, .29f, 1});
        ui.begin(*canvas, 1, 0., {});
        int tick = 0;
        for (int n = 0; n < rows * cols; ++n) {
            const double total = move == Wander::Jump ? 1.50 : move == Wander::Chase ? 5.06 : move == Wander::Toss ? 4.71 : 6.42;
            const int target = int(std::lround(60 * (n * total / (rows * cols - 1)))) + 1;
            SCOutput f{};
            SCPortrait p{};
            while (tick < target) {
                const auto frame = w.advance(1. / 60, 1, {1000, 370}, {}, true);
                f = poseWander(engine.get(), frame, sc_defaults(), double(++tick) / 60, p);
            }
            const Box slot{double(n % cols * side), double(n / cols * h), double(side), double(h)};
            ui.fill(slot.in(3), (n % 2) ? with(Tone{.45, .66, .82}) : with(Tone{.68, .79, .91}), 8);
            const auto frame = w.frame();
            test(p.boneCount == 48 && f.opacity == 1, "real skeletal animation");
            const double width = frame.play > 0 ? std::max(.0, frame.toy.x - frame.anchor.x) : 0.;
            const double sizer = width > 108 ? 108 / width : 1.;
            Wander::Frame shot = frame;
            if (sizer < 1.) {
                shot.size *= sizer;
                shot.toy = {shot.anchor.x + (shot.toy.x - shot.anchor.x) * sizer, shot.anchor.y + (shot.toy.y - shot.anchor.y) * sizer};
                shot.arc *= sizer;
                p.span *= sizer;
            }
            const double shift = std::clamp(width * sizer - 70, .0, 35.);
            test(drawWander(ui, *pet, p, shot, {slot.x + side * .5 - shift, slot.y + h * .73}, slot.in(3)), "pet and play layers");
        }
        test(ui.end() && s.read(*canvas, canvas->size, bytes.data(), width * 4), "offscreen rendering");
        if (move == Wander::Dive)
            test(s.hasPaper(), "wallpaper relief shader created");
        const auto file = out / (name + L"-" + std::to_wstring(int(move)) + L".png");
        test(encode(file.wstring(), bytes.data(), width, height), "save synthetic frames");
    }
    // All eight use actual Play materials on the same device, not stand-ins.
    constexpr int wide = 312, high = 220;
    const int sx = wide * 4, sy = high * 2;
    auto shelf = s.canvas({sx, sy});
    test(bool(shelf), "offscreen toy canvas");
    s.clear(*shelf, {.17f, .19f, .29f, 1});
    ui.begin(*shelf, 1, 0., {});
    for (int i = 0; i < int(shelfItems.size()); ++i) {
        auto item = shelfItems[i];
        Wander w(1035);
        const bool leftward = i % 2;
        w.start(room, 96, {leftward ? 1080. : -90., 301}, leftward ? -.96 : .96, pet->motion());
        test(inside(w.frame().anchor, room), "first frame clipped to spare screen");
        w.tryMove(item == SCRoamBall ? Wander::Toss : Wander::Chase, item);
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(864), sc_destroy);
        sc_use_model(engine.get(), pet->motion());
        SCPortrait pose{};
        const int frameIndex[] = {58, 107, 39, 67, 30, 54, 48, 121};
        for (int n = 0; n < frameIndex[i]; ++n) {
            const auto f = w.advance(1. / 60, 1, {980, 330}, {}, true);
            poseWander(engine.get(), f, sc_defaults(), n / 60., pose);
        }
        const Box slot{double(wide * (i % 4)), double(high * (i / 4)), wide, high};
        ui.fill(slot.in(4), with(i % 2 ? Tone{.31, .34, .49} : Tone{.81, .78, .71}), 10);
        const auto f = w.frame();
        test(f.play > .75 && f.item == item, "the requested toy is visible");
        const double dx = f.toy.x - f.anchor.x;
        const Spot root{slot.middle().x - dx * .47, slot.bottom() - 57};
        test(drawWander(ui, *pet, pose, f, root, slot.in(5)), "draw shared Play artwork");
    }
    vector<uint8_t> toys(size_t(sx) * sy * 4);
    test(ui.end() && s.read(*shelf, shelf->size, toys.data(), sx * 4), "read back toy sheet");
    test(encode((out / (name + L"-shelf.png")).wstring(), toys.data(), sx, sy), "save toy poses");
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
        test(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM initialization");
        if (argc == 2 && !std::wcscmp(argv[1], L"--journey")) {
            handoff();
            CoUninitialize();
            return 0;
        }
        const bool software = argc > 1 && !std::wcscmp(argv[1], L"--warp");
        const int arg = software ? 2 : 1;
        if (argc == arg + 2 && !std::wcscmp(argv[arg], L"--acts")) {
            auto studio = Studio::open(software);
            test(bool(studio), "graphics for performance sheets");
            checkPerformances(*studio, argv[arg + 1]);
            studio.reset();
            CoUninitialize();
            std::printf("PASS %d Free Roam performance checks in %d frames\n", assertions, frames);
            return 0;
        }
        exercise();
        if (argc > 1) {
            const bool warp = !std::wcscmp(argv[1], L"--warp");
            const int first = warp ? 2 : 1;
            test(first < argc, "choose output directory");
            auto studio = Studio::open(warp);
            test(bool(studio), "D3D startup");
            if (argc == first + 1)
                sheets(*studio, argv[first], L"Shadow");
            for (int i = first + 1; i < argc; ++i)
                sheets(*studio, argv[first], argv[i]);
        }
        CoUninitialize();
        std::printf("PASS %d spare display checks, %d simulation frames\n", assertions, frames);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks and %d frames: %s\n", assertions, frames, e.what());
        return 1;
    }
}
