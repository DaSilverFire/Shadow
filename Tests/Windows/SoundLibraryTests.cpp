// Only disposable folders and generated test pulses. This test never opens
// an audio endpoint or the user's sound library.
#include "SoundLibrary.hpp"
#include "EffectMixer.hpp"
#include "../../Windows/App/Voice.hpp"
#include "PetFiles.hpp"
#include "UpdatePackage.hpp"
#include <filesystem>
#include <set>
#include <cstdio>
using namespace win;
namespace {
using namespace sounds;
namespace fs = std::filesystem;
int checks;
void check(bool pass, const char *which) {
    ++checks;
    if (!pass) throw std::runtime_error(which);
}
template<class Body> void reject(Body body) {
    try { body(); }
    catch (const std::exception &) { ++checks; return; }
    check(false, "unsafe input accepted");
}
Samples pulse(int peak) {
    Samples out(4800);
    for (size_t i = 64; i < out.size() - 64; ++i) out[i] = int16_t((i / 48) % 2 ? -peak : peak);
    return out;
}
void catalog() {
    std::set<int> all;
    for (const auto family : families) {
        const auto rows = choices(family);
        check(rows.size() == 41, "two voices and 39 effects");
        int groups[]{0, 0, 0, 0, 0};
        std::set<int> seen;
        for (const auto &row : rows) {
            check(row.group >= 0 && row.group < 5 && row.title && *row.title, "row presentation");
            ++groups[row.group];
            auto key = row.key;
            check(key.valid() && seen.insert(key.id).second, "distinct cue");
            check(row.group ? key.noise() != Noise::None && key.call() == -1 :
                  key.isVoice() && Cue::voice(family, key.call()) == key && key.noise() == Noise::None, "stable key");
            all.insert(key.id);
        }
        check(groups[0] == 2 && groups[1] == 9 && groups[2] == 9 && groups[3] == 10 && groups[4] == 11, "groups");
        check(rows[0].key.call() == Voice::cueFor(family, true) &&
              rows[1].key.call() == Voice::cueFor(family, false), "call order");
    }
    check(all.size() == 67 && !Cue::effect(Noise::None).valid() &&
          !Cue::voice(SCSpeciesCat, SCVoiceBark).valid() && !Cue::voice(SCSpeciesCount, 0).valid(), "key space");
}
void edits(const fs::path &base) {
    const auto root = base / L"Library", index = root / L"Library.json";
    const auto catA = Prefs::newId(), catB = Prefs::newId();
    const auto meow = Cue::voice(SCSpeciesCat, SCVoiceMeow), effect = Cue::effect(Noise::Bubble);
    const auto a = pulse(7000), b = pulse(3100);
    Library bank(root.wstring());
    check(!fs::exists(root) && bank.readable() && bank.resolved(catA, meow) == Setting{}, "no implicit writes");
    bank.volume({}, meow, 37);
    bank.replace({}, meow, a, L"C:\\private\\folder\\Cat 🌿.wav");
    auto original = bank.resolved(catA, meow);
    check(original.percent == 37 && original.name == L"Cat 🌿.wav" && !bank.has(catA, meow), "private name only");
    check(*bank.playback(catB, meow).custom == a, "global clip");
    auto originalFile = root / (original.clip + ".wav");
    check(fs::exists(originalFile) && unpack(updates::readText(originalFile, maxWave)) == a, "private WAVE");
    bank.volume(catA, meow, 45);
    bank.volume({}, meow, 90);
    bank.replace({}, meow, b, L"Cat two.wav");
    check(bank.resolved(catA, meow).percent == 45 && *bank.playback(catA, meow).custom == a &&
          bank.resolved(catB, meow).percent == 90 && *bank.playback(catB, meow).custom == b, "local snapshots");
    check(fs::exists(originalFile), "still referenced after global replacement");
    bank.original(catA, meow);
    check(!bank.playback(catA, meow).custom && bank.resolved(catA, meow).percent == 45 &&
          !fs::exists(originalFile), "original keeps level and discards the unused copy");
    bank.reset(catA, meow);
    check(!bank.has(catA, meow) && bank.resolved(catA, meow) == bank.resolved({}, meow), "local reset");
    bank.replace(catB, meow, a, L"second.wav");
    check(bank.resolved(catB, meow).percent == 90, "replacement inherits level");
    bank.reset({}, meow);
    check(bank.resolved(catA, meow) == Setting{} && bank.playback(catB, meow).custom, "global reset");
    bank.volume({}, effect, 0);
    check(bank.playback(catA, effect).gain == 0 && bank.playback(catB, meow).gain == .9, "silent effect only");
    const auto ferret = Cue::voice(SCSpeciesFerret, SCVoiceRustle);
    const auto skunk = Cue::voice(SCSpeciesSkunk, SCVoiceRustle);
    bank.volume({}, ferret, 17);
    bank.volume({}, skunk, 66);
    bank.replace({}, skunk, b, L"Skunk.wav");
    check(bank.playback({}, ferret).gain == .17 && !bank.playback({}, ferret).custom &&
          bank.playback({}, skunk).gain == .66 && *bank.playback({}, skunk).custom == b, "same cue different family");
    reject([&] { bank.volume({}, meow, -1); });
    reject([&] { bank.volume({}, meow, 101); });
    reject([&] { bank.volume({}, {}, 60); });
    reject([&] { bank.replace({}, meow, {}, L"Empty"); });
    reject([&] { bank.replace({}, meow, Samples(maxFrames + 1), L"Too long"); });
    Library again(root.wstring());
    check(again.readable() && again.resolved(catB, meow) == bank.resolved(catB, meow) &&
          *again.playback(catB, meow).custom == a && again.resolved(catA, meow) == Setting{}, "restart");
    const auto saved = updates::readText(index, 1 << 20);
    check(saved.find("private") == std::string::npos && saved.find("folder") == std::string::npos, "no source paths");
    bank.volume({}, skunk, 63);
    reject([&] { again.volume(catB, meow, 60); });
    check(again.resolved(catB, meow).percent == 90, "failure preserves live state");
    const auto p = root / (bank.resolved({}, skunk).clip + ".wav");
    exchange::saveBytes(p.wstring(), "broken", 6, true);
    Library broken(root.wstring());
    check(broken.playback({}, skunk).gain == .63 && !broken.playback({}, skunk).custom, "damaged file fallback");
    broken.reset({}, skunk);
    check(updates::readText(p, 100) == "broken", "foreign changes retained");
    for (std::string bad : {R"({"version":2,"entries":[]})", R"({"version":1,"entries":[["",2,37,"../bad","xx"]]})",
                            R"({"version":1,"entries":[["",1,1,"",""],["",1,2,"",""]]})", "{"}) {
        exchange::saveBytes(index.wstring(), bad.data(), bad.size(), true);
        Library future(root.wstring());
        check(!future.readable() && !future.playback({}, meow).custom, "unknown document kept");
        reject([&] { future.volume(catA, meow, 12); });
        check(updates::readText(index, 1024) == bad, "no overwrite");
    }
}
void mixer() {
    EffectMixer mix;
    const auto samples = std::make_shared<const Samples>(pulse(12000));
    auto other = std::make_shared<const Samples>(pulse(-12000));
    int16_t output[EffectMixer::frames]{};
    check(mix.trigger(Noise::Boop, .5, false, .25, 1, {}, samples) == 0, "reserve custom effect");
    auto block = mix.mix(output);
    mix.submitted(block);
    check(block.audible && output[100] == 1500, "multiplicative gain");
    mix.level(.25);
    mix.mix(output);
    mix.mix(output);
    check(std::abs(output[100]) == 750, "global level preserves local trim");
    check(mix.trigger(Noise::Boop, 1, false, .4, 1.1, {}, other) == 1 &&
          mix.trigger(Noise::Boop, 1, false, 1, 1.2, {}, samples) == 2 &&
          mix.trigger(Noise::Boop, 1, false, 1, 1.3, {}, other) == -1, "different clips do not bypass limits");
    mix.discard();
    for (int i = 0; i < 80; ++i) {
        auto noise = Noise(i % 39 + 1);
        const auto clip = std::make_shared<const Samples>(pulse(20 + i));
        check(mix.trigger(noise, 1, false, 1, 2. + i, {}, clip) >= 0, "cycle custom replacement");
        mix.submitted(mix.mix(output));
        check(output[100] == 20 + i && mix.cached() <= EffectMixer::cacheLimit, "no stale clip or cache leak");
        mix.discard();
    }
}
void files(const fs::path &base) {
    const auto original = wave(pulse(8000));
    const auto clip = base / L"input 01.WAV";
    updates::writeText(clip, original);
    check(importFile(clip.wstring()) == pulse(8000), "local clip import");
    const auto bad = base / L"bad.wav";
    updates::writeText(bad, "not a sound");
    for (wstring name : {bad.wstring(), (base / L"missing.wav").wstring(), wstring(L"file.wav"),
                         wstring(L"https://invalid.invalid/file.mp3"), wstring(L"\\\\host\\files\\a.wav"),
                         wstring(L"C:\\bad.wav:stream.wav")})
        reject([&] { importFile(name); });
    check(updates::readText(clip, maxWave) == original, "input untouched");
    const auto big = base / L"oversize.wav";
    updates::writeText(big, "data");
    fs::resize_file(big, maxBytes + 1);
    reject([&] { importFile(big.wstring()); });
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM");
        const fs::path root = argc >= 3 ? argv[2] : L"";
        check(root.is_absolute(), "test path");
        if (argc == 3 && !std::wcscmp(argv[1], L"--sound-tests")) {
            check(fs::create_directory(root), "test must use a new folder");
            catalog();
            files(root);
            edits(root);
            mixer();
            std::printf("PASS %d sound checks, 67 distinct cues, 14 families, local/global snapshots, private WAVE files, fallback, reset and gain\n", checks);
        } else if (argc == 3 && !std::wcscmp(argv[1], L"--decode-local")) {
            const auto pcm = importFile(root.wstring());
            check(pcm.size() >= 1200 && pcm.size() <= maxFrames && pcm.front() == 0 && pcm.back() == 0, "test clip length and edges");
            check(std::any_of(pcm.begin(), pcm.end(), [](int sample) { return sample > 1000; }) &&
                  std::any_of(pcm.begin(), pcm.end(), [](int sample) { return sample < -1000; }),
                  "non-silent pulse preserved");
            std::printf("PASS %zu mono PCM frames at 24000 Hz\n", pcm.size());
        } else return 2;
        CoUninitialize();
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL after %d checks: %s\n", checks, error.what());
        return 1;
    }
}
