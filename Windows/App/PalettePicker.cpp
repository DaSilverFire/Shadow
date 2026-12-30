#include "PalettePicker.hpp"

namespace win {
namespace {
Tone colorAt(double hue, double full, double bright) {
    const auto component = [&](double n) {
        const auto x = std::fmod(n + hue * 6, 6.);
        return bright * (1 - full * std::clamp(std::min(x, 4 - x), 0., 1.));
    };
    return {component(5), component(3), component(1)};
}

bool button(Ui &ui, Id key, Box b, const wstring &title, bool strong = false, bool enabled = true,
            Icon icon = Icon::None, const wstring &label = {}) {
    const bool before = ui.enabled;
    ui.enabled = before && enabled;
    Press p = strong ? Press::strong(b.h) : Press::pale(b.h);
    p.corner = 11;
    p.size = 14;
    ui.describe(key, b, label.empty() ? title : label);
    const bool fired = ui.press(key, b, p, title, icon, label);
    ui.enabled = before;
    return fired;
}
void title(Ui &ui, Box b, const wstring &s) {
    ui.words(s, {b.x, b.y, b.w - 78, 34}, {18, 820}, ui.look.ink());
}
void note(Ui &ui, Box b, const wstring &s) {
    ui.words(s, b, ui.fitted(s, {12.5, 650}, b.w, .8), ui.look.soft(), Side::Middle);
}
// The accessible name and tooltip keep the full title. A tile never cuts
// through the middle of a character, even in a long joined emoji name.
void paletteName(Ui &ui, Box box, const wstring &name, Type font, Colour color, Side side) {
    font = ui.fitted(name, font, box.w, .86);
    if (ui.wide(name, font) <= box.w)
        return ui.words(name, box, font, color, side);
    const auto stops = letters::stops(name);
    for (size_t n = stops.size() - 1; n > 0; --n) {
        const auto label = name.substr(0, stops[n - 1]) + L"…";
        if (ui.wide(label, font) <= box.w)
            return ui.words(label, box, font, color, side);
    }
}
} // namespace

uint32_t PalettePicker::rgb(Tone c) {
    const auto byte = [](double x) { return uint32_t(std::lround(std::clamp(x, 0., 1.) * 255)); };
    return (byte(c.r) << 16) | (byte(c.g) << 8) | byte(c.b);
}
Tone PalettePicker::tone(uint32_t v) {
    return {double((v >> 16) & 255) / 255., double((v >> 8) & 255) / 255., double(v & 255) / 255.};
}
wstring PalettePicker::hex(uint32_t v) {
    constexpr wchar_t digits[] = L"0123456789ABCDEF";
    wstring out = L"#000000";
    for (int i = 6; i; --i, v >>= 4)
        out[i] = digits[v & 15];
    return out;
}
std::optional<uint32_t> PalettePicker::parse(const wstring &s) {
    const size_t first = s.starts_with(L"#") ? 1 : 0;
    if (s.size() != first + 6)
        return {};
    uint32_t result = 0;
    for (size_t i = first; i < s.size(); ++i) {
        const auto c = s[i];
        if (c >= L'0' && c <= L'9')
            result = result * 16 + (c - L'0');
        else if (c >= L'a' && c <= L'f')
            result = result * 16 + (c - L'a' + 10);
        else if (c >= L'A' && c <= L'F')
            result = result * 16 + (c - L'A' + 10);
        else
            return {};
    }
    return result;
}
void PalettePicker::match(Tone color) {
    const double top = std::max({color.r, color.g, color.b});
    const double span = top - std::min({color.r, color.g, color.b});
    value = top;
    saturation = top == 0 ? 0 : span / top;
    hue = span == 0 ? 0
                    : (top == color.r   ? std::fmod((color.g - color.b) / span + 6, 6)
                       : top == color.g ? (color.b - color.r) / span + 2
                                        : (color.r - color.g) / span + 4) /
                          6;
    code = hex(rgb(color));
}

void PalettePicker::show(Ui &ui, Mode next) {
    mode = next;
    ui.forget();
    if (mode == Mode::New || mode == Mode::Rename)
        ui.focusKey(id("palette name"));
    else if (mode == Mode::Delete)
        ui.focusKey(id("palette cancel"));
    ui.again();
}

// Retain the saturation/value plane and hue strip, including arrow keys
// and Shift for larger steps. Exact RGB entry is available alongside them.
bool PalettePicker::spectrum(Ui &ui, Box b, Tone &color) {
    const Box plane{b.x, b.y + 45, b.w, 95}, strip{b.x, b.y + 148, b.w, 26};
    bool moved = false;
    for (int i = 0; i < 2; ++i) {
        const auto key = i ? id("palette hue") : id("palette plane");
        const auto &at = i ? strip : plane;
        const auto label = i ? L"Hue" : L"Saturation and brightness";
        ui.describe(key, at, wstring(label) + L" " + hex(rgb(color)), Ui::Role::Slider);
        ui.help(key, at,
                i ? L"Change hue with the arrow keys"
                  : L"Left and right adjust saturation. Up and down adjust brightness.");
        const bool down = ui.isDown(key);
        ui.hit(key, at);
        if (down || ui.isDown(key)) {
            const auto x = std::clamp((ui.in.at.x - at.x) / at.w, 0., 1.);
            if (i)
                hue = std::min(x, .99999);
            else {
                saturation = x;
                value = std::clamp(1 - (ui.in.at.y - at.y) / at.h, 0., 1.);
            }
            moved = true;
        }
        if (ui.selected(key)) {
            const double step = ui.in.shift ? .10 : .01;
            const double x = ui.take(VK_LEFT) ? -step : ui.take(VK_RIGHT) ? step : 0;
            const double y = ui.take(VK_DOWN) ? -step : ui.take(VK_UP) ? step : 0;
            if (x || y) {
                if (i)
                    hue = std::clamp(hue + x + y, 0., .99999);
                else {
                    saturation = std::clamp(saturation + x, 0., 1.);
                    value = std::clamp(value + y, 0., 1.);
                }
                moved = true;
            }
        }
    }
    if (moved) {
        color = colorAt(hue, saturation, value);
        code = hex(rgb(color));
    }
    const Tone pure = colorAt(hue, 1, 1);
    ui.blend(plane, with(white), with(pure), false);
    ui.blend(plane, {0, 0, 0, 0}, {0, 0, 0, 1}, true);
    // Cover the very tips of the rectangular gradient at fractional DPI.
    ui.edge(plane.in(-5), ui.look.card(), 5.5, 13);
    for (int i = 0; i < 6; ++i) {
        const Box band{strip.x + i * strip.w / 6, strip.y + 5, strip.w / 6 + .5, 16};
        ui.blend(band, with(colorAt(i / 6., 1, 1)), with(colorAt((i + 1) / 6., 1, 1)), false);
    }
    ui.edge({strip.x - 5, strip.y, strip.w + 10.5, 26}, ui.look.card(), 5.5, 12);
    auto knob = [&](Spot p, Tone fill, Id key) {
        ui.disc(p, 10, with(white));
        ui.ring(p, 11, with(Look::soot, .48), 1);
        ui.disc(p, 7, with(fill));
        if (ui.focus(key))
            ui.ring(p, 13.5, ui.look.ink(), 2);
    };
    knob({plane.x + saturation * plane.w, plane.y + (1 - value) * plane.h}, color, id("palette plane"));
    knob({strip.x + hue * strip.w, strip.middle().y}, pure, id("palette hue"));
    const Box entry{b.x + 40, b.y + 182, b.w - 156, 34};
    const Id exact = id("palette hex");
    ui.describe(exact, entry, L"Hex color " + code, Ui::Role::Edit);
    const auto wrote = ui.field(exact, entry, code, L"#RRGGBB", {14.5, 740}, 7);
    const auto chosen = parse(code);
    if (wrote.changed && chosen) {
        color = tone(*chosen);
        const auto text = code;
        match(color);
        code = text;
        moved = true;
    }
    if (!chosen)
        ui.edge(entry, ui.look.ink(.74), 1.75, 11);
    if (wrote.done && chosen)
        ui.focusKey(id("palette done"));
    const auto sample = Box::around({b.x + 16, entry.middle().y}, 32, 32);
    ui.fill(sample, with(color), 9);
    ui.edge(sample, ui.look.ink(.28), 1.5, 9);
    return moved;
}

void PalettePicker::library(Ui &ui, Box b, SavedPalette &book, Tone color,
                            const std::function<void()> &changed) {
    const auto right = b.right();
    const auto *set = book.current();
    if (mode == Mode::Library) {
        title(ui, b, L"Saved palettes");
        if (button(ui, id("palette back"), {right - 70, b.y, 70, 34}, L"Back") || ui.take(VK_ESCAPE))
            return show(ui, Mode::Mix);
        const wstring count = std::to_wstring(book.size()) + L" / 12 palettes";
        note(ui, {b.x, b.y + 36, b.w, 21}, count + L"  ·  Select one to use its colors");
        const double w = (b.w - 6) / 2;
        for (int i = 0; i < book.size(); ++i) {
            const auto &entry = book.at(i);
            const Box tile{b.x + (i % 2) * (w + 6), b.y + 62 + i / 2 * 40, w, 36};
            const auto key = id("palette choose", i);
            Press style = Press::pale(36);
            style.corner = 10;
            style.on = book.selected() == i;
            ui.describe(key, tile,
                        entry.name + L", " + std::to_wstring(entry.swatches.size()) + L" colors",
                        Ui::Role::Button, style.on);
            const bool chosen = ui.press(key, tile, style, [&](Box a, Colour text) {
                const Box label{a.x + 7, a.y + 1, a.w - 15, 20};
                paletteName(ui, label, entry.name, {13.5, 740}, text, Side::Middle);
                const auto n = entry.swatches.size();
                const double dx = (a.w - 16) / std::max<size_t>(1, n);
                for (size_t j = 0; j < n; ++j)
                    ui.fill({a.x + 8 + dx * j, a.bottom() - 12, dx - 1, 7},
                            with(tone(entry.swatches[j])), 3);
                if (style.on)
                    ui.edge(a, ui.look.strong(), 2, style.corner);
            });
            ui.help(key, tile, entry.name);
            if (ui.selected(key)) {
                const int delta = ui.take(VK_LEFT)    ? -1
                                  : ui.take(VK_RIGHT) ? 1
                                  : ui.take(VK_UP)    ? -2
                                  : ui.take(VK_DOWN)  ? 2
                                                      : 0;
                if (delta && i + delta >= 0 && i + delta < book.size())
                    ui.focusKey(id("palette choose", i + delta));
            }
            if (chosen) {
                if (book.select(i))
                    changed();
                return show(ui, Mode::Mix);
            }
        }
        const Box line{b.x, b.bottom() - 36, b.w, 36};
        if (button(ui, id("palette rename"), {line.x, line.y, 93, 36}, L"Rename", false,
                   set != nullptr)) {
            target = name = set->name;
            return show(ui, Mode::Rename);
        }
        if (button(ui, id("palette delete"), {line.x + 99, line.y, 77, 36}, L"Delete", false,
                   set != nullptr)) {
            target = set->name;
            return show(ui, Mode::Delete);
        }
        if (button(ui, id("palette new"), {line.x + 182, line.y, line.w - 182, 36}, L"New", true,
                   book.size() < SavedPalette::limit, Icon::Plus, L"New palette")) {
            name.clear();
            return show(ui, Mode::New);
        }
        return;
    }

    const bool deleting = mode == Mode::Delete, creating = mode == Mode::New;
    if (!creating && (!set || target != set->name))
        return show(ui, Mode::Library);
    title(ui, b, creating ? L"New palette" : deleting ? L"Delete palette?" : L"Rename palette");
    const auto center = b.middle();
    const auto first = creating                ? color
                       : set->swatches.empty() ? ui.look.eye
                                               : tone(set->swatches.front());
    ui.disc({center.x, b.y + 91}, 31, with(first));
    ui.ring({center.x, b.y + 91}, 31, ui.look.ink(.18), 1.4);
    ui.icon(creating   ? Icon::Plus
            : deleting ? Icon::Bin
                       : Icon::Pencil,
            {center.x, b.y + 91}, 22, with(Look::light(first) > .33 ? Look::soot : white));
    const Box input{b.x, b.y + 149, b.w, 40};
    bool submitted = false, valid = true;
    if (deleting) {
        paletteName(ui, input, set->name, {17, 800}, ui.look.ink(), Side::Middle);
        note(ui, input.moved(0, 42), L"Pets and cursors keep the colors they use.");
    } else {
        ui.describe(id("palette name"), input, L"Palette name", Ui::Role::Edit);
        submitted = ui.field(id("palette name"), input, name, L"Palette name", {16, 720},
                             SavedPalette::nameLimit)
                        .done;
        valid = book.available(name, creating ? -1 : book.selected());
        const auto hint = !valid && !SavedPalette::cleanName(name).empty()
                              ? L"That name is already in use."
                          : creating ? L"Your current color is the first swatch."
                                     : L"Choose a name for this palette.";
        note(ui, input.moved(0, 42), hint);
    }
    const Box cancel{b.x, b.bottom() - 38, b.w * .5 - 4, 38};
    if (button(ui, id("palette cancel"), cancel, L"Cancel") || ui.take(VK_ESCAPE))
        return show(ui, creating ? Mode::Mix : Mode::Library);
    const bool accept = button(ui, id("palette confirm"), cancel.moved(cancel.w + 8, 0),
                               creating   ? L"Create"
                               : deleting ? L"Delete"
                                          : L"Rename",
                               true, valid);
    if (valid && (accept || submitted)) {
        const bool updated = creating   ? book.create(name, rgb(color))
                             : deleting ? book.erase()
                                        : book.rename(name);
        if (updated)
            changed();
        show(ui, deleting && book.current() ? Mode::Library : Mode::Mix);
    }
}

bool PalettePicker::draw(Ui &ui, Id session, const Box &well, Tone &color, bool &open,
                         SavedPalette &book, const std::function<void()> &changed, bool centered) {
    if (active != session) {
        active = session;
        mode = Mode::Mix;
        match(color);
    }
    const auto before = rgb(color);
    const auto look = ui.look;
    const int level = ui.level;
    const auto all = Box{0, 0, ui.page->size.wide / ui.k, ui.page->size.high / ui.k};
    constexpr double w = 326, h = 382;
    const auto editor = Box{0, 55, all.w, all.h - (all.w < 500 ? 121 : 55)};
    const double x = centered ? editor.middle().x - w * .5
                              : std::clamp(well.right() - w, 10., std::max(10., all.w - w - 10));
    const double y =
        centered ? editor.middle().y - h * .5
                 : std::clamp(well.middle().y - h * .55, 59., std::max(59., editor.bottom() - h - 10));
    const Box popup{x, y, w, h}, b = popup.in(15);
    ui.isolate();
    ui.level = 3;
    ui.covers(all);
    ui.look = look.onCard();
    if (centered)
        ui.fill(editor, with(look.ground(), .78));
    ui.shadow(popup, 21, 15, 6, look.dark ? .6 : .25);
    ui.fill(popup, ui.look.card(), 21);
    ui.edge(popup, ui.look.ink(.14), 1, 21);
    const bool outside = ui.in.inside && (ui.in.pressed & SCPrimary) && !popup.has(ui.in.at);
    if (outside) {
        // Closing a picker is not a second click on a control underneath it.
        ui.in.pressed = 0;
        open = false;
    } else if (mode != Mode::Mix) {
        library(ui, b, book, color, changed);
    } else {
        title(ui, b, L"Mix a color");
        const bool moved = spectrum(ui, b, color);
        const auto value = rgb(color);
        const auto *set = book.current();
        const bool valid = parse(code).has_value();
        const int selected = set ? set->index(value) : -1;
        const bool only = selected >= 0 && set->swatches.size() == 1;
        const bool full = set && set->swatches.size() == SavedPalette::colors && selected < 0;
        const bool done =
            button(ui, id("palette done"), {b.right() - 70, b.y, 70, 34}, L"Done", true, valid);
        const Box save{b.right() - 110, b.y + 182, 110, 34};
        const auto action = only ? L"Saved" : selected >= 0 ? L"Remove" : full ? L"Full" : L"Save color";
        const bool saveColor =
            button(ui, id("save swatch"), save, action, false, valid && !full && !only, Icon::None,
                   only            ? L"Saved as the first color"
                   : selected >= 0 ? L"Remove this saved color"
                                   : L"Save this color to the palette");
        ui.fill({b.x, b.y + 225, b.w, 1}, ui.look.ink(.13));
        const Box choose{b.x, b.y + 234, b.w - 84, 32};
        bool changeSet = false;
        if (set) {
            const auto key = id("palette library");
            ui.describe(key, choose, L"Choose or manage palettes. " + set->name);
            changeSet = ui.press(key, choose, Press::pale(32), [&](Box q, Colour c) {
                ui.icon(Icon::Palette, {q.x + 17, q.middle().y}, 16, c);
                ui.icon(Icon::Down, {q.right() - 15, q.middle().y}, 12, c);
                const Box label{q.x + 31, q.y, q.w - 58, q.h};
                paletteName(ui, label, set->name, {14, 760}, c, Side::Left);
            });
            ui.help(key, choose, set->name + L" · Choose, rename or delete palettes");
        } else {
            ui.words(L"Saved palettes", choose, {15, 780}, ui.look.ink());
        }
        const bool create =
            button(ui, id("palette new"), {b.right() - 78, choose.y, 78, choose.h}, L"New", false,
                   valid && book.size() < SavedPalette::limit, Icon::Plus, L"New palette");
        const Box grid{b.x, b.y + 272, b.w, 60};
        if (!set || set->swatches.empty()) {
            note(ui, grid,
                 set ? L"Save a color to fill this palette." : L"Save this color to start a palette.");
        } else {
            const Id group = id("saved swatches");
            vector<Box> slots;
            vector<wstring> labels;
            for (int i = 0; i < int(set->swatches.size()); ++i) {
                const double width = (grid.w + 4) / 6;
                slots.push_back({grid.x + (i % 6) * width, grid.y + (i / 6) * 32, width - 4, 28});
                labels.push_back(hex(set->swatches[i]));
            }
            const int pick = ui.choice(
                group, slots, selected,
                [&](int i, Box at, bool on, double lit, bool focus) {
                    const auto swatch = tone(set->swatches[i]);
                    ui.fill(at.in(2), with(swatch), 8);
                    ui.edge(at.in(2), ui.look.ink(.22 + lit * .36), 1.25, 8);
                    if (on) {
                        ui.edge(at, ui.look.ink(), 1.5, 10);
                        ui.icon(Icon::Check, at.middle(), 14,
                                with(Look::light(swatch) > .33 ? Look::soot : white));
                    }
                    if (focus)
                        ui.focusRing(at, 10, 0);
                    ui.describe(Ui::choiceKey(group, i), at, set->name + L" " + labels[i],
                                Ui::Role::Option, on, group);
                },
                labels, 6);
            if (pick >= 0 && pick != selected) {
                color = tone(set->swatches[pick]);
                match(color);
            }
        }
        const Box status{b.x, b.bottom() - 17, b.w, 18};
        const auto hint = !valid ? L"Enter six hex digits, such as #12ABEF."
                          : full ? L"Select a swatch to remove it and make room."
                                 : L"Use your palettes in Creator and Cursor.";
        note(ui, status, hint);
        if (moved)
            ui.again();
        if (done || ui.take(VK_ESCAPE)) {
            open = false;
        } else if (create || (saveColor && !set)) {
            name.clear();
            show(ui, Mode::New);
        } else if (changeSet) {
            show(ui, Mode::Library);
            ui.focusKey(id("palette choose", book.selected()), !ui.in.released);
        } else if (saveColor) {
            if (selected >= 0 ? book.remove(value) : book.add(value))
                changed();
            ui.again();
        }
    }
    // The host may have Enter/Escape shortcuts of its own. A modal owns
    // each key for this whole frame, including when it has just closed.
    ui.in.key = 0;
    if (!open) {
        active = 0;
        ui.forget();
        ui.again();
    }
    ui.level = level;
    ui.look = look;
    return before != rgb(color);
}
} // namespace win
