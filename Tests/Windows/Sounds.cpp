// Silent tests. All output is optional and restricted to a new test folder.
// Never open a device, the real profile, a desktop window or a network connection.
#include "EffectMixer.hpp"
#include "../../Windows/App/Voice.hpp"
#include "Prefs.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

using namespace win;
namespace {
namespace fs = std::filesystem;
using PCM = vector<int16_t>;
using Chunk = std::array<int16_t, EffectMixer::frames>;
static_assert(SCSoundRate == 24000 && SCSoundTakes == 3 && int(Noise::Count) == 40);
int checks = 0;
fs::path root;
void check(bool ok, const char *label) {
    ++checks;
    if (!ok)
        throw std::runtime_error(label);
}
void save(const std::string &name, const PCM &data, int rate = SCSoundRate) {
    if (root.empty()) return;
    std::ofstream stream(root / (name + ".wav"), std::ios::binary);
    auto word = [&](uint32_t v, int bytes) { stream.write(reinterpret_cast<const char *>(&v), bytes); };
    const uint32_t length = uint32_t(data.size() * 2);
    stream.write("RIFF", 4);
    word(36 + length, 4);
    stream.write("WAVEfmt ", 8);
    word(16, 4);
    word(1, 2);
    word(1, 2);
    word(rate, 4);
    word(2 * rate, 4);
    word(2, 2);
    word(16, 2);
    stream.write("data", 4);
    word(length, 4);
    stream.write(reinterpret_cast<const char *>(data.data()), length);
    stream.close();
    check(stream.good(), "save PCM");
}
void levels(const PCM &pcm, bool soft) {
    check(!pcm.empty(), "nonempty recording");
    int peak = 0;
    double sum = 0;
    for (double v : pcm) {
        peak = std::max(peak, int(std::abs(v)));
        sum += v * v;
    }
    check(peak > 0 && peak <= (soft ? 9200 : 12800), "voice or effect peak");
    check(std::sqrt(sum / pcm.size()) <= (soft ? 1960.51 : 2530.51), "voice or effect RMS");
}
void inventory(Resource bank) {
    const int bytes = int(bank.size);
    check(bank && bytes > 1764 && !std::memcmp(bank.data, "SHDWSFX1", 8), "embedded sound bank");
    check(!Prefs{}.sound, "sound defaults to off");
    check(Foley::sample(Noise::None, 0, bank).empty() && Foley::sample(Noise::Paw, -1, bank).empty() &&
              Foley::sample(Noise::Count, 0, bank).empty() && Foley::sample(Noise::Clap, 3, bank).empty(),
          "unknown effect or take");
    vector<uint8_t> damaged(bank.data, bank.data + bank.size);
    const Resource corrupt{damaged.data(), damaged.size()};
    int entry = 0;
    for (int effect = SCFXPaw; effect < SCFXCount; ++effect) {
        const auto n = Noise(effect);
        const bool soft = n == Noise::Paw || n == Noise::Paws || n == Noise::Nibble;
        PCM fallback = Foley::made(n);
        balance(fallback, soft);
        check(!fallback.empty() && Foley::sample(n, 0, {}) == fallback, "missing effect fallback");
        check(Foley::sample(n, 0, {bank.data, bank.size - 1}) == fallback, "truncated effect fallback");
        std::array<PCM, SCSoundTakes> all;
        for (int take = 0; take < SCSoundTakes; ++take, ++entry) {
            const int frames = sc_sound_effect(bank.data, bytes, effect, take, nullptr, 0);
            check(frames >= 480 && frames <= SCSoundRate, "effect range");
            PCM reference(size_t(frames), 0);
            check(!sc_sound_effect(bank.data, bytes, effect, take, reference.data(), frames - 1),
                  "short output buffer");
            check(sc_sound_effect(bank.data, bytes, effect, take, reference.data(), frames) == frames &&
                      !reference.front() && !reference.back(),
                  "effect endpoints");
            balance(reference, soft);
            all[take] = Foley::sample(n, take, bank);
            check(all[take] == reference, "effect adapter matches shared reader");
            levels(all[take], soft);
            save("effect-" + std::to_string(effect) + "-" + std::to_string(take), all[take]);
            damaged[24 + entry * 12 + 8] ^= 1;
            check(Foley::sample(n, take, corrupt) == fallback, "damaged effect fallback");
            damaged[24 + entry * 12 + 8] ^= 1;
        }
        check(all[0] != all[1] && all[1] != all[2] && all[2] != all[0], "three distinct takes");
    }
    check(entry == 117, "every effect variant");
    std::puts("PASS 117 balanced effect takes, distinct variations, silent endpoints, missing and damaged fallback");
    std::fflush(stdout);
    const auto original = CatFile::named(L"Shadow")->open();
    const auto dog = CatFile::named(L"Biscuit")->open();
    check(original && dog && dog->owner, "starter motion guides");
    auto meow = Voice::wave(Resource::find(L"MEOW", L"WAVE"));
    check(meow.rate == 32000 && meow.channels == 1 && meow.samples.size() == 30720,
          "original 0.4.4 cat recording");
    balance(meow.samples, false);
    const auto isOriginal = [&](const Voice::Sound &s) {
        return s.rate == meow.rate && s.channels == meow.channels && s.samples == meow.samples;
    };
    check(isOriginal(Voice::sample(*original, SCVoiceMeow, 1., bank)),
          "the original 32 kHz meow takes precedence over the bank");
    for (const auto family : families) {
        Cat pet;
        pet.family = family;
        pet.name = speciesInfo(family).favorite;
        if (family == SCSpeciesCat)
            pet = *original;
        for (bool call : {true, false}) {
            const int cue = Voice::cueFor(family, call);
            const auto fallback = Voice::sample(pet, cue, 1, {});
            levels(fallback.samples, cue == SCVoicePurr);
            damaged[24 + entry * 12 + 8] ^= 1;
            const auto replacement = Voice::sample(pet, cue, 1, corrupt);
            check(replacement.rate == fallback.rate && replacement.samples == fallback.samples,
                  "damaged voice uses the model, wave or synthesizer");
            damaged[24 + entry * 12 + 8] ^= 1;
            const auto samples = Voice::sample(pet, cue, 1, bank);
            save("voice-" + std::to_string(family) + (call ? "-call" : "-soft"), samples.samples, samples.rate);
            ++entry;
        }
        check(Voice::sample(pet, -1, 1, bank).samples.empty() &&
                  Voice::sample(pet, 123456, 1, bank).samples.empty(), "unrelated voice ignored");
    }
    check(entry == 145, "voice records");
    Cat custom = *original;
    custom.actor = dog->owner;
    custom.name = L"Different appearance";
    for (int cue : {SCVoiceBark, SCVoicePant})
        check(Voice::sample(custom, cue, 1, bank).samples == Voice::sample(*dog, cue, 1, bank).samples,
              "pronunciation belongs to the motion actor");
    check(Voice::sample(custom, SCVoiceMeow, 1, bank).samples.empty(), "custom dog does not meow");
    custom = *dog;
    custom.actor = original->owner;
    custom.name = L"Custom cat";
    check(isOriginal(Voice::sample(custom, SCVoiceMeow, 2., bank)), "custom cat uses the original meow");
    int voices = 0, meows = 0;
    check(CatFile::all().size() == 118, "all pets for pitch checks");
    for (const auto &file : CatFile::all()) {
        Cat pet;
        pet.family = file.family;
        pet.name = file.name;
        const auto name = narrow(pet.name);
        for (bool call : {true, false})
            for (double speed : {.5, 1., 2.}) {
                const auto cue = Voice::cueFor(pet.family, call);
                const auto read = [&](int16_t *destination, int space) {
                    return sc_sound_voice(bank.data, bytes, pet.family, cue, name.c_str(), speed, destination, space);
                };
                const auto frames = read(nullptr, 0);
                check(frames > 0 && frames <= 6 * SCSoundRate, "voice duration");
                PCM reference(size_t(frames), 0);
                check(read(reference.data(), frames) == frames, "decode voice");
                balance(reference, cue == SCVoicePurr);
                const auto sound = Voice::sample(pet, cue, speed, bank);
                if (cue == SCVoiceMeow) {
                    check(isOriginal(sound) && isOriginal(Voice::sample(pet, cue, speed, {})),
                          "identical original meow for every cat and speed");
                    ++meows;
                } else {
                    check(sound.samples == reference && sound.channels == 1 && sound.rate == SCSoundRate,
                          "other voices keep bank pitch and tempo");
                }
                levels(sound.samples, cue == SCVoicePurr);
                check(!sound.samples.front() && !sound.samples.back(), "voice endpoints");
                ++voices;
            }
    }
    check(meows == 54 && voices == 118 * 2 * 3, "18 cats at three speeds and all other voice cases");
    std::printf("PASS %d original 32 kHz meows and %d unchanged bank comparisons including purr across 118 actors\n",
                meows, voices - meows);
    std::fflush(stdout);
}

void mixer(Resource bank) {
    EffectMixer m;
    Chunk block{};
    check(m.active() == 0 && m.cached() == 0, "lazy mixer");
    check(m.trigger(Noise::Paw, 0, false, 1, 0, bank) < 0 &&
              m.trigger(Noise::Paw, 1, false, 0, 0, bank) < 0 &&
              m.trigger(Noise::None, 1, false, 1, 0, bank) < 0 &&
              m.trigger(Noise::Tonic, std::numeric_limits<double>::quiet_NaN(), false, 1, 0, bank) < 0 &&
              !m.active() && !m.cached(), "mute and bad input do not decode or reserve");
    const auto start = [&](Noise n, double t, bool preview = false) {
        return m.trigger(n, 1, preview, 1, t, bank);
    };
    const auto write = [&] {
        const auto state = m.mix(block.data());
        m.submitted(state);
        return state;
    };
    check(start(Noise::Tonic, 0) == 0, "first note");
    check(m.mix(block.data()).count == 1, "first block ready");
    m.discard(); // the mock device refused the first write
    check(start(Noise::Tonic, 0) == 0 && write().count == 1, "failed device write never advances the take");
    check(start(Noise::Third, .031, true) < 0 && start(Noise::Tonic, .032) == 1, "32 ms global musical limit");
    check(write().count == 1 && start(Noise::Tonic, .064, true) == 2 && write().count == 1,
          "overlapping repeated notes rotate");
    check(start(Noise::Tonic, .096) < 0 && start(Noise::Third, .096) == 0 && write().count == 1,
          "fourth overlapping take refused without consuming a beat");
    check(start(Noise::Paw, .171) < 0 && start(Noise::Paw, .176) == 0 && write().count == 1,
          "80 ms global movement limit");
    check(start(Noise::DrumL, .208) == 0 && write().count == 1 && m.active() == 6, "six simultaneous effects");
    check(start(Noise::DrumR, .25) < 0 && m.active() == 6, "six-slot cap");
    m.quiet(true);
    write();
    write();
    check(m.active() == 5, "editor mute leaves unrelated voices");
    m.quiet(false);
    write();
    write();
    check(!m.active() && !write().audible && std::all_of(block.begin(), block.end(), [](auto v){ return v == 0; }),
          "muting fades and drains");
    check(start(Noise::Paw, 1) == 0, "full mute resets rotation");
    m.quiet(false);
    check(!write().audible && start(Noise::Paw, 1) == 0, "no stale queued attack after mute");
    write();
    auto paw = Foley::sample(Noise::Paw, 0, bank);
    check(std::equal(block.begin(), block.end(), paw.begin()), "exact first block");
    m.level(.25);
    write();
    write();
    for (size_t i = 0; i < block.size(); ++i)
        check(block[i] == int16_t(std::lround(paw[2 * block.size() + i] * .25)), "live effects gain");
    m.discard();
    m.quiet(false);
    for (int n = 1; n < int(Noise::Count); ++n)
        for (int i = 0; i < 4; ++i) {
            check(start(Noise(n), n * 10. + i) == i % SCSoundTakes, "cursor survives cache pressure");
            check(write().count == 1 && m.cached() <= 18, "bounded cache");
            m.discard();
        }
    check(m.cached() == 18, "all slots reused");
    // A sustained note must retain its PCM while idle entries are replaced.
    check(start(Noise::Spin, 500) == 1, "sustained queue");
    const auto spin = Foley::sample(Noise::Spin, 1, bank);
    for (int i = 0; i < 25; ++i) {
        check(start(Noise(10 + i), 501 + i, true) >= 0, "cycle cache");
        write();
        m.quiet(true);
        write();
        write();
        if (i == 18) { // More distinct takes than the entire cache, with Spin still active.
            write();
            const size_t index = size_t((i + 1) * 3) * block.size();
            check(index + block.size() < spin.size() && std::equal(block.begin(), block.end(), spin.begin() + index),
                  "active PCM kept during eviction");
        }
    }
    Voice::Sound tone;
    tone.samples.assign(4096, 10000);
    size_t at = 0;
    double left = 1;
    check(Voice::next(tone, at, 1, false, left, block.data(), block.size(), .25) &&
              block.front() == 10000 && std::abs(block.back() - 2500) < 35, "voice volume ramp");
    for (int i = 0; i < 6; ++i)
        Voice::next(tone, at, .25, true, left, block.data(), block.size());
    check(left < 1.e-9 && std::abs(block.back()) < 3, "60 ms purr release");
    std::puts("PASS take rotation, rejected writes, rapid notes, 6 slots, 18 cached takes, eviction, mixing, gain and mute");
    std::fflush(stdout);
}

void petting(Resource bank) {
    int dogs = 0, cats = 0;
    for (const auto &file : CatFile::all()) {
        if (file.family != SCSpeciesDog && file.family != SCSpeciesCat)
            continue;
        const auto cat = file.open();
        check(bool(cat), "petting model");
        const bool dog = file.family == SCSpeciesDog;
        dog ? ++dogs : ++cats;
        for (int rate : {30, 60, 144}) {
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> actor(sc_create(41), sc_destroy);
            sc_use_model(actor.get(), cat->motion());
            sc_cursor_mode(actor.get(), 2);
            SCInput input{};
            input.scale = 1;
            input.pointer = {500, 400};
            input.screen = {0, 0, 1100, 800};
            auto options = sc_defaults();
            options.idleDelay = 15;
            auto advance = [&] {
                input.now += 1. / rate;
                return sc_step(actor.get(), options, input);
            };
            for (int i = 0; i < 2 * rate / 3; ++i)
                advance();
            sc_show(actor.get(), 1, {460, 315});
            advance();
            int heard = 0;
            for (int i = 0; i < 2 * rate; ++i) {
                sc_pet(actor.get(), std::sin(2 * pi * i / rate), .5, .24);
                const auto f = advance();
                if (f.cue < 0)
                    continue;
                check(f.cue == (dog ? SCVoiceBark : SCVoicePurr), "first stroke uses the correct species cue");
                check(!Voice::sample(*cat, f.cue, 1., bank).samples.empty(), "petting sound decodes");
                ++heard;
            }
            check(heard == 1, "no repeated barking or purring during one continuous stroke");
        }
    }
    check(dogs == 21 && cats == 18, "all dog and cat voices");
    std::puts("PASS 21 barking dogs and 18 purring cats, one greeting per stroke at 30, 60 and 144 Hz");
}
void tricks(const SCModel *model, Resource bank) {
    using N = Noise;
    const vector<N> expected[] = {
        {}, {N::Rustle, N::LowPing, N::HighPing}, {N::Clap, N::Paw}, {N::Paw, N::Paw, N::Paws},
        {N::Rustle, N::Paw}, {N::Leap, N::Twinkle, N::Land}, {N::Rustle, N::Boop},
        {N::Question, N::Paws}, {N::Third, N::Chord}};
    check(sc_trick_count() + 1 == int(std::size(expected)), "known trick list");
    int dances = 0, cues = 0;
    for (int kind = 1; kind <= sc_trick_count(); ++kind)
        for (int mode = 0; mode < 5; ++mode) {
            // 0 ordinary, 1 fast, 2 first cue muted, 3 replaced by a click,
            // 4 a real click interrupts the performance just after its first cue.
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> actor(sc_create(47), sc_destroy);
            sc_use_model(actor.get(), model);
            sc_cursor_mode(actor.get(), 2);
            sc_show(actor.get(), 1, {225, 140});
            SCOptions options = sc_defaults();
            options.idleDelay = 60;
            options.speed = mode == 1 ? 2 : 1;
            SCInput input{};
            input.pointer = {250, 330};
            input.screen = {0, 0, 1800, 900};
            input.scale = 2;
            Hearing track;
            EffectMixer audio;
            SCTrickSound compare{};
            for (int i = 0; i < 50; ++i) {
                input.now += .01;
                const auto frame = sc_step(actor.get(), options, input);
                track.listen(frame, actor.get(), false);
            }
            sc_trick(actor.get(), kind, 1);
            PCM output;
            size_t beat = 0;
            bool cut = false;
            for (int i = 0; i < 800; ++i) {
                input.now += .01;
                const bool stop = mode == 4 && beat == 1 && !cut;
                if (stop) {
                    input.pressed = SCPrimary;
                    cut = true;
                }
                auto frame = sc_step(actor.get(), options, input);
                input.pressed = 0;
                const int hit = sc_sound_trick(actor.get(), &compare);
                const bool mute = mode == 2 && beat == 0;
                const bool collision = mode == 3 && beat == 0 && hit;
                if (collision) {
                    frame.clip = SCLeft;
                    frame.rings[0].age = 0;
                    frame.rings[0].reach = 1;
                }
                const auto got = track.listen(frame, actor.get(), !mute);
                if (cut) {
                    check(!sc_trick_active(actor.get()) && !hit, "a click cancels all future trick cues");
                    if (i > 400) break;
                    continue;
                }
                if (hit) {
                    check(beat < expected[kind].size() && expected[kind][beat] == Noise(hit),
                          "shared beat follows the intended pose");
                    ++beat;
                    ++cues;
                }
                check(got == (mute ? N::None : collision ? N::Paw : Noise(hit)),
                      "ordinary effects win, mute discards, trick timeline advances once");
                if (got != N::None)
                    check(audio.trigger(got, 1, false, 1, input.now, bank) >= 0, "no missed trick beat");
                Chunk rendered{};
                const auto block = audio.mix(rendered.data());
                audio.submitted(block);
                if (mode == 0)
                    output.insert(output.end(), rendered.begin(), rendered.end());
                if (!sc_trick_active(actor.get()) && !audio.active())
                    break;
            }
            check(mode == 4 ? cut && beat == 1 : beat == expected[kind].size(), "complete cue count");
            if (mode == 0) {
                check(!output.empty() && !output.front() && !output.back() &&
                          std::any_of(output.begin(), output.end(), [](auto sample) { return std::abs(sample) > 800; }),
                      "trick PCM has attacks and quiet ends");
                save("trick-" + std::to_string(kind), output);
            }
            ++dances;
        }
    // A roll and a costume hit share the same frame. Do not play a missed
    // costume beat on the next frame.
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> actor(sc_create(74), sc_destroy);
    sc_use_model(actor.get(), model);
    sc_cursor_mode(actor.get(), 2);
    SCOptions options = sc_defaults();
    options.idleDelay = 60;
    SCInput input{};
    input.pointer = {250, 330};
    input.screen = {0, 0, 1800, 900};
    input.scale = 1;
    Hearing hearing;
    bool replaced = false;
    for (int i = 0; i < 350; ++i) {
        input.now += .01;
        if (i == 50) sc_flourish(actor.get(), SCFlourishHook, 1);
        auto frame = sc_step(actor.get(), options, input);
        double progress = 0;
        const auto kind = sc_motion_progress(actor.get(), &progress);
        const bool contact = kind == SCFlourishHook && progress >= .38 && !replaced;
        if (contact) {
            frame.clip = SCRoll;
            replaced = true;
        }
        const Noise heard = hearing.listen(frame, actor.get(), true);
        if (contact) check(heard == Noise::Roll, "ordinary cue precedes costume");
        else if (replaced) check(heard != Noise::Paw, "no belated costume hit");
    }
    check(replaced, "costume contact exercised");
    std::printf("PASS %d Windows trick performances, %d crossings, priority, mute, cancellation and 8 mixes\n", dances, cues);
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    if (argc > 2)
        return 2;
    try {
        if (argc == 2) {
            root = argv[1];
            check(fs::create_directory(root), "choose a new output directory");
        }
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM initialization");
        const auto bank = Foley::bank();
        inventory(bank);
        petting(bank);
        mixer(bank);
        const auto pet = CatFile::named(L"Shadow")->open();
        check(pet && pet->motion(), "Shadow rig");
        tricks(pet->motion(), bank);
        CoUninitialize();
        std::printf("PASS %d sound checks, no audio device, desktop, profile or network used\n", checks);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, e.what());
        return 1;
    }
}
