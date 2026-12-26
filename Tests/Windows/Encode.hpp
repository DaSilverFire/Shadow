#pragma once
#include "../../Windows/App/Studio.hpp"
#include <wincodec.h>
namespace win {
/// Straight or opaque BGRA into a PNG.
inline bool encode(const wstring &path, const uint8_t *bgra, int w, int h) {
    Ref<IWICImagingFactory> f;
    Ref<IWICStream> s;
    Ref<IWICBitmapEncoder> e;
    Ref<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, f.any())) &&
           SUCCEEDED(f->CreateStream(s.put())) && SUCCEEDED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
           SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, e.put())) &&
           SUCCEEDED(e->Initialize(s.get(), WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(frame.put(), nullptr)) &&
           SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->SetSize(UINT(w), UINT(h))) &&
           SUCCEEDED(frame->SetPixelFormat(&format)) &&
           SUCCEEDED(frame->WritePixels(UINT(h), UINT(w * 4), UINT(w * h * 4), const_cast<BYTE *>(bgra))) &&
           SUCCEEDED(frame->Commit()) && SUCCEEDED(e->Commit());
}
} // namespace win
