#pragma once
#include "Sight.hpp"

namespace win {
/// Bind each menu command to its executable or Store ID at the time the menu
/// opens. A window changing focus or two apps sharing a title can't redirect it.
class FollowMenu {
    vector<wstring> keys;

  public:
    static constexpr UINT first = 4000;
    void append(HMENU menu, const FollowList &rules) {
        keys.clear();
        for (const auto &[key, _] : rules)
            keys.push_back(key);
        std::sort(keys.begin(), keys.end(), [&](const auto &a, const auto &b) {
            const int order = _wcsicmp(rules.at(a).name.c_str(), rules.at(b).name.c_str());
            return order ? order < 0 : a < b;
        });
        if (!keys.empty())
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        for (size_t i = 0; i < keys.size(); ++i) {
            const auto &key = keys[i];
            const auto &rule = rules.at(key);
            const auto same = [&](size_t j) { return !_wcsicmp(rule.name.c_str(), rules.at(keys[j]).name.c_str()); };
            const bool clarify = (i && same(i - 1)) || (i + 1 < keys.size() && same(i + 1));
            const auto title = clarify ? rule.name + L" · " + key.substr(key.find(L':') + 1) : rule.name;
            const HMENU group = CreatePopupMenu();
            const UINT id = first + 3 * UINT(i);
            AppendMenuW(group, MF_STRING | (rule.cursor == GameMode::Beside ? MF_CHECKED : 0), id, L"Use app cursor");
            AppendMenuW(group, MF_STRING | (rule.cursor == GameMode::Dot ? MF_CHECKED : 0), id + 1, L"Use my dot");
            AppendMenuW(group, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(group, MF_STRING, id + 2, L"Stop following");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(group), inMenu(title).c_str());
        }
    }
    bool apply(UINT id, FollowList &rules) const {
        if (id < first || (id - first) / 3 >= keys.size())
            return false;
        const auto rule = rules.find(keys[(id - first) / 3]);
        if (rule == rules.end())
            return false;
        const auto choice = (id - first) % 3;
        if (choice == 2)
            rules.erase(rule);
        else
            rule->second.cursor = choice ? GameMode::Dot : GameMode::Beside;
        return true;
    }
};
} // namespace win
