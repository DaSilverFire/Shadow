#pragma once
// What there is to hear of a pet. A meow is inside the .exe, and a cat's purr comes with his own
// movements, at their pace. The dogs have a bark and an excited huff instead, which are worked out
// here as in PuppyVoice.swift. Nothing is loaded or opened before the first sound.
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
    void match(const CatRef &, double speed);
    /// After every step of an engine. Says what it has to say, lets one hear what he does, and lets a
    /// purr fade as soon as he stops. While he is still saying something there is nothing new.
    void react(const SCOutput &, const SCCompanion *, bool allowed, double volume = .84);
    void quiet();

    static Sound puppy(bool bark, const wstring &name, double speed);
    static Sound wild(int cue, const wstring &name, double speed);
    static Sound purr(const Cat &, double speed);
    static Sound wave(const Resource &);
    /// The next samples of a sound that has got as far as `at`. While it fades, `left` goes down
    /// from 1 to nothing. False when there is nothing more to come.
    static bool next(const Sound &, size_t &at, double volume, bool fading, double &left, int16_t *out, size_t count);

  private:
    void say(int cue, double volume);
    std::shared_ptr<const Sound> loud, soft; // a meow and a purr, or a bark and a huff
    CatRef pet;
    const SCCompanion *purring = nullptr;
    double speed = 1;
    std::map<const SCCompanion *, Hearing> hearing; // what each of them does
};
} // namespace win
