// Does Windows understand a package that is meant for the Store?  Package.exe <Shadow.msix>
// Windows only reads it, with the same library it installs them with. Nothing gets installed.
#include "../../Windows/App/Base.hpp"
#include <shlwapi.h>

// As in Microsoft's AppxPackaging.h, which MinGW doesn't have. Not in a nameless namespace: see
// Meter in World.cpp.
namespace appx {
struct PackageId : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetName(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetArchitecture(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPublisher(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVersion(UINT64 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResourceId(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE ComparePublisher(LPCWSTR, BOOL *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPackageFullName(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPackageFamilyName(LPWSTR *) = 0;
};
struct ManifestReader : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPackageId(PackageId **) = 0; // and more that isn't needed here
};
struct File : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCompressionOption(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetContentType(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetName(LPWSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSize(UINT64 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetStream(IStream **) = 0;
};
struct Files : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCurrent(File **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetHasCurrent(BOOL *) = 0;
    virtual HRESULT STDMETHODCALLTYPE MoveNext(BOOL *) = 0;
};
struct PackageReader : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetBlockMap(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFootprintFile(int, File **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPayloadFile(LPCWSTR, File **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPayloadFiles(Files **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetManifest(ManifestReader **) = 0;
};
struct Factory : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreatePackageWriter(IStream *, void *, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreatePackageReader(IStream *, PackageReader **) = 0;
};
} // namespace appx
using namespace win;

int wmain(int argc, wchar_t **argv) {
    if (argc < 2)
        return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const CLSID service{0x5842a140, 0xff9f, 0x4166, {0x8f, 0x5c, 0x62, 0xf5, 0xb7, 0xb0, 0xc7, 0x81}};
    const IID wanted{0xbeb94909, 0xe451, 0x438b, {0xb5, 0xa7, 0xd7, 0x9e, 0x76, 0x7b, 0x75, 0xd8}};
    const auto no = [](const char *what, HRESULT r) {
        std::printf("WRONG: %s, %08lx\n", what, r);
        return 1;
    };
    Ref<appx::Factory> factory;
    Ref<IStream> file;
    Ref<appx::PackageReader> package;
    Ref<appx::ManifestReader> manifest;
    Ref<appx::PackageId> id;
    Ref<appx::Files> files;
    HRESULT r = CoCreateInstance(service, nullptr, CLSCTX_INPROC_SERVER, wanted, factory.any());
    if (FAILED(r))
        return no("Windows has no reader for packages", r);
    if (FAILED(r = SHCreateStreamOnFileEx(argv[1], STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr, file.put())))
        return no("the file can't be opened", r);
    if (FAILED(r = factory->CreatePackageReader(file.get(), package.put())))
        return no("that is no package", r);
    if (FAILED(r = package->GetManifest(manifest.put())) || FAILED(r = manifest->GetPackageId(id.put())))
        return no("the manifest isn't right", r);
    LPWSTR name = nullptr, family = nullptr;
    id->GetPackageFullName(&name);
    id->GetPackageFamilyName(&family);
    std::printf("package: %ls\nfamily:  %ls\n", name ? name : L"?", family ? family : L"?");
    // Reading a file compares it with its fingerprints.
    if (FAILED(r = package->GetPayloadFiles(files.put())))
        return no("the files can't be listed", r);
    int count = 0;
    UINT64 all = 0;
    for (BOOL more = FALSE; SUCCEEDED(files->GetHasCurrent(&more)) && more; files->MoveNext(&more)) {
        Ref<appx::File> one;
        Ref<IStream> in;
        LPWSTR path = nullptr;
        UINT64 size = 0, got = 0;
        if (FAILED(r = files->GetCurrent(one.put())) || FAILED(r = one->GetName(&path)) || FAILED(r = one->GetSize(&size)) || FAILED(r = one->GetStream(in.put())))
            return no("a file can't be read", r);
        vector<char> room(1 << 20);
        for (ULONG n = 0; SUCCEEDED(r = in->Read(room.data(), ULONG(room.size()), &n)) && n; got += n) {
        }
        if (FAILED(r) || got != size) {
            std::printf("%ls: %llu of %llu bytes\n", path, got, size);
            return no("a file isn't what its fingerprints say", r);
        }
        CoTaskMemFree(path);
        count++, all += got;
    }
    std::printf("right: %d files with %llu bytes, all as their fingerprints say\n", count, all);
    return 0;
}
