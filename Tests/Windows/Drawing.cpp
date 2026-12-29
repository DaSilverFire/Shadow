// Render the real Windows practice page and compare the skinned implements
// on private Direct3D textures. No input injection, open apps or screenshots.
#include "Pages.hpp"
#include "PetFiles.hpp"
#include "Encode.hpp"
#include <filesystem>
#include <limits>
#include <stdexcept>

using namespace win;
namespace {
namespace fs = std::filesystem;
using Bytes = vector<uint8_t>;
int checks = 0;
std::string label;
void check(bool pass, const char *reason) {
    ++checks;
    if (!pass)
        throw std::runtime_error(label + " " + reason);
}
void save(const fs::path &dir, const wstring &name, const Bytes &pixels, Size size) {
    if (dir.empty())
        return;
    const auto path = dir / (name + L".png");
    check(!fs::exists(path) && encode(path.wstring(), pixels.data(), size.wide, size.high),
          "save new PNG");
}
Bytes read(Studio &studio, Studio::Canvas &canvas) {
    const auto size = canvas.size;
    Bytes bytes(size_t(size.wide) * size.high * 4);
    check(studio.read(canvas, size, bytes.data(), size.wide * 4), "read offscreen texture");
    return bytes;
}
void practice() {
    label = "paper";
    DrawingPad paper;
    paper.paper = {16, 10, 300, 220};
    paper.point({NAN, NAN}, true);
    paper.point({15, 11}, true);
    check(paper.ink.empty(), "ignore invalid coordinates");
    paper.point({50, 50}, true);
    paper.point({50.2, 50.1});
    check(paper.ink.size() == 1 && paper.ink.back().points.size() == 1, "subpixel motion");
    paper.point({-150, 350});
    check(paper.ink.back().points.back().x == 0 && paper.ink.back().points.back().y == 1,
          "clip to page");
    for (int i = 0; i < 1600; ++i)
        paper.point({i % 2 ? 170. : 82., 140});
    check(paper.ink.back().points.size() == 1401, "stroke limit");
    for (int line = 0; line < 100; ++line) {
        paper.active = false;
        paper.brush = line % 2;
        paper.point({50. + line, 60}, true);
    }
    check(paper.ink.size() == 48 && !paper.ink.front().brush && paper.ink.back().brush,
          "newest 48 marks");
    for (int i = 0; i < 50; ++i)
        paper.undo();
    check(paper.ink.empty() && !paper.active, "undo to empty");
}
void controls(Studio &studio, const fs::path &dir) {
    int layouts = 0;
    for (bool dark : {false, true})
        for (int trial = 0; trial < 6; ++trial) {
            const bool panel = trial < 2;
            const Size size = panel        ? Size{380, int(Pages::height(Page::Settings))}
                              : trial == 2 ? Size{762, 500}
                              : trial == 3 ? Size{862, 541}
                              : trial == 4 ? Size{1000, 690}
                                           : Size{762, 880};
            const double k = trial == 1 || trial == 4 ? 1.5 : trial == 3 ? 1.25 : 1.;
            const Size physical{int(std::lround(size.wide * k)), int(std::lround(size.high * k))};
            const wstring name =
                (panel ? L"Panel" : L"Window") + std::to_wstring(trial) + (dark ? L"-dark" : L"-light");
            label = narrow(name);
            auto canvas = studio.canvas(physical);
            check(bool(canvas), "surface");
            Prefs prefs;
            prefs.choose(panel ? (dark ? L"Biscuit" : L"Clover") : (dark ? L"Frankie" : L"Shadow"));
            House house;
            house.preview = true;
            int menu = -1, selected = 0;
            house.audition = [&](const vector<wstring> &items) {
                check(items.size() <= 21 && !items.empty(), "bounded menu");
                return menu;
            };
            house.programs = [&] {
                ++selected;
                return vector<std::pair<wstring, wstring>>{{L"file:c:\\test\\sketch.exe", L"Sketch"}};
            };
            auto own = std::make_unique<Pages>(studio, prefs, house);
            auto &pages = *own;
            pages.turn(Page::Settings);
            pages.topic = 2;
            pages.ui.reduced = true;
            double t = 10;
            const auto frame = [&] {
                pages.draw(*canvas, k, t += .04, panel ? Where::Panel : Where::Window, dark);
                check(pages.isFine(), "drawing page rendered");
                std::set<Id> ids;
                for (const auto &c : pages.ui.controls) {
                    check(c.box.x >= -.6 && c.box.y >= -.6 && c.box.right() <= size.wide + .7 &&
                              c.box.bottom() <= size.high + .7 && c.box.w > 0 && c.box.h > 0 &&
                              !c.name.empty(),
                          "named control inside page");
                    check(ids.insert(c.key).second, "stable control identity");
                }
            };
            const auto button = [&](Id key) {
                for (const auto &c : pages.ui.controls)
                    if (c.key == key)
                        return c;
                throw std::runtime_error(label + " missing control " + std::to_string(key));
            };
            const auto click = [&](Id key) {
                const auto c = button(key);
                check(c.enabled, "click enabled control");
                pages.ui.feed({Event::Down, c.box.middle(), SCPrimary});
                pages.ui.feed({Event::Up, c.box.middle(), SCPrimary});
                frame();
                frame();
                frame();
            };
            const auto key = [&](UINT code, bool ctrl = false) {
                Event e{Event::Key};
                e.key = code;
                e.control = ctrl;
                pages.ui.feed(e);
                frame();
                frame();
            };
            const auto invoke = [&](Id control) {
                check(pages.ui.assist(control, true), "accessible control");
                frame();
                frame();
            };
            frame();
            const auto entry = button(id("drawing tools")).box;
            check(entry.y >= button(id("sounds")).box.bottom() - .1 &&
                      entry.y >= button(id("open effects")).box.bottom() - .1,
                  "separate sound and drawing controls");
            click(id("drawing tools"));
            check(pages.inDrawing() && !pages.visitSafe(t + 120) && pages.practicePad()->ink.empty() &&
                      !button(id("undo stroke")).enabled && !button(id("clear sketch")).enabled,
                  "new practice session");
            const Box area = pages.practicePad()->paper;
            check(area.w >= 320 && area.h >= 185 && area.x >= 0 && area.right() <= size.wide,
                  "usable paper");
            const auto p = [&](double x, double y) {
                return Spot{area.x + area.w * x, area.y + area.h * y};
            };
            const auto stroke = [&](double y) {
                // A whole curve can arrive between two frames. It must keep
                // its intermediate points and the final release coordinate.
                pages.ui.feed({Event::Down, p(.08, y), SCPrimary});
                for (int i = 1; i < 48; ++i)
                    pages.ui.feed({Event::Move, p(.08 + .33 * i / 48, y + .08 * std::sin(i * pi / 24))});
                pages.ui.feed({Event::Up, p(.41, y), SCPrimary});
                frame();
                frame();
                frame();
                const auto &mark = pages.practicePad()->ink.back();
                check(!pages.practicePad()->active && mark.points.size() == 49 &&
                          std::abs(mark.points.back().x - .41) < .0001,
                      "continuous path and release");
            };
            stroke(.38);
            check(pages.practicePad()->ink[0].brush && button(id("undo stroke")).enabled,
                  "brush stroke");
            click(id("practice tool", 1));
            stroke(.62);
            check(pages.practicePad()->ink.size() == 2 && !pages.practicePad()->ink[1].brush &&
                      prefs.drawing.mode == DrawingMode::Auto,
                  "two independent inks");
            if (trial < 4)
                save(dir, name, read(studio, *canvas), physical);
            click(id("turn artist"));
            check(pages.practicePad()->facing == 1, "turn");
            key('Z', true);
            check(pages.practicePad()->ink.size() == 1 && pages.practicePad()->ink.front().brush,
                  "keyboard undo");
            invoke(id("undo stroke"));
            check(pages.practicePad()->ink.empty(), "accessibility undo");
            const Id mode = id("drawing mode");
            for (int i : {1, 2, 3, 0}) {
                click(Ui::choiceKey(mode, i));
                check(int(prefs.drawing.mode) == i, "mode click");
                check(button(Ui::choiceKey(mode, i)).checked, "selected mode");
            }
            pages.ui.focusKey(mode);
            key(VK_RIGHT);
            check(prefs.drawing.mode == DrawingMode::Brush, "keyboard tool choice");
            invoke(Ui::choiceKey(mode, 2));
            check(prefs.drawing.mode == DrawingMode::Pencil && !pages.practicePad()->brush,
                  "pencil lock");
            click(id("practice tool", 0));
            check(pages.practicePad()->brush && prefs.drawing.tool(SCArtBrush, SCIdle) == SCArtPencil,
                  "ink choice does not override locked pencil");
            stroke(.50);
            invoke(id("clear sketch"));
            check(pages.practicePad()->ink.empty(), "clear");
            menu = 1;
            click(id("drawing apps"));
            check(selected == 1 && prefs.drawing.extra.size() == 1 && prefs.followed.empty() &&
                      prefs.excluded.empty(),
                  "add exact app");
            menu = 3;
            click(id("drawing apps"));
            check(prefs.drawing.extra.empty(), "remove app");
            menu = -1;
            click(id("drawing apps"));
            check(selected == 1 && prefs.drawing.extra.empty(), "cancel menu");
            stroke(.55);
            key(VK_ESCAPE);
            check(!pages.inDrawing() && pages.topic == 2 && pages.ui.path.empty(),
                  "Escape clears sketch");
            click(id("drawing tools"));
            check(pages.practicePad()->ink.empty() && !pages.practicePad()->brush,
                  "reopen with saved tool only");
            pages.turn(Page::Cats);
            check(!pages.inDrawing() && !pages.ui.keepPath && pages.ui.path.empty(),
                  "navigation discards practice paper");
            ++layouts;
            std::printf("PASS %s, practice pad at %d%%\n", label.c_str(), int(100 * k));
            std::fflush(stdout);
        }
    std::printf("PASS %d layouts and %d practice and control checks\n", layouts, checks);
}

// Tools change the muzzle area and the silhouette. Compare brush and pencil
// directly to isolate mesh changes from the shared jaw adjustment.
#include "DrawingBounds.hpp"
// A private compact paper, including its real camera margins. A body-only
// square cannot represent the surface to which a brush should be clipped.
constexpr int wide = 342, high = 241, across = 6, rows = 10;
struct Poses {
    Studio &studio;
    fs::path dir;
    std::shared_ptr<Studio::Canvas> tile = studio.canvas({wide, high});
    int rendered = 0, subjects = 0, board = 0, row = 0, least = wide * high;
    Bytes sheet;
    void flush() {
        if (row) {
            save(dir, L"Tools-" + std::to_wstring(++board), sheet, {wide * across, high * row});
            sheet.clear();
            row = 0;
        }
    }
    void put(const Bytes &b, int index) {
        if (dir.empty())
            return;
        if (!index)
            sheet.resize(size_t(row + 1) * wide * high * across * 4);
        for (int y = 0; y < high; ++y) {
            const auto dest = (size_t(row * high + y) * across + index) * wide * 4;
            std::copy_n(b.data() + y * wide * 4, wide * 4, sheet.data() + dest);
        }
    }
    Bytes render(const Cat &cat, const SCPortrait &p, Spot root, int tool) {
        const auto original = p;
        studio.clear(*tile, {1.f, .963f, .875f, 1.f});
        check(studio.draw(cat, p, *tile, root.x, root.y, !cat.paleLine, true, nullptr, true, tool),
              "render");
        check(std::memcmp(&p, &original, sizeof p) == 0, "input pose untouched");
        ++rendered;
        return read(studio, *tile);
    }
    int delta(const Bytes &a, const Bytes &b) {
        int n = 0;
        for (int y = 0; y < high; ++y)
            for (int x = 0; x < wide; ++x) {
                const int i = 4 * (y * wide + x);
                const int changed = std::abs(int(a[i]) - b[i]) + std::abs(int(a[i + 1]) - b[i + 1]) +
                                    std::abs(int(a[i + 2]) - b[i + 2]);
                if (changed < 48)
                    continue;
                if (x < 2 || y < 2 || x >= wide - 2 || y >= high - 2)
                    throw std::runtime_error(label + " tool reached the edge");
                ++n;
            }
        return n;
    }
    void inspect(const Cat &cat, const wstring &who, bool wardrobe = false) {
        label = narrow(who);
        int i = 0;
        DrawingPad pad;
        pad.paper = {0, 0, wide, high};
        for (int facing : {5, 0, 2}) {
            pad.facing = facing;
            const auto place = pad.placement(cat);
            SCPortrait p{};
            sc_model_portrait(cat.motion(), SCIdle, facing == 2 ? 20. / 48 : .085, place.yaw, place.size,
                              &p);
            const Spot root = place.root;
            auto brush = render(cat, p, root, SCArtBrush), pencil = render(cat, p, root, SCArtPencil);
            int n = delta(brush, pencil);
            if (i == 2) {
                const auto plain = render(cat, p, root, SCArtNone);
                check(delta(brush, plain) > 16 && delta(pencil, plain) > 16, "both tools are visible");
                if (!wardrobe)
                    check(render(cat, p, root, SCArtBrush) == brush, "stable after switching tools");
            }
            if (!wardrobe || i == 2)
                check(n > 9, "distinct tool colors");
            least = std::min(least, n);
            put(brush, i++);
            put(pencil, i++);
        }
        std::printf("Sheet %d row %d %s\n", board + 1, row + 1, label.c_str());
        ++subjects;
        if (++row == rows) {
            flush();
            std::fflush(stdout);
        }
    }
    void guard(const Cat &cat, bool imported = false) {
        label = narrow(cat.name);
        for (int n = 0; n < 4; ++n) {
            SCPortrait p{};
            sc_model_portrait(cat.motion(), SCIdle, .05, -.13, high * .8, &p);
            if (!n && !imported)
                p.reaction = 1;
            if (n == 1)
                p.desk = .1;
            if (n == 2)
                p.impactAlpha = .3f;
            Spot at{wide * .5, high * .68};
            const auto plain = render(cat, p, at, SCArtNone);
            check(plain == render(cat, p, at, n == 3 ? 999 : SCArtPencil), "incompatible pose or body");
            if (imported)
                check(plain == render(cat, p, at, SCArtBrush), "imported body unchanged");
        }
    }
};
void geometry(Studio &studio, const fs::path &out, const wstring &acorn) {
    Poses poses{studio, out};
    check(bool(poses.tile), "tool target");
    const auto &files = CatFile::all();
    const auto &looks = PetDesign::all();
    check(files.size() == 109 && looks.size() == 32, "complete pet library");
    for (const auto &file : files) {
        auto cat = file.open();
        check(bool(cat), "stock pet");
        poses.inspect(*cat, file.name);
        for (const auto &d : looks)
            if (d.base == file.name) {
                Finish f;
                f.selectLook(&d);
                auto styled = dressed(cat, f);
                check(styled && styled->finish.design(file.name), "coat design");
                poses.inspect(*styled, d.title);
            }
    }
    poses.flush();
    check(poses.subjects == 141, "every stock pet and alternate shape");
    const int fitted = poses.subjects;
    for (const auto *name : {L"Shadow", L"Biscuit", L"Frankie", L"Clover", L"Noodle", L"Orson"}) {
        const auto cat = CatFile::named(name)->open();
        poses.guard(*cat);
        Finish f;
        f.hat = Hat::wizard;
        f.clothes = Clothes::stars;
        f.glasses = Eyewear::round;
        poses.inspect(*dressed(cat, f), wstring(name) + L" · glasses", true);
    }
    for (const auto &costume : costumes) {
        const auto files = CatFile::kind(costume.family);
        check(!files.empty(), "wearable family");
        Finish f;
        f.wearMeme(&costume);
        poses.inspect(*dressed(files.front()->open(), f), costume.title, true);
    }
    poses.flush();
    if (!acorn.empty()) {
        auto body = exchange::read(acorn, SCSpeciesRedPanda);
        check(body.pet && body.pet->imported, "imported test body");
        poses.guard(*body.pet, true);
    }
    std::printf(
        "PASS %d subjects, %d base and shaped pets, %d outfits, %d offscreen frames, 3 yaws, two tools, "
        "smallest tool difference %d pixels, %s\n",
        poses.subjects, fitted, poses.subjects - fitted, poses.rendered, poses.least,
        acorn.empty() ? "no import requested" : "import unchanged");
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        if (argc == 2 && !std::wcscmp(argv[1], L"--bounds")) {
            DrawingBounds{}.run();
            return 0;
        }
        if (argc == 2 && !std::wcscmp(argv[1], L"--shaped-bounds")) {
            for (int adjustment : {100, -100})
                DrawingBounds{}.run(adjustment);
            return 0;
        }
        const bool views = argc > 1 && !std::wcscmp(argv[1], L"--views");
        const bool ui = argc > 1 && !std::wcscmp(argv[1], L"--controls");
        const int first = (views || ui) ? 2 : 1;
        fs::path dir;
        if (argc > first) {
            dir = argv[first];
            check(fs::create_directories(dir), "use a new output folder");
        }
        const auto studio = Studio::open();
        check(bool(studio), "Direct3D");
        if (!views) {
            practice();
            controls(*studio, dir);
        }
        if (!ui)
            geometry(*studio, dir, argc > first + 1 ? argv[first + 1] : L"");
        std::printf("PASS %d checks in private textures with no desktop, profile or app access\n",
                    checks);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
    return 0;
}
