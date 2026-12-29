#include "Ui.hpp"
#include "Letters.hpp"
#include <dwrite_1.h>

namespace win {
namespace {
D2D1_RECT_F rect(const Box &b) { return {float(b.x), float(b.y), float(b.right()), float(b.bottom())}; }
D2D1_POINT_2F point(Spot p) { return {float(p.x), float(p.y)}; }

/// A drawing on a sheet of 20 by 20, made of lines so fine that they look like curves.
struct Sketch {
    vector<vector<Spot>> figures;
    Sketch &move(double x, double y) {
        figures.push_back({{x, y}});
        return *this;
    }
    Sketch &to(double x, double y) {
        figures.back().push_back({x, y});
        return *this;
    }
    Sketch &curve(double x1, double y1, double x2, double y2, double x, double y) {
        const Spot a = figures.back().back();
        for (int i = 1; i <= 12; i++) {
            const double t = i / 12., u = 1 - t;
            to(u * u * u * a.x + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x,
               u * u * u * a.y + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y);
        }
        return *this;
    }
    /// Degrees, clockwise from the right.
    Sketch &arc(double x, double y, double rx, double ry, double from, double by, bool fresh = true) {
        const int n = std::max(4, int(std::abs(by) / 7));
        for (int i = 0; i <= n; i++) {
            const double a = (from + by * i / n) * pi / 180, px = x + rx * std::cos(a), py = y + ry * std::sin(a);
            i == 0 && fresh ? move(px, py) : to(px, py);
        }
        return *this;
    }
    Sketch &oval(double x, double y, double rx, double ry) { return arc(x, y, rx, ry, 0, 360); }
    Sketch &box(double x, double y, double w, double h, double r) {
        arc(x + w - r, y + r, r, r, -90, 90);
        arc(x + w - r, y + h - r, r, r, 0, 90, false);
        arc(x + r, y + h - r, r, r, 90, 90, false);
        return arc(x + r, y + r, r, r, 180, 90, false).to(x + w - r, y);
    }
    Ref<ID2D1PathGeometry> made(ID2D1Factory *f, bool solid) const {
        Ref<ID2D1PathGeometry> path;
        Ref<ID2D1GeometrySink> sink;
        if (figures.empty() || FAILED(f->CreatePathGeometry(path.put())) || FAILED(path->Open(sink.put())))
            return nullptr;
        sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        for (const auto &one : figures) {
            sink->BeginFigure(point(one[0]), solid ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
            for (size_t i = 1; i < one.size(); i++)
                sink->AddLine(point(one[i]));
            sink->EndFigure(solid ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
        }
        sink->Close();
        return path;
    }
};
} // namespace

Ui::Ui(Studio &s) : studio(s) {
    s.pen()->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), brush.put());
    const auto how = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    static_cast<ID2D1Factory *>(s.shapes())->CreateStrokeStyle(how, nullptr, 0, round.put());
}
ID2D1SolidColorBrush *Ui::ink(Colour c) {
    brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, float(c.a * fade)));
    return brush.get();
}

// ---- One picture ----------------------------------------------------------------------------------
void Ui::feed(const Event &e) {
    // A hand that is only moving needs no more than its latest place.
    if (e.kind == Event::Move && !events.empty() && events.back().kind == Event::Move &&
        (!keepPath || events.size() >= 512))
        events.back() = e;
    else
        events.push_back(e);
}
void Ui::begin(Studio::Canvas &c, double scale, double t, const Look &l) {
    controls.clear();
    page = &c;
    k = scale;
    elapsed = now > 0 ? std::clamp(t - now, 0., .1) : 0;
    now = t;
    look = l;
    wait = 1e9;
    fade = 1;
    enabled = true;
    level = 0;
    count++;
    in.pressed = in.released = 0;
    path.clear();
    in.mouseTime = in.movedAt = -1;
    in.clicks = 0;
    in.wheel = in.across = 0;
    in.key = 0;
    in.letter = 0;
    writingBefore = writing;
    writing = wordsBelow = false;
    // A click or a key gets a picture of its own, so that none is ever missed.
    for (bool more = true; more && !events.empty();) {
        const Event e = events.front();
        events.pop_front();
        in.shift = e.shift, in.control = e.control;
        in.space = e.space;
        switch (e.kind) {
        case Event::Leave: in.inside = false; break;
        case Event::Move:
            if (keepPath && (in.held & SCPrimary))
                path.push_back(e.at);
            if (!in.inside || e.at.x != in.at.x || e.at.y != in.at.y)
                pointerHints = true;
            in.mouseTime = in.movedAt = e.time >= 0 ? e.time : now;
            in.at = e.at;
            in.inside = true;
            break;
        case Event::Wheel:
            in.at = e.at;
            in.wheel += e.wheel, in.across += e.across;
            break;
        case Event::Down:
            pointerHints = true;
            in.mouseTime = e.time >= 0 ? e.time : now;
            in.movedAt = -1;
            in.at = e.at;
            in.inside = true;
            in.held |= e.button, in.pressed = e.button, in.clicks = e.clicks;
            more = false;
            break;
        case Event::Up:
            in.mouseTime = e.time >= 0 ? e.time : now;
            if (e.at.x != in.at.x || e.at.y != in.at.y)
                in.movedAt = -1;
            in.at = e.at;
            in.held &= ~e.button, in.released = e.button, in.clicks = e.clicks;
            more = false;
            break;
        case Event::Key:
            pointerHints = false;
            in.key = e.key;
            more = false;
            break;
        case Event::Letter:
            pointerHints = false;
            in.letter = wchar_t(e.key);
            more = false;
            break;
        }
    }
    if (!events.empty())
        again();
    std::swap(stops, stopsBefore);
    stops.clear();
    std::swap(covered, coveredBefore);
    covered.clear();
    tipNow = 0;
    if (in.pressed)
        took = false;
    if (in.pressed || in.key || in.letter || in.wheel) {
        tipFor = 0;
        tipSince = now;
    }
    if (in.key || in.pressed)
        highSurrogate = 0;
    if (in.key == VK_TAB && !stopsBefore.empty()) {
        const auto here = std::find(stopsBefore.begin(), stopsBefore.end(), focused);
        const int n = int(stopsBefore.size()), i = here == stopsBefore.end() ? (in.shift ? 0 : n - 1) : int(here - stopsBefore.begin());
        focused = stopsBefore[size_t((i + (in.shift ? n - 1 : 1)) % n)];
        keyed = true;
        in.key = 0;
    }
    lower();
}
bool Ui::end() {
    invoked = 0;
    showTip();
    if (!(in.held & SCPrimary))
        active = 0;
    if (count % 256 == 0)
        for (auto i = sets.begin(); i != sets.end();)
            i = i->second.used + 200 < count ? sets.erase(i) : std::next(i);
    while (!clips.empty())
        unclip();
    const HRESULT r = studio.pen()->EndDraw();
    studio.pen()->SetTarget(nullptr);
    page = nullptr;
    return r != D2DERR_RECREATE_TARGET;
}
void Ui::lift() {
    for (size_t i = 0; i < clips.size(); i++)
        studio.pen()->PopAxisAlignedClip();
    studio.pen()->EndDraw();
    studio.pen()->SetTarget(nullptr);
}
void Ui::lower() {
    auto *pen = studio.pen();
    pen->SetTarget(page->page.get());
    pen->BeginDraw();
    transform();
    for (const auto &c : clips)
        pen->PushAxisAlignedClip(rect(c), D2D1_ANTIALIAS_MODE_ALIASED);
}
void Ui::isolate() {
    controls.clear();
    stops.clear();
    tipNow = 0;
    writing = wordsBelow = false;
}
void Ui::forget() {
    isolate();
    invoked = 0;
    active = focused = tipFor = huesOf = editor = 0;
    highSurrogate = 0;
    keyed = false;
    in.held = 0;
    lights.clear();
}
void Ui::raw(const std::function<void()> &draw) {
    D2D1_MATRIX_3X2_F was;
    studio.pen()->GetTransform(&was);
    studio.pen()->SetTransform(D2D1::Matrix3x2F::Identity());
    draw();
    studio.pen()->SetTransform(was);
}
void Ui::transform() {
    auto m = D2D1::Matrix3x2F::Scale(float(k), float(k));
    if (zoom != 1)
        m = D2D1::Matrix3x2F::Scale(float(zoom), float(zoom), point(zoomAt)) * m;
    studio.pen()->SetTransform(m);
}

// ---- Drawing ----------------------------------------------------------------------------------------
void Ui::fill(const Box &b, Colour c, double corner) {
    if (b.w <= 0 || b.h <= 0 || c.a * fade <= 0)
        return;
    corner = std::min({corner, b.w / 2, b.h / 2});
    if (corner <= 0)
        studio.pen()->FillRectangle(rect(b), ink(c));
    else
        studio.pen()->FillRoundedRectangle(D2D1_ROUNDED_RECT{rect(b), float(corner), float(corner)}, ink(c));
}
void Ui::edge(const Box &b, Colour c, double width, double corner) {
    if (c.a * fade <= 0)
        return;
    const Box m = b.in(width / 2);
    corner = std::clamp(corner - width / 2, 0., std::min(m.w, m.h) / 2);
    if (corner <= 0)
        studio.pen()->DrawRectangle(rect(m), ink(c), float(width));
    else
        studio.pen()->DrawRoundedRectangle(D2D1_ROUNDED_RECT{rect(m), float(corner), float(corner)}, ink(c), float(width));
}
void Ui::disc(Spot p, double r, Colour c) {
    if (r > 0 && c.a * fade > 0)
        studio.pen()->FillEllipse({point(p), float(r), float(r)}, ink(c));
}
void Ui::ring(Spot p, double r, Colour c, double width) {
    if (r > width / 2 && c.a * fade > 0)
        studio.pen()->DrawEllipse({point(p), float(r - width / 2), float(r - width / 2)}, ink(c), float(width));
}
void Ui::dashes(Spot p, double r, Colour c, double width, double on, double off) {
    r -= width / 2;
    if (r <= 0 || c.a * fade <= 0)
        return;
    // A whole number of them, so that they meet where they began. Their ends are round.
    const int many = std::max(1, int(std::lround(2 * pi * r / (on + off))));
    const double each = 2 * pi / many, part = std::max(.1, each * on / (on + off) - width / r);
    for (int i = 0; i < many; i++) {
        vector<Spot> arc;
        for (int j = 0; j <= 4; j++) {
            const double a = i * each + part * j / 4;
            arc.push_back({p.x + r * std::cos(a), p.y + r * std::sin(a)});
        }
        line(arc, c, width);
    }
}
void Ui::oval(Spot p, double rx, double ry, Colour c) {
    if (rx > 0 && ry > 0 && c.a * fade > 0)
        studio.pen()->FillEllipse({point(p), float(rx), float(ry)}, ink(c));
}
void Ui::ovalEdge(Spot p, double rx, double ry, Colour c, double width) {
    if (rx > width && ry > width && c.a * fade > 0)
        studio.pen()->DrawEllipse({point(p), float(rx - width / 2), float(ry - width / 2)}, ink(c), float(width));
}
/// Many faint ones on top of each other add up to a soft one.
void Ui::shadow(const Box &b, double corner, double radius, double down, double opacity) {
    constexpr int steps = 18;
    double so = 0;
    for (int i = 0; i < steps; i++) {
        const double out = radius * (2 - 2.6 * i / (steps - 1.)), here = opacity * .5 * std::erfc(out / radius / std::sqrt(2.));
        const double add = 1 - (1 - here) / (1 - so);
        so = here;
        fill(b.moved(0, down).in(-out), {0, 0, 0, float(add)}, std::max(0., corner + out));
    }
}
void Ui::line(const vector<Spot> &p, Colour c, double width) {
    if (p.size() < 2)
        return;
    Sketch s;
    s.figures = {p};
    if (const auto path = s.made(studio.shapes(), false))
        studio.pen()->DrawGeometry(path.get(), ink(c), float(width), round.get());
}
void Ui::shape(const vector<Spot> &p, Colour c) {
    if (p.size() < 3)
        return;
    Sketch s;
    s.figures = {p};
    if (const auto path = s.made(studio.shapes(), true))
        studio.pen()->FillGeometry(path.get(), ink(c));
}
const Ui::Glyph &Ui::glyph(Icon i) {
    if (const auto known = glyphs.find(i); known != glyphs.end())
        return known->second;
    Sketch solid, lines;
    double width = 2.4;
    const auto speaker = [&] {
        solid.move(2.6, 7.4).to(5.6, 7.4).to(10, 3.6).to(10, 16.4).to(5.6, 12.6).to(2.6, 12.6);
        lines.move(2.6, 7.4).to(5.6, 7.4).to(10, 3.6).to(10, 16.4).to(5.6, 12.6).to(2.6, 12.6).to(2.6, 7.4);
    };
    switch (i) {
    case Icon::Pause:
        solid.box(4.6, 3.4, 3.9, 13.2, 1.3).box(11.5, 3.4, 3.9, 13.2, 1.3);
        break;
    case Icon::Play:
        solid.move(5.8, 3.9).to(16.2, 10).to(5.8, 16.1);
        lines.move(5.8, 3.9).to(16.2, 10).to(5.8, 16.1).to(5.8, 3.9);
        break;
    case Icon::Check:
        lines.move(3.6, 10.8).to(8.2, 15.4).to(16.4, 5);
        width = 2.9;
        break;
    case Icon::Plus: lines.move(3.4, 10).to(16.6, 10).move(10, 3.4).to(10, 16.6); break;
    case Icon::Minus: lines.move(4, 10).to(16, 10); break;
    case Icon::Cross: lines.move(4.6, 4.6).to(15.4, 15.4).move(15.4, 4.6).to(4.6, 15.4); break;
    case Icon::Bin:
        lines.move(3, 5.2).to(17, 5.2).move(7.4, 5).to(7.4, 2.6).to(12.6, 2.6).to(12.6, 5);
        lines.move(4.6, 5.4).to(5.4, 17.8).to(14.6, 17.8).to(15.4, 5.4).move(8.2, 8.6).to(8.4, 14.6).move(11.8, 8.6).to(11.6, 14.6);
        width = 1.8;
        break;
    case Icon::Never:
        lines.oval(10, 10, 8.4, 8.4).move(4.2, 4.2).to(15.8, 15.8);
        width = 1.7;
        break;
    case Icon::Grid:
        for (const double y : {3.4, 10.8})
            for (const double x : {1.2, 7.4, 13.6})
                solid.box(x, y, 5.2, 5.8, 1);
        break;
    case Icon::Up: lines.move(4, 13).to(10, 6.8).to(16, 13); break;
    case Icon::Down: lines.move(4, 7).to(10, 13.2).to(16, 7); break;
    case Icon::Previous: lines.move(13, 4).to(6.8, 10).to(13, 16); break;
    case Icon::Next: lines.move(7, 4).to(13.2, 10).to(7, 16); break;
    case Icon::Flake:
        for (int i = 0; i < 3; i++) {
            const double a = pi * i / 3, x = std::sin(a), y = std::cos(a);
            lines.move(10 - 8.6 * x, 10 - 8.6 * y).to(10 + 8.6 * x, 10 + 8.6 * y);
            for (const double way : {-1., 1.}) { // two little branches at each end
                const double p = way * 5.2, q = way * 8;
                lines.move(10 + q * x + 2.7 * y, 10 + q * y - 2.7 * x).to(10 + p * x, 10 + p * y).to(10 + q * x - 2.7 * y, 10 + q * y + 2.7 * x);
            }
        }
        width = 1.5;
        break;
    case Icon::Sound:
        speaker();
        lines.arc(9.6, 10, 4.6, 4.6, -42, 84).arc(9.6, 10, 8.2, 8.2, -46, 92);
        width = 1.8;
        break;
    case Icon::Mute:
        speaker();
        lines.move(13.2, 7.4).to(18.4, 12.6).move(18.4, 7.4).to(13.2, 12.6);
        width = 1.8;
        break;
    case Icon::Half:
        solid.arc(10, 10, 7.6, 7.6, 90, 180);
        lines.oval(10, 10, 7.6, 7.6);
        width = 1.9;
        break;
    case Icon::Undo:
        lines.arc(10, 10.6, 6.7, 6.7, -128, 306);
        lines.move(5.1, 1.9).to(5.5, 6).to(9.6, 5.7);
        width = 2.1;
        break;
    case Icon::Redo:
        lines.arc(10, 10.6, 6.7, 6.7, 308, -306);
        lines.move(14.9, 1.9).to(14.5, 6).to(10.4, 5.7);
        width = 2.1;
        break;
    case Icon::Question:
        lines.arc(10, 7, 3.7, 3.6, -172, 218).curve(12.3, 10.2, 10, 10.3, 10, 12.7);
        solid.oval(10, 16.6, 1.5, 1.5);
        width = 2.4;
        break;
    case Icon::Paw:
        solid.oval(10, 13.4, 4.9, 3.9).oval(4, 8.7, 1.9, 2.5).oval(8, 4.9, 1.9, 2.6).oval(12, 4.9, 1.9, 2.6).oval(16, 8.7, 1.9, 2.5);
        break;
    case Icon::Sliders:
        for (const auto &[y, x] : {std::pair(4.6, 13.2), std::pair(10., 6.8), std::pair(15.4, 11.4)}) {
            lines.move(2, y).to(x - 3.1, y).move(x + 3.1, y).to(18, y);
            lines.oval(x, y, 1.9, 1.9);
        }
        width = 1.9;
        break;
    case Icon::CatHead: // as next to the clock
        solid.move(1.8, 11.2).curve(1.8, 8.5, 1.8, 3.2, 3.2, 3.2).curve(4.4, 3.2, 6.3, 5.7, 8.3, 6.9).curve(9.2, 7.35, 10.8, 7.35, 11.7, 6.9);
        solid.curve(13.7, 5.7, 15.6, 3.2, 16.8, 3.2).curve(18.2, 3.2, 18.2, 8.5, 18.2, 11.2).curve(18.6, 16.8, 14.9, 18.6, 10, 18.6).curve(5.1, 18.6, 1.4, 16.8, 1.8, 11.2);
        solid.oval(6.55, 12.67, 1.6, 1.8).oval(13.45, 12.67, 1.6, 1.8);
        break;
    case Icon::DogHead:
        solid.move(7.9, 3.4).curve(9, 2.9, 11, 2.9, 12.1, 3.4).curve(12.3, 6.4, 13, 8.6, 13.5, 11.2).curve(13.9, 13.2, 14.5, 14.5, 15.2, 15.1);
        solid.curve(14, 17.4, 12.3, 18.7, 10, 18.7).curve(7.7, 18.7, 6, 17.4, 4.8, 15.1).curve(5.5, 14.5, 6.1, 13.2, 6.5, 11.2).curve(7, 8.6, 7.7, 6.4, 7.9, 3.4);
        solid.oval(8, 11.3, .9, 1.1).oval(12, 11.3, .9, 1.1).oval(10, 15.2, 1.4, 1);
        solid.move(6.5, 3.2).curve(3, 2.4, .7, 6.4, .7, 11).curve(.7, 13.7, 1.6, 15.1, 3.1, 15.1).curve(4.6, 15.1, 5, 13.1, 5.4, 11).curve(5.8, 8.4, 6.4, 6, 6.5, 3.2);
        solid.move(13.5, 3.2).curve(17, 2.4, 19.3, 6.4, 19.3, 11).curve(19.3, 13.7, 18.4, 15.1, 16.9, 15.1).curve(15.4, 15.1, 15, 13.1, 14.6, 11).curve(14.2, 8.4, 13.6, 6, 13.5, 3.2);
        break;
    case Icon::FoxHead:
        solid.move(1.8, 1.8).to(7.8, 6.5).to(12.2, 6.5).to(18.2, 1.8).to(17.1, 10.8).to(19.4, 12.4)
            .curve(14.3, 13.9, 13.4, 18.4, 10, 18.8).curve(6.6, 18.4, 5.7, 13.9, .6, 12.4).to(2.9, 10.8);
        solid.oval(6.6, 11.3, 1.25, 1.45).oval(13.4, 11.3, 1.25, 1.45).oval(10, 15.9, 1.5, 1);
        break;
    case Icon::RabbitHead:
        solid.move(5.3, 9.3).curve(1.4, -1.2, 7.2, -2.5, 8.8, 7.7).to(11.2, 7.7)
            .curve(12.8, -2.5, 18.6, -1.2, 14.7, 9.3).curve(20.2, 16.3, 15.4, 19, 10, 19)
            .curve(4.6, 19, -.2, 16.3, 5.3, 9.3);
        solid.oval(7, 13.5, 1.3, 1.55).oval(13, 13.5, 1.3, 1.55).oval(10, 16.3, 1, .7);
        break;
    case Icon::Hand:
        solid.move(7.2, 11.6).to(7.2, 3.6).curve(7.2, 1.2, 10.4, 1.2, 10.4, 3.6).to(10.4, 8.4).curve(12.4, 7.6, 16.8, 8.2, 16.8, 11).to(16.8, 13.4);
        solid.curve(16.8, 16.8, 14.8, 18.8, 11.6, 18.8).curve(8.2, 18.8, 6.8, 17.2, 5.4, 15).to(3, 11.4).curve(1.9, 9.6, 4.2, 8.2, 5.6, 9.8);
        break;
    case Icon::Sparkle: {
        const auto star = [&](double x, double y, double r) {
            solid.move(x, y - r);
            for (int n = 0; n < 4; n++) {
                const double a = n * pi / 2, b = a + pi / 2, in = .16 * r;
                const auto at = [&](double t, double far_) { return Spot{x + std::sin(t) * far_, y - std::cos(t) * far_}; };
                const Spot p = at(a + .12, .34 * r), q = at(b - .12, .34 * r), e = at(b, r);
                solid.curve(p.x, p.y, q.x, q.y, e.x, e.y);
                (void)in;
            }
        };
        star(8, 11.4, 7.6), star(16.2, 4.2, 3.6);
        break;
    }
    case Icon::Arrow:
        solid.move(3.4, 1.3)
            .to(17.7, 11.4)
            .to(11.6, 11.9)
            .to(15, 18)
            .to(12.1, 19.4)
            .to(8.9, 13.1)
            .to(4.8, 17.6);
        break;
    case Icon::Heart:
        lines.move(10, 17.9)
            .curve(8, 16.2, 1.5, 11.7, 1.5, 7.6)
            .curve(1.5, 2.4, 7, 1.2, 10, 5.7)
            .curve(13, 1.2, 18.5, 2.4, 18.5, 7.6)
            .curve(18.5, 11.7, 12, 16.2, 10, 17.9);
        break;
    case Icon::Note:
        solid.move(8.8, 3.4).to(16.5, 1.2).to(16.5, 6.5).to(11.4, 8).to(11.4, 15).to(8.8, 15);
        solid.oval(7.2, 15.5, 4.2, 3.4);
        break;
    case Icon::Battery:
        lines.box(1.5, 5.3, 15.2, 9.4, 2.4).move(19, 9.1).to(19, 10.9);
        solid.box(2.2, 6.5, 9.5, 7, 1.5);
        break;
    case Icon::Wave:
        for (int k = -2; k <= 2; ++k) {
            const double v = k == 0 ? 8 : std::abs(k) == 1 ? 5 : 2;
            lines.move(10 + k * 4, 10 - v).to(10 + k * 4, 10 + v);
        }
        break;
    case Icon::Screen:
        lines.box(1.5, 2.5, 17, 12.5, 2.6).move(6, 18).to(14, 18).move(10, 15).to(10, 18);
        break;
    case Icon::Scope:
        lines.oval(10, 10, 7, 7);
        for (double d : {-1., 1.})
            lines.move(10 + 5 * d, 10).to(10 + 9 * d, 10).move(10, 10 + 5 * d).to(10, 10 + 9 * d);
        solid.oval(10, 10, 1.5, 1.5);
        width = 1.65;
        break;
    case Icon::Edge:
        lines.box(1.5, 3.5, 17, 13, 2);
        solid.box(3.6, 5.4, 5.6, 9.2, 1);
        break;
    case Icon::Keyboard:
        lines.box(1, 4, 18, 12, 2).move(6, 13).to(14, 13);
        for (int j = 0; j < 2; ++j)
            for (int k = 0; k < 5; ++k)
                solid.box(3.1 + k * 3.1, 6.4 + j * 2.8, 1.55, 1.5, .3);
        width = 1.5;
        break;
    case Icon::Gamepad:
        lines.move(5.5, 5)
            .to(14.5, 5)
            .curve(17, 5, 20.5, 17, 17, 17)
            .curve(14, 17, 13.8, 13, 12, 13)
            .to(8, 13)
            .curve(6, 13, 6, 17, 3, 17)
            .curve(-.5, 17, 3, 5, 5.5, 5);
        lines.move(4.8, 9.2).to(8, 9.2).move(6.4, 7.6).to(6.4, 10.8);
        solid.oval(13, 9.8, 1, 1).oval(15.4, 8, 1, 1);
        width = 1.65;
        break;
    case Icon::EyeOff:
        lines.move(2, 2)
            .to(18, 18)
            .move(3.5, 6.6)
            .to(1, 10)
            .curve(5, 16, 9, 17, 13, 15.4)
            .move(7.3, 4.6)
            .curve(11, 3.6, 16, 5.3, 19, 10)
            .to(16.5, 13.2);
        lines.arc(10, 10, 3, 3, 48, 175);
        width = 1.65;
        break;
    case Icon::Ball:
        lines.oval(10, 10, 8.2, 8.2);
        lines.move(9, 2).curve(10, 7, 7, 10, 2, 11).move(18, 9).curve(13, 10, 10, 13, 11, 18);
        width = 1.55;
        break;
    case Icon::Cog:
        for (int j = 0; j < 8; ++j)
            for (const auto &[t, r] : {std::pair{-.47, 6.6}, {-.25, 8.9}, {.25, 8.9}, {.47, 6.6}}) {
                double a = (j + t * .5) * pi / 4;
                const double x = 10 + r * std::cos(a), y = 10 + r * std::sin(a);
                if (lines.figures.empty())
                    lines.move(x, y);
                else
                    lines.to(x, y);
            }
        lines.to(lines.figures[0][0].x, lines.figures[0][0].y).oval(10, 10, 3.1, 3.1);
        width = 1.6;
        break;
    case Icon::Pencil:
        solid.move(2, 18).to(3, 13.8).to(13, 3.8).to(16.2, 7).to(6.2, 17);
        solid.move(14.2, 2.6).to(15.3, 1.5).curve(16.6, .2, 19.8, 3.4, 18.5, 4.7).to(17.4, 5.8);
        break;
    case Icon::Copy:
        lines.box(6.5, 6.5, 11.5, 11.5, 2.1);
        lines.move(4.2, 13.3)
            .curve(2, 13.3, 2, 12, 2, 10.6)
            .to(2, 4.4)
            .curve(2, 2.8, 2.8, 2, 4.4, 2)
            .to(10.7, 2)
            .curve(12.4, 2, 13, 2.6, 13, 4.2);
        break;
    case Icon::Import:
    case Icon::Export: {
        lines.move(5.5, 7.8).to(2, 12).to(2, 18).to(18, 18).to(18, 12).to(14.5, 7.8);
        lines.move(2, 12).to(7, 12).curve(7.5, 15, 12.5, 15, 13, 12).to(18, 12);
        const bool down = i == Icon::Import;
        const double y = down ? 9 : 1.6, end = down ? 5.7 : 4.9;
        lines.move(10, 1.6).to(10, 9).move(6.6, end).to(10, y).to(13.4, end);
        width = 1.8;
        break;
    }
    case Icon::Palette:
        lines.move(13.4, 17.3)
            .curve(8.5, 20, 1.4, 16.5, 1.4, 10.3)
            .curve(1.4, 4.1, 5.8, 1, 11.3, 1.5)
            .curve(18, 2.1, 21.4, 12.6, 15.4, 12.8)
            .curve(10, 13, 15.9, 15.9, 13.4, 17.3);
        solid.oval(5.3, 10.5, 1.45, 1.45)
            .oval(7, 6.1, 1.4, 1.4)
            .oval(11.5, 5.3, 1.35, 1.35)
            .oval(14.8, 8.5, 1.3, 1.3);
        break;
    case Icon::Shirt:
        solid.move(1, 5.3)
            .to(6.4, 2.2)
            .curve(7.5, 5, 12.5, 5, 13.6, 2.2)
            .to(19, 5.3)
            .to(17.6, 10)
            .to(15.1, 9.2)
            .to(15.1, 17.9)
            .to(4.9, 17.9)
            .to(4.9, 9.2)
            .to(2.4, 10);
        break;
    case Icon::Layers:
        lines.move(1.5, 6.1).to(10, 1.7).to(18.5, 6.1).to(10, 10.4).to(1.5, 6.1);
        for (double y : {10., 14.})
            lines.move(1.5, y).to(10, y + 4.2).to(18.5, y);
        width = 1.7;
        break;
    case Icon::Motion:
        solid.oval(11, 3, 2.1, 2.1);
        lines.move(4.4, 10.2)
            .to(6.2, 6.8)
            .to(10, 5.8)
            .to(13.2, 9.1)
            .to(16.4, 9.5)
            .move(10, 5.8)
            .to(9.5, 11)
            .to(14, 18.7)
            .move(9.5, 11)
            .to(8.4, 14.3)
            .to(4.7, 18.4);
        break;
    case Icon::Film:
        lines.box(4, 3.7, 12, 12.6, 1.8);
        lines.move(7, 4).to(7, 16).move(13, 4).to(13, 16).move(1, 8).to(1, 12).move(19, 8).to(19, 12);
        width = 1.6;
        break;
    case Icon::Search:
        lines.oval(8.3, 8.3, 6.1, 6.1).move(12.7, 12.7).to(18, 18);
        break;
    // The three of a window, on whole pixels at the usual size.
    case Icon::Smaller:
        lines.move(0, 10).to(20, 10);
        width = 2;
        break;
    case Icon::Larger:
        lines.move(1, 1).to(19, 1).to(19, 19).to(1, 19).to(1, 1);
        width = 2;
        break;
    case Icon::Restore:
        lines.move(1, 5).to(15, 5).to(15, 19).to(1, 19).to(1, 5).move(5, 5).to(5, 1).to(19, 1).to(19, 15).to(15, 15);
        width = 2;
        break;
    case Icon::Close:
        lines.move(1, 1).to(19, 19).move(19, 1).to(1, 19);
        width = 2;
        break;
    case Icon::None: break;
    }
    Glyph g;
    g.solid = solid.made(studio.shapes(), true);
    g.lines = lines.made(studio.shapes(), false);
    g.width = width;
    return glyphs[i] = g;
}
void Ui::icon(Icon i, Spot middle, double size, Colour c) {
    if (i == Icon::None)
        return;
    const auto &g = glyph(i);
    auto *pen = studio.pen();
    D2D1_MATRIX_3X2_F was;
    pen->GetTransform(&was);
    const float s = float(size / 20);
    pen->SetTransform(D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(float(middle.x - size / 2), float(middle.y - size / 2)) * was);
    if (g.solid)
        pen->FillGeometry(g.solid.get(), ink(c));
    if (g.lines)
        pen->DrawGeometry(g.lines.get(), ink(c), float(g.width), round.get());
    pen->SetTransform(was);
}

// ---- Words --------------------------------------------------------------------------------------------
const Ui::Set &Ui::set(const wstring &s, const Type &t, double wrap) {
    wstring key = s;
    key += wchar_t(1);
    key += std::to_wstring(int(t.size * 50)) + L' ' + std::to_wstring(t.weight) + L' ' + std::to_wstring(int(t.tracking * 100)) + L' ' + std::to_wstring(int(wrap * 4));
    auto &one = sets[key];
    one.used = count;
    if (one.layout)
        return one;
    const auto &letters = Letters::all();
    // Nunito is a little lighter than the letters of the Mac.
    const auto format = letters.format(float(t.size), std::min(900, t.weight + 100));
    if (!format)
        return one;
    format->SetWordWrapping(wrap > 0 ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    letters.factory->CreateTextLayout(s.c_str(), UINT32(s.size()), format.get(), float(wrap > 0 ? wrap : 10000), 10000, one.layout.put());
    if (!one.layout)
        return one;
    if (t.tracking)
        if (const auto more = one.layout.as<IDWriteTextLayout1>())
            more->SetCharacterSpacing(0, float(t.tracking), 0, {0, UINT32(s.size())});
    if (letters.emoji)
        for (const auto &[first, end] : win::letters::emojiRanges(s)) {
            const DWRITE_TEXT_RANGE range{UINT32(first), UINT32(end - first)};
            one.layout->SetFontCollection(letters.system.get(), range);
            one.layout->SetFontFamilyName(letters.emoji, range);
            one.layout->SetFontWeight(DWRITE_FONT_WEIGHT_NORMAL, range);
            if (const auto more = one.layout.as<IDWriteTextLayout1>())
                more->SetCharacterSpacing(0, 0, 0, range);
            one.draw = D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT;
        }
    DWRITE_TEXT_METRICS m{};
    one.layout->GetMetrics(&m);
    one.wide = m.widthIncludingTrailingWhitespace - std::min(0., t.tracking), one.high = m.height;
    return one;
}
double Ui::wide(const wstring &s, const Type &t) { return set(s, t).wide; }
double Ui::high(const wstring &s, const Type &t, double wrap) { return set(s, t, wrap).high; }
void Ui::words(const wstring &s, const Box &b, const Type &t, Colour c, Side side) {
    if (s.empty() || c.a * fade <= 0)
        return;
    const auto &one = set(s, t);
    if (!one.layout)
        return;
    const double x = side == Side::Left ? b.x : side == Side::Middle ? b.x + (b.w - one.wide) / 2 : b.right() - one.wide;
    // On whole pixels, or they get blurred. The room above the letters is larger than that below.
    const D2D1_POINT_2F at{float(std::round(x * k) / k), float(std::round((b.y + (b.h - one.high) / 2 + .027 * t.size) * k) / k)};
    studio.pen()->DrawTextLayout(at, one.layout.get(), ink(c), one.draw);
}
void Ui::paragraph(const wstring &s, const Box &b, const Type &t, Colour c) {
    const auto &one = set(s, t, b.w);
    if (one.layout)
        studio.pen()->DrawTextLayout({float(std::round(b.x * k) / k), float(std::round(b.y * k) / k)}, one.layout.get(), ink(c), one.draw);
}
Type Ui::fitted(const wstring &s, Type t, double room, double least) {
    const double w = wide(s, t);
    if (w > room && w > 0) {
        const double f = std::max(least, room / w * .995);
        t.size *= f, t.tracking *= f;
    }
    return t;
}

// ---- Pictures --------------------------------------------------------------------------------------------
void Ui::picture(ID2D1Bitmap1 *p, const Box &b, double opacity) {
    if (!p)
        return;
    const auto r = rect(b);
    studio.pen()->DrawBitmap(p, &r, float(opacity * fade), D2D1_INTERPOLATION_MODE_LINEAR, nullptr, nullptr);
}
Art Ui::art(const uint8_t *from, int w, int h, int row, double density, double ax, double ay) {
    Art a;
    a.w = w / density, a.h = h / density, a.ax = ax, a.ay = ay;
    vector<uint8_t> px(size_t(w) * h * 4);
    for (int y = 0; y < h; y++)
        std::memcpy(&px[size_t(y) * w * 4], from + size_t(y) * row, size_t(w) * 4);
    const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    for (int l = 0; l < 5; l++) {
        Art::Level level{{}, density};
        if (FAILED(studio.pen()->CreateBitmap(D2D1_SIZE_U{UINT32(w), UINT32(h)}, px.data(), UINT32(w * 4), &how, level.picture.put())))
            break;
        a.levels.push_back(level);
        if (w < 16 || h < 16)
            break;
        // Half as large, four pixels to one. An odd one at the edge is counted twice.
        const int w2 = (w + 1) / 2, h2 = (h + 1) / 2;
        vector<uint8_t> half(size_t(w2) * h2 * 4);
        for (int y = 0; y < h2; y++)
            for (int x = 0; x < w2; x++)
                for (int c = 0; c < 4; c++) {
                    const int x1 = std::min(w - 1, x * 2 + 1), y1 = std::min(h - 1, y * 2 + 1);
                    const auto at = [&](int i, int j) { return int(px[size_t(j * w + i) * 4 + c]); };
                    half[size_t(y * w2 + x) * 4 + c] = uint8_t((at(x * 2, y * 2) + at(x1, y * 2) + at(x * 2, y1) + at(x1, y1) + 2) / 4);
                }
        px = std::move(half);
        density *= double(w2) / w;
        w = w2, h = h2;
    }
    return a;
}
void Ui::place(const Art &a, Spot at, double scale, double wide, double turn, double opacity) {
    if (!a || opacity * fade <= 0)
        return;
    const double need = k * scale;
    const Art::Level *best = &a.levels.front();
    for (const auto &l : a.levels)
        if (l.density >= need * .85)
            best = &l;
    auto *pen = studio.pen();
    D2D1_MATRIX_3X2_F was;
    pen->GetTransform(&was);
    pen->SetTransform(D2D1::Matrix3x2F::Scale(float(scale * wide), float(scale)) * D2D1::Matrix3x2F::Rotation(float(turn * 180 / pi)) *
                      D2D1::Matrix3x2F::Translation(float(at.x), float(at.y)) * was);
    picture(best->picture.get(), {-a.ax * a.w, -a.ay * a.h, a.w, a.h}, opacity);
    pen->SetTransform(was);
}
void Ui::clip(const Box &b) {
    Box c{std::round(b.x * k) / k, std::round(b.y * k) / k, 0, 0};
    c.w = std::round(b.right() * k) / k - c.x, c.h = std::round(b.bottom() * k) / k - c.y;
    if (!clips.empty())
        c = c.shared(clips.back());
    clips.push_back(c);
    studio.pen()->PushAxisAlignedClip(rect(c), D2D1_ANTIALIAS_MODE_ALIASED);
}
void Ui::unclip() {
    if (clips.empty())
        return;
    clips.pop_back();
    studio.pen()->PopAxisAlignedClip();
}

// ---- What every control has ----------------------------------------------------------------------------------
void Ui::covers(const Box &b) { covered.push_back({b, level}); }
bool Ui::over(const Box &b) {
    if (!enabled || !in.inside || !b.has(in.at) || (!clips.empty() && !clips.back().has(in.at)))
        return false;
    return std::none_of(coveredBefore.begin(), coveredBefore.end(), [&](const Cover &c) { return c.level > level && c.box.has(in.at); });
}
bool Ui::focus(Id one) const { return enabled && keyed && focused == one; }
void Ui::describe(Id one, Box b, wstring name, Role role, bool checked, Id group) {
    controls.push_back({one, group ? group : one, b, std::move(name), role, checked,
                        group ? selected(group) && checked : selected(one), enabled});
}
bool Ui::assist(Id key, bool invoke) {
    for (const auto &control : controls)
        if (control.key == key && control.enabled) {
            focusKey(control.group);
            if (invoke)
                invoked = key;
            return true;
        }
    return false;
}
bool Ui::hit(Id one, const Box &b, bool tabStop) {
    if (enabled && tabStop)
        stops.push_back(one);
    if (enabled && invoked == one) {
        invoked = 0;
        return true;
    }
    const bool there = over(b) && (!active || active == one);
    if (there && (in.pressed & SCPrimary)) {
        active = focused = one;
        keyed = false;
        took = true;
    }
    if (active == one && (in.released & SCPrimary)) {
        active = 0;
        if (there)
            return true;
    }
    return focus(one) && (take(VK_SPACE) || take(VK_RETURN));
}
double Ui::lit(Id one, bool on) {
    const auto known = lights.find(one);
    double v = known == lights.end() ? 0 : known->second;
    const double to = on ? 1 : 0;
    if (v != to) {
        const double step = reduced ? 1 : elapsed / .12;
        v = to > v ? std::min(to, v + step) : std::max(to, v - step);
        again();
        lights[one] = v;
    }
    if (v == 0 && known != lights.end())
        lights.erase(one);
    return 1 - (1 - v) * (1 - v);
}
void Ui::focusRing(const Box &b, double corner, double gap) {
    const double out = gap + 2.5;
    edge(b.in(-out), look.ink(), 2.5, corner + out);
}
bool Ui::take(UINT key, bool control) {
    if (in.key != key || in.control != control)
        return false;
    in.key = 0;
    return true;
}
void Ui::help(Id one, const Box &b, const wstring &s) {
    if (!pointerHints || s.empty() || !over(b))
        return;
    tipNow = one;
    tip = s;
}
void Ui::showTip() {
    if (tipNow != tipFor) {
        // Once one of them has been read, the next one comes at once.
        const bool reading = tipFor && now - tipSince > .7;
        tipFor = tipNow;
        tipSince = reading && tipNow ? now - .6 : now;
        tipAt = {-1, -1};
    }
    if (!tipFor || in.held)
        return;
    const double since = now - tipSince;
    if (since < .7) {
        again(.7 - since);
        return;
    }
    if (tipAt.x < 0)
        tipAt = in.at;
    const Type t{13, 600};
    const double most = 264, w = std::min(most, wide(tip, t)), h = high(tip, t, w + 1);
    const double pw = page->size.wide / k, ph = page->size.high / k;
    Box b{tipAt.x - 6, tipAt.y + 20, w + 20, h + 12};
    if (b.bottom() > ph - 6)
        b.y = tipAt.y - 12 - b.h;
    b.x = std::clamp(b.x, 6., std::max(6., pw - 6 - b.w));
    fade = reduced ? 1 : std::min(1., (since - .7) / .1);
    if (fade < 1)
        again();
    shadow(b, 10, 6, 3, look.dark ? .4 : .2);
    fill(b, look.card(), 10);
    paragraph(tip, {b.x + 10, b.y + 6, w + 1, h}, t, look.ink());
    fade = 1;
}

// ---- Controls ---------------------------------------------------------------------------------------------------
namespace {
constexpr double iconSide = 1.35, iconGap = 9;
// Beside a word: how large its sheet is, and how much of that has something on it.
constexpr double markSide = 20.5;
double markWide(Icon i) { return i == Icon::None ? 0 : i == Icon::Pause ? 12 : 14; }
}
double Ui::widthOf(const Press &s, const wstring &text, Icon i) {
    if (s.circle)
        return s.height;
    return 2 * s.side + (text.empty() ? 0 : wide(text, {s.size, s.weight})) + (i == Icon::None ? 0 : markWide(i) + (text.empty() ? 0 : iconGap));
}
bool Ui::press(Id one, const Box &b, const Press &s, const std::function<void(const Box &, Colour)> &label) {
    const bool fired = hit(one, b), there = over(b) && (!active || active == one);
    const double glow = lit(one, there), corner = s.corner >= 0 ? s.corner
                                                  : s.circle    ? b.h / 2
                                                                : std::min(15., b.h * .34);
    Colour ground;
    switch (s.kind) {
    case Press::Strong: ground = mix(look.strong(), look.strongLit(), glow); break;
    case Press::Pale: ground = s.on ? mix(look.full(), look.fullLit(), glow) : mix(look.pale(), look.paleLit(), glow); break;
    case Press::Bare:
        ground = s.on ? look.full() : look.pale();
        ground.a *= float(s.on ? 1 : glow);
        break;
    }
    const double was = fade;
    if (!enabled)
        fade *= .45;
    const bool down = active == one && there;
    if (down) {
        zoom = .97;
        zoomAt = b.middle();
        transform();
    }
    fill(b, ground, corner);
    if (!s.circle && s.kind == Press::Pale && b.h >= 30)
        edge(b, look.ink(.058), .85, corner);
    label(b, s.kind == Press::Strong ? look.onStrong() : look.ink());
    if (down) {
        zoom = 1;
        transform();
    }
    fade = was;
    if (focus(one))
        focusRing(b, corner);
    return fired;
}
bool Ui::press(Id one, const Box &b, const Press &s, const wstring &text, Icon i, const wstring &say) {
    const bool fired = press(one, b, s, [&](const Box &at, Colour c) {
        if (text.empty()) {
            icon(i, at.middle(), s.size * iconSide, c);
            return;
        }
        const double side = i == Icon::None ? 0 : markWide(i) + iconGap;
        const Type t = fitted(text, {s.size, s.weight}, std::max(1., b.w - side - 10), .70);
        const double x = at.x + (at.w - side - wide(text, t)) / 2;
        if (side)
            icon(i, {x + markWide(i) / 2, at.y + at.h / 2}, markSide, c);
        words(text, {x + side, at.y, 0, at.h}, t, c);
    });
    help(one, b, say);
    return fired;
}
int Ui::choice(Id one, const vector<Box> &boxes, int chosen, const Side_ &face, const vector<wstring> &helps, int columns) {
    if (enabled)
        stops.push_back(one);
    const int n = int(boxes.size()), before = chosen;
    for (int i = 0; i < n; i++) {
        const Id part = choiceKey(one, i);
        if (enabled && invoked == part) {
            chosen = i;
            invoked = 0;
        }
        const bool there = over(boxes[size_t(i)]) && (!active || active == part);
        if (there && (in.pressed & SCPrimary)) {
            active = part;
            focused = one;
            keyed = false;
            took = true;
        }
        if (active == part && (in.released & SCPrimary)) {
            active = 0;
            if (there)
                chosen = i;
        }
    }
    // A pointer click gives the group focus without a keyboard ring. Its
    // first arrow should navigate immediately, just like a focused slider.
    if (enabled && focused == one && n && !in.held) {
        const int down = columns > 0 ? columns : 1;
        const int way = take(VK_LEFT) ? -1 : take(VK_RIGHT) ? 1 : take(VK_UP) ? -down : take(VK_DOWN) ? down : 0;
        if (way && !keyed) {
            keyed = true;
            again();
        }
        if (way && chosen < 0)
            chosen = way < 0 ? n - 1 : 0;
        else if (way && chosen + way >= 0 && chosen + way < n)
            chosen += way;
    }
    const double was = fade;
    if (!enabled)
        fade *= .45;
    for (int i = 0; i < n; i++) {
        const Id part = choiceKey(one, i);
        const auto &b = boxes[size_t(i)];
        face(i, b, i == before, lit(part, pointerHints && over(b) && (!active || active == part)), focus(one) && i == std::max(0, before));
        if (size_t(i) < helps.size())
            help(part, b, helps[size_t(i)]);
    }
    fade = was;
    if (chosen != before)
        again();
    return chosen;
}
int Ui::segments(Id one, const Box &b, const vector<wstring> &names, int chosen, const vector<Icon> &icons) {
    fill(b, look.pale(), std::min(15., b.h * .36));
    vector<Box> boxes;
    const int n = int(names.size());
    const double w = (b.w - 8 - 2 * (n - 1)) / std::max(1, n);
    for (int i = 0; i < n; i++)
        boxes.push_back({b.x + 4 + i * (w + 2), b.y + 4, w, b.h - 8});
    return choice(one, boxes, chosen, [&](int i, const Box &at, bool on, double glow, bool focused_) {
        Colour ground = on ? look.strong() : look.paleLit();
        ground.a *= float(on ? 1 : glow);
        fill(at, ground, std::min(12., at.h * .36));
        describe(choiceKey(one, i), at, names[i], Role::Tab, on, one);
        const Colour c = on ? look.onStrong() : look.ink();
        const bool drawn = size_t(i) < icons.size() && icons[size_t(i)] != Icon::None;
        const Type t = fitted(names[size_t(i)], {14, 700}, at.w - 12 - (drawn ? 22 : 0), .78);
        const double all = wide(names[size_t(i)], t) + (drawn ? 22 : 0), x = at.x + (at.w - all) / 2;
        if (drawn)
            icon(icons[size_t(i)], {x + 8, at.middle().y}, 16, c);
        words(names[size_t(i)], {x + (drawn ? 22 : 0), at.y, 0, at.h}, t, c);
        if (focused_)
            focusRing(at, std::min(12., at.h * .36), 1);
    });
}
bool Ui::toggle(Id one, Spot at, const wstring &name, const Type &t, bool &on) {
    constexpr double w = 36, h = 21;
    const double text = wide(name, t);
    const Box all{at.x, at.y - 13, text + 10 + w, 26}, b{at.x + text + 10, at.y - h / 2, w, h};
    const bool fired = hit(one, all);
    const double go = lit(one + 1, on), glow = lit(one, over(all));
    words(name, {at.x, at.y - 13, text, 26}, t, look.ink());
    fill(b, mix(look.groove(), look.strong(), go), h / 2);
    const double r = h / 2 - 2.5;
    disc({mix(b.x + h / 2, b.right() - h / 2, go), at.y}, r * (1 + .06 * glow), mix(look.dark ? look.ink(.8) : Colour{1, 1, 1, 1}, look.dark ? look.onStrong() : Colour{1, 1, 1, 1}, go));
    if (focus(one))
        focusRing(b, h / 2, 1.5);
    if (fired) {
        on = !on;
        again();
    }
    return fired;
}

// ---- Something to write in ----------------------------------------------------------------------------------------
namespace {
/// The clipboard, in one line.
wstring pasted(size_t budget) {
    wstring out;
    if (!OpenClipboard(nullptr))
        return out;
    if (const HANDLE h = GetClipboardData(CF_UNICODETEXT))
        if (const auto *p = static_cast<const wchar_t *>(GlobalLock(h))) {
            for (; *p && out.size() <= budget; p++)
                out += *p; // Normalize the line after assembling complete characters.
            GlobalUnlock(h);
        }
    CloseClipboard();
    return out;
}
bool copied(const wstring &s) {
    if (s.empty())
        return false;
    const size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h)
        return false;
    bool ok = false;
    if (void *p = GlobalLock(h)) {
        std::memcpy(p, s.c_str(), bytes);
        GlobalUnlock(h);
        if (OpenClipboard(GetActiveWindow())) {
            ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, h);
            CloseClipboard();
        }
    }
    if (!ok)
        GlobalFree(h);
    return ok;
}
/// Selection and deletion advance one complete grapheme at a time.
size_t along(const wstring &s, size_t at, int way, bool word) {
    const auto ends = letters::stops(s);
    const auto step = [&](size_t i) {
        if (way < 0)
            return i == 0 ? i : *std::prev(std::lower_bound(ends.begin(), ends.end(), i));
        return i >= s.size() ? s.size() : *std::upper_bound(ends.begin(), ends.end(), i);
    };
    if (!word)
        return step(at);
    const auto space = [&](size_t i) { return s[way < 0 ? i - 1 : i] == L' '; };
    const auto more = [&](size_t i) { return way < 0 ? i > 0 : i < s.size(); };
    if (way < 0)
        while (more(at) && space(at)) at = step(at);
    while (more(at) && !space(at)) at = step(at);
    if (way > 0)
        while (more(at) && space(at)) at = step(at);
    return at;
}
} // namespace
bool Ui::copyText(const wstring &s) { return copied(s); }

Ui::Wrote Ui::field(Id one, const Box &b, wstring &text, const wstring &empty, const Type &t,
                    size_t longest, bool search, size_t budget) {
    Wrote w;
    if (enabled)
        stops.push_back(one);
    Box room = b.in(14, 0);
    if (search)
        room.x += 16, room.w -= 16;
    const bool there = over(b) && (!active || active == one);
    wordsBelow |= there;
    // The name and the catalog query can share one page. A shorter,
    // inactive field must not move the caret or scroll the other field.
    const bool had = focused == one && enabled;
    if (had || (there && (in.pressed & SCPrimary))) {
        if (editor != one || !writingBefore) {
            editor = one;
            highSurrogate = 0;
            pushed = 0;
            from = 0;
            to = text.size();
        }
        from = std::min(from, text.size());
        to = std::min(to, text.size());
    }
    const auto spot = [&](size_t i) -> double { // of the letter, from the beginning of the line
        const auto &line = set(text, t);
        if (!line.layout || text.empty())
            return 0;
        FLOAT x = 0, y = 0;
        DWRITE_HIT_TEST_METRICS m{};
        line.layout->HitTestTextPosition(UINT32(i), FALSE, &x, &y, &m);
        return x;
    };
    const auto letterAt = [&](double x) -> size_t {
        const auto &line = set(text, t);
        BOOL behind = FALSE, inside = FALSE;
        DWRITE_HIT_TEST_METRICS m{};
        if (!line.layout || text.empty())
            return 0;
        line.layout->HitTestPoint(float(x - room.x + pushed), 4, &behind, &inside, &m);
        const size_t hit = std::min(text.size(), size_t(m.textPosition) + (behind ? m.length : 0));
        const auto ends = letters::stops(text);
        return behind ? *std::lower_bound(ends.begin(), ends.end(), hit) : *std::prev(std::upper_bound(ends.begin(), ends.end(), hit));
    };
    if (there && (in.pressed & SCPrimary)) {
        active = focused = one;
        keyed = false;
        took = true;
        const size_t at = letterAt(in.at.x);
        if (in.clicks > 1)
            from = 0, to = text.size();
        else
            to = at, from = in.shift && had ? from : at;
        wroteAt = now;
    } else if (active == one) {
        if ((in.held & SCPrimary) && in.clicks < 2)
            to = letterAt(in.at.x);
        if (in.released & SCPrimary)
            active = 0;
    } else if (in.pressed && had && !there)
        focused = 0; // somewhere else now
    const bool on = focused == one && enabled;
    const auto replace = [&](const wstring &with) {
        const size_t a = std::min(from, to), z = std::max(from, to);
        const auto was = text;
        from = to = letters::replace(text, a, z, with, longest, budget);
        w.changed = text != was;
        wroteAt = now;
    };
    if (on) {
        writing = true;
        const size_t a = std::min(from, to), z = std::max(from, to);
        if (in.letter) {
            const wchar_t high = std::exchange(highSurrogate, 0);
            if (IS_HIGH_SURROGATE(in.letter))
                highSurrogate = in.letter;
            else if (IS_LOW_SURROGATE(in.letter)) {
                if (high)
                    replace(wstring{high, in.letter});
            } else if (letters::typed(in.letter))
                replace(wstring(1, in.letter));
            in.letter = 0;
        } else if (in.key) {
            const UINT key = std::exchange(in.key, 0);
            const auto go = [&](size_t at) {
                to = at;
                if (!in.shift)
                    from = to;
                wroteAt = now;
            };
            if (key == VK_LEFT)
                go(a != z && !in.shift ? a : along(text, to, -1, in.control));
            else if (key == VK_RIGHT)
                go(a != z && !in.shift ? z : along(text, to, 1, in.control));
            else if (key == VK_HOME || key == VK_UP)
                go(0);
            else if (key == VK_END || key == VK_DOWN)
                go(text.size());
            else if (key == VK_BACK || key == VK_DELETE) {
                if (a == z)
                    from = along(text, to, key == VK_BACK ? -1 : 1, in.control);
                replace({});
            } else if (key == VK_RETURN)
                w.done = true;
            else if (in.control && key == 'A')
                from = 0, to = text.size();
            else if (in.control && (key == 'C' || key == 'X' || key == VK_INSERT)) {
                copied(text.substr(a, z - a));
                if (key == 'X')
                    replace({});
            } else if ((in.control && key == 'V') || (in.shift && key == VK_INSERT))
                replace(pasted(budget));
            else
                in.key = key; // for somebody else
        }
    }
    // The page goes on below it.
    fill(b, look.pale(), 11);
    if (search)
        icon(Icon::Search, {b.x + 15, b.middle().y}, 15, look.soft());
    if (on)
        edge(b, look.ink(keyed ? 1 : .45), keyed ? 2.5 : 1.5, 11);
    const double x = on ? spot(to) : 0;
    if (on)
        pushed = std::clamp(pushed, std::max(0., x - room.w + 2), std::max(0., x));
    clip({room.x - 2, b.y, room.w + 4, b.h});
    if (on && from != to) {
        const double l = spot(std::min(from, to)), r = spot(std::max(from, to));
        fill({room.x + l - pushed, b.middle().y - .62 * t.size, r - l, 1.24 * t.size}, look.ink(.22), 3);
    }
    if (text.empty())
        words(empty, {room.x, b.y, room.w, b.h}, fitted(empty, t, room.w, .79), look.ink(.72));
    else
        words(text, {room.x - (on ? pushed : 0), b.y, room.w, b.h}, t, look.ink());
    if (on)
        caretAt = {room.x + x - pushed, b.middle().y - .6 * t.size};
    if (on && from == to) {
        const double since = std::fmod(now - wroteAt, 1.06);
        if (since < .53)
            fill({std::round(caretAt.x * k) / k, caretAt.y, 1.5, 1.2 * t.size}, look.ink());
        again(since < .53 ? .53 - since : 1.06 - since);
    }
    unclip();
    if (w.changed)
        again();
    return w;
}

// ---- Any colour ----------------------------------------------------------------------------------------------------
namespace {
Tone colourOf(double hue, double full, double bright) {
    const auto f = [&](double n) {
        const double q = std::fmod(n + hue * 6, 6);
        return bright - bright * full * std::max(0., std::min({q, 4 - q, 1.}));
    };
    return {f(5), f(3), f(1)};
}
} // namespace
void Ui::wash(const vector<Spot> &p, double top, double bottom, Colour a, Colour b) {
    Sketch s;
    s.figures = {p};
    const auto path = s.made(studio.shapes(), true);
    Ref<ID2D1GradientStopCollection> stops;
    Ref<ID2D1LinearGradientBrush> brush_;
    const D2D1_GRADIENT_STOP colors[] = {{0, D2D1::ColorF(a.r, a.g, a.b, a.a)},
                                         {1, D2D1::ColorF(b.r, b.g, b.b, b.a)}};
    auto *pen = static_cast<ID2D1RenderTarget *>(studio.pen());
    if (path && SUCCEEDED(pen->CreateGradientStopCollection(colors, 2, stops.put())) &&
        SUCCEEDED(pen->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(point({0, top}), point({0, bottom})), stops.get(),
            brush_.put())))
        pen->FillGeometry(path.get(), brush_.get());
}
void Ui::blend(const Box &b, Colour a, Colour z, bool down) {
    Ref<ID2D1GradientStopCollection> stops_;
    Ref<ID2D1LinearGradientBrush> with_;
    const D2D1_GRADIENT_STOP two[] = {{0, D2D1::ColorF(a.r, a.g, a.b, a.a)}, {1, D2D1::ColorF(z.r, z.g, z.b, z.a)}};
    auto *pen = static_cast<ID2D1RenderTarget *>(studio.pen());
    if (FAILED(pen->CreateGradientStopCollection(two, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, stops_.put())) ||
        FAILED(pen->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(point({b.x, b.y}), point(down ? Spot{b.x, b.bottom()} : Spot{b.right(), b.y})), stops_.get(), with_.put())))
        return;
    pen->FillRectangle(rect(b), with_.get());
}
bool Ui::palette(Id one, const Box &well, Tone &c, bool &open) {
    if (huesOf != one) {
        huesOf = one;
        const double most = std::max({c.r, c.g, c.b}), span = most - std::min({c.r, c.g, c.b});
        bright = most, full = most > 0 ? span / most : 0;
        hue = span <= 0 ? 0 : (most == c.r ? std::fmod((c.g - c.b) / span + 6, 6) : most == c.g ? (c.b - c.r) / span + 2 : (c.r - c.g) / span + 4) / 6;
    }
    const int was = level;
    const Look before = look;
    level = 1;
    const Box all{0, 0, page->size.wide / k, page->size.high / k};
    covers(all);
    constexpr double w = 212, h = 196;
    Box b{std::clamp(well.right() - w, 10., std::max(10., all.w - w - 10)), well.bottom() + 8, w, h};
    if (b.bottom() > all.h - 8)
        b.y = std::max(8., well.y - 8 - h);
    if (((in.pressed & SCPrimary) && !b.has(in.at)) || take(VK_ESCAPE) || take(VK_RETURN))
        open = false;
    shadow(b, 18, 14, 6, look.dark ? .5 : .24);
    look = look.onCard();
    fill(b, look.card(), 18);
    edge(b, look.ink(.10), 1, 18);
    const Box field_{b.x + 14, b.y + 14, w - 28, 128}, row{b.x + 14, field_.bottom() + 14, w - 28, 26};
    bool changed = false;
    // How full and how bright, in a field, and which one, in a row.
    const Id ends[] = {one + 11, one + 12};
    for (int i = 0; i < 2; i++) {
        const Box &at = i ? row : field_;
        if (enabled)
            stops.push_back(ends[i]);
        if (over(at) && !active && (in.pressed & SCPrimary)) {
            active = focused = ends[i];
            keyed = false;
            took = true;
        }
        if (active == ends[i]) {
            const double x = std::clamp((in.at.x - at.x) / at.w, 0., 1.), y = std::clamp((in.at.y - at.y) / at.h, 0., 1.);
            changed = i ? hue != std::min(x, .9999) : full != x || bright != 1 - y;
            i ? void(hue = std::min(x, .9999)) : void((full = x, bright = 1 - y));
            if (in.released & SCPrimary)
                active = 0;
        }
        if (focus(ends[i])) {
            const double by = in.shift ? .1 : .02;
            const double x = take(VK_LEFT) ? -by : take(VK_RIGHT) ? by : 0, y = take(VK_DOWN) ? -by : take(VK_UP) ? by : 0;
            if (x || y) {
                changed = true;
                i ? void(hue = std::clamp(hue + x + y, 0., .9999)) : void((full = std::clamp(full + x, 0., 1.), bright = std::clamp(bright + y, 0., 1.)));
            }
        }
    }
    const Tone pure = colourOf(hue, 1, 1);
    blend(field_, {1, 1, 1, 1}, with(pure), false);
    blend(field_, {0, 0, 0, 0}, {0, 0, 0, 1}, true);
    edge(field_.in(-1), look.card(), 2, 9), edge(field_.in(-2.5), look.card(), 3, 11); // round corners
    for (int i = 0; i < 6; i++)
        blend({row.x + i * row.w / 6, row.y + 6, row.w / 6 + .5, 14}, with(colourOf(i / 6., 1, 1)), with(colourOf(std::min((i + 1) / 6., .9999), 1, 1)), false);
    edge(Box{row.x, row.y + 6, row.w, 14}.in(-1), look.card(), 2, 8), edge(Box{row.x, row.y + 6, row.w, 14}.in(-2.5), look.card(), 3, 10);
    const auto knob_ = [&](Spot p, double r, Tone inside, bool on) {
        disc(p, r, {1, 1, 1, 1});
        ring(p, r + 1, {0, 0, 0, .28f}, 1);
        disc(p, r - 3, with(inside));
        if (on)
            ring(p, r + 4.5, look.ink(), 2.5);
    };
    c = colourOf(hue, full, bright);
    knob_({field_.x + full * field_.w, field_.y + (1 - bright) * field_.h}, 10, c, focus(ends[0]));
    knob_({row.x + hue * row.w, row.middle().y}, 11, pure, focus(ends[1]));
    look = before;
    level = was;
    if (!open)
        huesOf = 0;
    if (changed)
        again();
    return changed;
}
Ui::Slid Ui::slide(Id one, const Box &b, double &value, double from, double to, double step, double stride, bool quiet) {
    Slid s;
    if (enabled)
        stops.push_back(one);
    const auto move = [&](double v) {
        const double next = std::clamp(from + std::round((v - from) / step) * step, from, to);
        if (std::abs(next - value) > .0001) {
            value = next;
            s.changed = true;
        }
    };
    const bool there = over(b) && (!active || active == one);
    if (there && (in.pressed & SCPrimary)) {
        // Taken by the knob it stays under the pointer. Anywhere else it comes there.
        const double at = in.at.x - b.x, x = knobAt(value, from, to, b.w);
        active = focused = one;
        keyed = false;
        took = true;
        grip = std::abs(at - x) < knob * .7 ? at - x : 0;
    }
    if (active == one) {
        move(from + (in.at.x - b.x - grip - knob / 2) / std::max(1., b.w - knob) * (to - from));
        if (in.released & SCPrimary) {
            active = 0;
            s.ended = true;
        }
    }
    if (enabled && focused == one && in.key) {
        const int way = in.key == VK_LEFT || in.key == VK_DOWN ? -1 : in.key == VK_RIGHT || in.key == VK_UP ? 1 : 0;
        if (way) {
            in.key = 0;
            keyed = true;
            move(value + way * step * stride);
            s.ended = true;
        }
    }
    const double was = fade;
    fade *= !enabled || quiet ? .45 : 1;
    const double glow = lit(one, there || active == one), x = b.x + knobAt(value, from, to, b.w), y = b.y + b.h / 2;
    // Faint, they would be seen through each other, so each of them ends where the next one begins.
    const double r = knob / 2 * (1 + .12 * glow), behind = fade < 1 ? std::sqrt(r * r - 25) - .4 : 0;
    const auto part = [&](double from_, double to_, Colour c) {
        clip({from_, y - 6, to_ - from_, 12});
        fill({b.x, y - 5, b.w, 10}, c, 5);
        unclip();
    };
    if (x + behind < b.right())
        part(behind ? x + behind : b.x, b.right(), look.groove());
    if (x - behind > b.x)
        part(b.x, x - behind, look.strong());
    disc({x, y}, r, mix(look.strong(), look.strongLit(), glow));
    if (focus(one))
        focusRing(Box::around({x, y}, knob, knob), knob / 2, 2);
    fade = was;
    if (s.changed)
        again();
    return s;
}
bool Ui::bar(Id one, const Box &b, const wstring &name, const wstring &said, double &value, double from, double to, double step, const wstring &say) {
    if (!look.raised)
        fill(b, look.pale(), std::min(18., b.h * .45));
    const double was = fade;
    if (!enabled)
        fade *= .45;
    const Type t{16, 600};
    words(name, {b.x + barSide, b.y, barName, b.h}, fitted(name, t, barName, .8), look.ink());
    words(said, {b.right() - barSide - barSaid - 8, b.y, barSaid + 8, b.h}, fitted(said, t, barSaid + 8, .85), look.ink(), Side::Right);
    fade = was;
    help(one, b, say);
    return slide(one, {b.x + barSide + barName + barGap, b.y + b.h / 2 - 14, b.w - 2 * barSide - barName - barSaid - 2 * barGap, 28}, value, from, to, step).changed;
}
bool Ui::tile(Id one, const Box &b, const wstring &name, bool &on, const wstring &say) {
    Press s = Press::pale(b.h);
    s.on = on;
    s.corner = std::min(18., b.h * .45);
    const bool fired = press(one, b, s, [&](const Box &at, Colour c) {
        words(name, {at.x + 18, at.y, at.w - 48, at.h}, fitted(name, {16, 600}, at.w - 50, .8), c);
        if (on)
            icon(Icon::Check, {at.right() - 26, at.y + at.h / 2}, 22, look.strong());
    });
    help(one, b, say);
    if (fired) {
        on = !on;
        again();
    }
    return fired;
}
double Ui::scroll(Id one, const Box &b, double length, bool across) {
    auto &r = rolls[one];
    const double most = std::max(0., length - (across ? b.w : b.h));
    if (over(b)) {
        // A wheel that only turns one way moves a row as well.
        const double by = across ? (std::abs(in.across) > std::abs(in.wheel) ? in.across : in.wheel) : in.wheel;
        if (by) {
            r.goal += by;
            in.wheel = in.across = 0;
        }
    }
    r.goal = std::clamp(r.goal, 0., most);
    if (!r.met || reduced || std::abs(r.goal - r.at) < .4)
        r.at = r.goal;
    else {
        r.at += (r.goal - r.at) * (1 - std::exp(-elapsed / .055));
        again();
    }
    r.met = true;
    return std::round(std::clamp(r.at, 0., most) * k) / k;
}
void Ui::reveal(Id one, double from, double to, double room, bool middle) {
    auto &r = rolls[one];
    if (middle)
        r.goal = (from + to - room) / 2;
    else if (from < r.goal)
        r.goal = from;
    else if (to > r.goal + room)
        r.goal = to - room;
}
Box Ui::card(const wstring &title, const Box &area, double w, double h, bool &open, bool ends) {
    level = 1;
    const Box all{0, 0, page->size.wide / k, page->size.high / k};
    covers(all);
    fill(all, with(look.ground(), .76));
    const Box b = Box::around(area.middle(), std::min(w, area.w), std::min(h, area.h));
    if ((in.pressed & SCPrimary) && in.inside && !b.has(in.at) && all.has(in.at))
        open = false;
    if (take(VK_ESCAPE))
        open = false;
    shadow(b, 24, 18, 8, look.dark ? .45 : .18);
    look = look.onCard();
    fill(b, look.card(), 24);
    const Press done = Press::strong(36);
    const double dw = ends ? widthOf(done, L"Done") : -12;
    if (ends && press(id("done"), {b.right() - 20 - dw, b.y + 18, dw, 36}, done, L"Done"))
        open = false;
    words(title, {b.x + 20, b.y + 18, b.w - 52 - dw, 36}, fitted(title, {22, 800}, b.w - 52 - dw, .7), look.ink());
    return {b.x + 20, b.y + 64, b.w - 40, b.h - 64 - 18};
}
} // namespace win
