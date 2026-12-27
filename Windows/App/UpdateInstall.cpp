// A verified copy of this running version waits in the backup directory.
// It has no paths on the command line. Recheck the signed table and every
// staged file after the app exits, then replace only known application files.
#include "UpdatePackage.hpp"

namespace win::updates {
namespace {
constexpr wchar_t applyVerb[] = L"--apply-shadow-update";
constexpr wchar_t readyVerb[] = L"--updated-shadow";
constexpr wchar_t failedVerb[] = L"--shadow-update-restored";
wstring eventName(const wstring &id, const wchar_t *suffix) { return L"Local\\ShadowUpdate-" + id + suffix; }
wstring backupName(const wstring &id) { return L"Shadow backup " + wide(version) + L" - " + id.substr(0, 10); }
bool samePath(const Path &a, const Path &b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}
Handle makeEvent(const wstring &id, const wchar_t *suffix) {
    Handle h(CreateEventW(nullptr, TRUE, FALSE, eventName(id, suffix).c_str()));
    require(h && GetLastError() != ERROR_ALREADY_EXISTS, problem);
    return h;
}
Handle launch(const Path &path, const wstring &args) {
    require(isPlain(path.parent_path(), true) && isPlain(path, false));
    auto cmd = L"\"" + path.wstring() + L"\" " + args;
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION child{};
    require(CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW,
                           nullptr, path.parent_path().c_str(), &start, &child) != FALSE,
            "Windows couldn’t start Shadow. Your previous copy is still available.");
    CloseHandle(child.hThread);
    return Handle(child.hProcess);
}
bool present(const Path &file) {
    const DWORD a = GetFileAttributesW(file.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        require(GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND, problem);
        return false;
    }
    require(isPlain(file, false), problem);
    return true;
}
void removeBackup(const Path &backup) {
    if (backup.empty() || !isPlain(backup, true))
        return;
    for (const auto &name : paths()) {
        const auto p = backup / name;
        if (isPlain(p.parent_path(), true) && isPlain(p, false))
            DeleteFileW(p.c_str());
    }
    for (const auto &dir : {"Creator", "Licenses"})
        if (isPlain(backup / dir, true))
            RemoveDirectoryW((backup / dir).c_str());
    RemoveDirectoryW(backup.c_str());
}
void replace(const Path &from, const Path &to) {
    // A guard may need a moment to release the old executable after a
    // clean shutdown. No other process is terminated to release a file.
    for (int attempt = 0; attempt != 41; ++attempt) {
        if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH | MOVEFILE_REPLACE_EXISTING))
            return;
        const auto error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED)
            break;
        Sleep(100);
    }
    throw std::runtime_error(problem);
}
bool restore(const Path &root, const Path &stage, const Path &backup, const vector<string> &changed) {
    bool ok = true;
    for (auto it = changed.rbegin(); it != changed.rend(); ++it) {
        const auto old = backup / *it, live = root / *it, temp = stage / *it;
        try {
            if (present(old)) {
                require(CopyFileW(old.c_str(), temp.c_str(), TRUE) && digest(temp) == digest(old));
                replace(temp, live);
            } else if (present(live))
                require(DeleteFileW(live.c_str()) != FALSE);
        } catch (...) { ok = false; }
    }
    return ok;
}
// Called only after the verified parent has opted in and fully exited.
int exchangeFiles(const Path &root, const Path &stage, const Path &backup, const wstring &id, const Key &key) {
    const auto live = root / "Shadow.exe";
    vector<string> changed;
    bool started = false;
    try {
        safeRoot(root);
        safeRoot(stage);
        safeRoot(backup);
        const Package p = authenticate(readText(stage / feedName, maxFeed), key);
        verify(stage, p);
        checkIdentity(live, version, build);
        for (const auto &entry : paths()) {
            const auto old = backup / entry, current = root / entry;
            const bool have = present(old);
            require(have == present(current) && (!have || digest(old) == digest(current)), problem);
        }
        for (const char *folder : {"Creator", "Licenses"})
            require(isPlain(root / folder, true) || CreateDirectoryW((root / folder).c_str(), nullptr), problem);
        changed.reserve(paths().size());
        for (const auto &entry : paths()) {
            // Shadow.exe is last. Nothing in the profile or model library
            // ever belongs to this list.
            const auto source = stage / entry;
            const auto item = std::find_if(p.files.begin(), p.files.end(), [&](const File &f) { return f.name == entry; });
            require(item != p.files.end() && digest(source, item->size) == item->hash);
            if (isPlain(root / entry, false) && digest(root / entry) == item->hash)
                continue;
            string record = entry;
            replace(source, root / entry);
            changed.push_back(std::move(record));
        }
        verify(root, p);
        auto acknowledged = makeEvent(id, L"-running");
        auto child = launch(live, wstring(readyVerb) + L" " + id);
        started = true;
        HANDLE events[]{child.h, acknowledged.h};
        const auto status = WaitForMultipleObjects(2, events, FALSE, 45000);
        if (status == WAIT_OBJECT_0) {
            started = false;
            throw std::runtime_error("The new Shadow closed during startup.");
        }
        // A slow launch is not permission to stop the application. The
        // whole previous version remains runnable from the backup folder.
        clean(stage);
        return status == WAIT_OBJECT_0 + 1 ? 0 : 3;
    } catch (...) {
        if (started)
            return 3;
        const bool ok = restore(root, stage, backup, changed);
        try {
            if (ok && isPlain(live, false) && digest(live) == digest(backup / "Shadow.exe")) {
                clean(stage);
                launch(live, failedVerb);
            } else {
                launch(backup / "Shadow.exe", failedVerb);
            }
        } catch (...) {}
        return 2;
    }
}
} // namespace

Handoff::~Handoff() {
    if (sent || backup.empty())
        return;
    if (abandon)
        SetEvent(abandon.h);
    if (!process || WaitForSingleObject(process.h, 5000) == WAIT_OBJECT_0) {
        try { removeBackup(backup); } catch (...) {}
    }
}
bool Handoff::start() {
    if (!sent && process && WaitForSingleObject(process.h, 0) == WAIT_TIMEOUT && SetEvent(go.h))
        sent = true;
    return sent;
}
std::shared_ptr<Handoff> prepare(Staged &s, const Work &work) {
    work.check();
    const Path exe = s.root / "Shadow.exe", backup = s.root / backupName(s.id);
    require(samePath(Path(thisFile()), exe), "Start Shadow.exe from the extracted folder to install an update.");
    safeRoot(s.root);
    checkIdentity(exe, version, build);
    verify(s.stage, s.package, &work);
    auto handoff = std::make_shared<Handoff>();
    require(CreateDirectoryW(backup.c_str(), nullptr) != FALSE, problem);
    handoff->backup = backup;
    for (auto folder : {"Creator", "Licenses"})
        require(CreateDirectoryW((backup / folder).c_str(), nullptr) != FALSE, problem);
    for (const auto &name : paths()) {
        work.check();
        const auto src = s.root / name, dst = backup / name;
        if (present(src)) {
            require(CopyFileW(src.c_str(), dst.c_str(), TRUE) != FALSE, problem);
            require(digest(src, 0, &work) == digest(dst, 0, &work), problem);
        }
    }
    const auto copy = backup / "Shadow.exe";
    checkIdentity(copy, version, build);
    auto ready = makeEvent(s.id, L"-ready");
    handoff->go = makeEvent(s.id, L"-go");
    handoff->abandon = makeEvent(s.id, L"-cancel");
    const auto args = wstring(applyVerb) + L" " + std::to_wstring(GetCurrentProcessId()) + L" " + s.id;
    handoff->process = launch(copy, args);
    HANDLE wait[]{handoff->process.h, ready.h};
    const double deadline = now() + 45;
    for (;;) {
        work.check();
        const DWORD n = WaitForMultipleObjects(2, wait, FALSE, 120);
        if (n == WAIT_OBJECT_0 + 1)
            return handoff;
        require(n == WAIT_TIMEOUT && now() < deadline, "Shadow couldn’t prepare a restart. Your copy is unchanged.");
    }
}
int applyWithKey(int argc, wchar_t **argv, const Key &key) {
    try {
        require(argc == 4 && wstring(argv[1]) == applyVerb);
        const wstring id(argv[3]), pidText(argv[2]);
        require(validId(id) && !pidText.empty() && pidText.size() <= 10 && pidText.find_first_not_of(L"0123456789") == wstring::npos);
        const auto pid = std::stoul(pidText);
        const auto here = Path(thisFile()), backup = here.parent_path(), root = backup.parent_path();
        require(pid && backup.filename() == backupName(id) && samePath(here.filename(), L"Shadow.exe"));
        const auto live = root / "Shadow.exe", stage = root / (L".shadow-update-" + id);
        safeRoot(root);
        safeRoot(backup);
        safeRoot(stage);
        Handle parent(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
        vector<wchar_t> source(32768);
        DWORD len = DWORD(source.size());
        require(parent && QueryFullProcessImageNameW(parent.h, 0, source.data(), &len) &&
                samePath(Path(wstring(source.data(), len)), live));
        Handle ready(OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName(id, L"-ready").c_str()));
        Handle go(OpenEventW(SYNCHRONIZE, FALSE, eventName(id, L"-go").c_str()));
        Handle cancel(OpenEventW(SYNCHRONIZE, FALSE, eventName(id, L"-cancel").c_str()));
        require(ready && go && cancel && digest(here) == digest(live));
        const auto p = authenticate(readText(stage / feedName, maxFeed), key);
        verify(stage, p);
        require(SetEvent(ready.h) != FALSE);
        HANDLE signals[]{cancel.h, go.h, parent.h};
        require(WaitForMultipleObjects(3, signals, FALSE, 60000) == WAIT_OBJECT_0 + 1);
        DWORD code = 1;
        require(WaitForSingleObject(parent.h, 30000) == WAIT_OBJECT_0 && GetExitCodeProcess(parent.h, &code) && code == 0);
        return exchangeFiles(root, stage, backup, id, key);
    } catch (...) { return 1; }
}
int apply(int argc, wchar_t **argv) { return applyWithKey(argc, argv, publicKey()); }
void signalReady(int argc, wchar_t **argv) {
    if (argc == 3 && wstring(argv[1]) == readyVerb && validId(argv[2])) {
        Handle ready(OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName(argv[2], L"-running").c_str()));
        if (ready)
            SetEvent(ready.h);
    }
}
} // namespace win::updates
