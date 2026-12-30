#include "GameAudio.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <new>

namespace win {
namespace game_audio {
// Same ABI as AUDIOCLIENT_ACTIVATION_PARAMS in audioclientactivationparams.h.
// The matching MinGW SDK declares the async API but not this newer parameter.
// There is deliberately no path to a microphone or a mixed endpoint.
struct ProcessLoopback {
    DWORD activation = 1; // AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK
    DWORD target = 0;
    DWORD mode = 0;       // PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE
};
static_assert(sizeof(ProcessLoopback) == 12);

class Activation final : public IActivateAudioInterfaceCompletionHandler {
    std::atomic<ULONG> refs{1};

  public:
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    Ref<IAudioClient> client;
    ~Activation() { if (done) CloseHandle(done); }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto n = --refs;
        if (!n) delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IAgileObject) &&
            id != __uuidof(IActivateAudioInterfaceCompletionHandler))
            return E_NOINTERFACE;
        *out = static_cast<IActivateAudioInterfaceCompletionHandler *>(this);
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation *op) override {
        HRESULT result = E_FAIL;
        Ref<IUnknown> object;
        if (SUCCEEDED(op->GetActivateResult(&result, object.put())) && SUCCEEDED(result) && object)
            client = object.as<IAudioClient>();
        SetEvent(done);
        return S_OK;
    }
};

// A foreground game requires the exact window. A player has no window
// requirement and must instead own an active, unshared playback session.
struct Visit {
    HWND window = nullptr;
    DWORD process = 0;
    wstring identity;
    int bpm = 0;
    bool automatic = false;
    bool player = false;
    vector<wstring> excluded;
    bool operator==(const Visit &) const = default;
};

struct Stream {
    Ref<IAudioClient> client;
    Ref<IAudioCaptureClient> input;
    HANDLE data = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    bool live = false;
    static constexpr UINT32 rate = 44100;
    ~Stream() {
        if (live) client->Stop();
        input = nullptr;
        client = nullptr;
        if (data) CloseHandle(data);
    }
    bool open(const Visit &visit, HANDLE changed) {
        if (!data || !visit.automatic || !visit.process ||
            (!visit.player && GetForegroundWindow() != visit.window))
            return false;
        Ref<Activation> callback;
        *callback.put() = new (std::nothrow) Activation;
        if (!callback || !callback->done) return false;
        ProcessLoopback params;
        params.target = visit.process;
        PROPVARIANT options{};
        options.vt = VT_BLOB;
        options.blob.cbSize = sizeof params;
        options.blob.pBlobData = reinterpret_cast<BYTE *>(&params);
        Ref<IActivateAudioInterfaceAsyncOperation> operation;
        if (FAILED(ActivateAudioInterfaceAsync(L"VAD\\Process_Loopback", __uuidof(IAudioClient),
                                               &options, callback.get(), operation.put())))
            return false;
        HANDLE wait[]{changed, callback->done};
        if (WaitForMultipleObjects(2, wait, FALSE, 2500) != WAIT_OBJECT_0 + 1 || !callback->client)
            return false;
        client = callback->client;
        const WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        const DWORD flags = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
                            AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM;
        return SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, &format, nullptr)) &&
               SUCCEEDED(client->SetEventHandle(data)) &&
               SUCCEEDED(client->GetService(__uuidof(IAudioCaptureClient), input.any()));
    }
    bool start() { return live = client && SUCCEEDED(client->Start()); }

    // Convert one short stereo packet at a time. The timestamps Windows
    // returns are QPC in 100 ns units at the packet's first frame.
    bool packet(SCRhythm *detector) {
        BYTE *bytes = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        UINT64 qpc = 0;
        const auto status = input->GetBuffer(&bytes, &frames, &flags, nullptr, &qpc);
        if (status == AUDCLNT_S_BUFFER_EMPTY) return true;
        if (FAILED(status)) return false;
        const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
        const auto *pcm = reinterpret_cast<const int16_t *>(bytes);
        const auto t = now();
        const double end = qpc * 1e-7 + frames / double(rate);
        const double latest = !qpc || (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) ||
                              end > t + .05 || end < t - .5 ? t : end;
        if (frames && frames <= rate && (silent || pcm)) {
            std::array<float, 4096> block{};
            for (UINT32 i = 0, count = 0; i < frames; i += count) {
                count = std::min<UINT32>(frames - i, UINT32(block.size()) / 2);
                if (!silent)
                    for (UINT32 s = 0; s < 2 * count; ++s)
                        block[s] = pcm[2 * i + s] * (1.f / 32768);
                sc_rhythm_audio(detector, block.data(), int(count), 2, rate,
                                latest - (frames - i - count) / double(rate));
            }
            SecureZeroMemory(block.data(), sizeof block);
        }
        return SUCCEEDED(input->ReleaseBuffer(frames));
    }
};
} // namespace game_audio

struct GameAudio::State {
    using Visit = game_audio::Visit;
    HANDLE changed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    mutable std::mutex guard;
    Visit request;
    std::atomic<uint64_t> ticket{0};
    std::atomic<double> expires{0};
    std::atomic<bool> finish{false};
    SCBeat beat{};
    double sampled = 0;
    ~State() { if (changed) CloseHandle(changed); }

    void share(uint64_t revision, SCBeat value, double clock) {
        std::lock_guard hold(guard);
        if (revision == ticket) {
            beat = value;
            sampled = clock;
        }
    }
    void listen(Visit selected, uint64_t revision) {
        if (selected.player) {
            const auto output = musicOutput(selected.identity, selected.excluded);
            if (!output.pid || !output.audible || output.pid == GetCurrentProcessId())
                return;
            selected.process = output.pid;
        } else {
            const auto current = Program::inFront();
            if (current.window != selected.window || current.process != selected.process ||
                current.identity() != selected.identity)
                return;
        }
        // Pin the process for this activation and stop on process exit or
        // foreground loss even if a foreground notification is delayed.
        HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, selected.process);
        if (!process) return;
        struct Close { HANDLE h; ~Close() { CloseHandle(h); } } close{process};
        double checkAt = 0, heardAt = now();
        const auto allowed = [&] {
            const double lease = expires.load();
            if (finish || ticket != revision || (lease && now() >= lease) ||
                WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
                return false;
            if (!selected.player)
                return GetForegroundWindow() == selected.window;
            const double t = now();
            if (t >= checkAt) {
                // Revalidate *after* pinning the process, after asynchronous
                // activation and periodically while following the same track.
                const auto output = musicOutput(selected.identity, selected.excluded, selected.process);
                if (output.pid != selected.process || finish || ticket != revision)
                    return false;
                if (output.audible)
                    heardAt = t;
                checkAt = t + .16;
            }
            return t - heardAt < .42;
        };
        if (!allowed()) return;
        if (!selected.automatic) {
            double start = 0, last = -1;
            do {
                const bool heard =
                    selected.player ? now() - heardAt < .20 : gamePlaying(selected.process);
                const double t = now();
                if (!allowed()) break;
                if (heard) {
                    if (t - last > .30) start = t;
                    last = t;
                }
                share(revision, t - last < .30 ? Dance::manual(selected.bpm, t - start) : SCBeat{}, t);
            } while (WaitForSingleObject(changed, 100) == WAIT_TIMEOUT && allowed());
            return;
        }
        std::unique_ptr<SCRhythm, decltype(&sc_rhythm_free)> detector(sc_rhythm_new(), sc_rhythm_free);
        game_audio::Stream stream;
        if (!detector || !stream.open(selected, changed))
            return;
        checkAt = 0;
        if (!allowed() || !stream.start())
            return;
        HANDLE events[]{changed, process, stream.data};
        while (allowed()) {
            const auto woke = WaitForMultipleObjects(3, events, FALSE, 35);
            if (!allowed() || (woke != WAIT_OBJECT_0 + 2 && woke != WAIT_TIMEOUT))
                break;
            if (woke == WAIT_OBJECT_0 + 2) {
                for (int packet = 0; packet < 32 && allowed(); ++packet) {
                    UINT32 count = 0;
                    if (FAILED(stream.input->GetNextPacketSize(&count))) return;
                    if (!count) break;
                    if (!stream.packet(detector.get())) return;
                }
            }
            const double t = now();
            share(revision, sc_rhythm_beat(detector.get(), t), t);
        }
    }
    static DWORD WINAPI run(void *context) {
        auto self = std::move(*static_cast<std::shared_ptr<State> *>(context));
        delete static_cast<std::shared_ptr<State> *>(context);
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
        while (!self->finish) {
            Visit visit;
            uint64_t revision = 0;
            {
                std::lock_guard hold(self->guard);
                visit = self->request;
                revision = self->ticket;
                ResetEvent(self->changed);
            }
            if (self->finish) break;
            if (visit.process || visit.player) {
                self->listen(visit, revision);
                self->share(revision, {}, 0);
            }
            if (self->ticket == revision && !self->finish)
                WaitForSingleObject(self->changed, visit.player ? 450 : visit.process ? 4000 : INFINITE);
        }
        CoUninitialize();
        return 0;
    }
};

GameAudio::~GameAudio() {
    if (state) {
        state->finish = true;
        SetEvent(state->changed);
    }
    if (worker) {
        // A delayed OS callback owns no desktop references.
        WaitForSingleObject(worker, 900);
        CloseHandle(worker);
    }
}
void GameAudio::follow(const Program &app, const GameTempo *rule, bool panel, const MusicPlayer *music,
                       const std::map<wstring, wstring> *excluded) {
    game_audio::Visit visit;
    if (rule && rule->valid() && app.window && app.process && app.process != GetCurrentProcessId() &&
        !app.identity().empty())
        visit = {app.window, app.process, app.identity(), rule->bpm, rule->automatic};
    else if (!rule && !panel && music && music->valid()) {
        visit = {nullptr, 0, music->identity, music->timing.bpm, music->timing.automatic, true};
        if (excluded)
            for (const auto &p : *excluded)
                visit.excluded.push_back(p.first);
    }
    if (!state && !visit.process && !visit.player)
        return;
    if (!state) {
        state = std::make_shared<State>();
        if (!state->changed) { state.reset(); return; }
        auto *owner = new std::shared_ptr<State>(state);
        worker = CreateThread(nullptr, 0, State::run, owner, 0, nullptr);
        if (!worker) {
            delete owner;
            state.reset();
            return;
        }
    }
    std::lock_guard hold(state->guard);
    state->expires = panel && visit.process ? now() + .75 : 0.;
    if (state->request == visit) return;
    state->request = std::move(visit);
    state->beat = {};
    ++state->ticket;
    SetEvent(state->changed);
}
bool GameAudio::tracking() const {
    return state && (state->request.process != 0 || state->request.player);
}
bool GameAudio::player() const {
    return state && state->request.player;
}
SCBeat GameAudio::read(double time) const {
    if (!tracking()) return {};
    std::lock_guard hold(state->guard);
    auto b = state->beat;
    const double elapsed = time - state->sampled;
    if (elapsed < -.01 || elapsed > .32 || b.strength <= 0 || b.bpm <= 0) return {};
    b.phase += std::max(0., elapsed) * b.bpm / 120.;
    b.phase -= std::floor(b.phase);
    return b;
}
} // namespace win
