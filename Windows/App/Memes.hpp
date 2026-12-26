#pragma once
#include "Base.hpp"

namespace win {
// The keys belong to the profile. The gesture IDs and sample frames belong
// to the shared engine. These choices never enter the random greeting list.
struct Costume {
    const wchar_t *key, *title, *action;
    int kind;
    bool dog;
    double heading, moment;
    uint32_t coat;

    bool high() const { return kind == SCFlourishGnarp || kind == SCFlourishGeeble; }
    double room() const { return high() ? .79 : .87; }
};
inline constexpr Costume costumes[] = {
    {L"gnarp", L"Gnarp Gnarp", L"Alien chirp", SCFlourishGnarp, false, -.26, .37, 0x88ed59},
    {L"keyboard", L"Keyboard Cat", L"Piano solo", SCFlourishKeys, false, -.12, .352, 0xff9e46},
    {L"banana", L"Banana Cat", L"Big tears", SCFlourishBanana, false, -.36, .412, 0xfff5de},
    {L"toast", L"Bread Cat", L"Toaster pop", SCFlourishToast, false, -.12, .512, 0xdca375},
    {L"geeble", L"Geeble", L"Space paddle", SCFlourishGeeble, true, -.57, .49, 0x6be397},
    {L"wow", L"Doge", L"Much wow", SCFlourishWow, true, -.12, .455, 0xe9943e},
    {L"fetch", L"No Take, Only Throw", L"Keep away", SCFlourishFetch, true, -.26, .465, 0xe6ab69},
    {L"snoop", L"Long Nose", L"Let me do it", SCFlourishSnoop, true, -1.04, .54, 0xffefd4},
};
inline const Costume *costume(int kind) {
    for (const auto &c : costumes)
        if (c.kind == kind)
            return &c;
    return nullptr;
}
inline const Costume *costume(int kind, bool dog) {
    const auto *c = costume(kind);
    return c && c->dog == dog ? c : nullptr;
}
inline const Costume *costume(const wstring &key) {
    for (const auto &c : costumes)
        if (key == c.key)
            return &c;
    return nullptr;
}
} // namespace win
