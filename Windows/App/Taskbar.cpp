#include "Taskbar.hpp"
#include <shellapi.h>

namespace win {
bool PointerRegion::trayClass(const wchar_t *name) {
    return name && (!_wcsicmp(name, L"Shell_TrayWnd") || !_wcsicmp(name, L"Shell_SecondaryTrayWnd") ||
                    !_wcsicmp(name, L"TrayShowDesktopButtonWClass"));
}
unsigned autoHideEdges(HMONITOR display, const RECT &bounds) {
    APPBARDATA bar{sizeof bar};
    if (!(SHAppBarMessage(ABM_GETSTATE, &bar) & ABS_AUTOHIDE)) return 0;
    // Prefer the per-monitor edge supplied by Explorer. A hidden window's
    // frame can lie almost entirely outside the monitor that owns it.
    for (UINT side : {ABE_BOTTOM, ABE_TOP, ABE_LEFT, ABE_RIGHT}) {
        bar.uEdge = side;
        bar.rc = bounds;
        HWND tray = reinterpret_cast<HWND>(SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &bar));
        wchar_t name[80]{};
        if (tray && GetClassNameW(tray, name, 80) && PointerRegion::trayClass(name))
            return 1u << side;
    }
    for (auto name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) {
        for (HWND w = nullptr; (w=FindWindowExW(nullptr,w,name,nullptr));) {
            RECT r{};
            if (MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) != display || !GetWindowRect(w,&r) ||
                IsRectEmpty(&r)) continue;
            const bool flat = r.right-r.left > r.bottom-r.top;
            const auto side = flat ? (r.top+r.bottom > bounds.top+bounds.bottom ? ABE_BOTTOM : ABE_TOP)
                                   : (r.left+r.right > bounds.left+bounds.right ? ABE_RIGHT : ABE_LEFT);
            return 1u << side;
        }
    }
    return 0;
}

namespace {
bool contains(SCDisplay r, POINT p) {
    return p.x >= r.left && p.y >= r.top && p.x < r.left+r.width && p.y < r.top+r.height;
}
double margin(SCDisplay d, POINT p) {
    return std::min({p.x-d.left, p.y-d.top, d.left+d.width-1-p.x, d.top+d.height-1-p.y});
}
}
PointerRegion PointerRegion::classify(const Display &d, POINT p, const wchar_t *root, const wchar_t *hit,
                                      bool protectedSurface) {
    const auto &r = d.limits;
    if (!contains(r,p)) return {true,false,false,true};
    PointerRegion zone;
    zone.edge = margin(r,p) < 2;
    if (protectedSurface) return zone;

    const auto &work = d.open;
    const bool valid = work.width>0 && work.height>0;
    zone.taskbar = (valid && !contains(work,p)) || trayClass(root) || trayClass(hit);
    const double gaps[]{p.x-r.left,p.y-r.top,r.left+r.width-1-p.x,r.top+r.height-1-p.y};
    const double insets[]{work.left-r.left,work.top-r.top,
                          r.left+r.width-work.left-work.width,r.top+r.height-work.top-work.height};
    // A one-pixel reveal strip can have a full rcWork. Reserve the whole
    // initial edge-play tolerance on a docked side, not on the other sides.
    for(int i=ABE_LEFT;i<=ABE_BOTTOM;++i) {
        const bool reveal = d.autoHide & (1u<<i);
        if (reveal && gaps[i] < std::max(2.,std::ceil(2*d.scale))) zone.taskbar=true;
        if ((reveal || (valid && insets[i]>0)) && gaps[i]<11) zone.skipEdge=true;
    }
    zone.skipEdge |= zone.taskbar;
    zone.shell = zone.taskbar || (root && (!_wcsicmp(root,L"WorkerW") || !_wcsicmp(root,L"Progman")));
    return zone;
}
PointerRegion PointerRegion::at(const Display &d, POINT p, bool protectedSurface) {
    auto zone=classify(d,p,nullptr,nullptr,protectedSurface);
    if (protectedSurface || zone.taskbar || margin(d.limits,p)>std::max(128.,128*d.scale))
        return zone;
    // The hover window, not the foreground app, owns the shell's temporary
    // hidden/hand cursor. Only inspect class names near a monitor edge.
    wchar_t root[80]{},hit[80]{};
    if (const auto window=WindowFromPoint(p)) {
        GetClassNameW(window,hit,80);
        GetClassNameW(GetAncestor(window,GA_ROOT),root,80);
    }
    return classify(d,p,root,hit,false);
}
bool PointerRegion::observe(Manners &m, Shape shape, bool moved, int reports, bool pressed, double elapsed) const {
    if (shell) {
        const bool restore = m.makingWay;
        m.forget();
        return restore;
    }
    return m.look(shape,moved,reports,edge,pressed,elapsed);
}
SCPoint PointerRegion::target(const Display &d, POINT p) const {
    // The optional preview follows inside the work area without drawing a
    // surrogate pointer, trails or click effects on the taskbar itself.
    const auto &a=d.open;
    if (taskbar && a.width>=1 && a.height>=1)
        return {std::clamp(double(p.x),a.left,a.left+a.width-1),
                std::clamp(double(p.y),a.top,a.top+a.height-1)};
    return {double(p.x),double(p.y)};
}
} // namespace win
