// A private Windows.Media.Control producer. Default mode never enumerates
// windows or asks the operating system about the user's media sessions.
// --broker requests the factory and waits for the manager, then discards it.
#include "../../Windows/App/NowPlaying.cpp"
#include <stdexcept>

namespace win {
namespace {
int checks = 0, rejectedCalls = 0;
void verify(bool good, const char *reason) {
    if (!good)
        throw std::runtime_error(reason);
    ++checks;
}
template <class Api> struct TestObject : Api {
    ULONG refs = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **p) override {
        *p = nullptr;
        if (id != IID_IUnknown && id != __uuidof(IInspectable))
            return E_NOINTERFACE;
        *p = static_cast<Api *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG *, IID **) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel *) override { return E_NOTIMPL; }
    HRESULT give(Api **p) {
        AddRef();
        *p = this;
        return S_OK;
    }
};
struct Kind : TestObject<media::Type> {
    int kind = 2;
    HRESULT STDMETHODCALLTYPE value(int *p) override {
        *p = kind;
        return S_OK;
    }
};
struct PlaybackInfo : TestObject<media::Info> {
    Kind what;
    int state = 4;
    HRESULT STDMETHODCALLTYPE controls(IInspectable **) override {
        ++rejectedCalls;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE status(int *p) override {
        *p = state;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE type(media::Type **p) override { return what.give(p); }
};
struct Track : TestObject<media::Session> {
    PlaybackInfo playback;
    wstring key = L"SamplePlayer!VIDEO";
    bool available = true;
    HRESULT STDMETHODCALLTYPE source(HSTRING *s) override {
        if (!available)
            return E_FAIL;
        return WindowsCreateString(key.c_str(), UINT32(key.size()), s);
    }
    HRESULT STDMETHODCALLTYPE properties(IInspectable **) override {
        ++rejectedCalls;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE timeline(IInspectable **) override {
        ++rejectedCalls;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE info(media::Info **p) override { return playback.give(p); }
};
struct List : TestObject<media::Sessions> {
    Track first, second;
    UINT32 count = 1;
    HRESULT STDMETHODCALLTYPE at(UINT32 n, media::Session **p) override {
        return n >= count ? E_BOUNDS : (n == 0 ? first : second).give(p);
    }
    HRESULT STDMETHODCALLTYPE size(UINT32 *n) override {
        *n = count;
        return S_OK;
    }
};
struct Collection : TestObject<media::Manager> {
    List list;
    HRESULT STDMETHODCALLTYPE current(media::Session **) override {
        ++rejectedCalls;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE sessions(media::Sessions **p) override { return list.give(p); }
};
} // namespace
struct PlaybackChecks {
    static void synthetic() {
        Collection root;
        {
            NowPlaying::Reader reader;
            reader.manager = Ref<media::Manager>(&root);
            const FullWindow screen{13, 90, 0, L"vlc.exe", L"sampleplayer!video"};
            auto observe = [&]() {
                vector<VideoGuard::Reading> input{{screen}};
                reader.read(input);
                return input.front();
            };
            auto &media = root.list.first;
            const auto first = observe();
            verify(first.state == Playback::Playing && first.session,
                   "actual reader saw the playing session");
            VideoGuard guard;
            verify(guard.apply({first}, 0).blocked.contains(0), "playing screen hidden");
            media.playback.state = 5;
            const auto pause = observe();
            verify(pause.state == Playback::Paused && pause.session == first.session,
                   "same active object paused");
            verify(guard.apply({pause}, 1).blocked.contains(0), "pause needs another observation");
            verify(guard.apply({observe()}, 1.5).paused.contains(0), "confirmed pause");
            media.playback.state = 4;
            verify(guard.apply({observe()}, 1.55).blocked.contains(0), "resume protected");
            media.playback.what.kind = 1;
            verify(observe().state == Playback::Unknown, "music is not pause evidence");
            media.playback.what.kind = 2;
            media.playback.state = 0;
            verify(observe().state == Playback::Unknown, "closed is unknown");
            media.playback.state = 5;
            media.key = L"sampleplayer!VideoOther";
            verify(observe().state == Playback::Unknown, "exact app ID required");
            root.list.count = 2;
            auto other = observe();
            verify(other.session && other.session != first.session,
                   "a new session has its own identity");
            media.key = L"sampleplayer!video";
            verify(observe().state == Playback::Unknown, "ambiguous player remains covered");
            root.list.count = 65;
            verify(observe().state == Playback::Unknown, "bounded collection");
            verify(!reader.manager, "discard invalid broker result");
            reader.manager = Ref<media::Manager>(&root);
            root.list.count = 1;
            media.available = false;
            verify(observe().state == Playback::Unknown, "broker interruption");
            root.list.count = 0;
            verify(observe().state == Playback::Unknown, "absent session");
            verify(bool(reader.manager), "using the private broker throughout");
            const FullWindow browser{14, 92, 0, L"chrome.exe", L"chrome"};
            auto web = [&](double t) {
                vector<VideoGuard::Reading> input{{browser}};
                reader.read(input);
                return guard.apply(input, t).blocked.contains(0);
            };
            root.list.count = 1;
            media.key = L"Chrome";
            media.available = true;
            verify(!web(2), "already paused when switching to the browser");
            media.playback.state = 4;
            verify(web(2.3), "browser video started");
            media.playback.state = 5;
            verify(!web(2.5), "same tab paused");
            root.list.count = 2;
            root.list.second.key = L"Chrome";
            root.list.second.playback.state = 5;
            verify(!web(3), "two paused tabs");
            root.list.second.playback.state = 4;
            verify(web(3.3), "one playing video with a paused tab");
            root.list.second.playback.what.kind = 1;
            verify(!web(3.6), "a music tab cannot cause video retreat");
            root.list.second.playback.what.kind = 2;
            media.playback.state = 4;
            verify(!web(4), "multiple playing sessions are ambiguous");
            root.list.second.key = L"Chrome.other-profile";
            media.playback.state = 5;
            verify(!web(4.1), "another profile's movie cannot take over");
            media.playback.state = 3;
            verify(!web(4.2), "stopped video");
            root.list.count = 0;
            verify(!web(4.3), "browser with no playback session");
            const FullWindow brave{25, 96, 1, L"brave.exe", L"brave"};
            root.list.count = 2;
            media.key = root.list.second.key = L"Brave";
            media.playback.state = root.list.second.playback.state = 5;
            const auto braveTab = [&](double t) {
                vector<VideoGuard::Reading> input{{brave}};
                reader.read(input);
                return guard.apply(input, t);
            };
            verify(braveTab(5).blocked.empty(), "Brave with two paused tabs");
            media.playback.state = 4;
            const auto movie = braveTab(5.2);
            verify(movie.blocked == std::set<int>{1}, "one playing full-screen Brave video");
            const Program same{HWND(25), 96, {}, brave.exe}, second{HWND(26), 96, {}, brave.exe};
            verify(movie.protection(same, 1, false).movie(1) < 0, "Brave restored before next media sample");
            verify(movie.protection(second, 0, false).movie(0) < 0, "other Brave window on primary screen");
            media.playback.state = 5;
            verify(braveTab(5.4).blocked.empty(), "Brave video paused and another tab selected");
            media.playback.state = 4;
            verify(braveTab(5.6).blocked.contains(1), "Brave resumes playing");
            media.available = false;
            verify(braveTab(5.8).blocked.empty(), "Brave session disappeared");
        }
        verify(root.refs == 1 && root.list.refs == 1 && root.list.first.refs == 1 &&
                   root.list.second.refs == 1 && root.list.first.playback.refs == 1 &&
                   root.list.first.playback.what.refs == 1,
               "release all interface references");
        verify(!rejectedCalls, "no timeline, properties, current item or playback controls requested");
    }
    static void activate() {
        NowPlaying probe;
        verify(bool(probe.reader), "WinRT initialization");
        const auto deadline = now() + 5;
        while (now() < deadline && !probe.reader->available() && probe.reader->pending)
            Sleep(30);
        verify(bool(probe.reader->manager), "Windows playback broker unavailable");
        std::puts("Windows media manager available. No personal session queried.");
    }
};
} // namespace win
int wmain(int argc, wchar_t **argv) {
    try {
        win::PlaybackChecks::synthetic();
        if (argc == 2 && std::wcscmp(argv[1], L"--broker") == 0)
            win::PlaybackChecks::activate();
        std::printf("PASS %d read-only playback checks\n", win::checks);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL after %d: %s\n", win::checks, e.what());
        return 1;
    }
}
