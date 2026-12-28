// A local companion to the Mac Room Preview. No desktop engine, cursor guard,
// global input, automatic updater or entry point for applying a package.
#include "Front.hpp"
#include "PetFiles.hpp"
#include "ProfileRoot.hpp"
#include <shellapi.h>
#ifndef SHADOW_ROOM_PREVIEW
#error Build this launcher only with the isolated preview objects
#endif

namespace win {
namespace {
constexpr UINT trayMessage = WM_APP + 72, reopen = WM_APP + 73;
constexpr wchar_t controller[] = L"ShadowRoomPreview044";

// The little lit house is distinct from the installed pet in either taskbar theme.
HICON houseIcon() {
    const int side = std::clamp(GetSystemMetrics(SM_CXSMICON), 16, 96);
    BITMAPINFO bits{};
    bits.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bits.bmiHeader.biWidth = side;
    bits.bmiHeader.biHeight = -side;
    bits.bmiHeader.biPlanes = 1;
    bits.bmiHeader.biBitCount = 32;
    void *out = nullptr;
    HBITMAP color = CreateDIBSection(nullptr, &bits, DIB_RGB_COLORS, &out, nullptr, 0);
    vector<uint8_t> blank(((side + 15) / 16) * 2 * side);
    HBITMAP mask = CreateBitmap(side, side, 1, 1, blank.data());
    HICON icon = nullptr;
    if (color && mask && out) {
        auto *dst = static_cast<uint32_t *>(out);
        for (int j = 0; j < side; ++j)
            for (int i = 0; i < side; ++i) {
                uint32_t n = 0, light = 0;
                for (int sy = 0; sy < 4; ++sy)
                    for (int sx = 0; sx < 4; ++sx) {
                        const double x = std::abs((i + (sx + .5) / 4) * 20 / side - 10),
                                     y = (j + (sy + .5) / 4) * 20 / side;
                        if (std::hypot(x, y - 10) > 9.75)
                            continue;
                        ++n;
                        light += (x < 7 && std::abs(y - 3.9 - .79 * x) < 1.28) ||
                                 (x < 5.1 && y > 4 + .79 * x && y < 15.9 && (x > 1.65 || y < 11.2));
                    }
                const auto c = [&](int on, int off) {
                    return (light * on + (n - light) * off + 8) / 16;
                };
                *dst++ = c(255, 255) << 24 | c(255, 43) << 16 | c(212, 32) << 8 | c(88, 55);
            }
        ICONINFO ii{TRUE, 0, 0, mask, color};
        icon = CreateIconIndirect(&ii);
    }
    if (color)
        DeleteObject(color);
    if (mask)
        DeleteObject(mask);
    return icon;
}

struct Preview {
    Prefs prefs = Prefs::load();
    std::unique_ptr<Front> front;
    HWND controllerWindow = nullptr;
    HICON icon = houseIcon();
    NOTIFYICONDATAW tray{};
    const UINT explorer = RegisterWindowMessageW(L"TaskbarCreated");
    ~Preview() {
        front.reset();
        if (tray.hWnd)
            Shell_NotifyIconW(NIM_DELETE, &tray);
        if (controllerWindow)
            DestroyWindow(controllerWindow);
        if (icon)
            DestroyIcon(icon);
    }
    void showHouse() {
        if (!icon)
            return;
        tray.cbSize = sizeof tray;
        tray.hWnd = controllerWindow;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon = icon;
        lstrcpynW(tray.szTip, L"Shadow Room Preview · Open compact view", 128);
        Shell_NotifyIconW(NIM_ADD, &tray);
    }
    static LRESULT CALLBACK respond(HWND w, UINT msg, WPARAM a, LPARAM b) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(
                w, GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(b)->lpCreateParams));
        auto *self = reinterpret_cast<Preview *>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (!self || !self->front)
            return DefWindowProcW(w, msg, a, b);
        if (msg == self->explorer)
            self->showHouse();
        else if (msg == trayMessage && LOWORD(b) == WM_LBUTTONUP) {
            NOTIFYICONIDENTIFIER id{};
            id.cbSize = sizeof id;
            id.hWnd = w;
            id.uID = 1;
            RECT rc{};
            if (FAILED(Shell_NotifyIconGetRect(&id, &rc))) {
                POINT point{};
                GetCursorPos(&point);
                rc = {point.x - 8, point.y - 8, point.x + 8, point.y + 8};
            }
            self->front->fromTray(rc);
        } else if (msg == reopen || (msg == trayMessage && LOWORD(b) == WM_RBUTTONUP))
            self->front->open();
        else if (msg == WM_CLOSE)
            PostQuitMessage(0);
        else if (msg == WM_SETTINGCHANGE || msg == WM_THEMECHANGED)
            self->front->refresh();
        else
            return DefWindowProcW(w, msg, a, b);
        return 0;
    }
    int run() {
        WNDCLASSW wc{};
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = controller;
        wc.lpfnWndProc = respond;
        if (!RegisterClassW(&wc))
            return 1;
        controllerWindow = CreateWindowExW(WS_EX_TOOLWINDOW, controller, SHADOW_WINDOW_TITLE, WS_POPUP,
                                           0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
        if (!controllerWindow)
            return 1;
        const auto quit = [] { PostQuitMessage(0); };
        front = std::make_unique<Front>(prefs, Front::Program{[this] {
                                                                  prefs.save();
                                                                  front->refresh();
                                                              },
                                                              quit, quit, nullptr});
        if (!front->open())
            return 1;
        showHouse();
        for (MSG m{};;) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT)
                    return int(m.wParam);
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            const HANDLE timer = front->clock();
            const double wait = front->tick();
            MsgWaitForMultipleObjectsEx(timer ? 1 : 0, timer ? &timer : nullptr,
                                        wait > 1000 ? INFINITE : DWORD(std::ceil(wait * 1000)) + 1,
                                        QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }
};

// The packaged preview can exercise its real pages in a private, offscreen
// canvas. This mode never opens a window, starts the tray or saves preferences.
int checkRoom() {
    const auto studio = Studio::open();
    if (!studio)
        return 1;
    Prefs prefs;
    prefs.sound = false;
    House house;
    house.preview = true;
    Pages pages(*studio, prefs, house);
    pages.ui.reduced = true;
    double t = 10;
    int frames = 0;
    for (bool compact : {false, true})
        for (bool dark : {false, true})
            for (Page p : {Page::Cats, Page::Settings, Page::Play}) {
                const auto size = compact ? Size{380, int(Pages::height(p))} : Size{862, 541};
                const auto canvas = studio->canvas(size);
                if (!canvas)
                    return 1;
                pages.turn(p);
                pages.draw(*canvas, 1, t += .04, compact ? Where::Panel : Where::Window, dark);
                vector<uint8_t> bytes(size_t(size.wide) * size.high * 4);
                if (!pages.isFine() || !studio->read(*canvas, size, bytes.data(), size_t(size.wide) * 4))
                    return 1;
                size_t ink = 0;
                for (size_t i = 4; i < bytes.size(); i += 4)
                    ink += std::abs(int(bytes[i]) - int(bytes[0])) > 22;
                if (ink < size_t(size.wide * size.high / 100))
                    return 1;
                ++frames;
            }
    const std::string line = "PASS Shadow Room Preview " SHADOW_LABEL ", " + std::to_string(frames) +
                             " app pages, two sizes and themes, no desktop session\r\n";
    DWORD bytes = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &bytes, nullptr);
    return 0;
}

int launch(int argc, wchar_t **argv) {
    if (argc > 1) {
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-room"))
            return checkRoom();
        if (!std::wcscmp(argv[1], L"--pet-guide") || !std::wcscmp(argv[1], L"--check-pet") ||
            !std::wcscmp(argv[1], L"--check-clips"))
            return exchange::command(argc - 1, argv + 1);
        return 2;
    }
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\ShadowRoomPreview044");
    if (!mutex)
        return 1;
    int result = 0;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND other = FindWindowW(controller, nullptr))
            PostMessageW(other, reopen, 0, 0);
    } else
        result = Preview{}.run();
    CloseHandle(mutex);
    return result;
}
} // namespace
} // namespace win

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    if (FAILED(OleInitialize(nullptr)))
        return 1;
    int n = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &n);
    int result = 1;
    try {
        if (args)
            result = win::launch(n, args);
    } catch (const std::exception &) {
        result = 1;
    }
    if (args)
        LocalFree(args);
    OleUninitialize();
    return result;
}
