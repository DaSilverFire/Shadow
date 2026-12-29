// Pure routing, toolbar and scheduling tests. No real foreground program,
// cursor, UIA client or event monitor is used.
#include "Desktop.hpp"
#include <stdexcept>
#include <limits>

using namespace win;
using namespace win::palette;
namespace {
int checked = 0;
void expect(bool ok, const char *label) {
    ++checked;
    if (!ok) throw std::runtime_error(label);
}
using R = Desktop::Route;
void routes() {
    Prefs p;
    expect(p.drawing.mode == DrawingMode::Auto && p.drawing.extra.empty(), "independent defaults");
    for (const auto *exe : {L"mspaint.exe", L"paintdotnet.exe", L"krita.exe", L"photoshop.exe",
                            L"clipstudiopaint.exe", L"inkscape.exe", L"illustrator.exe", L"aseprite.exe",
                            L"gimp-3.0.exe", L"firealpaca.exe", L"ibispaint.exe", L"affinitydesigner2.exe"}) {
        const wstring key = Program::fileId(wstring(L"C:\\Apps\\") + exe);
        for (auto choice : {DrawingMode::Auto, DrawingMode::Brush, DrawingMode::Pencil, DrawingMode::Off}) {
            p.drawing.mode = choice;
            for (int bits = 0; bits < 32; ++bits) {
                const bool custom = bits & 1, full = bits & 2, paused = bits & 4;
                p.cursorOnly = bits & 8;
                p.pinned = bits & 16;
                auto route = R::choose(p, false, exe, false, custom, key, full, false, paused);
                if (choice != DrawingMode::Off) {
                    expect(route.reason == Desktop::Active && !route.inGame && route.drawing &&
                           route.follows() && !route.pointerMode(p), "default native cursor");
                } else {
                    expect(!route.drawing && !route.follows(), "off restores earlier routing");
                    expect(route.reason == (paused ? Desktop::Active : full ? Desktop::FullScreen :
                                            custom ? Desktop::OwnCursor : Desktop::Active), "off keeps protections");
                }
                p.follow(key, L"Chosen app");
                for (auto mode : {GameMode::Beside, GameMode::Dot}) {
                    p.followed.at(key).cursor = mode;
                    auto next = R::choose(p, false, exe, false, custom, key, full, false, paused);
                    expect(next.drawing == (choice != DrawingMode::Off) && next.follower == mode &&
                           next.pointerMode(p) == (mode == GameMode::Dot ? (p.pinned ? 1 : 2) : 0),
                           "explicit follow choice");
                    auto game = R::choose(p, false, exe, true, custom, key, full);
                    expect(game.inGame && !game.drawing && game.follower == mode, "followed game");
                }
                p.followed.clear();
                expect(R::choose(p, false, exe, false, custom, key, full, true).reason == Desktop::Video,
                       "full screen video wins");
                expect(R::choose(p, false, exe, false, custom, key, full, true, false, true).reason == Desktop::Snipping,
                       "snipping wins");
                expect(R::choose(p, true, exe, false, custom, key, full).reason == Desktop::Screen, "locked");
                p.enabled = false;
                expect(R::choose(p, false, exe, false, custom, key, full).reason == Desktop::Disabled, "paused");
                p.enabled = true;
                p.excluded.emplace(exe, L"Excluded");
                expect(R::choose(p, false, exe, false, custom, key, full).reason == Desktop::Excluded, "excluded");
                p.excluded.clear();
                p.sight.games.emplace(exe, L"Game");
                for (bool crosshair : {false, true}) {
                    p.sight.enabled = crosshair;
                    const auto aim = R::choose(p, false, exe, false, custom, key, full);
                    expect(!aim.drawing && aim.reason == (crosshair ? Desktop::Crosshair : Desktop::Game),
                           "custom game or crosshair");
                }
                p.sight.games.clear();
            }
        }
        expect(!p.drawing.add(key, L"Already known"), "no duplicate built-in rule");
    }
    p.drawing.mode = DrawingMode::Auto;
    const auto id = Program::fileId(L"D:/My Art/Sketch.exe");
    expect(p.drawing.add(id, L"Paper") && !p.drawing.add(id, L"Duplicate"), "custom by identity");
    expect(R::choose(p, false, L"sketch.exe", false, true, id).drawing &&
           !R::choose(p, false, L"sketch.exe", false, true, L"file:c:\\other\\sketch.exe").drawing &&
           !DrawingTools::fallback(L"sketch.exe", id), "extra app gets no toolbar queries");
    expect(!p.drawing.add(L"*.exe", L"All") && !p.drawing.add(L"file:..\\fake.exe", L"Short"), "no wildcards");
    expect(DrawingTools::fallback(L"other.exe", L"app:microsoft.paint_8wekyb3d8bbwe!app") == SCArtBrush,
           "packaged Paint");
    expect(DrawingTools::fallback(L"illustrator.exe", {}) == SCArtPencil, "pen default");
    for (auto *exe : {L"brave.exe", L"notepad.exe", L"paint.exe.bak", L"mypaint-studio.exe", L"image.exe",
                      L"chrome.exe", L"painthelper.exe", L"clipstudio.exe", L"photos.exe", L"blender.exe", L""})
        expect(!R::choose(p, false, exe, false, true).drawing, "no broad app matches");
    for (int i = 0; i < 150; ++i) {
        const auto key = Program::fileId(L"C:\\Apps\\demo" + std::to_wstring(i) + L".exe");
        expect(p.drawing.add(key, L"Demo") == (size_t(i) + 1 < DrawingTools::limit), "bounded app list");
    }
    for (int clip = -1; clip <= SCClipCount; ++clip) {
        const std::set<int> ok{SCIdle,SCWalk,SCRun,SCSit,SCLeft,SCRight,SCBoth,SCRise,SCLower,SCListen,SCTiptoe,
                               SCTrot,SCCanter,SCQuick,SCTailChase,SCPerk,SCDuck,SCGroove,SCWonder};
        for (int mode = 0; mode < 4; ++mode) {
            p.drawing.mode = DrawingMode(mode);
            for (int actual = -1; actual <= 3; ++actual) {
                const auto tool = mode ? mode : actual;
                expect(p.drawing.tool(actual, clip) == (ok.contains(clip) && (tool == 1 || tool == 2) ? tool : 0),
                       "safe clip and tool choices");
            }
        }
    }
    std::printf("PASS %d routing, clip, tool, app identity and safety cases\n", checked);
}

struct Tree {
    struct Node {
        Role kind;
        wstring name, text;
        bool checked = false;
        Node *up = nullptr, *child = nullptr, *sibling = nullptr;
        bool forbidden = false;
    };
    using Element = Node *;
    bool ready = true;
    int labels = 0, visits = 0;
    bool available() const { return ready; }
    Element parent(Element e) { return e->up; }
    Element next(Element e) { return e->sibling; }
    Element first(Element e) {
        expect(!e->forbidden, "document tree is never entered");
        return e->child;
    }
    Role role(Element e) { ++visits;return e->kind; }
    bool selected(Element e) { expect(!e->forbidden, "no selection in documents");return e->checked; }
    wstring id(Element e) { expect(!e->forbidden, "no unrelated identifiers");return e->name; }
    wstring label(Element e) {
        expect(!e->forbidden && e->kind == Role::Button, "only UI button labels");
        ++labels;
        return e->text;
    }
};
void palettes() {
    for (auto *name : {L"paint BRUSH", L"Brush (B)", L"Air_Brush", L"tool-freehand-brush", L"Pincel",
                       L"KisToolBrush", L"Watercolor Brush", L"ToolBrushButton", L"Pinceau", L"Oil brush"})
        expect(classify(name) == SCArtBrush, "brush tool");
    for (auto *name : {L"pen", L"Pencil Tool (N)", L"Tool_Pencil", L"Pixel Pencil", L"PencilToolButton",
                       L"Graphite", L"Lápiz", L"鉛筆"})
        expect(classify(name) == SCArtPencil, "pencil tool");
    for (auto *name : {L"eraser", L"Eyedropper", L"Color Picker", L"paint bucket", L"Shapes", L"Fill with color",
                       L"Zoom", L"Crop", L"Tool_Text", L"Lasso (L)"})
        expect(classify(name) == SCArtNone, "tool is put away");
    for (auto *name : {L"Brush size", L"The Pencil Tool", L"Pen settings", L"Brush (B) brush", L"Tool",
                       L"Paintbrush opacity", L"My brush.bmp", L"Brush tips", L"", L"Brush sets"})
        expect(!classify(name), "no partial tool matches");
    expect(!classify(wstring(81, L' ') + L"Pencil"), "no long labels");
    Tree r;
    Walk<Tree> reader{r};
    using N = Tree::Node;
    N window{Role::Container}, doc{Role::Stop}, panel{Role::Container}, strip{Role::Strip};
    N clicked{Role::Button}, unused{Role::Button}, selected{Role::Button}, hidden{Role::Stop};
    window.child = &doc; doc.forbidden = true; doc.sibling = &panel; panel.child = &strip;
    strip.child = &unused; unused.sibling = &selected; unused.up = selected.up = &strip;
    selected.checked = true; selected.text = L"Pencil (P)";
    expect(reader.selected(&window) == SCArtPencil && r.labels == 1, "selected tool in nested toolbar");
    expect(reader.press(&selected) == SCArtPencil, "tool press");
    selected.text = L"Brush size";
    expect(!reader.selected(&window), "slider caption");
    selected.name = L"BrushTool";
    expect(reader.selected(&window) == SCArtBrush, "automation identifier");
    strip.kind = Role::Container; strip.name = L"ToolsGroup";
    selected.name = L""; selected.text = L"Select";
    expect(reader.selected(&window) == SCArtNone && reader.press(&selected) == SCArtNone, "deselect");
    strip.name = L"Other";
    expect(!reader.selected(&window) && !reader.press(&selected), "not a palette");
    clicked.name = L"ToolPencil"; clicked.up = &doc;
    expect(reader.press(&clicked) == SCArtPencil, "specific standalone tool ID");
    clicked.name = L""; clicked.text = L"Pencil";
    expect(!reader.press(&clicked), "unrelated button");
    expect(!reader.press(&hidden) && !reader.press(&doc), "hidden and document");
    r.ready = false;
    expect(!reader.selected(&window) && !reader.press(&selected), "deadline");
    r.ready = true; r.visits = 0;
    panel.child = &panel; panel.sibling = &panel;
    Walk<Tree> malformed{r};
    expect(!malformed.selected(&window) && r.visits <= 80, "bounded traversal of cyclic trees");
    std::puts("PASS exact toolbar selections, excluded document nodes, press, deselect and bounded traversal");
}
void timing() {
    Target a{HWND(1), 2, SCArtBrush}, b{HWND(2), 2, SCArtPencil};
    Selection s;
    s.press({87,9},0);
    expect(!s.ask(0, true) && !s.pending(), "inactive");
    s.follow(a);
    expect(s.current() == SCArtBrush && !s.ask(0, false), "no poll mid-stroke");
    auto first = s.ask(1, true);
    expect(first && !s.ask(2, true), "one at a time");
    s.follow(b);
    s.finish({first->serial, SCArtNone}, 2.);
    expect(s.current() == SCArtPencil, "ignore reply from previous app");
    auto next = s.ask(2, true);
    expect(bool(next), "new app does not inherit timer");
    s.press({3, 4}, 2.01);
    s.press({6, 7}, 2.02);
    s.finish({next->serial, SCArtBrush}, 2.03);
    auto latest = s.ask(2.03, false);
    expect(s.current() == SCArtPencil && latest && latest->press && latest->press->x == 6, "last press wins");
    s.finish({latest->serial, SCArtNone}, 2.05);
    expect(!s.current() && !s.ask(2.65, true), "keep tool put away");
    auto inactive = s.ask(3, true);
    expect(bool(inactive), "periodic update");
    s.finish({inactive->serial, {}, true}, 3);
    s.press({0,1},4);
    expect(!s.ask(17.99, true) && !s.pending(), "unavailable backoff");
    auto resume = s.ask(18, true);
    expect(bool(resume), "permissionless retry");
    s.finish({resume->serial, SCArtBrush}, 18.01);
    expect(s.current() == SCArtBrush, "new answer");
    s.follow({});
    expect(!s.current() && !s.ask(50,true), "reset after switch");
    std::puts("PASS delayed replies, last press, single request, app switch, unavailable cooldown");
}
} // namespace

int main() {
    try {
        routes(); palettes(); timing();
        std::printf("PASS %d checks, no live application or pointer access\n", checked);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
