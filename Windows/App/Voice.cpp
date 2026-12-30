#include "Voice.hpp"
#include "SoundLibrary.hpp"
#include <mmsystem.h>

namespace win {
namespace {
constexpr double rate = SCSoundRate;
/// Plays one sound after the other, in a thread that sleeps when there is none. Windows' own call for
/// this can only break off, which clicks.
class Speaker {
    std::mutex lock;
    std::shared_ptr<const Voice::Sound> wanted;
    std::atomic<double> volume{1};
    double trim = 1;
    bool busy = false;
    HANDLE thread = nullptr;
    std::atomic<bool> fading{false};
    const HANDLE bell = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    static DWORD WINAPI run(void *raw) {
        auto &me = *static_cast<Speaker *>(raw);
        for (;;) {
            std::shared_ptr<const Voice::Sound> s;
            double loud = 1;
            {
                const std::lock_guard<std::mutex> hold(me.lock);
                s = std::exchange(me.wanted, nullptr), loud = me.trim;
                me.busy = s != nullptr;
                if (s)
                    me.fading = false;
            }
            if (s)
                me.perform(*s, loud);
            else
                WaitForSingleObject(me.bell, INFINITE);
        }
    }
    void perform(const Voice::Sound &s, double strength) {
        double loud = volume.load() * strength;
        WAVEFORMATEX f{WAVE_FORMAT_PCM, WORD(s.channels), DWORD(s.rate), DWORD(s.rate * s.channels * 2), WORD(s.channels * 2), 16, 0};
        const HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HWAVEOUT out = nullptr;
        if (waveOutOpen(&out, WAVE_MAPPER, &f, DWORD_PTR(done), 0, CALLBACK_EVENT) == MMSYSERR_NOERROR) {
            // Four pieces of 20 ms go round and round.
            const size_t piece = size_t(s.rate / 50) * size_t(s.channels);
            vector<int16_t> room(piece * 4);
            WAVEHDR head[4]{};
            size_t at = 0;
            double left = 1;
            bool more = true;
            const auto write = [&](int i) {
                int16_t *to = &room[piece * size_t(i)];
                const double target = volume.load() * strength;
                more = more && Voice::next(s, at, loud, fading, left, to, piece, target);
                loud = target;
                return more && waveOutWrite(out, &head[i], sizeof head[i]) == MMSYSERR_NOERROR;
            };
            int going = 0;
            for (int i = 0; i < 4; i++) {
                head[i].lpData = reinterpret_cast<LPSTR>(&room[piece * size_t(i)]), head[i].dwBufferLength = DWORD(piece * 2);
                waveOutPrepareHeader(out, &head[i], sizeof head[i]);
            }
            bool waits[4]{};
            for (int i = 0; i < 4; i++)
                going += waits[i] = write(i);
            // A device that was unplugged may never say that it is done.
            while (going > 0 && WaitForSingleObject(done, 1500) == WAIT_OBJECT_0)
                for (int i = 0; i < 4; i++)
                    if (waits[i] && (head[i].dwFlags & WHDR_DONE))
                        going += (waits[i] = write(i)) - 1;
            waveOutReset(out);
            for (auto &h : head)
                waveOutUnprepareHeader(out, &h, sizeof h);
            waveOutClose(out);
        }
        CloseHandle(done);
    }

  public:
    static Speaker &here() {
        static auto *one = new Speaker; // until the program ends
        return *one;
    }
    static Speaker &audition() {
        // The Settings player must never take over a purr or queue a late
        // preview behind a desktop sound. It has its own stop and gain.
        static auto *one = new Speaker;
        return *one;
    }
    bool active() {
        const std::lock_guard<std::mutex> hold(lock);
        return wanted || (busy && !fading);
    }
    /// While there is one already, only what belongs right behind it still comes.
    bool play(const std::shared_ptr<const Voice::Sound> &s, double how, double strength, bool behind) {
        if (!s || s->samples.empty() || !bell)
            return false;
        const std::lock_guard<std::mutex> hold(lock);
        if (busy && !behind && !fading)
            return false;
        if (!thread)
            thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
        if (!thread)
            return false;
        wanted = s;
        volume = how;
        trim = strength;
        busy = true;
        SetEvent(bell);
        return true;
    }
    void level(double how) { volume = how; }
    void fade() {
        const std::lock_guard<std::mutex> hold(lock);
        wanted = nullptr;
        fading = true;
    }
};
/// A hollow that something rings in, such as a throat.
struct Resonance {
    double a = 0, b = 0;
    double sample(double source, double centre, double width) {
        const double r = std::exp(-pi * width / rate), c = 2 * pi * centre / rate;
        const double next = 2 * r * std::cos(c) * a - r * r * b + source * (1 - r) * std::sin(c);
        b = a;
        return a = next;
    }
};
} // namespace

/// A little pressure, a rough source that vibrates, and three hollows that change give a short
/// yap. Breath alone makes the huffs of a play bow.
Voice::Sound Voice::puppy(bool bark, const wstring &name, double speed) {
    static const std::map<wstring, double> voices{{L"Bruno", .72}, {L"Frankie", 1.11}, {L"Koda", .86}, {L"Pepper", 1.06}, {L"Sunny", .91},
                                                  {L"Ranger", .81}, {L"Dash", .955}, {L"Bean", .901}, {L"Yuzu", 1.071}, {L"Fifi", 1.16},
                                                  {L"Pretzel", 1.11}, {L"Schnitzel", 1.04}, {L"Flynn", 1.04}, {L"Onyx", .86}, {L"Skye", 1.02}, {L"Kodiak", .77}};
    const auto known = voices.find(name);
    const double voice = known == voices.end() ? 1 : known->second;
    // It follows his mouth. How high it is doesn't change with how fast he moves.
    const double tempo = std::clamp(speed, .5, 2.);
    const int length = int(rate * (bark ? .96 : 1.66) / tempo);
    vector<double> samples(size_t(length), 0.);
    uint32_t seed = 0x836b1;
    const auto noise = [&] {
        seed = 1664525u * seed + 1013904223u;
        return double(seed) / 2147483648. - 1;
    };
    const auto pulse = [&](double at, double seconds, double pitch, double strength) {
        Resonance throat, muzzle, air;
        double cycle = 0, jitter = 0, last = 0, flutter = 0;
        const int from = int(at * rate / tempo), count = std::min(length - from, int(seconds * rate / std::max(.86, tempo)));
        for (int j = 0; j < count; j++) {
            const double u = double(j) / count, t = j / rate;
            const double open = std::exp(-std::pow((u - .265) * 4.2, 2));
            const double start = std::min(1., u * (bark ? 8.7 : 5.6));
            const double envelope = start * std::pow(1 - u, bark ? 1.65 : 1.36) * std::min(1., (1 - u) * 6);
            const double breath = noise();
            flutter += (breath - flutter) * .07;
            cycle += pitch * voice * (.86 + .37 * open - .27 * u + jitter + .05 * std::sin(159 * t)) / rate;
            if (cycle >= 1) {
                cycle -= 1;
                jitter = noise() * .083;
            }
            const double voiced = std::pow(std::max(0., std::sin(cycle * 2 * pi)), 3.);
            const double raw = bark ? voiced * (1 + .6 * flutter) + breath * (.055 + .25 * u) : .24 * breath + flutter * .64 + .135 * voiced * open;
            const double source = raw - (bark ? .81 : .05) * last;
            last = raw;
            const double a = throat.sample(source, (588 + 290 * open) * voice, bark ? 306 : 530);
            const double b = muzzle.sample(source, (1198 + 332 * open) * std::sqrt(voice), 481);
            const double c = air.sample(source, 2640 - 525 * u, 740);
            const double colour = bark ? 1.12 * a + .67 * b + .21 * c : 1.14 * a + .63 * b + .13 * c;
            samples[size_t(from + j)] += (bark ? std::tanh(6.4 * colour) : colour) * envelope * strength;
        }
    };
    if (bark) {
        pulse(.119, .27, 403, 1);
        pulse(.482, .31, 355, .83);
    } else {
        pulse(.18, .197, 185, .90);
        pulse(.469, .235, 203, 1);
        pulse(.96, .178, 196, .74);
        pulse(1.21, .251, 179, .84);
    }
    double loudest = .001;
    for (const double s : samples)
        loudest = std::max(loudest, std::abs(s));
    const double gain = (bark ? 3120. : 1450.) / loudest;
    Sound made{int(rate), 1, {}};
    for (const double s : samples)
        made.samples.push_back(int16_t(std::lround(s * gain)));
    return made;
}
// Match WildVoice.swift. Gestures control the spacing of the notes, while
// the animal's own pitch stays the same at different movement speeds.
Voice::Sound Voice::wild(int cue, const wstring &name, double speed) {
    const bool call = cue == SCVoiceYip || cue == SCVoiceSniff || cue == SCVoiceTwitter || cue == SCVoiceChitter ||
                      cue == SCVoiceWhistle || cue == SCVoiceDook || cue == SCVoiceHowl || cue == SCVoiceGrunt;
    const bool longPet = cue == SCVoiceTrill || cue == SCVoicePatter || cue == SCVoicePeep || cue == SCVoiceRustle ||
                         cue == SCVoiceHuff || cue == SCVoiceHum;
    const double duration = call ? 1.10 : longPet ? 2.60 : 2.18;
    const double tempo = std::clamp(speed, .5, 2.);
    const int length = int(rate * duration / tempo);
    vector<double> signal(size_t(length), 0.);
    uint32_t seed = 0x39a285;
    const auto in = [&](std::initializer_list<const wchar_t *> names) {
        return std::find(names.begin(), names.end(), name) != names.end();
    };
    const double pitch = in({L"Dune", L"Button", L"Pip", L"Radar", L"Pearl", L"Kelp"}) ? 1.115 :
                         in({L"Hazel", L"Petal", L"Nibbles", L"Wisp", L"Pecan"}) ? 1.12 :
                         in({L"Timber", L"Fudge", L"Stripe", L"Honey"}) ? .91 : in({L"Bjorn", L"Nova"}) ? .83 :
                         in({L"Frost", L"Cloud", L"Cedar", L"Nutmeg", L"Freckles", L"Birch"}) ? 1.06 :
                         in({L"Cinder", L"Maple", L"Saffron", L"Ash", L"Thistle", L"Rowan"}) ? .884 :
                         in({L"Truffle", L"Sage"}) ? .957 : in({L"Churro", L"Skipper"}) ? .917 : 1;
    const auto note = [&](double at, double duration, double hz, double gain) {
        const int first = int(at * rate / tempo);
        const int count = std::min(length - first, int(duration * rate / std::max(.83, tempo)));
        double low = 0, smooth = 0, phase = 0, last = 0;
        for (int j = 0; j < count; ++j) {
            const double t = j / rate, u = double(j) / count;
            seed = seed * 1664525u + 1013904223u;
            const double air = double(seed) / 2147483648. - 1;
            low += (air - low) * .47;
            smooth += (low - smooth) * .13;
            const double snuff = low - smooth, warm = std::sin(pi * u);
            double value;
            if (cue == SCVoiceYip || cue == SCVoiceChuckle) {
                const double bend = std::exp(-std::pow((u - .31) * 4.3, 2));
                const double quiver = .023 * std::sin(189 * t) + .055 * smooth;
                const double rise = cue == SCVoiceYip ? .44 : .23;
                phase += 2 * pi / rate * hz * pitch * (.88 + rise * bend - .29 * u + quiver);
                const double tone = std::sin(phase) + .49 * std::sin(2 * phase + .31) + .16 * std::sin(3 * phase);
                const double rattle = cue == SCVoiceChuckle ? .27 * std::sin(145 * t) : .075 * std::sin(101 * t);
                value = (tone * (.84 + rattle) + snuff * (.63 - .46 * bend)) * std::min(1., u * 8.5) *
                        std::pow(1 - u, 1.54) * std::min(1., (1 - u) * 9);
            } else if (cue == SCVoiceTwitter || cue == SCVoiceTrill) {
                const bool trill = cue == SCVoiceTrill;
                const double glide = .84 + .35 * warm - .13 * u, ripple = std::sin(2 * pi * (trill ? 21 : 13) * t);
                phase += 2 * pi / rate * hz * pitch * (glide + .039 * ripple + .021 * smooth);
                const double flute = std::sin(phase) + .21 * std::sin(2 * phase + .5) + .048 * std::sin(3 * phase);
                const double breath = trill ? .42 + .22 * ripple : .66 + .048 * ripple;
                value = (flute * breath + .27 * snuff) * std::pow(warm, 1.25) * (1.2 - .66 * u);
            } else if (cue == SCVoiceHowl || cue == SCVoiceGrunt || cue == SCVoiceHum) {
                const double lift = cue == SCVoiceHowl ? .38 * (1 - std::exp(-11 * u)) - .32 * u * u * u : .08 * std::sin(7 * u);
                const double rough = cue == SCVoiceHowl ? .014 : .054;
                phase += 2 * pi / rate * hz * pitch * (1 + lift + rough * std::sin(32 * t) + .023 * low);
                const double open = std::sin(phase) + .36 * std::sin(2 * phase + .2) + .18 * std::sin(3 * phase + .5);
                const double throat = cue == SCVoiceGrunt ? .38 * std::sin(phase / 2) + .7 * low : .12 * low;
                value = (open + throat + .16 * snuff) * std::pow(warm, cue == SCVoiceGrunt ? .63 : 1.34);
            } else if (cue == SCVoiceHuff) {
                phase += 2 * pi / rate * pitch * hz * (1.23 - .52 * u);
                value = (.16 * std::sin(phase) + .79 * snuff + 1.1 * smooth) * warm * (1.45 - u);
            } else if (cue == SCVoiceWhistle || cue == SCVoicePeep) {
                const double glide = .83 + .31 * warm + .016 * std::sin(92 * t) + .017 * smooth;
                phase += 2 * pi / rate * hz * pitch * glide;
                const double lip = std::sin(phase) + .16 * std::sin(2 * phase + .3) + .059 * std::sin(3 * phase);
                value = (lip + .37 * snuff) * std::pow(warm, cue == SCVoicePeep ? 1.8 : .91);
            } else if (cue == SCVoiceDook) {
                const double chirr = 1.04 + .14 * std::sin(23 * t) - .36 * u + .014 * low;
                phase += 2 * pi / rate * hz * pitch * chirr;
                const double chord = std::sin(phase) + .68 * std::sin(2 * phase + .49) + .21 * std::sin(3 * phase);
                value = (chord + .62 * low) * std::min(1., t * 239) * std::pow(1 - u, 1.43);
            } else if (cue == SCVoiceRustle) {
                const double shuffle = .55 + .25 * std::sin(93 * t) + .2 * std::sin(27 * t);
                value = (snuff + 2.7 * smooth + .057 * std::sin(2 * pi * hz * t)) * warm * shuffle;
            } else if (cue == SCVoiceChitter) {
                const double flutter = std::sin(pi * 67 * t);
                phase += 2 * pi / rate * hz * pitch * (1.32 - .65 * u + .08 * flutter + .061 * low);
                const double reed = std::sin(phase) + .44 * std::sin(2 * phase) + .22 * std::sin(3 * phase + .8);
                value = (reed + .58 * low) * (.62 + .33 * flutter) * std::min(1., 14 * u) * std::pow(1 - u, 1.28);
            } else if (cue == SCVoicePatter) {
                phase += 2 * pi / rate * hz * pitch * (.72 + .89 * std::exp(-54 * t));
                const double contact = (.68 * std::sin(phase) + .42 * low) * std::exp(-48 * t);
                value = std::min(1., t * 680) * (contact + (.34 * snuff + .72 * smooth) * warm);
            } else if (cue == SCVoiceSniff) {
                const double resonance = std::sin(t * 2 * pi * hz * pitch);
                value = (.72 * snuff + smooth * 1.33 + .027 * resonance) * std::pow(warm, 1.64);
            } else {
                phase += 2 * pi / rate * (hz * pitch + 142 * std::exp(-156 * t));
                const double body = std::sin(phase) + .28 * std::sin(1.94 * phase);
                value = std::min(1., t * 610) * (body * std::exp(-35 * t) + 1.13 * low * std::exp(-107 * t) + smooth * warm * .44);
            }
            last += (value - last) * (cue == SCVoiceSniff ? .49 : .74);
            signal[size_t(first + j)] += gain * last * std::min(1., double(count - 1 - j) / 92);
        }
    };
    double level;
    switch (cue) {
    case SCVoiceHowl: note(.125, .87, 385, 1); level = 1590; break;
    case SCVoiceHuff: note(.48, .34, 174, 1); note(1.31, .50, 146, .79); level = 1200; break;
    case SCVoiceGrunt: note(.195, .255, 134, 1); note(.54, .324, 105, .8); level = 1670; break;
    case SCVoiceHum: note(.6, .72, 118, .73); note(1.48, .69, 107, 1); level = 1160; break;
    case SCVoiceWhistle:
        note(.154, .362, 833, 1); note(.547, .269, 1045, .76);
        level = 1590;
        break;
    case SCVoicePeep:
        note(.626, .248, 654, .74); note(1.41, .296, 572, .86);
        level = 1220;
        break;
    case SCVoiceDook:
        note(.143, .147, 415, 1); note(.343, .161, 474, .9);
        note(.611, .163, 418, .88); note(.799, .114, 359, .69);
        level = 1720;
        break;
    case SCVoiceRustle:
        note(.394, .661, 172, .87); note(1.283, .643, 183, 1);
        level = 1460;
        break;
    case SCVoiceTwitter:
        note(.197, .208, 1044, .79); note(.486, .293, 874, 1);
        level = 1630;
        break;
    case SCVoiceTrill:
        note(.550, .491, 483, .91); note(1.516, .533, 405, 1);
        level = 1450;
        break;
    case SCVoiceChitter:
        note(.183, .161, 611, .94); note(.370, .206, 697, 1); note(.689, .254, 482, .86);
        level = 1910;
        break;
    case SCVoicePatter:
        note(.662, .253, 297, .76); note(1.013, .242, 246, 1);
        note(1.382, .277, 307, .82); note(1.757, .329, 228, .79);
        level = 1520;
        break;
    case SCVoiceYip:
        note(.213, .261, 745, 1); note(.51, .268, 614, .85);
        level = 2260;
        break;
    case SCVoiceChuckle:
        note(.467, .214, 402, .74); note(.644, .215, 531, 1); note(.803, .232, 417, .79);
        note(1.519, .196, 492, .83); note(1.708, .241, 371, .71);
        level = 1580;
        break;
    case SCVoiceSniff:
        note(.204, .158, 330, 1); note(.485, .146, 390, .82); note(.727, .129, 317, .57);
        level = 1250;
        break;
    case SCVoiceThump:
        note(.446, .221, 104, .88); note(.602, .174, 135, .66); note(1.56, .243, 97, 1);
        level = 1590;
        break;
    default: return {};
    }
    double loudest = .001;
    for (double value : signal)
        loudest = std::max(loudest, std::abs(value));
    const double gain = level / loudest;
    Sound sound;
    sound.samples.reserve(size_t(length));
    for (double value : signal)
        sound.samples.push_back(int16_t(std::lround(value * gain)));
    return sound;
}

/// It lies beside his movements, and is as long as they are.
Voice::Sound Voice::purr(const Cat &who, double speed) {
    Sound s{SCPurrSampleRate, 1, {}};
    if (const int32_t n = sc_model_purr(who.motion(), speed, nullptr, 0); n > 0) {
        s.samples.resize(size_t(n));
        sc_model_purr(who.motion(), speed, s.samples.data(), n);
    }
    return s;
}
Voice::Sound Voice::wave(const Resource &r) {
    Sound s;
    s.samples.clear();
    const auto word = [&](size_t at, int bytes) {
        uint32_t v = 0;
        std::memcpy(&v, r.data + at, size_t(bytes));
        return v;
    };
    if (!r || r.size < 44 || std::memcmp(r.data, "RIFF", 4) || std::memcmp(r.data + 8, "WAVE", 4))
        return s;
    bool format = false;
    for (size_t at = 12; at + 8 <= r.size;) {
        const uint32_t size = word(at + 4, 4);
        if (size > r.size - at - 8) return {};
        if (!std::memcmp(r.data + at, "fmt ", 4) && size >= 16) {
            if (word(at + 8, 2) != 1 || word(at + 22, 2) != 16)
                return s;
            s.channels = int(word(at + 10, 2)), s.rate = int(word(at + 12, 4));
            format = s.channels == 1 && s.rate >= 8000 && s.rate <= 96000;
        } else if (!std::memcmp(r.data + at, "data", 4) && format && size > 0 && !(size % 2)) {
            s.samples.resize(size / 2);
            std::memcpy(s.samples.data(), r.data + at + 8, s.samples.size() * 2);
            break;
        }
        at += 8 + size_t(size) + (size & 1);
    }
    return s;
}
bool Voice::next(const Sound &s, size_t &at, double volume, bool fading, double &left, int16_t *out,
                 size_t count, double target) {
    if (at >= s.samples.size() || left <= 0 || !out || !count || s.channels < 1 || s.rate < 1)
        return false;
    const double less = 1 / (.06 * s.rate);
    const double step = target >= 0 ? (target - volume) / std::max<size_t>(1, count / s.channels) : 0;
    for (size_t i = 0; i < count; i++) {
        out[i] = at < s.samples.size() ? int16_t(std::lround(s.samples[at++] * volume * left)) : int16_t(0);
        if ((i + 1) % size_t(s.channels) == 0) {
            volume += step;
            if (fading)
                left = std::max(0., left - less);
        }
    }
    return true;
}

void Voice::match(const CatRef &who, double how, const wstring &design) {
    const auto &key = design.empty() && who ? who->name : design;
    if (pet && who && pet->body == who->body && speed == how && owner == key &&
        pet->movement() == who->movement())
        return;
    if (pet)
        quiet();
    pet = who;
    owner = key;
    speed = how;
    loud = soft = nullptr;
    purring = nullptr;
    hearing.clear();
}
void Voice::react(const SCOutput &f, const SCCompanion *from, bool allowed, double volume, double trim) {
    if (!from)
        return;
    allowed = allowed && std::isfinite(volume) && volume > 0 && std::isfinite(trim) && trim > 0;
    if (hearing.size() >= 8 && !hearing.count(from))
        hearing.clear();
    const Noise noise = hearing[from].listen(f, from, allowed);
    if (noise != Noise::None)
        Foley::play(noise, volume, false, trim, owner);
    // Another pet on the same page cannot stop this one's purr.
    if (purring == from && (f.clip != SCPurr || !allowed)) {
        purring = nullptr;
        Speaker::here().fade();
    }
    if (!allowed || f.cue < 0)
        return;
    if (f.cue == SCVoicePurr)
        purring = from;
    say(f.cue, volume, trim);
}

int Voice::cueFor(SCSpecies family, bool calls) {
    constexpr int call[] = {SCVoiceMeow, SCVoiceBark, SCVoiceYip, SCVoiceSniff, SCVoiceTwitter, SCVoiceChitter, SCVoiceWhistle, SCVoiceDook,
                            SCVoiceChitter, SCVoiceSniff, SCVoiceTwitter, SCVoiceWhistle, SCVoiceHowl, SCVoiceGrunt};
    constexpr int gentle[] = {SCVoicePurr, SCVoicePant, SCVoiceChuckle, SCVoiceThump, SCVoiceTrill, SCVoicePatter, SCVoicePeep, SCVoiceRustle,
                              SCVoiceTwitter, SCVoiceRustle, SCVoicePeep, SCVoiceTrill, SCVoiceHuff, SCVoiceHum};
    static_assert(std::size(call) == std::size(families) && std::size(gentle) == std::size(families));
    if (size_t(family) >= std::size(call))
        return -1;
    return calls ? call[family] : gentle[family];
}

Voice::Sound Voice::sample(const Cat &pet, int cue, double speed, Resource bank) {
    const auto family = pet.movement();
    if (cue < 0 || !std::isfinite(speed) || size_t(family) >= std::size(families))
        return {};
    const bool calls = cue == cueFor(family, true);
    if (!calls && cue != cueFor(family, false))
        return {};
    // The original cat call keeps its own recording rate, pitch and timing.
    // Use the bank only if its separate WAVE resource is unavailable.
    const bool meow = family == SCSpeciesCat && cue == SCVoiceMeow;
    if (meow) {
        auto original = wave(Resource::find(L"MEOW", L"WAVE"));
        if (!original.samples.empty()) {
            balance(original.samples, false);
            return original;
        }
    }
    // Keep an imported model's voice tied to the selected motion guide,
    // never to the owner's display name or the name in a recipe.
    const wstring actor = family == pet.family ? pet.name : speciesInfo(family).favorite;
    Sound sound;
    if (bank && bank.size <= INT32_MAX) {
        const auto name = narrow(actor);
        const auto read = [&](int16_t *data, int capacity) {
            return sc_sound_voice(bank.data, int32_t(bank.size), family, cue, meow ? nullptr : name.c_str(),
                                  meow ? 1. : speed, data, capacity);
        };
        const int n = read(nullptr, 0);
        if (n > 0 && n <= SCSoundRate * 6) {
            sound.rate = SCSoundRate;
            sound.samples.resize(size_t(n));
            if (read(sound.samples.data(), n) != n)
                sound.samples.clear();
        }
    }
    if (sound.samples.empty()) {
        if (woodland(family))
            sound = wild(cue, actor, speed);
        else if (family == SCSpeciesDog)
            sound = puppy(calls, actor, speed);
        else if (!calls) {
            if (pet.motion())
                sound = purr(pet, speed);
            if (sound.samples.empty())
                sound = wave(Resource::find(L"PURR", L"WAVE"));
        }
    }
    balance(sound.samples, cue == SCVoicePurr);
    return sound;
}

void Voice::say(int cue, double volume, double trim) {
    if (!pet)
        return;
    const auto family = pet->movement();
    const bool calls = cue == cueFor(family, true);
    if (!calls && cue != cueFor(family, false))
        return;
    const auto entry = sounds::Library::here().playback(owner, sounds::Cue::voice(family, cue));
    if (entry.gain <= 0) return;
    auto &s = calls ? loud : soft;
    if (!entry.custom && !s)
        s = std::make_shared<const Sound>(sample(*pet, cue, speed, Foley::bank()));
    auto clip = entry.custom ? std::make_shared<const Sound>(Sound{sounds::rate, 1, *entry.custom}) : s;
    Speaker::here().play(clip, std::clamp(volume, 0., 1.), std::clamp(trim, 0., 1.) * entry.gain, cue == SCVoicePurr);
}

bool Voice::preview(const std::shared_ptr<const Sound> &clip, double level) {
    stopPreview();
    return std::isfinite(level) && level > 0 && clip && clip->rate > 0 && clip->channels > 0 &&
           clip->samples.size() <= size_t(clip->rate) * clip->channels * 30 &&
           Speaker::audition().play(clip, std::min(1., level), 1., true);
}
void Voice::previewLevel(double level) {
    if (!std::isfinite(level) || level <= 0) stopPreview();
    else Speaker::audition().level(std::min(1., level));
}
bool Voice::previewing() { return Speaker::audition().active(); }
void Voice::stopPreview() { Speaker::audition().fade(); }

void Voice::level(double volume) {
    if (!std::isfinite(volume) || volume <= 0)
        return quiet();
    volume = std::min(volume, 1.);
    Speaker::here().level(volume);
    Foley::level(volume);
}

void Voice::quiet() {
    Speaker::here().fade();
    Foley::quiet();
    purring = nullptr;
    hearing.clear();
}
} // namespace win
