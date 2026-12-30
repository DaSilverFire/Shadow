#pragma once
// Draws a posed cat with Direct3D 11, the way CatRenderer.swift does it on the Mac: one skinned
// shape coloured by the angle of its surface, then the shade under him, the line around him and
// the little signs. A studio belongs to one thread. The app has one for the desktop and one for
// its window.
#include "Pets.hpp"
#include "StudioDetail.h"
#include "RoomArt.hpp"
#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dxgi1_2.h>

namespace win {
/// WIC decodes PNG or JPEG into premultiplied BGRA, top row first.
vector<uint8_t> decode(const Resource &, int &wide, int &high);
/// And back into one, out of premultiplied BGRA.
vector<uint8_t> encode(const uint8_t *pixels, int wide, int high);

class Studio {
  public:
    /// `plain` is for a computer whose graphics chip has let him down: the processor draws him.
    static std::unique_ptr<Studio> open(bool plain = false);
    ~Studio();

    /// Something to draw on, and to look at afterwards.
    struct Canvas {
        Size size;
        Ref<ID3D11Texture2D> texture;
        Ref<ID3D11RenderTargetView> target;
        Ref<ID3D11ShaderResourceView> view;
        Ref<ID2D1Bitmap1> page; // the same, for plain drawing
    };
    std::shared_ptr<Canvas> canvas(Size);
    std::shared_ptr<Canvas> wrap(IDXGISurface *, float dpi); // a window's own
    void clear(Canvas &, Colour = {0, 0, 0, 0});
    /// His root is at x, y, in pixels from the top left. What is there already stays behind him.
    bool draw(const Cat &, const SCPortrait &, Canvas &, double x, double y, bool outline = true, bool body = true,
              const RECT *within = nullptr, bool mouthInk = true, int artTool = SCArtNone,
              FrameSelection face = {});
    /// The actual accessory on its own, for the piece cards.
    bool piece(const Cat &, int slot, Canvas &, double magnification);
    // For a single editor interaction. The paint surface and wearable kit
    // are borrowed until the next contact, fit change or releaseContact().
    struct Contact {
        SCPortrait pose{};
        SCPaintSurface *surface = nullptr;
        SCFacePoints points{};
        uint64_t topology = 0;
        // Accessory handles use the same units and root as face handles.
        // A covered mount has no handle, but keeps its original decal index.
        std::array<std::optional<SCPoint>, SCDecalLimit> decals{};
        const SCWearKit *wear = nullptr;
        double faceWidth = 1;
        bool pickDecal(int mount, SCPoint offset, SCPoint &ink) const {
            return wear && sc_detail_pick(wear, &pose, faceWidth, mount, offset, &ink);
        }
    };
    bool contact(const Cat &, const SCPortrait &, bool paint, Contact &, bool accessories = false);
    void releaseContact();
    // Render-thread diagnostics for measuring reuse without GPU readbacks.
    struct CacheUsage {
        size_t coats = 0, bodies = 0;
        uint64_t builds = 0, rasters = 0;
    };
    CacheUsage cacheUsage() const;
    /// One moment of a performance, for lists and the sprite sheet.
    std::shared_ptr<Canvas> still(const Cat &, int clip, double phase, double yaw, int side, bool outline = true);
    /// His face the way it is in the round pictures of them, and the same as a PNG.
    std::shared_ptr<Canvas> bust(const Cat &, double brow, int side);
    /// What he has on his back, from close by.
    std::shared_ptr<Canvas> load(const Cat &, double yaw, int side);
    vector<uint8_t> face(const Cat &, double brow);
    /// Copies the finished picture to where the processor can read it: premultiplied, BGRA, top row first.
    enum class Readback { Complete, Overlay };
    bool read(Canvas &, Size part, void *to, size_t row, Readback = Readback::Complete);
    /// Don't queue more desktop work behind a late GPU copy.
    bool overlayReady();

    ID2D1DeviceContext *pen() const { return context2d.get(); }
    ID2D1Factory1 *shapes() const { return factory2d.get(); }
    ID3D11Device *device() const { return d3d.get(); }
    ID3D11DeviceContext *immediate() const { return context.get(); }
    bool lost() const;
    struct Drops {
        float poses[12][4]{};
        float bounds[4]{};
    };
    struct Paper {
        float center[4]{};   // local pixel origin, size, motion clock
        float travel[4]{};   // relief amount and pose controls
        float progress[4]{}; // moving boundary, in local pet units
        float edge[4]{};     // fold, physical side, front layer, occluder count
        float pressure[4]{}; // travelling X and Y offsets and local pinch
        float windows[64][4]{};
    };
    bool paper(Canvas &, const Paper &, const RECT &clip, const Cat &, SCRoamFrame);
    // Composite the finished, outlined animal between the two paper layers.
    bool paperPet(const Cat &, const SCPortrait &, Canvas &, double x, double y,
                  const RECT &within, const Paper &);
    bool hasPaper() const;
    struct PaperUsage {
        uint64_t prepared = 0, imprints = 0, profiles = 0;
    };
    PaperUsage paperUsage() const;
    uint64_t paperUpdates() const;
    static void warmLoading();
    bool liquid(Canvas &, const Drops &, ID3D11ShaderResourceView *const (&pictures)[6]);
    /// Clothes will be wanted soon.
    static void foresee();
    const wstring &chip() const { return adapterName; }
    RoomArt rooms;

  private:
    struct Coat;
    struct Fitting;
    Fitting *fitting(const Cat &, const BodyFit &);
    bool decorate(Coat &, const Cat &, const Coat *, const SCVertex *rest);
    std::unique_ptr<Fitting> work;
    struct FaceCache;
    std::unique_ptr<FaceCache> faces;
    struct Easel {
        Size size;
        Ref<ID3D11Texture2D> rough, distance, clean;
        Ref<ID3D11RenderTargetView> roughTarget;
        Ref<ID3D11DepthStencilView> distanceTarget;
        Ref<ID3D11ShaderResourceView> cleanView;
    };
    Studio() = default;
    bool begin(bool plain);
    bool build();
    bool makeSigns();
    bool dressedShader();
    Coat *coat(const Cat &);
    Coat *remember(std::unique_ptr<Coat>);
    bool ready(Easel &, Size, UINT samples);
    bool render(Easel &, UINT samples, const Cat &, const SCPortrait &, Canvas &, double x, double y,
                bool outline = true, bool body = true, const RECT *within = nullptr, bool mouthInk = true,
                bool pieceOnly = false, int artTool = SCArtNone, FrameSelection face = {},
                const Paper *inside = nullptr);
    bool reducePortrait(Canvas &to);

    Ref<ID3D11Device> d3d;
    Ref<ID3D11DeviceContext> context;
    Ref<ID2D1Factory1> factory2d;
    Ref<ID2D1Device> device2d;
    Ref<ID2D1DeviceContext> context2d;
    Ref<ID3D11VertexShader> poseVertex, wholeVertex, signVertex;
    Ref<ID3D11PixelShader> paintPixel, dressedPixel, finishPixel, signPixel;
    bool triedDressed = false, triedLoading = false, triedPaper = false;
    Ref<ID3D11PixelShader> paperLight;
    Ref<ID3D11Buffer> paperData;
    struct PaperSurface;
    std::unique_ptr<PaperSurface> paperSurface;
    Ref<ID3D11PixelShader> separation;
    Ref<ID3D11Buffer> dropData;
    Ref<ID3D11SamplerState> transparent;
    Ref<ID3D11InputLayout> layout;
    Ref<ID3D11Buffer> viewData, skinData, paintData, poolData, signData;
    Ref<ID3D11Buffer> clearInk;
    Ref<ID3D11SamplerState> linear;
    Ref<ID3D11DepthStencilState> nearer, flat;
    Ref<ID3D11RasterizerState> both;
    Ref<ID3D11BlendState> over, solid;
    Ref<ID3D11ShaderResourceView> signs;
    vector<std::unique_ptr<Coat>> coats;
    uint64_t coatBuilds = 0;
    Easel stage, portrait;
    std::shared_ptr<Canvas> portraitImage;
    Ref<ID3D11PixelShader> portraitPixel;
    UINT samples = 1; // to a pixel
    Ref<ID3D11Texture2D> staging;
    Size stagingSize;
    HANDLE copied = nullptr;
    bool waitingForCopy = false;
    wstring adapterName;
};
} // namespace win
