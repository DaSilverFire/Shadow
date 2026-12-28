// A sleeping pet keeps breathing while the picture above him runs through one short dream.
// The miniatures come directly from DreamTiles.swift. The movements match Dreams.swift.
#include "Dreams.hpp"

namespace win {
Dream DreamPicker::next(SCSpecies species, std::mt19937 &rng) {
    if (family != species) {
        bag.clear();
        previous.reset();
        family = species;
    }
    if (bag.empty()) {
        switch (family) {
        case SCSpeciesCount:
        case SCSpeciesCat: bag = {Dream::Fish, Dream::Yarn, Dream::Mouse, Dream::Butterfly}; break;
        case SCSpeciesDog: bag = {Dream::Bone, Dream::Ball, Dream::Disc, Dream::Butterfly}; break;
        case SCSpeciesFox: bag = {Dream::Berry, Dream::Mouse, Dream::Ball, Dream::Butterfly}; break;
        case SCSpeciesRedPanda: bag = {Dream::Bamboo, Dream::Butterfly, Dream::Ball, Dream::Mouse}; break;
        case SCSpeciesRaccoon: bag = {Dream::Apple, Dream::Yarn, Dream::Disc, Dream::Ball}; break;
        case SCSpeciesOtter: bag = {Dream::Fish, Dream::Ball, Dream::Butterfly, Dream::Disc}; break;
        case SCSpeciesFerret: bag = {Dream::Mouse, Dream::Yarn, Dream::Disc, Dream::Butterfly}; break;
        case SCSpeciesSquirrel: bag = {Dream::Apple, Dream::Butterfly, Dream::Ball, Dream::Yarn}; break;
        case SCSpeciesSkunk: bag = {Dream::Butterfly, Dream::Apple, Dream::Yarn, Dream::Disc}; break;
        case SCSpeciesHamster: bag = {Dream::Apple, Dream::Ball, Dream::Yarn, Dream::Disc}; break;
        case SCSpeciesGuineaPig: bag = {Dream::Carrot, Dream::Apple, Dream::Butterfly, Dream::Ball}; break;
        case SCSpeciesWolf: bag = {Dream::Disc, Dream::Ball, Dream::Mouse, Dream::Fish}; break;
        case SCSpeciesBear: bag = {Dream::Fish, Dream::Apple, Dream::Butterfly, Dream::Ball}; break;
        case SCSpeciesRabbit: bag = {Dream::Carrot, Dream::Butterfly, Dream::Yarn, Dream::Ball}; break;
        }
        std::shuffle(bag.begin(), bag.end(), rng);
        if (!previous && std::bernoulli_distribution(.5)(rng)) {
            // The ferret dreams only of toys.
            if (auto treat = std::find_if(bag.begin(), bag.end(), food); treat != bag.end())
                std::iter_swap(treat, bag.end() - 1);
        } else if (bag.back() == previous)
            std::swap(bag.front(), bag.back());
    }
    previous = bag.back();
    bag.pop_back();
    return *previous;
}

std::optional<DreamLayout> DreamLayout::fit(SCPoint head, SCPoint root, double tile, SCDisplay b, double scale) {
    if (tile <= 0 || scale <= 0 || b.width <= 50 * scale || b.height <= 50 * scale ||
        head.x < b.left || head.y < b.top || head.x >= b.left + b.width || head.y >= b.top + b.height)
        return {};
    const double w = std::min({78 * scale, std::max(36 * scale, tile * .345), b.width * .58, b.height * .63});
    const double mx = .56 * w + 3 * scale, my = .48 * w + 5 * scale;
    if (2 * mx >= b.width || 2 * my >= b.height)
        return {};
    const double x = std::max(w * .6, tile * .24), y = std::max(w * .94, tile * .377), out = std::max(w * 1.04, tile * .415);
    const double right = std::max(out, root.x + .29 * tile + w * .55 - head.x);
    const double left = std::min(-out, root.x - .29 * tile - w * .55 - head.x);
    const SCPoint options[] = {{x, y}, {-x, y}, {0, 1.12 * y}, {out, .62 * y}, {-out, .62 * y},
                               {right, .22 * y}, {left, .22 * y}, {.65 * out, -y}, {-.65 * out, -y}};
    double best = INFINITY;
    DreamLayout layout;
    for (size_t i = 0; i < std::size(options); i++) {
        const auto offset = options[i];
        const double u = std::clamp(head.x + offset.x, b.left + mx, b.left + b.width - mx);
        const double v = std::clamp(head.y - offset.y, b.top + my, b.top + b.height - my);
        if (std::hypot(u - head.x, v - head.y) <= .185 * tile + .52 * w)
            continue;
        // Score clearance of the sleeping body, then displacement and which side has more room.
        const double dw = std::min(u + w * .5, root.x + tile * .29) - std::max(u - w * .5, root.x - tile * .29);
        const double dh = std::min(v + w * .39, root.y + tile * .076) - std::max(v - w * .39, root.y - tile * .359);
        const double price = std::hypot(u - head.x - offset.x, v - head.y + offset.y) + i * .075 * w + (offset.y < 0 ? w * 1.30 : 0)
                           + std::max(0., dw) * std::max(0., dh) / w * 7;
        if (price < best)
            best = price, layout.center = {u - head.x, head.y - v};
    }
    if (!std::isfinite(best))
        return {};
    const auto p = layout.center;
    const double length = std::hypot(p.x, p.y), air = length - w * .38;
    layout.unit = w / 120;
    layout.rise = p.y < tile * .16 ? std::clamp(head.y - b.top - 10 * scale, 0., .137 * tile) : 0;
    layout.direction = {p.x / length, p.y / length};
    layout.bead1 = std::min(air * .75, std::max(.195 * tile, air * .67));
    layout.bead2 = (layout.bead1 + air) * .5;
    layout.drop = std::clamp(tile * .00140, .145 * scale, .35 * scale);
    return layout;
}

void Dreams::stop() {
    next = -1;
    subject.reset();
    mouth.reset();
    pictures.clear();
}
void Dreams::update(const Cat &cat, SCPortrait &p, const SCOutput &f, SCDisplay b, double scale, double now, bool allowed) {
    if (!allowed || f.clip != SCSleep || f.breath <= 0 || p.boneCount < 7) {
        if (next >= 0)
            stop();
        return;
    }
    if (serial != cat.serial || display.left != b.left || display.top != b.top || display.width != b.width || display.height != b.height) {
        stop();
        display = b;
        serial = cat.serial;
        jaw = {};
    }
    const auto seconds = [&](double from, double to) { return std::uniform_real_distribution<double>(from, to)(rng); };
    if (next < 0)
        next = now + seconds(7, 15);
    if (active() && now >= end) {
        subject.reset();
        pictures.clear();
        mouth.reset();
    }
    head = {f.anchor.x + p.head.x, f.anchor.y + p.head.y};
    if (now >= next) {
        next = now + seconds(20, 42);
        if (const auto room = DreamLayout::fit(head, f.anchor, p.span * 4.76, b, scale)) {
            layout = *room;
            start = now;
            end = start + seconds(6.2, 8.6);
            next += end - start;
            subject = picker.next(cat.movement(), rng);
            if (food(*subject) && !jaw[3])
                jaw = mouthRest(cat);
            note("sleeping dream %d", int(*subject));
        }
    }
    if (!subject)
        return;
    mouth = food(*subject) ? projectFace(p, f.anchor, jaw) : std::nullopt;
    t = std::clamp((now - start) / (end - start), 0., 1.);
    const double snores = 1 - ramp(0, .028, t) + ramp(.957, 1, t);
    for (int i = 0; i < p.markCount; i++)
        if (p.marks[i].kind == SCMarkSnooze)
            p.marks[i].alpha *= snores;
}

SCDisplay Dreams::bounds() const {
    const double r = layout.unit * 72;
    return {head.x + layout.center.x - r, head.y - layout.center.y - r, 2 * r, 2 * r};
}
int Dreams::frame(Dream d, double phase) {
    if (d == Dream::Fish) {
        constexpr int poses[] = {0, 1, 2, 3, 2, 1, 0, 4, 5, 4};
        return poses[std::clamp(int(std::fmod(phase * 6, 1.) * 10), 0, 9)];
    }
    return d == Dream::Butterfly ? int(std::lround(2.5 - 2.5 * std::cos(phase * 13 * pi))) : 0;
}
ID2D1Bitmap1 *Dreams::art(Studio &studio, const wstring &name) {
    if (const auto i = pictures.find(name); i != pictures.end())
        return i->second.get();
    const auto file = Resource::find((L"DREAM_" + name).c_str(), L"PNG");
    int w = 0, h = 0;
    const auto pixels = decode(file, w, h);
    auto &picture = pictures[name];
    if (!pixels.empty()) {
        const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        studio.pen()->CreateBitmap({UINT32(w), UINT32(h)}, pixels.data(), UINT32(w * 4), &how, picture.put());
    }
    return picture.get();
}
void Dreams::draw(Studio &studio, const Place &place) {
    if (!subject)
        return;
    const Dream kind = *subject;
    const auto &l = layout;
    const double u = l.unit, w = 2 * pi * t;
    const double a = ramp(.075, .155, t) * (1 - ramp(.87, .956, t));
    const double bounce = .085 * std::exp(-std::pow((t - .156) / .024, 2)) - .027 * std::exp(-std::pow((t - .202) / .028, 2));
    const double size = std::max(.01, .23 + .77 * a + bounce) * u;
    const double x = l.center.x + u * 1.8 * std::sin(w - .5);
    const double y = l.center.y + u * 3.7 * std::sin(1.82 * w - .3) - (1 - a) * u * 14;
    const double alpha = ramp(.075, .117, t) * (1 - ramp(.913, .956, t));
    auto *pen = studio.pen();
    D2D1_MATRIX_3X2_F was;
    pen->GetTransform(&was);
    const auto part = [&](const wstring &name, SCPoint origin, double dx, double dy, double width, double height, double angle, double opacity) {
        if (opacity < .001)
            return;
        auto *bitmap = art(studio, name);
        if (!bitmap)
            return;
        // Local offsets are measured up from the head. Direct2D measures down from the window's top.
        const auto center = place({origin.x + dx, origin.y - dy});
        pen->SetTransform(D2D1::Matrix3x2F::Rotation(float(-angle * 180 / pi)) * D2D1::Matrix3x2F::Translation(center.x, center.y));
        const D2D1_RECT_F box{-float(width * .5), -float(height * .5), float(width * .5), float(height * .5)};
        pen->DrawBitmap(bitmap, &box, float(opacity), D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC, nullptr, nullptr);
    };
    for (bool first : {true, false}) {
        const double f = first ? ramp(.031, .078, t) * (1 - ramp(.893, .937, t)) : ramp(.055, .106, t) * (1 - ramp(.911, .952, t));
        const double distance = (first ? l.bead1 : l.bead2) - (1 - f) * u * 6;
        const double across = (first ? -1 : 1) * u * (3 + 1.4 * std::sin(w * 1.82));
        const double side = 24 * u * (first ? .45 : .72) * (.18 + .82 * f);
        part(L"PEARL", head, distance * l.direction.x - across * l.direction.y,
             distance * l.direction.y + across * l.direction.x + std::sin(w * 1.82) * u + l.rise * (first ? 1 : .65), side, side, 0, f);
    }
    part(L"CLOUD", head, x, y, size * 120, size * 96, 0, alpha);
    const double visible = alpha * ramp(.098, .133, t) * (1 - ramp(.88, .937, t));
    double dx = 0, dy = 0, angle = 0, sx = 1, sy = 1;
    switch (kind) {
    case Dream::Fish:
        dx = -1 + 3.4 * std::sin(2 * w);
        dy = .6 + 3 * std::sin(w * 2.6);
        angle = .11 * std::cos(2.6 * w);
        break;
    case Dream::Yarn:
        dx = -1 + std::sin(w * 1.9) * 7;
        angle = -dx / 27;
        dy = .5 + 1.6 * std::abs(std::sin(w * 2.4));
        break;
    case Dream::Mouse:
        dx = -5 * std::sin(2 * w);
        dy = -5 + 8 * std::pow(std::max(0., std::sin(3.8 * w)), 2);
        angle = -.11 * std::cos(w * 3.8);
        break;
    case Dream::Butterfly:
        dx = 7 * std::cos(1.75 * w);
        dy = 2 + 5 * std::sin(2.3 * w);
        angle = .14 * std::cos(2 * w);
        break;
    case Dream::Bone:
        angle = .32 + .11 * std::sin(2.4 * w);
        dy = 1.7 + 2.8 * std::cos(2.4 * w);
        sx = sy = .94 + .04 * std::sin(2.4 * w);
        break;
    case Dream::Ball: {
        const double f = std::fmod(t * 3.8 + .18, 1.), h = 4 * f * (1 - f);
        dx = 7 * std::sin(1.5 * w);
        dy = -7 + 14 * h;
        sx = .91 + .13 * (1 - ramp(0, .21, h));
        sy = .92 - .2 * (1 - ramp(0, .21, h));
        angle = -1.5 * w;
        break;
    }
    case Dream::Carrot: {
        const double nudge = std::pow(std::max(0., std::sin(3 * w)), 4);
        angle = -.18 + .15 * std::sin(2.25 * w) + .12 * nudge;
        dx = 1.1 + 3.1 * nudge;
        dy = 1.7 * std::cos(2.25 * w) + 2.5 * nudge;
        break;
    }
    case Dream::Berry:
        dx = -3.5 * std::sin(1.3 * w);
        dy = 3.2 * std::cos(2.1 * w);
        angle = .21 * std::sin(1.7 * w);
        sx = 1 + .072 * std::sin(3.2 * w);
        sy = 2 - sx;
        break;
    case Dream::Bamboo: {
        const double bend = std::sin(2.4 * w);
        angle = -.08 + .21 * bend;
        dx = -3.2 * bend;
        dy = 1.3 + 2.2 * std::cos(4.8 * w);
        break;
    }
    case Dream::Apple: {
        const double roll = std::sin(1.8 * w);
        dx = 6 * roll;
        dy = 1.75 - 2.15 * roll * roll;
        angle = -.32 * roll;
        break;
    }
    case Dream::Disc:
        dx = 5 * std::sin(2 * w);
        dy = 1 + 6 * std::sin(2 * w + .45);
        sy = .88 + .25 * std::cos(3.5 * w);
        angle = .2 * std::cos(2 * w);
        break;
    }
    constexpr const wchar_t *names[] = {L"FISH", L"YARN", L"MOUSE", L"BUTTERFLY", L"BONE", L"BALL", L"DISC", L"CARROT", L"BERRY", L"BAMBOO", L"APPLE"};
    constexpr double sizes[] = {88, 74, 84, 80, 78, 69, 84, 79, 73, 86, 74};
    const double side = sizes[int(kind)] * size;
    part(names[int(kind)] + std::to_wstring(frame(kind, t)), head, x + size * dx, y + size * dy, side * sx, side * sy, angle, visible);
    if (kind == Dream::Fish) {
        const double age = std::fmod(3.4 * t + .65, 1.), air = 12 * size * (.38 + .36 * age);
        part(L"BREATH", head, x + (dx - 34 - 2 * std::sin(age * pi)) * size, y + (dy + 2 + 19 * age) * size, air, air, angle, visible * std::sin(pi * age));
    }
    const double glimmer = std::pow(std::max(0., std::cos(3 * w + .25)), 2), light = (.38 + .43 * glimmer) * size;
    part(L"GLINT", head, x + 34 * size, y + 18 * size, 24 * light, 26 * light, std::sin(w * 3) * .28, alpha * glimmer);
    if (mouth) {
        const double wet = ramp(.187, .39, t) * (1 - ramp(.757, .855, t));
        const double wide = l.drop * (.25 + .75 * std::sqrt(wet));
        const double high = l.drop * (.02 + wet * (.96 + .10 * std::cos(3.6 * w) + .14 * ramp(.57, .74, t)));
        const double swing = .12 * std::sin(3.6 * w - 1.2);
        part(L"DROPLET", *mouth, std::sin(swing) * high * 15, -std::cos(swing) * high * 15,
             22 * wide, 36 * high, swing, ramp(.19, .25, t) * (1 - ramp(.81, .855, t)));
    }
    pen->SetTransform(was);
}
} // namespace win
