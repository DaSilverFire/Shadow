#pragma once
#include "SoundLibrary.hpp"

namespace win {
// This is the same queue used by the waveOut thread and the silent tests.
// Samples are balanced once. Volume changes affect only the mix, including
// sounds already in progress.
class EffectMixer {
  public:
    static constexpr size_t capacity = 6;
    static constexpr size_t cacheLimit = 18;
    static constexpr size_t frames = Foley::rate / 100;
    struct Block {
        struct Start {
            Noise effect;
            int take;
        };
        std::array<Start, capacity> starts{};
        size_t count = 0;
        bool audible = false;
    };

    static double gap(Noise);
    // Returns the reserved take, or -1 when the cue was not accepted.
    int trigger(Noise, double volume, bool preview, double trim, double now, Resource bank,
                sounds::Audio replacement = {});
    Block mix(int16_t *output);
    // Only a successful device write commits the first block of a take.
    void submitted(const Block &);
    void quiet(bool previewOnly);
    void level(double volume);
    void discard();
    size_t active() const { return count; }
    size_t cached() const { return buffers; }

  private:
    struct Clip {
        Noise effect = Noise::None;
        int take = 0;
        uint64_t used = 0;
        vector<int16_t> samples;
        sounds::Audio replacement;
    };
    struct Playing {
        size_t clip;
        size_t position;
        double trim, gain, target, remaining;
        bool preview, fading;
    };
    static constexpr double never = -1.e9;
    std::array<Clip, cacheLimit> clips{};
    std::array<int, int(Noise::Count)> next{};
    std::array<Playing, capacity> playing{};
    size_t count = 0, buffers = 0;
    uint64_t serial = 0;
    double last[2]{never, never};
};
} // namespace win
