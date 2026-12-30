#pragma once
#include "Base.hpp"
#include <string_view>

namespace win::keys {
enum class Action { None, Toggle, Hide, Show };
constexpr UINT macro = WM_APP + 106;
constexpr LPARAM marker = 0x53484b59;
inline Action parse(std::wstring_view arg) {
    if (arg == L"--toggle-pet") return Action::Toggle;
    if (arg == L"--hide-pet") return Action::Hide;
    if (arg == L"--show-pet") return Action::Show;
    return Action::None;
}
inline bool visible(Action action, bool enabled) {
    return action == Action::Toggle ? !enabled : action == Action::Hide ? false :
           action == Action::Show ? true : enabled;
}
struct Binding {
    UINT key = 0, mods = 0;
    constexpr bool operator==(const Binding &) const = default;
    constexpr bool valid() const {
        if (!key) return !mods;
        if (mods & ~UINT(MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN)) return false;
        if (key >= VK_F1 && key <= VK_F24) return true;
        return mods && ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z'));
    }
    DWORD pack() const { return key | (mods << 8); }
    wstring name() const {
        if (!key) return L"Off";
        wstring text;
        if (mods & MOD_CONTROL) text += L"Ctrl+";
        if (mods & MOD_ALT) text += L"Alt+";
        if (mods & MOD_SHIFT) text += L"Shift+";
        if (mods & MOD_WIN) text += L"Win+";
        return text + (key >= VK_F1 ? L"F" + std::to_wstring(key - VK_F1 + 1) : wstring(1, wchar_t(key)));
    }
};
inline constexpr Binding defaults[] = {{VK_F8, 0}, {'H', MOD_CONTROL | MOD_ALT}};
struct Backend {
    std::function<bool(int, UINT, UINT)> reserve;
    std::function<void(int)> release;
    std::function<bool(DWORD)> save;
};
enum class Result { Ok, Duplicate, Invalid, Conflict, Storage };

// An active controller owns at most two bindings. Reserve a spare ID
// before releasing an existing binding so a failed edit never loses it.
class Manager {
    Backend api;
    bool enabled = false;
    Binding chosen[2]{defaults[0], defaults[1]};
    int ids[2]{};
    int generation[2]{};
    bool reserve(int slot, Binding value, int &newId) {
        if (!enabled || !value.key) return true;
        const int attempt = 0x6100 + slot * 2 + (generation[slot] ^ 1);
        if (!api.reserve(attempt, value.mods | MOD_NOREPEAT, value.key)) return false;
        generation[slot] ^= 1;
        newId = attempt;
        return true;
    }
  public:
    explicit Manager(Backend backend) : api(std::move(backend)) {}
    Manager(const Manager &) = delete;
    ~Manager() { sync(false); }
    Binding get(int i) const { return chosen[i]; }
    int token(int i) const { return ids[i]; }
    bool armed() const { return enabled; }
    bool busy(int i) const { return enabled && chosen[i].key && !ids[i]; }
    void load(DWORD pair) {
        if (enabled) return;
        for (int i : {0, 1}) {
            const auto raw = UINT((pair >> (i * 16)) & 0xffff);
            Binding v{raw & 255, raw >> 8};
            chosen[i] = v.valid() && !(i && v == chosen[0]) ? v : Binding{};
        }
    }
    void sync(bool allowed) {
        if (enabled == allowed) return;
        enabled = allowed;
        for (int i : {0, 1}) {
            if (allowed) reserve(i, chosen[i], ids[i]);
            else if (ids[i]) api.release(std::exchange(ids[i], 0));
        }
    }
    Result set(int i, Binding value) {
        if ((i != 0 && i != 1) || !value.valid()) return Result::Invalid;
        if (value.key && value == chosen[1 - i]) return Result::Duplicate;
        if (chosen[i] == value && !busy(i)) return Result::Ok;
        int next = 0;
        if (!reserve(i, value, next)) return Result::Conflict;
        const auto bits = i ? chosen[0].pack() | (value.pack() << 16) :
                              value.pack() | (chosen[1].pack() << 16);
        if (!api.save(bits)) {
            if (next) {
                api.release(next);
                generation[i] ^= 1;
            }
            return Result::Storage;
        }
        if (ids[i]) api.release(ids[i]);
        ids[i] = next;
        chosen[i] = value;
        return Result::Ok;
    }
    bool receives(WPARAM id, LPARAM detail) const {
        if (!enabled || !id) return false;
        for (int i : {0, 1})
            if (WPARAM(ids[i]) == id && HIWORD(detail) == chosen[i].key &&
                (LOWORD(detail) & ~UINT(MOD_NOREPEAT)) == chosen[i].mods) return true;
        return false;
    }
};
Manager &bindings();
void attach(HWND);
void detach();
int send(Action action, const wchar_t *controller);
bool handle(UINT message, WPARAM, LPARAM, bool &enabled);
} // namespace win::keys
