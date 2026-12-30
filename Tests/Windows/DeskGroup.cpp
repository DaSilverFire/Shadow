// Production motion, placement and offscreen D3D, with a synthetic desktop.
// Do not create a controller, change the system cursor, or register hotkeys.
#include "DesktopLiving.hpp"
#include "LivingSimulation.hpp"
using namespace win;
using namespace win::living_tests;
namespace {
void gestures(Studio &studio, Proof &proof, const CatRef &cat) {
    // A moving normal follower drives the real adapter, without invoking
    // Windows input APIs or presenting the desktop surface.
    const SCDisplay bounds{0.,0.,1280.,760.};
    const vector<Display> monitors{{bounds,bounds,1.}};
    const ScreenMap survey;
    const SCPoint middle{590.,385.};
    int frames=0, positive=0;
    for (int rate : {24,60,144}) for (int event : {SCLivePounce,SCLiveOrbit}) {
        for (int mode=0; mode<7; ++mode) {
            Prefs p;
            p.size=108;
            p.living.enabled=true;
            p.living.furniture.clear();
            p.living.windows=p.living.spontaneous=false;
            p.living.pointerPlay=mode!=1;
            p.living.button=0;
            const bool blocked=mode==6;
            const std::set<int> omitted=blocked ? std::set<int>{0}:std::set<int>{};
            DesktopLiving app(studio,721);
            DesktopLiving::Sample sample{middle,10.,nullptr,mode==3?1u:mode==4?8u:0u,
                                          mode==2,false,false,mode==5};
            auto follower=std::unique_ptr<SCCompanion,decltype(&sc_destroy)>(sc_create(62),sc_destroy);
            sc_use_model(follower.get(),cat->motion());
            sc_cursor_mode(follower.get(),0);
            bool observed=false;
            for (int j=-rate;j<=rate;++j) {
                ++frames;
                const double angle=6.283185307179586*std::max(0,j)/double(rate);
                sample.pointer={middle.x+86.*std::sin(event==SCLivePounce?2.85*angle:angle),
                                middle.y+(event==SCLiveOrbit?86.*std::cos(angle):0.)};
                SCInput in{};
                in.pointer=sample.pointer;
                in.screen=bounds;
                in.now=sample.time+=1./rate;
                in.scale=1.;
                in.held=sample.buttons;
                const auto pose=sc_step(follower.get(),sc_defaults(),in);
                SCPortrait face{};
                sc_portrait(follower.get(), &face);
                // The primary controller fades in from zero. Living Desktop
                // requires a drawable lead, so complete the startup ramp first.
                if (j<0 && pose.opacity<.99) continue;
                proof.check(pose.opacity>.75,"moving follower is visible");
                const bool on=app.step(p,cat,monitors,omitted,survey,{pose,face},sample);
                if (on==blocked)
                    std::fprintf(stderr, "route rate=%d event=%d mode=%d sample=%d clip=%d opaque=%.2f "
                                         "anchor=%.1f,%.1f pointer=%.1f,%.1f active=%d screen=%d count=%d\n",
                                 rate,event,mode,j,pose.clip,pose.opacity,pose.anchor.x,pose.anchor.y,
                                 in.pointer.x,in.pointer.y,int(app.active()),int(on),app.actors().count());
                proof.check(on!=blocked,"desktop gesture visibility");
                const int applied=app.actors().actors[0].event;
                if (applied==SCLivePounce || applied==SCLiveOrbit) {
                    proof.check(!mode && applied==event,"desktop gesture only when opted in and idle");
                    observed=true;
                }
            }
            proof.check(observed==!mode,"missing desktop gesture at "+std::to_string(rate)+
                        " Hz, event "+std::to_string(event)+" mode "+std::to_string(mode));
            if (observed) ++positive;
        }
    }
    std::printf("PASS desktop gestures at 24, 60 and 144 Hz, %d cases fired, %d frames, "
                "opt-out, reduced, drag, extra button, busy and blocked\n",positive,frames);
}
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
    gestures(studio, c, cat);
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
