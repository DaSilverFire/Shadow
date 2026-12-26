#include "Studio.hpp"
#include "Cloth.hpp"
#include <d3dcompiler.h>
#include <wincodec.h>

namespace win {
namespace {
// Colours are used as they are stored, the way they appear on screen.
constexpr char pose[] = R"(
cbuffer View : register(b0) { float4 turn, place, area, line_, origin, shape; };
cbuffer Skin : register(b1) { float4 skin[192]; };
cbuffer Paint : register(b2) { float4 colour; uint kind; uint picture; uint2 room; uint2 extra; };
cbuffer Pools : register(b3) { float4 poolAt[16]; float4 poolWeight[16]; };
cbuffer Sign : register(b4) { float4 signAt, signLook; };
SamplerState smooth_ : register(s0);
Texture2D<float4> image : register(t0);
Texture2DArray<float4> signs : register(t1);

struct Rest { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD;
              uint4 bones : BLENDINDICES; float4 weights : BLENDWEIGHT; };
struct Posed { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; float3 dye : COLOR0; float3 rest : TEXCOORD1; };

Posed poseVertex(Rest v) {
    float4 a = 0, b = 0, c = 0;
    [unroll] for (int i = 0; i < 4; i++) {
        const uint k = v.bones[i] * 3;
        a += skin[k] * v.weights[i];
        b += skin[k + 1] * v.weights[i];
        c += skin[k + 2] * v.weights[i];
    }
    // Another shape for his head, his ears and his tail, before he moves.
    float3 fitted = v.position;
    const uint bone = v.bones.x;
    if (bone >= 5 && bone <= 16) {
        fitted.x *= shape.y;
        if (shape.x > 0 && (bone == 7 || bone == 12)) {
            const float ear = smoothstep(1.84, 2.3, v.position.z) * v.weights.x;
            if (shape.x == 1) fitted.z -= 0.17 * ear;
            if (shape.x == 2) fitted.z += 0.115 * ear;
            if (shape.x == 3) {
                fitted.x += sign(v.position.x) * 0.139 * ear;
                fitted.z -= 0.07 * ear;
            }
        }
    } else if (shape.z > 0 && bone >= 31 && bone <= 42) {
        const float along = dot(float4(v.bones), v.weights) - 31;
        const float amount = shape.z == 1 ? -0.027 : shape.z == 2 ? 0.098 * smoothstep(0, 5, along) : 0.082 * (0.85 + 0.15 * cos(along * 3.4));
        fitted += normalize(v.normal) * amount;
    }
    const float4 rest = float4(fitted, 1);
    const float3 p = float3(dot(a, rest), dot(b, rest), dot(c, rest));
    const float3 n = float3(dot(cross(b.xyz, c.xyz), v.normal), dot(cross(c.xyz, a.xyz), v.normal),
                            dot(cross(a.xyz, b.xyz), v.normal));
    const float2 q = float2(p.x * turn.x - p.y * turn.y, p.x * turn.y + p.y * turn.x);
    const float2 m = float2(n.x * turn.x - n.y * turn.y, n.x * turn.y + n.y * turn.x);
    const float up = p.z * turn.z + q.y * turn.w;
    const float nearer = p.z * turn.w - q.y * turn.z;
    const float2 at = place.xy + float2(q.x, -up) * place.z;
    Posed o;
    o.position = float4(at / area.xy * float2(2, -2) + float2(-1, 1), 0.5 - nearer / 12, 1);
    o.normal = float3(m.x, n.z * turn.z + m.y * turn.w, n.z * turn.w - m.y * turn.z);
    o.rest = v.position;
    o.uv = float2(v.uv.x, 1 - v.uv.y);
    const float red = floor(v.uv.x / 256);
    o.dye = float3(red, v.uv.x - red * 256, v.uv.y) / 255;
    return o;
}
// Another colour for his coat. Which of his markings stay as they are goes by what he is painted like.
float3 dyedFur(float3 original, float3 pigment, float3 tint, float3 n, uint group) {
    const float v = dot(pigment, float3(0.30, 0.55, 0.15));
    const float chroma = max(pigment.r, max(pigment.g, pigment.b)) - min(pigment.r, min(pigment.g, pigment.b));
    const float shade = 0.78 + 0.22 * saturate(dot(n, float3(-0.38, 0.61, 0.67)) + 0.28);
    const float edge = pow(saturate(1 - n.z), 2.6);
    const float3 fresh = tint * shade + 0.08 * edge;
    if (group == 1) return fresh;
    if (group == 2) return lerp(fresh * (0.36 + 0.64 * v), original, smoothstep(0.065, 0.185, pigment.r - pigment.g));
    if (group == 3) return lerp(fresh * (0.75 + 0.58 * v), original, smoothstep(0.43, 0.82, v));
    if (group == 4) return lerp(original, fresh, smoothstep(0.27, 0.89, v));
    if (group == 5) return lerp(original, fresh, smoothstep(0.27, 0.63, chroma) * smoothstep(0.49, 0.77, pigment.r));
    if (group == 7) return lerp(fresh * (0.76 + 0.72 * v), original, smoothstep(0.14, 0.35, chroma));
    if (group == 8) return lerp(original, fresh * (0.46 + 0.77 * v), smoothstep(0.28, 0.68, v) * smoothstep(0.11, 0.31, chroma));
    if (group == 9) return lerp(original, fresh * (0.44 + 0.68 * v), smoothstep(0.06, 0.26, chroma));
    return lerp(original, fresh * (0.42 + 0.82 * v), smoothstep(0.22, 0.54, chroma));
}
)";
constexpr char surface[] = R"(
// Few of them wear any of that, and it is a lot to work out for every pixel. So whoever does has a
// shader of his own.
float4 painted(Posed i, bool dressed) {
    const float3 n = normalize(i.normal);
    if (kind == 2)
        return float4(colour.rgb, 1);
    if (kind == 7) { // toe beans
        const float2 v = i.uv - 0.5, w = (v + float2(0.14, 0.18)) * float2(7, 9);
        const float3 pad = colour.rgb * (1 - 0.29 * smoothstep(0.15, 0.54, length(v)));
        return float4(lerp(pad, float3(1, 0.98, 0.96), exp(-dot(w, w)) * 0.43), 1);
    }
    if (kind == 8) { // a bow, a tag, a hat, glasses or what he carries
        const float lit = saturate(dot(n, float3(-0.44, 0.65, 0.64)) * 0.68 + 0.36);
        const uint ink = uint(round(i.uv.x));
        const float rim = pow(saturate(1 - n.z), 2.3);
        return float4(saturate(pigmentOf(ink, n) * (0.66 + 0.41 * lit) + 0.13 * rim + glossOf(ink) * pow(lit, 15)), 1);
    }
    const bool byAngle = kind == 0 || kind == 3;
    const float2 where = byAngle ? float2(n.x * 0.5 + 0.5, 0.5 - n.y * 0.5) : i.uv;
    const float3 seen = image.SampleLevel(smooth_, where, 0).rgb;
    if (kind == 6) { // the ring around his pupil, which begins at colour.a
        const float r = length(i.uv - 0.5) * 2;
        const float3 iris = lerp(colour.rgb * 0.86, min(colour.rgb * 1.18 + 0.055, 1), i.uv.y);
        return float4(lerp(seen, iris, smoothstep(colour.a - 0.03, colour.a + 0.017, r)), 1);
    }
    if (!byAngle)
        return float4(seen, 1);
    float3 fur = kind == 3 ? seen * i.dye : seen;
    if (room.x) fur = dyedFur(fur, i.dye, colour.rgb, n, room.x);
    if (dressed && extra.y) fur = marking(fur, i.rest, n, extra.y);
    if (dressed && extra.x) fur = clothes(fur, i.rest, n, extra.x);
    if (room.y) fur = fabric(fur, i.rest, n, room.y);
    return float4(saturate(fur), 1);
}
float4 paintPixel(Posed i) : SV_Target { return painted(i, false); }
float4 dressedPixel(Posed i) : SV_Target { return painted(i, true); }

float4 wholeVertex(uint i : SV_VertexID) : SV_Position {
    return float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1);
}
float4 finishPixel(float4 position : SV_Position) : SV_Target {
    const float2 at = position.xy - origin.xy;
    float shade = 0;
    [loop] for (int i = 0; i < int(area.z); i++) {
        const float2 d = (at - poolAt[i].xy) * poolAt[i].zw;
        shade += poolWeight[i].x * exp(-dot(d, d));
    }
    shade = min(shade, 0.33);
    float4 o = float4(float3(25, 15, 30) / 255 * shade, shade);
    float2 whole;
    image.GetDimensions(whole.x, whole.y);
    whole = 1 / whole;
    const float wide = place.w;
    if (wide > 0) {
        float edge = image.SampleLevel(smooth_, at * whole, 0).a;
        [loop] for (int k = 0; k < 24; k++) {
            const float a = 0.2618 * float(k);
            const float2 way = float2(cos(a), sin(a));
            edge = max(edge, image.SampleLevel(smooth_, (at + way * wide) * whole, 0).a);
            edge = max(edge, image.SampleLevel(smooth_, (at + way * wide * 0.55) * whole, 0).a);
        }
        edge *= line_.w;
        o = float4(line_.rgb * edge, edge) + o * (1 - edge);
    }
    const float4 c = image.SampleLevel(smooth_, at * whole, 0);
    return c + o * (1 - c.a);
}

struct Pinned { float4 position : SV_Position; float2 uv : TEXCOORD0; };
Pinned signVertex(uint i : SV_VertexID) {
    const float2 corner = float2((i & 1) ? 1 : -1, (i & 2) ? 1 : -1);
    const float2 d = corner * signAt.z;
    const float2 at = signAt.xy + float2(d.x * signLook.x - d.y * signLook.y, d.x * signLook.y + d.y * signLook.x);
    Pinned o;
    o.position = float4(at / area.xy * float2(2, -2) + float2(-1, 1), 0, 1);
    o.uv = float2(corner.x * signAt.w, corner.y) * 0.5 + 0.5;
    return o;
}
float4 signPixel(Pinned i) : SV_Target {
    return signs.Sample(smooth_, float3(i.uv, signLook.w)) * signLook.z;
}
)";
struct View {
    float turn[4];  // cosine and sine of the yaw, then of the camera's height
    float place[4]; // where his root is, pixels per model unit, and the outline's width
    float area[4];  // pixels wide and high, then how many pools of shade there are
    float line[4];  // the colour of the outline, and how strong it is
    float origin[4]; // where on the page all this begins
    float shape[4];  // his ears, how wide his head is, and his tail
};
struct Paint {
    float colour[4];
    uint32_t kind, picture, room[2];
    uint32_t extra[2]; // clothes and markings with their colours, or those of glasses and what is on his back
};
struct Pools {
    float at[16][4], weight[16][4];
};
struct Sign {
    float at[4], look[4];
};

using Compile = HRESULT(WINAPI *)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR,
                                  UINT, UINT, ID3DBlob **, ID3DBlob **);
/// That takes a while, so whoever needs the same one later gets it at once.
using Code = std::shared_ptr<const vector<uint8_t>>;
Code compile(const char *entry, const char *profile) {
    // Never taken down, as a thread may still be at it when the program ends.
    static auto &lock = *new std::mutex;
    static auto &made = *new std::map<std::string, Code>;
    const std::lock_guard<std::mutex> hold(lock);
    auto &one = made[entry];
    if (one)
        return one;
    static const auto run = [] {
        const HMODULE library = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return library ? reinterpret_cast<Compile>(reinterpret_cast<void *>(GetProcAddress(library, "D3DCompile"))) : nullptr;
    }();
    Ref<ID3DBlob> code, words;
    if (!run) {
        note("no shader compiler on this system");
        return nullptr;
    }
    static const std::string source = std::string(pose) + cloth + surface;
    const HRESULT r = run(source.data(), source.size(), "cat", nullptr, nullptr, entry, profile,
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, code.put(), words.put());
    if (FAILED(r))
        note("shader %s: %08lx %s", entry, r, words ? static_cast<const char *>(words->GetBufferPointer()) : "");
    if (code) {
        const auto *from = static_cast<const uint8_t *>(code->GetBufferPointer());
        one = std::make_shared<const vector<uint8_t>>(from, from + code->GetBufferSize());
    }
    return one;
}
Ref<ID3D11Buffer> constants(ID3D11Device *d, UINT bytes) {
    D3D11_BUFFER_DESC b{(bytes + 15) / 16 * 16, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
    Ref<ID3D11Buffer> out;
    d->CreateBuffer(&b, nullptr, out.put());
    return out;
}
void pour(ID3D11DeviceContext *c, ID3D11Buffer *into, const void *from, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE m{};
    if (into && SUCCEEDED(c->Map(into, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        std::memcpy(m.pData, from, bytes);
        c->Unmap(into, 0);
    }
}
Ref<ID3D11Texture2D> texture(ID3D11Device *d, Size s, DXGI_FORMAT format, UINT samples, UINT bind,
                             D3D11_USAGE usage = D3D11_USAGE_DEFAULT, const D3D11_SUBRESOURCE_DATA *data = nullptr,
                             UINT layers = 1, UINT levels = 1) {
    D3D11_TEXTURE2D_DESC t{};
    t.Width = UINT(s.wide), t.Height = UINT(s.high), t.MipLevels = levels, t.ArraySize = layers, t.Format = format;
    t.SampleDesc.Count = samples, t.Usage = usage, t.BindFlags = bind;
    t.CPUAccessFlags = usage == D3D11_USAGE_STAGING ? D3D11_CPU_ACCESS_READ : 0;
    Ref<ID3D11Texture2D> out;
    const HRESULT r = d->CreateTexture2D(&t, data, out.put());
    if (FAILED(r))
        note("texture %dx%d x%u format %d: %08lx", s.wide, s.high, samples, int(format), r);
    return out;
}
} // namespace

// ---- Pictures -------------------------------------------------------------------------------
vector<uint8_t> decode(const Resource &file, int &wide, int &high) {
    vector<uint8_t> out;
    Ref<IWICImagingFactory> factory;
    Ref<IWICStream> stream;
    Ref<IWICBitmapDecoder> decoder;
    Ref<IWICBitmapFrameDecode> frame;
    Ref<IWICFormatConverter> plain;
    UINT w = 0, h = 0;
    if (!file || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, factory.any())) ||
        FAILED(factory->CreateStream(stream.put())) ||
        FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(file.data), DWORD(file.size))) ||
        FAILED(factory->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.put())) ||
        FAILED(decoder->GetFrame(0, frame.put())) || FAILED(factory->CreateFormatConverter(plain.put())) ||
        FAILED(plain->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(plain->GetSize(&w, &h)) || !w || !h || w > 16384 || h > 16384) {
        note("a picture can't be read");
        return out;
    }
    out.resize(size_t(w) * h * 4);
    if (FAILED(plain->CopyPixels(nullptr, w * 4, UINT(out.size()), out.data())))
        out.clear();
    wide = int(w), high = int(h);
    return out;
}

vector<uint8_t> encode(const uint8_t *pixels, int wide, int high) {
    vector<uint8_t> out;
    Ref<IWICImagingFactory> factory;
    Ref<IWICBitmapEncoder> encoder;
    Ref<IWICBitmapFrameEncode> frame;
    Ref<IWICBitmap> bitmap;
    Ref<IWICFormatConverter> plain;
    Ref<IStream> stream;
    HGLOBAL memory = nullptr;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    const UINT w = UINT(wide), h = UINT(high);
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, factory.any())) ||
        FAILED(factory->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, w * 4, w * h * 4, const_cast<BYTE *>(pixels), bitmap.put())) ||
        FAILED(factory->CreateFormatConverter(plain.put())) ||
        FAILED(plain->Initialize(bitmap.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.put())) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put())) || FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(frame.put(), nullptr)) || FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(w, h)) ||
        FAILED(frame->SetPixelFormat(&format)) || FAILED(frame->WriteSource(plain.get(), nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()) ||
        FAILED(GetHGlobalFromStream(stream.get(), &memory)))
        return out;
    STATSTG about{};
    stream->Stat(&about, STATFLAG_NONAME);
    if (const void *p = GlobalLock(memory)) {
        out.assign(static_cast<const uint8_t *>(p), static_cast<const uint8_t *>(p) + about.cbSize.QuadPart);
        GlobalUnlock(memory);
    }
    return out;
}

// ---- The studio -----------------------------------------------------------------------------
/// What the graphics chip holds of one pet. His shape is shared by all who only wear something else.
struct Studio::Coat {
    uint64_t serial = 0, body = 0;
    Ref<ID3D11Buffer> vertices, indices, trimVertices, trimIndices;
    UINT trimCount = 0;
    Paint trim{};
    vector<Ref<ID3D11ShaderResourceView>> pictures;
    struct Run {
        UINT first, count;
        Paint paint;
    };
    vector<Run> parts;
    float line[4] = {1, 248.f / 255, 229.f / 255, .83f}; // pale, unless his file says otherwise
    float shape[4] = {0, 1, 0, 0};
    bool dressed = false; // in more than a collar
};
Studio::~Studio() = default;

std::unique_ptr<Studio> Studio::open(bool plain) {
    std::unique_ptr<Studio> s(new Studio);
    if (!s->begin(plain) || !s->build() || !s->makeSigns())
        return nullptr;
    return s;
}
bool Studio::begin(bool plain) {
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
                                        D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got{};
    HRESULT r = E_FAIL;
    // He is a very small picture, so the chip that uses less power will do. Without one that
    // works, Windows can draw him with the processor.
    Ref<IDXGIFactory1> factory;
    Ref<IDXGIAdapter> chosen;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), factory.any()))) {
        SIZE_T least = SIZE_MAX;
        for (UINT i = 0;; i++) {
            Ref<IDXGIAdapter1> a;
            if (FAILED(factory->EnumAdapters1(i, a.put())))
                break;
            DXGI_ADAPTER_DESC1 d{};
            a->GetDesc1(&d);
            note("graphics %u: %s, %llu MB of its own%s", i, narrow(d.Description).c_str(),
                 static_cast<unsigned long long>(d.DedicatedVideoMemory >> 20), d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE ? ", software" : "");
            if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                continue;
            if (d.DedicatedVideoMemory < least) {
                least = d.DedicatedVideoMemory;
                chosen = a.as<IDXGIAdapter>();
                adapterName = d.Description;
            }
        }
    }
    struct Try {
        IDXGIAdapter *adapter;
        D3D_DRIVER_TYPE kind;
    };
    const Try tries[] = {{chosen.get(), D3D_DRIVER_TYPE_UNKNOWN}, {nullptr, D3D_DRIVER_TYPE_HARDWARE}, {nullptr, D3D_DRIVER_TYPE_WARP}};
    for (const auto &t : tries) {
        if (plain ? t.kind != D3D_DRIVER_TYPE_WARP : t.kind == D3D_DRIVER_TYPE_UNKNOWN && !t.adapter)
            continue;
        for (UINT skip = 0; skip < 2 && FAILED(r); skip++) // a system without the update for 11.1 refuses to hear of it
            r = D3D11CreateDevice(t.adapter, t.kind, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels + skip, 4 - skip,
                                  D3D11_SDK_VERSION, d3d.put(), &got, context.put());
        if (SUCCEEDED(r)) {
            if (t.kind != D3D_DRIVER_TYPE_UNKNOWN)
                adapterName = t.kind == D3D_DRIVER_TYPE_WARP ? L"the processor" : L"the first one";
            break;
        }
        note("no device: %08lx", r);
    }
    if (!d3d)
        return false;
    for (const UINT n : {8u, 4u, 2u}) {
        if (n == 8 && adapterName == L"the processor")
            continue;
        UINT colours = 0, distances = 0;
        if (samples == 1 && SUCCEEDED(d3d->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, n, &colours)) && colours &&
            SUCCEEDED(d3d->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT, n, &distances)) && distances)
            samples = n;
    }
    note("drawing with %s, level %x, %u samples", narrow(adapterName).c_str(), unsigned(got), samples);
    D2D1_FACTORY_OPTIONS options{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options, factory2d.any())))
        return false;
    const auto dxgi = d3d.as<IDXGIDevice>();
    if (auto quick = d3d.as<IDXGIDevice1>())
        quick->SetMaximumFrameLatency(1);
    if (!dxgi || FAILED(factory2d->CreateDevice(dxgi.get(), device2d.put())) ||
        FAILED(device2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, context2d.put()))) {
        note("no Direct2D");
        return false;
    }
    context2d->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
    context2d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}
bool Studio::build() {
    const auto pose = compile("poseVertex", "vs_4_0"), paint = compile("paintPixel", "ps_4_0"),
               whole = compile("wholeVertex", "vs_4_0"), finish = compile("finishPixel", "ps_4_0"),
               signV = compile("signVertex", "vs_4_0"), signP = compile("signPixel", "ps_4_0");
    if (!pose || !paint || !whole || !finish || !signV || !signP)
        return false;
    const auto vertex = [&](const Code &c, Ref<ID3D11VertexShader> &to) { return SUCCEEDED(d3d->CreateVertexShader(c->data(), c->size(), nullptr, to.put())); };
    const auto pixel = [&](const Code &c, Ref<ID3D11PixelShader> &to) { return SUCCEEDED(d3d->CreatePixelShader(c->data(), c->size(), nullptr, to.put())); };
    if (!vertex(pose, poseVertex) || !vertex(whole, wholeVertex) || !vertex(signV, signVertex) ||
        !pixel(paint, paintPixel) || !pixel(finish, finishPixel) || !pixel(signP, signPixel)) {
        note("shaders refused");
        return false;
    }
    const D3D11_INPUT_ELEMENT_DESC rows[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDWEIGHT", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    if (FAILED(d3d->CreateInputLayout(rows, 5, pose->data(), pose->size(), layout.put())))
        return false;
    viewData = constants(d3d.get(), sizeof(View));
    skinData = constants(d3d.get(), sizeof(float) * 12 * SCBoneLimit);
    paintData = constants(d3d.get(), sizeof(Paint));
    poolData = constants(d3d.get(), sizeof(Pools));
    signData = constants(d3d.get(), sizeof(Sign));
    D3D11_SAMPLER_DESC s{};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    s.MaxAnisotropy = 1;
    d3d->CreateSamplerState(&s, linear.put());
    D3D11_DEPTH_STENCIL_DESC z{};
    z.DepthEnable = TRUE, z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL, z.DepthFunc = D3D11_COMPARISON_LESS;
    d3d->CreateDepthStencilState(&z, nearer.put());
    z.DepthEnable = FALSE, z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO, z.DepthFunc = D3D11_COMPARISON_ALWAYS;
    d3d->CreateDepthStencilState(&z, flat.put());
    D3D11_RASTERIZER_DESC f{};
    f.FillMode = D3D11_FILL_SOLID, f.CullMode = D3D11_CULL_NONE, f.DepthClipEnable = TRUE, f.ScissorEnable = TRUE;
    f.MultisampleEnable = TRUE;
    d3d->CreateRasterizerState(&f, both.put());
    D3D11_BLEND_DESC b{};
    auto &t = b.RenderTarget[0];
    t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    t.SrcBlend = t.SrcBlendAlpha = D3D11_BLEND_ONE, t.DestBlend = t.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    d3d->CreateBlendState(&b, solid.put());
    t.BlendEnable = TRUE;
    d3d->CreateBlendState(&b, over.put());
    return viewData && skinData && paintData && poolData && signData && linear && nearer && flat && both && over && solid;
}
/// Whoever is about to choose some clothes shouldn't have to wait for their shader.
void Studio::foresee() {
    static std::atomic<bool> begun{false};
    if (begun.exchange(true))
        return;
    if (const HANDLE t = CreateThread(nullptr, 0, [](void *) -> DWORD { return compile("dressedPixel", "ps_4_0") ? 0 : 1; }, nullptr, 0, nullptr))
        CloseHandle(t);
}
/// Made once somebody wants it.
bool Studio::dressedShader() {
    if (!dressedPixel && !std::exchange(triedDressed, true)) {
        const double t = now();
        if (const auto code = compile("dressedPixel", "ps_4_0"))
            d3d->CreatePixelShader(code->data(), code->size(), nullptr, dressedPixel.put());
        note("the shader for clothes took %.0f ms%s", 1000 * (now() - t), dressedPixel ? "" : ", and was refused");
    }
    return bool(dressedPixel);
}
bool Studio::makeSigns() {
    // One above the other in a picture, made by the Mac's own drawing of them. See Signs.swift.
    const auto file = Resource::find(L"SIGNS", L"PNG");
    if (!file)
        return false;
    int w = 0, h = 0;
    const auto pixels = decode(file, w, h);
    const int count = w > 0 ? h / w : 0;
    if (pixels.empty() || count < SCMarkKindCount)
        return false;
    int levels = 1;
    while (w >> levels > 8)
        levels++;
    levels = std::min(levels, 4);
    vector<vector<uint8_t>> kept;
    vector<D3D11_SUBRESOURCE_DATA> data;
    kept.reserve(size_t(count * levels));
    for (int n = 0; n < count; n++) {
        vector<uint8_t> now_(pixels.begin() + size_t(n) * w * w * 4, pixels.begin() + size_t(n + 1) * w * w * 4);
        for (int l = 0, side = w; l < levels; l++, side /= 2) {
            if (l) { // half as large, four pixels to one
                vector<uint8_t> half(size_t(side) * side * 4);
                for (int y = 0; y < side; y++)
                    for (int x = 0; x < side; x++)
                        for (int c = 0; c < 4; c++) {
                            const auto at = [&](int i, int j) { return int(now_[size_t((y * 2 + j) * side * 2 + x * 2 + i) * 4 + c]); };
                            half[size_t(y * side + x) * 4 + c] = uint8_t((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1) + 2) / 4);
                        }
                now_ = std::move(half);
            }
            kept.push_back(now_);
            data.push_back({kept.back().data(), UINT(side * 4), 0});
        }
    }
    const auto t = texture(d3d.get(), {w, w}, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE,
                           D3D11_USAGE_IMMUTABLE, data.data(), UINT(count), UINT(levels));
    return t && SUCCEEDED(d3d->CreateShaderResourceView(t.get(), nullptr, signs.put()));
}
namespace {
/// How he is dyed, which goes by what he is painted like. See dyedFur.
uint32_t markings(const wstring &name) {
    static const std::map<wstring, uint32_t> known{
        {L"Shadow", 1}, {L"Mochi", 2}, {L"Pebble", 2}, {L"Domino", 3}, {L"Koda", 3},  {L"Pepper", 3},  {L"Bruno", 3},
        {L"Latte", 4},  {L"Miso", 4},  {L"Poppy", 5},  {L"Frankie", 7}, {L"Chai", 8}, {L"Atlas", 8},   {L"Dumpling", 9}};
    const auto i = known.find(name);
    return i == known.end() ? 6 : i->second;
}
void tint(float to[4], uint32_t dye, float a = 1) {
    const auto c = Finish::rgb(dye);
    to[0] = c[0], to[1] = c[1], to[2] = c[2], to[3] = a;
}
} // namespace
Studio::Coat *Studio::coat(const Cat &cat) {
    const Coat *same = nullptr;
    for (auto &c : coats) {
        if (c->serial == cat.serial)
            return c.get();
        if (c->body == cat.body)
            same = c.get();
    }
    const SCMesh m = sc_model_mesh(cat.model);
    auto c = std::make_unique<Coat>();
    c->serial = cat.serial, c->body = cat.body;
    const auto buffer = [&](const void *from, size_t bytes, UINT bind, Ref<ID3D11Buffer> &to) {
        const D3D11_BUFFER_DESC b{UINT(bytes), D3D11_USAGE_IMMUTABLE, bind, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA d{from, 0, 0};
        return SUCCEEDED(d3d->CreateBuffer(&b, &d, to.put()));
    };
    if (same)
        c->vertices = same->vertices, c->indices = same->indices, c->pictures = same->pictures;
    else {
        if (!buffer(m.vertices, size_t(m.vertexCount) * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->vertices) ||
            !buffer(m.indices, size_t(m.indexCount) * 4, D3D11_BIND_INDEX_BUFFER, c->indices))
            return nullptr;
        const int side = m.pictureSide;
        for (int i = 0; i < m.pictureCount; i++) {
            D3D11_SUBRESOURCE_DATA p{m.pictures + size_t(i) * side * side * 4, UINT(side * 4), 0};
            const auto t = texture(d3d.get(), {side, side}, DXGI_FORMAT_R8G8B8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE,
                                   D3D11_USAGE_IMMUTABLE, &p);
            Ref<ID3D11ShaderResourceView> v;
            if (!t || FAILED(d3d->CreateShaderResourceView(t.get(), nullptr, v.put())))
                return nullptr;
            c->pictures.push_back(v);
        }
    }
    const Finish &f = cat.finish;
    if (!cat.trim.indices.empty()) {
        if (!buffer(cat.trim.vertices.data(), cat.trim.vertices.size() * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->trimVertices) ||
            !buffer(cat.trim.indices.data(), cat.trim.indices.size() * 4, D3D11_BIND_INDEX_BUFFER, c->trimIndices))
            return nullptr;
        c->trimCount = UINT(cat.trim.indices.size());
        c->trim.kind = 8;
        tint(c->trim.colour, f.fabric);
        c->trim.room[0] = f.hatColour(), c->trim.room[1] = f.clothColour(), c->trim.extra[0] = f.glassColour(), c->trim.extra[1] = f.backColour();
    }
    c->shape[0] = float(f.ears), c->shape[1] = f.face == Finish::Round ? 1.105f : f.face == Finish::Narrow ? .908f : 1, c->shape[2] = float(f.tail);
    c->dressed = f.clothes != Clothes::none || f.marks != Finish::OwnMarks;
    for (int i = 0; i < m.paintCount; i++)
        if (m.paints[i].kind == SCPaintOutline)
            std::copy_n(m.paints[i].colour, 4, c->line);
    for (int i = 0; i < m.partCount; i++) {
        const auto &part = m.parts[i];
        const auto &p = m.paints[part.paint];
        Paint paint{{p.colour[0], p.colour[1], p.colour[2], p.colour[3]}, p.kind, p.picture, {}, {}};
        if (p.kind == SCPaintDyed || p.kind == SCPaintByAngle) {
            // A dog's nose is the first small part after his trunk, tail and head, and stays as it is.
            if (f.coat && !(cat.dog && i == 3)) {
                tint(paint.colour, *f.coat);
                paint.room[0] = markings(cat.name);
            }
            if (i == 0 && f.wear != Wear::none)
                paint.room[1] = f.fabric << 8 | uint32_t(f.pattern) << 4 | uint32_t(f.wear);
            if (i == 0 && f.clothes != Clothes::none)
                paint.extra[0] = f.clothColour() << 8 | uint32_t(f.clothes);
            if (i <= 2 && f.marks != Finish::OwnMarks)
                paint.extra[1] = f.markDye.value_or(Finish::cream) << 8 | uint32_t(i) << 4 | f.marks;
        } else if (p.kind == SCPaintByMap && p.picture == 1 && part.count > 0) {
            const bool right = m.vertices[m.indices[part.first]].position[0] < 0;
            if (const auto eye = right && f.otherEye ? f.otherEye : f.eyes) {
                paint.kind = 6;
                tint(paint.colour, *eye, cat.dog ? .718f : cat.name == L"Shadow" ? .752f : .66f);
            }
        } else if (p.kind == SCPaintByMap && p.picture == 2 && f.beans) {
            paint.kind = 7;
            tint(paint.colour, *f.beans);
        }
        c->parts.push_back({part.first, part.count, paint});
    }
    if (f.coat) {
        // A pale coat needs a dark line on a white desktop, and a dark one a pale line.
        const auto d = Finish::rgb(*f.coat);
        const bool dark = d[0] * .21f + d[1] * .72f + d[2] * .07f < .35f;
        const float pale[] = {1, .96f, .87f, .83f}, ink[] = {d[0] * .33f + .16f, d[1] * .33f + .13f, d[2] * .33f + .18f, .70f};
        std::copy_n(dark ? pale : ink, 4, c->line);
    }
    // Shapes are large, so there are never more than two of them. The one before may still be on his
    // way out. Ways to dress them are small.
    vector<uint64_t> bodies;
    for (const auto &o : coats)
        if (std::find(bodies.begin(), bodies.end(), o->body) == bodies.end())
            bodies.push_back(o->body);
    if (!same && bodies.size() > 1)
        std::erase_if(coats, [&](const auto &o) { return o->body == bodies.front(); });
    if (coats.size() > 9)
        coats.erase(coats.begin());
    coats.push_back(std::move(c));
    return coats.back().get();
}
/// The surfaces he is drawn on before the finished picture. They grow to the largest picture
/// asked for and are then used over and over.
bool Studio::ready(Size s) {
    if (easel.size.wide >= s.wide && easel.size.high >= s.high)
        return true;
    s = {std::max(s.wide, easel.size.wide), std::max(s.high, easel.size.high)};
    Easel e;
    e.size = s;
    // A very large picture gets by with fewer, and takes half the memory.
    const UINT fine = double(s.wide) * s.high > 1200. * 1200. ? std::min(samples, 4u) : samples;
    e.rough = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, fine, D3D11_BIND_RENDER_TARGET);
    e.distance = texture(d3d.get(), s, DXGI_FORMAT_D32_FLOAT, fine, D3D11_BIND_DEPTH_STENCIL);
    e.clean = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    if (!e.rough || !e.distance || !e.clean ||
        FAILED(d3d->CreateRenderTargetView(e.rough.get(), nullptr, e.roughTarget.put())) ||
        FAILED(d3d->CreateDepthStencilView(e.distance.get(), nullptr, e.distanceTarget.put())) ||
        FAILED(d3d->CreateShaderResourceView(e.clean.get(), nullptr, e.cleanView.put())))
        return false;
    easel = e;
    return true;
}
std::shared_ptr<Studio::Canvas> Studio::canvas(Size s) {
    s = {std::max(1, s.wide), std::max(1, s.high)};
    auto c = std::make_shared<Canvas>();
    c->size = s;
    c->texture = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    if (!c->texture || FAILED(d3d->CreateRenderTargetView(c->texture.get(), nullptr, c->target.put())) ||
        FAILED(d3d->CreateShaderResourceView(c->texture.get(), nullptr, c->view.put())))
        return nullptr;
    const auto surface = c->texture.as<IDXGISurface>();
    const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                             D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    const HRESULT r = context2d->CreateBitmapFromDxgiSurface(surface.get(), &how, c->page.put());
    if (FAILED(r))
        note("canvas %dx%d can't be written on: %08lx", s.wide, s.high, r);
    return c;
}
std::shared_ptr<Studio::Canvas> Studio::wrap(IDXGISurface *surface, float dpi) {
    auto c = std::make_shared<Canvas>();
    DXGI_SURFACE_DESC d{};
    if (!surface || FAILED(surface->GetDesc(&d)) || FAILED(surface->QueryInterface(__uuidof(ID3D11Texture2D), c->texture.any())) ||
        FAILED(d3d->CreateRenderTargetView(c->texture.get(), nullptr, c->target.put())))
        return nullptr;
    c->size = {int(d.Width), int(d.Height)};
    const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                             D2D1::PixelFormat(d.Format, D2D1_ALPHA_MODE_IGNORE), dpi, dpi);
    if (FAILED(context2d->CreateBitmapFromDxgiSurface(surface, &how, c->page.put())))
        return nullptr;
    return c;
}
void Studio::clear(Canvas &c, Colour k) {
    const float v[] = {k.r * k.a, k.g * k.a, k.b * k.a, k.a};
    context->ClearRenderTargetView(c.target.get(), v);
}
bool Studio::draw(const Cat &cat, const SCPortrait &p, Canvas &to, double x, double y, bool outline, bool body, const RECT *within) {
    Coat *c = coat(cat);
    if (!c || p.boneCount <= 0)
        return false;
    // Only the part of a large page that he needs, or it would all be gone over again.
    const double unit = p.span, tile = unit * 4.76;
    RECT box{LONG(std::floor(x - tile * .80)), LONG(std::floor(y - tile * 1.02)), LONG(std::ceil(x + tile * .80)), LONG(std::ceil(y + tile * .50))};
    const RECT page{0, 0, to.size.wide, to.size.high};
    if (!IntersectRect(&box, &box, &page) || (within && !IntersectRect(&box, &box, within)))
        return true;
    // Whole pixels, so that nothing changes by where the part begins.
    const Size part{int(box.right - box.left), int(box.bottom - box.top)};
    if (!ready(part))
        return false;
    const double cy = std::cos(p.yaw), sy = std::sin(p.yaw), ce = std::cos(p.elevation), se = std::sin(p.elevation);
    View v{};
    v.turn[0] = float(cy), v.turn[1] = float(sy), v.turn[2] = float(ce), v.turn[3] = float(se);
    v.place[0] = float(x - box.left), v.place[1] = float(y - box.top), v.place[2] = float(unit);
    v.place[3] = outline ? float(tile * 4.2 / 384) : 0;
    v.area[0] = float(easel.size.wide), v.area[1] = float(easel.size.high);
    std::copy_n(c->line, 4, v.line);
    std::copy_n(c->shape, 4, v.shape);

    auto *d = context.get();
    ID3D11ShaderResourceView *const none[2] = {};
    d->PSSetShaderResources(0, 2, none);
    d->HSSetShader(nullptr, nullptr, 0);
    d->DSSetShader(nullptr, nullptr, 0);
    d->GSSetShader(nullptr, nullptr, 0);
    d->RSSetState(both.get());
    d->VSSetConstantBuffers(0, 1, viewData.list());
    d->VSSetConstantBuffers(1, 1, skinData.list());
    d->VSSetConstantBuffers(4, 1, signData.list());
    d->PSSetConstantBuffers(0, 1, viewData.list());
    d->PSSetConstantBuffers(2, 1, paintData.list());
    d->PSSetConstantBuffers(3, 1, poolData.list());
    d->PSSetConstantBuffers(4, 1, signData.list());
    d->PSSetSamplers(0, 1, linear.list());

    // His shape.
    const float nothing[4] = {};
    pour(d, viewData.get(), &v, sizeof v);
    pour(d, skinData.get(), p.skin, size_t(p.boneCount) * 48);
    d->ClearRenderTargetView(easel.roughTarget.get(), nothing);
    d->ClearDepthStencilView(easel.distanceTarget.get(), D3D11_CLEAR_DEPTH, 1, 0);
    d->OMSetRenderTargets(1, easel.roughTarget.list(), easel.distanceTarget.get());
    D3D11_VIEWPORT window{0, 0, float(easel.size.wide), float(easel.size.high), 0, 1};
    RECT scissor{0, 0, part.wide, part.high};
    d->RSSetViewports(1, &window);
    d->RSSetScissorRects(1, &scissor);
    d->OMSetBlendState(solid.get(), nullptr, 0xffffffff);
    d->OMSetDepthStencilState(nearer.get(), 0);
    d->IASetInputLayout(layout.get());
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const UINT stride = sizeof(SCVertex), offset = 0;
    d->IASetVertexBuffers(0, 1, c->vertices.list(), &stride, &offset);
    d->IASetIndexBuffer(c->indices.get(), DXGI_FORMAT_R32_UINT, 0);
    d->VSSetShader(poseVertex.get(), nullptr, 0);
    d->PSSetShader(c->dressed && dressedShader() ? dressedPixel.get() : paintPixel.get(), nullptr, 0);
    for (const auto &run : c->parts) {
        if (!body)
            break;
        pour(d, paintData.get(), &run.paint, sizeof run.paint);
        if (!c->pictures.empty())
            d->PSSetShaderResources(0, 1, c->pictures[std::min(c->pictures.size() - 1, size_t(run.paint.picture))].list());
        d->DrawIndexed(run.count, run.first, 0);
    }
    if (body && c->trimCount) {
        pour(d, paintData.get(), &c->trim, sizeof c->trim);
        d->IASetVertexBuffers(0, 1, c->trimVertices.list(), &stride, &offset);
        d->IASetIndexBuffer(c->trimIndices.get(), DXGI_FORMAT_R32_UINT, 0);
        d->DrawIndexed(c->trimCount, 0, 0);
    }
    if (samples > 1)
        d->ResolveSubresource(easel.clean.get(), 0, easel.rough.get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    else
        d->CopyResource(easel.clean.get(), easel.rough.get());

    // The shade under him, the line around him, and the small signs about him.
    Pools pools{};
    int count = 0;
    for (int i = 0; i < p.poolCount && body; i++) {
        const double px = p.pools[i][0], py = p.pools[i][1], pz = p.pools[i][2], radius = p.pools[i][3];
        const double gap = std::max(0., pz - radius * .83), weight = p.pools[i][4] * std::exp(-gap * 1.82);
        if (weight < .006)
            continue;
        const double across = px * cy - py * sy + .046 * pz, away = px * sy + py * cy - .055 * pz;
        pools.at[count][0] = float(v.place[0] + unit * across);
        pools.at[count][1] = float(v.place[1] - unit * away * se);
        pools.at[count][2] = float(1 / (unit * (radius * .88 + .18 * gap)));
        pools.at[count][3] = float(1 / (unit * (radius * .42 + .133 * gap)));
        pools.weight[count++][0] = float(weight);
    }
    pour(d, poolData.get(), &pools, sizeof pools);
    v.area[0] = float(part.wide), v.area[1] = float(part.high), v.area[2] = float(count);
    v.origin[0] = float(box.left), v.origin[1] = float(box.top);
    pour(d, viewData.get(), &v, sizeof v);
    d->OMSetRenderTargets(1, to.target.list(), nullptr);
    d->OMSetDepthStencilState(flat.get(), 0);
    d->OMSetBlendState(over.get(), nullptr, 0xffffffff);
    window = {0, 0, float(part.wide), float(part.high), 0, 1};
    window.TopLeftX = float(box.left), window.TopLeftY = float(box.top);
    d->RSSetViewports(1, &window);
    d->RSSetScissorRects(1, &box);
    d->IASetInputLayout(nullptr);
    const auto pin = [&](bool behind) {
        d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        d->VSSetShader(signVertex.get(), nullptr, 0);
        d->PSSetShader(signPixel.get(), nullptr, 0);
        d->PSSetShaderResources(1, 1, signs.list());
        for (int i = 0; i < p.markCount; i++) {
            const auto &m = p.marks[i];
            if ((m.behind != 0) != behind)
                continue;
            const Sign s{{float(v.place[0] + m.at.x), float(v.place[1] + m.at.y), float(m.size / 2), float(m.squash)},
                         {float(std::cos(m.angle)), float(std::sin(m.angle)), float(m.alpha), float(m.kind)}};
            pour(d, signData.get(), &s, sizeof s);
            d->Draw(4, 0);
        }
    };
    pin(true);
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d->VSSetShader(wholeVertex.get(), nullptr, 0);
    d->PSSetShader(finishPixel.get(), nullptr, 0);
    d->PSSetShaderResources(0, 1, easel.cleanView.list());
    d->Draw(3, 0);
    pin(false);
    d->PSSetShaderResources(0, 2, none);
    ID3D11RenderTargetView *const nowhere = nullptr;
    d->OMSetRenderTargets(1, &nowhere, nullptr);
    return true;
}
std::shared_ptr<Studio::Canvas> Studio::still(const Cat &cat, int clip, double phase, double yaw, int side, bool outline) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    clear(*c);
    // A little smaller than a cell would allow, or a flung tail would not fit.
    SCPortrait p{};
    sc_model_portrait(cat.model, clip, phase, yaw, side / 1.54 * .9, &p);
    return draw(cat, p, *c, side / 2., side * sc_pivot_y(), outline) ? c : nullptr;
}
std::shared_ptr<Studio::Canvas> Studio::bust(const Cat &cat, double brow, int side) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    clear(*c);
    // There has to be room for a hat.
    const bool tall = cat.finish.tall();
    SCPortrait p{};
    sc_model_portrait(cat.model, SCSit, .02, -.42, side * (tall ? 1.34 : 1.62), &p);
    return draw(cat, p, *c, side * .5 - p.head.x, side * (tall ? .64 : brow) - p.head.y) ? c : nullptr;
}
std::shared_ptr<Studio::Canvas> Studio::load(const Cat &cat, double yaw, int side) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    clear(*c);
    SCPortrait p{};
    sc_model_portrait(cat.model, SCIdle, .052, yaw, side * 188 / 164., &p);
    const double high = cat.name == L"Frankie" ? 1.26 : 1.41;
    return draw(cat, p, *c, side * .5 + std::sin(yaw) * .18 * p.span, side * .5 + (high * std::cos(p.elevation) + .18 * std::cos(yaw) * std::sin(p.elevation)) * p.span)
               ? c : nullptr;
}
vector<uint8_t> Studio::face(const Cat &cat, double brow) {
    constexpr int side = 144;
    const auto c = bust(cat, brow, side);
    vector<uint8_t> pixels(side * side * 4);
    if (!c || !read(*c, {side, side}, pixels.data(), side * 4))
        return {};
    return encode(pixels.data(), side, side);
}
bool Studio::read(Canvas &from, Size part, void *to, size_t row) {
    part = {std::min(part.wide, from.size.wide), std::min(part.high, from.size.high)};
    if (part.wide < 1 || part.high < 1)
        return false;
    if (!staging || stagingSize.wide < part.wide || stagingSize.high < part.high) {
        stagingSize = {(std::max(part.wide, stagingSize.wide) + 63) / 64 * 64, (std::max(part.high, stagingSize.high) + 63) / 64 * 64};
        staging = texture(d3d.get(), stagingSize, DXGI_FORMAT_B8G8R8A8_UNORM, 1, 0, D3D11_USAGE_STAGING);
        if (!staging)
            return false;
    }
    const D3D11_BOX box{0, 0, 0, UINT(part.wide), UINT(part.high), 1};
    context->CopySubresourceRegion(staging.get(), 0, 0, 0, 0, from.texture.get(), 0, &box);
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &m)))
        return false;
    for (int y = 0; y < part.high; y++)
        std::memcpy(static_cast<uint8_t *>(to) + size_t(y) * row, static_cast<const uint8_t *>(m.pData) + size_t(y) * m.RowPitch,
                    size_t(part.wide) * 4);
    context->Unmap(staging.get(), 0);
    return true;
}
bool Studio::lost() const { return d3d->GetDeviceRemovedReason() != S_OK; }
} // namespace win
