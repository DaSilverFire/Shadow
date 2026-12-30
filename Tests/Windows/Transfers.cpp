// Exercise the actual Windows transfer loop against an in-memory WinHTTP
// adapter. Every outbound WinHTTP call is replaced, including on redirects.
#include "UpdatePackage.hpp"
#include <winhttp.h>
#include <netlistmgr.h>
#include <cstdio>

using namespace win;
using namespace win::updates;
namespace {
int checks = 0;
void test(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
    ++checks;
}
constexpr PetRange range{17345, 135790, 262311469};
const wstring header = L"bytes 17345-153134/262311469";
const wstring target =
    L"https://release-assets.githubusercontent.com/github-production-release-asset/123/signed?x=1&y=2";
struct Sample {
    wstring redirect = target, content = header;
    vector<wstring> hosts, urls, requested;
    bool fixed = true, cancel = false, repeat = false;
    DWORD length = DWORD(range.count), code = 206, available = DWORD(range.count);
    DWORD cursor = 0;
    int opened = 0, closed = 0;
    HINTERNET handle() {
        ++opened;
        return this;
    }
} entry;
HINTERNET start(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD) {
    return entry.handle();
}
HINTERNET testConnection(HINTERNET, LPCWSTR host, INTERNET_PORT port, DWORD) {
    test(port == INTERNET_DEFAULT_HTTPS_PORT, "HTTPS only");
    entry.hosts.emplace_back(host);
    return entry.handle();
}
HINTERNET request(HINTERNET, LPCWSTR method, LPCWSTR path, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD flags) {
    test(wstring(method) == L"GET" && (flags & WINHTTP_FLAG_SECURE), "secure GET");
    entry.urls.emplace_back(path);
    return entry.handle();
}
BOOL testRequestHeaders(HINTERNET, LPCWSTR headers, DWORD, LPVOID data, DWORD n, DWORD, DWORD_PTR) {
    test(!data && !n, "no request body");
    entry.requested.emplace_back(headers);
    return TRUE;
}
BOOL option(HINTERNET, DWORD which, LPVOID buffer, DWORD size) {
    test(buffer && size == sizeof(DWORD), "option DWORD");
    const auto value = *static_cast<DWORD *>(buffer);
    if (which == WINHTTP_OPTION_DISABLE_FEATURE)
        test(value ==
                 (WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS),
             "no cookies or forwarded credentials");
    if (which == WINHTTP_OPTION_AUTOLOGON_POLICY)
        test(value == WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH, "no ambient sign in");
    if (which == WINHTTP_OPTION_REDIRECT_POLICY)
        test(value == WINHTTP_OPTION_REDIRECT_POLICY_NEVER, "explicit redirects only");
    return TRUE;
}
BOOL query(HINTERNET, DWORD name, LPCWSTR, LPVOID value, DWORD *bytes, DWORD *) {
    const auto numeric = [&](DWORD v) {
        test(value && *bytes >= sizeof v, "numeric header");
        *static_cast<DWORD *>(value) = v;
        *bytes = sizeof v;
        return TRUE;
    };
    const auto text = [&](const wstring &s) {
        const auto length = DWORD((s.size() + 1) * sizeof(wchar_t));
        if (!value || *bytes < length) {
            *bytes = length;
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        std::memcpy(value, s.c_str(), length);
        *bytes = length - sizeof(wchar_t);
        return TRUE;
    };
    if (name == (WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER))
        return numeric((entry.urls.size() == 1 || entry.repeat) && !entry.redirect.empty() ? 302
                                                                                           : entry.code);
    if (name == WINHTTP_QUERY_LOCATION)
        return text(entry.redirect);
    if (name == (WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER) && entry.fixed)
        return numeric(entry.length);
    if (name == WINHTTP_QUERY_CONTENT_RANGE && !entry.content.empty())
        return text(entry.content);
    return FALSE;
}
BOOL read(HINTERNET, LPVOID data, DWORD maximum, DWORD *got) {
    *got = std::min({maximum, DWORD(15623), entry.available - entry.cursor});
    for (DWORD i = 0; i < *got; ++i)
        static_cast<uint8_t *>(data)[i] = uint8_t((entry.cursor + i) % 251);
    entry.cursor += *got;
    return TRUE;
}
} // namespace

#define WinHttpOpen start
#define WinHttpConnect ::testConnection
#define WinHttpOpenRequest ::request
#define WinHttpSendRequest ::testRequestHeaders
#define WinHttpReceiveResponse(a, b) TRUE
#define WinHttpSetOption ::option
#define WinHttpSetTimeouts(a, b, c, d, e) TRUE
#define WinHttpQueryHeaders ::query
#define WinHttpReadData ::read
#define WinHttpCloseHandle(a) (++entry.closed)
#include "../../Windows/App/UpdateTransport.cpp"
#undef WinHttpOpen
#undef WinHttpConnect
#undef WinHttpOpenRequest
#undef WinHttpSendRequest
#undef WinHttpReceiveResponse
#undef WinHttpSetOption
#undef WinHttpSetTimeouts
#undef WinHttpQueryHeaders
#undef WinHttpReadData
#undef WinHttpCloseHandle

namespace {
void exercise(bool success, PetRange r = range) {
    Work work;
    std::string data;
    bool got = false;
    try {
        getPet(r, work, [&](const uint8_t *p, size_t n) {
            data.append(reinterpret_cast<const char *>(p), n);
            if (entry.cancel)
                work.cancel = true;
        });
        got = true;
    } catch (const std::runtime_error &) {
    }
    test(entry.opened == entry.closed, "close every WinHTTP handle");
    test(got == success, "unexpected acceptance or refusal");
    if (success) {
        test(entry.urls[0] ==
                     L"/DaSilverFire/Shadow/releases/download/v0.7.0/Shadow-Pets-0.7.0.shadowpack" &&
                 entry.hosts[0] == L"github.com",
             "pinned release path");
        if (entry.requested.size() == 2)
            test(entry.hosts[1] != entry.hosts[0] && entry.urls[1].ends_with(L"?x=1&y=2"),
                 "preserve CDN query");
        test(data.size() == r.count && entry.cursor == r.count, "bounded transfer");
        for (size_t i = 0; i < data.size(); ++i)
            if (uint8_t(data[i]) != i % 251)
                throw std::runtime_error("payload order");
    }
    for (const auto &sent : entry.requested)
        test(sent == L"Accept: application/octet-stream\r\nRange: "
                     L"bytes=17345-153134\r\nAccept-Encoding: identity\r\n",
             "same uncompressed byte slice after redirect");
    test(data.size() <= range.count, "sink never sees excess data");
    if (entry.cancel)
        test(entry.cursor == 15623, "cancel after first block");
    entry = {};
}
} // namespace
int wmain() {
    try {
        exercise(true);
        entry.redirect.clear();
        exercise(true);
        entry.fixed = false;
        exercise(true);
        for (const auto *host :
             {L"objects.githubusercontent.com", L"github-releases.githubusercontent.com"}) {
            entry.redirect = L"https://" + wstring(host) + L"/item?x=1&y=2";
            exercise(true);
        }
        for (const auto *bad :
             {L"http://release-assets.githubusercontent.com/file",
              L"https://release-assets.githubusercontent.com.example.org/file",
              L"https://other.invalid/file", L"https://github.com/DaSilverFire/other/asset",
              L"https://objects.githubusercontent.com/file#fragment"}) {
            entry.redirect = bad;
            exercise(false);
        }
        entry.repeat = true;
        exercise(false);
        entry.cancel = true;
        exercise(false);
        for (DWORD code : {200, 404, 416, 403, 429, 500}) {
            entry.code = code;
            exercise(false);
        }
        for (const auto *bad : {L"", L"bytes 1-100/999", L"bytes 17345-153134/*",
                                L"bytes 17345-153135/262311469", L"bytes 17345-153134/262311468"}) {
            entry.content = bad;
            exercise(false);
        }
        for (int delta : {-1, 1}) {
            entry.length += delta;
            exercise(false);
            entry.available += delta;
            exercise(false);
            entry.fixed = false;
            entry.available += delta;
            exercise(false);
        }
        exercise(false, {7, 128, 800});
        exercise(false, {9, 127, 800});
        exercise(false, {8, UINT64_MAX, UINT64_MAX});
        std::printf("PASS %d checks on the WinHTTP range path, response validation, cancellation and "
                    "redirect handling. No network.\n",
                    checks);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
