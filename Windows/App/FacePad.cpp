#include "FaceDesk.hpp"
#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;
void FaceDesk::Cached::draw(Ui &u, const FaceFrame &frame, int feature, Box area, double opacity) {
    if (!art || channel != feature || paper != frame.drawing) {
        const auto dim = FaceArt::dimensions[feature];
        vector<uint8_t> data;
        if (!frame.raster(feature, data)) return;
        for (size_t n = 0; n < data.size(); n += 4) std::swap(data[n], data[n + 2]);
        art = u.art(data.data(), dim.wide, dim.high, dim.wide * 4, 1., 0., 0.);
        paper = frame.drawing;
        channel = feature;
    }
    if (art) u.picture(art.levels.front().picture.get(), area, opacity);
}

void FaceDesk::pad(Ui &u, Box b, bool enlarged) {
    if (!seq.current()) return;
    const bool canEdit = u.enabled && (enlarged == largeInk);
    const bool over = canEdit && u.over(b);
    const Id board = id("face paper", enlarged);
    u.describe(board, b, L"Drawing pad. Drag to draw on this frame.");
    if (over && (u.in.pressed & SCPrimary)) {
        stop();
        captured = seq.start(penColor, width / 1000., opacity / 100., erasing, mirrored);
        if (!captured) room.notice(u, L"No space left on this frame. Undo a stroke or remove a frame.");
        else room.message.clear();
    }
    if (captured && canEdit) {
        vector<InkPoint> points;
        const auto append = [&](Spot p) {
            points.push_back({(p.x - b.x) / b.w, (p.y - b.y) / b.h});
        };
        for (auto p : u.path) append(p);
        append(u.in.at);
        if (!seq.append(points, b.w, b.h)) {
            room.notice(u, L"Drawing limit reached. Remove a stroke or start another frame.");
            captured = false;
            seq.end();
        }
        if (!(u.in.held & SCPrimary)) {
            captured = false;
            seq.end();
        }
        u.again();
    }
    // A local, untextured checkerboard. The horizontal eye guides pass
    // through the two socket centres at one and three quarters of the width.
    u.clip(b);
    const Colour a = light ? Colour{.906f, .879f, .844f, 1} : Colour{.226f, .205f, .276f, 1};
    const Colour c = light ? Colour{.958f, .940f, .913f, 1} : Colour{.264f, .243f, .314f, 1};
    u.fill(b, a);
    const double step = enlarged ? 18 : 13;
    for (int y = 0; y * step < b.h; ++y)
        for (int x = y % 2; x * step < b.w; x += 2)
            u.fill({b.x + x * step, b.y + y * step, step, step}, c);
    const auto guide = light ? with(Look::soot, .35) : with(white, .36);
    for (double x = b.x; x < b.right(); x += 8)
        u.fill({x, b.middle().y - .5, 4, 1}, guide);
    for (double ratio : {.25, .5, .75}) {
        if (seq.channel() != FaceArt::Eyes && ratio != .5) continue;
        for (double y = b.y; y < b.bottom(); y += 8)
            u.fill({b.x + ratio * b.w - .5, y, 1, 4}, guide);
    }
    const auto seqs = seq.indices();
    if (onion && seq.position() > 0)
        ghost.draw(u, seq.frames()[seqs[seq.position() - 1]], seq.channel(), b, .25);
    if (const auto *frame = seq.current()) normal.draw(u, *frame, seq.channel(), b, 1);
    if (over) {
        const double r = std::max(2.5, width * b.h / 2000.);
        for (int i = 0; i <= int(mirrored); ++i) {
            const Spot at{i ? 2 * b.middle().x - u.in.at.x : u.in.at.x, u.in.at.y};
            if (!erasing) u.disc(at, r, with(tone(penColor), i ? .2 : .33));
            if (i) u.dashes(at, r + 1, with(white, .83), 1.3, 3, 3);
            else {
                u.ring(at, r + 1, with(Look::soot, .96), 2.4);
                u.ring(at, r, with(white, .94), 1.25);
            }
        }
    }
    u.unclip();
    u.edge(b, u.look.ink(.29), 1);
}

void FaceDesk::pens(Ui &u, Box b, bool big) {
    const auto tools = row(b, b.y, 31);
    if (button(u, id("ink brush", big), column(tools, 0, 4, 4), L"Brush", Icon::None, !erasing)) erasing = false;
    if (button(u, id("ink erase", big), column(tools, 1, 4, 4), L"Erase", Icon::None, erasing)) erasing = true;
    if (button(u, id("ink mirror", big), column(tools, 2, 4, 4), L"Mirror", Icon::None, mirrored))
        mirrored = !mirrored;
    if (button(u, id("ink trace", big), column(tools, 3, 4, 4), L"Trace", Icon::None, onion, seq.position() > 0,
               L"Show the preceding frame faintly")) onion = !onion;
    if (big == largeInk) room.swatches(u, row(b, b.y + 37, 32));
    if (big && b.w > 455) {
        auto sizes = row(b, b.y + 76, 32);
        slider(u, id("ink width", big), column(sizes, 0, 2, 21), L"Brush size", width, 5, 500, 5);
        slider(u, id("ink opacity", big), column(sizes, 1, 2, 21), L"Opacity", opacity, 0, 100, 1, L"%");
    } else {
        slider(u, id("ink width", big), row(b, b.y + 74), L"Brush size", width, 5, 500, 5);
        slider(u, id("ink opacity", big), row(b, b.y + 107), L"Opacity", opacity, 0, 100, 1, L"%");
    }
}

void FaceDesk::strip(Ui &u, Box b) {
    const auto order = seq.indices();
    const int n = int(order.size()), visible = std::clamp(int((b.w - 63.) / 36.), 3, 9);
    if (!n) return;
    first = std::clamp(first, 0, std::max(0, n - visible));
    if (seq.position() < first) first = seq.position();
    if (seq.position() >= first + visible) first = seq.position() - visible + 1;
    const auto select = [&](int i) {
        stop();
        seq.seek(seq.track(), i);
        u.again();
    };
    if (button(u, id("ink prev"), {b.x, b.y, 28, b.h}, L"", Icon::Previous, false, seq.position() > 0, L"Previous frame"))
        select(seq.position() - 1);
    if (button(u, id("ink next"), {b.right() - 28, b.y, 28, b.h}, L"", Icon::Next, false, seq.position() < n - 1,
               L"Next frame")) select(seq.position() + 1);
    const int count = std::min(visible, n - first);
    const Box seqBox{b.x + 32, b.y, b.w - 64, b.h};
    for (int i = 0; i < count; ++i) {
        const int number = first + i;
        const auto &f = seq.frames()[order[number]];
        const auto name = std::to_wstring(number + 1);
        const Box slot = column(seqBox, i, count, 3);
        if (button(u, id("ink frame", number), slot, name, Icon::None, seq.position() == number, true,
                   L"Frame " + name + L" · " + std::to_wstring(f.ticks) + L" ticks")) select(number);
        if (!f.lines().empty()) {
            const auto col = tone(f.lines().front().color);
            u.disc({slot.x + 7, slot.y + 7}, 2.4, with(col));
        }
    }
}
double FaceDesk::frames(Ui &u, Box b) {
    double y = b.y;
    const auto sequence = seq.indices();
    const bool present = !sequence.empty(), roomLeft = seq.frames().size() < FaceArt::frameLimit;
    const auto insert = [&](bool copy) {
        stop();
        if (!seq.insert(copy)) room.notice(u, L"Remove a frame or shorten a drawing to make space.");
        u.again();
    };
    const auto openTrack = id("ink action");
    const auto name = (seq.track() >= 0 ? L"Move · " : L"") + title(seq.track());
    if (button(u, openTrack, {b.x, y, b.w - 116, 33}, name, Icon::Down, false, true,
               L"Choose an expression or pet action")) {
        stop();
        search.clear();
        u.jump(id("face actions list"), 0);
        room.open(u, CreatorRoom::Menu::FaceMove);
    }
    if (button(u, id("ink loop"), {b.right() - 110, y, 34, 33}, L"", loop ? Icon::Pause : Icon::Play, loop,
               sequence.size() > 1, loop ? L"Pause frames" : L"Loop frames")) {
        const bool play = !loop;
        stop();
        loop = play;
        u.again();
    }
    if (button(u, id("ink new"), {b.right() - 72, y, 34, 33}, L"", Icon::Plus, false, roomLeft, L"Add blank frame"))
        insert(false);
    if (button(u, id("ink copy"), {b.right() - 34, y, 34, 33}, L"", Icon::Copy, false, roomLeft,
               present ? L"Duplicate frame" : L"Copy the first rest frame")) insert(true);
    y += 41;
    if (sequence.size() > 1) {
        strip(u, row(b, y, 29));
        y += 36;
    }
    const auto action = [&](double y) {
        if (button(u, id("ink perform"), row(b, y, 33), reviewing ? L"Stop preview" : L"Preview " + title(seq.track()),
                   reviewing ? Icon::Pause : Icon::Film, reviewing)) {
            const bool on = !reviewing;
            stop();
            reviewing = on;
            u.again();
        }
    };
    if (!seq.current()) {
        label(u, row(b, y, 27), L"Automatic animation", 16, 800);
        y += 34;
        const wstring line = L"The rest drawing follows this action until you add a frame.";
        const double textH = u.high(line, {13.5, 590}, b.w) + 8;
        u.paragraph(line, row(b, y, textH), {13.5, 590}, u.look.soft());
        y += textH + 4;
        if (button(u, id("copy rest"), column(row(b, y), 0, 2), L"Copy rest", Icon::Copy, true, roomLeft)) insert(true);
        if (button(u, id("blank action"), column(row(b, y), 1, 2), L"Start blank", Icon::Plus, false, roomLeft)) insert(false);
        action(y + 42);
        if (!roomLeft) hint(u, row(b, y + 82, 22), L"48 frames in use. Remove one to add another.");
        return y + (roomLeft ? 80 : 107);
    }
    const auto size = FaceArt::dimensions[seq.channel()];
    const double padH = std::min(222., b.w * size.high / size.wide), padW = padH * size.wide / size.high;
    const Box board{b.middle().x - padW * .5, y, padW, padH};
    pad(u, board, false);
    y += padH + 7;
    const auto index = std::to_wstring(seq.position() + 1), total = std::to_wstring(seq.indices().size());
    hint(u, {b.x, y, b.w - 154, 28}, L"Frame " + index + L" of " + total);
    if (button(u, id("ink paper"), {b.right() - 147, y, 59, 28}, light ? L"Dark" : L"Light", Icon::None, false, true,
               L"Switch drawing pad contrast")) light = !light;
    if (button(u, id("ink enlarge"), {b.right() - 83, y, 83, 28}, L"Expand", Icon::Larger)) {
        history();
        largeInk = true;
        room.open(u, CreatorRoom::Menu::FacePad);
    }
    y += 37;
    pens(u, row(b, y, 140), false);
    y += 140;
    int ticks = seq.current()->ticks;
    if (slider(u, id("ink duration"), row(b, y), L"Duration", ticks, 1, 100)) {
        stop();
        if (u.in.held) room.book.begin();
        seq.duration(ticks);
        u.again();
    }
    y += 39;
    const Box commands = row(b, y);
    if (button(u, id("ink earlier"), column(commands, 0, 4, 4), L"Earlier", Icon::None, false, seq.position() > 0))
        stop(), seq.move(-1);
    if (button(u, id("ink later"), column(commands, 1, 4, 4), L"Later", Icon::None, false, seq.position() + 1 < int(seq.indices().size())))
        stop(), seq.move(1);
    if (button(u, id("ink clear"), column(commands, 2, 4, 4), L"Clear", Icon::None, false, !seq.current()->lines().empty()))
        stop(), seq.clear();
    if (button(u, id("ink delete"), column(commands, 3, 4, 4), L"Delete", Icon::None, false,
               seq.track() != SCExpressionNeutral || seq.indices().size() > 1))
        stop(), seq.erase();
    y += 39;
    if (seq.track() != SCExpressionNeutral) {
        if (button(u, id("ink automatic"), row(b, y), L"Restore automatic animation", Icon::Undo)) {
            stop();
            seq.erase(true);
            u.again();
        }
        y += 39;
    }
    action(y);
    y += 40;
    const auto message = seq.track() == SCExpressionNeutral
        ? L"Rest frames move with your pet. Choose another action above to draw its frames."
        : L"Duration sets the time relative to other frames in this action.";
    u.paragraph(message, row(b, y, 69), {13, 570}, u.look.soft());
    return y + u.high(message, {13, 570}, b.w) + 5;
}
} // namespace win
