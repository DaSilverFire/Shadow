// Only a user request or the daily timer can start a lookup. A background
// result is a badge. Downloading and installing always take separate actions.
#include "ProfileRoot.hpp"
#include "UpdatePackage.hpp"
#include <ctime>
#include <future>
#include <shellapi.h>

namespace win::updates {
namespace {
constexpr auto settings = SHADOW_SETTINGS L"\\Updates";
constexpr double day = 86400, retry = 3600;
wstring when(uint64_t seconds) {
    const auto t = static_cast<std::time_t>(seconds);
    if (!seconds || t < 0)
        return L"Never";
    std::tm local{};
    wchar_t value[72]{};
    if (localtime_s(&local, &t) || !std::wcsftime(value, 72, L"%b %d, %H:%M", &local))
        return L"Never";
    return value;
}
struct Finished {
    Result result;
    std::shared_ptr<Staged> staged;
    std::shared_ptr<Handoff> handoff;
};
enum class Task { Lookup, Local, Download, Restart };
} // namespace

struct Manager::State {
    View ui;
    Task task = Task::Lookup;
    bool background = false;
    double due = 0;
    uint64_t last = 0;
    std::shared_ptr<Package> package;
    std::shared_ptr<Staged> staged;
    std::shared_ptr<Work> work;
    std::future<Finished> pending;

    State() {
        DWORD enabled = 0, n = sizeof enabled;
        // A missing choice is the only default. Honor explicit opt-outs and fail closed on read errors.
        const auto choice =
            RegGetValueW(HKEY_CURRENT_USER, settings, L"Daily", RRF_RT_REG_DWORD, nullptr, &enabled, &n);
        ui.daily = choice == ERROR_FILE_NOT_FOUND || choice == ERROR_PATH_NOT_FOUND ||
                   (choice == ERROR_SUCCESS && enabled == 1);
        n = sizeof last;
        if (RegGetValueW(HKEY_CURRENT_USER, settings, L"Last", RRF_RT_REG_QWORD, nullptr, &last, &n) != ERROR_SUCCESS)
            last = 0;
        ui.checked = when(last);
        schedule();
    }
    void schedule() {
        const auto age = double(std::time(nullptr)) - double(last);
        due = now() + (age < 0 ? 45 : std::max(45., day - age));
    }
    void clear() {
        package.reset();
        staged.reset();
        ui.phase = Phase::Idle;
        ui.progress = 0;
        ui.latest.clear();
        ui.notes.clear();
        ui.message.clear();
        ui.bytes = 0;
        ui.offline = false;
    }
    void begin(Task t, bool automatic = false, const wstring &selected = {}) {
        if (pending.valid())
            return;
        background = automatic;
        task = t;
        if (t == Task::Lookup || t == Task::Local) {
            clear();
            ui.phase = Phase::Checking;
            ui.message = t == Task::Local ? L"Verifying the update file…" : L"Checking Windows releases…";
        } else if (t == Task::Download) {
            ui.phase = Phase::Downloading;
            ui.message = ui.offline ? L"Checking the local package…" : L"Downloading and verifying…";
        } else {
            ui.phase = Phase::Preparing;
            ui.message = L"Backing up your copy before restarting…";
        }
        ui.progress = 0;
        work = std::make_shared<Work>();
        try {
            pending = std::async(std::launch::async, [job = work, pkg = package, files = staged, t, selected, automatic]() {
                Finished answer;
                auto &r = answer.result;
                try {
                    if (t == Task::Lookup) {
                        if (automatic && !unmetered())
                            return answer;
                        r = check(*job, get, publicKey());
                    } else if (t == Task::Local) {
                        auto p = std::make_shared<Package>(localPackage(Path(selected), publicKey()));
                        r = {Phase::Available, p->release.label, "Verified update from this computer.", p};
                    } else if (t == Task::Download) {
                        require(bool(pkg));
                        answer.staged = download(*pkg, Path(thisFile()).parent_path(), *job, get);
                        r = {Phase::Ready, pkg->release.label, "Verified and ready. Shadow will keep a backup."};
                    } else {
                        require(bool(files));
                        answer.handoff = prepare(*files, *job);
                    }
                } catch (const std::filesystem::filesystem_error &) {
                    r.message = problem;
                } catch (const std::runtime_error &error) {
                    r.message = error.what();
                } catch (...) { r.message = invalid; }
                return answer;
            });
        } catch (...) {
            ui.phase = Phase::Failed;
            ui.message = L"Couldn’t start the update. Try again.";
            due = now() + retry;
            work.reset();
        }
    }
    bool poll(bool safe, bool showing, bool &quit) {
        if (!pending.valid()) {
            if (!ui.daily || now() < due || ui.badge())
                return false;
            due = now() + retry;
            if (!safe)
                return false;
            begin(Task::Lookup, true);
            return true;
        }
        if ((task == Task::Restart && (!showing || !safe)) || (background && !safe))
            work->cancel = true;
        const int percent = work->progress;
        if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return std::exchange(ui.progress, percent) != percent;
        Finished done = pending.get();
        const bool stop = work->cancel;
        work.reset();
        if (!stop && done.handoff && safe && showing && done.handoff->start()) {
            staged->keep = true;
            quit = true;
            return true;
        }
        auto &r = done.result;
        if (task == Task::Lookup) {
            if (!stop && r.phase != Phase::Failed) {
                last = uint64_t(std::time(nullptr));
                RegSetKeyValueW(HKEY_CURRENT_USER, settings, L"Last", REG_QWORD, &last, sizeof last);
                ui.checked = when(last);
                schedule();
            } else
                due = now() + retry;
        }
        if (stop || (background && r.phase == Phase::Failed)) {
            const bool interrupted = task == Task::Restart;
            clear();
            if (!background)
                ui.message = interrupted ? L"Restart cancelled. Your copy is unchanged." : wide(cancelled);
        } else if (r.phase == Phase::Failed) {
            clear();
            ui.phase = Phase::Failed;
            ui.message = r.message.empty() ? L"Couldn’t restart Shadow. Your copy is unchanged." : wide(r.message.c_str());
        } else {
            ui.phase = r.phase;
            ui.message = wide(r.message.c_str());
            ui.latest = wide(r.latest.c_str());
            if (r.package) {
                package = r.package;
                ui.notes = wide(package->notes.c_str());
                ui.bytes = package->size;
                ui.offline = !package->local.empty();
            }
            if (done.staged) {
                staged = std::move(done.staged);
                ui.progress = 100;
            }
        }
        background = false;
        return true;
    }
};
Manager::Manager() : state(std::make_unique<State>()) {}
Manager::~Manager() {
    if (state->work)
        state->work->cancel = true;
}
const View &Manager::view() const { return state->ui; }
void Manager::relaunched(bool restored) {
    state->ui.message = restored ? L"The update didn’t start. Your previous copy is running." :
                                   L"Updated successfully. Your previous copy is in the backup folder.";
    state->ui.phase = restored ? Phase::Failed : Phase::Current;
}
void Manager::perform(Action action, const wstring &local) {
    auto &s = *state;
    switch (action) {
    case Action::Daily: {
        const DWORD on = !s.ui.daily;
        if (RegSetKeyValueW(HKEY_CURRENT_USER, settings, L"Daily", REG_DWORD, &on, sizeof on) != ERROR_SUCCESS) {
            s.ui.message = L"Couldn’t save the daily check preference.";
            break;
        }
        s.ui.daily = on != 0;
        if (!on && s.background && s.work)
            s.work->cancel = true;
        s.schedule();
        break;
    }
    case Action::Cancel:
        if (s.work) {
            s.work->cancel = true;
            s.ui.message = L"Cancelling…";
        } else {
            s.clear();
            s.schedule();
        }
        break;
    case Action::Check:
        if (!s.ui.badge())
            s.begin(Task::Lookup);
        break;
    case Action::Local:
        if (!local.empty() && !s.ui.badge())
            s.begin(Task::Local, false, local);
        break;
    case Action::Download:
        if (s.ui.phase == Phase::Available && s.package)
            s.begin(Task::Download);
        break;
    case Action::Install:
        if (s.ui.phase == Phase::Ready && s.staged)
            s.begin(Task::Restart);
        break;
    case Action::Notes: break; // shown by the active window
    case Action::Releases:
        if (s.ui.phase == Phase::Manual)
            ShellExecuteW(nullptr, L"open", wide(releaseSite).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    }
}
bool Manager::tick(bool safe, bool showing, bool &quit) { return state->poll(safe, showing, quit); }
double Manager::wait() const {
    if (state->pending.valid())
        return .075;
    if (state->ui.daily && !state->ui.badge())
        return std::clamp(state->due - now(), .05, 600.);
    return 3600;
}
} // namespace win::updates
