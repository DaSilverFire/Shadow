#pragma once
#include "Ui.hpp"

namespace win::workshop {
inline constexpr const wchar_t *mounts[] = {L"", L"Hat", L"Glasses", L"Collar", L"Backpack"};
inline constexpr const wchar_t *shapes[] = {L"Base", L"Star", L"Heart", L"Bow", L"Disc", L"Bead", L"Panel", L"Band"};
inline constexpr const wchar_t *acts[] = {L"Idle", L"Walk", L"Run", L"Turn left", L"Turn right", L"Blink", L"Call", L"Paw", L"Sleep"};
inline constexpr int actCount = int(std::size(acts));
inline Box row(Box b, double at, double h = 32) { return {b.x, at, b.w, h}; }
inline Box column(Box b, int i, int count, double gap = 6) {
    const double step = (b.w + gap) / count;
    return {b.x + i * step, b.y, step - gap, b.h};
}
inline Tone tone(int color) {
    return {(color >> 16 & 255) / 255., (color >> 8 & 255) / 255., (color & 255) / 255.};
}
inline int rgb(Tone c) {
    const auto n = [](double v) { return int(std::lround(std::clamp(v, 0., 1.) * 255)); };
    return n(c.r) << 16 | n(c.g) << 8 | n(c.b);
}
inline void label(Ui &u, Box b, const wstring &s, double size = 14, int weight = 740, Side where = Side::Left) {
    u.words(s, b, u.fitted(s, {size, weight}, b.w, .78), u.look.ink(), where);
}
inline void hint(Ui &u, Box b, const wstring &s, Side where = Side::Left) {
    u.words(s, b, u.fitted(s, {12.5, 580}, b.w, .8), u.look.soft(), where);
}
inline bool button(Ui &u, Id key, Box b, const wstring &s, Icon icon = Icon::None, bool strong = false,
                   bool enabled = true, const wstring &help = {}, bool bare = false) {
    const bool old = u.enabled;
    u.enabled = old && enabled;
    const auto shown = s.empty() ? help : s;
    const bool glyph = icon != Icon::None;
    const auto font = u.fitted(s, {b.h >= 35 ? 14.5 : 13., strong ? 800 : 690},
                               std::max(1., b.w - (glyph ? 32 : 12)), .76);
    u.describe(key, b, shown);
    const Press style{strong ? Press::Strong : bare ? Press::Bare : Press::Pale, b.h, 5,
                      s.empty() ? 14. : font.size, font.weight, false, false, std::min(11., b.h / 2.)};
    const bool fired = u.press(key, b, style, s, icon, help);
    u.enabled = old;
    return fired;
}
inline bool slider(Ui &u, Id key, Box b, const wchar_t *name, int &value, int from, int to, int step = 1,
                   const wchar_t *suffix = L"") {
    const double left = std::min(90., b.w * .29), right = 46;
    const wstring read = std::to_wstring(value) + suffix;
    label(u, {b.x, b.y, left - 4, b.h}, name, 13.5, 670);
    const Box bar{b.x + left, b.middle().y - 14, b.w - left - right, 28};
    u.describe(key, bar, wstring(name) + L" " + read, Ui::Role::Slider);
    double number = value;
    const auto response = u.slide(key, bar, number, from, to, step, u.in.shift ? 5 : 1);
    if (response.changed) value = int(std::lround(number));
    label(u, {b.right() - right + 2, b.y, right - 2, b.h}, std::to_wstring(value) + suffix, 13, 720, Side::Right);
    return response.changed;
}
} // namespace win::workshop
