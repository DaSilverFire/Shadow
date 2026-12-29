// Offline detector checks. No audio device, game, files or permission prompts.
// Link with ShadowCore and run without arguments.
#include "ShadowCore.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <vector>

namespace {
constexpr double tau = 6.283185307179586, epoch = 153.125;
constexpr double lockStrength = .62; // one consistent pair of intervals
unsigned checks = 0;
void require(bool ok, const char *message) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "GameRhythm failed: %s\n", message);
        std::exit(1);
    }
}

enum class Sound { kick, negativeClick, spike };
struct Track {
    int rate, channels;
    std::vector<float> pcm;

    Track(int hz, int ch, double seconds)
        : rate(hz), channels(ch), pcm(size_t(std::ceil(hz * seconds)) * ch) {}

    int frame(double t) const { return int(std::lround(t * rate)); }
    void hit(double at, Sound sound, bool invertRight = false) {
        const int start = frame(at);
        const int count = sound == Sound::spike ? 1 : frame(.163);
        for (int j = 0; j < count; ++j) {
            const double t = double(j) / rate;
            double x = -1.;
            if (sound == Sound::kick) {
                // A short beater transient and falling pitch over a resonant drum.
                x = .68 * std::exp(-20 * t) * std::sin(tau * (62 * t + 1.9 * (1 - std::exp(-35 * t))))
                    + .10 * std::exp(-210 * t) * std::sin(tau * 1210 * t);
            } else if (sound == Sound::negativeClick) {
                x = -.46 * std::exp(-800 * t);
            }
            for (int c = 0; c < channels; ++c)
                pcm.at(size_t(start + j) * channels + c) += float(c && invertRight ? -x : x);
        }
    }
};

// Use sample positions to timestamp irregular callback blocks, independently of
// the clock that queries the beat. Every query must be pure, even between blocks.
struct Reader {
    const Track &song;
    std::unique_ptr<SCRhythm, decltype(&sc_rhythm_free)> detector{sc_rhythm_new(), sc_rhythm_free};
    bool jitter;
    int cursor = 0, callbacks = 0;
    double first = -1, locked = -1, peak = 0;
    SCBeat atLock{};

    explicit Reader(const Track &audio, bool irregular = true) : song(audio), jitter(irregular) {
        require(bool(detector), "detector allocation");
    }

    SCBeat through(double seconds) {
        static constexpr int blocks[] = {17, 737, 64, 1, 489, 113, 1024, 159, 991, 3, 223};
        const int end = song.frame(seconds);
        require(cursor <= end && size_t(end) * song.channels <= song.pcm.size(), "valid PCM range");
        while (cursor < end) {
            const int span = jitter ? blocks[callbacks % (sizeof(blocks) / sizeof(blocks[0]))] : 256;
            const int count = std::min(end - cursor, span);
            const auto *input = song.pcm.data() + size_t(cursor) * song.channels;
            cursor += count;
            ++callbacks;
            const double now = double(cursor) / song.rate;
            sc_rhythm_audio(detector.get(), input, count, song.channels, song.rate, epoch + now);
            const auto beat = sc_rhythm_beat(detector.get(), epoch + now);
            require(beat.phase >= 0 && beat.phase < 1 && beat.strength >= 0 && beat.strength <= 1 &&
                    beat.bpm >= 0 && std::isfinite(beat.bpm), "bounded phase, strength and tempo");
            peak = std::max(peak, beat.strength);
            if (first < 0 && beat.strength > 0) first = now;
            if (locked < 0 && beat.strength >= lockStrength) {
                atLock = beat;
                locked = now;
            }
        }
        return sc_rhythm_beat(detector.get(), epoch + double(cursor) / song.rate);
    }
};

// One phase cycle spans alternate feet. An ordinary modulo-one beat error
// would miss an incorrect foot after a dropped beat.
double phaseError(SCBeat beat, double elapsedBeats, double step) {
    return std::abs(std::remainder(2 * beat.phase - elapsedBeats, 2.)) * step;
}

void regular(int hz, double bpm, Sound sound, int channels, bool inverted = false) {
    const double start = .237, step = 60 / bpm, last = start + 10 * step;
    Track song(hz, channels, last + 2.5);
    for (int i = 0; i <= 10; ++i) song.hit(start + i * step, sound, inverted);
    Reader jitter(song), fixed(song, false);
    double worst = 0;
    for (int i = 0; i <= 10; ++i) {
        const double t = start + (i + .18) * step;
        const auto b = jitter.through(t), reference = fixed.through(t);
        require(std::abs(b.bpm - reference.bpm) < 1e-6 &&
                std::abs(std::remainder(b.phase - reference.phase, 1.)) < 1e-6 &&
                std::abs(b.strength - reference.strength) < 1e-6, "partition-independent beat");
        if (i == 0) require(b.strength == 0, "a lone hit is not a tempo");
        if (i < 2) continue;
        require(std::abs(b.bpm - bpm) < .9 && b.strength >= lockStrength, "steady drum tempo");
        worst = std::max(worst, phaseError(b, i + .18, step));
    }
    const double lockError = phaseError(jitter.atLock, (jitter.locked - start) / step, step);
    require(jitter.first >= start + step - .001 && jitter.first < start + step + .040, "second-hit estimate");
    require(jitter.locked >= start + 2 * step - .001 && jitter.locked < start + 2 * step + .040,
            "third-hit lock latency");
    require(std::abs(jitter.atLock.bpm - bpm) < .9 && lockError < .010 && worst < .010, "lock and phase");

    // Continue to deliver actual zeros. Then query again with the stream stopped.
    double previous = 1, decay = -1;
    bool fading = false;
    for (int i = 9; i <= 88; ++i) {
        const double delay = i * .025;
        const auto b = jitter.through(last + delay);
        require(b.strength <= previous + 1e-9, "silence cannot restore a fading beat");
        previous = b.strength;
        if (b.strength > .1 && b.strength < .9) fading = true;
        if (b.strength == 0 && decay < 0) decay = delay;
    }
    require(fading && decay >= step && decay < 2, "gradual decay in silence");
    require(sc_rhythm_beat(jitter.detector.get(), epoch + last + 5).strength == 0, "no stale beat");
    std::printf("%d Hz %dch %s %g BPM: lock %.3fs at %.2f BPM, phase %.2f ms, max %.2f ms, fade %.3fs\n",
                hz, channels, sound == Sound::kick ? "kick" : inverted ? "opposed" : "negative",
                bpm, jitter.locked - start, jitter.atLock.bpm, lockError * 1000, worst * 1000, decay);
}

void transition(int hz, double from, double to, bool drop=false) {
    const double initial = 60 / from, step = 60 / to, change = .2 + 8 * initial;
    constexpr int count = 12;
    Track song(hz, 2, change + count * step + .3);
    for (int i = 0; i <= 8; ++i) if (!drop || i != 5) song.hit(.2 + i * initial, Sound::kick);
    for (int i = 1; i <= count; ++i) song.hit(change + i * step, Sound::kick);
    Reader reader(song);
    require(std::abs(reader.through(change + .04).bpm - from) < .5, "tempo before change");
    int consecutive = 0;
    SCBeat b{};
    double error = 0;
    for (int i = 1; i <= count; ++i) {
        b = reader.through(change + i * step + .04);
        // The 8th interval ended on the same foot that opened the track.
        error = phaseError(b, i + .04 / step, step);
        if (b.strength >= lockStrength && std::abs(b.bpm - to) < 1 && error < .015) ++consecutive;
        else consecutive = 0;
    }
    std::printf("%d Hz %g -> %g BPM: %.2f BPM, phase %.2f ms, settled after %d intervals\n",
                hz, from, to, b.bpm, error * 1000, count + 1 - consecutive);
    require(count + 1 - consecutive <= 4, "relock tempo and alternating feet within four intervals");
}

void syncopation(int hz) {
    Track song(hz, 1, 6);
    // Omit beat 6 and insert an eighth between beats 8 and 9.
    for (int i = 0; i <= 10; ++i)
        if (i != 6) song.hit(.25 + i * .5, Sound::kick);
    song.hit(4.5, Sound::negativeClick);
    Reader reader(song);
    for (int i : {5, 7, 8, 9, 10}) {
        const auto b = reader.through(.25 + i * .5 + .04);
        require(std::abs(b.bpm - 120.) < .8 && phaseError(b, i + .08, .5) < .010,
                "dropped beat and extra click preserve foot and cadence");
    }
}

void controls(int hz) {
    Track song(hz, 1, 4.);
    auto quiet = [&](const char *issue) {
        Reader reader(song);
        reader.through(4);
        require(reader.peak == 0, issue);
    };
    quiet("silence");
    for (int i = 0; i < 7; ++i) song.hit(.25 + .5 * i, Sound::spike);
    quiet("isolated single-sample spikes");
    for (int i = 0; i < 4 * hz; ++i) song.pcm[i] = float(.28 * std::sin(tau * 440 * i / hz));
    quiet("steady tone");
    const float bad = std::numeric_limits<float>::quiet_NaN();
    std::fill(song.pcm.begin(), song.pcm.end(), bad);
    quiet("non-finite samples");
    std::fill(song.pcm.begin(), song.pcm.end(), 0.f);
    song.hit(.25, Sound::negativeClick);
    quiet("single negative click");
    for (int i = 1; i < 7; ++i) song.hit(.25 + .5 * i, Sound::negativeClick);
    Reader reader(song);
    const auto b = reader.through(3.30);
    require(b.strength > .9, "active before reset");
    auto *r = reader.detector.get();
    const float zero = 0;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    sc_rhythm_audio(nullptr, &zero, 1, 1, hz, epoch + 10);
    sc_rhythm_audio(r, nullptr, 1, 1, hz, epoch + 10);
    sc_rhythm_audio(r, &zero, 0, 1, hz, epoch + 10);
    sc_rhythm_audio(r, &zero, 1, 0, hz, epoch + 10);
    sc_rhythm_audio(r, &zero, 1, 1, nan, epoch + 10);
    sc_rhythm_audio(r, &zero, 1, 1, hz, nan);
    const auto same = sc_rhythm_beat(r, epoch + 3.30);
    require(same.strength == b.strength && same.phase == b.phase && same.bpm == b.bpm,
            "malformed buffers cannot disturb the lock");
    require(sc_rhythm_beat(r, nan).strength == 0 && sc_rhythm_beat(r, epoch + 1).strength == 0,
            "invalid or old presentation clock");
    sc_rhythm_audio(r, &zero, 1, 1, hz, epoch + 1);
    require(sc_rhythm_beat(r, epoch + 3.30).strength == 0, "rewind forgets the previous tempo");
    Reader interrupted(song);
    interrupted.through(3.30);
    r = interrupted.detector.get();
    require(sc_rhythm_beat(r, epoch + 4.12).strength > 0, "beat still live before a stream gap");
    sc_rhythm_audio(r, &zero, 1, 1, hz, epoch + 4.12);
    require(sc_rhythm_beat(r, epoch + 4.12).strength == 0, "disconnected audio resets lock");
}
} // namespace

int main() {
    require(sc_rhythm_beat(nullptr, 0).strength == 0, "null detector");
    sc_rhythm_free(nullptr);
    for (int hz : {44100, 48000}) {
        controls(hz);
        for (double tempo : {72., 96., 120., 143., 180.}) regular(hz, tempo, Sound::kick, 2);
        regular(hz, 90, Sound::negativeClick, 1);
        regular(hz, 135, Sound::negativeClick, 2, true);
        syncopation(hz);
        transition(hz, 96, 128);
        transition(hz, 120, 144);
        transition(hz, 144, 120);
        transition(hz, 120, 144, true);
        transition(hz, 120, 180);
        transition(hz, 120, 202);
        transition(hz, 120, 240);
        transition(hz, 180, 100);
        transition(hz, 180, 60);
    }
    std::printf("GameRhythm PASS — %u checks on deterministic PCM\n", checks);
}
