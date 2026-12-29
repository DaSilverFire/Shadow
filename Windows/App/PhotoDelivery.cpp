#include "Front.hpp"
#include "PhotoDelivery.hpp"
#include <filesystem>
#include <shobjidl.h>

namespace win {
vector<uint8_t> photo::clipboardBitmap(const vector<uint8_t> &png) {
    int w = 0, h = 0;
    auto pixels = decode({png.data(), png.size()}, w, h);
    if (pixels.empty())
        return {};
    BITMAPV5HEADER b{};
    b.bV5Size = sizeof b;
    b.bV5Width = w;
    b.bV5Height = -h;
    b.bV5Planes = 1;
    b.bV5BitCount = 32;
    b.bV5Compression = BI_BITFIELDS;
    b.bV5SizeImage = DWORD(pixels.size());
    b.bV5RedMask = 0xff0000;
    b.bV5GreenMask = 0xff00;
    b.bV5BlueMask = 0xff;
    b.bV5AlphaMask = 0xff000000;
    b.bV5CSType = 0x73524742; // LCS_sRGB
    b.bV5Intent = LCS_GM_IMAGES;
    vector<uint8_t> bitmap(sizeof b + pixels.size());
    std::memcpy(bitmap.data(), &b, sizeof b);
    std::memcpy(bitmap.data() + sizeof b, pixels.data(), pixels.size());
    return bitmap;
}

namespace {
struct ClipboardBlock {
    HGLOBAL data = nullptr;
    explicit ClipboardBlock(const vector<uint8_t> &bytes) {
        if (bytes.empty())
            return;
        data = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
        if (!data)
            return;
        if (auto *memory = GlobalLock(data)) {
            std::memcpy(memory, bytes.data(), bytes.size());
            GlobalUnlock(data);
        } else {
            GlobalFree(data);
            data = nullptr;
        }
    }
    ~ClipboardBlock() {
        if (data)
            GlobalFree(data);
    }
    bool send(UINT type) {
        if (!type || !data || !SetClipboardData(type, data))
            return false;
        data = nullptr; // The clipboard takes ownership on success only.
        return true;
    }
};
bool copyPhoto(HWND owner, const vector<uint8_t> &png) {
    // Prepare both representations before changing the user's clipboard.
    const auto type = RegisterClipboardFormatW(L"PNG");
    ClipboardBlock original(png), bitmap(photo::clipboardBitmap(png));
    if (!type || !original.data || !bitmap.data || !OpenClipboard(owner))
        return false;
    bool copied = false;
    if (EmptyClipboard()) {
        copied = original.send(type);
        copied = bitmap.send(CF_DIBV5) || copied;
    }
    CloseClipboard();
    return copied;
}
wstring savePhoto(HWND owner, const PhotoOutput &shot) {
    constexpr auto failed = L"Couldn't save the photo";
    const COMDLG_FILTERSPEC format{L"PNG image", L"*.png"};
    Ref<IFileDialog> dialog;
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileDialog,
                                dialog.any())) ||
        FAILED(dialog->GetOptions(&options)) ||
        FAILED(dialog->SetOptions(options | FOS_OVERWRITEPROMPT | FOS_STRICTFILETYPES |
                                  FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
                                  FOS_DONTADDTORECENT | FOS_NODEREFERENCELINKS)) ||
        FAILED(dialog->SetFileTypes(1, &format)) || FAILED(dialog->SetDefaultExtension(L"png")))
        return failed;
    dialog->SetTitle(L"Save a photo");
    dialog->SetFileName(shot.name.c_str());
    const auto result = dialog->Show(owner);
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return L"Save canceled";
    Ref<IShellItem> file;
    PWSTR path = nullptr;
    if (FAILED(result) || FAILED(dialog->GetResult(file.put())) ||
        FAILED(file->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path)
        return failed;
    const wstring name(path);
    CoTaskMemFree(path);
    if (_wcsicmp(std::filesystem::path(name).extension().c_str(), L".png") != 0)
        return L"Choose a .png filename";
    exchange::saveBytes(name, shot.png.data(), shot.png.size(), true);
    return L"Photo saved";
}
} // namespace

void Front::finishPhoto(HWND owner) {
    auto shot = std::exchange(photo, {});
    if (!shot || shot->png.empty())
        return;
    busy = true;
    wstring message;
    try {
        if (shot->copy)
            message = copyPhoto(owner, shot->png) ? L"Photo copied" : L"Couldn't copy. Try again.";
        else
            message = savePhoto(owner, *shot);
    } catch (const std::exception &) {
        message = shot->copy ? L"Couldn't copy the photo" : L"Couldn't save. Try another folder.";
    }
    busy = false;
    if (pages)
        pages->photoFeedback(message);
}
} // namespace win
