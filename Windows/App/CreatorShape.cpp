#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"

namespace win {
using namespace workshop;

double CreatorRoom::faceTools(Ui &u, Box b) {
    double y = b.y;
    label(u, row(b, y, 25), L"Shape the face", 17, 840);
    y += 31;
    const wchar_t *names[]{L"Eyes", L"Ears", L"Cheeks", L"Muzzle", L"Nose"};
    for (int i = 0; i < 5; ++i) {
        auto box = i < 3 ? column(row(b, y, 35), i, 3) : column(row(b, y + 41, 35), i - 3, 2);
        if (button(u, id("work feature", i), box, names[i], Icon::None, i == feature)) {
            feature = Feature(i);
            if (view >= 2 || std::abs(yaw) > 1.7) chooseCamera(0);
            camera = Camera::Edit;
            u.again();
        }
    }
    y += 86;
    const wchar_t *tips[] = {
        L"Drag either eye to adjust spacing and height. Both lids and highlights follow.",
        L"Drag an ear sideways to spread the pair. Drag up or down to change the tilt.",
        L"Drag a cheek out to round both sides, or in to bring them closer.",
        L"Drag sideways to adjust width. Drag up or down to change the length.",
        L"Drag the nose up to make it larger, or down to make it smaller."};
    u.paragraph(tips[feature], row(b, y, 59), {13.5, 550}, u.look.soft());
    y += 60;
    auto face = book.design().face;
    const auto control = [&](int n, const wchar_t *name) {
        slider(u, id("work feature slider", n), row(b, y, 36), name, face[n], -100, 100);
        y += 39;
    };
    switch (feature) {
    case Eyes:
        control(FacePlan::Spacing, L"Spacing");
        control(FacePlan::Height, L"Height");
        control(FacePlan::Scale, L"Size");
        break;
    case Ears:
        control(FacePlan::Spread, L"Spread");
        control(FacePlan::Tilt, L"Tilt");
        break;
    case Cheeks: control(FacePlan::Cheeks, L"Fullness"); break;
    case Muzzle:
        control(FacePlan::Width, L"Width");
        control(FacePlan::Length, L"Length");
        break;
    case Nose: control(FacePlan::Nose, L"Size"); break;
    }
    if (face != book.design().face) {
        if (u.in.held) book.begin();
        auto change = book.design();
        change.face = face;
        book.change(std::move(change));
        u.again();
    }
    y += 10;
    u.fill(row(b, y, 1), u.look.ink(.12));
    y += 13;
    label(u, row(b, y, 21), L"Check an expression", 14, 750);
    y += 28;
    for (int i = 0; i < 3; ++i) {
        const wchar_t *names[] = {L"Blink", L"Call", L"Profile"};
        if (button(u, id("work expression", i), column(row(b, y, 35), i, 3), names[i])) {
            if (i == 2) chooseCamera(1);
            else {
                act = 5 + i;
                phase = u.reduced ? .5 : 0;
                moving = true;
                playing = !u.reduced;
            }
            u.again();
        }
    }
    return y + 35;
}

double CreatorRoom::wearTools(Ui &u, Box b) {
    double y = b.y;
    const int mount = book.mount();
    const auto selected = u.segments(id("work mount"), row(b, y, 38),
                                     {L"Hat", L"Glasses", L"Collar", L"Backpack"}, mount - 1);
    if (selected >= 0 && selected + 1 != mount) {
        chooseMount(selected + 1);
        u.again();
    }
    y += 46;
    const Box saved = row(b, y, 32);
    if (button(u, id("work drawer"), column(saved, 0, 2), L"Drawer · " + std::to_wstring(drawer.size()), Icon::Layers,
               false, !drawerError, L"Reuse a saved accessory")) open(u, Menu::Shelf);
    if (button(u, id("work save item"), column(saved, 1, 2), L"Save item", Icon::Plus, false,
               book.part() && !drawerError, L"Save these parts in the drawer")) {
        if (drawer.size() >= CreatorStore::capacity) notice(u, L"The drawer is full. Remove a saved item first.");
        else {
            itemName.clear();
            open(u, Menu::Item);
        }
    }
    y += 43;
    if (drawerError) {
        hint(u, row(b, y, 23), L"Drawer unavailable. Your saved items are safe.");
        y += 26;
    }
    bool hidden = book.finish().coversMount(book.mount());
    if (hidden) {
        u.paragraph(book.part() ? L"An Outfit or Set hides this item. Replace that piece to see your design."
                                : L"An Outfit or Set occupies this slot. Adding a part will ask before replacing it.",
                    row(b, y, 56), {13, 590}, u.look.soft());
        y += 56;
        if (book.part()) {
            if (button(u, id("work uncover"), row(b, y), L"Use my accessory", Icon::Check)) {
                requested = book.item();
                replace = true;
                open(u, Menu::Conflict);
            }
            y += 40;
        }
    }
    label(u, row(b, y, 25), L"Add a part", 16, 820);
    hint(u, {b.x + 120, y, b.w - 120, 25}, std::to_wstring(book.design().parts.size()) + L" / 24", Side::Right);
    y += 29;
    const auto item = book.item();
    const bool base = std::any_of(item.begin(), item.end(), [](const auto &p) { return !p.shape; });
    for (int i = 0; i < 8; ++i) {
        const auto box = column(row(b, y + i / 4 * 37, 32), i % 4, 4, 4);
        const auto key = id("work shape", i);
        const auto c = tone(CreatorBook::newPart(book.mount(), i).color);
        u.describe(key, box, wstring(!i && base ? L"Select " : L"Add ") + shapes[i]);
        if (u.press(key, box, {Press::Pale, box.h, 3, 12.5, 700, false, false, 9}, [&](Box slot, Colour fg) {
                auto col = with(c);
                const Spot at{slot.x + 12, slot.middle().y};
                if (i == SCWearStar || i == SCWearHeart || i == SCWearBow || !i)
                    u.icon(i == SCWearStar ? Icon::Sparkle : i == SCWearHeart ? Icon::Heart :
                           i == SCWearBow ? Icon::Shirt : Icon::Layers, at, 13, !i && base ? fg : col);
                else if (i == SCWearBand || i == SCWearPanel) {
                    u.fill(Box::around(at, 13, i == SCWearBand ? 5 : 10), col, 3);
                    u.edge(Box::around(at, 13, i == SCWearBand ? 5 : 10), u.look.ink(.15), 1, 3);
                } else {
                    u.disc(at, 6, col);
                    u.ring(at, 6, u.look.ink(.2), 1);
                    if (i == SCWearBead) u.disc(at + Spot{-1.7, -2}, 1.5, with(white));
                }
                const Box name{slot.x + 21, slot.y, slot.w - 24, slot.h};
                u.words(shapes[i], name, u.fitted(shapes[i], {12.5, 690}, name.w, .77), fg);
            })) {
            if (!i && base) {
                for (int k : book.indices())
                    if (!book.design().parts[k].shape) book.select(k);
            } else add(u, {CreatorBook::newPart(book.mount(), i)});
            u.again();
        }
    }
    y += 83;
    u.fill(row(b, y, 1), u.look.ink(.12));
    y += 11;
    if (!book.part()) {
        label(u, row(b, y, 24), wstring(L"Build a ") + (book.mount() == SCWearGlasses ? L"pair of glasses" :
              book.mount() == SCWearCollar ? L"collar" : book.mount() == SCWearBackpack ? L"backpack" : L"hat"), 16);
        u.paragraph(L"Start with Base for a fitted piece, or add a decoration on its own. Drag it on the pet to adjust placement.",
                    row(b, y + 32, 91), {14, 530}, u.look.soft());
        return y + 128;
    }

    const auto parts = book.indices();
    const int count = int(parts.size());
    const int chosen = int(std::find(parts.begin(), parts.end(), book.selected()) - parts.begin());
    const auto selectPart = [&](int n) {
        book.select(parts[(chosen + n + count) % count]);
        u.again();
    };
    if (button(u, id("work previous part"), {b.x, y, 31, 31}, L"", Icon::Previous, false, count > 1, L"Previous part"))
        selectPart(-1);
    if (button(u, id("work next part"), {b.right() - 69, y, 31, 31}, L"", Icon::Next, false, count > 1, L"Next part"))
        selectPart(1);
    const auto current = *book.part();
    label(u, {b.x + 38, y, b.w - 112, 31},
          std::to_wstring(chosen + 1) + L" / " + std::to_wstring(count) + L"   " + shapes[current.shape], 15, 800, Side::Middle);
    if (button(u, id("work remove part"), {b.right() - 32, y, 32, 31}, L"", Icon::Bin, false, true, L"Remove selected part")) {
        book.deletePart();
        u.again();
        return y + 34;
    }
    y += 40;
    swatches(u, row(b, y, 34));
    y += 41;
    auto part = *book.part();
    const wchar_t *names[] = {L"Across", L"Lift", L"Depth", L"Size", L"Rotate"};
    int *values[] = {&part.x, &part.y, &part.depth, &part.size, &part.tilt};
    for (int i = 0; i < 5; ++i) {
        slider(u, id("work part slider", i), row(b, y), names[i], *values[i], i == 3 ? 50 : i == 4 ? -180 : -100,
               i == 3 ? 160 : i == 4 ? 180 : 100, 1, i == 3 ? L"%" : i == 4 ? L"°" : L"");
        y += 33;
    }
    if (part != *book.part()) {
        if (u.in.held) book.begin();
        book.replacePart(part);
        u.again();
    }
    y += 6;
    const bool decorator = part.shape != SCWearBase;
    const auto operations = row(b, y, 32);
    if (button(u, id("work copy part"), column(operations, 0, 4, 4), L"Copy", Icon::None, false, decorator && !hidden)) {
        if (!book.duplicate(false)) notice(u, L"Remove a part to make room.");
    }
    if (button(u, id("work mirror part"), column(operations, 1, 4, 4), L"Mirror", Icon::None, false, decorator && !hidden)) {
        if (!book.duplicate(true)) notice(u, L"Remove a part to make room.");
        else if (part.x == 0 && part.tilt == 0) notice(u, L"Centered pair. Drag the new part to move it.");
    }
    int rank = 0, layers = 0;
    for (int i : parts)
        if (book.design().parts[i].shape) {
            if (i < book.selected()) ++rank;
            ++layers;
        }
    if (button(u, id("work part back"), column(operations, 2, 4, 4), L"Behind", Icon::None, false, decorator && rank > 0))
        book.movePart(-1);
    if (button(u, id("work part front"), column(operations, 3, 4, 4), L"In front", Icon::None, false, decorator && rank + 1 < layers))
        book.movePart(1);
    y += 37;
    hint(u, row(b, y, 22), decorator ? L"Later decorations sit in front where they overlap." :
         L"The base sits behind every decoration.", Side::Middle);
    return y + 22;
}
} // namespace win
