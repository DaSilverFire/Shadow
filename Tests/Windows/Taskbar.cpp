// The real edge, cursor heuristic and desktop route with synthetic physical
// pixels. No live window query, pointer movement, taskbar or display change.
#include "Desktop.hpp"
#include <shellapi.h>
#include <cstdlib>
#include <stdexcept>
using namespace win;
namespace {
int checks = 0, frames = 0;
void check(bool ok,const char *message) {
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
const Program editor{HWND(50),99,L"c:\\test\\editor.exe",L"editor.exe"};
void run(SCModel *body, Display screen, POINT point, const wchar_t *root, const wchar_t *hit, bool expectEdge) {
    auto engine=std::unique_ptr<SCCompanion,decltype(&sc_destroy)>(sc_create(952),sc_destroy);
    auto *c=engine.get();
    sc_use_model(c,body);
    sc_cursor_mode(c,2);
    auto opts=sc_defaults();
    opts.size=102;
    opts.idleDelay=15;
    EdgePlay play(75);
    EdgeHabits habits;
    habits.zoom.frequency=ZoomSettings::Off;
    SCInput input{};
    input.scale=screen.scale;
    input.screen=screen.limits;
    bool departed=false;
    const auto r=screen.limits;
    for (int i=0;i<205;++i) {
        const POINT at=i<30? POINT{LONG(r.left+r.width*.5), LONG(r.top+r.height*.5)}:point;
        const auto edge=PointerRegion::classify(screen,at,i<30?nullptr:root,i<30?nullptr:hit,false);
        input.now=10+i/60.;
        input.pointer={double(at.x),double(at.y)};
        play.prepare(c,input,opts,r,{r},habits,!edge.skipEdge);
        auto frame=sc_step(c,opts,input);
        play.finish(c,frame,input.now,opts.size*screen.scale);
        departed |= play.traveling() || sc_edge_away(c);
        check(frame.hotspot.x==at.x && frame.hotspot.y==at.y,"physical click must stay under the mouse");
        ++frames;
    }
    check(departed==expectEdge,expectEdge?"bare edge must still play":"taskbar armed edge play");
}
void cursor(const Display &d,POINT p,const wchar_t *root,const wchar_t *child) {
    const auto region=PointerRegion::classify(d,p,root,child,false);
    check(region.taskbar && region.skipEdge,"shell ownership");
    const auto contact=region.target(d,p);
    LivingScreens safe;
    safe.add(d.open,0,false);
    check(safe.displayAt(contact)==0,"preview follows on the same work area");
    for (auto shape:{Shape::Own,Shape::None,Shape::Ordinary}) {
        Manners m;
        m.enter(editor,false);
        for (int i=0;i<170;++i) {
            const auto which=i%35==0?Shape::Ordinary:shape;
            region.observe(m,which,i<75 || i>=120,30,i>105 && i<128,.016);
            check(!m.makingWay,"hover, movement, stationary reports and hidden cursor keep the pet");
        }
        Prefs prefs;
        check(Desktop::Route::choose(prefs,false,editor.exe,false,m.makingWay).reason==Desktop::Active,
              "production taskbar route");
        for (int i=0;i<57;++i) m.look(Shape::Own,true,1,false,false,1./60);
        check(m.makingWay,"custom app can own the cursor");
        check(region.observe(m,Shape::None,false,0,false,0) && !m.makingWay,
              "entering the taskbar clears a stale cursor immediately");
        for (int i=0;i<49;++i) m.look(Shape::None,true,1,false,false,.016);
        check(!m.makingWay,"no stale evidence when leaving the shell");
        region.observe(m,shape,true,23,false,.016);
        for (int i=0;i<18;++i) m.look(Shape::Own,true,1,false,false,.016);
        check(!m.makingWay,"short private cursor transition does not inherit dwell");
    }
}
void verify(SCModel *body) {
    const Display main{{0,0,1920,1080},{0,0,1920,1032},1};
    const Display side{{-2560,-480,2560,1440},{-2560,-480,2560,1368},1.5};
    for (auto d:{main,side}) {
        const auto &a=d.limits;
        const int bottom=int(a.top+a.height)-1, middle=int(a.left+a.width/2),right=int(a.left+a.width)-1;
        const wchar_t *tray=a.left==0?L"Shell_TrayWnd":L"Shell_SecondaryTrayWnd";
        for (int x:{int(a.left),middle,right-2,right}) {
            const POINT p{x,bottom};
            cursor(d,p,nullptr,nullptr);
            run(body,d,p,tray,L"TrayNotifyWnd",false);
            d.open=a;
            cursor(d,p,tray,L"Windows.UI.Input.InputSite.WindowClass");
            cursor(d,p,L"WorkerW",L"TrayShowDesktopButtonWClass");
            run(body,d,p,tray,nullptr,false);
            d.autoHide=1u<<ABE_BOTTOM;
            cursor(d,p,nullptr,nullptr);
            run(body,d,p,L"Progman",nullptr,false);
            d=a.left==0?main:side;
        }
        // Hovering at the top of the taskbar must never become a trigger.
        int top=int(d.open.top+d.open.height);
        for(int y:{top-2,top-1,top,top+1}) run(body,d,{middle,y},nullptr,nullptr,false);
        run(body,d,{int(a.left),int(a.top+a.height/2)},nullptr,nullptr,true);
        d.open=a;
        run(body,d,{middle,bottom},L"WorkerW",nullptr,true);
        for (unsigned dock:{ABE_LEFT,ABE_TOP,ABE_RIGHT,ABE_BOTTOM}) {
            d.autoHide=1u<<dock;
            const POINT p{dock==ABE_LEFT?LONG(a.left):dock==ABE_RIGHT?right:middle,
                          dock==ABE_TOP?LONG(a.top):dock==ABE_BOTTOM?bottom:LONG(a.top+a.height/2)};
            cursor(d,p,nullptr,nullptr);
            run(body,d,p,nullptr,nullptr,false);
            const auto covered=PointerRegion::classify(d,p,tray,nullptr,true);
            check(!covered.shell && !covered.taskbar,"full-display owner wins over cached auto-hide geometry");
        }
    }
    const Display thin{{0,0,1920,1080},{0,0,1920,1079},1};
    run(body,thin,{800,1078},nullptr,nullptr,false);
    check(!PointerRegion::classify(main,{910,710},L"Editor",nullptr,false).taskbar,
          "ordinary workspace remains available");
    Prefs p;
    p.sight.roam.fullscreen=true;
    Manners m;
    m.enter(editor,false);
    const auto full=PointerRegion::classify(main,{200,1079},nullptr,nullptr,true);
    for(int i=0;i<80;++i) full.observe(m,Shape::None,true,1,false,1./60);
    check(m.makingWay,"hidden fullscreen cursor stays protected");
    auto choose=[&](bool game,bool movie,bool snip){
        return Desktop::Route::choose(p,false,editor.exe,game,m.makingWay,{},true,movie,false,snip);
    };
    check(choose(false,false,false).reason==Desktop::FullScreen,"fullscreen remains protected");
    check(choose(true,false,false).reason==Desktop::Game,"games remain protected");
    p.sight.enabled=true;
    check(choose(true,false,false).reason==Desktop::Crosshair,"crosshair remains protected");
    check(choose(false,true,false).reason==Desktop::Video,"full-screen movie remains protected");
    check(choose(false,true,true).reason==Desktop::Snipping,"snipping retains its pointer");
}
}
int wmain() {
    try {
        const auto *path=std::getenv("SHADOW_CAT");
        auto body=std::unique_ptr<SCModel,decltype(&sc_model_close)>(path?sc_model_open(path):nullptr,sc_model_close);
        check(bool(body),"set SHADOW_CAT to the test Shadow.cat");
        verify(body.get());
        std::printf("PASS %d assertions, %d frames. Primary/secondary, negative origin, last pixel, auto-hide on four sides, desktop strip, hidden/private recovery, real edges and protected routes.\n",checks,frames);
        return 0;
    } catch (const std::exception &e) { std::fprintf(stderr,"FAIL after %d checks: %s\n",checks,e.what());return 1; }
}
