#include "ShadowCore.h"
#include "Voice.hpp"
#include <array>
#include <vector>

// All audio lives outside the model format. No initialization or file I/O
// happens in the simulation. The adapters map the table only on audible input.
namespace {
using namespace shadow;
constexpr int effects = (SCFXCount - 1) * SCSoundTakes;
constexpr int records = effects + SCSpeciesCount * 2;
constexpr int header = 24 + 12 * records;
static_assert(effects == 117 && records == 145);
static_assert(SCSoundRate == 24000);

uint32_t u32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

struct Slice {
    const uint8_t *bytes = nullptr;
    int count = 0;
};

// A small per-entry checksum catches accidental damage before it reaches a player.
Slice findSample(const void *bytes, int length, int index, bool verify) {
    if (!bytes || index < 0 || index >= records || length <= header || length > 12*1024*1024) return {};
    const auto data = static_cast<const uint8_t *>(bytes);
    if (std::memcmp(data, "SHDWSFX1", 8) != 0 || u32(data+8) != SCSoundRate ||
        u32(data+12) != SCFXCount-1 || u32(data+16) != SCSoundTakes || u32(data+20) != SCSpeciesCount) return {};
    uint32_t end = header;
    for (int i=0; i<records; ++i) {
        const auto item = data + 24 + 12*i;
        const auto count = u32(item+4);
        if (u32(item) != end || count < (i < effects ? 480u : 6000u) ||
            count > (i < effects ? 24000u : 72000u)) return {};
        end += count*2;
    }
    if (end != uint32_t(length)) return {};
    const auto item = data + 24 + 12*index;
    const auto start = data + u32(item);
    const int frames = int(u32(item+4));
    if (verify) {
        uint32_t check = 2166136261u;
        for (int i=0; i<2*frames; ++i) check = (check ^ start[i]) * 16777619u;
        if (check != u32(item+8)) return {};
    }
    return {start, frames};
}

constexpr std::array<int, SCSpeciesCount> call = {
    SCVoiceMeow, SCVoiceBark, SCVoiceYip, SCVoiceSniff, SCVoiceTwitter, SCVoiceChitter, SCVoiceWhistle,
    SCVoiceDook, SCVoiceChitter, SCVoiceSniff, SCVoiceTwitter, SCVoiceWhistle, SCVoiceHowl, SCVoiceGrunt
};
constexpr std::array<int, SCSpeciesCount> gentle = {
    SCVoicePurr, SCVoicePant, SCVoiceChuckle, SCVoiceThump, SCVoiceTrill, SCVoicePatter, SCVoicePeep,
    SCVoiceRustle, SCVoiceTwitter, SCVoiceRustle, SCVoicePeep, SCVoiceTrill, SCVoiceHuff, SCVoiceHum
};

// Shift pitch independently of the tempo. Small variations belong to the
// actor, so a custom pet keeps its chosen movement family's voice.
double registerFor(int family, int cue, const char *name) {
    if (!name || !*name || cue == SCVoicePurr) return 1.;
    if (family == SCSpeciesDog) {
        static constexpr struct { const char *name; double pitch; } dogs[] = {
            {"Bruno",.74}, {"Frankie",1.11}, {"Pretzel",1.11}, {"Schnitzel",1.04}, {"Flynn",1.04},
            {"Onyx",.86}, {"Skye",1.02}, {"Kodiak",.77}, {"Koda",.86}, {"Pepper",1.06}, {"Sunny",.91},
            {"Ranger",.81}, {"Dash",.955}, {"Bean",.901}, {"Yuzu",1.071}, {"Fifi",1.16},
            {"Biscuit",1.}, {"Scout",.94}, {"Dottie",1.075}
        };
        for (const auto &id : dogs) if (std::strcmp(name,id.name) == 0) return id.pitch;
    }
    if (family == SCSpeciesCat && std::strcmp(name,"Shadow")==0) return 1.;
    uint32_t id = 0;
    for (auto s = name; *s; ++s) id = id*31 + uint8_t(*s);
    return 1. + (int(id%23)-11)*.0065;
}
} // namespace

int32_t sc_sound_effect(const void *bytes, int32_t length, int32_t effect, int32_t take,
                        int16_t *out, int32_t capacity) {
    if (effect <= 0 || effect >= SCFXCount || take < 0 || take >= SCSoundTakes) return 0;
    const auto src = findSample(bytes,length,(effect-1)*SCSoundTakes+take,out != nullptr);
    if (!out) return src.count;
    if (!src.count || capacity < src.count) return 0;
    std::memcpy(out,src.bytes,2*src.count);
    return src.count;
}

int32_t sc_sound_voice(const void *bytes, int32_t length, int32_t family, int32_t cue,
                       const char *pet, double speed, int16_t *out, int32_t capacity) {
    if (family < 0 || family >= SCSpeciesCount || !std::isfinite(speed)) return 0;
    const int which = cue == call[family] ? 0 : cue == gentle[family] ? 1 : -1;
    if (which < 0) return 0;
    const auto src = findSample(bytes,length,effects+family*2+which,out != nullptr);
    if (!src.count) return 0;
    const int frames = int(std::lround(src.count/std::clamp(speed, .5, 2.)));
    if (!out) return frames;
    if (capacity < frames) return 0;
    const double pitch = registerFor(family,cue,pet);
    if (pitch == 1. && frames == src.count) {
        std::memcpy(out,src.bytes,2*src.count);
        return frames;
    }
    // Both target platforms use little-endian PCM. A resource inside an
    // executable can begin at an unaligned address, so copy into owned storage.
    std::vector<int16_t> raw(src.count);
    std::memcpy(raw.data(),src.bytes,2*src.count);
    if (pitch != 1.) {
        const int n = int(std::lround(src.count/pitch));
        std::vector<int16_t> tuned(n);
        const double factor = double(src.count-1)/(n-1);
        for (int i=1;i<n-1;++i) {
            const double position = i*factor;
            const int left = int(position);
            tuned[i] = int16_t(raw[left] + (raw[left+1]-raw[left])*(position-left));
        }
        raw.swap(tuned);
    }
    shadow::matchBreaths(raw.data(),int(raw.size()),out,frames);
    return frames;
}
