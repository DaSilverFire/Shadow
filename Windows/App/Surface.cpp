#include "Wander.hpp"
#include <dwmapi.h>

namespace win {
vector<Surface> surfaces(SCDisplay work, HWND game, bool living) {
    // No text, pictures, event hooks or window modifications. Take a small
    // snapshot of geometry only while the pet is exploring this display.
    struct Survey {
        HWND game, shell;
        SCDisplay work;
        bool living;
        vector<Surface> result;
        unsigned visited = 0;
    } survey{game, GetShellWindow(), work, living};
    survey.result.reserve(64);
    EnumWindows([](HWND w, LPARAM l) -> BOOL {
        auto &s = *reinterpret_cast<Survey *>(l);
        if (++s.visited > 384 || s.result.size() >= 64)
            return FALSE;
        if (w == s.shell || w == GetDesktopWindow() || !IsWindowVisible(w) || IsIconic(w))
            return TRUE;
        wchar_t kind[48]{};
        GetClassNameW(w, kind, 48);
        if (!std::wcscmp(kind, L"WorkerW") || !std::wcscmp(kind, L"Progman") || !std::wcscmp(kind, L"Shell_TrayWnd") ||
            !std::wcscmp(kind, L"Shell_SecondaryTrayWnd"))
            return TRUE;
        const auto extra = GetWindowLongPtrW(w, GWL_EXSTYLE);
        if (extra & WS_EX_TRANSPARENT)
            return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (!pid || pid == GetCurrentProcessId())
            return TRUE;
        RECT r{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) && !GetWindowRect(w, &r))
            return TRUE;
        const auto &a = s.work;
        if (r.right <= a.left || r.left >= a.left + a.width || r.bottom <= a.top || r.top >= a.top + a.height ||
            r.right - r.left < 24 || r.bottom - r.top < 12)
            return TRUE;
        DWORD hidden = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &hidden, sizeof hidden)) && hidden)
            return TRUE;
        const auto style = GetWindowLongPtrW(w, GWL_STYLE);
        const bool ordinary = w != s.game && !(extra & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)) &&
                              !GetWindow(w, GW_OWNER) && (style & (WS_THICKFRAME | WS_CAPTION));
        if (s.living && (!ordinary || IsZoomed(w) || !std::wcscmp(kind, L"#32770") ||
                         !std::wcscmp(kind, L"#32768") || !std::wcscmp(kind, L"tooltips_class32") ||
                         (extra & WS_EX_DLGMODALFRAME) || (style & WS_CHILD) || r.right - r.left < 100))
            return TRUE;
        s.result.push_back({reinterpret_cast<uintptr_t>(w), {double(r.left), double(r.top), double(r.right - r.left),
                            double(r.bottom - r.top)}, ordinary});
        return TRUE;
    }, reinterpret_cast<LPARAM>(&survey));
    return survey.result;
}
} // namespace win
