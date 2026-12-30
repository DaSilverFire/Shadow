#include "CreatorRoom.hpp"
#include "FaceDesk.hpp"
#include "CreatorControls.hpp"

namespace win {
using namespace workshop;
namespace {
void stampImage(Ui &u, int shape, Spot o, double r, Colour color) {
    if (shape == 1) {
        u.icon(Icon::Heart, o, r * 2., color);
        return;
    }
    vector<Spot> points;
    constexpr auto pi = BrushMark::pi;
    if (shape == 2) {
        for (int i = 0; i < 10; ++i) {
            const double t = i * pi / 5., length = r * (i % 2 ? .48 : 1.);
            points.push_back({o.x + std::sin(t) * length, o.y - std::cos(t) * length});
        }
    } else {
        for (int i = 0; i <= 26; ++i) {
            const double a = (.03 + i * 1.47 / 26.) * pi;
            points.push_back({o.x + std::cos(a) * r, o.y + std::sin(a) * r});
        }
        for (int i = 0; i <= 26; ++i) {
            const double a = (1.24 - i * 1. / 26.) * pi;
            points.push_back({o.x + (.51 + std::cos(a) * .72) * r, o.y + (-.445 + std::sin(a) * .72) * r});
        }
    }
    u.shape(points, color);
}
}
void CreatorRoom::chooseTool(Tool next) {
    if (tool == next) {
        camera = Camera::Edit;
        return;
    }
    if (brush.shape) savedStamp = brush.radius;
    else if (tool != Sample) savedBrush = brush.radius;
    if (next < Heart) book.end();
    tool = next;
    camera = Camera::Edit;
    fullLook = false;
    brush.shape = next >= Heart ? int(next) - int(Heart) + 1 : 0;
    brush.erase = next == Erase;
    brush.softness = next == Soft ? .82 : next == Erase ? .21 : .041;
    brush.radius = brush.shape ? savedStamp : savedBrush;
    if (!brush.shape) brush.angle = 0;
    message.clear();
    updateStamp();
}
void CreatorRoom::updateStamp() {
    if (book.stamping() >= 0) book.setStamp(brush, topology);
}
void CreatorRoom::pickStamp(int i) {
    if (i < 0 || i >= int(book.design().dabs.size())) return;
    const auto m = book.design().dabs[i];
    if (m.shape && !m.erase && book.setStamp(m, topology, i)) {
        brush = m;
        tool = Tool(Heart + m.shape - 1);
        camera = Camera::Edit;
        fullLook = false;
    }
}
void CreatorRoom::setColor(Ui &u, int color) {
    if (editingDetail()) tintDetail(u, color);
    else if (paintingItem()) {
        decalColor = color;
        if (!placing && book.decal()) {
            auto m = *book.decal();
            m.color = color;
            book.replaceDecal(m);
        }
    } else if (editor->active()) editor->setColor(u, color);
    else if (mode == Wearables) {
        if (auto selected = book.part()) {
            auto part = *selected;
            part.color = color;
            book.replacePart(part);
        }
    } else {
        if (tool == Sample || tool == Erase) chooseTool(Hard);
        brush.color = color;
        updateStamp();
    }
    u.again();
}
void CreatorRoom::swatches(Ui &u, Box line) {
    constexpr int palette[] = {0xfffdf5, 0xffe9ba, 0xf8bc39, 0xf78551, 0xe85271, 0xb698eb, 0x4bb39c, 0x243d69, 0x201a28};
    constexpr const wchar_t *names[] = {L"White", L"Cream", L"Gold", L"Apricot", L"Rose", L"Lilac", L"Mint", L"Navy", L"Ink"};
    const int currentColor = editingDetail() ? detailColor() : paintingItem() ? decalColor :
                             editor->active() ? editor->color() :
                             mode == Wearables && book.part() ? book.part()->color : brush.color;
    const auto swatch = tone(currentColor);
    const double step = (line.w - 42) / std::size(palette);
    int chosen = -1;
    vector<Box> boxes;
    for (int i = 0; i < int(std::size(palette)); ++i) {
        boxes.push_back({line.x + i * step, line.y, step, line.h});
        if (palette[i] == currentColor) chosen = i;
    }
    const auto key = id("work colors");
    const int pick = u.choice(key, boxes, chosen, [&](int i, const Box &b, bool on, double lit, bool focus) {
        const auto sub = Ui::choiceKey(key, i);
        const auto center = b.middle();
        const auto col = tone(palette[i]);
        const double radius = std::min(13., step * .391) + lit * 1.2;
        u.disc(center, radius, with(col));
        u.ring(center, radius, u.look.ink(.17), 1.);
        if (on) {
            u.ring(center, radius + 2.5, u.look.strong(), 1.6);
            u.icon(Icon::Check, center, 12, with(Look::light(col) < .33 ? white : Look::soot));
        }
        if (focus) u.focusRing(Box::around(center, 2 * radius, 2 * radius), radius, 1.5);
        u.describe(sub, b, names[i], Ui::Role::Option, on, key);
    }, {std::begin(names), std::end(names)});
    if (pick != chosen && pick >= 0) setColor(u, palette[pick]);
    const Box at{line.right() - 36, line.middle().y - 16, 36, 32};
    const Id colorKey = id("work color well");
    u.describe(colorKey, at, L"Mix a custom color");
    if (u.press(colorKey, at, {Press::Pale, 32, 0, 14, 700, false, false, 9}, [&](Box box, Colour) {
            u.fill(box.in(3), with(swatch), 7);
            u.edge(box.in(3), u.look.ink(.2), 1, 7);
            u.icon(Icon::Palette, box.middle(), 16, with(Look::light(swatch) < .33 ? white : Look::soot));
        })) {
        hue = swatch;
        well = at;
        ++paletteSession;
        if (mode == Wearables || editor->active() || editingDetail()) book.begin();
        open(u, Menu::Color);
    }
    u.help(colorKey, at, L"Mix a custom color");
}

double CreatorRoom::paintTools(Ui &u, Box b) {
    double y = b.y;
    if (mismatch()) {
        label(u, row(b, y), L"Paint is safely set aside", 17, 840);
        u.paragraph(L"The surface of this body has changed. Restore the original body to see your paint, or export it before starting over.",
                    row(b, y + 40, 132), {14, 580}, u.look.soft());
        if (button(u, id("work clear mismatch"), row(b, y + 174), L"Clear paint from this draft")) open(u, Menu::Clear);
        return y + 210;
    }
    const bool stamping = book.stamping() >= 0;
    const Box tools = row(b, y, 38);
    constexpr const wchar_t *names[] = {L"Brush", L"Soft", L"Erase", L"Pick"};
    for (int i = 0; i < 4; ++i) {
        const auto box = column(tools, i, 4, 4);
        if (button(u, id("work brush", i), box, names[i], Icon::None, int(tool) == i)) {
            chooseTool(Tool(i));
            u.again();
        }
    }
    y += 45;
    const Box stamps = row(b, y, 34);
    const wchar_t *labels[] = {L"Heart", L"Star", L"Moon"};
    for (int i = 0; i < 3; ++i) {
        const auto slot = column(stamps, i, 3, 5);
        const auto key = id("work stamp", i);
        const bool selected = int(tool) == Heart + i;
        u.describe(key, slot, wstring(labels[i]) + L" stamp", Ui::Role::Option, selected);
        if (u.press(key, slot, {selected ? Press::Strong : Press::Pale, slot.h, 5, 13, 730, false, false, 10},
                    [&](const Box &r, Colour fg) {
                        stampImage(u, i + 1, {r.middle().x - 22, r.middle().y}, 9, fg);
                        u.words(labels[i], r.moved(10, 0), {13, 710}, fg, Side::Middle);
                    })) {
            chooseTool(Tool(Heart + i));
            u.again();
        }
    }
    y += 45;
    swatches(u, row(b, y, 34));
    y += 40;
    const bool stampMode = brush.shape > 0;
    int radius = int(std::lround(brush.radius * 1000.)), opacity = int(std::lround(brush.opacity * 100.));
    if (slider(u, id("work radius"), row(b, y), L"Size", radius, 8, 450)) {
        brush.radius = radius / 1000.;
        updateStamp();
    }
    y += 35;
    if (slider(u, id("work opacity"), row(b, y), L"Opacity", opacity, 0, 100, 1, L"%")) {
        brush.opacity = opacity / 100.;
        updateStamp();
    }
    y += 35;
    if (stampMode) {
        int angle = int(std::lround(brush.angle * 180 / BrushMark::pi));
        if (slider(u, id("work angle"), row(b, y), L"Rotate", angle, -180, 180, 1, L"°")) {
            brush.angle = angle * BrushMark::pi / 180.;
            updateStamp();
        }
        y += 35;
    }
    const auto mirror = id("work mirror");
    u.describe(mirror, {b.x, y + 2, 118, 30}, L"Mirror", Ui::Role::Check, brush.mirror);
    if (u.toggle(mirror, {b.x, y + 17}, L"Mirror", {14, 720}, brush.mirror)) updateStamp();
    if (button(u, id("work dress"), {b.right() - 145, y + 1, 145, 31},
               fullLook ? L"Back to paint" : L"Show outfit", Icon::Shirt, fullLook)) {
        fullLook = !fullLook;
        u.again();
    }
    y += 43;
    if (stamping && book.stamping() >= 0) {
        const auto at = row(b, y, 34);
        if (button(u, id("work stamp remove"), {b.x, y, 37, 34}, L"", Icon::Bin, false, true, L"Remove stamp"))
            book.removeStamp();
        if (button(u, id("work stamp cancel"), {b.x + 42, y, 79, 34}, L"Cancel")) book.cancel();
        if (button(u, id("work stamp apply"), {b.x + 127, y, at.w - 127, 34}, L"Apply stamp", Icon::Check, true))
            book.end();
        y += 44;
    }
    u.fill(row(b, y, 1), u.look.ink(.11));
    y += 6;
    const int active = book.layer();
    int counts[CreatorDesign::layers]{};
    int previous = -1;
    for (int i = 0; i < int(book.design().dabs.size()); ++i) {
        const auto &m = book.design().dabs[i];
        ++counts[m.layer];
        if (m.layer == active && m.shape && !m.erase) previous = i;
    }
    label(u, row(b, y, 25), L"Layers", 15, 810);
    hint(u, {b.x + 75, y, b.w - 75, 25}, L"1 is the base  ·  4 is on top", Side::Right);
    y += 30;
    const Box slots{b.x, y, b.w - 115, 34};
    for (int i = 0; i < CreatorDesign::layers; ++i) {
        const auto at = column(slots, i, CreatorDesign::layers, 4);
        if (button(u, id("work layer", i), at, std::to_wstring(i + 1), Icon::None, active == i,
                   true, L"Layer " + std::to_wstring(i + 1) + L" · " + std::to_wstring(counts[i]) + L" marks"))
            book.layer(i);
        if (counts[i]) u.disc({at.right() - 7, at.y + 7}, 2.3, active == i ? u.look.onStrong() : u.look.ink(.62));
    }
    if (button(u, id("work lower"), {b.right() - 110, y, 34, 34}, L"", Icon::Down, false, active > 0, L"Move layer down"))
        book.shiftLayer(-1);
    if (button(u, id("work raise"), {b.right() - 72, y, 34, 34}, L"", Icon::Up, false, active < 3, L"Move layer up"))
        book.shiftLayer(1);
    if (button(u, id("work clear"), {b.right() - 34, y, 34, 34}, L"", Icon::Bin, false, counts[active] > 0, L"Clear layer"))
        open(u, Menu::Clear);
    y += 41;
    const auto read = std::to_wstring(book.design().dabs.size()) + L" / 4096 marks";
    hint(u, {b.x, y, b.w - 126, 29}, read);
    if (previous >= 0 && book.stamping() < 0 &&
        button(u, id("work stamp edit"), {b.right() - 124, y, 124, 29}, L"Edit last stamp")) {
        pickStamp(previous);
        u.again();
    }
    return y + 31;
}
} // namespace win
