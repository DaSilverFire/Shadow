// A fake desktop. This target has no keyboard registration or system input calls.
#include "Visibility.hpp"
#include <cstdio>
#include <set>
#include <stdexcept>
using namespace win;
using namespace win::keys;
namespace {
int checks;
void check(bool pass, const char *which) {
    ++checks;
    if (!pass) throw std::runtime_error(which);
}
}
int main() {
    try {
        std::map<int, Binding> held;
        std::set<UINT> conflict;
        DWORD record = 0;
        bool canSave = true;
        int calls = 0, removed = 0;
        Manager keys({
            [&](int id, UINT modifiers, UINT key) {
                ++calls;
                check((modifiers & MOD_NOREPEAT) != 0, "suppress repeat");
                if (conflict.contains(key)) return false;
                return held.emplace(id, Binding{key, modifiers & ~UINT(MOD_NOREPEAT)}).second;
            },
            [&](int id) { ++removed; check(held.erase(id) == 1, "remove only our binding"); },
            [&](DWORD saved) { if (canSave) record = saved; return canSave; }
        });
        check(keys.get(0) == Binding{VK_F8, 0} && keys.get(1) == Binding{'H', MOD_CONTROL | MOD_ALT}, "defaults");
        for (UINT key = 0; key <= 255; ++key)
            for (UINT mods = 0; mods <= 31; ++mods) {
                const bool valid = key ? (mods < 16 && ((key >= VK_F1 && key <= VK_F24) ||
                    (mods && ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))))) : !mods;
                check(Binding{key, mods}.valid() == valid, "only safe choices");
            }
        keys.sync(false);
        check(held.empty() && !calls, "inactive preview cannot claim keys");
        keys.sync(true);
        check(held.size() == 2 && calls == 2, "arm both");
        const int h = keys.token(0);
        check(keys.receives(h, MAKELPARAM(0, VK_F8)) && !keys.receives(h, MAKELPARAM(MOD_ALT, VK_F8)) &&
              !keys.receives(h + 10, MAKELPARAM(0, VK_F8)), "verify slot, key and modifiers");
        check(keys.set(0, {'Q', 0}) == Result::Invalid && keys.set(1, {VK_F8, 0}) == Result::Duplicate,
              "unmodified and duplicate");
        conflict.insert('P');
        check(keys.set(0, {'P', MOD_SHIFT}) == Result::Conflict && held.size() == 2 && held.contains(h),
              "failed reservation keeps old");
        canSave = false;
        check(keys.set(0, {'L', MOD_CONTROL}) == Result::Storage && held.size() == 2 && held.contains(h),
              "failed save keeps old");
        canSave = true;
        check(keys.set(0, {'9', MOD_CONTROL | MOD_SHIFT}) == Result::Ok &&
              !keys.receives(h, MAKELPARAM(0, VK_F8)) && held.size() == 2, "editable first");
        check(keys.set(1, {VK_F24, 0}) == Result::Ok &&
              keys.receives(keys.token(1), MAKELPARAM(0, VK_F24)), "editable second");
        const auto expected = keys.get(0);
        keys.sync(false);
        check(held.empty() && !keys.receives(keys.token(1), MAKELPARAM(0, VK_F24)), "suspended");
        conflict.insert(VK_F24);
        keys.load(record);
        keys.sync(true);
        check(keys.get(0) == expected && keys.get(1).key == VK_F24 && keys.busy(1) && held.size() == 1,
              "independent conflict");
        const int attempts = calls;
        for (int i = 0; i < 10000; ++i) keys.sync(true);
        check(calls == attempts, "never poll the keyboard or registration in a loop");
        conflict.clear();
        check(keys.set(1, keys.get(1)) == Result::Ok && held.size() == 2, "retry");
        check(keys.set(0, {}) == Result::Ok && held.size() == 1 && keys.set(1, {}) == Result::Ok &&
              held.empty() && record == 0, "turn both off");
        keys.sync(false);
        keys.load(0); keys.sync(true);
        check(held.empty(), "off sticks");
        keys.sync(false);
        keys.load(0xffffffff);
        check(!keys.get(0).key && !keys.get(1).key, "bad settings cannot register a key");
        for (bool current : {false, true}) {
            check(!visible(Action::Hide, current) && visible(Action::Show, current) &&
                  visible(Action::Toggle, current) == !current && visible(Action::None, current) == current,
                  "idempotent macro");
        }
        check(parse(L"--toggle-pet") == Action::Toggle && parse(L"--show-pet") == Action::Show &&
              parse(L"--hide-pet") == Action::Hide && parse(L"--hide-pets") == Action::None, "macro options");
        std::printf("PASS %d shortcut checks, %d simulated registrations, %d releases, no system keys\n",
                    checks, calls, removed);
    } catch (const std::exception &error) {
        std::printf("FAIL %s\n", error.what());
        return 1;
    }
}
