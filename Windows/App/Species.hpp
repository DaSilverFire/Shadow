#pragma once
#include "Base.hpp"

namespace win {
// The head rig determines geometry. Family determines the picker, wardrobe,
// saved choices, reactions, sound and play, even when two heads share a rig.
inline constexpr SCSpecies families[] = {SCSpeciesCat, SCSpeciesDog, SCSpeciesFox, SCSpeciesRabbit, SCSpeciesRedPanda, SCSpeciesRaccoon};
inline bool canine(SCSpecies family) { return family == SCSpeciesDog || family == SCSpeciesFox || family == SCSpeciesRedPanda || family == SCSpeciesRaccoon; }
inline bool woodland(SCSpecies family) { return family != SCSpeciesCat && family != SCSpeciesDog; }
struct SpeciesInfo {
    const wchar_t *noun, *title, *favorite, *lastKey, *affection, *sounds, *greeting;
};
inline const SpeciesInfo &speciesInfo(SCSpecies family) {
    static constexpr SpeciesInfo info[] = {
        {L"cat", L"Cats", L"Shadow", L"LastCat", L"Purring", L"Meows, purrs and soft movement sounds", L"purr"},
        {L"dog", L"Dogs", L"Biscuit", L"LastDog", L"Wagging happily", L"Barks, excited huffs and soft movement sounds", L"play bow"},
        {L"fox", L"Foxes", L"Ember", L"LastFox", L"Nuzzling", L"Yips, soft chuckles and rustling paws", L"cheek nuzzle"},
        {L"rabbit", L"Rabbits", L"Clover", L"LastRabbit", L"Nudging your hand", L"Tiny sniffs, thumps and rustling paws", L"forehead nudge"},
        {L"red panda", L"Red pandas", L"Jun", L"LastRedPanda", L"Giving you a hug", L"Whistles, soft trills and rustling paws", L"branch hug"},
        {L"raccoon", L"Raccoons", L"Bandit", L"LastRaccoon", L"Washing little paws", L"Chitters, paw pats and soft footsteps", L"paw wash"},
    };
    static_assert(std::size(info) == std::size(families));
    return info[size_t(family)];
}
} // namespace win
