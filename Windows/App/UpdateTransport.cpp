#include "UpdatePackage.hpp"
#include <winhttp.h>
#include <netlistmgr.h>

namespace win::updates {
namespace {
struct Internet {
    HINTERNET h;
    explicit Internet(HINTERNET handle) : h(handle) { require(h != nullptr, offline); }
    Internet(const Internet &) = delete;
    ~Internet() { WinHttpCloseHandle(h); }
};
void option(HINTERNET request, DWORD which, DWORD value) {
    require(WinHttpSetOption(request, which, &value, sizeof value) != FALSE, offline);
}
wstring location(HINTERNET request) {
    DWORD bytes = 0;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, nullptr, nullptr, &bytes, nullptr);
    require(GetLastError() == ERROR_INSUFFICIENT_BUFFER && bytes > 2 && bytes <= 32'768);
    vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 1);
    require(WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, nullptr, buffer.data(), &bytes, nullptr) != FALSE);
    return wstring(buffer.data(), bytes / sizeof(wchar_t));
}
} // namespace

void validDownload(const string &url, bool redirect) {
    require(url.size() <= 16384 && url.starts_with("https://") && url.find_first_of("\\#") == string::npos &&
            std::all_of(url.begin(), url.end(), [](unsigned char c) { return c > 32 && c < 127; }));
    if (!redirect) {
        if (url == releaseIndex)
            return;
        constexpr string_view prefix = "https://github.com/DaSilverFire/Shadow/releases/download/";
        require(url.starts_with(prefix));
        const string_view item = string_view(url).substr(prefix.size());
        const auto slash = item.find('/');
        require(slash != string_view::npos && item.starts_with('v') && numbers(item.substr(1, slash - 1)));
        const auto name = item.substr(slash + 1);
        constexpr string_view suffix = "-Windows-x64.zip";
        require(name == feedName || (name.starts_with("Shadow-") && name.ends_with(suffix) &&
                name.size() > 7 + suffix.size() && numbers(name.substr(7, name.size() - 7 - suffix.size()))));
    } else {
        // GitHub sends an expiring HTTPS redirect for a release asset.
        require(url.starts_with("https://release-assets.githubusercontent.com/") ||
                url.starts_with("https://objects.githubusercontent.com/"));
    }
}
bool unmetered() {
    const HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(result))
        return false;
    bool allowed = false;
    {
        constexpr GUID manager{0xdcb00c01, 0x570f, 0x4a9b, {0x8d,0x69,0x19,0x9f,0xdb,0xa5,0x72,0x3b}};
        constexpr GUID cost{0xdcb00008, 0x570f, 0x4a9b, {0x8d,0x69,0x19,0x9f,0xdb,0xa5,0x72,0x3b}};
        Ref<INetworkCostManager> network;
        DWORD price = 0;
        allowed = SUCCEEDED(CoCreateInstance(manager, nullptr, CLSCTX_ALL, cost, network.any())) &&
                  SUCCEEDED(network->GetCost(&price, nullptr)) && price == NLM_CONNECTION_COST_UNRESTRICTED;
    }
    CoUninitialize();
    return allowed;
}
bool PetRange::valid() const {
    return total <= 1500000000 && offset >= 8 && offset < total && count >= 128 && count <= (32u << 20) && count <= total - offset;
}
wstring PetRange::bytes() const { return std::to_wstring(offset) + L"-" + std::to_wstring(offset + count - 1); }
bool PetRange::accepts(DWORD status, const wstring &range, std::optional<uint64_t> length) const {
    return valid() && status == 206 && (!length || *length == count) && range == L"bytes " + bytes() + L"/" + std::to_wstring(total);
}

namespace {
constexpr char petURL[] = "https://github.com/DaSilverFire/Shadow/releases/download/v" SHADOW_PET_VERSION
                          "/Shadow-Pets-" SHADOW_PET_VERSION ".shadowpack";
void transfer(const string &origin, uint64_t limit, const Work &work, const Sink &write, const PetRange *pet) {
    if (pet) require(pet->valid() && origin == petURL && limit == pet->count);
    work.check();
    Internet session(WinHttpOpen(L"ShadowUpdates", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    require(WinHttpSetTimeouts(session.h, 6000, 10000, 15000, 15000) != FALSE, offline);
    const bool catalog = origin == releaseIndex;
    const double deadline = now() + (pet ? 128 : limit <= maxCatalog ? 35 : 1800);
    string url = origin;
    for (int hop = 0; hop <= 3; ++hop) {
        work.check();
        if (!pet || hop) {
            if (pet && url.starts_with("https://github-releases.githubusercontent.com/")) {
                require(url.size() <= 16384 && url.find_first_of("\\#") == string::npos &&
                        std::all_of(url.begin(), url.end(), [](unsigned char c) { return c > 32 && c < 127; }));
            } else validDownload(url, hop != 0);
        }
        const auto slash = url.find('/', 8);
        require(slash != string::npos);
        const auto host = wide(url.substr(8, slash - 8).c_str()), path = wide(url.substr(slash).c_str());
        Internet connection(WinHttpConnect(session.h, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
        Internet request(WinHttpOpenRequest(connection.h, L"GET", path.c_str(), nullptr, nullptr, nullptr,
                                            WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH | WINHTTP_FLAG_ESCAPE_DISABLE));
        option(request.h, WINHTTP_OPTION_DISABLE_FEATURE, WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS);
        option(request.h, WINHTTP_OPTION_AUTOLOGON_POLICY, WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH);
        option(request.h, WINHTTP_OPTION_REDIRECT_POLICY, WINHTTP_OPTION_REDIRECT_POLICY_NEVER);
        wstring accept = catalog ? L"Accept: application/vnd.github+json\r\n" : L"Accept: application/octet-stream\r\n";
        if (pet) accept += L"Range: bytes=" + pet->bytes() + L"\r\nAccept-Encoding: identity\r\n";
        require(WinHttpSendRequest(request.h, accept.c_str(), DWORD(-1), nullptr, 0, 0, 0) &&
                WinHttpReceiveResponse(request.h, nullptr), offline);
        DWORD code = 0, bytes = sizeof code;
        require(WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr,
                                    &code, &bytes, nullptr) != FALSE, offline);
        if (!catalog && (code == 301 || code == 302 || code == 303 || code == 307 || code == 308)) {
            url = narrow(location(request.h));
            continue;
        }
        require(code != 403 && code != 429, "GitHub is limiting requests. Try again later.");
        if (!pet) require(code == 200, offline);
        DWORD stated = 0;
        bytes = sizeof stated;
        const bool fixed = WinHttpQueryHeaders(request.h, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                                nullptr, &stated, &bytes, nullptr) != FALSE;
        if (fixed)
            require(stated > 0 && stated <= limit);
        if (pet) {
            wchar_t range[128]{};
            bytes = sizeof range;
            require(WinHttpQueryHeaders(request.h, WINHTTP_QUERY_CONTENT_RANGE, nullptr, range, &bytes, nullptr) &&
                    pet->accepts(code, wstring(range, bytes / sizeof(wchar_t)), fixed ? std::optional<uint64_t>(stated) : std::nullopt),
                    "The server did not provide this pet’s exact range. Try the offline pack.");
        }
        std::array<uint8_t, 64 * 1024> buffer;
        uint64_t total = 0;
        for (;;) {
            work.check();
            require(now() < deadline, offline);
            DWORD got = 0;
            require(WinHttpReadData(request.h, buffer.data(), DWORD(buffer.size()), &got) != FALSE, offline);
            if (!got)
                break;
            require(got <= limit - total);
            total += got;
            write(buffer.data(), got);
        }
        require(total && (!fixed || total == stated) && (!pet || total == limit), offline);
        return;
    }
    throw std::runtime_error(offline);
}
} // namespace
void get(const string &origin, uint64_t limit, const Work &work, const Sink &write) {
    transfer(origin, limit, work, write, nullptr);
}
void getPet(const PetRange &pet, const Work &work, const Sink &write) {
    transfer(petURL, pet.count, work, write, &pet);
}
} // namespace win::updates
