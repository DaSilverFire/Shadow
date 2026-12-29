// Silent checks for the packed PCM player. Link with ShadowCore/Sound.cpp
// and pass Art/Audio/Companion.sfx. The bytes are modified only in memory.
#include "ShadowCore.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <vector>

namespace {
using PCM = std::vector<int16_t>;
constexpr int16_t guard = 31337;
constexpr int effects = (SCFXCount - 1) * SCSoundTakes;
constexpr int rows = effects + 2 * SCSpeciesCount;
constexpr int tableEnd = 24 + 12 * rows;
static_assert(SCSoundRate == 24000 && SCSoundTakes == 3 && effects == 117 && rows == 145);
constexpr int voices[][2] = {
    {SCVoiceMeow, SCVoicePurr}, {SCVoiceBark, SCVoicePant}, {SCVoiceYip, SCVoiceChuckle},
    {SCVoiceSniff, SCVoiceThump}, {SCVoiceTwitter, SCVoiceTrill}, {SCVoiceChitter, SCVoicePatter},
    {SCVoiceWhistle, SCVoicePeep}, {SCVoiceDook, SCVoiceRustle}, {SCVoiceChitter, SCVoiceTwitter},
    {SCVoiceSniff, SCVoiceRustle}, {SCVoiceTwitter, SCVoicePeep}, {SCVoiceWhistle, SCVoiceTrill},
    {SCVoiceHowl, SCVoiceHuff}, {SCVoiceGrunt, SCVoiceHum}
};
static_assert(std::size(voices) == SCSpeciesCount);

struct Clip {
    int row;
    const char *actor = nullptr;
    double speed = 1;
    int read(const void *bank, int length, int16_t *out = nullptr, int capacity = 0) const {
        if (row < effects)
            return sc_sound_effect(bank, length, row / 3 + 1, row % 3, out, capacity);
        const int family = (row - effects) / 2;
        return sc_sound_voice(bank, length, family, voices[family][(row - effects) % 2], actor, speed, out, capacity);
    }
};

int decodes = 0, rejections = 0;
PCM decode(Clip clip, const void *bank, int length) {
    const int frames = clip.read(bank, length);
    assert(frames > 0 && frames <= 144000);
    PCM pcm(frames + 2, guard);
    auto *out = pcm.data() + 1;
    assert(!clip.read(bank, length, out, frames - 1));
    assert(std::all_of(pcm.begin(), pcm.end(), [](int16_t v) { return v == guard; }));
    assert(clip.read(bank, length, out, frames) == frames);
    assert(pcm.front() == guard && pcm.back() == guard);
    assert(out[0] == 0 && out[frames-1] == 0);
    double power = 0, sum = 0;
    for (int i = 0; i < frames; ++i) {
        assert(std::abs(out[i]) <= 16384); // preserve headroom for overlapping cues
        power += double(out[i]) * out[i];
        sum += out[i];
    }
    assert(std::sqrt(power / frames) > 300 && std::abs(sum / frames) < 150);
    ++decodes;
    return PCM(out, out + frames);
}

void reject(Clip clip, const void *bank, int length, bool damagedSample = false) {
    // Queries validate the table. Only an actual decode verifies the selected PCM checksum.
    if (!damagedSample) assert(!clip.read(bank, length));
    static PCM out(144000, guard);
    assert(!clip.read(bank, length, out.data(), int(out.size())));
    assert(std::all_of(out.begin(), out.end(), [](int16_t v) { return v == guard; }));
    ++rejections;
}

// Normalized first-difference energy tracks the pitch change of the same bark.
double brightness(const PCM &p) {
    double energy = 0, delta = 0;
    for (size_t i = 1; i < p.size(); ++i) {
        const double d = p[i] - p[i-1];
        delta += d * d;
        energy += double(p[i]) * p[i];
    }
    return std::sqrt(delta / energy);
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<char> bytes(1, 0); // simulate an unaligned embedded resource
    bytes.insert(bytes.end(), std::istreambuf_iterator<char>(file), {});
    const int length = int(bytes.size() - 1);
    auto *bank = bytes.data() + 1;
    assert(length > tableEnd);
    std::set<PCM> distinct;
    int start = tableEnd;
    for (int i = 0; i < rows; ++i) {
        const Clip clip{i};
        const PCM pcm = decode(clip, bank, length);
        assert(distinct.insert(pcm).second);
        const int frames = int(pcm.size());
        if (i >= effects) {
            for (double speed : {.5, 1.25, 2.}) {
                const auto tuned = decode({i, "Maple", speed}, bank, length);
                assert(int(tuned.size()) == std::lround(frames / speed));
            }
        }
        // Any malformed offset or count invalidates the whole table, including earlier rows.
        for (int at : {24 + 12*i, 24 + 12*i + 7}) {
            bank[at] ^= 1;
            reject({0}, bank, length);
            bank[at] ^= 1;
        }
        assert(start + 2 * frames <= length);
        for (int at : {24 + 12*i + 8, start + frames}) {
            bank[at] ^= 1;
            reject(clip, bank, length, true);
            bank[at] ^= 1;
        }
        start += 2 * frames;
    }
    assert(start == length);
    for (int i = 0; i < 24; ++i) {
        bank[i] ^= 1;
        reject({0}, bank, length);
        bank[i] ^= 1;
    }
    for (int n = -1; n <= tableEnd + 1; ++n) reject({0}, bank, n);
    for (int n : {length-1, length+1, 12*1024*1024+1}) reject({rows-1}, bank, n);
    reject({0}, nullptr, length);
    const int high = std::numeric_limits<int>::max();
    const int low = std::numeric_limits<int>::min();
    for (int value : {low, -1, high, int(SCFXCount)}) {
        assert(!sc_sound_effect(bank, length, value, 0, nullptr, 0));
        assert(!sc_sound_effect(bank, length, 1, value, nullptr, 0));
        assert(!sc_sound_voice(bank, length, value, SCVoicePurr, nullptr, 1, nullptr, 0));
    }
    assert(!sc_sound_effect(bank, length, 0, 0, nullptr, 0));
    assert(!sc_sound_effect(bank, length, 1, SCSoundTakes, nullptr, 0));
    assert(!sc_sound_voice(bank, length, SCSpeciesCount, SCVoicePurr, nullptr, 1, nullptr, 0));
    for (int family = 0; family < SCSpeciesCount; ++family) {
        for (int cue = -1; cue <= SCVoiceHum+1; ++cue) {
            const bool valid = cue == voices[family][0] || cue == voices[family][1];
            assert((sc_sound_voice(bank, length, family, cue, nullptr, 1, nullptr, 0) > 0) == valid);
        }
    }
    for (double bad : {std::nan(""), HUGE_VAL, -HUGE_VAL}) reject({effects, "Shadow", bad}, bank, length);
    const Clip meow{effects};
    assert((meow.read(bank, length) == Clip{effects, "Shadow", 1}.read(bank, length)));
    assert((Clip{effects, nullptr, -1}.read(bank, length) == meow.read(bank, length) * 2));
    assert((Clip{effects, nullptr, 20}.read(bank, length) == (meow.read(bank, length) + 1) / 2));
    const int bark = effects + SCSpeciesDog * 2;
    const PCM deep = decode({bark, "Bruno"}, bank, length);
    const PCM bright = decode({bark, "Fifi"}, bank, length);
    const PCM plain = decode({bark}, bank, length);
    assert(deep.size() == bright.size() && bright.size() == plain.size());
    assert(brightness(deep) < brightness(plain) && brightness(plain) < brightness(bright));
    assert(deep == decode({bark, "Bruno"}, bank, length));
    std::printf("%d distinct effects, %d voices, %d bounded decodes, %d malformed inputs rejected\n",
                effects, rows-effects, decodes, rejections);
}
