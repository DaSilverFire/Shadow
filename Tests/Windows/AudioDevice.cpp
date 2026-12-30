// A deterministic, in-memory waveOut sink for the two production workers.
// Only this test translation unit uses these functions. There is no sound
// device, desktop, microphone or change to a system volume setting.
#include "EffectMixer.hpp"
#include "../../Windows/App/Voice.hpp"
#include <mmsystem.h>
#include <cstdio>
#include <stdexcept>
#include "UpdatePackage.hpp"

namespace capture {
using PCM = std::vector<int16_t>;
struct Sink {
    HANDLE first = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE proceed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE closed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE tick = nullptr;
    PCM samples;
    bool hold = false;
    DWORD rate = SCSoundRate;
    int opened = 0;
    void start(bool pause = false, DWORD expectedRate = SCSoundRate) {
        samples.clear();
        hold = pause;
        rate = expectedRate;
    }
};
Sink sink;
MMRESULT open(HWAVEOUT *out, UINT, const WAVEFORMATEX *f, DWORD_PTR callback, DWORD_PTR, DWORD flags) {
    if (!out || !callback || flags != CALLBACK_EVENT || f->wFormatTag != WAVE_FORMAT_PCM ||
        f->nChannels != 1 || f->nSamplesPerSec != sink.rate || f->nAvgBytesPerSec != 2 * sink.rate ||
        f->wBitsPerSample != 16 || f->nBlockAlign != 2)
        return MMSYSERR_INVALPARAM;
    ++sink.opened;
    sink.tick = reinterpret_cast<HANDLE>(callback);
    *out = reinterpret_cast<HWAVEOUT>(&sink);
    return MMSYSERR_NOERROR;
}
MMRESULT prepare(HWAVEOUT, WAVEHDR *part, UINT) {
    part->dwFlags |= WHDR_PREPARED;
    return MMSYSERR_NOERROR;
}
MMRESULT write(HWAVEOUT dev, WAVEHDR *part, UINT) {
    if (dev != reinterpret_cast<HWAVEOUT>(&sink) || !(part->dwFlags & WHDR_PREPARED) ||
        !part->lpData || (sink.rate == 32000 ? part->dwBufferLength != 1280
                                           : part->dwBufferLength != 480 && part->dwBufferLength != 960))
        return MMSYSERR_INVALPARAM;
    const auto *samples = reinterpret_cast<int16_t *>(part->lpData);
    const bool first = sink.samples.empty();
    sink.samples.insert(sink.samples.end(), samples, samples + part->dwBufferLength / 2);
    if (first && sink.hold) {
        SetEvent(sink.first);
        if (WaitForSingleObject(sink.proceed, 10000) != WAIT_OBJECT_0)
            return MMSYSERR_ERROR;
    }
    part->dwFlags |= WHDR_DONE;
    SetEvent(sink.tick);
    return MMSYSERR_NOERROR;
}
MMRESULT reset(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT unprepare(HWAVEOUT, WAVEHDR *part, UINT) {
    part->dwFlags = 0;
    return MMSYSERR_NOERROR;
}
MMRESULT close(HWAVEOUT) {
    SetEvent(sink.closed);
    return MMSYSERR_NOERROR;
}
} // namespace capture

// Substitute only the physical endpoint. The real mixer, workers, queues,
// event waits, retry logic, sample selection and volume ramps all run.
#define waveOutOpen capture::open
#define waveOutPrepareHeader capture::prepare
#define waveOutWrite capture::write
#define waveOutReset capture::reset
#define waveOutUnprepareHeader capture::unprepare
#define waveOutClose capture::close
#include "../../Windows/App/Foley.cpp"
#include "../../Windows/App/Voice.cpp"
#undef waveOutOpen
#undef waveOutPrepareHeader
#undef waveOutWrite
#undef waveOutReset
#undef waveOutUnprepareHeader
#undef waveOutClose

namespace win::sounds {
Library &Library::here() {
    static Library instance((updates::Path(folderOf(thisFile())) / L"Tests.local" /
                             (L"Audio-" + updates::freshId())).wstring());
    return instance;
}
} // namespace win::sounds

namespace {
using namespace win;
using capture::sink;
int checked = 0;
void verify(bool ok, const char *label) {
    ++checked;
    if (!ok) throw std::runtime_error(label);
}
void waitFor(HANDLE event) {
    verify(WaitForSingleObject(event, 15000) == WAIT_OBJECT_0, "worker timed out");
}
void same(const capture::PCM &reference) {
    verify(sink.samples.size() >= reference.size(), "missing output frames");
    verify(std::equal(reference.begin(), reference.end(), sink.samples.begin()), "rendered PCM changed");
    verify(std::all_of(sink.samples.begin() + reference.size(), sink.samples.end(),
                       [](int sample) { return !sample; }), "unexpected output after clip");
}
void gain(const capture::PCM &reference, int block) {
    verify(sink.samples.size() >= reference.size(), "gain output was truncated");
    verify(std::equal(reference.begin(), reference.begin() + block, sink.samples.begin()),
           "first buffer has initial gain");
    int maximum = 0;
    for (size_t i = 2 * size_t(block); i < reference.size(); ++i)
        maximum = std::max(maximum, int(std::abs(std::lround(.25 * reference[i]) - sink.samples[i])));
    verify(maximum <= 1, "live volume change must affect the next buffers");
}
void silentAfter(size_t frames) {
    verify(sink.samples.size() >= frames, "fade stopped before completion");
    verify(std::all_of(sink.samples.begin() + frames, sink.samples.end(),
                       [](int sample){return sample == 0;}), "audio outlived stop fade");
}
void effects() {
    const auto bank = Foley::bank();
    verify(!Foley::play(Noise::Paw, 0) && sink.opened == 0, "mute must not start a worker");
    for (int n = 1; n < int(Noise::Count); ++n)
        for (int take = 0; take < SCSoundTakes; ++take) {
            sink.start();
            verify(Foley::play(Noise(n), 1, true), "start effect");
            waitFor(sink.closed);
            same(Foley::sample(Noise(n), take, bank));
            Foley::quiet(true); // clear only the editor's clock, preserving the next take
        }
    sink.start(true);
    verify(Foley::play(Noise::Spin, 1, true), "render live effect");
    waitFor(sink.first);
    Foley::level(.25);
    SetEvent(sink.proceed);
    waitFor(sink.closed);
    gain(Foley::sample(Noise::Spin, 0, bank), 240);
    Foley::quiet(true);
    sink.start(true);
    verify(Foley::play(Noise::Spin, 1, true), "render stopped effect");
    waitFor(sink.first);
    Foley::quiet();
    SetEvent(sink.proceed);
    waitFor(sink.closed);
    silentAfter(240 + 480);
    std::puts("PASS 117 waveOut effect streams, live gain, 20 ms effect fade, mute while idle");
    std::fflush(stdout);
}
void voices() {
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(1), sc_destroy);
    Voice player;
    int count = 0;
    for (auto family : families) {
        const auto pet = CatFile::named(speciesInfo(family).favorite)->open();
        verify(pet && pet->family == family, "open actor for voice");
        sc_use_model(engine.get(), pet->motion());
        player.match(pet, 1);
        for (bool call : {true, false}) {
            SCOutput f{};
            f.clip = call ? SCMeow : SCPurr;
            f.cue = Voice::cueFor(family, call);
            const int before = sink.opened;
            player.react(f, engine.get(), false);
            verify(sink.opened == before, "silent voice trigger");
            player.quiet();
            sink.start(false, f.cue == SCVoiceMeow ? 32000 : SCSoundRate);
            player.react(f, engine.get(), true, 1);
            waitFor(sink.closed);
            if (f.cue == SCVoiceMeow) {
                auto original = Voice::wave(Resource::find(L"MEOW", L"WAVE"));
                balance(original.samples, false);
                same(original.samples);
            } else {
                same(Voice::sample(*pet, f.cue, 1, Foley::bank()).samples);
            }
            ++count;
        }
    }
    const auto cat = CatFile::named(L"Shadow")->open();
    sc_use_model(engine.get(), cat->motion());
    player.match(cat, 1);
    SCOutput f{};
    f.clip = f.cue = SCVoicePurr;
    for (const bool stop : {false, true}) {
        sink.start(true);
        player.react(f, engine.get(), true, 1);
        waitFor(sink.first);
        player.level(stop ? 0 : .25);
        SetEvent(sink.proceed);
        waitFor(sink.closed);
        if (stop) silentAfter(480 + 1440);
        else gain(Voice::sample(*cat, SCVoicePurr, 1, Foley::bank()).samples, 480);
    }
    verify(count == 28, "both cues of every family");
    std::puts("PASS 28 waveOut animal voice streams, live gain, 60 ms purr fade, muted calls");
}
void replacements() {
    using namespace sounds;
    auto &library = Library::here();
    const auto design = L"custom-cc35e800-a85e-4744-aee3-1bd528381361";
    Samples wave(5760, 8000);
    wave.front() = wave.back() = 0;
    const auto expect = [&](int level) {
        Samples wanted(wave.size(), int16_t(level));
        wanted.front() = wanted.back() = 0;
        waitFor(sink.closed);
        same(wanted);
    };
    Foley::quiet();
    for (int i = 1; i < int(Noise::Count); ++i) {
        const auto cue = Cue::effect(Noise(i));
        library.replace({}, cue, wave, L"Pulse.wav");
        library.volume(design, cue, 25);
        sink.start();
        verify(Foley::play(Noise(i), .5, false, .5, design), "per-pet effect");
        expect(500);
        Foley::quiet();
        sink.start();
        verify(Foley::play(Noise(i), .5, false, .5, L"Shadow"), "global effect");
        expect(2000);
        Foley::quiet();
    }
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(7), sc_destroy);
    Voice player;
    for (auto family : families) {
        const auto cat = CatFile::named(speciesInfo(family).favorite)->open();
        verify(cat && cat->movement() == family, "voice guide");
        sc_use_model(engine.get(), cat->motion());
        for (bool call : {false, true}) {
            SCOutput f{};
            f.clip = call ? SCMeow : SCPurr;
            f.cue = Voice::cueFor(family, call);
            const auto cue = Cue::voice(family, f.cue);
            library.replace({}, cue, wave, L"Voice.wav");
            library.volume(design, cue, 25);
            for (const bool individual : {true, false}) {
                player.match(cat, 1, individual ? design : cat->name);
                player.quiet();
                sink.start();
                player.react(f, engine.get(), true, .5, .5);
                expect(individual ? 500 : 2000);
            }
        }
    }
    auto clip = std::make_shared<Voice::Sound>();
    clip->samples = wave;
    const int before = sink.opened;
    verify(!Voice::preview(clip, 0) && sink.opened == before, "preview honors mute");
    sink.start(true);
    verify(Voice::preview(clip, 1), "explicit preview");
    waitFor(sink.first);
    verify(Voice::previewing(), "preview started");
    Voice::stopPreview();
    SetEvent(sink.proceed);
    waitFor(sink.closed);
    silentAfter(480 + 1440);
    verify(!Voice::previewing(), "preview cancellation");
    clip->samples.resize(maxFrames + 1);
    verify(!Voice::preview(clip, 1), "preview duration limit");
    std::puts("PASS replacement playback, 39 effects and 28 calls at both scopes, gain, explicit preview, mute and stop");
}
} // namespace
int wmain() {
    try {
        verify(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "initialize COM");
        effects();
        voices();
        replacements();
        CoUninitialize();
        std::printf("PASS %d simulated output checks, %d opens, no physical device\n", checked, sink.opened);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checked, e.what());
        return 1;
    }
}
