#include "Marks.hpp"

namespace win {
namespace {
D2D1_POINT_2F operator+(D2D1_POINT_2F a, D2D1_POINT_2F b) { return {a.x + b.x, a.y + b.y}; }
using Points = vector<D2D1_POINT_2F>;
Ref<ID2D1PathGeometry> closed(ID2D1Factory *f, const vector<Points> &all, D2D1_FILL_MODE mode = D2D1_FILL_MODE_WINDING) {
    Ref<ID2D1PathGeometry> path;
    Ref<ID2D1GeometrySink> sink;
    if (FAILED(f->CreatePathGeometry(path.put())) || FAILED(path->Open(sink.put())))
        return path;
    sink->SetFillMode(mode);
    for (const auto &p : all) {
        if (p.size() < 3)
            continue;
        sink->BeginFigure(p[0], D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(p.data() + 1, UINT32(p.size() - 1));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
    sink->Close();
    return path;
}
} // namespace

Marks::Marks(Studio &s) : studio(s) {
    s.pen()->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), brush.put());
    const auto how = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    static_cast<ID2D1Factory *>(s.shapes())->CreateStrokeStyle(how, nullptr, 0, round.put());
}
ID2D1SolidColorBrush *Marks::ink(Colour c) {
    brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a));
    return brush.get();
}
bool Marks::hasRings(const SCOutput &f) const {
    return std::any_of(std::begin(f.rings), std::end(f.rings), [](const SCRing &r) { return r.age >= 0; });
}
void Marks::rings(const SCOutput &f, const Place &place, double scale, uint32_t which) {
    auto *pen = studio.pen();
    const double unit = f.tile / sc_tile_for_size(108);
    for (int n = SCRingCount - 1; n >= 0; n--) { // the newest on top
        const auto &r = f.rings[n];
        if (r.age < 0 || !(which >> n & 1))
            continue;
        const double k = unit * r.reach, open = 1 - std::pow(1 - r.age, 3), radius = (8 + 34 * open) * k;
        const auto at = place(r.at);
        const D2D1_ELLIPSE oval{at, float(radius), float(radius * .34)};
        const float left = float(1 - r.age), wide = float((2.5 * (1 - r.age) + .5) * scale);
        pen->FillEllipse(oval, ink({0, 0, 0, .08f * left}));
        pen->DrawEllipse(oval, ink({0, 0, 0, .13f * left}), wide + float(1.6 * scale));
        pen->DrawEllipse(oval, ink({.97f, .97f, .97f, left}), wide);
        // Six short strokes thrown outward from the paw.
        const double burst = std::max(0., 1 - r.age / .42), age = r.age / .42;
        if (burst <= 0)
            continue;
        const float strong = float(burst > .55 ? 1 : burst / .55);
        const double base = std::atan2(r.way.y, r.way.x);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < 6; i++) {
                const double a = base + (i - 2.5) * .56, near_ = (13.5 + 10 * age) * k,
                             far_ = near_ + (6.6 + (i % 2) * 2.4) * (1 - .6 * age) * k;
                const D2D1_POINT_2F from = at + D2D1_POINT_2F{float(std::cos(a) * near_), float(std::sin(a) * near_ * .72)},
                                    to = at + D2D1_POINT_2F{float(std::cos(a) * far_), float(std::sin(a) * far_ * .72)};
                const float tone = pass ? .10f : 1.f;
                pen->DrawLine(from, to, ink({tone, tone, tone, strong}), float((pass ? 2.3 : 4.6) * scale), round.get());
            }
    }
}
void Marks::keyboard(const SCPortrait &p, D2D1_POINT_2F root, double scale) {
    if (p.desk <= 0)
        return;
    // On the floor before him, in the model's own measure: to his left, and away from him.
    constexpr double wide = .56, near_ = -.64, far_ = -1.13, high = .076;
    constexpr int columns = 9, rows = 3;
    const double c = std::cos(p.yaw), s = std::sin(p.yaw), ce = std::cos(p.elevation), se = std::sin(p.elevation);
    const auto seen = [&](double x, double y, double z) {
        return D2D1_POINT_2F{float((x * c - y * s) * p.span), float(-(z * ce + (x * s + y * c) * se) * p.span)};
    };
    // It pops up out of nowhere, about its own middle.
    const double k = .55 + .45 * p.desk;
    const auto middle = seen(0, (near_ + far_) / 2, 0);
    const auto placed = [&](D2D1_POINT_2F q) {
        return root + D2D1_POINT_2F{float(middle.x + (q.x - middle.x) * k), float(middle.y + (q.y - middle.y) * k)};
    };
    const auto sheet = [&](double x0, double x1, double y0, double y1, double z, double corner) {
        Points out; // rounded on the floor, and then seen from above
        const double turns[4][3] = {{x1 - corner, y1 - corner, 0}, {x0 + corner, y1 - corner, 90}, {x0 + corner, y0 + corner, 180}, {x1 - corner, y0 + corner, 270}};
        for (const auto &t : turns)
            for (int i = 0; i <= 4; i++) {
                const double a = (t[2] + i * 22.5) * pi / 180;
                out.push_back(placed(seen(t[0] + corner * std::cos(a), t[1] + corner * std::sin(a), z)));
            }
        return out;
    };
    vector<Points> below, keys, hit[2];
    for (int i = 0; i < 4; i++) // what shows of its thickness: the same shape again at every height
        below.push_back(sheet(-wide, wide, far_, near_, high * i / 4, .09));
    const Points above = sheet(-wide, wide, far_, near_, high, .09);
    const double sx = 2 * (wide - .07) / columns, sy = (near_ - far_ - .12) / rows;
    const auto key = [&](int i, int j) {
        const double x = -wide + .07 + sx * (i + .5), y = far_ + .06 + sy * (j + .5);
        return sheet(x - sx * .38, x + sx * .38, y - sy * .36, y + sy * .36, high + .006, .02);
    };
    for (int i = 0; i < columns; i++)
        for (int j = 0; j < rows; j++)
            keys.push_back(key(i, j));
    for (int n = 0; n < 2; n++) {
        const int i = int(((n ? -.2 : .2) + wide - .07) / sx);
        for (const auto &[a, b] : {std::pair(i, 1), std::pair(i, 0), std::pair(i + (n ? -1 : 1), 1)})
            hit[n].push_back(key(a, b));
    }
    auto *pen = studio.pen();
    auto *shapes = static_cast<ID2D1Factory *>(studio.shapes());
    const float a = float(std::min(1., p.desk * 1.4));
    auto around = below;
    around.push_back(above);
    const auto edge = closed(shapes, around), side = closed(shapes, below), top = closed(shapes, {above});
    pen->DrawGeometry(edge.get(), ink({1, .97f, .90f, .92f * a}), float(5 * scale), round.get());
    pen->FillGeometry(edge.get(), ink({1, .97f, .90f, a}));
    pen->FillGeometry(side.get(), ink({.62f, .58f, .55f, a}));
    pen->DrawGeometry(side.get(), ink({.24f, .21f, .24f, a}), float(scale), round.get());
    pen->FillGeometry(top.get(), ink({.93f, .90f, .85f, a}));
    pen->DrawGeometry(top.get(), ink({.24f, .21f, .24f, a}), float(scale), round.get());
    pen->FillGeometry(closed(shapes, keys).get(), ink({.33f, .30f, .34f, a}));
    for (int n = 0; n < 2; n++)
        if (p.keys[n] >= .5)
            pen->FillGeometry(closed(shapes, hit[n]).get(), ink({1, .73f, .25f, a}));
}
D2D1_RECT_F Marks::bubbleAt(const SCOutput &f, const Place &place, double scale, const D2D1_RECT_F &area) const {
    const double unit = f.tile / sc_tile_for_size(108) / scale;
    const double wide = 104 * std::max(.75, unit) * (.45 + .55 * f.speech) * scale, high = wide * 58 / 104;
    const auto crown = place(f.crown);
    const double x = std::clamp(crown.x - wide * .45, double(area.left) + 4, std::max(area.left + 4., area.right - wide - 4));
    const double y = std::max(double(area.top) + 2, crown.y - high);
    return {float(x), float(y), float(x + wide), float(y + high)};
}
const wchar_t *Marks::call(SCSpecies family) {
    static constexpr const wchar_t *words[] = {
        L"MEOW!", L"WOOF!", L"YIP!", L"SNIFF!", L"CHIRP!", L"CHIT!", L"TWEE!", L"DOOK!",
        L"CHIK!", L"SNUFF!", L"PEEP!", L"WHEEK!", L"AROO!", L"GRR!"
    };
    static_assert(std::size(words) == SCSpeciesCount);
    return words[size_t(family) < std::size(words) ? family : SCSpeciesCat];
}
void Marks::bubble(const SCOutput &f, const D2D1_RECT_F &box, SCSpecies family) {
    if (f.speech <= .01)
        return;
    auto *pen = studio.pen();
    auto *shapes = static_cast<ID2D1Factory *>(studio.shapes());
    const float k = (box.right - box.left) / 104, a = float(std::min(1., f.speech * 3.85));
    const auto at = [&](double x, double y) { return D2D1_POINT_2F{float(box.left + x * k), float(box.bottom - y * k)}; };
    // An uneven outline, as if inked by hand.
    Points body;
    for (int i = 0; i < 72; i++) {
        const double t = i / 72. * 2 * pi, wave = 1 + .022 * std::sin(3 * t + .7) + .016 * std::sin(5 * t + 2.1), power = .72;
        body.push_back(at(52 + std::copysign(std::pow(std::abs(std::cos(t)), power), std::cos(t)) * 45 * wave,
                          37 + std::copysign(std::pow(std::abs(std::sin(t)), power), std::sin(t)) * 16.5 * wave));
    }
    const auto path = closed(shapes, {body});
    const D2D1_ELLIPSE drops[] = {{at(42.3, 13.2), 4.3f * k, 3.7f * k}, {at(47.3, 4.7), 2.8f * k, 2.5f * k}};
    pen->DrawGeometry(path.get(), ink({1, 1, 1, .96f * a}), 6.2f * k, round.get());
    for (const auto &d : drops)
        pen->DrawEllipse(d, ink({1, 1, 1, .96f * a}), 6.2f * k);
    pen->FillGeometry(path.get(), ink({1, 1, 1, a}));
    pen->DrawGeometry(path.get(), ink({.07f, .07f, .07f, a}), 2.3f * k, round.get());
    for (const auto &d : drops) {
        pen->FillEllipse(d, ink({1, 1, 1, a}));
        pen->DrawEllipse(d, ink({.07f, .07f, .07f, a}), 2.3f * k);
    }
    const auto word = call(family);
    const auto length = UINT32(std::wcslen(word));
    if (const auto text = Letters::all().format((length > 5 ? 16 : 19) * k, 900)) {
        text->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        text->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        const auto middle = at(52, 37);
        D2D1_MATRIX_3X2_F was;
        pen->GetTransform(&was);
        pen->SetTransform(D2D1::Matrix3x2F::Rotation(-2, middle) * was);
        pen->DrawText(word, length, text.get(), {middle.x - 60 * k, middle.y - 20 * k, middle.x + 60 * k, middle.y + 20 * k}, ink({.07f, .07f, .07f, a}));
        pen->SetTransform(was);
    }
}

// ---- Letters ------------------------------------------------------------------------------------
namespace {
/// Hands DirectWrite the fonts that are inside the .exe. This way it works on every Windows.
struct FontStream final : IDWriteFontFileStream {
    std::atomic<ULONG> count{1};
    Resource file;
    explicit FontStream(Resource r) : file(r) {}
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --count;
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        const bool yes = id == __uuidof(IUnknown) || id == __uuidof(IDWriteFontFileStream);
        *out = yes ? this : nullptr;
        if (yes)
            AddRef();
        return yes ? S_OK : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE ReadFileFragment(void const **start, UINT64 offset, UINT64 size, void **context) override {
        *context = nullptr;
        if (offset > file.size || size > file.size - offset)
            return E_FAIL;
        *start = file.data + offset;
        return S_OK;
    }
    void STDMETHODCALLTYPE ReleaseFileFragment(void *) override {}
    HRESULT STDMETHODCALLTYPE GetFileSize(UINT64 *size) override {
        *size = file.size;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64 *time) override {
        *time = 0;
        return E_NOTIMPL;
    }
    virtual ~FontStream() = default;
};
constexpr int fontCount = 5;
Resource fontFile(int i) {
    static const wchar_t *const names[fontCount] = {L"MEDIUM", L"SEMIBOLD", L"BOLD", L"EXTRABOLD", L"BLACK"};
    return i >= 0 && i < fontCount ? Resource::find(names[i], L"LETTERS") : Resource{};
}
struct Fonts final : IDWriteFontFileLoader, IDWriteFontCollectionLoader, IDWriteFontFileEnumerator {
    // There is only one of these, for as long as the app runs.
    int at = -1;
    IDWriteFactory *factory = nullptr;
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (id == __uuidof(IDWriteFontFileLoader))
            *out = static_cast<IDWriteFontFileLoader *>(this);
        else if (id == __uuidof(IDWriteFontCollectionLoader))
            *out = static_cast<IDWriteFontCollectionLoader *>(this);
        else if (id == __uuidof(IDWriteFontFileEnumerator))
            *out = static_cast<IDWriteFontFileEnumerator *>(this);
        else if (id == __uuidof(IUnknown))
            *out = static_cast<IDWriteFontFileLoader *>(this);
        else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateStreamFromKey(void const *key, UINT32 size, IDWriteFontFileStream **out) override {
        *out = nullptr;
        if (size != sizeof(int))
            return E_INVALIDARG;
        int i = 0;
        std::memcpy(&i, key, sizeof i);
        const auto file = fontFile(i);
        if (!file)
            return E_FAIL;
        *out = new FontStream(file);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(IDWriteFactory *f, void const *, UINT32, IDWriteFontFileEnumerator **out) override {
        factory = f;
        at = -1;
        *out = this;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveNext(BOOL *has) override {
        *has = ++at < fontCount;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile **file) override {
        return factory->CreateCustomFontFileReference(&at, sizeof at, this, file);
    }
    virtual ~Fonts() = default;
};
} // namespace
const Letters &Letters::all() {
    static const Letters made = [] {
        Letters l;
        static Fonts fonts;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(l.factory.put()))))
            return l;
        const int key = 1;
        UINT32 index = 0;
        BOOL there = FALSE;
        if (fontFile(0) && SUCCEEDED(l.factory->RegisterFontFileLoader(&fonts)) && SUCCEEDED(l.factory->RegisterFontCollectionLoader(&fonts)) &&
            SUCCEEDED(l.factory->CreateCustomFontCollection(&fonts, &key, sizeof key, l.own.put())) && l.own->GetFontFamilyCount() > 0) {
            Ref<IDWriteFontFamily> f;
            Ref<IDWriteLocalizedStrings> names;
            wchar_t name[100] = {};
            if (SUCCEEDED(l.own->GetFontFamily(0, f.put())) && SUCCEEDED(f->GetFamilyNames(names.put())) && SUCCEEDED(names->GetString(0, name, 100)))
                l.family = name;
            l.own->FindFamilyName(l.family.c_str(), &index, &there);
            note("letters: %s, %u weights", narrow(l.family).c_str(), f ? f->GetFontCount() : 0);
        }
        if (SUCCEEDED(l.factory->GetSystemFontCollection(l.system.put()))) {
            for (const auto name : {L"Segoe UI Emoji", L"Noto Color Emoji", L"Noto Emoji", L"Apple Color Emoji", L"Segoe UI Symbol"}) {
                BOOL available = FALSE;
                if (SUCCEEDED(l.system->FindFamilyName(name, &index, &available)) && available) {
                    l.emoji = name;
                    break;
                }
            }
        }
        if (!there) {
            note("the app's own letters can't be used");
            l.own = nullptr;
            l.family = L"Segoe UI";
        }
        return l;
    }();
    return made;
}
Ref<IDWriteTextFormat> Letters::format(float size, int weight) const {
    Ref<IDWriteTextFormat> f;
    if (factory)
        factory->CreateTextFormat(family.c_str(), own.get(), DWRITE_FONT_WEIGHT(weight), DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", f.put());
    return f;
}
} // namespace win
