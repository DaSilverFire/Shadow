// Isolated test client for the production updater. Does not link the
// desktop, cursor guard or preferences. No network in the normal suite.
#include "UpdatePackage.hpp"
#include "../ThirdParty/nlohmann/json.hpp"
#include <cstdio>
using namespace win;
using namespace win::updates;
namespace {
int checks = 0;
void test(bool ok, const char *name) { require(ok, name); ++checks; }
template<class F> void rejects(const char *what, F operation) {
    try { operation(); } catch (const std::exception &) { ++checks; return; }
    throw std::runtime_error(what);
}
Key testKey(const Path &fixture) {
    const auto bytes = readText(fixture / "test.pub", 32);
    Key key{};
    require(bytes.size() == key.size());
    std::memcpy(key.data(), bytes.data(), bytes.size());
    require(key != publicKey());
    return key;
}
string listing(const string &label, bool feed = true, string tag = "v4.0") {
    return "{\"draft\":false,\"prerelease\":false,\"tag_name\":\"" + tag +
           "\",\"assets\":[{\"name\":\"Shadow-" + label + "-Windows-x64.zip\",\"state\":\"uploaded\"}" +
           (feed ? ",{\"name\":\"Shadow-Windows.json\",\"state\":\"uploaded\"}" : "") + "]}";
}
// Read a finished pair without staging, launching or installing anything.
// A current copy must authenticate its record but refuse a self-update.
void inspectPair(const Path &folder, const Path &distribution) {
    const auto bytes = readText(distribution / feedName, maxFeed);
    const auto env = nlohmann::json::parse(bytes);
    const auto payload = nlohmann::json::parse(env.at("payload").get<string>());
    const auto tag = payload.at("tag").get<string>(), label = payload.at("version").get<string>();
    const auto offer = latest("[" + listing(label, true, tag) + "]");
    if constexpr (build == 59) {
        test(label == "0.4.3.1" && !offer && !numbers(label), "59 must skip the point fix");
        rejects("59 must decline the file update",
                [&] { localPackage(distribution / feedName, publicKey()); });
        std::puts("PASS 59 skips 0.4.3.1 in the listing and declines its signed file update.");
        return;
    }
    test(offer && offer->signedFeed && label == version && tag == "v" + label &&
             payload.at("build") == build,
         "current release identity");
    bool current = false;
    try {
        authenticate(bytes, publicKey(), *offer);
    } catch (const std::runtime_error &e) {
        current = !std::strcmp(e.what(), "This update is for the same or an older version of Shadow.");
    }
    test(current, "signature must verify and the current build must reject reinstallation");
    const string name = "Shadow-" + label + "-Windows-x64.zip";
    test(payload.at("file") == name, "ZIP filename");
    const auto zip = readText(distribution / name, maxZip);
    test(payload.at("size") == zip.size() && payload.at("sha256") == bytesDigest(zip), "whole ZIP");
    const auto &files = payload.at("files");
    test(files.size() == paths().size(), "signed file count");
    uint64_t prior = 0;
    for (size_t i = 0; i < paths().size(); ++i) {
        const auto &row = files.at(i);
        const auto length = row.at("size").get<uint64_t>(), start = row.at("offset").get<uint64_t>();
        test(row.at("name") == paths()[i] && start >= prior && start < zip.size() && length &&
                 length <= zip.size() - start,
             "signed file order and offsets");
        const auto data = string_view(zip).substr(start, length);
        test(row.at("sha256") == bytesDigest(data) && data == readText(folder / paths()[i], length),
             "extracted program and signed ZIP bytes agree");
        prior = start + length;
    }
    checkIdentity(folder / "Shadow.exe", label, build);
    rejects("wrong internal build", [&] { checkIdentity(folder / "Shadow.exe", label, build - 1); });
    if (label == "0.4.3.1")
        rejects("missing literal point fix",
                [&] { checkIdentity(folder / "Shadow.exe", "0.4.3", build); });
    std::printf(
        "PASS Windows x64 %s build %d, pinned signature, %llu files, same-version refusal, ZIP %s\n",
        version, build, static_cast<unsigned long long>(files.size()), bytesDigest(zip).c_str());
}
void catalog(const Path &fixture, const Key &key) {
    test(numbers("3.10") > numbers("3.9.12") && numbers("3.8") == numbers("3.8.0"), "numeric order");
    for (const auto &s : {"v3", "4", "3.9b", "3..8", "02.1", "2.1.", "3.8.0.2", "-1.2", "3.8/..", "65536.1"})
        test(!numbers(s), "bad version");
    for (auto [a, b] : {std::pair{"3.8.4", "0.4.0"}, {"0.4.0", "0.4.1"},     {"0.4.1", "0.4.2"},
                        {"0.4.2", "0.4.3"},          {"0.4.3", "0.4.4"},     {"0.4.4", "0.5.0"},
                        {"0.5.0", "0.5.1"},          {"0.5.1", "0.5.1.1"},   {"0.5.1.1", "0.5.2"},
                        {"0.5.2", "0.5.2.1"},        {"0.5.2.1", "0.5.3"},   {"0.5.10", "0.6.0"},
                        {"0.6.0", "0.6.0.1"},        {"0.6.0.1", "0.6.1"},   {"0.6.1", "0.6.1.1"},
                        {"0.6.1.1", "0.6.2"},        {"0.4.9", "0.4.10"},    {"0.4.10", "0.5.0"},
                        {"0.9.10", "1.0.0.0"},       {"1.0.0.9", "1.0.0.10"}}) {
        test(releaseOrder(a) < releaseOrder(b), "release transition");
        for (bool newerFirst : {false, true}) {
            auto got =
                latest("[" + listing(newerFirst ? b : a) + "," + listing(newerFirst ? a : b) + "]");
            test(got && got->label == b, "release listing order is irrelevant");
        }
    }
    test(releaseOrder("1.0") < releaseOrder("0.4.0") && releaseOrder("0.4.0") < releaseOrder("1.0.0.0"),
         "legacy 1.x cannot impersonate stable");
    test(numbers("0.4.0") == Numbers{0, 4, 0, 0} && numbers("1.2.3.4") == Numbers{1, 2, 3, 4},
         "literal resource components");
    const auto mixed = latest("[" + listing("0.4.3.1", true, "v0.4.3.1") + "," + listing("0.4.3") + "]");
    if constexpr (build <= 59) {
        test(!releaseOrder("0.4.3.1") && !latest("[" + listing("0.4.3.1") + "]"),
             "the shipped reader skips four-part previews");
        test(mixed && mixed->label == "0.4.3", "previous offer stays intact");
    } else {
        test(mixed && mixed->label == "0.4.3.1" && mixed->tag == "v0.4.3.1",
             "preview point fix sorts above the base version");
        for (const auto *invalid :
             {"0.4.3.0", "0.3.7.1", "0.4.3.01", "0.4.3.1.2", "2.0.0.2", "0.4.3.65536"})
            test(!numbers(invalid), "noncanonical fourth component");
        test(releaseOrder("0.4.3") < releaseOrder("0.4.3.1") &&
                 releaseOrder("0.4.3.1") < releaseOrder("0.4.3.10") &&
                 releaseOrder("0.4.3.10") < releaseOrder("0.4.4") &&
                 releaseOrder("0.4.3.1") < releaseOrder("1.0.0.0"),
             "point fixes retain release order");
    }
    auto draft = listing("9.8"), prerelease = listing("9.7"), pending = listing("9.6");
    draft.replace(draft.find("false"), 5, "true");
    prerelease.replace(prerelease.rfind("false"), 5, "true");
    pending.replace(pending.find("uploaded"), 8, "open");
    const auto rows = "[" + listing("3.9") + "," + draft + "," + prerelease + "," + listing("3.10", false) +
                      "," + listing("3.10") + "," + pending + "," + listing("9.5", false, "v4/../") + "]";
    auto best = latest(rows);
    test(best && best->label == "3.10" && best->signedFeed, "choose stable Windows file independently of tag");
    test(!latest("[]"), "empty listing");
    rejects("oversized catalog", [] { latest(string(maxCatalog + 1, ' ')); });
    rejects("excessive nesting", [] { latest(string(70, '[') + string(70, ']')); });
    validDownload(releaseIndex, false);
    validDownload(best->url(feedName), false);
    validDownload("https://release-assets.githubusercontent.com/github-production-release-asset/x?token=test", true);
    for (const string url : {"http://github.com/example", "https://github.com/other/Shadow/releases/download/v4.0/Shadow-Windows.json",
         "https://github.com/DaSilverFire/Shadow/releases/download/v4.0/../../shadow.exe", "https://elsewhere.invalid/",
         "https://release-assets.githubusercontent.com.evil.invalid/name", "https://objects.githubusercontent.com@elsewhere.invalid/item",
         "https://objects.githubusercontent.com/one\\two", "https://objects.githubusercontent.com/a\r\nheader"}) {
        rejects("invalid asset origin", [&] { validDownload(url, false); });
        rejects("invalid asset redirect", [&] { validDownload(url, true); });
    }
    Work work;
    string row;
    int calls = 0;
    const auto source = [&](const string &url, uint64_t limit, const Work &, const Sink &write) {
        ++calls;
        const string data = url == releaseIndex ? "[" + row + "]" : readText(fixture / feedName, maxFeed);
        test(data.size() <= limit, "limits");
        if (url != releaseIndex)
            test(url == string(releaseSite) + "/download/v4.0/Shadow-Windows.json", "only the release feed");
        for (size_t i = 0; i < data.size(); i += 67)
            write(reinterpret_cast<const uint8_t *>(data.data() + i), std::min<size_t>(67, data.size() - i));
    };
    row = listing("3.6.1", false, "v3.7");
    test(check(work, source, key).phase == Phase::Ahead && calls == 1, "no downgrade on mixed Mac release");
    row = listing(version);
    test(check(work, source, key).phase == Phase::Current && calls == 2, "current version");
    row = listing("0.7.2", false);
    test(check(work, source, key).phase == Phase::Manual && calls == 3, "no unattended unsigned updates");
    row = listing("0.7.2");
    const auto r = check(work, source, key);
    test(r.phase == Phase::Available && r.package && r.latest == "0.7.2" && calls == 5,
         "check never downloads a package");
    auto later = listing("1.0.0.0");
    later.replace(later.find("false"), 5, "true");
    auto beta = listing("0.9.99");
    beta.replace(beta.rfind("false"), 5, "true");
    row = listing("3.8.4") + "," + later + "," + listing("0.7.2") + "," + beta;
    test(check(work, source, key).phase == Phase::Available,
         "skip draft and prerelease even across a numbering change");
    row = listing("3.8.4") + "," + listing(version);
    test(check(work, source, key).phase == Phase::Current,
         "keep the preview ahead of the old numbering");
    row = listing("0.9.98");
    rejects("feed mismatch", [&] { check(work, source, key); });
    work.cancel = true;
    rejects("cancelled lookup", [&] { check(work, source, key); });
    std::puts("Catalog, mixed-platform tags, redirects, manual fallback and cancellation passed.");
}
int client(const Path &root) {
    const auto fixture = root / "Fixture";
    const auto key = testKey(fixture);
    const auto p = localPackage(fixture / feedName, key);
    Work work;
    auto staged = download(p, root, work, {});
    auto child = prepare(*staged, work);
    if (isPlain(root / "cancel.flag", false)) {
        child.reset();
        staged.reset();
        writeText(root / "cancelled.txt", "cancelled");
        return 0;
    }
    require(child->start());
    staged->keep = true;
    return 0;
}
void rehearsal(const Path &fixture, const Path &out, const char *type) {
    const auto root = out / type;
    const auto live = root / "Shadow.exe";
    fs::create_directories(root / "Fixture");
    const auto pkg = localPackage(fixture / feedName, testKey(fixture));
    for (const auto &f : {string(feedName), pkg.file, string("test.pub")})
        fs::copy_file(fixture / f, root / "Fixture" / f);
    fs::create_directory(root / "Licenses");
    fs::create_directory(root / "Creator");
    fs::copy_file(Path(thisFile()), live);
    test(digest(live) == digest(thisFile()), "test client copy");
    for (const auto &file : paths())
        if (file != "Shadow.exe")
            writeText(root / file, "old " + file);
    writeText(root / "other.txt", "unrelated");
    writeText(root / "Creator/My pet.shadowpet", "personal model");
    const bool lock = string(type) == "Locked", fails = string(type) == "Failed", cancel = string(type) == "Cancelled";
    Handle blocked;
    if (lock) {
        blocked = Handle(CreateFileW((root / "Readme.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
        test(bool(blocked), "hold only test file");
    }
    if (fails || cancel)
        writeText(root / (cancel ? "cancel.flag" : "fail.flag"), "test");
    const bool good = !fails && !lock && !cancel;
    const auto stamp = root / (good ? "new.txt" : cancel ? "cancelled.txt" : "restored.txt");
    STARTUPINFOW state{};
    state.cb = sizeof state;
    PROCESS_INFORMATION pi{};
    auto cmd = L"\"" + live.wstring() + L"\" --exercise";
    test(CreateProcessW(live.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, root.c_str(), &state, &pi),
         "start private update client");
    Handle child(pi.hProcess), thread(pi.hThread);
    DWORD exitCode = 1;
    test(WaitForSingleObject(child.h, 90000) == WAIT_OBJECT_0 && GetExitCodeProcess(child.h, &exitCode) && !exitCode,
         "private client could not hand off");
    const double deadline = now() + 65;
    while (!fs::exists(stamp) && now() < deadline)
        Sleep(100);
    test(isPlain(stamp, false), "relaunch or rollback timed out");
    blocked.close();
    if (good)
        verify(root, pkg);
    else {
        test(digest(live) == digest(thisFile()), "restore exact program");
        for (const auto &name : paths())
            if (name != "Shadow.exe")
                test(readText(root / name, 512) == "old " + name, "rollback of companion file");
    }
    test(readText(root / "other.txt", 64) == "unrelated" && readText(root / "Creator/My pet.shadowpet", 64) == "personal model",
         "existing files must not be touched");
    int backups = 0;
    for (const auto &entry : fs::directory_iterator(root)) {
        const auto name = entry.path().filename().wstring();
        if (name.starts_with(L"Shadow backup ")) {
            ++backups;
            test(digest(entry.path() / "Shadow.exe") == digest(thisFile()), "backup program");
            for (const auto &file : paths())
                if (file != "Shadow.exe")
                    test(readText(entry.path() / file, 512) == "old " + file, "backup files");
        }
        test(!name.starts_with(L".shadow-update-"), "left staging files behind");
    }
    test(backups == (cancel ? 0 : 1), "backup count");
    std::printf("%s: checked program, 15 companions, backup, unrelated files and cleanup\n", type);
}
void payload(const Path &fixture, const Path &out, const Key &key) {
    auto original = readText(fixture / feedName, maxFeed);
    auto p = authenticate(original, key);
    test(p.release.label == "0.7.2" && p.revision == 65000 && p.files.size() == 16, "signed record");
    rejects("test key accepted by real app", [&] { authenticate(original, publicKey()); });
    rejects("wrong tag", [&] { authenticate(original, key, Release{"0.7.2", "v4.1", true}); });
    auto altered = original;
    altered.at(altered.find("0.7.2")) = '4';
    rejects("modified release", [&] { authenticate(altered, key); });
    for (const auto *v : {"0.7.2", "0.7.9", "0.7.10", "1.0.0.0"})
        test(authenticate(readText(fixture / (string(v) + ".json"), maxFeed), key).release.label == v,
             "signed transition label");
    for (auto name : {"3.8.4", "0.4.0", "0.4.1", "0.4.2", "0.4.3", "0.4.3.1", "samebuild", "previousbuild", "old", "lower", "badname", "product", "arch", "url",
                      "huge", "duplicate", "traversal", "overlap", "outside"})
        rejects(name, [&] { authenticate(readText(fixture / (string(name) + ".json"), maxFeed), key); });
    const auto zip = readText(fixture / p.file, maxZip);
    if constexpr (build == 59)
        rejects("old reader skips four components",
                [&] { authenticate(readText(fixture / "0.7.1.1.json", maxFeed), key); });
    else
        test(authenticate(readText(fixture / "0.7.1.1.json", maxFeed), key).release.label == "0.7.1.1",
             "strictly later signed point fix recognized");
    if constexpr (build >= 150) {
        for (const auto *v : {"0.7.0.1.json", "0.7.1.json"})
            rejects(v, [&] { authenticate(readText(fixture / v, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.7.1.json", maxFeed), key).release.label == "0.7.1",
             "an earlier reader recognizes the signed Celebration release");
    }
    if constexpr (build >= 140) {
        for (auto label : {"0.6.1.1.json", "0.6.2.json", "0.6.9.json", "0.6.10.json", "0.7.0.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.7.0.json", maxFeed), key).release.label == "0.7.0",
             "an earlier reader recognizes the signed Playroom release");
    }
    if constexpr (build >= 130) {
        for (auto label : {"0.6.0.1.json", "0.6.1.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.6.1.json", maxFeed), key).release.label == "0.6.1",
             "earlier readers recognize the signed cursor release");
    }
    if constexpr (build >= 118) {
        for (auto label : {"0.5.2.1.json", "0.5.3.json", "0.5.9.json", "0.5.10.json", "0.6.0.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.6.0.json", maxFeed), key).release.label == "0.6.0",
             "earlier readers recognize the signed Living Desktop release");
    }
    if constexpr (build >= 86) {
        for (auto label : {"0.5.1.1.json", "0.5.2.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.5.2.json", maxFeed), key).release.label == "0.5.2",
             "earlier readers recognize the signed Creator release");
    }
    if constexpr (build >= 78) {
        for (auto label : {"0.5.0.1.json", "0.5.1.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    }
    if constexpr (build >= 64) {
        for (auto label : {"0.4.4.1.json", "0.4.9.json", "0.4.10.json", "0.5.0.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    }
    if constexpr (build > 60) {
        for (auto label : {"0.4.3.2.json", "0.4.4.json"})
            rejects(label, [&] { authenticate(readText(fixture / label, maxFeed), key); });
    } else {
        test(authenticate(readText(fixture / "0.4.4.json", maxFeed), key).release.label == "0.4.4",
             "0.4.3 and 0.4.3.1 readers accept the signed three-component release");
    }
    const auto transport = [&](const string &url, uint64_t n, const Work &, const Sink &write) {
        test(url == string(releaseSite) + "/download/v4.0/" + p.file && n == zip.size(), "pinned download");
        for (size_t i = 0; i < zip.size(); i += 1103)
            write(reinterpret_cast<const uint8_t *>(zip.data() + i), std::min<size_t>(1103, zip.size() - i));
    };
    Work w;
    const auto root = out / "Streaming";
    fs::create_directory(root);
    writeText(root / "untouched.txt", "before");
    {
        auto staged = download(p, root, w, transport);
        test(w.progress == 100 && !fs::exists(root / "Shadow.exe"), "staging before consent");
        verify(staged->stage, p);
        const auto example = staged->stage / "Creator/Acorn.glb";
        fs::remove(example);
        writeText(example, "different");
        rejects("tamper after staging", [&] { verify(staged->stage, p); });
    }
    for (int mode = 0; mode < 4; ++mode) {
        Work token;
        rejects("incomplete, corrupt, oversized or cancelled transfer", [&] {
            download(p, root, token, [&](const string &, uint64_t, const Work &, const Sink &write) {
                string sample = zip;
                if (mode == 0)
                    sample.resize(sample.size() - 1);
                if (mode == 1)
                    sample[500] ^= 1;
                if (mode == 2)
                    sample.push_back('x');
                if (mode == 3) {
                    write(reinterpret_cast<const uint8_t *>(sample.data()), 1530);
                    token.cancel = true;
                }
                write(reinterpret_cast<const uint8_t *>(sample.data()), sample.size());
            });
        });
        test(std::distance(fs::directory_iterator(root), fs::directory_iterator{}) == 1, "cancelled partial left behind");
    }
    for (const auto bad : {"wronghash.json", "wrongbuild.json"})
        rejects(bad, [&] { download(authenticate(readText(fixture / bad, maxFeed), key), root, w, transport); });
    auto local = localPackage(fixture / p.file, key);
    test(local.local == fixture / p.file, "choose ZIP locally");
    { auto verified = download(local, root, w, {}); test(verified->package.size == zip.size(), "local package"); }
    test(readText(root / "untouched.txt", 64) == "before", "no partial install");
    std::puts("Signature, product, version, x64, local ZIP, signed offsets, hashes, cancellation and tamper checks passed.");
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    const Path self(thisFile()), root = self.parent_path();
    const wstring action = argc > 1 ? argv[1] : L"";
    try {
        if (self.filename() == "Shadow.exe") {
            if (action == L"--apply-shadow-update")
                return applyWithKey(argc, argv, testKey(root.parent_path() / "Fixture"));
            if (action == L"--exercise")
                return client(root);
            if (action == L"--shadow-update-restored") {
                writeText(root / "restored.txt", "old");
                return 0;
            }
            if (action == L"--updated-shadow") {
                if (isPlain(root / "fail.flag", false))
                    return 8;
                signalReady(argc, argv);
                Sleep(400);
                writeText(root / "new.txt", "new");
                return 0;
            }
            return 2;
        }
        // Verify a real packaged build with a disposable key. Never launch it.
        if (argc == 4 && action == L"--next-package") {
            const Path folder = fs::absolute(argv[2]), trial = fs::absolute(argv[3]);
            const auto key = testKey(folder);
            const auto data = readText(folder / feedName, maxFeed);
            const auto offer = latest("[" + listing("0.7.1", true, "v0.7.1") + "]");
            test(offer && offer->signedFeed && offer->label == "0.7.1",
                 "discover the three-component version");
            rejects("never trust a disposable key in the app",
                    [&] { authenticate(data, publicKey(), *offer); });
            if (string(version) != "0.7.1") {
                test(fs::create_directory(trial), "fresh output");
                const auto pkg = localPackage(folder / feedName, key);
                test(pkg.release.label == "0.7.1" && pkg.revision > build, "upgrade to a newer build");
                Work work;
                const auto staged = download(pkg, trial, work, {});
                verify(staged->stage, pkg);
                checkIdentity(staged->stage / "Shadow.exe", "0.7.1", pkg.revision);
                test(!fs::exists(trial / "Shadow.exe"), "no update without consent");
                std::printf("PASS %s (%d) to 0.7.1 (%d), original reader, local test signature, 16 "
                            "staged files verified, no installation.\n",
                            version, build, int(pkg.revision));
            } else {
                rejects("current version cannot reinstall itself",
                        [&] { authenticate(data, key, *offer); });
                std::puts("PASS 0.7.1 rejects a self-update.");
            }
            return 0;
        }
        if (argc == 4 && action == L"--inspect-pair") {
            inspectPair(fs::absolute(argv[2]), fs::absolute(argv[3]));
            return 0;
        }
        if (argc == 2 && action == L"--public") {
            const auto r = check(Work{}, get, publicKey());
            std::printf("Windows %s, %s\n", r.latest.c_str(), r.message.c_str());
            return r.phase == Phase::Failed ? 1 : 0;
        }
        if (argc != 3)
            return 2;
        const Path fixture = fs::absolute(argv[1]), out = fs::absolute(argv[2]);
        test(fs::create_directory(out), "use a fresh output directory");
        const auto key = testKey(fixture);
        catalog(fixture, key);
        payload(fixture, out, key);
        for (auto kind : {"Success", "Cancelled", "Failed", "Locked"})
            rehearsal(fixture, out, kind);
        std::printf("PASS %d updater checks\n", checks);
        return 0;
    } catch (const std::exception &error) {
        if (self.filename() == "Shadow.exe")
            try { writeText(root / "client-error.txt", error.what()); } catch (...) {}
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, error.what());
        return 1;
    }
}
