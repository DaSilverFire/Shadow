#pragma once
#include "Base.hpp"
#include "Pets.hpp"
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
inline bool newIn070(const wstring &name) {
    return name == L"Lotus" || name == L"Kiwi" || name == L"Shelly" ||
           name == L"Oat" || name == L"Clove" || name == L"Nimbus" ||
           name == L"Lilac" || name == L"Burr" || name == L"Posy";
}
// A drawing or a 3D mouth replaces the fitted jaw, so identify the
// temple plane from the visible native body independently of the jaw.
inline SCMouthProfile templeProfile(const Cat &cat) {
    if (!cat.imported) {
        if (cat.name == L"Kiwi" && cat.family == SCSpeciesFerret) return SCMouthGecko;
        if (cat.name == L"Shelly" && cat.family == SCSpeciesGuineaPig) return SCMouthTurtle;
    }
    return SCMouthStandard;
}
// The Habitat animals borrow a movement family, not its name. Custom
// appearances retain their visible species even with a different guide.
inline const wchar_t *appearanceNoun(const wstring &body, const wchar_t *fallback) {
    if (body == L"Lotus") return L"axolotl";
    if (body == L"Kiwi") return L"gecko";
    if (body == L"Shelly") return L"turtle";
    if (body == L"Oat" || body == L"Clove") return L"capybara";
    if (body == L"Nimbus" || body == L"Lilac") return L"chinchilla";
    if (body == L"Burr" || body == L"Posy") return L"hedgehog";
    return fallback;
}
} // namespace win
