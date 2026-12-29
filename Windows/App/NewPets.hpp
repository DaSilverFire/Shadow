#pragma once
#include "Base.hpp"
#include <string_view>

namespace win {
// Keep the 0.5.0 room camera adjustments by permanent catalog ID, independent of the pet's
// nickname, installation date, or position among the other family members.
inline bool newIn050(const wstring &name) {
    static constexpr std::wstring_view names[]{
        L"Dahlia", L"Toast", L"Scout", L"Dottie", L"Flint", L"Cocoa",  L"Chili", L"Bramble",
        L"Puddle", L"Mint",  L"Briar", L"Plum",   L"Chips", L"Toffee", L"Luna",  L"Orson"};
    return std::find(std::begin(names), std::end(names), std::wstring_view(name)) != std::end(names);
}
inline bool newIn051(const wstring &name) {
    return name == L"Sola" || name == L"Lumi" || name == L"Leo";
}
} // namespace win
