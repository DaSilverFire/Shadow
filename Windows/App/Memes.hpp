#pragma once
#include "Base.hpp"

namespace win {
// The keys belong to the profile. The gesture IDs and sample frames belong
// to the shared engine. These choices never enter the random greeting list.
struct Costume {
    const wchar_t *key, *title, *action;
    int kind;
    SCSpecies family;
    double heading, moment;
    uint32_t coat;

    bool high() const { return kind == SCFlourishGnarp || kind == SCFlourishGeeble; }
    double room() const {
        return high() || kind == SCFlourishHuh || kind == SCFlourishBonk || kind == SCFlourishMagic || kind == SCFlourishStack ||
               kind == SCFlourishSushi || kind == SCFlourishBee || kind == SCFlourishLantern || kind == SCFlourishSleuth ? .78 : .857;
    }
};
inline constexpr Costume costumes[] = {
    {L"gnarp", L"Gnarp Gnarp", L"Alien chirp", SCFlourishGnarp, SCSpeciesCat, -.26, .37, 0x88ed59},
    {L"keyboard", L"Keyboard Cat", L"Piano solo", SCFlourishKeys, SCSpeciesCat, -.12, .352, 0xff9e46},
    {L"banana", L"Banana Cat", L"Big tears", SCFlourishBanana, SCSpeciesCat, -.36, .412, 0xfff5de},
    {L"toast", L"Bread Cat", L"Toaster pop", SCFlourishToast, SCSpeciesCat, -.12, .512, 0xdca375},
    {L"geeble", L"Geeble", L"Space paddle", SCFlourishGeeble, SCSpeciesDog, -.57, .49, 0x6be397},
    {L"wow", L"Doge", L"Much wow", SCFlourishWow, SCSpeciesDog, -.12, .455, 0xe9943e},
    {L"fetch", L"No Take, Only Throw", L"Keep away", SCFlourishFetch, SCSpeciesDog, -.26, .465, 0xe6ab69},
    {L"snoop", L"Long Nose", L"Let me do it", SCFlourishSnoop, SCSpeciesDog, -1.04, .54, 0xffefd4},
    {L"bongo", L"Bongo Beat", L"Drum solo", SCFlourishBongo, SCSpeciesCat, -.225, .455, 0xeda35a},
    {L"huh", L"Huh?", L"Double take", SCFlourishHuh, SCSpeciesCat, -.082, .524, 0xf9efda},
    {L"fine", L"This Is Fine", L"Tea break", SCFlourishSip, SCSpeciesDog, -.274, .563, 0xdf9156},
    {L"bonk", L"Bonk", L"Squeaky bop", SCFlourishBonk, SCSpeciesDog, -.426, .542, 0xeeb453},
    {L"sing", L"Fox Says", L"Mic check", SCFlourishSong, SCSpeciesFox, -.341, .522, 0xf48540},
    {L"dive", L"Snow Dive", L"Face first", SCFlourishDive, SCSpeciesFox, -.706, .482, 0xe5ecff},
    {L"phone", L"Phone Thief", L"Sneaky selfie", SCFlourishPhone, SCSpeciesFox, -.198, .602, 0xd59775},
    {L"leaves", L"Leaf Mode", L"Hide and seek", SCFlourishLeaves, SCSpeciesFox, -.423, .583, 0xef8742},
    {L"pancake", L"Pancake Bun", L"Butter flip", SCFlourishStack, SCSpeciesRabbit, -.314, .47, 0xf5e5c3},
    {L"tax", L"Carrot Tax", L"Three bites", SCFlourishCarrot, SCSpeciesRabbit, -.55, .42, 0xf5f3ed},
    {L"magic", L"Hat Trick", L"Ta-da!", SCFlourishMagic, SCSpeciesRabbit, -.306, .534, 0x985b95},
    {L"moon", L"Moon Bunny", L"Mochi bounce", SCFlourishMoon, SCSpeciesRabbit, -.432, .504, 0xaeccf4},
    {L"buffet", L"Bamboo Buffet", L"Snap and chew", SCFlourishBamboo, SCSpeciesRedPanda, -.38, .462, 0},
    {L"fierce", L"Very Fierce", L"Bee surprise", SCFlourishBee, SCSpeciesRedPanda, -.201, .482, 0},
    {L"sushi", L"On a Roll", L"Sushi balance", SCFlourishSushi, SCSpeciesRedPanda, -.294, .416, 0},
    {L"lantern", L"Lantern Walk", L"Firefly dance", SCFlourishLantern, SCSpeciesRedPanda, -.426, .537, 0},
    {L"bin", L"Trash Panda", L"Peekaboo", SCFlourishBin, SCSpeciesRaccoon, -.265, .573, 0},
    {L"heist", L"Snack Bandit", L"Cookie catch", SCFlourishCookie, SCSpeciesRaccoon, -.31, .532, 0},
    {L"suds", L"Wash Day", L"Bubble bath", SCFlourishSplash, SCSpeciesRaccoon, -.342, .485, 0},
    {L"sleuth", L"Night Shift", L"Clue hunt", SCFlourishSleuth, SCSpeciesRaccoon, -.26, .585, 0},
    {L"cheer", L"Clap Club", L"Happy Claps", SCFlourishCheer, SCSpeciesCat, -.10, .34, 0},
    {L"solo", L"Lead Singer", L"Power Howl", SCFlourishSolo, SCSpeciesDog, -.524, .42, 0},
    {L"diver", L"Pearl Diver", L"Pebble Toss", SCFlourishDiver, SCSpeciesOtter, -.08, .37, 0},
    {L"spa", L"Spa Otter", L"Spa Day", SCFlourishSpa, SCSpeciesOtter, -.15, .64, 0},
    {L"disco", L"Disco Dook", L"War Dance", SCFlourishDisco, SCSpeciesFerret, -.50, .44, 0},
    {L"twist", L"Pretzel Twist", L"Pretzel Mode", SCFlourishTwist, SCSpeciesFerret, 1.15, .51, 0},
    {L"scholar", L"Physics Club", L"Gravity Check", SCFlourishScholar, SCSpeciesCat, -0.21, .5, 0},
    {L"ranger", L"Camp Counselor", L"Scratch Spot", SCFlourishRanger, SCSpeciesDog, 0.79, .5, 0},
    {L"ember", L"Campfire Curl", L"Brush Blanket", SCFlourishEmber, SCSpeciesFox, 1.04, .5, 0},
    {L"daisy", L"Daisy Dream", L"Bunny Flop", SCFlourishDaisy, SCSpeciesRabbit, -0.62, .5, 0},
    {L"wire", L"Big Top", L"Tightrope", SCFlourishWire, SCSpeciesRedPanda, -0.17, .5, 0},
    {L"trick", L"Card Trick", L"Sleight of Paw", SCFlourishTrick, SCSpeciesRaccoon, -0.2, .5, 0},
    {L"float", L"Lazy River", L"Back Float", SCFlourishFloat, SCSpeciesOtter, -0.82, .5, 0},
    {L"tropics", L"Island Time", L"Limbo", SCFlourishTropics, SCSpeciesFerret, -0.88, .5, 0},
    {L"forage", L"Nut Collector", L"Acorn Count", SCFlourishForage, SCSpeciesSquirrel, -0.78, .5, 0},
    {L"relay", L"Autumn Relay", L"Flag Tail", SCFlourishRelay, SCSpeciesSquirrel, -0.93, .5, 0},
    {L"marshal", L"Trail Patrol", L"Warning Stomp", SCFlourishMarshal, SCSpeciesSkunk, 0.73, .5, 0},
    {L"rose", L"Rose Parade", L"Plume Parade", SCFlourishRose, SCSpeciesSkunk, 0.84, .5, 0},
    {L"picnic", L"Sunflower Café", L"Pocket Picnic", SCFlourishPicnic, SCSpeciesHamster, -0.14, .5, 0},
    {L"dash", L"Fast Lane", L"Wheel Sprint", SCFlourishDash, SCSpeciesHamster, 0.7, .5, 0},
    {L"cinema", L"Movie Night", L"Popcorn", SCFlourishCinema, SCSpeciesGuineaPig, -0.4, .5, 0},
    {L"parade", L"Brass Band", L"Wheek Parade", SCFlourishParade, SCSpeciesGuineaPig, 0.52, .5, 0},
    {L"midnight", L"Lunar Eclipse", L"Moon Call", SCFlourishMidnight, SCSpeciesWolf, -0.76, .5, 0},
    {L"wayfinder", L"Northbound", L"Trail Scout", SCFlourishWayfinder, SCSpeciesWolf, -0.94, .5, 0},
    {L"beekeeper", L"Honey Harvest", L"Honey Dip", SCFlourishBeekeeper, SCSpeciesBear, 0.17, .5, 0},
    {L"snug", L"Cozy Cabin", L"Big Hug", SCFlourishSnug, SCSpeciesBear, -0.19, .5, 0},
};
inline const Costume *costume(int kind) {
    for (const auto &c : costumes)
        if (c.kind == kind)
            return &c;
    return nullptr;
}
inline const Costume *costume(int kind, SCSpecies family) {
    const auto *c = costume(kind);
    return c && c->family == family ? c : nullptr;
}
inline const Costume *costume(const wstring &key) {
    for (const auto &c : costumes)
        if (key == c.key)
            return &c;
    return nullptr;
}

// The C API owns piece availability and completion rules. Store the source
// for every slot, since jackets from different sets can share a cut.
using SetSelection = std::array<int32_t, SCSetNeck + 1>;
struct PieceSlot {
    const char *key;
    const wchar_t *title, *preference;
    double yaw;
};
inline constexpr PieceSlot pieceSlots[] = {
    {"head", L"Head", L"SetHead", -.28}, {"detail", L"Detail", L"SetDetail", .74},
    {"back", L"Back", L"SetBack", -2.19}, {"clothes", L"Clothes", L"SetClothes", -.81},
    {"neck", L"Neck", L"SetNeck", -.41},
};
static_assert(std::size(pieceSlots) == SCSetNeck + 1);
inline SetSelection selection(SCSetParts p) { return {p.head, p.detail, p.back, p.clothes, p.neck}; }
inline SCSetParts parts(const SetSelection &s) {
    return {s[SCSetHead], s[SCSetDetail], s[SCSetBack], s[SCSetClothes], s[SCSetNeck]};
}
} // namespace win
