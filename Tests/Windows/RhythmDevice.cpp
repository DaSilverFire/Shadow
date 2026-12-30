// The actual desktop worker and packet converter behind a fake OS boundary.
// No window query, process query, recording service, audio device or endpoint.
#include "GameAudio.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <stdexcept>

namespace win {
namespace fixture {
constexpr DWORD pid = 0x7ffffef1;
const HWND window = reinterpret_cast<HWND>(uintptr_t(51));
const auto key = L"file:c:\\fixtures\\example.exe";
std::atomic<bool> inFront{true}, audible{false}, denied{false}, silent{false};
std::atomic<int> attempts{}, starts{}, stops{}, meters{}, packets{}, errors{};
std::atomic<bool> music{}, activeCall{};
std::atomic<int> musicChecks{};
HWND front() { return inFront ? window : nullptr; }
HANDLE process(DWORD access, BOOL inherit, DWORD id) {
    if (id != pid || access != SYNCHRONIZE || inherit) {
        ++errors;
        return nullptr;
    }
    return CreateEventW(nullptr, TRUE, FALSE, nullptr);
}
template <class T> struct Object : T {
    std::atomic<ULONG> refs{1};
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        *out = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(T))
            return E_NOINTERFACE;
        *out = static_cast<T *>(this);
        AddRef();
        return S_OK;
    }
};
struct Packets final : Object<IAudioCaptureClient> {
    bool ready = false;
    static constexpr int rate = 44100;
    std::array<int16_t, rate * 2> pcm{};
    Packets() {
        for (int i = 0; i < rate; ++i) {
            const double t = std::fmod(i / double(rate) + .28, .4);
            const int16_t v = int16_t(24000 * std::sin(2 * pi * 90 * t) * std::exp(-t * 78));
            pcm[i * 2] = v;
            pcm[i * 2 + 1] = -v;
        }
    }
    HRESULT STDMETHODCALLTYPE GetBuffer(BYTE **data, UINT32 *frames, DWORD *flags, UINT64 *, UINT64 *stamp) override {
        if (!ready) return AUDCLNT_S_BUFFER_EMPTY;
        *frames = rate;
        *flags = silent ? AUDCLNT_BUFFERFLAGS_SILENT : 0;
        *data = silent ? nullptr : reinterpret_cast<BYTE *>(pcm.data());
        *stamp = UINT64((now() - 1) * 1e7);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ReleaseBuffer(UINT32 frames) override {
        if (!ready || frames != rate) ++errors;
        ready = false;
        ++packets;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNextPacketSize(UINT32 *n) override { *n = ready ? rate : 0; return S_OK; }
} samples;
struct Client final : Object<IAudioClient> {
    HANDLE event{};
    HRESULT STDMETHODCALLTYPE Initialize(AUDCLNT_SHAREMODE mode, DWORD flags, REFERENCE_TIME, REFERENCE_TIME,
                                         const WAVEFORMATEX *format, LPCGUID) override {
        if (mode != AUDCLNT_SHAREMODE_SHARED ||
            flags != (AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM) ||
            !format || format->nSamplesPerSec != Packets::rate || format->nChannels != 2 ||
            format->wFormatTag != WAVE_FORMAT_PCM || format->wBitsPerSample != 16 ||
            format->nBlockAlign != 4 || format->nAvgBytesPerSec != Packets::rate * 4) {
            ++errors;
            return E_INVALIDARG;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetBufferSize(UINT32 *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetStreamLatency(REFERENCE_TIME *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetCurrentPadding(UINT32 *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE IsFormatSupported(AUDCLNT_SHAREMODE, const WAVEFORMATEX *, WAVEFORMATEX **) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetMixFormat(WAVEFORMATEX **) override { ++errors; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDevicePeriod(REFERENCE_TIME *, REFERENCE_TIME *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Reset() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetEventHandle(HANDLE h) override { event = h; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetService(REFIID id, void **out) override { return samples.QueryInterface(id, out); }
    HRESULT STDMETHODCALLTYPE Start() override {
        if (!event || (!inFront && !(music && audible && !activeCall)) || denied)
            ++errors;
        ++starts;
        samples.ready = true;
        SetEvent(event);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Stop() override { ++stops; return S_OK; }
} client;
struct Operation final : Object<IActivateAudioInterfaceAsyncOperation> {
    HRESULT STDMETHODCALLTYPE GetActivateResult(HRESULT *hr, IUnknown **out) override {
        *hr = denied ? E_ACCESSDENIED : S_OK;
        *out = nullptr;
        if (!denied) {
            client.AddRef();
            *out = &client;
        }
        return S_OK;
    }
} operation;
HRESULT activate(const WCHAR *path, REFIID id, PROPVARIANT *value,
                 IActivateAudioInterfaceCompletionHandler *callback, IActivateAudioInterfaceAsyncOperation **result) {
    ++attempts;
    const DWORD expected[]{1, pid, 0};
    if (!path || std::wcscmp(path, L"VAD\\Process_Loopback") || id != __uuidof(IAudioClient) || !value ||
        value->vt != VT_BLOB || value->blob.cbSize != sizeof expected ||
        std::memcmp(value->blob.pBlobData, expected, sizeof expected) || (!inFront && !music)) {
        ++errors;
        return E_ACCESSDENIED;
    }
    operation.AddRef();
    *result = &operation;
    return callback->ActivateCompleted(&operation);
}
} // namespace fixture
Program Program::inFront() {
    return {fixture::front(), fixture::pid, L"c:\\fixtures\\example.exe", L"example.exe"};
}
wstring Program::identity() const { return L"file:" + path; }
bool Program::validId(const wstring &id) {
    return id == fixture::key;
}
PlayerOutput musicOutput(const wstring &identity, const vector<wstring> &excluded, DWORD prefer) {
    using namespace fixture;
    ++musicChecks;
    if (identity != key || (prefer && prefer != pid))
        ++errors;
    if (!music || activeCall || !excluded.empty())
        return {};
    return {pid, audible.load()};
}
bool gamePlaying(DWORD process) {
    if (process != fixture::pid) ++fixture::errors;
    ++fixture::meters;
    return fixture::audible;
}
} // namespace win

#define GetForegroundWindow fixture::front
#define OpenProcess fixture::process
#define ActivateAudioInterfaceAsync fixture::activate
#include "../../Windows/App/GameAudio.cpp"
#undef ActivateAudioInterfaceAsync
#undef OpenProcess
#undef GetForegroundWindow

using namespace win;
namespace {
void check(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}
template<class T> void until(T ok, const char *why) {
    const auto deadline = now() + 4;
    while (!ok() && now() < deadline) Sleep(5);
    check(ok(), why);
}
} // namespace
int wmain() {
    using namespace fixture;
    try {
        const auto game = Program::inFront();
        const GameTempo automatic{L"Test", 120, true}, manual{L"Test", 137, false};
        {
            GameAudio worker;
            worker.follow(game, nullptr);
            check(!worker.tracking() && !attempts && !meters, "no configured rule");
            auto wrong = game;
            wrong.path = L"d:\\other\\example.exe";
            worker.follow(wrong, &automatic);
            Sleep(100);
            check(!attempts && !meters, "different identity");
            worker.follow(game, &manual);
            until([] { return meters > 0; }, "meter started");
            check(!attempts && !worker.read(now()).strength, "manual never activates capture");
            audible = true;
            until([&] { return worker.read(now()).bpm == 137; }, "manual beat");
            audible = false;
            until([&] { return !worker.read(now()).strength; }, "manual sleep");
            denied = true;
            worker.follow(game, &automatic);
            until([] { return attempts == 1; }, "activation attempt");
            worker.follow(game, nullptr);
            check(!starts && !worker.read(now()).strength, "denied and revoked");
            denied = false;
            silent = true;
            worker.follow(game, &automatic);
            until([] { return packets >= 1; }, "silent packet released");
            check(!worker.read(now()).strength, "silence stays still");
            worker.follow({}, nullptr);
            until([] { return stops >= 1; }, "revocation stops stream");
            silent = false;
            worker.follow(game, &automatic, true);
            until([&] { return worker.read(now()).strength > .1; }, "synthetic active stream");
            const auto b = worker.read(now());
            std::printf("150 BPM signal through the Windows packet adapter measured %.3f BPM\n", b.bpm);
            check(std::abs(b.bpm - 150.) < 2, "beat from stereo packet");
            until([] { return stops >= 2; }, "panel lease expiry");
            worker.follow(game, nullptr);
            worker.follow(game, &automatic);
            until([] { return packets >= 3; }, "foreground resume");
            inFront = false;
            until([] { return stops >= 3; }, "foreground loss stops stream");
            until([&] { return !worker.read(now()).strength; }, "stale beat discarded");
            worker.follow({}, nullptr);
            // Music follows the chosen player through unrelated foreground
            // changes. A call, a game rule or revocation releases it.
            MusicPlayer player{key, manual};
            music = true;
            audible = true;
            const int before = attempts;
            worker.follow({}, nullptr, false, &player);
            until([&] { return worker.read(now()).bpm == 137; }, "background manual");
            check(worker.player() && attempts == before, "player meter uses no stream");
            player.timing = automatic;
            worker.follow({}, nullptr, true, &player);
            check(!worker.tracking(), "preview cannot request a background player");
            std::map<wstring, wstring> excluded{{L"example.exe", L"Test"}};
            const int at = musicChecks;
            worker.follow({}, nullptr, false, &player, &excluded);
            until([&] { return musicChecks > at; }, "exclusion checked");
            check(attempts == before, "excluded output denied");
            worker.follow({}, nullptr, false, &player);
            until([&] { return worker.read(now()).strength > .1; }, "opt-in background stream");
            check(std::abs(worker.read(now()).bpm - 150) < 2, "background estimate");
            activeCall = true;
            until([] { return stops >= 4; }, "active call stops analysis");
            activeCall = false;
            until([] { return starts >= 5; }, "restored player");
            inFront = true;
            worker.follow(game, &manual, false, &player);
            until([&] { return worker.read(now()).bpm == 137; }, "foreground game takes priority");
            check(!worker.player() && stops == 5, "no background stream during game");
            worker.follow({}, nullptr, false, &player);
            until([] { return starts >= 6; }, "player resumes");
            audible = false;
            until([] { return stops >= 6; }, "pause withdraws consent to the current stream");
            worker.follow({}, nullptr);
            check(!worker.tracking() && !worker.read(now()).strength, "player revoke");
        }
        check(samples.refs == 1 && operation.refs == 1 && client.refs == 1 && starts == stops && !errors,
              "resource and activation boundaries");
        std::puts(
            "PASS synthetic Windows process audio, manual meter, scoped activation, rejection, silence, "
            "release, panel expiry, background player, call, pause, game priority and foreground loss. "
            "No real audio device or program queried.");
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
