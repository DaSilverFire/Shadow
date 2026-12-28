#pragma once
#include "Base.hpp"

namespace win {
// The head rig determines geometry. Family determines the picker, wardrobe,
// saved choices, reactions, sound and play, even when two heads share a rig.
inline constexpr SCSpecies families[] = {SCSpeciesCat, SCSpeciesDog, SCSpeciesFox, SCSpeciesRabbit, SCSpeciesRedPanda, SCSpeciesRaccoon,
                                      SCSpeciesOtter, SCSpeciesFerret, SCSpeciesSquirrel, SCSpeciesSkunk,
                                      SCSpeciesHamster, SCSpeciesGuineaPig, SCSpeciesWolf, SCSpeciesBear};
static_assert(std::size(families) == SCSpeciesCount);
inline bool canine(SCSpecies family) { return family != SCSpeciesCat && family != SCSpeciesRabbit; }
inline bool woodland(SCSpecies family) { return family != SCSpeciesCat && family != SCSpeciesDog; }
struct SpeciesInfo {
    const wchar_t *noun, *title, *favorite, *lastKey, *affection, *sounds, *greeting;
    wstring withArticle() const { return wstring(noun[0] == L'o' ? L"an " : L"a ") + noun; }
};
inline const SpeciesInfo &speciesInfo(SCSpecies family) {
    static constexpr SpeciesInfo info[] = {
        {L"cat", L"Cats", L"Shadow", L"LastCat", L"Purring", L"Meows, purrs and soft movement sounds", L"purr"},
        {L"dog", L"Dogs", L"Biscuit", L"LastDog", L"Wagging happily", L"Barks, excited huffs and soft movement sounds", L"play bow"},
        {L"fox", L"Foxes", L"Ember", L"LastFox", L"Nuzzling", L"Yips, soft chuckles and rustling paws", L"cheek nuzzle"},
        {L"rabbit", L"Rabbits", L"Clover", L"LastRabbit", L"Nudging your hand", L"Tiny sniffs, thumps and rustling paws", L"forehead nudge"},
        {L"red panda", L"Red pandas", L"Jun", L"LastRedPanda", L"Giving you a hug", L"Whistles, soft trills and rustling paws", L"branch hug"},
        {L"raccoon", L"Raccoons", L"Bandit", L"LastRaccoon", L"Washing little paws", L"Chitters, paw pats and soft footsteps", L"paw wash"},
        {L"otter", L"Otters", L"Brook", L"LastOtter", L"Cuddling little paws", L"Whistles, quiet peeps and soft footsteps", L"paw cuddle"},
        {L"ferret", L"Ferrets", L"Noodle", L"LastFerret", L"Rubbing your hand", L"Playful dooks, snuffles and rustling paws", L"forehead rub"},
        {L"squirrel", L"Squirrels", L"Hazel", L"LastSquirrel", L"Stashing a snack", L"Chitters, chirps and light footsteps", L"snack stash"},
        {L"skunk", L"Skunks", L"Stripe", L"LastSkunk", L"Leaning in", L"Sniffs, rustles and little paw taps", L"nose lean"},
        {L"hamster", L"Hamsters", L"Nibbles", L"LastHamster", L"Nibbling happily", L"Peeps, soft trills and quick footsteps", L"cheek rub"},
        {L"guinea pig", L"Guinea pigs", L"Crumble", L"LastGuineaPig", L"Asking for scritches", L"Whistles, trills and tiny patters", L"chin scritch"},
        {L"wolf", L"Wolves", L"Timber", L"LastWolf", L"Greeting the pack", L"Howls, low huffs and footsteps", L"pack greeting"},
        {L"bear", L"Bears", L"Honey", L"LastBear", L"Giving a bear hug", L"Low grunts, soft trills and heavy steps", L"bear hug"},
    };
    static_assert(std::size(info) == std::size(families));
    return info[size_t(family) < std::size(info) ? size_t(family) : 0];
}
} // namespace win
