// User-selected, local files only. The async reader does not hold any UI
// references. A cancelled dialog or a failed read leaves the current pet alone.
#include "Front.hpp"
#include <shobjidl.h>

namespace win {
namespace {
enum class Pick { Body, Pack, Clips, Geometry, Visit };
wstring choosePet(HWND owner, bool save, wstring suggested, Pick kind = Pick::Body) {
    Ref<IFileDialog> dialog;
    const auto openError = "Windows couldn't open the file picker.";
    exchange::require(SUCCEEDED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr,
                                                 CLSCTX_INPROC_SERVER, IID_IFileDialog, dialog.any())), openError);
    const COMDLG_FILTERSPEC choose[] = {{L"Shadow pets and models", L"*.shadowpet;*.glb;*.obj;*.shadowpack"},
                                        {L"Shadow pet", L"*.shadowpet"}, {L"Binary glTF", L"*.glb"}, {L"Wavefront OBJ", L"*.obj"}, {L"Offline pack", L"*.shadowpack"}};
    FILEOPENDIALOGOPTIONS options{};
    exchange::require(SUCCEEDED(dialog->GetOptions(&options)), openError);
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_NODEREFERENCELINKS;
    if (save) {
        options |= FOS_OVERWRITEPROMPT | FOS_STRICTFILETYPES;
        dialog->SetTitle(L"Export a pet");
        dialog->SetOkButtonLabel(L"Export");
        dialog->SetFileTypes(1, choose + 1);
        dialog->SetDefaultExtension(L"shadowpet");
        suggested = letters::clean(suggested, 240);
        for (auto &c : suggested)
            if (c < 32 || std::wcschr(L"<>:\"/\\|?*", c))
                c = L'-';
        while (!suggested.empty() && (suggested.back() == L' ' || suggested.back() == L'.'))
            suggested.pop_back();
        dialog->SetFileName(((suggested.empty() ? L"Pet" : suggested) + L".shadowpet").c_str());
    } else if (kind == Pick::Visit) {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(L"Invite a guest for a visit");
        dialog->SetOkButtonLabel(L"Invite");
        dialog->SetFileTypes(1, choose + 1);
    } else if (kind == Pick::Geometry) {
        static const COMDLG_FILTERSPEC geometry[] = {{L"3D models", L"*.glb;*.obj"}};
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(L"Import geometry only");
        dialog->SetOkButtonLabel(L"Preview");
        dialog->SetFileTypes(1, geometry);
    } else if (kind != Pick::Body) {
        static const COMDLG_FILTERSPEC archive[] = {{L"Shadow pet pack", L"*.shadowpack"}};
        static const COMDLG_FILTERSPEC motion[] = {{L"Animation clips", L"*.shadowpet;*.glb"}};
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(kind == Pick::Pack ? L"Choose an offline pet pack" : L"Import animations");
        dialog->SetOkButtonLabel(kind == Pick::Pack ? L"Use pack" : L"Add clips");
        dialog->SetFileTypes(1, kind == Pick::Pack ? archive : motion);
    } else {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(L"Import a pet");
        dialog->SetOkButtonLabel(L"Preview");
        dialog->SetFileTypes(UINT(std::size(choose)), choose);
    }
    exchange::require(SUCCEEDED(dialog->SetOptions(options)), openError);
    const HRESULT status = dialog->Show(owner);
    if (status == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return {};
    Ref<IShellItem> file;
    PWSTR path = nullptr;
    exchange::require(SUCCEEDED(status) && SUCCEEDED(dialog->GetResult(file.put())) &&
                      SUCCEEDED(file->GetDisplayName(SIGDN_FILESYSPATH, &path)), openError);
    const wstring answer(path);
    CoTaskMemFree(path);
    return answer;
}
} // namespace

void Front::petFile(bool save, wstring path, bool geometryOnly, int visitor, int minutes) {
    if (visitor >= 0 && (visitor >= LivingSetup::extra || minutes <= 0 ||
                         !LivingSetup::validDuration(minutes) || save || geometryOnly)) return;
    if (busy || importing.valid() || !open())
        return;
    if (!save && pages->animating()) {
        if (path.empty()) moreFiles(true);
        else pages->importClips(path);
        window.due = 0;
        return;
    }
    if (!save && pages->isCustomizing()) {
        MessageBoxW(window.handle, L"Finish or cancel the current draft before opening another pet.", L"Import a pet", MB_OK);
        return;
    }
    if (visitor >= 0 && !pages->inLiving()) {
        pages->openTool(Pages::Tool::Living);
        page = Page::Studio;
    }
    busy = true;
    try {
        const auto draft = save ? pages->portable() : PetDraft{};
        if (path.empty())
            path = choosePet(window.handle, save, draft.profile.nickname,
                             visitor >= 0 ? Pick::Visit : geometryOnly ? Pick::Geometry : Pick::Body);
        if (visitor >= 0 && !path.empty() && _wcsicmp(std::filesystem::path(path).extension().c_str(), L".shadowpet"))
            throw std::runtime_error("Choose a .shadowpet file to invite a visitor.");
        if (!path.empty() && save) {
            exchange::write(path, draft.profile, draft.mesh, true);
        } else if (!path.empty() && !geometryOnly && !_wcsicmp(std::filesystem::path(path).extension().c_str(), L".shadowpack")) {
            downloads->choosePack(path);
            if (!pages->browsing) pages->browse();
        } else if (!path.empty()) {
            importing = std::async(std::launch::async, [path, geometryOnly, selected = prefs] {
                struct Apartment {
                    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                    ~Apartment() { if (SUCCEEDED(status)) CoUninitialize(); }
                } apartment;
                return exchange::importPet(path, selected, geometryOnly);
            });
            guestSlot = visitor;
            guestDuration = minutes;
            pages->importing = true;
        }
    } catch (const std::exception &e) {
        MessageBoxW(window.handle, wide(e.what()).c_str(), save ? L"Export a pet" : L"Import a pet", MB_OK | MB_ICONINFORMATION);
    }
    busy = false;
    window.due = 0;
}

void Front::moreFiles(bool clips) {
    auto &pane = isWindowOpen() ? window : panel;
    if (busy || !pages || !pane.handle || !IsWindowVisible(pane.handle) || (clips && !pages->isCustomizing())) return;
    busy = true;
    try {
        const auto path = choosePet(pane.handle, false, {}, clips ? Pick::Clips : Pick::Pack);
        if (!path.empty() && pages) {
            if (clips) pages->importClips(path);
            else downloads->choosePack(path);
        }
    } catch (const std::exception &e) {
        MessageBoxW(pane.handle, wide(e.what()).c_str(), clips ? L"Import animations" : L"Choose a pet pack",
                    MB_OK | MB_ICONINFORMATION);
    }
    busy = false;
    pane.due = 0;
}
void Front::resumePet(PetDraft draft) {
    if (!pages || importing.valid()) return;
    importing = std::async(std::launch::async, [pending = std::move(draft)]() mutable {
        return exchange::complete(std::move(pending));
    });
    pages->importing = true;
    window.due = 0;
}
void Front::finishImport() {
    if (pages)
        pages->importing = false;
    const bool ready = isWindowOpen() && pages && !pages->isCustomizing();
    const int slot = std::exchange(guestSlot, -1), minutes = std::exchange(guestDuration, 0);
    try {
        auto draft = importing.get();
        if (ready && slot >= 0) {
            if (pages->inLiving()) pages->acceptGuest(slot, minutes, std::move(draft));
        } else if (ready) {
            page = Page::Cats;
            pages->imported(std::move(draft));
        }
    } catch (MissingBody &e) {
        if (ready && slot >= 0) {
            MessageBoxW(window.handle, (L"Get " + e.draft.profile.base +
                         L" in the Pet library first, then invite this guest again. Your companions are unchanged.").c_str(),
                         L"Invite a guest", MB_OK | MB_ICONINFORMATION);
        } else if (ready) {
            page = Page::Cats;
            const auto family = prefs.file(e.draft.profile.base)->family;
            pages->browse(int(family), std::move(e.draft));
        }
    } catch (const std::exception &e) {
        if (ready)
            MessageBoxW(window.handle, wide(e.what()).c_str(), L"Import a pet", MB_OK | MB_ICONINFORMATION);
    }
    window.due = 0;
}
} // namespace win
