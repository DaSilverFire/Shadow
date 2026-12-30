#pragma once
#include "Foley.hpp"
#include "SoundFormat.hpp"

namespace win::sounds {
// Keys are local to this app. A voice always includes its movement family.
// Neither the display name nor the body used to make a design is its ID.
struct Cue {
    int id = 0;
    static Cue voice(SCSpecies, int cue);
    static Cue effect(Noise n);
    bool valid() const;
    bool isVoice() const { return id >= SCFXCount; }
    int call() const;
    Noise noise() const { return valid() && !isVoice() ? Noise(id) : Noise::None; }
    bool operator==(const Cue &) const = default;
};
struct Row {
    Cue key;
    const wchar_t *title;
    int group;
};
vector<Row> choices(SCSpecies);
struct Setting {
    int percent = 100;
    std::string clip; // digest of an immutable private WAVE, never a user path
    wstring name;
    bool operator==(const Setting &) const = default;
};
using Audio = std::shared_ptr<const Samples>;
struct Playback {
    double gain = 1;
    Audio custom;
};
class Library {
  public:
    explicit Library(wstring directory);
    static Library &here();
    bool readable() const { return loaded; }
    bool has(const wstring &owner, Cue cue) const;
    Setting resolved(const wstring &owner, Cue cue) const;
    Playback playback(const wstring &owner, Cue cue, bool showWaveform = false);
    void volume(const wstring &owner, Cue cue, int percent);
    void replace(const wstring &owner, Cue cue, const Samples &, const wstring &leaf);
    void original(const wstring &owner, Cue cue);
    void reset(const wstring &owner, Cue cue);
    uint64_t revision() const { return changes.load(); }
  private:
    using Key = std::pair<wstring, int>;
    using Catalog = std::map<Key, Setting>;
    wstring directory;
    Catalog catalog;
    bool loaded = false;
    std::string snapshot;
    // A desktop worker may resolve a cue while Settings commits a row.
    // Playback retains the immutable samples until its last buffer drains.
    mutable std::recursive_mutex lock;
    std::atomic<uint64_t> changes{0};
    struct Cached { Audio audio; uint64_t access; };
    uint64_t use = 0;
    std::map<std::string, Cached> cache;
    void edit(const wstring &, Cue, const Setting *);
    bool used(const std::string &) const;
};
} // namespace win::sounds
