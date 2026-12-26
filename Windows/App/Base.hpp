#pragma once
// What every part of the Windows app needs: the system's headers, and a few small helpers.
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000006
#endif
#define _WIN32_IE 0x0A00
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include "ShadowCore.h"

namespace win {
using std::vector;
using std::wstring;
constexpr double pi = 3.14159265358979323846;

/// Holds on to a COM object, and lets go of it.
template <class T> class Ref {
    T *p = nullptr;

  public:
    Ref() = default;
    Ref(std::nullptr_t) {}
    explicit Ref(T *raw) : p(raw) {
        if (p)
            p->AddRef();
    }
    Ref(const Ref &o) : Ref(o.p) {}
    Ref(Ref &&o) noexcept : p(std::exchange(o.p, nullptr)) {}
    Ref &operator=(Ref o) noexcept {
        std::swap(p, o.p);
        return *this;
    }
    ~Ref() {
        if (p)
            p->Release();
    }
    T *get() const { return p; }
    T *operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    /// For a function that hands one out.
    T **put() {
        *this = nullptr;
        return &p;
    }
    void **any() { return reinterpret_cast<void **>(put()); }
    T *const *list() const { return &p; }
    template <class U> Ref<U> as() const {
        Ref<U> out;
        if (p)
            p->QueryInterface(__uuidof(U), out.any());
        return out;
    }
};

/// Seconds on a clock that only goes forward.
inline double now() {
    static const double period = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return 1. / double(f.QuadPart);
    }();
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * period;
}
inline wstring wide(const char *utf8) {
    if (!utf8 || !*utf8)
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    wstring w(size_t(std::max(1, n)) - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w.data(), n);
    return w;
}
/// For a row in a menu. There an & would only underline the next letter, and somebody may be called
/// Tom & Jerry.
inline wstring inMenu(const wstring &text) {
    wstring s;
    for (const wchar_t c : text)
        s += c == L'&' ? L"&&" : wstring(1, c);
    return s;
}
inline std::string narrow(const wstring &w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string a(size_t(std::max(1, n)) - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, a.data(), n, nullptr, nullptr);
    return a;
}
inline wstring thisFile() {
    vector<wchar_t> buffer(32768);
    return wstring(buffer.data(), GetModuleFileNameW(nullptr, buffer.data(), DWORD(buffer.size())));
}
inline wstring folderOf(const wstring &file) { return file.substr(0, file.find_last_of(L"\\/") + 1); }
/// 108 as "108", and 1.25 as "1.25".
inline wstring number(double v) {
    wchar_t s[40];
    std::swprintf(s, 40, L"%.2f", v);
    wstring t = s;
    while (t.back() == L'0')
        t.pop_back();
    if (t.back() == L'.')
        t.pop_back();
    return t;
}

/// Something that was put into the .exe itself.
struct Resource {
    const uint8_t *data = nullptr;
    size_t size = 0;
    explicit operator bool() const { return data != nullptr; }
    static Resource find(const wchar_t *name, const wchar_t *type) {
        const HMODULE self = GetModuleHandleW(nullptr);
        const HRSRC at = FindResourceW(self, name, type);
        const HGLOBAL held = at ? LoadResource(self, at) : nullptr;
        const void *data = held ? LockResource(held) : nullptr;
        return data ? Resource{static_cast<const uint8_t *>(data), SizeofResource(self, at)} : Resource{};
    }
};

/// Notes for finding out what went wrong on somebody's computer. Only written when the app was
/// started with --log, into Shadow.log next to it, or in the temporary folder.
void note(const char *format, ...);
extern bool taking_notes;

inline double mix(double a, double b, double f) { return a + (b - a) * f; }
inline double ramp(double from, double to, double v) {
    v = std::clamp((v - from) / (to - from), 0., 1.);
    return v * v * (3 - 2 * v);
}
struct Colour {
    float r = 0, g = 0, b = 0, a = 1;
};
struct Size {
    int wide = 0, high = 0;
    bool operator==(const Size &o) const { return wide == o.wide && high == o.high; }
    bool operator!=(const Size &o) const { return !(*this == o); }
};
} // namespace win
