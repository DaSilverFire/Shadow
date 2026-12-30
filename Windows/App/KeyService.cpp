#include "Visibility.hpp"
#include "ProfileRoot.hpp"

namespace win::keys {
namespace {
HWND window = nullptr;
constexpr auto field = L"PetVisibilityKeys.v1";
}
Manager &bindings() {
    static Manager manager({
        [](int id, UINT mods, UINT key) { return window && RegisterHotKey(window, id, mods, key); },
        [](int id) { if (window) UnregisterHotKey(window, id); },
        [](DWORD value) {
            return window && RegSetKeyValueW(HKEY_CURRENT_USER, SHADOW_SETTINGS, field, REG_DWORD, &value,
                                               sizeof value) == ERROR_SUCCESS;
        }
    });
    return manager;
}
void attach(HWND owner) {
    if (!owner || owner == window) return;
    detach();
    window = owner;
    DWORD value = 0, size = sizeof value;
    if (RegGetValueW(HKEY_CURRENT_USER, SHADOW_SETTINGS, field, RRF_RT_REG_DWORD,
                     nullptr, &value, &size) == ERROR_SUCCESS)
        bindings().load(value);
}
void detach() {
    bindings().sync(false);
    window = nullptr;
}
int send(Action action, const wchar_t *controller) {
    // A macro never opens a window, starts the tray or changes focus. It
    // addresses only an existing controller of this exact product.
    const HWND target = FindWindowW(controller, nullptr);
    if (!target || action == Action::None) return 0;
    return PostMessageW(target, macro, WPARAM(action), marker) ? 0 : 1;
}
bool handle(UINT message, WPARAM a, LPARAM b, bool &enabled) {
    Action action = Action::None;
    if (message == WM_HOTKEY && bindings().receives(a, b))
        action = Action::Toggle;
    else if (message == macro && b == marker && a >= WPARAM(Action::Toggle) && a <= WPARAM(Action::Show))
        action = Action(a);
    const bool next = visible(action, enabled);
    return std::exchange(enabled, next) != next;
}
} // namespace win::keys
