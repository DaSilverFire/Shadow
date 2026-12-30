#pragma once
// Keep one call and one softer voice for the current actor and speed.
// The model and the original procedural voices are still available if a
// requested bank entry is absent or damaged.
#include "Foley.hpp"
#include "Pets.hpp"

namespace win {
class Voice {
  public:
    /// Samples of 16 bits, one after the other.
    struct Sound {
        int rate = 24000, channels = 1;
        vector<int16_t> samples;
    };
    /// Whose it is from now on, and how fast he moves, as a voice goes along with his mouth.
    void match(const CatRef &, double speed, const wstring &design = {});
    /// After every step of an engine. Says what it has to say, lets one hear what he does, and lets a
    /// purr fade as soon as he stops. While he is still saying something there is nothing new.
    void react(const SCOutput &, const SCCompanion *, bool allowed, double volume = .84, double trim = 1);
    void quiet();
    void level(double);
    static Sound sample(const Cat &, int cue, double speed, Resource);
    static int cueFor(SCSpecies, bool call);
    static bool preview(const std::shared_ptr<const Sound> &, double level);
    static void previewLevel(double);
    static bool previewing();
    static void stopPreview();

    static Sound puppy(bool bark, const wstring &name, double speed);
    static Sound wild(int cue, const wstring &name, double speed);
    static Sound purr(const Cat &, double speed);
    static Sound wave(const Resource &);
    /// The next samples of a sound that has got as far as `at`. While it fades, `left` goes down
    /// from 1 to nothing. False when there is nothing more to come.
    static bool next(const Sound &, size_t &at, double volume, bool fading, double &left, int16_t *out,
                     size_t count, double target = -1);

  private:
    void say(int cue, double volume, double trim);
    std::shared_ptr<const Sound> loud, soft; // a meow and a purr, or a bark and a huff
    CatRef pet;
    wstring owner;
    const SCCompanion *purring = nullptr;
    double speed = 1;
    std::map<const SCCompanion *, Hearing> hearing; // what each of them does
};
} // namespace win
