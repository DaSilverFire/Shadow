#pragma once
// Preferences live under HKCU\Software\ShadowCat\Companion. Downloaded
// bodies and imported mesh files are kept separately in LocalAppData.
#include <set>
#include "Dot.hpp"
#include "SavedPalette.hpp"
#include "LivingSetup.hpp"
#include "Letters.hpp"
#include "SizeGuide.hpp"
#include "EdgePlay.hpp"
#include "Sight.hpp"
#include "Pets.hpp"
#include "PlayRecords.hpp"
#include "StudioLife.hpp"
#include "PetMesh.hpp"
#include "Drawing.hpp"
#include "GameRhythm.hpp"

namespace win {
/// How one moves, and how long he waits.
struct Motion {
    double speed = 1, sensitivity = 1;
    double sit = 15, sleep = 60; // seconds, and both begin with the last movement
    bool operator==(const Motion &) const = default;

    /// He needs a moment in between to lower his head.
    static double soonest(double sit) { return std::ceil(std::clamp(sit, 1., 60.) / 5) * 5 + 5; }
    static constexpr double latest = 300;
    Motion safe() const;
};
constexpr Motion mellow{.8, .7, 8, 35}, curious{1.05, 1.2, 15, 60}, playful{1.3, 1.55, 25, 100};

/// What has been made of a pet. Whatever hasn't is as he came, and he moves like all the others.
struct Profile {
    wstring nickname;
    Finish finish;
    std::optional<SCSpecies> movement;
    std::optional<ModelFit> fit;
    Greeting favorite = Greeting::Surprise;
    Finish::Dye page;             // what his pages are painted in
    Animations animations;
    std::optional<Motion> motion; // once he has a personality of his own
    vector<uint8_t> face;         // the picture of him in his colours, a PNG
    /// Only for a pet somebody has made: whose body he has, by the name of that one's file, and since
    /// when there is him, in seconds.
    wstring base;
    uint64_t made = 0;
    static constexpr size_t longest = letters::nameLimit;

    bool isMade() const { return !base.empty(); }
    Finish::Dye pageDye() const {
        if (!page)
            if (const auto *d = finish.design(base))
                return d->info.accent;
        return page;
    }
    /// The picture only follows from the rest.
    bool operator==(const Profile &o) const {
        return nickname == o.nickname && movement == o.movement && fit == o.fit && finish == o.finish && page == o.page && favorite == o.favorite && motion == o.motion && base == o.base && made == o.made && sameActions(animations, o.animations);
    }
    Profile clean(const wstring &id) const;
};

struct Prefs {
    // Empty selects the app's own LocalAppData folder. Tests can supply a
    // disposable library without redirecting the user's home directory.
    wstring modelDirectory;
    double size = sc_defaults().size;
    Motion shared; // of all who have none of their own
    bool enabled = true, cursorOnly = true, pinned = false;
    bool sound = false;
    double effectsVolume = .84;
    PlayRecords playRecords;
    Routines routines;
    Lookbook lookbook;
    int playScene = 0;
    bool independentPlay = true, playInverted = false;
    bool tricks = true, typing = true, music = true, power = true, gestures = true;
    bool told = false; // where he is once the window is closed
    GameSight sight;
    FollowList followed;
    DrawingTools drawing;
    RhythmGames rhythm;
    void follow(const wstring &identity, const wstring &title) {
        if (Program::validId(identity))
            followed.try_emplace(identity, FollowRule{title.empty() ? identity : title});
    }
    EdgeHabits edges;
    SavedPalette swatches;
    LivingSetup living;
    DotStyle dot;      // the same with every pet
    PointerTheme pointerTheme;
    DotStyle desktopPointer() const { return pointerTheme.enabled ? pointerTheme.style() : dot; }
    /// Who it is, by the name of his file. That stays the same, whatever he is called. One that
    /// somebody has made has a name of his own instead, which nobody sees.
    wstring cat = L"Shadow";
    std::array<wstring, std::size(families)> lastPet{L"Shadow", L"Biscuit", L"Ember", L"Clover", L"Jun", L"Bandit", L"Brook", L"Noodle",
                                                L"Hazel", L"Stripe", L"Nibbles", L"Crumble", L"Timber", L"Honey"};
    std::set<wstring> favoritePets;
    wstring restoreID;
    bool available(const wstring &id) const;
    wstring libraryReason(const wstring &name) const;
    bool protects(const wstring &name) const { return !libraryReason(name).empty(); }
    void useInstalled(const wstring &name);
    std::map<wstring, Profile> pets;
    /// Programs he leaves the pointer to: the .exe in small letters, and what it is called.
    std::map<wstring, wstring> excluded;

    /// 0 beside the arrow, 1 pinned to the pointer, 2 on a short lead.
    int mode() const { return cursorOnly ? (pinned ? 1 : 2) : 0; }
    int cursorChoice() const { return pointerTheme.enabled ? 3 : mode(); }
    void cursorChoice(int m) {
        pointerTheme.enabled = m == 3;
        if (!pointerTheme.enabled)
            mode(m);
    }
    void mode(int m) {
        cursorOnly = m != 0;
        if (m)
            pinned = m == 1;
    }
    const Profile &profile(const wstring &id) const;
    const Profile &profile() const { return profile(cat); }
    void keep(const wstring &id, const Profile &);
    /// Whose body it is, and the file he comes out of.
    const wstring &base(const wstring &id) const;
    const CatFile *file(const wstring &id) const { return CatFile::named(base(id)); }
    const CatFile *file() const { return file(cat); }
    /// The pets that have been made here, the oldest first.
    vector<wstring> made() const;
    /// Everyone of one kind: those who came along, and then those who were made.
    vector<wstring> everyone(SCSpecies family) const;
    /// For another one of them.
    static wstring newId();
    wstring newName() const;
    /// Only one that was made can go. The one he was made from takes over.
    void remove(const wstring &id);
    SCSpecies family() const { const auto *f = file(); return f ? f->family : SCSpeciesCat; }
    SCSpecies movement() const { return profile().movement.value_or(family()); }
    bool isDog() const { return canine(movement()); }
    wstring called(const wstring &id) const;
    wstring called() const { return called(cat); }
    /// His name and his breed, or whose name it was.
    wstring label(const wstring &id) const;
    void choose(const wstring &id);
    /// The last one there was of this kind, or the first.
    void chooseKind(SCSpecies family);

    /// The way he moves now, and another one, for him alone if he has one of his own.
    Motion motion() const { return profile().motion.value_or(shared).safe(); }
    void motion(const Motion &);
    SCOptions options() const {
        const Motion m = motion();
        return sc_sanitize({size, m.speed, m.sensitivity, m.sit});
    }
    void resetMotion();

    static Prefs load();
    void save() const;
};
} // namespace win
