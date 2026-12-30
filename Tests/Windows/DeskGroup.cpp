// Production motion, placement and offscreen D3D, with a synthetic desktop.
// Do not create a controller, change the system cursor, or register hotkeys.
#include "DesktopLiving.hpp"
#include "LivingSimulation.hpp"
using namespace win;
using namespace win::living_tests;
namespace {
void run(Studio &studio, const std::filesystem::path &out) {
    Proof c;
    Stage::offstage = true;
    for (const bool dark : {false, true}) {
        living_tests::Room r(studio, out, dark ? 380 : 762, dark ? 648 : 500, 1., dark, false);
        r.frame(4);
        r.click(id("living room"));
        c.check(!r.host->enabled() && !r.prefs.living.enabled, "no automatic session");
        r.click(id("living toggle"));
        c.check(!r.prefs.living.enabled, "opening consent leaves the switch off");
        r.click(id("living cancel"));
        c.check(!r.prefs.living.enabled, "cancel keeps the switch off");
        r.click(id("living toggle"));
        r.click(id("living start"));
        c.check(r.prefs.living.enabled && !r.host->enabled() && r.saves, "use the release controller");
        const auto again = LivingSetup::decode(r.prefs.living.encode());
        c.check(again && again->enabled, "explicit selection persists");
        r.click(id("living toggle"));
        c.check(!r.prefs.living.enabled && !r.host->enabled(), "stop keeps the room");
    }
    Model test;
    test.prefs.living = {};
    test.prefs.living.residents = {L"Biscuit", L"Latte"};
    test.prefs.living.spontaneous = false;
    test.prefs.living.button = 4;
    test.in.windows.clear();
    test.warm(60);
    const auto cat = test.scene.cat(0);
    c.check(cat && test.scene.count() == 3, "fixtures");
    DesktopLiving company(studio, 1488);
    Stage primary(studio);
    const SCDisplay home = test.in.screens.safe[0], spare{-1280, 0, 1280, 850};
    const vector<Display> displays{{home, home, 1}, {spare, spare, 1.25}};
    auto f = test.scene.pose(0);
    const auto pose = test.scene.drawing(0);
    const LivingScene::Follower lead{f, pose};
    ScreenMap survey;
    std::set<int> blocked;
    DesktopLiving::Sample q{test.in.pointer, test.in.now, nullptr, 0, false, false, false};
    const auto tick = [&] {
        q.time += 1. / 60.;
        return company.step(test.prefs, cat, displays, blocked, survey, lead, q);
    };
    const auto draw = [&] {
        for (int i = 0; i < 4; ++i) {
            if (company.show(primary, displays))
                return true;
            if (studio.lost()) return false;
            Sleep(16);
        }
        return false;
    };
    c.check(!tick() && !company.windows(), "ordinary profiles stay single");
    test.prefs.living.enabled = true;
    for (int j = 0; j < 70; ++j) {
        c.check(tick() && !company.driving(), "ordinary follow");
        const auto &a = company.actors().pose(0);
        c.check(a.hotspot.x == f.hotspot.x && a.hotspot.y == f.hotspot.y &&
                    a.anchor.x == f.anchor.x && a.anchor.y == f.anchor.y &&
                    a.clip == f.clip && a.phase == f.phase, "preserve follower clock and hotspot");
        c.check(std::isfinite(company.next()) && company.next() >= 0, "bounded clock");
        if (company.actors().waiting()) Sleep(5);
    }
    c.check(company.actors().count() == 3 && draw() && primary.visible(), "three pets rendered");
    c.check(!company.actorLayer(0) && company.actorLayer(1) && company.actorLayer(2) &&
                company.windows() == 5, "one primary, two companions, two props");
    blocked = {0};
    c.check(!tick() && !company.windows() && !company.active(), "video on primary");
    blocked.clear();
    q.buttons = 8;
    q.pointer = {f.anchor.x, f.anchor.y - .37 * test.prefs.size};
    for (int i = 0; i < 38; ++i)
        c.check(tick() && !company.driving(), "held on return is not a fresh pickup");
    q.buttons = 0;
    c.check(tick(), "release");
    q.buttons = 8;
    for (int i = 0; i < 31; ++i)
        c.check(tick(), "hold");
    c.check(company.driving() && company.actors().actors[0].event == SCLiveLift && draw(),
            "pickup uses the lead stage");
    company.pause(test.prefs, q.time);
    c.check(!company.windows() && !company.active(), "hide on protection");
    for (int i = 0; i < 25; ++i)
        c.check(tick() && company.actors().actors[0].event != SCLiveLift,
                "no pickup across protection");
    q.buttons = 0;
    survey.full.push_back({22, 201, 1, L"test-player.exe", {}});
    c.check(tick() && draw(), "ordinary display survives a protected second screen");
    for (const auto &a : company.actors().actors)
        c.check(!a.visible || a.anchor.x >= 0, "exclude the occupied display");
    q.pointer.x = -320;
    c.check(!tick() && !company.windows(), "protected pointer");
    q.pointer = test.in.pointer;
    survey.full.clear();
    test.prefs.pointerTheme.enabled = true;
    c.check(!tick() && !company.windows(), "pointer only");
    test.prefs.pointerTheme.enabled = false;
    test.prefs.enabled = false;
    c.check(!tick() && !company.windows(), "pause");
    test.prefs.enabled = true;
    c.check(tick(), "resume");
    test.prefs.living.enabled = false;
    c.check(!tick() && !company.windows(), "saved stop");
    std::printf("PASS %d checks, release room and consent at two sizes, one shared lead, three pets, "
                "pickup, resume, negative monitor and protection\n", c.checks);
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    if (argc != 2 || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 2;
    try {
        if (!std::filesystem::create_directories(argv[1])) return 2;
        auto studio = Studio::open();
        if (!studio) return 3;
        run(*studio, argv[1]);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
    CoUninitialize();
    return 0;
}
