// Run the same source against both Windows trees. No window, sound or raw
// input. These are offscreen timings, not claims about native idle power.
#include "Pages.hpp"
#include <psapi.h>
#include <cstdio>
#include <stdexcept>
using namespace win;
namespace {
unsigned long long units(FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) + t.dwLowDateTime; }
double cpu() {
    FILETIME created{}, exit{}, kernel{}, user{};
    GetProcessTimes(GetCurrentProcess(), &created, &exit, &kernel, &user);
    return (units(kernel) + units(user)) * .0000001;
}
double memory() {
    PROCESS_MEMORY_COUNTERS data{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &data, sizeof data)) return 0;
    return data.WorkingSetSize / 1048576.;
}
void exercise(Studio &studio, const Cat &pet, bool timed) {
    auto target = studio.canvas({256, 256});
    if (!target) throw std::runtime_error("texture");
    vector<uint8_t> bytes(256 * 256 * 4);
    const auto frame = [&](int i) {
        SCPortrait p{};
        sc_model_portrait(pet.motion(), SCIdle, std::fmod(i * .0121, 1.), -.32, 91, &p);
        studio.clear(*target);
        if (!studio.draw(pet, p, *target, 128, 177, true) ||
            !studio.read(*target, target->size, bytes.data(), 256 * 4))
            throw std::runtime_error("draw and read");
    };
    for (int i = 0; i < 24; ++i) frame(i);
    const double before = memory();
    vector<double> samples;
    const double begin = now(), active = cpu();
    const int frames = timed ? 60 : 144;
    for (int i = 0; i < frames; ++i) {
        const double t = now();
        frame(i);
        samples.push_back((now() - t) * 1000.);
        if (timed) {
            const auto left = (begin + (i + 1) / 30. - now()) * 1000.;
            if (left >= 1) Sleep(DWORD(left));
        }
    }
    const double used = cpu() - active, duration = now() - begin;
    std::sort(samples.begin(), samples.end());
    const auto label = narrow(pet.name);
    std::printf("%s %s frames=%d p50_ms=%.4f p95_ms=%.4f cpu_pct=%.3f seconds=%.4f start_MB=%.3f end_MB=%.3f\n",
                label.c_str(), timed ? "idle30" : "synchronous", frames, samples[frames / 2], samples[frames * 95 / 100],
                used / duration * 100., duration, before, memory());
}
}
int wmain(int argc, wchar_t **) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        if (argc != 1) return 2;
        const auto studio = Studio::open();
        if (!studio) throw std::runtime_error("studio");
        const auto *file = CatFile::named(L"Shadow");
        const auto pet = file ? file->open() : nullptr;
        if (!pet) throw std::runtime_error("pet");
        std::printf("Device %s\n", narrow(studio->chip()).c_str());
        exercise(*studio, *pet, false);
        exercise(*studio, *pet, true);
        std::puts("PASS stock pet, editor closed, synchronous readback and synthetic 30 Hz idle");
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
    return 0;
}
