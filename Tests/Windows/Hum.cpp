// Is music heard, and nothing else? Plays a tone nobody can hear, a thousandth as loud as it could
// be, and listens the way the app does:
//   Hum.exe              both, one after the other. It copies itself to mpv.exe and hum.exe for it
//   Hum.exe play:<s>     only the tone
//   Hum.exe noises       all that he can be heard doing, as quietly, and whether Windows hears it
#include "../../Windows/App/Foley.hpp"
#include "../../Windows/App/World.hpp"
#include <audioclient.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
using namespace win;

static int play(double seconds) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Ref<IMMDeviceEnumerator> devices;
    Ref<IMMDevice> device;
    Ref<IAudioClient> client;
    Ref<IAudioRenderClient> out;
    WAVEFORMATEX *f = nullptr;
    UINT32 room = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), devices.any())) ||
        FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, device.put())) ||
        FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client.any())) || FAILED(client->GetMixFormat(&f)) ||
        FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 2000000, 0, f, nullptr)) || FAILED(client->GetBufferSize(&room)) ||
        FAILED(client->GetService(__uuidof(IAudioRenderClient), out.any())))
        return 9; // no loudspeaker
    client->Start();
    double at = 0;
    for (const double end = now() + seconds; now() < end; Sleep(20)) {
        UINT32 waiting = 0;
        client->GetCurrentPadding(&waiting);
        BYTE *to = nullptr;
        if (const UINT32 n = room - waiting; n && SUCCEEDED(out->GetBuffer(n, &to))) {
            for (UINT32 i = 0; i < n; i++, at += 220. / f->nSamplesPerSec)
                for (WORD c = 0; c < f->nChannels; c++)
                    if (f->wBitsPerSample == 32)
                        reinterpret_cast<float *>(to)[i * f->nChannels + c] = float(.001 * std::sin(2 * pi * at));
                    else
                        reinterpret_cast<int16_t *>(to)[i * f->nChannels + c] = int16_t(33 * std::sin(2 * pi * at));
            out->ReleaseBuffer(n, 0);
        }
    }
    client->Stop();
    return 0;
}
/// IAudioMeterInformation, which the headers of MinGW only mention. See World.cpp.
struct Meter_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float *) = 0;
};
/// Of the sounds of this program, so that nobody else's are looked at.
static int noises() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Ref<IMMDeviceEnumerator> devices;
    Ref<IMMDevice> device;
    Ref<IAudioSessionManager2> manager;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), devices.any())) ||
        FAILED(devices->GetDefaultAudioEndpoint(eRender, eConsole, device.put())) || FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.any()))) {
        std::puts("nothing to hear it with");
        return 9;
    }
    const auto loudest = [&] {
        float most = -1;
        Ref<IAudioSessionEnumerator> all;
        int many = 0;
        if (FAILED(manager->GetSessionEnumerator(all.put())) || FAILED(all->GetCount(&many)))
            return most;
        for (int i = 0; i < many; i++) {
            Ref<IAudioSessionControl> one;
            DWORD process = 0;
            float peak = 0;
            if (FAILED(all->GetSession(i, one.put())))
                continue;
            const auto his = one.as<IAudioSessionControl2>();
            Ref<Meter_> meter;
            one->QueryInterface(GUID{0xc02216f6, 0x8c67, 0x4b5b, {0x9d, 0x00, 0xd0, 0x08, 0xe7, 0x3e, 0x00, 0x64}}, meter.any());
            if (his && SUCCEEDED(his->GetProcessId(&process)) && process == GetCurrentProcessId() && meter && SUCCEEDED(meter->GetPeakValue(&peak)))
                most = std::max(most, peak);
        }
        return most;
    };
    int heard_ = 0;
    for (int n = 1; n <= int(Noise::Stretch); n++) {
        Foley::play(Noise(n), .02);
        const double t = now();
        double after = -1;
        float most = 0;
        for (; now() - t < .7; Sleep(2))
            if (const float p = loudest(); p > 0) {
                if (after < 0)
                    after = now() - t;
                most = std::max(most, p);
            }
        std::printf("%2d: %s after %.0f ms, %.5f at the loudest\n", n, after < 0 ? "NOT HEARD" : "heard", 1000 * after, most);
        heard_ += after >= 0;
    }
    // Two at once, and broken off. What is on its way to the loudspeaker can still be heard.
    Foley::play(Noise::Spin, .02);
    Sleep(150);
    Foley::play(Noise::Paw, .02);
    Sleep(60);
    const float before = loudest();
    Foley::quiet();
    const double t = now();
    double silent = -1;
    for (int still = 0; now() - t < 1 && silent < 0; Sleep(2))
        if (still = loudest() > 0 ? 0 : still + 1; still == 10)
            silent = now() - t - .02;
    Sleep(2600);
    const bool fine = heard_ == int(Noise::Stretch) && before > 0 && silent >= 0 && silent < .25;
    std::printf("broken off at %.5f, it is silent after %.0f ms. In the end %.5f\n%s\n", before, 1000 * silent, loudest(), fine ? "right" : "WRONG");
    return fine ? 0 : 1;
}
int wmain(int argc, wchar_t **argv) {
    if (argc > 1 && !std::wcscmp(argv[1], L"noises"))
        return noises();
    if (argc > 1 && !std::wcsncmp(argv[1], L"play:", 5))
        return play(_wtof(argv[1] + 5));
    const HANDLE stir = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    const auto heard = [&](const wchar_t *name) {
        const wstring file = folderOf(thisFile()) + name;
        CopyFileW(thisFile().c_str(), file.c_str(), FALSE);
        wstring words = L"\"" + file + L"\" play:11";
        STARTUPINFOW s{};
        s.cb = sizeof s;
        PROCESS_INFORMATION p{};
        Ears ears(stir);
        ears.listen(true);
        const bool before = (Sleep(2600), ears.playing.load());
        if (!CreateProcessW(file.c_str(), words.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p))
            return -1;
        double after = -1;
        const double t = now();
        while (now() - t < 10.5) {
            if (after < 0 && ears.playing)
                after = now() - t;
            Sleep(20);
        }
        const bool during = ears.playing;
        WaitForSingleObject(p.hProcess, 4000);
        DWORD code = 0;
        GetExitCodeProcess(p.hProcess, &code);
        CloseHandle(p.hThread);
        CloseHandle(p.hProcess);
        double over = -1;
        for (const double u = now(); now() - u < 11 && over < 0; Sleep(20))
            if (!ears.playing)
                over = now() - u;
        std::printf("%-8ls: before %s, heard after %.1f s, at the end %s, quiet %.1f s after that%s\n", name, before ? "music" : "nothing", after, during ? "music" : "nothing", over,
                    code == 9 ? ", but there is no loudspeaker" : "");
        std::fflush(stdout);
        DeleteFileW(file.c_str());
        return code == 9 ? 9 : int(during);
    };
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const int player = heard(L"mpv.exe"), other = heard(L"hum.dat.exe");
    std::printf("%s\n", player == 9 ? "nothing to hear it with" : player == 1 && other == 0 ? "right" : "WRONG");
    return player == 1 && other == 0 ? 0 : player == 9 ? 9 : 1;
}
