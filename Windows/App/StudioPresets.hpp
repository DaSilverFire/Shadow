#pragma once
#include "Prefs.hpp"

namespace win {
struct StudioOutfit {
    const wchar_t *name;
    Hat hat;
    Clothes clothes;
    Back back;
    uint32_t top, cloth, accent;
    SavedLook look(const Prefs &p) const {
        auto f = p.profile().finish;
        f.wearMeme(nullptr);
        f.wear = Wear::none;
        f.hat = hat;
        f.hatDye = top;
        f.clothes = clothes;
        f.clothDye = cloth;
        f.back = back;
        f.backDye.reset();
        f.glasses = clothes == Clothes::argyle ? Eyewear::scholar : Eyewear::none;
        f.glassDye.reset();
        return {name, p.base(p.cat), f, accent};
    }
};
inline constexpr StudioOutfit studioOutfits[]{
    {L"Jam jar", Hat::berry, Clothes::check, Back::none, 0xd93a4c, 0xcb4752, 0xffdfad},
    {L"Cloud nine", Hat::halo, Clothes::knit, Back::angel, 0xf7b740, 0x7caad4, 0xb7e9ff},
    {L"Moss trail", Hat::trail, Clothes::explorer, Back::pack, 0x956443, 0x377760, 0xbdefae},
    {L"Moonbeam", Hat::wizard, Clothes::stars, Back::bear, 0x6654b9, 0x352f80, 0xe1ccff},
    {L"Duck pond", Hat::duck, Clothes::rain, Back::none, 0xffc742, 0x308b98, 0xffd96b},
    {L"Good sport", Hat::cap, Clothes::varsity, Back::none, 0x267287, 0xc24e39, 0x8ee6ea},
    {L"Honeycomb", Hat::daisy, Clothes::bee, Back::bee, 0xfff6d3, 0xffb635, 0xffdc76},
    {L"Rose café", Hat::beret, Clothes::cafe, Back::bouquet, 0xbf536a, 0x672a41, 0xf3adbe},
    {L"Deep space", Hat::planet, Clothes::comet, Back::rocket, 0x76d4ef, 0x214d98, 0x7edbff},
    {L"Bookshop", Hat::sprout, Clothes::argyle, Back::none, 0xa7d460, 0x9c6343, 0xd4f597},
    {L"Captain", Hat::sailor, Clothes::sailor, Back::none, 0xf3efd9, 0x365794, 0xffc477},
    {L"First snow", Hat::beanie, Clothes::quilt, Back::snow, 0xbe4241, 0x457bab, 0xa3dffa},
};

struct StudioPalette {
    const wchar_t *name;
    TipShape shape;
    uint32_t inside, stroke, outside;
    TipClick click;
    DotStyle sample(DotStyle prior) const {
        prior.inner = inside;
        prior.outline = stroke;
        prior.outer = outside;
        prior.decor.shape = shape;
        prior.decor.click = click;
        return prior;
    }
};
inline constexpr StudioPalette studioPalettes[]{
    {L"Toffee", TipShape::Paw, 0xffbb60, 0x492137, 0xfff6d6, TipClick::Ripple},
    {L"Moonstone", TipShape::Spark, 0xb49dff, 0x231a52, 0xd7f6ff, TipClick::Spark},
    {L"Berry", TipShape::Heart, 0xff5583, 0x591536, 0xffe5eb, TipClick::Hearts},
    {L"Clover", TipShape::Bloom, 0x80e6a1, 0x173822, 0xfffedd, TipClick::Ripple},
    {L"Glacier", TipShape::Diamond, 0x7ed8ff, 0x182846, 0xf7fcff, TipClick::Spark},
    {L"Coffee", TipShape::Dot, 0xffefcd, 0x3b2020, 0xe69055, TipClick::Off},
};
} // namespace win
