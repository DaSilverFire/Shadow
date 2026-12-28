#include "Pages.hpp"

namespace win {
namespace {
constexpr int allFamilies = int(std::size(families));
constexpr Id tileKey(int index) {
    return id("family tile", index);
}

// A tray panel is one small canvas. Keep the card inside it even on a
// shorter display, and recompute the anchor when the window is resized.
struct FamilyLayout {
    bool compact;
    int columns;
    double gap, cell, inset, header;
    Box card;
    FamilyLayout(Box area, Box button, bool filter) {
        compact = area.w < 568;
        columns = compact ? 3 : 5;
        const int rows = (allFamilies + columns) / columns;
        inset = compact ? 10 : 14;
        gap = compact ? 5 : 6;
        header = compact ? 39 : 42;
        const double edge = compact ? 12 : 16, top = compact ? 12 : 50;
        const double width = std::min(compact ? 354. : 524., area.w - 2 * edge);
        const double fixed = 2 * inset + header + (rows - 1) * gap;
        const double room = area.h - top - edge;
        const double headroom = filter ? area.h - button.bottom() - 8 - edge : button.y - 8 - top;
        const double fit = compact ? room : std::min(room, std::max(fixed + rows * 65, headroom));
        cell = std::clamp(std::floor((fit - fixed) / rows), 0., compact ? 76. : 82.);
        const double height = fixed + rows * cell;
        const double x = compact ? (area.w - width) * .5 : filter ? button.right() - width : button.x;
        const double y = compact  ? (area.h - height) * .5
                         : filter ? button.bottom() + 8
                                  : button.y - 8 - height;
        card = {std::round(std::clamp(x, edge, std::max(edge, area.w - edge - width))),
                std::round(std::clamp(y, top, std::max(top, area.h - edge - height))), width, height};
    }
    Box tile(int index) const {
        const double width = (card.w - 2 * inset - (columns - 1) * gap) / columns;
        return {card.x + inset + (index % columns) * (width + gap),
                card.y + inset + header + (index / columns) * (cell + gap), width, cell};
    }
};

void availability(Ui &ui, Spot center, bool selected) {
    const auto ground = selected ? ui.look.onStrong() : ui.look.ink();
    const auto ink = selected ? ui.look.strong() : ui.look.card();
    ui.disc(center, 9.5, selected ? ui.look.strong() : ui.look.card());
    ui.disc(center, 8, ground);
    if (selected)
        ui.icon(Icon::Check, center, 10, ink);
    else {
        ui.line({center + Spot{0, -4}, center + Spot{0, 4}}, ink, 1.65);
        ui.line({center + Spot{-3.4, .5}, center + Spot{0, 4}, center + Spot{3.4, .5}}, ink, 1.65);
    }
}
} // namespace

Colour Pages::familyInk(int family) {
    static constexpr uint32_t tint[] = {0xffda79, 0xa9e7d5, 0xffc19e, 0xc8c3f6, 0xffc2c2,
                                        0xabcdfd, 0x98e2e8, 0xecd3ad, 0xf7c48c, 0xdcc2f7,
                                        0xffda92, 0xffbddc, 0xadcff6, 0xbfe6af};
    static_assert(std::size(tint) == std::size(families));
    const auto rgb = Finish::rgb(tint[std::clamp(family, 0, allFamilies - 1)]);
    return with({rgb[0], rgb[1], rgb[2]});
}

void Pages::familyPortrait(int family, Spot center, double size) {
    // These are the catalog portraits, including for families whose bodies
    // aren't installed. No model or network request is needed to draw them.
    if (family < 0 || family >= allFamilies) {
        ui.disc(center, size * .5, ui.look.ink(.11));
        ui.icon(Icon::Grid, center, size * .49, ui.look.ink());
        return;
    }
    ui.disc(center, size * .5, familyInk(family));
    const auto *entry = PetSupply::shared().find(speciesInfo(families[family]).favorite);
    if (entry) {
        if (const auto &art = portrait(L"family/" + entry->name, entry->face)) {
            ui.place(art, center + Spot{0, size * .08}, size * .84 / art.w);
            return;
        }
    }
    ui.icon(Icon::Paw, center, size * .48, with(Look::soot));
}

void Pages::familyButton(const Box &box) {
    const auto key = browsing ? id("library family") : id("kinds");
    const int family = browsing ? libraryFamily : int(prefs.family());
    const wstring title = family < 0 ? L"All families" : speciesInfo(families[family]).title;
    const wstring action = browsing ? L"Filter by family" : L"Choose a pet family";
    const bool keyed = ui.focus(key);
    const bool open = ui.press(key, box, Press::pill(), [&](const Box &b, Colour ink) {
        const double size = std::min(25., b.h - 6);
        familyPortrait(family, {b.x + 5 + size * .5, b.middle().y}, size);
        const Box label{b.x + size + 11, b.y, b.w - size - 36, b.h};
        ui.words(title, label, ui.fitted(title, {14, 700}, label.w, .78), ink);
        ui.icon(Icon::Down, {b.right() - 15, b.middle().y}, 12, ink);
    });
    ui.describe(key, box, action + L", " + title);
    ui.help(key, box, action);
    if (familyAnchor)
        familyAnchor = box;
    else if (open || (ui.selected(key) && ui.take(VK_DOWN))) {
        familyAnchor = box;
        ui.forget();
        ui.focusKey(tileKey(family < 0 ? allFamilies : family), keyed || !ui.in.released);
    }
}

void Pages::familyPicker() {
    const FamilyLayout layout(all, *familyAnchor, browsing);
    const Box b = layout.card;
    const int current =
        browsing ? (libraryFamily < 0 ? allFamilies : libraryFamily) : int(prefs.family());
    const auto before = ui.look;
    ui.isolate();
    ui.enabled = true;
    ui.level = 3;
    ui.fill(all, {0, 0, 0, ui.look.dark ? .34f : .19f});
    ui.shadow(b, 24, 17, 7, ui.look.dark ? .4 : .18);
    ui.look = ui.look.onCard();
    ui.fill(b, ui.look.card(), 24);
    ui.edge(b, ui.look.ink(.10), 1, 24);
    const Box header{b.x + layout.inset + 5, b.y + layout.inset, b.w - 2 * layout.inset - 10, 29};
    ui.words(browsing ? L"Filter by family" : L"Pet families", header, {layout.compact ? 19. : 21., 800},
             ui.look.ink());
    const Box close{header.right() - 28, header.y, 28, 28};
    bool dismiss = ui.take(VK_ESCAPE) || ((ui.in.pressed & SCPrimary) && !b.has(ui.in.at));
    if (ui.press(id("close families"), close, Press::disc(28), L"", Icon::Cross))
        dismiss = true;
    ui.describe(id("close families"), close, L"Close family picker");

    // Keep focus separate from the committed choice. Arrows only explore.
    for (int i = 0; i <= allFamilies; ++i) {
        if (!ui.selected(tileKey(i)) || ui.in.held)
            continue;
        const int next = ui.take(VK_HOME)    ? 0
                         : ui.take(VK_END)   ? allFamilies
                         : ui.take(VK_LEFT)  ? i - 1
                         : ui.take(VK_RIGHT) ? i + 1
                         : ui.take(VK_UP)    ? i - layout.columns
                         : ui.take(VK_DOWN)  ? i + layout.columns
                                             : i;
        if (next >= 0 && next <= allFamilies && next != i)
            ui.focusKey(tileKey(next));
        else if (ui.in.key == VK_RETURN || ui.in.key == VK_SPACE)
            ui.focusKey(tileKey(i));
        break;
    }
    int choice = -1;
    bool downloads = false;
    for (int i = 0; i <= allFamilies; ++i) {
        const auto key = tileKey(i);
        const auto tile = layout.tile(i);
        const bool last = i == allFamilies, selected = i == current;
        const bool needs = !last && CatFile::kind(families[i]).empty();
        downloads |= needs;
        const wstring title =
            last ? (browsing ? L"All families" : L"All pets") : speciesInfo(families[i]).title;
        if (ui.hit(key, tile))
            choice = i;
        ui.describe(key, tile, title + (needs ? L", available to download" : L""), Ui::Role::Option,
                    selected);
        const double lit = ui.lit(key, ui.over(tile));
        if (selected)
            ui.fill(tile, mix(ui.look.strong(), ui.look.strongLit(), lit), 15);
        else if (lit)
            ui.fill(tile, ui.look.ink(lit * (ui.isDown(key) ? .2 : .11)), 15);
        const double size = std::clamp(tile.h - 26, 18., 54.);
        const Spot center{tile.middle().x, tile.y + (tile.h - 18) * .5};
        if (last && selected) {
            ui.disc(center, size * .5, ui.look.onStrong());
            ui.icon(Icon::Grid, center, size * .49, ui.look.strong());
        } else
            familyPortrait(i, center, size);
        if (selected || needs)
            availability(ui, center + Spot{size * .395, size * .34}, selected);
        ui.words(title, {tile.x, tile.bottom() - 22, tile.w, 19},
                 ui.fitted(title, {layout.compact ? 13. : 13.5, 750}, tile.w - 6, .84),
                 selected ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (ui.focus(key))
            ui.focusRing(tile, 15, 0);
    }
    if (downloads) {
        const double w = ui.wide(L"Get in library", {12, 650});
        availability(ui, {close.x - w - 24, header.middle().y}, false);
        ui.words(L"Get in library", {close.x - w - 11, header.y, w, header.h}, {12, 650},
                 ui.look.soft());
    }
    ui.look = before;
    ui.level = 0;
    if (!dismiss && choice < 0)
        return;
    familyAnchor.reset();
    ui.forget();
    ui.focusKey(browsing ? id("library family") : id("kinds"), !(ui.in.pressed || ui.in.released));
    if (dismiss)
        return;
    if (browsing) {
        libraryFamily = choice == allFamilies ? -1 : choice;
        resettingLibrary = true;
    } else if (choice == allFamilies || CatFile::kind(families[choice]).empty()) {
        browse(choice == allFamilies ? -1 : choice);
    } else if (choice != current) {
        prefs.chooseKind(families[choice]);
        known = false;
        changed();
    }
}
} // namespace win
