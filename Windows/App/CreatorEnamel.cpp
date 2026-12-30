#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;
namespace {
constexpr const wchar_t *stamps[]{L"Dot", L"Heart", L"Star", L"Stripe"};
void symbol(Ui &u, Spot center, int shape, Colour color) {
    if (shape == 0)
        u.disc(center, 5.5, color);
    else if (shape == 3)
        u.fill(Box::around(center, 14, 5), color, 2);
    else
        u.icon(shape == 1 ? Icon::Heart : Icon::Sparkle, center, 14, color);
}
} // namespace

void CreatorRoom::wearPages(Ui &u, Box area) {
    const Box header{area.x, area.y, area.w - 7, 36};
    const int mount = u.segments(id("work mount"), header, {L"Hat", L"Glasses", L"Collar", L"Backpack"},
                                 book.mount() - 1);
    if (mount >= 0 && mount + 1 != book.mount()) {
        chooseMount(mount + 1);
        u.jump(id("work list", Wearables), 0);
        u.jump(id("enamel list"), 0);
        u.again();
    }
    const int page = u.segments(id("accessory tabs"), header.moved(0, 42),
                                {L"Build", L"Paint", L"Motion"}, int(accessory));
    if (page >= 0 && page != int(accessory)) {
        book.end();
        accessory = AccessoryTab(page);
        camera = Camera::Edit;
        drag = Drag::None;
        message.clear();
        if (paintingItem()) {
            placing = !book.decal();
            if (book.decal())
                editDecal(book.selectedDecal());
        }
        u.again();
    }
    area.y += 85;
    area.h -= 85;
    const bool build = accessory == AccessoryTab::Build, paint = paintingItem();
    const Id key = build ? id("work list", Wearables) : paint ? id("enamel list") : id("bounce list");
    double &height = build ? listSize[Wearables] : paint ? enamelHeight : motionHeight;
    MakerList list(u, key, build ? lastFocus : paint ? enamelFocus : motionFocus, area, height);
    const Box b = list.content();
    const double end = build ? wearTools(u, b) : paint ? enamelTools(u, b) : motionTools(u, b);
    list.end();
    const double measured = std::ceil(end - b.y + 10);
    if (measured != height)
        height = measured, u.again();
}

void CreatorRoom::editDecal(int i) {
    book.selectDecal(i);
    if (const auto *mark = book.decal()) {
        placing = false;
        decalTool = mark->shape;
        decalSize = mark->size;
        decalColor = mark->color;
    }
}

double CreatorRoom::enamelTools(Ui &u, Box b) {
    double y = b.y;
    const int mount = book.mount();
    const bool bare = !book.part(), covered = book.finish().coversMount(mount);
    const bool visible = !bare && !covered;
    const bool full = book.design().detail.decals.size() >= SCDecalLimit;
    const auto indices = book.decalIndices();
    if (bare || covered) {
        const auto text =
            bare ? L"Paint needs a custom accessory. Add a fitted base or build one from parts."
                 : L"An outfit covers this accessory. Your paint stays saved while it’s hidden.";
        const double h = u.high(text, {13.5, 580}, b.w);
        u.paragraph(text, row(b, y, h), {13.5, 580}, u.look.soft());
        y += h + 9;
        if (button(u, id("enamel base"), row(b, y, 35), bare ? L"Add a base" : L"Use my accessory",
                   bare ? Icon::Plus : Icon::Check, true)) {
            if (bare)
                add(u, {CreatorBook::newPart(mount, SCWearBase)});
            else {
                requested = book.item();
                requestedPaint.reset();
                replace = true;
                open(u, Menu::Conflict);
            }
        }
        y += 42;
        if (indices.empty())
            return y;
    }
    const bool editing = !placing && book.decal();
    label(u, {b.x, y, b.w - 85, 23}, editing ? L"Edit a mark" : L"Paint a mark", 16, 820);
    hint(u, {b.right() - 84, y, 84, 23},
         std::to_wstring(book.design().detail.decals.size()) + L" / " + std::to_wstring(SCDecalLimit),
         Side::Right);
    y += 28;
    const auto shapesKey = id("enamel shape");
    vector<Box> boxes;
    for (int i = 0; i < 4; ++i)
        boxes.push_back(column(row(b, y, 35), i, 4, 4));
    const int picked = u.choice(
        shapesKey, boxes, decalTool, [&](int i, const Box &at, bool on, double lit, bool focus) {
            const auto key = Ui::choiceKey(shapesKey, i);
            const auto ink = on ? u.look.onStrong() : u.look.ink();
            u.describe(key, at, stamps[i], Ui::Role::Option, on, shapesKey);
            u.fill(at, on ? u.look.strong() : mix(u.look.pale(), u.look.paleLit(), lit), 10);
            symbol(u, {at.x + 12, at.middle().y}, i, ink);
            const Box name{at.x + 20, at.y, at.w - 24, at.h};
            u.words(stamps[i], name, u.fitted(stamps[i], {13, 700}, name.w, .8), ink, Side::Middle);
            if (focus)
                u.focusRing(at, 10, 1);
        });
    if (picked >= 0 && picked != decalTool) {
        decalTool = picked;
        if (editing) {
            auto mark = *book.decal();
            mark.shape = picked;
            book.replaceDecal(mark);
        }
    }
    y += 41;
    swatches(u, row(b, y, 33));
    y += 37;
    if (slider(u, id("enamel size"), row(b, y, 31), L"Size", decalSize, 20, 160, 1, L"%") && editing) {
        if (u.in.held)
            book.begin();
        auto mark = *book.decal();
        mark.size = decalSize;
        book.replaceDecal(mark);
    }
    y += 37;
    const auto place = row(b, y, 34);
    if (button(u, id("enamel new"), column(place, 0, 2), L"New mark", Icon::Plus, placing,
               visible && !full && editing, L"Prepare another mark without changing the selected one")) {
        placing = true;
        u.again();
    }
    if (button(u, id("enamel center"), column(place, 1, 2), L"Add at center", Icon::None, false,
               visible && !full, L"Add a mark at the center and adjust its position below")) {
        if (book.addDecal({mount, decalTool, 0, 0, decalSize, decalColor})) {
            placing = false;
            u.again();
            return y + 35;
        }
    }
    y += 39;
    hint(u, row(b, y, 22),
         full      ? L"Remove a mark to add another."
         : placing ? L"Click the accessory to add a mark."
                   : L"Drag on the accessory to move the mark.",
         Side::Middle);
    y += 27;
    if (!indices.empty()) {
        const auto at = std::find(indices.begin(), indices.end(), book.selectedDecal());
        const int count = int(indices.size());
        const int position = at == indices.end() ? 0 : int(at - indices.begin());
        const Box strip = row(b, y, 32);
        if (button(u, id("enamel previous"), {b.x, y, 32, 32}, L"", Icon::Previous, false,
                   count > 1 || placing, L"Previous paint mark"))
            editDecal(indices[(position + count - 1) % count]);
        if (button(u, id("enamel next"), {b.right() - 69, y, 32, 32}, L"", Icon::Next, false,
                   count > 1 || placing, L"Next paint mark"))
            editDecal(indices[(position + 1) % count]);
        const auto text = (placing ? L"Edit mark " : L"Mark ") + std::to_wstring(position + 1) +
                          L" of " + std::to_wstring(count);
        if (button(u, id("enamel edit"), {strip.x + 37, y, strip.w - 111, 32}, text, Icon::None, false,
                   true, L"Edit this paint mark", !placing))
            editDecal(indices[position]);
        if (button(u, id("enamel remove"), {b.right() - 32, y, 32, 32}, L"", Icon::Bin, false, editing,
                   L"Remove this paint mark")) {
            book.deleteDecal();
            placing = !book.decal();
            if (!placing)
                editDecal(book.selectedDecal());
            u.again();
            return y + 35;
        }
        y += 37;
        if (!placing && book.decal()) {
            auto mark = *book.decal();
            const bool across = slider(u, id("enamel across"), row(b, y), L"Across", mark.x, -100, 100);
            y += 34;
            const bool lift = slider(u, id("enamel lift"), row(b, y), L"Lift", mark.y, -100, 100);
            y += 37;
            if (across || lift) {
                if (u.in.held)
                    book.begin();
                book.replaceDecal(mark);
            }
            const Box order = row(b, y, 32);
            if (button(u, id("enamel lower"), column(order, 0, 2), L"Behind", Icon::Down, false,
                       position > 0))
                book.moveDecal(-1);
            if (button(u, id("enamel raise"), column(order, 1, 2), L"In front", Icon::Up, false,
                       position + 1 < count))
                book.moveDecal(1);
            y += 39;
            hint(u, row(b, y, 22), L"Later marks cover earlier ones on this item.", Side::Middle);
            y += 24;
        }
    }
    return y;
}

double CreatorRoom::motionTools(Ui &u, Box b) {
    double y = b.y;
    label(u, row(b, y, 26), L"Accessory bounce", 17, 830);
    y += 31;
    const auto text = L"Set how much this pet’s custom accessories move as the pet walks or runs.";
    const double h = u.high(text, {13.5, 580}, b.w);
    u.paragraph(text, row(b, y, h), {13.5, 580}, u.look.soft());
    y += h + 8;
    int amount = book.design().detail.bounce;
    constexpr int levels[]{0, 30, 65, 100};
    const int active = amount == 0 ? 0 : amount <= 40 ? 1 : amount <= 75 ? 2 : 3;
    for (int i = 0; i < 4; ++i) {
        if (button(u, id("bounce preset", i), column(row(b, y, 32), i, 4, 4),
                   i == 0   ? L"Still"
                   : i == 1 ? L"Soft"
                   : i == 2 ? L"Spring"
                            : L"High",
                   Icon::None, i == active && amount == levels[i]))
            amount = levels[i];
    }
    y += 40;
    slider(u, id("bounce amount"), row(b, y, 33), L"Bounce", amount, 0, 100, 1, L"%");
    if (amount != book.design().detail.bounce) {
        if (u.in.held)
            book.begin();
        auto next = book.design();
        next.detail.bounce = amount;
        book.change(std::move(next));
        u.again();
    }
    y += 43;
    const bool visible = std::any_of(book.design().parts.begin(), book.design().parts.end(),
                                     [&](const auto &p) { return !book.finish().coversMount(p.mount); });
    if (visible) {
        const auto buttons = row(b, y, 36);
        for (int i = 0; i < 2; ++i)
            if (button(u, id("bounce preview", i), column(buttons, i, 2), i ? L"Try run" : L"Try walk",
                       Icon::Play)) {
                act = 1 + i;
                phase = u.reduced ? .24 : 0;
                moving = true;
                playing = !u.reduced;
                u.again();
            }
    } else if (button(u, id("bounce build"), row(b, y, 36), L"Build an accessory", Icon::Plus, true)) {
        accessory = AccessoryTab::Build;
        u.jump(id("work list", Wearables), 0);
        u.again();
    }
    return y + 38;
}

void CreatorRoom::decalDrag(Ui &u, const Stage &s) {
    const bool over = u.over(s.area) && !s.mini.has(u.in.at);
    if (!s.hit.wear || !book.part() || book.finish().coversMount(book.mount())) {
        if (over && (u.in.pressed & SCPrimary))
            drag = Drag::Turn;
        return;
    }
    const auto indices = book.decalIndices();
    int nearest = -1;
    double best = 13;
    for (const auto i : indices) {
        if (!s.hit.decals[i])
            continue;
        const auto p = s.at(*s.hit.decals[i]);
        if (!s.area.has(p))
            continue;
        const double distance = std::hypot(p.x - u.in.at.x, p.y - u.in.at.y);
        if (distance <= best)
            best = distance, nearest = i;
        if (!placing && book.selectedDecal() == i) {
            u.ring(p, 10, with(Look::soot, .78), 3.5);
            u.ring(p, 10, with(white), 1.6);
        }
    }
    const bool downNow = over && (u.in.pressed & SCPrimary) && drag == Drag::None;
    if (!downNow && drag != Drag::Decal && !over)
        return;
    SCPoint offset{};
    const bool picked =
        over && s.hit.pickDecal(book.mount(), {u.in.at.x - s.root.x, u.in.at.y - s.root.y}, offset);
    if (downNow) {
        grabbedMark = false;
        markOffset = {};
        if (!placing && nearest >= 0) {
            editDecal(nearest);
            grabbedMark = true;
            if (picked)
                markOffset = {book.decal()->x - offset.x, book.decal()->y - offset.y};
            book.begin();
            drag = Drag::Decal;
            u.again();
            return;
        }
        if (!picked) {
            notice(u, L"Click the accessory itself. Turn the view to reach the other side.");
            return;
        }
        book.begin();
        if (placing || !book.decal()) {
            if (!book.addDecal({book.mount(), decalTool, 0, 0, decalSize, decalColor})) {
                book.cancel();
                notice(u, L"Remove a paint mark to make room for another.");
                return;
            }
            placing = false;
        }
        drag = Drag::Decal;
        message.clear();
    }
    if (drag == Drag::Decal && picked && book.decal()) {
        // A handle is wider than a single point of enamel. Keep a click
        // non-destructive and preserve the grab offset throughout the drag.
        if (grabbedMark && std::hypot(u.in.at.x - down.x, u.in.at.y - down.y) < .5)
            return;
        auto moved = *book.decal();
        moved.x = int(std::lround(std::clamp(offset.x + markOffset.x, -100., 100.)));
        moved.y = int(std::lround(std::clamp(offset.y + markOffset.y, -100., 100.)));
        book.replaceDecal(moved);
        u.again();
    } else if (picked && drag == Drag::None) {
        u.ring(u.in.at, 9, with(Look::soot, .86), 3.5);
        u.ring(u.in.at, 9, with(white), 1.4);
        symbol(u, u.in.at, decalTool, with(tone(decalColor)));
    }
}
} // namespace win
