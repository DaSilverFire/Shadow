#pragma once
#include "Ui.hpp"

namespace win {
// A single search and scroll position for each shelf in a draft. Stable keys
// identify the underlying item even when the visible order changes.
struct CreatorGrid {
    struct Entry {
        Id key;
        wstring title, detail, keywords;
        bool on = false, missing = false;
    };
    wstring query;
    bool reveal = true, wornOnly = false;
    double wheelRemainder = 0, rowStep = 0;

    static wstring fold(wstring s) {
        if (!s.empty())
            CharLowerBuffW(s.data(), DWORD(s.size()));
        const auto first = s.find_first_not_of(L" \t");
        return first == wstring::npos ? wstring{}
                                      : s.substr(first, s.find_last_not_of(L" \t") + 1 - first);
    }

    static void label(Ui &ui, const Box &b, const wstring &text) {
        // Keep type the same size across breeds. Split a long name at the
        // most balanced word boundary rather than shrinking individual items.
        const Type font{12.5, 750};
        if (ui.wide(text, font) <= b.w) {
            ui.words(text, b, font, ui.look.ink(), Side::Middle);
            return;
        }
        double width = 1e9;
        size_t split = wstring::npos;
        for (size_t j = 1; j + 1 < text.size(); ++j) {
            if (text[j] != L' ' && text[j] != L'-')
                continue;
            const auto left = text.substr(0, j + (text[j] == L'-'));
            const double w = std::max(ui.wide(left, font), ui.wide(text.substr(j + 1), font));
            if (w < width) {
                width = w;
                split = j;
            }
        }
        if (split == wstring::npos) {
            ui.words(text, b, font, ui.look.ink(), Side::Middle);
            return;
        }
        ui.words(text.substr(0, split + (text[split] == L'-')), b.moved(0, -7), font, ui.look.ink(),
                 Side::Middle);
        ui.words(text.substr(split + 1), b.moved(0, 7), font, ui.look.ink(), Side::Middle);
    }

    // Return an index in the unfiltered input, never a row in the scrolled view.
    template <class Paint>
    int draw(Ui &ui, const Box &b, bool pieces, const vector<Entry> &items, Paint paint) {
        const auto list = id("creator results", pieces), search = id("creator search", pieces);
        const auto clear = id("clear creator search", pieces);
        const auto placeholder = pieces ? L"Search pieces or sets" : L"Search breeds, coats or names";
        const double trailing = pieces ? 96 : 74;
        const Box field{b.x, b.y, b.w - trailing - (query.empty() ? 0 : 36), 34};
        const auto wrote = ui.field(search, field, query, placeholder, {13, 600}, 40, true);
        ui.describe(search, field,
                    query.empty() ? wstring(placeholder) : wstring(placeholder) + L", " + query,
                    Ui::Role::Edit);
        bool reset = wrote.changed;
        if (!query.empty()) {
            const Box cross{b.right() - trailing - 32, b.y, 32, 32};
            ui.describe(clear, cross, L"Clear search");
            if (ui.press(clear, cross, Press::disc(32), L"", Icon::Cross) ||
                (ui.selected(search) && ui.take(VK_ESCAPE))) {
                query.clear();
                reset = true;
                ui.focusKey(search);
            }
        } else if (ui.selected(search) && ui.take(VK_ESCAPE)) {
            ui.focusKey(0, false);
        }
        if (pieces) {
            const auto count =
                std::count_if(items.begin(), items.end(), [](const auto &item) { return item.on; });
            if (!count)
                wornOnly = false;
            const auto key = id("worn pieces");
            const Box box{b.right() - 89, b.y, 89, 34};
            const bool enabled = ui.enabled;
            ui.enabled = enabled && count > 0;
            const wstring title = L"Worn " + std::to_wstring(count);
            if (ui.press(key, box, {wornOnly ? Press::Strong : Press::Pale, 32, 6, 13, 700}, title,
                         Icon::Check)) {
                wornOnly = !wornOnly;
                reset = true;
            }
            ui.describe(key, box, L"Only show worn pieces, " + std::to_wstring(count), Ui::Role::Check,
                        wornOnly);
            ui.enabled = enabled;
        }
        const auto needle = fold(query);
        vector<int> order;
        int first = -1, focused = -1;
        for (int i = 0; i < int(items.size()); ++i) {
            const auto &item = items[i];
            if (wornOnly && !item.on)
                continue;
            if (!needle.empty() &&
                fold(item.title + L" " + item.detail + L" " + item.keywords).find(needle) ==
                    wstring::npos)
                continue;
            if (item.on && first < 0)
                first = int(order.size());
            if (ui.selected(item.key))
                focused = int(order.size());
            order.push_back(i);
        }
        const int n = int(order.size());
        if (!pieces) {
            const auto count = std::to_wstring(n) + (n == 1 ? L" look" : L" looks");
            ui.words(count, {b.right() - 75, b.y, 75, 32}, {12.5, 700}, ui.look.soft(), Side::Right);
        }
        const Box view{b.x, b.y + 39, b.w - 7, b.h - 39};
        if (!n) {
            ui.words(pieces ? L"No matching pieces" : L"No matching looks", view, {15, 650},
                     ui.look.soft(), Side::Middle);
            return -1;
        }
        const bool horizontal = pieces && view.h < 198;
        const int columns = horizontal ? 2 : (view.w >= 446 && !pieces) ? 4 : 3;
        const int rows = (n + columns - 1) / columns;
        constexpr double gap = 7;
        const double w = (view.w - (columns - 1) * gap) / columns;
        // Size to a whole number of rows. Keep the last visible item's caption inside the shelf.
        const int visibleRows = horizontal ? 2 : view.h >= (pieces ? 418 : 460) ? 4 : 3;
        const double h = std::clamp(std::floor((view.h - gap * (visibleRows - 1)) / visibleRows),
                                    horizontal ? 65.
                                    : pieces   ? 84.
                                               : 100.,
                                    145.);
        const double step = h + gap, total = rows * step - gap;
        const auto key = [&](int index) { return items[order[index]].key; };
        if (std::exchange(reveal, false) || reset || (pieces && rowStep != step)) {
            const double row = reset || first < 0 ? 0 : first / columns * step;
            ui.jump(list, row);
            rowStep = step;
            wheelRemainder = 0;
        }
        if (wrote.done) {
            focused = 0;
            ui.focusKey(key(0));
        }
        const bool wheel = ui.over(view) && ui.in.wheel;
        if (pieces && wheel) {
            // Front converts one wheel detent to 100 points. Move one
            // complete row and keep partial deltas from precision wheels.
            if (wheelRemainder * ui.in.wheel < 0) wheelRemainder = 0;
            wheelRemainder += ui.in.wheel;
            const double rows = std::trunc(wheelRemainder / 100.);
            wheelRemainder -= rows * 100.;
            ui.in.wheel = rows * step;
        }
        if (focused >= 0 && !ui.in.held) {
            const int next = ui.take(VK_HOME)    ? 0
                             : ui.take(VK_END)   ? n - 1
                             : ui.take(VK_LEFT)  ? focused - 1
                             : ui.take(VK_RIGHT) ? focused + 1
                             : ui.take(VK_UP)    ? focused - columns
                             : ui.take(VK_DOWN)  ? focused + columns
                             : ui.take(VK_PRIOR) ? std::max(0, focused - visibleRows * columns)
                             : ui.take(VK_NEXT)  ? std::min(n - 1, focused + visibleRows * columns)
                                                 : focused;
            if (wheel) {
                ui.focusKey(0, false);
            } else if ((next != focused && next >= 0 && next < n) || ui.in.key == VK_SPACE ||
                       ui.in.key == VK_RETURN) {
                focused = next;
                ui.focusKey(key(focused));
            }
            if (ui.focus(key(focused))) {
                const double start = focused / columns * step;
                ui.reveal(list, start, start + h, view.h);
            }
        }
        const double scroll = ui.scroll(list, view, total);
        const int tabStop = focused >= 0 ? focused : std::max(0, first);
        int picked = wrote.done && n == 1 ? order.front() : -1;
        ui.clip(view);
        for (int i = 0; i < n; ++i) {
            const Box card{view.x + i % columns * (w + gap), view.y + i / columns * step - scroll, w, h};
            const auto &item = items[order[i]];
            if (ui.hit(item.key, card, i == tabStop))
                picked = order[i];
            const Box visible = card.shared(view);
            if (visible.h <= 0)
                continue;
            const auto name =
                item.title + L", " + item.detail + (item.missing ? L", download required" : L"");
            ui.describe(item.key, visible, name, pieces ? Ui::Role::Check : Ui::Role::Option, item.on);
            const double glow = ui.lit(item.key, ui.over(card));
            ui.fill(card, item.on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), glow), 15);
            if (item.on)
                ui.edge(card, ui.look.strong(), 2, 15);
            const double side =
                horizontal ? std::min(51., h - 18) : std::min(w - 29, h - (pieces ? 46 : 51));
            const auto center = horizontal ? Spot{card.x + 11 + side * .5, card.middle().y + 2}
                                           : Spot{card.middle().x, card.y + (h - 44) * .5};
            paint(order[i], center, side);
            const Spot badge{horizontal ? card.x + 11 : card.right() - 14, card.y + 12};
            if (item.on || item.missing) {
                ui.disc(badge, 9, item.on ? ui.look.strong() : ui.look.card());
                if (item.on)
                    ui.icon(Icon::Check, badge, 11, ui.look.onStrong());
                else {
                    ui.line({badge + Spot{0, -4}, badge + Spot{0, 4}}, ui.look.ink(), 1.6);
                    ui.icon(Icon::Down, badge + Spot{0, 2}, 11, ui.look.ink());
                }
            } else if (pieces) {
                ui.ring(badge, 7.5, ui.look.soft(), 1.6);
                ui.icon(Icon::Plus, badge, 9, ui.look.soft());
            }
            const double left = horizontal ? side + 13 : 3;
            const Box title{card.x + left, horizontal ? card.middle().y - 23 : card.bottom() - 48,
                            w - left - 4, 29};
            if (pieces) {
                const auto source = item.detail.substr(0, item.detail.find(L" · "));
                const Box name{title.x, card.bottom() - 39, title.w, 18};
                ui.words(item.title, name, ui.fitted(item.title, {13, 750}, name.w - 3, .72),
                         ui.look.ink(), Side::Middle);
                ui.words(source, name.moved(0, 17), ui.fitted(source, {11.5, 650}, name.w - 3, .76),
                         ui.look.soft(), Side::Middle);
                ui.help(item.key, card, item.title + L" · " + item.detail);
            } else {
                label(ui, title, item.title);
                ui.words(item.detail, {title.x, title.bottom() + 1, title.w, 15},
                         ui.fitted(item.detail, {11.5, 600}, title.w - 3, .76), ui.look.soft(),
                         Side::Middle);
            }
            if (ui.focus(item.key))
                ui.focusRing(card.in(4), 11, 0);
        }
        ui.unclip();
        if (total > view.h) {
            const double thumb = std::max(18., view.h * view.h / total);
            ui.fill({b.right() - 3, view.y + scroll * (view.h - thumb) / (total - view.h), 3, thumb},
                    ui.look.ink(.48), 1.5);
        }
        return picked;
    }
};
} // namespace win
