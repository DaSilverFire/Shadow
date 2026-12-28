#include "NowPlaying.hpp"
#include <inspectable.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <winstring.h>
#include <propsys.h>
#include <shellapi.h>

// MinGW ships WinRT base interfaces but not Windows.Media.Control.
// These are the initial read-only slots from the Windows SDK's
// windows.media.control.h, in ABI order. We never ask for the media
// properties, timeline or any transport-control operation.
namespace win {
// These interfaces have external linkage. Their implementations live in
// Windows. Internal linkage can make GCC fold a WinRT call into a trap.
namespace media {
struct Type : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE value(int *) = 0;
};
struct Info : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE controls(IInspectable **) = 0;
    virtual HRESULT STDMETHODCALLTYPE status(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE type(Type **) = 0;
};
struct Session : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE source(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE properties(IInspectable **) = 0;
    virtual HRESULT STDMETHODCALLTYPE timeline(IInspectable **) = 0;
    virtual HRESULT STDMETHODCALLTYPE info(Info **) = 0;
};
struct Sessions : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE at(UINT32, Session **) = 0;
    virtual HRESULT STDMETHODCALLTYPE size(UINT32 *) = 0;
};
struct Manager : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE current(Session **) = 0;
    virtual HRESULT STDMETHODCALLTYPE sessions(Sessions **) = 0;
};
struct Request : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE setCompleted(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE getCompleted(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE result(Manager **) = 0;
};
struct Factory : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE request(Request **) = 0;
};
constexpr GUID factoryID{0x2050c4ee, 0x11a0, 0x57de, {0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45}};
constexpr wchar_t className[] =
    L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
constexpr PROPERTYKEY appKey{
    {0x9f4c2855, 0x9f79, 0x4b39, {0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3}}, 5};
struct String {
    HSTRING value = nullptr;
    ~String() {
        if (value)
            WindowsDeleteString(value);
    }
    wstring lower() const {
        UINT32 n = 0;
        auto str = WindowsGetStringRawBuffer(value, &n);
        if (!str || !n || n > 4096)
            return {};
        wstring key(str, n);
        CharLowerBuffW(key.data(), n);
        return key;
    }
};
} // namespace media
namespace {
wstring windowId(const FullWindow &w) {
    if (!w.appId.empty())
        return w.appId;
    Ref<IPropertyStore> store;
    if (FAILED(SHGetPropertyStoreForWindow(HWND(w.window), IID_IPropertyStore, store.any())) || !store)
        return {};
    PROPVARIANT value{};
    wstring key;
    if (SUCCEEDED(store->GetValue(media::appKey, &value)) && value.vt == VT_LPWSTR && value.pwszVal)
        key = value.pwszVal;
    PropVariantClear(&value);
    if (!key.empty())
        CharLowerBuffW(key.data(), DWORD(key.size()));
    return key;
}
} // namespace
struct NowPlaying::Reader {
    Ref<media::Manager> manager;
    Ref<media::Request> pending;
    double retry = 0;
    std::map<wstring, Ref<IUnknown>> identities;
    bool available() {
        if (manager)
            return true;
        const double t = now();
        if (!pending && t >= retry) {
            retry = t + 15;
            media::String name;
            Ref<media::Factory> factory;
            if (SUCCEEDED(WindowsCreateString(media::className, UINT32(std::size(media::className) - 1),
                                              &name.value)) &&
                SUCCEEDED(RoGetActivationFactory(name.value, media::factoryID, factory.any())) &&
                factory)
                factory->request(pending.put());
        }
        if (!pending)
            return false;
        auto info = pending.as<IAsyncInfo>();
        AsyncStatus status{};
        if (info && SUCCEEDED(info->get_Status(&status))) {
            if (status == Started && t < retry)
                return false;
            if (status == Completed)
                pending->result(manager.put());
        }
        pending = nullptr;
        return bool(manager);
    }
    void read(vector<VideoGuard::Reading> &rows) {
        if (!available())
            return;
        Ref<media::Sessions> sessions;
        UINT32 n = 0;
        if (FAILED(manager->sessions(sessions.put())) || !sessions || FAILED(sessions->size(&n)) ||
            n > 64) {
            manager = nullptr;
            identities.clear();
            return;
        }
        std::map<wstring, vector<Ref<media::Session>>> sources;
        for (UINT32 i = 0; i < n; ++i) {
            Ref<media::Session> session;
            media::String app;
            if (FAILED(sessions->at(i, session.put())) || !session ||
                FAILED(session->source(&app.value)))
                return;
            const auto key = app.lower();
            if (key.empty())
                continue;
            sources[key].push_back(std::move(session));
        }
        std::map<wstring, Ref<IUnknown>> current;
        for (auto &row : rows) {
            auto &s = row.surface;
            if (!ScreenMap::player(s.exe))
                continue;
            const auto id = windowId(s);
            auto it = sources.find(id.empty() ? s.exe : id);
            const bool browser = ScreenMap::browser(s.exe);
            // Some unpackaged browsers report their product ID (Chrome,
            // MSEdge) when the top-level window has no explicit app ID.
            if (browser && id.empty() && it == sources.end())
                it = sources.find(s.exe.substr(0, s.exe.size() - 4));
            if (it == sources.end() || (!browser && it->second.size() != 1))
                continue;
            // Multiple paused tabs must neither trigger a retreat nor mask
            // one confirmed movie. A dedicated player's pause still needs
            // one unique source. No page or media descriptions are read.
            Ref<media::Session> match;
            Playback state = Playback::Unknown;
            for (const auto &session : it->second) {
                Ref<media::Info> info;
                Ref<media::Type> type;
                int kind = 0, status = 0;
                if (FAILED(session->info(info.put())) || !info || FAILED(info->type(type.put())) || !type ||
                    FAILED(type->value(&kind)) || kind != 2 || FAILED(info->status(&status)))
                    continue;
                if (status == 4) {
                    if (match) { // Two active videos cannot identify this window.
                        match = nullptr;
                        break;
                    }
                    match = session;
                    state = Playback::Playing;
                } else if (status == 5 && it->second.size() == 1) {
                    match = session;
                    state = Playback::Paused;
                }
            }
            if (!match)
                continue;
            auto identity = match.as<IUnknown>();
            if (!identity)
                continue;
            current[it->first] = identity;
            row.session = reinterpret_cast<uintptr_t>(identity.get());
            row.state = state;
        }
        identities = std::move(current);
    }
};
NowPlaying::NowPlaying() {
    initialized = SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED));
    if (initialized)
        reader = std::make_unique<Reader>();
}
NowPlaying::~NowPlaying() {
    reader.reset();
    if (initialized)
        RoUninitialize();
}
void NowPlaying::sample(vector<VideoGuard::Reading> &rows) {
    if (reader)
        reader->read(rows);
}
} // namespace win
