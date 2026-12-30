#include "EffectMixer.hpp"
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
    case SCFlourishBongo:
        if (crossed(.826)) return Noise::Flam;
        if (crossed(.178) || crossed(.303) || crossed(.418) || crossed(.543) || crossed(.681)) return Noise::DrumL;
        return crossed(.238) || crossed(.358) || crossed(.473) || crossed(.612) || crossed(.731) ? Noise::DrumR : Noise::None;
    case SCFlourishHuh: return crossed(.373) ? Noise::Question : Noise::None;
    case SCFlourishSip: return crossed(.362) ? Noise::Sniff : crossed(.668) ? Noise::Clink : Noise::None;
    case SCFlourishBonk: return crossed(.376) || crossed(.646) ? Noise::Squeak : Noise::None;
    case SCFlourishSong:
        if (crossed(.194) || crossed(.491)) return Noise::YipUp;
        return crossed(.354) || crossed(.641) ? Noise::YipDown : Noise::None;
    case SCFlourishDive: return crossed(.203) ? Noise::Leap : crossed(.386) ? Noise::Snow : Noise::None;
    case SCFlourishPhone: return crossed(.587) ? Noise::Shutter : Noise::None;
    case SCFlourishLeaves: return crossed(.209) || crossed(.647) ? Noise::Leaves : Noise::None;
    case SCFlourishStack: return crossed(.358) ? Noise::Flip : crossed(.597) ? Noise::Dough : Noise::None;
    case SCFlourishCarrot: return crossed(.278) || crossed(.445) || crossed(.612) ? Noise::Crunch : Noise::None;
    case SCFlourishMagic: return crossed(.341) ? Noise::Chime : crossed(.682) ? Noise::Paws : Noise::None;
    case SCFlourishMoon: return crossed(.283) || crossed(.479) || crossed(.674) ? Noise::Dough : Noise::None;
    case SCFlourishBamboo: return crossed(.253) || crossed(.651) ? Noise::Nibble : crossed(.442) ? Noise::Crunch : Noise::None;
    case SCFlourishBee: return crossed(.121) ? Noise::Buzz : crossed(.373) ? Noise::Squeak : crossed(.735) ? Noise::Paws : Noise::None;
    case SCFlourishSushi: return crossed(.293) ? Noise::Flip : crossed(.63) ? Noise::Dough : Noise::None;
    case SCFlourishLantern: return crossed(.23) ? Noise::Third : crossed(.421) ? Noise::Fifth : crossed(.719) ? Noise::Twinkle : Noise::None;
    case SCFlourishBin: return crossed(.211) || crossed(.33) ? Noise::Tin : crossed(.532) ? Noise::Pop : Noise::None;
    case SCFlourishCookie: return crossed(.232) ? Noise::Rustle : crossed(.519) ? Noise::Paws : crossed(.668) ? Noise::Crunch : Noise::None;
    case SCFlourishSplash: return crossed(.225) || crossed(.423) || crossed(.622) || crossed(.76) ? Noise::Bubble : Noise::None;
    case SCFlourishCheer:
        return crossed(.28) || crossed(.40) || crossed(.52) || crossed(.64) || crossed(.76) ? Noise::Clap : Noise::None;
    case SCFlourishSolo: return crossed(.273) ? Noise::Third : crossed(.446) ? Noise::Fifth : crossed(.712) ? Noise::Tonic : Noise::None;
    case SCFlourishDiver: return crossed(.435) ? Noise::HighPing : crossed(.685) ? Noise::LowPing : Noise::None;
    case SCFlourishSpa: return crossed(.26) || crossed(.45) ? Noise::Bubble : crossed(.785) ? Noise::Twinkle : Noise::None;
    case SCFlourishDisco: return crossed(.33) ? Noise::DrumL : crossed(.52) ? Noise::DrumR : crossed(.71) ? Noise::Flam : Noise::None;
    case SCFlourishTwist: return crossed(.27) ? Noise::Rustle : crossed(.70) ? Noise::Leap : Noise::None;
    case SCFlourishScholar: return crossed(0.26) ? Noise::Paw : crossed(0.46) ? Noise::Boop : crossed(0.75) ? Noise::Question : Noise::None;
    case SCFlourishRanger: return crossed(0.33) ? Noise::Paw : crossed(0.46) ? Noise::Rustle : crossed(0.62) ? Noise::Paw : Noise::None;
    case SCFlourishEmber: return crossed(0.26) ? Noise::Rustle : crossed(0.6) ? Noise::Twinkle : Noise::None;
    case SCFlourishDaisy: return crossed(0.29) ? Noise::Leap : crossed(0.43) ? Noise::Dough : crossed(0.7) ? Noise::Rustle : Noise::None;
    case SCFlourishWire: return crossed(0.32) ? Noise::Boop : crossed(0.52) ? Noise::Boop : crossed(0.76) ? Noise::Clap : Noise::None;
    case SCFlourishTrick: return crossed(0.31) ? Noise::Flip : crossed(0.49) ? Noise::Flip : crossed(0.82) ? Noise::Twinkle : Noise::None;
    case SCFlourishFloat: return crossed(0.27) ? Noise::Bubble : crossed(0.43) ? Noise::Bubble : crossed(0.56) ? Noise::Bubble : crossed(0.77) ? Noise::Rustle : Noise::None;
    case SCFlourishTropics: return crossed(0.23) ? Noise::Leaves : crossed(0.54) ? Noise::Rustle : crossed(0.71) ? Noise::Boop : Noise::None;
    case SCFlourishForage: return crossed(0.21) ? Noise::Nibble : crossed(0.32) ? Noise::Nibble : crossed(0.43) ? Noise::Nibble : crossed(0.77) ? Noise::Question : Noise::None;
    case SCFlourishRelay: return crossed(0.36) ? Noise::Leaves : crossed(0.54) ? Noise::Leaves : crossed(0.71) ? Noise::Leap : Noise::None;
    case SCFlourishMarshal: return crossed(0.25) ? Noise::Paws : crossed(0.39) ? Noise::Paws : crossed(0.62) ? Noise::Land : Noise::None;
    case SCFlourishRose: return crossed(0.27) ? Noise::Paw : crossed(0.44) ? Noise::Paw : crossed(0.76) ? Noise::Twinkle : Noise::None;
    case SCFlourishPicnic: return crossed(0.27) ? Noise::Nibble : crossed(0.45) ? Noise::Crunch : crossed(0.54) ? Noise::Nibble : Noise::None;
    case SCFlourishDash: return crossed(0.26) ? Noise::Roll : crossed(0.43) ? Noise::Paw : crossed(0.61) ? Noise::Paw : crossed(0.8) ? Noise::Land : Noise::None;
    case SCFlourishCinema: return crossed(0.3) ? Noise::Pop : crossed(0.47) ? Noise::Pop : crossed(0.75) ? Noise::Pop : Noise::None;
    case SCFlourishParade: return crossed(0.2) ? Noise::DrumL : crossed(0.37) ? Noise::DrumR : crossed(0.54) ? Noise::DrumL : crossed(0.71) ? Noise::DrumR : Noise::None;
    case SCFlourishMidnight: return crossed(0.29) ? Noise::Chime : crossed(0.62) ? Noise::Twinkle : Noise::None;
    case SCFlourishWayfinder: return crossed(0.22) ? Noise::Sniff : crossed(0.36) ? Noise::Sniff : crossed(0.55) ? Noise::Leaves : Noise::None;
    case SCFlourishBeekeeper: return crossed(0.27) ? Noise::Bubble : crossed(0.48) ? Noise::Nibble : crossed(0.6) ? Noise::Nibble : Noise::None;
    case SCFlourishSnug: return crossed(0.25) ? Noise::Rustle : crossed(0.41) ? Noise::Dough : crossed(0.71) ? Noise::Twinkle : Noise::None;
    case SCFlourishSleuth: return crossed(.192) || crossed(.401) ? Noise::Rustle : crossed(.644) ? Noise::Twinkle : Noise::None;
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
                                         .178, .178, .158, .158, .158, .158, .33, .142,
                                         .109, .109, .263, .389, .263, .169, .169, .169, .263, .121, .263, .169, .121, .389, .169,
                                         .427, .286, .148, .148, .286, .095};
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
        case Noise::DrumL:
        case Noise::DrumR:
        case Noise::Flam: {
            const double root = what == Noise::DrumL ? 232 : 162;
            const double a = 2 * pi * (root * t + .61 * (1 - std::exp(-76 * t)));
            const double head = std::sin(a) + .27 * std::sin(1.564 * a) + .214 * std::sin(2.41 * a);
            const double pair = what == Noise::Flam ? .76 * std::sin(a * 1.42) : 0;
            raw = (head + pair) * std::exp(-24 * t) * 1340 + 1190 * low * std::exp(-72 * t);
            break;
        }
        case Noise::Question: {
            const double step = .5 + .5 * std::tanh((f - .4) * 9);
            const double hmm = wave(291 + 221 * step + 23 * std::sin(f * 10));
            raw = (hmm + .16 * std::sin(phase * 2.09)) * arch * 944;
            break;
        }
        case Noise::Clink:
        case Noise::Chime: {
            const double a = pi * 2 * (what == Noise::Chime ? 884 : 1460) * t;
            const double glint = std::sin(a) + .47 * std::sin(a * 1.504) + .32 * std::sin(a * 2.29);
            raw = glint * 969 * std::exp(-11 * t) + 312 * air * std::exp(-106 * t);
            break;
        }
        case Noise::Squeak:
        case Noise::YipUp:
        case Noise::YipDown: {
            const double rise = what == Noise::Squeak ? 481 : what == Noise::YipUp ? 306 : 197;
            const double base = what == Noise::Squeak ? 474 : what == Noise::YipUp ? 732 : 531;
            const double chirp = wave(base + rise * std::sin(4.1 * f) + 17 * low);
            raw = (chirp + .37 * std::sin(phase * 2) + .43 * low) * arch * std::exp(-4 * t) * 1184;
            break;
        }
        case Noise::Snow:
        case Noise::Leaves: {
            const double flutter = what == Noise::Leaves ? 1 + .34 * std::sin(139 * t) : 1;
            const double high = what == Noise::Leaves ? .29 * air : .93 * velvet;
            raw = (high + .54 * low) * flutter * std::pow(arch, 2) * 1362;
            break;
        }
        case Noise::Shutter: {
            const double spring = std::exp(-128 * std::abs(t - .01)) + .87 * std::exp(-121 * std::abs(t - .062));
            raw = spring * ((air - velvet) * 1238 + 546 * std::sin(t * 5880));
            break;
        }
        case Noise::Flip:
        case Noise::Dough: {
            const double freq = what == Noise::Flip ? 286 + 292 * f : 133 + 234 * std::exp(-36 * t);
            raw = (wave(freq) + .41 * low) * 1350 * std::exp(-12 * t);
            break;
        }
        case Noise::Crunch: {
            const double bites = std::exp(-127 * std::abs(t - .008)) + .76 * std::exp(-158 * std::abs(t - .049));
            raw = (air * .76 + low * .61) * bites * 1677 + 799 * touch(0, 261);
            break;
        }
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
        case Noise::Buzz: {
            const double tone = wave(193 + 57 * std::sin(f * 5.3) + 5 * std::sin(t * 189));
            raw = (tone + .45 * std::sin(2 * phase) + .24 * std::sin(3 * phase) + .38 * low) * std::pow(arch, 1.6) * 649;
            break;
        }
        case Noise::Tin: {
            const double a = t * pi * 2 * 504;
            const double lid = std::sin(a) + .48 * std::sin(1.73 * a) + .28 * std::sin(2.61 * a);
            raw = 759 * lid * std::exp(-15 * t) + 656 * air * std::exp(-60 * t);
            break;
        }
        case Noise::Bubble: raw = (wave(414 + 613 * (1 - std::exp(-45 * t))) + .23 * low) * 1480 * std::exp(-24 * t); break;
        case Noise::Rustle: raw = (.71 * low + .52 * velvet + .19 * air) * arch * 1516; break;
        case Noise::Clap: {
            const double snap = (air - low) * std::min(1., t * 1400) * std::exp(-91 * t);
            const double palm = touch(0, 464) + .52 * touch(.007, 352);
            raw = 1510 * snap + 1280 * palm + 572 * (low - velvet) * std::exp(-35 * t);
            break;
        }
        case Noise::Twinkle: {
            const double glint = wave(994 + 496 * std::pow(f, .41));
            raw = (glint + .44 * std::sin(phase * 2)) * 930 * std::exp(-10 * t);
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

Noise Hearing::listen(const SCOutput &f, const SCCompanion *engine, bool audible) {
    double progress = 0;
    const int kind = sc_motion_progress(engine, &progress);
    const Noise costume = accent(kind, progress);
    const int voluntary = sc_sound_trick(engine, &trick);
    const Noise ordinary = next(f, engine && sc_pop_visible(engine));
    // All three timelines advance even if a higher-priority cue or the mute
    // switch wins this frame. Nothing is scheduled to catch up later.
    if (!audible)
        return Noise::None;
    if (ordinary != Noise::None)
        return ordinary;
    if (costume != Noise::None)
        return costume;
    return voluntary > SCFXNone && voluntary < SCFXCount ? Noise(voluntary) : Noise::None;
}

Resource Foley::bank() {
    static const auto embedded = Resource::find(L"COMPANION", L"SFX");
    return embedded;
}

vector<int16_t> Foley::sample(Noise what, int take, Resource bank) {
    if (what <= Noise::None || what >= Noise::Count || take < 0 || take >= SCSoundTakes)
        return {};
    const auto read = [&](int16_t *destination, int capacity) {
        if (!bank || bank.size > INT32_MAX)
            return 0;
        return sc_sound_effect(bank.data, int32_t(bank.size), int(what), take, destination, capacity);
    };
    const int n = read(nullptr, 0);
    vector<int16_t> samples;
    if (n > 0 && n <= rate) {
        samples.resize(size_t(n));
        if (read(samples.data(), n) != n)
            samples.clear();
    }
    if (samples.empty())
        samples = made(what);
    balance(samples, what == Noise::Paw || what == Noise::Paws || what == Noise::Nibble);
    return samples;
}

namespace {
// A single audio worker serves all six effect slots. It gives the device
// back after a short idle period and never queues sounds across device loss.
class Mixer {
    std::mutex lock;
    EffectMixer track;
    const HANDLE bell = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    static constexpr int piece = int(EffectMixer::frames), pieces = 4;

    bool perform() {
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, Foley::rate, Foley::rate * 2, 2, 16, 0};
        const HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!done)
            return false;
        HWAVEOUT out = nullptr;
        if (waveOutOpen(&out, WAVE_MAPPER, &f, DWORD_PTR(done), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            CloseHandle(done);
            return false;
        }
        int16_t room[pieces][piece];
        WAVEHDR head[pieces]{};
        bool waits[pieces]{}, failed = false;
        int count = 0, still = 0, prepared = 0;
        const auto write = [&](int i) {
            EffectMixer::Block block;
            {
                const std::lock_guard<std::mutex> hold(lock);
                block = track.mix(room[i]);
            }
            still = block.audible ? 0 : still + 1;
            if (still >= 150)
                return false;
            if (waveOutWrite(out, &head[i], sizeof head[i]) != MMSYSERR_NOERROR) {
                failed = true;
                return false;
            }
            if (block.count) {
                const std::lock_guard<std::mutex> hold(lock);
                track.submitted(block);
            }
            return true;
        };
        for (int i = 0; i < pieces && !failed; ++i) {
            head[i].lpData = reinterpret_cast<LPSTR>(room[i]);
            head[i].dwBufferLength = piece * 2;
            if (waveOutPrepareHeader(out, &head[i], sizeof head[i]) != MMSYSERR_NOERROR) {
                failed = true;
                break;
            }
            ++prepared;
            count += waits[i] = write(i);
        }
        while (!failed && count > 0) {
            if (WaitForSingleObject(done, 1500) != WAIT_OBJECT_0) {
                failed = true;
                break;
            }
            for (int i = 0; !failed && i < pieces; ++i)
                if (waits[i] && (head[i].dwFlags & WHDR_DONE))
                    count += (waits[i] = write(i)) - 1;
        }
        waveOutReset(out);
        for (int i = 0; i < prepared; ++i)
            waveOutUnprepareHeader(out, &head[i], sizeof head[i]);
        waveOutClose(out);
        CloseHandle(done);
        return !failed;
    }
    static DWORD WINAPI run(void *raw) {
        auto &me = *static_cast<Mixer *>(raw);
        for (;;) {
            WaitForSingleObject(me.bell, INFINITE);
            {
                const std::lock_guard<std::mutex> hold(me.lock);
                if (!me.track.active())
                    continue;
            }
            if (!me.perform()) {
                const std::lock_guard<std::mutex> hold(me.lock);
                me.track.discard();
            }
        }
    }

  public:
    static Mixer &here() {
        static auto *one = new Mixer; // lives as long as the worker
        return *one;
    }
    bool play(Noise what, double volume, bool preview, double trim, sounds::Audio custom) {
        const std::lock_guard<std::mutex> hold(lock);
        if (!bell)
            return false;
        static const HANDLE thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
        if (!thread || track.trigger(what, volume, preview, trim, now(), Foley::bank(), std::move(custom)) < 0)
            return false;
        SetEvent(bell);
        return true;
    }
    void quiet(bool previewOnly) {
        const std::lock_guard<std::mutex> hold(lock);
        track.quiet(previewOnly);
    }
    void level(double volume) {
        const std::lock_guard<std::mutex> hold(lock);
        track.level(volume);
    }
};
} // namespace

bool Foley::play(Noise what, double volume, bool preview, double trim, const wstring &owner) {
    if (what <= Noise::None || what >= Noise::Count || !std::isfinite(volume) || volume <= 0 ||
        !std::isfinite(trim) || trim <= 0)
        return false;
    const auto entry = sounds::Library::here().playback(owner, sounds::Cue::effect(what));
    return entry.gain > 0 && Mixer::here().play(what, volume, preview, std::min(trim, 1.) * entry.gain, entry.custom);
}
void Foley::quiet(bool previewOnly) { Mixer::here().quiet(previewOnly); }
void Foley::level(double volume) { Mixer::here().level(volume); }
} // namespace win
