// Does he notice when a window is closed, and only then?  Closes.exe
// It starts itself a second time for a window of its own, far away from every display. That one is
// made small, hidden and shown again, and finally closed. Also says how long a look takes here.
#include "../../Windows/App/Base.hpp"
#include "WindowClosures.hpp"
using namespace win;

static int other() {
    WNDCLASSW c{};
    c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == WM_APP) {
            ShowWindow(w, int(a));
            return 0;
        }
        if (m == WM_DESTROY)
            PostQuitMessage(0);
        return DefWindowProcW(w, m, a, b);
    };
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"ClosesTest";
    RegisterClassW(&c);
    const HWND w = CreateWindowExW(0, c.lpszClassName, L"Shadow test", WS_OVERLAPPEDWINDOW, -20000, -20000, 320, 200, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(w, SW_SHOWNOACTIVATE);
    ShowWindow(w, SW_SHOWNOACTIVATE); // the first time the way it was started counts
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        DispatchMessageW(&m);
    return 0;
}
int wmain(int argc, wchar_t **) {
    if (argc > 1)
        return other();
    shadow_desktop::WindowClosures eyes;
    int wrong = 0;
    vector<double> took;
    const auto watch = [&](double seconds) {
        bool closed = false;
        for (const double end = now() + seconds; now() < end; Sleep(20)) {
            const double t = now();
            closed |= eyes.poll(t, true, false);
            const double ms = (now() - t) * 1000;
            if (ms > .02) // otherwise it wasn't time to look
                took.push_back(ms);
        }
        return closed;
    };
    const auto expect = [&](const char *what, bool got, bool wanted) {
        std::printf("%-5s %s: %s\n", got == wanted ? "ok" : "WRONG", what, got ? "a window was closed" : "nothing");
        std::fflush(stdout);
        wrong += got != wanted;
    };
    const auto start = [&] {
        wstring words = L"\"" + thisFile() + L"\" window";
        STARTUPINFOW s{};
        s.cb = sizeof s;
        PROCESS_INFORMATION p{};
        CreateProcessW(nullptr, words.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p);
        CloseHandle(p.hThread);
        HWND w = nullptr;
        for (int i = 0; i < 200 && !((w = FindWindowW(L"ClosesTest", nullptr)) && IsWindowVisible(w)); i++)
            Sleep(10);
        return std::pair(w, p.hProcess);
    };
    expect("at the beginning", watch(1), false);
    auto [w, process] = start();
    if (!w) {
        std::printf("WRONG the test window didn't come up\n");
        return 1;
    }
    expect("a window opens", watch(1), false);
    PostMessageW(w, WM_APP, SW_SHOWMINNOACTIVE, 0);
    expect("it is made small", watch(1), false);
    PostMessageW(w, WM_APP, SW_SHOWNOACTIVATE, 0);
    expect("and large again", watch(1), false);
    PostMessageW(w, WM_APP, SW_HIDE, 0);
    expect("it is hidden", watch(1), false);
    PostMessageW(w, WM_APP, SW_SHOWNOACTIVATE, 0);
    expect("and shown again", watch(1), false);
    PostMessageW(w, WM_CLOSE, 0, 0);
    expect("it is closed", watch(1), true);
    WaitForSingleObject(process, 2000);
    CloseHandle(process);
    std::tie(w, process) = start();
    watch(1);
    TerminateProcess(process, 0);
    expect("its program ends", watch(1), true);
    CloseHandle(process);
    expect("after all that", watch(1), false);
    std::sort(took.begin(), took.end());
    int all = 0;
    EnumWindows([](HWND, LPARAM n) -> BOOL { ++*reinterpret_cast<int *>(n); return TRUE; }, reinterpret_cast<LPARAM>(&all));
    if (!took.empty())
        std::printf("a look at %d windows takes %.2f ms, and %.2f ms at most, %zu times in 9 s\n", all, took[took.size() / 2], took.back(), took.size());
    std::printf("%s\n", wrong ? "WRONG" : "right");
    return wrong;
}
