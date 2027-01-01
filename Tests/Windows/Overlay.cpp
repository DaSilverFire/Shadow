// Exercise the real desktop renderer with synthetic positions and private
// surfaces. Never open the controller, track input or change a cursor.
#include "Stage.hpp"
#include <cstdio>
#include <stdexcept>

using namespace win;
namespace win { extern bool preloadTestLibrary; }
namespace {
int checks = 0, failures = 0;
void check(bool yes, const char *message) {
    ++checks;
    if (!yes) {
        ++failures;
        std::fprintf(stderr, "FAIL %s\n", message);
    }
}
void require(bool yes, const char *message) {
    if (!yes)
        throw std::runtime_error(message);
}
// A real missed deadline can also occur on an otherwise healthy adapter.
// Allow it only while preparing the controls. A prompt refusal or device
// failure is fatal. Never retry the eight injected misses or bad surfaces.
template <class Draw> bool control(Studio &studio, Draw draw) {
    for (int n = 0; n < 4; ++n) {
        const double start = now();
        if (draw())
            return true;
        if (studio.lost() || (studio.overlayReady() && now() - start < .045))
            return false;
        while (!studio.overlayReady() && now() - start < .5)
            Sleep(2);
        if (!studio.overlayReady())
            return false;
        std::printf("Control missed deadline after %.1f ms, requesting a fresh frame\n", (now() - start) * 1000);
    }
    return false;
}
struct Image {
    POINT corner{};
    Size size;
    vector<uint8_t> data;
    explicit Image(const Stage &stage) {
        size_t row = 0;
        if (const auto *pixels = stage.pixels(size, corner, row)) {
            data.resize(size_t(size.wide) * size.high * 4);
            for (int y = 0; y < size.high; ++y)
                std::memcpy(data.data() + size_t(y) * size.wide * 4, pixels + y * row, size.wide * 4);
        }
    }
    bool transparent() const {
        int empty = 0, solid = 0;
        for (size_t i = 3; i < data.size(); i += 4) {
            empty += data[i] == 0;
            solid += data[i] > 200;
        }
        return empty > 100 && solid > 100;
    }
};
void alpha(Studio &studio, const Cat &cat) {
    Glass glass(studio, L"ShadowOverlayTest");
    const Size size{225, 219}; // The bitmap is wider than the region shown.
    require(glass.prepare(size), "private bitmap");
    SCPortrait p{};
    sc_model_portrait(cat.motion(), SCIdle, .085, 0, 80, &p);
    const auto submit = [&](float background) {
        studio.clear(*glass.canvas, {0, 0, 0, background});
        require(studio.draw(cat, p, *glass.canvas, 112, 155), "sample draw");
        return glass.fetch(size, {-800, 14}) && glass.put(1);
    };
    const auto valid = [&] { return submit(0); };
    check(control(studio, valid), "allow a dark pet on a transparent background");
    const size_t bytes = size_t(glass.size.wide) * size.high * 4;
    const vector<uint8_t> good(glass.bits, glass.bits + bytes);
    check(!submit(1), "reject a pet surrounded by an opaque black rectangle");
    check(std::equal(good.begin(), good.end(), glass.bits), "bad alpha leaves the whole previous bitmap unchanged");
    check(control(studio, valid), "recover on the first good picture");
    check(!glass.fetch({size.wide + 65, size.high}, {}), "do not publish a partial readback");
    check(!glass.prepare({0, 219}), "invalid dimensions cannot reuse a bitmap");
    check(glass.bits && glass.canvas && glass.size.wide >= size.wide, "failed resize preserves the last valid allocation");
    check(!glass.fetch({}, {}) && !glass.prepare({-4, 8}) && !glass.prepare({4097, 12}),
          "reject empty, negative and oversized surfaces");
    check(!studio.read(*glass.canvas, size, nullptr, 1024) &&
          !studio.read(*glass.canvas, size, glass.bits, 16), "refuse a missing or short destination");
    check(control(studio, valid), "resume after invalid requests");
    studio.clear(*glass.canvas, {0, 0, 0, 1});
    vector<uint8_t> full(bytes);
    check(studio.read(*glass.canvas, size, full.data(), size_t(glass.size.wide) * 4) && full[3] == 255,
          "opaque photo and editor readbacks still work");
    check(!IsWindowVisible(glass.window), "test stayed offstage");
}
void resize(Studio &studio) {
    const auto count = [] { return GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS); };
    const auto before = count();
    {
        Glass glass(studio, L"ShadowResizeTest");
        for (int n = 0; n < 32; ++n) {
            const Size size = (n % 2) ? Size{183, 217} : Size{677, 429};
            require(glass.prepare(size), "resize test surface");
            check(glass.bits && glass.size.wide >= size.wide && glass.size.high >= size.high &&
                  glass.used == Size{}, "resize replaces the whole surface and clears its previous extent");
            check(!glass.prepare({size.wide, -1}) && glass.bits, "invalid resize keeps selected bitmap");
        }
    }
    const auto after = count();
    check(!before || after <= before + 1, "resizing does not leak GDI handles");
    std::printf("32 surface replacements, GDI objects %lu before and %lu after\n", before, after);
}
void fireworks(Studio &studio, const Cat &cat) {
    Stage stage(studio);
    const SCDisplay screen{-1920, 0, 1920, 1080};
    SCOutput f{};
    f.anchor = {-815, 460};
    f.opacity = 1;
    f.tile = sc_tile_for_size(108);
    for (auto &r : f.rings)
        r.age = -1;
    SCPortrait p{};
    sc_model_trick(cat.motion(), SCTrickStarJump, .54, -1, .085, -.08, 108, &p);
    const SCPoint origin{f.anchor.x, f.anchor.y - 42};
    const auto draw = [&](double phase) {
        return stage.show(cat, p, f, 1, screen, false, false, 0, nullptr, SCArtNone, {origin, phase});
    };
    require(control(studio, [&] { return draw(-1); }), "ordinary star jump");
    const Image ordinary(stage);
    const auto area = [](const Image &frame) {
        int count = 0;
        for (size_t i = 3; i < frame.data.size(); i += 4)
            count += frame.data[i] >= 32;
        return count;
    };
    for (double phase : {.36, .50, .62, .74}) {
        require(control(studio, [&] { return draw(phase); }), "New Year sparkle stage");
        const Image burst(stage);
        check(burst.transparent() && area(burst) > area(ordinary) + 10,
              "the manual jump has visible sparks on transparent glass");
        bool clipped = false;
        for (int y = 0; y < burst.size.high; ++y)
            for (int x = 0; x < burst.size.wide; ++x)
                if (!x || !y || x == burst.size.wide - 1 || y == burst.size.high - 1)
                    clipped |= burst.data[4 * (y * burst.size.wide + x) + 3] >= 32;
        check(!clipped, "sparkles clear the edges");
    }
    Stage::refuse = 1;
    check(!draw(.65) && !stage.visible(), "no stale fireworks after a missed frame");
    require(control(studio, [&] { return draw(1); }), "ordinary pose after the show");
    check(area(Image(stage)) == area(ordinary), "no leftover pixels after a show");
    const vector<Display> displays{{screen, screen, 1}};
    stage.protect(displays, {0});
    check(draw(.65) && !stage.visible() && !IsWindowVisible(stage.handle()), "no sparks on protected screens");
}

void misses(Studio &studio, const Cat &cat) {
    Stage stage(studio);
    const SCDisplay screen{-1920, 0, 1920, 1080};
    SCOutput f{};
    f.anchor = {-1150, 480};
    f.opacity = 1;
    f.tile = sc_tile_for_size(108);
    for (auto &ring : f.rings)
        ring.age = -1;
    SCPortrait p{};
    sc_model_portrait(cat.motion(), SCIdle, .085, 0, 100, &p);
    const auto draw = [&] { return stage.show(cat, p, f, 1, screen); };
    require(control(studio, draw), "first picture");
    const Image first(stage);
    require(stage.visible() && first.transparent(), "transparent desktop picture");
    Stage::refuse = 8;
    int followed = 0;
    for (int i = 1; i <= 8; ++i) {
        f.anchor.x += 14;
        f.anchor.y -= 3;
        check(!draw(), "keep reporting missed renders for device recovery");
        const Image cached(stage);
        if (stage.visible() && cached.data == first.data &&
            cached.corner.x == first.corner.x + 14 * i && cached.corner.y == first.corner.y - 3 * i)
            ++followed;
    }
    std::printf("%d/8 missed frames followed the new anchor with the last transparent picture\n", followed);
    check(followed == 8, "keep following during a short draw interruption");
    require(control(studio, draw), "resume drawing");
    const Image resumed(stage);
    check(resumed.transparent() && resumed.corner.x == first.corner.x + 112, "resume at current anchor");
    Stage::refuse = 1;
    check(!stage.show(cat, p, f, 1, screen, false, true) && !stage.visible(),
          "never reuse an unconstrained frame on a confined display");
    require(control(studio, draw), "before monitor change");
    Stage::refuse = 1;
    check(!stage.show(cat, p, f, 1, {0, 0, 1920, 1080}) && !stage.visible(),
          "never carry a picture between monitors");
    require(control(studio, draw), "before DPI change");
    Stage::refuse = 1;
    check(!stage.show(cat, p, f, 1.5, screen) && !stage.visible(), "discard a stale DPI");
    require(control(studio, draw), "before changing pet");
    Finish look;
    look.coat = 0x567abc;
    const auto fresh = dressed(CatFile::named(cat.name)->open(), look);
    Stage::refuse = 1;
    check(!stage.show(*fresh, p, f, 1, screen) && !stage.visible(), "discard a stale pet appearance");
    require(control(studio, draw), "before using Windows' pointer");
    Stage::refuse = 1;
    check(!stage.show(cat, p, f, 1, screen, true) && !stage.visible(), "never draw a second cursor");
    require(control(studio, draw), "before protected route");
    const vector<Display> displays{{screen, screen, 1}};
    stage.protect(displays, {0});
    check(draw() && !stage.visible(), "never expose a pet on a protected monitor");
    stage.protect(displays, {});
    Stage::refuse = 1;
    check(!draw() && !stage.visible(), "no stale pose after a protected route");
    require(control(studio, draw), "before hiding");
    stage.hide();
    Stage::refuse = 1;
    check(!draw() && !stage.visible(), "no stale pet after hiding");
    check(!IsWindowVisible(stage.handle()), "no visible test window");
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    if (argc != 2 || (wstring(argv[1]) != L"--hardware" && wstring(argv[1]) != L"--warp"))
        return 2;
    Stage::offstage = true;
    preloadTestLibrary = false;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        const bool warp = wstring(argv[1]) == L"--warp";
        auto studio = Studio::open(warp);
        require(bool(studio), "Direct3D device");
        const auto file = CatFile::named(L"Shadow");
        const auto cat = file ? file->open() : CatRef{};
        require(cat && cat->name == L"Shadow", "starter pet");
        alpha(*studio, *cat);
        resize(*studio);
        misses(*studio, *cat);
        fireworks(*studio, *cat);
        std::printf("%s %d checks, %d failures, %s, private surfaces only\n",
                    failures ? "FAIL" : "PASS", checks, failures, warp ? "WARP" : "default adapter");
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
    CoUninitialize();
    return failures ? 1 : 0;
}
