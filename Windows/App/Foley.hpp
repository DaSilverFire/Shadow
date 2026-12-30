#pragma once
// Offline effect takes and the timing of the actions that produced them.
#include "Base.hpp"
#include "ShadowCore.h"

namespace win {
// Peak and RMS limits match PetAudio.swift. Normalize the cached PCM once,
// before the independent effects gain and the system's playback volume.
inline void balance(vector<int16_t> &samples, bool soft) {
    double peak = 0, energy = 0;
    for (double x : samples) {
        peak = std::max(peak, std::abs(x));
        energy += x * x;
    }
    if (!peak) return;
    const double rms = std::sqrt(energy / samples.size());
    const double gain = std::min({(soft ? 9200. : 12800.) / peak, (soft ? 1960. : 2530.) / rms, soft ? 3.8 : 5.});
    for (auto &x : samples) x = int16_t(std::lround(x * gain));
}

enum class Noise {
    None = SCFXNone,
    Paw = SCFXPaw,
    Paws = SCFXPaws,
    Roll = SCFXRoll,
    Spin = SCFXSpin,
    Land = SCFXLand,
    Pop = SCFXPop,
    Nibble = SCFXNibble,
    Boop = SCFXBoop,
    Leap = SCFXLeap,
    Stretch = SCFXStretch,
    HighPing = SCFXHighPing,
    LowPing = SCFXLowPing,
    Tonic = SCFXTonic,
    Third = SCFXThird,
    Fifth = SCFXFifth,
    Sixth = SCFXSixth,
    Chord = SCFXChord,
    Sniff = SCFXSniff,
    DrumL = SCFXDrumL,
    DrumR = SCFXDrumR,
    Flam = SCFXFlam,
    Question = SCFXQuestion,
    Clink = SCFXClink,
    Squeak = SCFXSqueak,
    YipUp = SCFXYipUp,
    YipDown = SCFXYipDown,
    Snow = SCFXSnow,
    Shutter = SCFXShutter,
    Leaves = SCFXLeaves,
    Flip = SCFXFlip,
    Crunch = SCFXCrunch,
    Chime = SCFXChime,
    Dough = SCFXDough,
    Buzz = SCFXBuzz,
    Tin = SCFXTin,
    Bubble = SCFXBubble,
    Rustle = SCFXRustle,
    Twinkle = SCFXTwinkle,
    Clap = SCFXClap,
    Count = SCFXCount,
};

/// What he can be heard doing. It follows what he really touches and how far he has got, so that a
/// fall that is broken off is never heard to land, and a long scroll makes one rustle.
class Hearing {
    int last = -1;
    double phase = 0;
    bool burst = false;
    int gesture = 0;
    double at = 0;
    SCTrickSound trick{};

  public:
    /// After every step of his engine.
    Noise listen(const SCOutput &, const SCCompanion *, bool audible);
    Noise next(const SCOutput &, bool popped);
    Noise accent(int kind, double progress);
};

class Foley {
  public:
    static constexpr int rate = SCSoundRate;
    static Resource bank();
    static vector<int16_t> made(Noise); // procedural fallback
    static vector<int16_t> sample(Noise, int take, Resource);
    static bool play(Noise, double volume, bool preview = false, double trim = 1, const wstring &owner = {});
    static void level(double);
    static void quiet(bool previewOnly = false);
};
} // namespace win
