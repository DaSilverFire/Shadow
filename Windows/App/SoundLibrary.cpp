#include "SoundLibrary.hpp"
#include "Voice.hpp"
namespace win::sounds {
static_assert(SCFXCount == 40 && SCSoundRate == rate && std::size(families) == 14);
Cue Cue::voice(SCSpecies species, int cue) {
    if (size_t(species) >= std::size(families) || cue < 0) return {};
    const int first = SCFXCount + 2 * int(species);
    if (cue == Voice::cueFor(species, true)) return {first};
    if (cue == Voice::cueFor(species, false)) return {first + 1};
    return {};
}
Cue Cue::effect(Noise n) {
    return n > Noise::None && n < Noise::Count ? Cue{int(n)} : Cue{};
}
bool Cue::valid() const { return id > 0 && id < SCFXCount + 2 * int(std::size(families)); }
int Cue::call() const {
    return valid() && isVoice() ? Voice::cueFor(SCSpecies((id - SCFXCount) / 2), (id - SCFXCount) % 2 == 0) : -1;
}

vector<Row> choices(SCSpecies family) {
    static const wchar_t *const voices[][2]{
        {L"Meow", L"Purr"}, {L"Bark", L"Pant"}, {L"Yip", L"Chuckle"}, {L"Nose sniff", L"Thump"},
        {L"Twitter", L"Trill"}, {L"Chitter", L"Patter"}, {L"Whistle", L"Peep"}, {L"Dook", L"Rustle"},
        {L"Chitter", L"Twitter"}, {L"Nose sniff", L"Rustle"}, {L"Twitter", L"Peep"}, {L"Whistle", L"Trill"},
        {L"Howl", L"Huff"}, {L"Grunt", L"Hum"}};
    static_assert(std::size(voices) == std::size(families));
    if (size_t(family) >= std::size(voices)) return {};
    vector<Row> rows;
    rows.reserve(41);
    for (int i = 0; i < 2; ++i)
        rows.push_back({Cue::voice(family, Voice::cueFor(family, i == 0)), voices[family][i], 0});
    const auto add = [&](int group, Noise n, const wchar_t *label) {
        rows.push_back({Cue::effect(n), label, group});
    };
    add(1, Noise::Paw, L"Paw tap");
    add(1, Noise::Paws, L"Both paws");
    add(1, Noise::Roll, L"Roll");
    add(1, Noise::Spin, L"Spin");
    add(1, Noise::Land, L"Landing");
    add(1, Noise::Leap, L"Jump");
    add(1, Noise::Stretch, L"Stretch");
    add(1, Noise::Sniff, L"Sniffing");
    add(1, Noise::Rustle, L"Soft rustle");
    add(2, Noise::Boop, L"Boop");
    add(2, Noise::Clap, L"Clap");
    add(2, Noise::Pop, L"Balloon pop");
    add(2, Noise::Nibble, L"Nibble");
    add(2, Noise::Crunch, L"Crunch");
    add(2, Noise::Question, L"Curiosity");
    add(2, Noise::YipUp, L"Rising yip");
    add(2, Noise::YipDown, L"Falling yip");
    add(2, Noise::Twinkle, L"Twinkle");
    add(3, Noise::Squeak, L"Squeaky toy");
    add(3, Noise::Clink, L"Clink");
    add(3, Noise::Bubble, L"Bubble");
    add(3, Noise::Buzz, L"Buzz");
    add(3, Noise::Tin, L"Tin rattle");
    add(3, Noise::Leaves, L"Leaves");
    add(3, Noise::Snow, L"Snow");
    add(3, Noise::Shutter, L"Shutter");
    add(3, Noise::Flip, L"Flip");
    add(3, Noise::Dough, L"Kneading");
    add(4, Noise::LowPing, L"Low ping");
    add(4, Noise::HighPing, L"High ping");
    add(4, Noise::Chime, L"Chime");
    add(4, Noise::DrumL, L"Left drum");
    add(4, Noise::DrumR, L"Right drum");
    add(4, Noise::Flam, L"Double drum");
    add(4, Noise::Tonic, L"First note");
    add(4, Noise::Third, L"Third note");
    add(4, Noise::Fifth, L"Fifth note");
    add(4, Noise::Sixth, L"Sixth note");
    add(4, Noise::Chord, L"Chord");
    return rows;
}
} // namespace win::sounds
