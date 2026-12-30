#include "CreatorRoom.hpp"
#include "FaceDesk.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;
CreatorRoom::Result CreatorRoom::dialog(Ui &u, Box all, House &house) {
    u.enabled = true;
    const auto kind = menu;
    if (kind == Menu::FaceMove || kind == Menu::FacePad || kind == Menu::FaceReset) {
        editor->dialog(u, all);
        return Editing;
    }
    if (kind == Menu::Color) {
        bool show = true;
        if (picker.draw(u, id("creator custom color", paletteSession), well, hue, show, *palette, house.changed))
            setColor(u, rgb(hue));
        if (!show) {
            if (editor->active()) editor->closePalette(u);
            else open(u, Menu::None);
        }
        return Editing;
    }
    const bool shelf = kind == Menu::Shelf;
    const bool prompt = kind == Menu::Name || kind == Menu::Item;
    bool show = true;
    wstring title, text, accept;
    switch (kind) {
    case Menu::Restore:
        title = L"Pick up where you left off?";
        text = L"An unfinished design for " + source->name + L" is saved on this computer. Restore its appearance in this draft?";
        accept = L"Restore";
        break;
    case Menu::Leave:
        title = L"Leave Creator?";
        text = L"Discard your workshop changes and return to the draft you started with?";
        accept = L"Discard edits";
        break;
    case Menu::Name:
        title = L"Save a copy";
        text = L"Your current pet will stay in Pets. Give this copy a name.";
        accept = L"Create pet";
        break;
    case Menu::Item:
        title = L"Save to drawer";
        text = L"Save the " + wstring(mounts[book.mount()]) + L" with its decorations and paint. Bounce stays with this pet.";
        accept = L"Save item";
        break;
    case Menu::Conflict:
    case Menu::Replace: {
        const int where = requested.front().mount;
        title = L"Make room for this item?";
        text = kind == Menu::Replace ? L"This replaces the custom parts and paint in this slot. " : L"";
        if (book.finish().coversMount(where))
            text += L"Take off the regular or Set pieces in this slot? A partial Set loses its special reaction. ";
        text += L"Your other slots will stay the same. Undo restores the previous outfit.";
        accept = L"Replace";
        break;
    }
    case Menu::Remove:
        title = L"Remove saved item?";
        text = L"This removes the item from your drawer. Pets wearing it will keep their copy.";
        accept = L"Remove";
        break;
    case Menu::Clear:
        title = mismatch() ? L"Remove hidden paint?" : L"Clear this layer?";
        text = mismatch() ? L"This paint belongs to another body. Export the original first to keep its layers. Clear all four layers for this draft?"
                          : L"Remove all paint, eraser strokes and stamps on layer " + std::to_wstring(book.layer() + 1) + L"? The other layers will stay the same.";
        accept = L"Clear";
        break;
    case Menu::Shelf: title = L"Accessory drawer"; break;
    default: return Editing;
    }
    const Box b = u.card(title, all, shelf ? 495 : 439,
                         shelf ? std::min(all.h - 28, 468.) : prompt ? 263 : 236, show, shelf);
    if (shelf) {
        if (drawer.empty()) {
            u.icon(Icon::Shirt, {b.middle().x, b.middle().y - 47}, 42, u.look.soft());
            label(u, {b.x, b.middle().y - 9, b.w, 29}, L"Keep an accessory for later", 17, 800, Side::Middle);
            hint(u, {b.x, b.middle().y + 24, b.w, 25}, L"Add parts, then choose Save item.", Side::Middle);
        } else {
            MakerList list(u, id("creator drawer list"), drawerFocus, b, drawer.size() * 61. + 10);
            const auto area = list.content();
            for (int i = 0; i < int(drawer.size()); ++i) {
                const auto &item = drawer[i];
                const auto &part = item.parts.front();
                const auto line = row(area, area.y + i * 61., 55);
                u.fill(line, u.look.pale(), 13);
                for (int j = int(std::min<size_t>(3, item.parts.size())); j-- > 0;) {
                    const Spot p{line.x + 19 + 9 * j, line.middle().y};
                    u.disc(p, 11, with(tone(item.parts[j].color)));
                    u.ring(p, 11, u.look.ink(.21), 1);
                }
                label(u, {line.x + 58, line.y + 5, line.w - 179, 24}, item.name, 15, 780);
                const auto count = std::to_wstring(item.parts.size());
                hint(u, {line.x + 58, line.y + 28, line.w - 177, 21},
                     wstring(mounts[part.mount]) + L"  ·  " + count + (item.parts.size() == 1 ? L" part" : L" parts"));
                if (button(u, id("drawer use", i), {line.right() - 107, line.y + 10, 62, 35}, L"Use", Icon::None, true)) {
                    open(u, Menu::None);
                    add(u, item.parts, true, false, item.decals);
                }
                if (button(u, id("drawer remove", i), {line.right() - 41, line.y + 10, 35, 35}, L"",
                           Icon::Bin, false, true, L"Delete " + item.name, true)) {
                    removing = i;
                    open(u, Menu::Remove);
                }
            }
            list.end();
        }
        if (!show) open(u, Menu::None);
        return Editing;
    }
    u.paragraph(text, {b.x, b.y, b.w, prompt ? 59. : 98.}, {14.5, 540}, u.look.soft());
    bool submitted = false;
    if (prompt) {
        auto &name = kind == Menu::Name ? proposed : itemName;
        const auto key = id("work name", int(kind));
        const Box input = row(b, b.y + 61, 42);
        u.describe(key, input, kind == Menu::Name ? L"Name of pet" : L"Name of accessory", Ui::Role::Edit);
        submitted = u.field(key, input, name, kind == Menu::Name ? source->name : mounts[book.mount()],
                            {17, 680}, Profile::longest).done;
    }
    const Box footer = row(b, b.bottom() - 38, 38);
    const bool cancel = button(u, id("work no"), column(footer, 0, 2),
                               kind == Menu::Restore ? L"Discard draft" : kind == Menu::Leave ? L"Keep editing" : L"Cancel");
    const bool yes = button(u, id("work yes"), column(footer, 1, 2), accept, Icon::None, true) ||
                     submitted || u.take(VK_RETURN);
    if (kind == Menu::Restore && !show && !yes && !cancel) {
        // Escape from recovery leaves the saved draft untouched.
        return Cancel;
    }
    if (!show || cancel || yes) {
        open(u, kind == Menu::Remove ? Menu::Shelf : Menu::None);
        if (kind == Menu::Restore) {
            if (yes && restore) book.restore(restore->finish);
            restore.reset();
            if (cancel && store) {
                try { store->discard(); }
                catch (const std::exception &) { blocked = true; }
            }
        }
        if (!yes) return Editing;
        if (kind == Menu::Leave) return Cancel;
        if (kind == Menu::Name) {
            proposed = letters::clean(proposed);
            if (proposed.empty()) proposed = source->name;
            return SaveCopy;
        }
        if (kind == Menu::Conflict || kind == Menu::Replace)
            add(u, std::move(requested), replace, true, std::move(requestedPaint));
        if (kind == Menu::Clear) book.clearLayer(mismatch());
        if (kind == Menu::Item || kind == Menu::Remove) {
            auto items = drawer;
            if (kind == Menu::Remove) {
                if (removing < 0 || removing >= int(items.size())) return Editing;
                items.erase(items.begin() + removing);
            } else {
                auto name = letters::clean(itemName);
                if (name.empty()) name = wstring(mounts[book.mount()]) + L" " + std::to_wstring(items.size() + 1);
                items.insert(items.begin(), {name, book.item(), book.enamel()});
            }
            try {
                if (!store || drawerError || store->drawer() != drawer)
                    throw std::runtime_error("Reopen Creator to load the latest drawer.");
                store->keep(items);
                drawer = std::move(items);
                if (kind == Menu::Item) notice(u, L"Saved " + drawer.front().name + L" to the drawer.");
            } catch (const std::exception &e) {
                open(u, Menu::None);
                notice(u, wide(e.what()));
            }
        }
    }
    return Editing;
}
} // namespace win
