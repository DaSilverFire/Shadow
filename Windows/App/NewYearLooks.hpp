#pragma once
#include "Finish.hpp"

namespace win {
// These are ordinary items and dyes. A saved pet never depends on the
// date, and each item stays editable after applying a preset.
struct NewYearLook {
    OutfitSet pieces;
    Finish::Dye hat, cloth, glasses, back;
    Wear wear = Wear::none;
    uint32_t fabric = Finish::red;
    Charm charm = Charm::disc;

    Finish outfit() const {
        Finish f = pieces.outfit();
        f.hatDye = hat;
        f.clothDye = cloth;
        f.glassDye = glasses;
        f.backDye = back;
        f.wear = wear;
        f.fabric = fabric;
        f.charm = charm;
        return f;
    }
};

inline constexpr NewYearLook newYearLooks[] = {
    {{L"Confetti", Hat::party, Clothes::stars, Eyewear::star, Back::gift},
     0x26cec8, 0xca367c, 0xffd04a, 0x754bd6},
    {{L"Midnight", Hat::top, Clothes::tux, Eyewear::monocle, Back::windup},
     0x453574, 0x253056, 0xffd172, 0xf6ae44, Wear::bow, 0xffc44b},
    {{L"Skyrocket", Hat::planet, Clothes::comet, Eyewear::none, Back::rocket},
     0x577cff, 0x182f61, {}, 0x34c6da},
    {{L"Encore", Hat::propeller, Clothes::spectrum, Eyewear::remix, Back::stereo},
     0xff922b, 0x3d2474, 0xff508a, 0x2fbfaf},
    {{L"Jubilee", Hat::crown, Clothes::tinsel, Eyewear::none, Back::angel},
     0xffc447, 0x127664, {}, 0xfff0ca, Wear::collar, 0xb92650, Charm::bell},
    {{L"First light", Hat::ribbon, Clothes::meadow, Eyewear::none, Back::bouquet},
     0xff6a60, 0x278a85, {}, 0xffb55a},
};

// The original New Year shelf stays available even on older designs.
// Gala introduces the new physical pieces and their stock colors.
inline constexpr NewYearLook galaLooks[] = {
    {{L"Ball drop", Hat::fireworks, Clothes::gala, Eyewear::year, Back::none}, {}, {}, {}, {}},
    {{L"Night sky", Hat::sparkler, Clothes::comet, Eyewear::none, Back::confetti}, {}, 0x202b63, {}, {}},
    {{L"Liftoff", Hat::none, Clothes::spectrum, Eyewear::year, Back::firework}, {}, 0x372663, 0x42e4de, {}},
    {{L"Last chime", Hat::top, Clothes::gala, Eyewear::none, Back::none},
     0x453574, {}, {}, {}, Wear::collar, 0x7d284d, Charm::clock},
    {{L"Rose gold", Hat::fireworks, Clothes::gala, Eyewear::none, Back::confetti},
     0xff9284, 0xf78576, {}, 0xb43470},
    {{L"Finale", Hat::sparkler, Clothes::none, Eyewear::year, Back::firework},
     0x324960, {}, {}, 0x18a897, Wear::collar, 0x124d61, Charm::clock},
};

// A matching outfit wins, including when an old design is reopened in January.
inline int outfitPage(const Finish &f, int month, int day) {
    for (const auto &set : freshSets)
        if (f.in(set.outfit()) == f)
            return 0;
    for (int i = 0; i < int(std::size(racks::christmas)); ++i)
        if (f.in(Finish::christmas(ChristmasLook(i))) == f)
            return 1;
    for (const auto &set : newYearLooks)
        if (f.in(set.outfit()) == f)
            return 2;
    for (const auto &set : galaLooks)
        if (f.in(set.outfit()) == f)
            return 3;
    return (month == 12 && day >= 26) || (month == 1 && day <= 7) ? 3 : 0;
}
} // namespace win
