// The whole desktop part of the Windows app with a pretend hand, a pretend keyboard and pretend
// fingers. Nothing appears on the screen, and the real pointer is left alone:
//   Rehearse.exe <folder> [scene ...]
// For every scene it writes one picture, with what he looked like at regular moments laid side by
// side on a pretend desktop, and says what the engine thought he was doing.
#include "../../Windows/App/Desktop.hpp"
#include "Encode.hpp"
#include <algorithm>
using namespace win;

struct Scene {
    std::string name;
    double seconds, every;
    std::function<SCPoint(double)> path;                // of the pointer
    std::function<uint32_t(double)> held = {};          // buttons
    std::function<void(double, SCWorld &)> world = {};  // keys and music
    std::function<double(double)> scroll = {};          // so far
    std::function<vector<SCPoint>(double)> fingers = {}; // millimetres
    std::function<Program(double)> front = {};
    int ask = -1; // or -2 for the balloon
    int refuse = 0; // pictures that fail
    double change = 0; // so many seconds, and it is the next pet's turn
    bool worn = false; // as he looks in the picture of the pointer
    const wchar_t *pet = L"Shadow";
    Finish finish = {};
    std::optional<Field> field = {}; // what is written in. It says when he is in the way of it
    DWORD slow = 20; // milliseconds until Windows has said so
    std::optional<Motion> motion = {};
};
const SCPoint middle{640, 420};
const auto still = [](double) { return middle; };
double ease(double u) {
    u = std::clamp(u, 0., 1.);
    return u * u * (3 - 2 * u);
}
vector<Scene> scenes() {
    vector<Scene> all;
    all.push_back({"follow", 3.0, .2, [](double t) {
                       const double a = 6 * ease((t - .3) / 2.4);
                       return SCPoint{640 + 420 * std::sin(a), 420 + 170 * std::sin(2 * a)};
                   }});
    all.push_back({"click", 2.4, .12, still, [](double t) { return (t > .5 && t < .6) || (t > .85 && t < .95) ? 1u : t > 1.2 && t < 1.3 ? 2u : 0u; }});
    all.push_back({"shake", 5.2, .3, [](double t) {
                       return SCPoint{640 + (t > .4 && t < 1.4 ? 130 * std::sin(2 * pi * 4.6 * (t - .4)) : 0), 420};
                   }});
    all.push_back({"nap", 13.0, .65, still}); // down, asleep, and up again as the mouse is used
    all.back().path = [](double t) { return SCPoint{640 + 200 * ease((t - 11) / .6), 420}; };
    all.back().motion = Motion{1.5, 1, 1, 4};
    // As if a program had put the pointer somewhere else. No leg may stay behind.
    all.push_back({"jump", 2.4, .05, [](double t) { return SCPoint{t < .5 ? 300. : t < 1.2 ? 420. : t < 1.8 ? 420. : 980., t < 1.2 ? 420. : 300.}; }});
    all.push_back({"meow", 1.8, .12, still, {}, {}, {}, {}, {}, SCMeow});
    all.push_back({"pop", 2.4, .06, still, {}, {}, {}, {}, {}, -2});
    all.push_back({"typing", 4.0, .25, still, {}, [](double t, SCWorld &w) { w.typed = uint32_t(std::max(0., t - .3) * 9); }});
    all.push_back({"roll", 2.2, .15, still, {}, {}, [](double t) { return t > .4 && t < 1.3 ? (t - .4) * 1800 : t >= 1.3 ? 1620 : 0; }});
    all.push_back({"pinch", 3.2, .2, still, {}, {}, {}, [](double t) {
                       vector<SCPoint> f;
                       if (t > .4 && t < 1.6) {
                           const double far_ = 9 * (1 + 1.6 * ease((t - .4) / .5));
                           f = {{60 - far_, 40}, {60 + far_, 40}};
                       }
                       return f;
                   }});
    all.push_back({"game", 6.0, .2, still, {}, {}, {}, {}, [](double t) {
                       Program p;
                       p.process = 4242;
                       p.exe = t > .8 && t < 3.4 ? L"somegame.exe" : L"notes.exe";
                       return p;
                   }});
    // A graphics chip that fails for a while, and one that never draws anything.
    all.push_back({"trouble", 1.5, .2, still, {}, {}, {}, {}, {}, -1, 14});
    all.push_back({"hopeless", 1.5, .2, still, {}, {}, {}, {}, {}, -1, 1000000});
    // One pet after the other, and each has to be the one that was asked for.
    all.push_back({"pets", 13.4, .8, still, {}, {}, {}, {}, {}, -1, 0, .8});
    // Something is dragged: pressed, a moment later it comes along, and then it is let go.
    all.push_back({"drag", 3.6, .15, [](double t) { return SCPoint{440 + 420 * ease((t - .7) / 1.6), 420 - 60 * ease((t - .7) / 1.6)}; },
                   [](double t) { return t > .5 && t < 2.6 ? 1u : 0u; }});
    // Clicked, and gone at once. The ring stays, but his picture must not reach back to it.
    all.push_back({"flick", 1.8, .08, [](double t) { return SCPoint{240 + 900 * ease((t - .6) / .1), 620 - 420 * ease((t - .6) / .1)}; },
                   [](double t) { return t > .5 && t < .56 ? 1u : 0u; }});
    // Above the Start menu he is a part of the pointer.
    all.push_back({"worn", 3.0, .15, [](double t) {
                       const double a = 6 * ease((t - .3) / 2.0);
                       return SCPoint{640 + 420 * std::sin(a), 420 + 170 * std::sin(2 * a)};
                   }});
    all.back().worn = true;

    // The dogs have a voice, a bow and a stretch of their own.
    const auto dog = [&](const char *name, const wchar_t *who, const char *like) {
        for (const auto &s : vector<Scene>(all))
            if (s.name == like) {
                all.push_back(s);
                all.back().name = name, all.back().pet = who;
            }
    };
    dog("bark", L"Bruno", "meow");
    dog("follows", L"Frankie", "follow");
    dog("taps", L"Sunny", "typing");
    dog("naps", L"Pepper", "nap");
    all.push_back({"stroke", 8.0, .27, [](double t) { return SCPoint{640 + (t > .4 && t < 6.4 ? 34 * std::sin(2 * pi * 2.1 * (t - .4)) : 0), 420}; }});
    all.back().pet = L"Mochi";
    all.push_back({"bow", 4.6, .25, [](double t) { return SCPoint{640 + (t > .4 && t < 2.2 ? 34 * std::sin(2 * pi * 2.1 * (t - .4)) : 0), 420}; }});
    all.back().pet = L"Biscuit";
    dog("dressed", L"Koda", "follow");
    all.back().finish.coat = 0x8c533e, all.back().finish.wear = Wear::bandana, all.back().finish.pattern = Pattern::dots;
    // Everything on at once, in whatever he does: nothing may be cut off.
    const auto set = [&](const char *name, const wchar_t *who, const char *like, ChristmasLook look) {
        dog(name, who, like);
        all.back().finish = Finish::christmas(look);
    };
    set("santa", L"Shadow", "follow", ChristmasLook::santa);
    set("reindeer", L"Mochi", "shake", ChristmasLook::deer);
    set("snowman", L"Frankie", "nap", ChristmasLook::snow);
    set("tree", L"Koda", "roll", ChristmasLook::tree);

    // Somebody writes in a box that he covers: out he goes, and stays out until the mouse is used.
    // Then there is one that fills the whole display, a password, and a button.
    const auto writes = [](double t, SCWorld &w) { w.typed = uint32_t(std::clamp(t - .5, 0., 2.6) * 8); };
    const auto rests = [](double t) { return SCPoint{640 + 260 * ease((t - 4.2) / .5), 420}; };
    const auto written = [&](const char *name, Field f) {
        all.push_back({name, 5.4, .27, rests, {}, writes});
        all.back().field = f;
    };
    written("write", {Field::Box, {440, 380, 420, 90}});
    written("page", {Field::Box, {-9000, -9000, 30000, 30000}});
    written("secret", {Field::Secret, {}});
    written("button", {Field::Other, {}});
    dog("written", L"Biscuit", "write");
    // A program that takes far too long to answer holds nothing up, not even the end.
    written("hangs", {});
    all.back().slow = 60000;
    return all;
}

struct Pretend final : Hand {
    const Scene &scene;
    std::atomic<double> began{0}; // shared with the scene timer
    double last = -1, scrolled = 0;
    uint32_t down = 0;
    SCFingers *pad = sc_fingers_create();
    struct Shot {
        double t;
        Size size;
        POINT at;
        vector<uint8_t> pixels;
        int clip;
        POINT hot{-1, -1};
    };
    vector<Shot> &shots;
    std::string &log;
    std::atomic<Desktop *> desktop{nullptr};
    int clip = -1;
    bool inWay = false;
    double before = 0;
    int &pictures;
    Size &largest;
    double &worst;
    Pretend(const Scene &s, vector<Shot> &to, std::string &l, int &count, Size &extent, double &gap)
        : scene(s), shots(to), log(l), pictures(count), largest(extent), worst(gap) {}
    ~Pretend() override { sc_fingers_destroy(pad); }
    double time() const {
        const auto start = began.load();
        return start > 0 ? now() - start : 0;
    }
    bool pointer(POINT &p) override {
        const auto at = scene.path(time());
        p = {LONG(std::lround(at.x)), LONG(std::lround(at.y))};
        return true;
    }
    uint32_t held() override { return scene.held ? scene.held(time()) : 0; }
    Program front() override { return scene.front ? scene.front(time()) : Program{}; }
    bool real() const override { return false; }
    WritingSpace::Look field() override {
        return [f = scene.field.value_or(Field{}), slow = scene.slow] {
            Sleep(slow);
            return f;
        };
    }
    bool overText() override { return scene.field.has_value(); }
    bool plays(const Program &p) override { return p.exe == L"somegame.exe"; }
    void add(Senses::Heard &h, SCGesture &g, SCWorld &w, double) override {
        const double t = time();
        const uint32_t b = held();
        h.pressed |= b & ~down;
        down = b;
        if (scene.scroll)
            h.scroll += scene.scroll(t) - std::exchange(scrolled, scene.scroll(t));
        w = {1, 0, 0, 0};
        if (scene.world)
            scene.world(t, w);
        if (scene.fingers) {
            vector<SCFinger> f;
            for (const auto &p : scene.fingers(t))
                f.push_back({int32_t(f.size()), p.x, p.y});
            sc_fingers_frame(pad, now(), f.data(), int32_t(f.size()));
            g = sc_fingers_read(pad);
        }
    }
    void shown(const Stage &stage, const SCOutput &f, double) override {
        if (!began) {
            began = now();
            if (auto *owner = desktop.load()) {
                if (scene.ask >= 0)
                    owner->request(scene.ask);
                else if (scene.ask == -2)
                    owner->pop();
            }
        }
        const double t = time();
        pictures++;
        {
            Size now_;
            POINT at{};
            size_t row = 0;
            if (stage.pixels(now_, at, row))
                largest = {std::max(largest.wide, now_.wide), std::max(largest.high, now_.high)};
        }
        if (before > 0 && f.nextTick < .02)
            worst = std::max(worst, t - before);
        before = f.nextTick < .02 ? t : 0;
        if (f.clip != clip) {
            clip = f.clip;
            char line[80];
            std::snprintf(line, sizeof line, " %s@%.2f", sc_clip(clip).key, t);
            log += line;
        }
        if (scene.field) {
            // His feet and the dot, in the box that is written in.
            const auto &w = scene.field->box;
            const bool in = f.anchor.x > w.left && f.anchor.x < w.left + w.width && f.anchor.y > w.top && f.anchor.y < w.top + w.height;
            if (in != inWay) {
                char line[80];
                std::snprintf(line, sizeof line, in ? " IN@%.2f" : " OUT@%.2f", t);
                log += line, inWay = in;
            }
        }
        if (t < last + scene.every)
            return;
        last = t;
        Shot s{t, {}, {}, {}, f.clip};
        size_t row = 0;
        const uint8_t *p = stage.pixels(s.size, s.at, row);
        if (!p)
            return;
        s.pixels.resize(size_t(s.size.wide) * s.size.high * 4);
        for (int y = 0; y < s.size.high; y++)
            std::memcpy(&s.pixels[size_t(y) * s.size.wide * 4], p + size_t(y) * row, size_t(s.size.wide) * 4);
        if (scene.worn) {
            const auto at = scene.path(t);
            auto w = Pointer::together(p, row, s.size, {LONG(std::lround(at.x)) - s.at.x, LONG(std::lround(at.y)) - s.at.y}, Pointer::picture(32), 32);
            for (size_t i = 0; i < w.pixels.size(); i++)
                if (i % 4 != 3)
                    w.pixels[i] = uint8_t(w.pixels[i] * w.pixels[i | 3] / 255);
            s.size = {w.side, w.side}, s.pixels = std::move(w.pixels), s.hot = w.hot;
        }
        shots.push_back(std::move(s));
    }
};
int wmain(int argc, wchar_t **argv) {
    if (argc < 2)
        return 2;
    taking_notes = true;
    Stage::offstage = true;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    int ran = 0, failed = 0;
    const auto &everyone = CatFile::all(); // load the test library before starting the render thread
    for (const auto &scene : scenes()) {
        bool wanted = argc < 3;
        for (int i = 2; i < argc; i++)
            wanted |= narrow(argv[i]) == scene.name;
        if (!wanted)
            continue;
        ++ran;
        vector<Pretend::Shot> shots;
        std::string log;
        int pictures = 0;
        Size largest;
        double worst = 0;
        Desktop::State end;
        Stage::refuse = scene.refuse;
        {
            Prefs p;
            p.cursorOnly = false; // or the real pointer would change
            p.cat = scene.pet;
            Profile looks;
            looks.finish = scene.finish, looks.motion = scene.motion;
            p.keep(p.cat, looks);
            auto hand = std::make_unique<Pretend>(scene, shots, log, pictures, largest, worst);
            auto *h = hand.get();
            Desktop desktop(p, {}, std::move(hand));
            h->desktop = &desktop;
            // Give cold device creation its own budget. The scene clock only
            // starts when a real picture has made it through the desktop loop.
            const double deadline = now() + 60 + scene.seconds;
            while (now() < deadline && h->time() < scene.seconds && desktop.state().drawing) {
                Sleep(25);
                if (const size_t n = scene.change > 0 ? size_t(h->time() / scene.change) % everyone.size() : 0; scene.change > 0 && everyone[n].name != p.cat) {
                    p.cat = everyone[n].name;
                    desktop.use(p);
                }
            }
            end = desktop.state();
        }
        // Side by side, each on a piece of the desktop around him.
        const int side = 230, columns = 10, rows = std::max(1, (int(shots.size()) + columns - 1) / columns);
        const int w = side * columns, hgt = side * rows;
        vector<uint8_t> page(size_t(w) * hgt * 4, 255);
        for (int i = 0; i < w * hgt; i++)
            page[size_t(i) * 4] = 225, page[size_t(i) * 4 + 1] = 234, page[size_t(i) * 4 + 2] = 237;
        for (size_t n = 0; n < shots.size(); n++) {
            const auto &s = shots[n];
            const bool worn = s.hot.x >= 0;
            const int cx = int(n) % columns * side + side / 2 - (worn ? int(s.hot.x) : s.size.wide / 2),
                      cy = int(n) / columns * side + side - 24 - (worn ? int(s.hot.y) + 60 : s.size.high * 7 / 10);
            for (int y = 0; y < s.size.high; y++)
                for (int x = 0; x < s.size.wide; x++) {
                    const int px = cx + x, py = cy + y;
                    if (px < int(n) % columns * side || px >= (int(n) % columns + 1) * side || py < int(n) / columns * side || py >= (int(n) / columns + 1) * side)
                        continue;
                    const uint8_t *from = &s.pixels[size_t(y * s.size.wide + x) * 4];
                    uint8_t *to = &page[size_t(py * w + px) * 4];
                    for (int c = 0; c < 3; c++)
                        to[c] = uint8_t(std::min(255, from[c] + to[c] * (255 - from[3]) / 255));
                }
        }
        if (shots.empty())
            std::printf("%s: %s\n", scene.name.c_str(), narrow(end.words()).c_str());
        if (scene.name == "hopeless") {
            if (end.drawing || !shots.empty())
                ++failed;
            continue;
        }
        if (shots.empty() || !end.drawing) {
            ++failed;
            continue;
        }
        const bool ok = encode(wstring(argv[1]) + L"\\" + wide(scene.name.c_str()) + L".png", page.data(), w, hgt);
        if (!ok)
            ++failed;
        const bool wide_ = largest.wide > 700 || largest.high > 700;
        std::printf("%-7s %3zu shots of %4d pictures, %dx%d at most%s, longest wait %3.0f ms%s:%s\n", scene.name.c_str(), shots.size(), pictures, largest.wide, largest.high,
                    wide_ ? ", TOO LARGE" : "", worst * 1000, ok ? "" : ", NOT SAVED", log.c_str());
        std::fflush(stdout);
    }
    CoUninitialize();
    return !ran || failed ? 1 : 0;
}
