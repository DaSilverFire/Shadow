#include "Foley.hpp"
#include <mmsystem.h>

namespace win {
// A short sound when the paws actually make contact. Running itself stays quiet.
Noise Hearing::accent(int kind, double progress) {
    const double previous = kind == gesture && progress >= at ? at : 0;
    gesture = kind;
    at = progress;
    const auto crossed = [&](double t) { return previous < t && progress >= t; };
    switch (kind) {
    case SCFlourishHook: return crossed(.38) ? Noise::Paw : Noise::None;
    case SCFlourishWave: return crossed(.40) ? Noise::Boop : Noise::None;
    case SCFlourishHop: return crossed(.20) ? Noise::Leap : crossed(.50) ? Noise::Paw : Noise::None;
    case SCFlourishPlay: return crossed(.58) ? Noise::Paws : Noise::None;
    case SCFlourishSneeze: return crossed(.444) ? Noise::Leap : Noise::None;
    case SCFlourishCatch: return crossed(.432) ? Noise::Paws : crossed(.558) ? Noise::Land : Noise::None;
    case SCFlourishKiss: return crossed(.51) ? Noise::Boop : Noise::None;
    case SCFlourishGnarp: return crossed(.39) ? Noise::HighPing : crossed(.59) ? Noise::LowPing : Noise::None;
    case SCFlourishGeeble:
        if (crossed(.26)) return Noise::LowPing;
        return crossed(.46) ? Noise::HighPing : crossed(.724) ? Noise::Land : Noise::None;
    case SCFlourishKeys:
        if (crossed(.188) || crossed(.680)) return Noise::Fifth;
        if (crossed(.270) || crossed(.598)) return Noise::Tonic;
        if (crossed(.352) || crossed(.516)) return Noise::Sixth;
        if (crossed(.434) || crossed(.762)) return Noise::Third;
        return crossed(.846) ? Noise::Chord : Noise::None;
    case SCFlourishBanana: return crossed(.687) ? Noise::Sniff : Noise::None;
    case SCFlourishToast: return crossed(.409) ? Noise::Pop : crossed(.669) ? Noise::Land : Noise::None;
    case SCFlourishWow: return crossed(.48) ? Noise::Boop : Noise::None;
    case SCFlourishFetch: return crossed(.62) ? Noise::Paws : Noise::None;
    case SCFlourishSnoop: return crossed(.522) || crossed(.632) ? Noise::Sniff : Noise::None;
    case SCBrakeFinish: return crossed(.27) ? Noise::Paws : Noise::None;
    case SCSlideFinish: return crossed(.30) ? Noise::Roll : Noise::None;
    case SCBounceFinish: return crossed(.55) ? Noise::Land : Noise::None;
    default: return Noise::None;
    }
}
Noise Hearing::next(const SCOutput &f, bool popped) {
    const int was = std::exchange(last, f.clip), clip = f.clip;
    const double before = std::exchange(phase, f.phase);
    const bool fresh = clip != was;
    if (popped && !std::exchange(burst, popped))
        return Noise::Pop;
    burst = popped;
    if ((clip == SCLeft || clip == SCRight || clip == SCBoth) && f.rings[0].age == 0)
        return f.rings[0].reach > 1 ? Noise::Paws : Noise::Paw;
    if (clip < 0 || clip >= sc_clip_count())
        return Noise::None;
    const double long_ = sc_clip(clip).seconds, now_ = f.phase * long_;
    const auto reached = [&](double at) { return (fresh || before * long_ < at) && now_ >= at; };
    const auto falls = [&](double floor) { return reached(floor) ? Noise::Land : fresh ? Noise::Spin : Noise::None; };
    switch (clip) {
    case SCRoll: return fresh ? Noise::Roll : Noise::None;
    case SCSpin: return falls(1.94);
    case SCTrip: return falls(1.78);
    case SCTeeter: return falls(1.40);
    case SCCoin: return falls(2.16);
    case SCCopter: return falls(2.22);
    case SCTimber: return falls(2.48);
    case SCEat: return reached(.18) ? Noise::Nibble : Noise::None;
    case SCBoop: return reached(.1) ? Noise::Boop : Noise::None;
    case SCLeap:
    case SCPounce: return reached(.065) ? Noise::Leap : Noise::None;
    case SCStretch: return reached(.42) ? Noise::Stretch : Noise::None;
    default: return Noise::None;
    }
}

vector<int16_t> Foley::made(Noise what) {
    static constexpr double lengths[] = {0, .085, .151, .31, .64, .25, .24, .19, .17, .27, .53,
                                         .178, .178, .158, .158, .158, .158, .33, .142};
    static_assert(std::size(lengths) == size_t(Noise::Count));
    if (what <= Noise::None || what >= Noise::Count)
        return {};
    const double pitch = what == Noise::Third ? 329.628 : what == Noise::Fifth ? 391.995 : what == Noise::Sixth ? 440. : 261.626;
    const double duration = lengths[int(what)];
    uint32_t noise = 128397;
    double low = 0, velvet = 0, phase = 0;
    const int count = int(duration * rate);
    vector<int16_t> samples;
    samples.reserve(size_t(count));
    for (int i = 0; i < count; i++) {
        const double t = double(i) / rate, f = t / duration;
        noise = noise * 1664525u + 1013904223u;
        const double air = double(noise) / 2147483648. - 1;
        low += (air - low) * .26;
        velvet += (low - velvet) * .083;
        const auto wave = [&](double frequency) {
            phase += 2 * pi * frequency / rate;
            return std::sin(phase);
        };
        const auto touch = [&](double start, double pitch) {
            const double age = t - start;
            if (age <= 0)
                return 0.;
            const double thud = std::sin(2 * pi * (age * pitch + 2.4 * (1 - std::exp(-68 * age))));
            const double tone = .56 * thud + 1.3 * low + .16 * air;
            return std::min(1., age * 460) * std::exp(-53 * age) * tone;
        };
        const double arch = std::sin(pi * f);
        double raw = 0;
        switch (what) {
        case Noise::Count:
        case Noise::None: break;
        case Noise::LowPing:
        case Noise::HighPing: {
            const double shift = what == Noise::LowPing ? .77 : 1.;
            const double ping = wave(shift * (525 + 371 * std::sin(4.6 * f) + 51 * std::sin(33 * f)));
            raw = 1260 * ping * arch * std::exp(-7 * t);
            break;
        }
        case Noise::Tonic:
        case Noise::Third:
        case Noise::Fifth:
        case Noise::Sixth:
        case Noise::Chord: {
            const double a = 2 * pi * pitch * t;
            const double note = std::sin(a) + .41 * std::sin(2.008 * a) + .17 * std::sin(3.012 * a);
            const double harmony = what == Noise::Chord ? .66 * std::sin(1.5 * a) + .47 * std::sin(2.5 * a) : 0;
            raw = (note + harmony) * 1220 * std::exp((what == Noise::Chord ? -13. : -23.) * t) + 235 * touch(0, 174);
            break;
        }
        case Noise::Sniff: raw = 1760 * (.64 * low + .43 * velvet + .09 * wave(194 + 245 * f)) * std::pow(arch, 2); break;
        case Noise::Paw: raw = 1140 * touch(0, 162); break;
        case Noise::Paws: raw = 1250 * (touch(0, 153) + .84 * touch(.053, 128)); break;
        case Noise::Roll: raw = 1350 * (arch * (.77 + .23 * std::cos(f * 4 * pi))) * (.46 * low + velvet + .09 * wave(180 - 80 * f)); break;
        case Noise::Spin: {
            const double sweep = .65 - .35 * std::cos(2 * pi * (1.9 * f + 1.8 * f * f));
            raw = 1630 * sweep * arch * (.40 * low + .93 * velvet + .09 * wave(185 + 140 * f));
            break;
        }
        case Noise::Land: raw = 1980 * touch(0, 87) + 800 * touch(.079, 114) + 760 * velvet * arch; break;
        case Noise::Pop: {
            const double snap = wave(122 + 748 * std::exp(-44 * t)) * std::exp(-23 * t);
            raw = 2350 * (snap + (.68 * air + .82 * low) * std::exp(-83 * t));
            break;
        }
        case Noise::Nibble: {
            const double bites = touch(0, 298) + .86 * touch(.083, 248);
            raw = 1340 * bites + 345 * air * std::pow(std::abs(std::sin(2 * pi * f)), 3);
            break;
        }
        case Noise::Boop: raw = 1370 * wave(420 + 365 * arch) * arch * std::exp(-10 * t); break;
        case Noise::Leap: raw = 1130 * (low + .14 * wave(149 + 314 * f)) * arch; break;
        case Noise::Stretch: raw = 1090 * (.47 * low + velvet + .065 * wave(189 + 93 * arch)) * std::pow(arch, 2); break;
        }
        const double fade = std::min({1., double(i) / 34, double(count - 1 - i) / 142});
        samples.push_back(int16_t(std::lround(raw * fade)));
    }
    return samples;
}

namespace {
/// Adds up whatever there is to hear. Its thread sleeps, and the loudspeaker is let go of, once
/// nothing has been heard for a moment.
class Mixer {
    struct One {
        Noise what;
        std::shared_ptr<const vector<int16_t>> sound;
        size_t at;
        double volume, left; // how much of it, as it fades
        bool fading;
    };
    std::mutex lock;
    vector<One> going;
    std::map<Noise, std::shared_ptr<const vector<int16_t>>> sounds;
    double last = -1e9;
    const HANDLE bell = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    static constexpr int piece = Foley::rate / 100, pieces = 4;

    /// The next hundredth of a second. False if there is nothing in it.
    bool mix(int16_t *to) {
        double sum[piece] = {};
        const std::lock_guard<std::mutex> hold(lock);
        const bool any = !going.empty();
        for (auto &one : going)
            for (int i = 0; i < piece && one.at < one.sound->size() && one.left > 0; i++) {
                sum[i] += (*one.sound)[one.at++] * one.volume * one.left;
                if (one.fading)
                    one.left -= 1 / (.02 * Foley::rate);
            }
        std::erase_if(going, [](const One &one) { return one.at >= one.sound->size() || one.left <= 0; });
        for (int i = 0; i < piece; i++)
            to[i] = int16_t(std::lround(std::clamp(sum[i], -32767., 32767.)));
        return any;
    }
    void perform() {
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, Foley::rate, Foley::rate * 2, 2, 16, 0};
        const HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HWAVEOUT out = nullptr;
        if (waveOutOpen(&out, WAVE_MAPPER, &f, DWORD_PTR(done), 0, CALLBACK_EVENT) == MMSYSERR_NOERROR) {
            int16_t room[pieces][piece];
            WAVEHDR head[pieces]{};
            bool waits[pieces]{};
            int count = 0, still = 0; // so many in a row without a sound
            const auto write = [&](int i) {
                still = mix(room[i]) ? 0 : still + 1;
                return still < 150 && waveOutWrite(out, &head[i], sizeof head[i]) == MMSYSERR_NOERROR;
            };
            for (int i = 0; i < pieces; i++) {
                head[i].lpData = reinterpret_cast<LPSTR>(room[i]), head[i].dwBufferLength = piece * 2;
                waveOutPrepareHeader(out, &head[i], sizeof head[i]);
                count += waits[i] = write(i);
            }
            // A device that was unplugged may never say that it is done.
            while (count > 0 && WaitForSingleObject(done, 1500) == WAIT_OBJECT_0)
                for (int i = 0; i < pieces; i++)
                    if (waits[i] && (head[i].dwFlags & WHDR_DONE))
                        count += (waits[i] = write(i)) - 1;
            waveOutReset(out);
            for (auto &h : head)
                waveOutUnprepareHeader(out, &h, sizeof h);
            waveOutClose(out);
        }
        CloseHandle(done);
    }
    static DWORD WINAPI run(void *raw) {
        auto &me = *static_cast<Mixer *>(raw);
        for (;;) {
            WaitForSingleObject(me.bell, INFINITE);
            me.perform();
            // Without a loudspeaker it would all be heard at once later on.
            const std::lock_guard<std::mutex> hold(me.lock);
            me.going.clear();
        }
    }

  public:
    static Mixer &here() {
        static auto *one = new Mixer; // until the program ends
        return *one;
    }
    void play(Noise what, double volume, int gesture) {
        const double t = now();
        const std::lock_guard<std::mutex> hold(lock);
        const double spacing = gesture == SCFlourishKeys ? .052 : .11;
        if (what <= Noise::None || what >= Noise::Count || volume <= 0 || t - last < spacing || std::any_of(going.begin(), going.end(), [&](const One &o) { return o.what == what; }))
            return;
        auto &sound = sounds[what];
        if (!sound)
            sound = std::make_shared<const vector<int16_t>>(Foley::made(what));
        going.push_back({what, sound, 0, std::min(1., volume), 1, false});
        last = t;
        static const HANDLE thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
        SetEvent(bell);
        (void)thread;
    }
    void quiet() {
        const std::lock_guard<std::mutex> hold(lock);
        for (auto &one : going)
            one.fading = true;
    }
};
} // namespace
void Foley::play(Noise what, double volume, int gesture) { Mixer::here().play(what, volume, gesture); }
void Foley::quiet() { Mixer::here().quiet(); }
} // namespace win
