#pragma once
// The little sounds of what he does: his paws on the floor, a roll, a tumble and how it ends, the
// balloon, a bite. They are worked out here, and only once somebody wants to hear them. The
// counterpart of AnimationSounds.swift.
#include "Base.hpp"
#include "ShadowCore.h"

namespace win {
enum class Noise { None, Paw, Paws, Roll, Spin, Land, Pop, Nibble, Boop, Leap, Stretch };

/// What he can be heard doing. It follows what he really touches and how far he has got, so that a
/// fall that is broken off is never heard to land, and a long scroll makes one rustle.
class Hearing {
    int last = -1;
    double phase = 0;
    bool burst = false;

  public:
    /// After every step of his engine.
    Noise next(const SCOutput &, bool popped);
};

class Foley {
  public:
    static constexpr int rate = 24000; // samples in a second, of 16 bits
    static vector<int16_t> made(Noise);
    /// Along with whatever else there is to hear. The same one never twice at a time.
    static void play(Noise, double volume);
    static void quiet();
};
} // namespace win
