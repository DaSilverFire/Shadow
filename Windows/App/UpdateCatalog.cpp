// The GitHub listing can only locate a release. No path, URL or version
// from that listing alone can authorize replacing the installed program.
#include "UpdatePackage.hpp"
#include "../ThirdParty/Monocypher/monocypher-ed25519.h"
#include "../ThirdParty/nlohmann/json.hpp"
#include <wincrypt.h>
#include <charconv>

namespace win::updates {
namespace {
using Json = nlohmann::json;
Json parse(string_view text, size_t limit) {
    require(!text.empty() && text.size() <= limit);
    size_t events = 0;
    return Json::parse(text.begin(), text.end(), [&](int depth, Json::parse_event_t, Json &) {
        require(depth <= 24 && ++events <= 180'000);
        return true;
    });
}
template<size_t n> std::array<uint8_t, n> decode(const string &base64) {
    std::array<uint8_t, n> bytes{};
    DWORD count = DWORD(n);
    require(base64.size() == (n + 2) / 3 * 4 && base64.find_first_of(" \n\r\t") == string::npos &&
            base64.find('\0') == string::npos &&
            CryptStringToBinaryA(base64.c_str(), DWORD(base64.size()), CRYPT_STRING_BASE64,
                                 bytes.data(), &count, nullptr, nullptr) && count == n);
    // Canonical round trip also rejects alternate padding and trailing text.
    std::array<char, (n + 2) / 3 * 4 + 1> encoded{};
    DWORD chars = DWORD(encoded.size());
    require(CryptBinaryToStringA(bytes.data(), DWORD(n), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF,
                                 encoded.data(), &chars) && base64 == encoded.data());
    return bytes;
}
string sha(const Json &field) {
    const string s = field.get<string>();
    require(s.size() == 64 && s.find_first_not_of("0123456789abcdef") == string::npos);
    return s;
}
uint64_t quantity(const Json &v, uint64_t limit) {
    require(v.is_number_unsigned() && v.get<uint64_t>() > 0 && v.get<uint64_t>() <= limit);
    return v.get<uint64_t>();
}
bool tagOk(const string &tag) {
    return tag.starts_with('v') && numbers(string_view(tag).substr(1)).has_value();
}
string filename(const string &v) { return "Shadow-" + v + "-Windows-x64.zip"; }
string fetch(const string &url, size_t limit, const Work &work, const Transport &read) {
    string text;
    read(url, limit, work, [&](const uint8_t *data, size_t n) {
        work.check();
        require(n <= limit - text.size());
        text.append(reinterpret_cast<const char *>(data), n);
    });
    work.check();
    return text;
}
} // namespace

Key publicKey() {
    // The public verification key in Art/Pipeline/Updates/Shadow.pub.
    return decode<32>("DxhM99sLjZOQs7DpFslO7DhBQRgIujv2l+OL3BmbaZQ=");
}
const vector<string> &paths() {
    // Packages contain data files and one executable. Do not let an
    // archive's directory entries or arbitrary paths decide where to write.
    static const vector<string> names{
        "Creator/Acorn.glb", "Creator/Acorn.shadowpet", "Creator/Fig.shadowpet", "Creator/README.md",
        "Licenses/AUTHORS", "Licenses/GCC-runtime.txt", "Licenses/GPL-3.0.txt", "Licenses/JSON.txt",
        "Licenses/MinGW-w64.txt", "Licenses/Monocypher.txt", "Licenses/Nunito.txt", "Licenses/winpthreads.txt",
        "Readme.txt", "Restore Cursor.cmd", "Start with a log.cmd", "Shadow.exe"
    };
    return names;
}
std::optional<Numbers> numbers(string_view v) {
    Numbers result{};
    if (v.empty() || v.size() > 23)
        return {};
    for (unsigned n = 0; n < result.size(); ++n) {
        const auto dot = v.find('.');
        const auto part = v.substr(0, dot);
        if (part.empty() || part.size() > 5 || (part.size() > 1 && part.front() == '0'))
            return {};
        const auto *end = part.data() + part.size();
        const auto r = std::from_chars(part.data(), end, result[n]);
        if (r.ec != std::errc() || r.ptr != end || result[n] > 65535)
            return {};
        if (dot == string_view::npos) {
            // A nonzero fourth field is a point fix in the 0.4+ series.
            // It must never turn a preview into a stable or legacy release.
            const bool point = result[0] == 0 && result[1] >= 4 && result[3] > 0;
            return n == 0 || (n == 3 && result[0] != 1 && !point) ? std::nullopt : std::optional{result};
        }
        v.remove_prefix(dot + 1);
    }
    return {};
}
// Keep the displayed components literal. The public numbering restarts
// after Play, then moves to four fields for the stable series. A separate
// signed Windows build must still increase across every transition.
std::optional<std::pair<unsigned, Numbers>> releaseOrder(string_view v) {
    const auto n = numbers(v);
    if (!n)
        return {};
    const bool stable = (*n)[0] == 1 && std::count(v.begin(), v.end(), '.') == 3;
    const bool preview = (*n)[0] == 0 && (*n)[1] >= 4;
    return std::pair{stable ? 2u : preview ? 1u : 0u, *n};
}
std::optional<Release> latest(string_view text) {
    auto rows = parse(text, maxCatalog);
    require(rows.is_array());
    std::optional<Release> best;
    for (const auto &row : rows) {
        if (!row.is_object() || row.value("draft", true) || row.value("prerelease", true))
            continue;
        const auto tag = row.value("tag_name", "");
        if (!tagOk(tag) || !row.contains("assets") || !row["assets"].is_array())
            continue;
        std::optional<string> label;
        unsigned feeds = 0;
        constexpr string_view suffix = "-Windows-x64.zip", prefix = "Shadow-";
        for (const auto &asset : row["assets"]) {
            if (!asset.is_object() || asset.value("state", "") != "uploaded")
                continue;
            const auto name = asset.value("name", "");
            if (name == feedName)
                ++feeds;
            if (!name.starts_with(prefix) || !name.ends_with(suffix) || name.size() <= prefix.size() + suffix.size())
                continue;
            const auto v = name.substr(prefix.size(), name.size() - prefix.size() - suffix.size());
            if (releaseOrder(v) && (!label || releaseOrder(v) > releaseOrder(*label)))
                label = v;
        }
        if (!label)
            continue;
        const auto seq = releaseOrder(*label);
        if (!best || seq > releaseOrder(best->label) ||
            (seq == releaseOrder(best->label) && !best->signedFeed && feeds == 1))
            best = Release{*label, tag, feeds == 1};
    }
    return best;
}
string Release::url(const string &name) const {
    require(tagOk(tag) && numbers(label) && (name == feedName || name == filename(label)));
    return string(releaseSite) + "/download/" + tag + "/" + name;
}
Package authenticate(string_view bytes, const Key &key, const std::optional<Release> &expected) {
    try {
        const auto env = parse(bytes, maxFeed);
        const auto payload = env.at("payload").get<string>();
        const auto signature = decode<64>(env.at("signature").get<string>());
        const auto message = domain + payload;
        require(crypto_ed25519_check(signature.data(), key.data(), reinterpret_cast<const uint8_t *>(message.data()), message.size()) == 0);
        const auto v = parse(payload, maxFeed);
        require(v.at("format") == 1 && v.at("product") == "local.shadowcat.companion" && v.at("platform") == "windows-x64");
        Package p;
        p.envelope = string(bytes);
        p.release = {v.at("version").get<string>(), v.at("tag").get<string>(), true};
        require(numbers(p.release.label) && tagOk(p.release.tag));
        if (expected)
            require(expected->signedFeed && p.release.label == expected->label && p.release.tag == expected->tag);
        p.revision = int(quantity(v.at("build"), 65535));
        require(releaseOrder(p.release.label) > releaseOrder(version) && p.revision > build,
                "This update is for the same or an older version of Shadow.");
        p.file = v.at("file").get<string>();
        require(p.file == filename(p.release.label));
        p.size = quantity(v.at("size"), maxZip);
        p.hash = sha(v.at("sha256"));
        p.notes = v.value("notes", "");
        require(p.notes.size() <= 1024 && p.notes.find('\0') == string::npos);
        const auto &files = v.at("files");
        require(files.is_array() && files.size() == paths().size());
        uint64_t end = 0;
        for (const auto &item : files) {
            File f{item.at("name").get<string>(), sha(item.at("sha256")), quantity(item.at("offset"), p.size),
                   quantity(item.at("size"), p.size)};
            require(std::find(paths().begin(), paths().end(), f.name) != paths().end() &&
                    std::none_of(p.files.begin(), p.files.end(), [&](const File &other) { return f.name == other.name; }));
            require(f.offset >= end && f.size <= p.size - f.offset);
            end = f.offset + f.size;
            p.files.push_back(std::move(f));
        }
        return p;
    } catch (const Json::exception &) {
        throw std::runtime_error(invalid);
    }
}
Package localPackage(const Path &chosen, const Key &key) {
    require(chosen.is_absolute() && isPlain(chosen, false));
    const bool feed = chosen.filename() == feedName;
    const Path base = chosen.parent_path();
    require(isPlain(base / feedName, false), "Keep the Windows ZIP and Shadow-Windows.json together.");
    auto p = authenticate(readText(base / feedName, maxFeed), key);
    require(feed || chosen.filename() == p.file);
    p.local = base / p.file;
    require(isPlain(p.local, false), "Keep the Windows ZIP and Shadow-Windows.json together.");
    return p;
}
Result check(const Work &work, const Transport &read, const Key &key) {
    std::optional<Release> current;
    try {
        current = latest(fetch(releaseIndex, maxCatalog, work, read));
    } catch (const Json::exception &) {
        throw std::runtime_error("GitHub returned an unreadable release list. Try again later.");
    }
    if (!current)
        return {Phase::Failed, {}, "No Windows release found. Try again later."};
    const auto &v = current->label;
    if (releaseOrder(v) < releaseOrder(version))
        return {Phase::Ahead, v, "Your copy is newer than the public Windows release (" + v + ")."};
    if (releaseOrder(v) == releaseOrder(version))
        return {Phase::Current, v, "You’re running the latest Windows release."};
    if (!current->signedFeed)
        return {Phase::Manual, v, "Windows " + v + " is on GitHub. A verified in-app update isn’t available."};
    auto pkg = authenticate(fetch(current->url(feedName), maxFeed, work, read), key, current);
    return {Phase::Available, v, "Shadow " + v + " is available.", std::make_shared<Package>(std::move(pkg))};
}
} // namespace win::updates
