#include "NewPets.hpp"
#include "Pages.hpp"

namespace win {
namespace {
constexpr int newShelf = 5, newPicks = 2, reviewPicks = 3;
wstring volumeOf(const auto &names) {
    uint64_t bytes = 0;
    for (const auto &name : names)
        if (const auto *item = PetSupply::shared().find(name))
            bytes += item->length;
    return number(std::ceil(bytes / 100000.) / 10.) + L" MB";
}
wstring volumeOf(const wstring &name) {
    return volumeOf(std::array{name});
}
bool button(Ui &ui, Id key, Box b, const wstring &title, bool strong = false, Icon icon = Icon::None,
            const wstring &helpText = {}) {
    const auto font = ui.fitted(title, {14, 700}, b.w - (icon == Icon::None ? 14 : 34), .8);
    const auto style = Press{strong ? Press::Strong : Press::Pale, b.h, 10, font.size, 700};
    ui.describe(key, b, helpText.empty() ? title : helpText);
    return ui.press(key, b, style, title, icon, helpText);
}
Id checkKey(const wstring &pet) {
    return id("check pet") ^ std::hash<wstring>{}(pet);
}
wstring lowerCase(wstring text) {
    if (!text.empty())
        CharLowerBuffW(text.data(), DWORD(text.size()));
    const auto start = text.find_first_not_of(L" \t");
    return start == wstring::npos ? wstring{}
                                  : text.substr(start, text.find_last_not_of(L" \t") + 1 - start);
}
void heart(Ui &ui, Spot m, bool filled, Colour color) {
    // An open stroke begins and ends at the bottom, avoiding a miter
    // spike on the cusp at small display scales.
    vector<Spot> points{m + Spot{0, 7.5}};
    const auto curve = [&](Spot a, Spot b, Spot end) {
        const Spot start = points.back() - m;
        for (int i = 1; i <= 12; ++i) {
            const double t = i / 12., u = 1 - t;
            points.push_back(m + Spot{start.x * u * u * u + 3 * a.x * u * u * t + 3 * b.x * u * t * t +
                                          end.x * t * t * t,
                                      start.y * u * u * u + 3 * a.y * u * u * t + 3 * b.y * u * t * t +
                                          end.y * t * t * t});
        }
    };
    curve({-2, 5}, {-8.5, 1}, {-8.5, -2.7});
    curve({-8.5, -7.5}, {-3, -9}, {0, -5.3});
    curve({3, -9}, {8.5, -7.5}, {8.5, -2.7});
    curve({8.5, 1}, {2, 5}, {0, 7.5});
    if (filled)
        ui.shape(points, color);
    ui.line(points, color, 1.7);
}
} // namespace

// Keep the active family's rail in reach. All fourteen families, including
// ones with no installed body yet, are available through the same picker.
void Pages::kinds(const Box &b) {
    const auto &downloads = *house.downloads;
    const double left = (b.w - 7) * .5;
    const Box picker{b.x, b.y, left, b.h}, shelf = picker.moved(left + 7, 0);
    familyButton(picker);
    const wstring label = downloads.busy()          ? L"Getting pets"
                          : prefs.restoreID.empty() ? L"Pet library"
                                                    : L"Restore pet";
    if (ui.press(id("pet library"), shelf, Press::pill(12, 15), label, Icon::Grid,
                 L"Browse every pet, favorites and saved designs"))
        browse();
    ui.describe(id("pet library"), shelf, label);
}

void Pages::petActions(Box copy, Box other) {
    if (ui.press(id("copy pet"), copy, Press::disc(copy.w), L"", Icon::Copy,
                 L"Make a copy with this outfit and animations")) {
        house.copy();
        ui.again();
    }
    ui.describe(id("copy pet"), copy, L"Make a copy");
    const auto &missing = prefs.restoreID;
    const wstring name = prefs.base(prefs.cat);
    const bool loved = prefs.favoritePets.contains(name);
    // Hearts are for catalog entries. Name the template when showing a saved design.
    const wstring target = prefs.profile().isMade() ? name + L" (base pet) " : L"";
    const wstring text = !missing.empty() ? L"Restore " + prefs.base(missing)
                         : loved          ? L"Remove " + target + L"from favorites"
                                          : L"Add " + target + L"to favorites";
    const bool tapped =
        ui.press(id("quick favorite"), other, Press::disc(other.w), [&](const Box &at, Colour ink) {
            if (missing.empty())
                heart(ui, at.middle(), loved, ink);
            else
                ui.icon(Icon::Restore, at.middle(), 16, ink);
        });
    ui.describe(id("quick favorite"), other, text, Ui::Role::Check, loved);
    ui.help(id("quick favorite"), other, text);
    if (tapped) {
        if (!missing.empty())
            browse(int(prefs.file(missing)->family));
        else {
            if (loved)
                prefs.favoritePets.erase(name);
            else
                prefs.favoritePets.insert(name);
            changed();
        }
    }
}

void Pages::browse(int family, PetDraft pending) {
    if (draft)
        return;
    familyAnchor.reset();
    turn(Page::Cats);
    libraryFamily = family >= 0 && size_t(family) < std::size(families) ? family : -1;
    if (!pending.profile.base.empty() || !browsing)
        pendingPet = std::move(pending);
    house.downloads->stay();
    libraryTab = 0;
    selectionTab = family >= 0 || house.downloads->selected().empty() ? 0 : reviewPicks;
    query.clear();
    requested.clear();
    removing.clear();
    browsing = resettingLibrary = true;
    ui.forget();
    ui.again();
}
void Pages::closeLibrary() {
    if (!browsing)
        return;
    house.downloads->stay();
    familyAnchor.reset();
    browsing = known = false;
    pendingPet = {};
    requested.clear();
    removing.clear();
    ui.forget();
    ui.again();
}
void Pages::activate(const wstring &name) {
    if (!prefs.available(name)) {
        house.downloads->start({name}, true);
        ui.again();
        return;
    }
    if (pendingPet.profile.base == name) {
        auto ready = std::move(pendingPet);
        closeLibrary();
        try {
            house.resume(std::move(ready));
        } catch (const std::exception &e) {
            house.issue(wide(e.what()));
        }
        return;
    }
    prefs.useInstalled(name);
    closeLibrary();
    changed();
}

void Pages::collection() {
    auto &downloads = *house.downloads;
    auto &supply = PetSupply::shared();
    const bool modal = !removing.empty() || !requested.empty();
    ui.enabled = !modal;
    const bool compact = all.w < 680;
    const double wide = std::min(all.w - (compact ? 28 : 48), 1160.);
    const double x = (all.w - wide) * .5, end = x + wide;
    const auto text = ui.look.ink();
    bool escape = !modal && ui.take(VK_ESCAPE);
    const bool wasSelecting = downloads.selecting();
    const bool review = wasSelecting && selectionTab == reviewPicks;
    if (escape && !review && !downloads.busy() && ui.selected(id("find pet"))) {
        if (query.empty())
            ui.focusKey(0, false);
        else {
            query.clear();
            resettingLibrary = true;
            ui.again();
        }
        escape = false;
    }
    if (!compact && all.w >= 680) {
        // The fourth page extends the navigation bar to 406 points.
        const double middle = std::clamp(all.w * .535, 468., all.w - 212.);
        home.paint(ui, Home::Album, {middle - 51, 0, 102, 59}, 0);
    }
    const bool back = button(ui, id("back from library"), {x, 64, compact ? 75. : 84., 34}, L"Back",
                             false, Icon::Previous);
    if (back || (escape && !wasSelecting && !downloads.busy())) {
        closeLibrary();
        cats();
        return;
    }
    const auto &index = supply.entries();
    const auto installedCount =
        std::count_if(index.begin(), index.end(), [&](const auto &e) { return supply.ready(e.name); });
    const double heading = x + (compact ? 86 : 98);
    ui.words(wasSelecting ? L"Select pets" : L"Pet library", {heading, 55, 154, 30},
             {compact ? 20. : 22., 800}, text);

    const Box select{end - 91, 64, 91, 34};
    const double familyEnd = compact ? end : select.x - 8;
    const Box family{familyEnd - 147, compact ? 107. : 64., 147, 34};
    const double searchWidth = compact ? wide - 155 : std::min(326., wide - 502);
    if (review) {
        const double start = family.x - searchWidth - 8;
        const wstring line = L"All choices across searches and families";
        ui.words(line, {start, family.y, family.right() - start, 34},
                 ui.fitted(line, {14, 600}, family.right() - start, .8), ui.look.soft(), Side::Middle);
    } else {
        const Box search{family.x - searchWidth - 8, family.y, searchWidth - (query.empty() ? 0 : 40),
                         34};
        if (ui.field(id("find pet"), search, query, compact ? L"Search pets" : L"Name, family or breed",
                     {14, 600}, 32, true)
                .changed)
            resettingLibrary = true;
        ui.describe(id("find pet"), search, query.empty() ? L"Search pets" : L"Search pets, " + query,
                    Ui::Role::Edit);
        if (!query.empty() && button(ui, id("clear search"), {family.x - 42, family.y, 34, 34}, L"",
                                     false, Icon::Cross, L"Clear search")) {
            query.clear();
            resettingLibrary = true;
            ui.focusKey(id("find pet"));
        }
        familyButton(family);
    }
    ui.enabled = !modal && !downloads.busy() && !importing &&
                 (wasSelecting || size_t(installedCount) < index.size() ||
                  std::any_of(index.begin(), index.end(), [&](const auto &e) { return supply.updateAvailable(e.name); }));
    const bool toggle = button(ui, id("select pets"), select, wasSelecting ? L"Cancel" : L"Select",
                               false, wasSelecting ? Icon::None : Icon::Check,
                               wasSelecting ? L"Cancel selection" : L"Select multiple pets");
    if (escape && downloads.busy())
        downloads.cancel();
    else if ((toggle || escape) && ui.enabled) {
        downloads.selectMode(!wasSelecting);
        selectionTab = libraryTab == newShelf ? newPicks : libraryTab == 2 ? 1 : 0;
        resettingLibrary = true;
        ui.focusKey(id("select pets"), !ui.in.released);
    }
    ui.enabled = !modal;
    const bool selecting = downloads.selecting();
    const Box tabs{x, compact ? 149. : 110., wide, 36};
    const vector<wstring> titles =
        selecting ? vector<wstring>{L"Available", L"Favorites", L"New",
                                    L"Selected (" + std::to_wstring(downloads.selected().size()) + L")"}
                  : vector<wstring>{L"All", compact ? L"On PC" : L"On this PC", L"Favorites",
                                    L"Available", L"Mine", L"New"};
    auto &pageTab = selecting ? selectionTab : libraryTab;
    const int tab = ui.segments(id("library tabs"), tabs, titles, pageTab);
    if (tab != pageTab)
        pageTab = tab, resettingLibrary = true;
    const bool mine = !selecting && libraryTab == 4;
    const bool fresh = selecting ? selectionTab == newPicks : libraryTab == newShelf;
    const auto needle = lowerCase(query);
    vector<wstring> shown, optional;
    auto filter = [&](const wstring &pet) {
        const auto *f = prefs.file(pet);
        if (!f)
            return;
        const bool ready = f->available();
        const bool offered = !mine && (!ready || supply.updateAvailable(pet));
        if (selecting && selectionTab == reviewPicks) {
            if (offered && downloads.selected().contains(pet)) {
                shown.push_back(pet);
                optional.push_back(pet);
            }
            return;
        }
        if ((libraryFamily >= 0 && f->family != libraryFamily) || (fresh && !newIn070(pet)))
            return;
        if (selecting ? !offered || (selectionTab == 1 && !prefs.favoritePets.contains(pet))
                      : (libraryTab == 1 && !ready) ||
                            (libraryTab == 2 && !prefs.favoritePets.contains(pet)) ||
                            (libraryTab == 3 && !offered))
            return;
        const auto moves = prefs.profile(pet).movement.value_or(f->family);
        if (!needle.empty() && lowerCase(prefs.called(pet) + L" " + f->name + L" " + f->breed + L" " +
                                         speciesInfo(f->family).title + L" " + speciesInfo(moves).title)
                                       .find(needle) == wstring::npos)
            return;
        shown.push_back(pet);
        if (offered)
            optional.push_back(pet);
    };
    if (mine) {
        const auto designs = prefs.made();
        for (auto it = designs.rbegin(); it != designs.rend(); ++it)
            filter(*it);
    } else
        for (const auto &e : supply.entries())
            filter(e.name);

    wstring status = downloads.notice;
    if (status.empty()) {
        if (selecting)
            status = std::to_wstring(shown.size()) + (shown.size() == 1 ? L" pet " : L" pets ") +
                     (selectionTab == reviewPicks ? L"selected" : L"available");
        else
            status = std::to_wstring(installedCount) + L" of " + std::to_wstring(index.size()) +
                     L" on this PC";
    }
    ui.words(status, {heading + 1, 84, 146, 17}, {12, 600}, ui.look.soft());

    const auto &recipe = pendingPet.profile;
    const auto wanted = !recipe.base.empty()      ? recipe.base
                        : prefs.restoreID.empty() ? wstring{}
                                                  : prefs.base(prefs.restoreID);
    if (!mine && !selecting) {
        // Snapshot membership once. A batch can finish as this was drawn.
        std::set<wstring> missing;
        for (const auto &name : optional)
            if (!supply.ready(name))
                missing.insert(name);
        const auto rank = [&](const wstring &name) {
            return name == wanted                  ? 0
                   : name == prefs.base(prefs.cat) ? 1
                   : missing.contains(name)        ? 3
                                                   : 2;
        };
        std::stable_sort(shown.begin(), shown.end(),
                         [&](const auto &a, const auto &b) { return rank(a) < rank(b); });
    }
    double y = tabs.bottom() + 10;
    if (!wanted.empty() && !selecting) {
        const wstring who = !recipe.base.empty() ? recipe.nickname : prefs.called(prefs.restoreID);
        const wstring verb = recipe.base.empty() ? L"Restore " : L"Continue importing ";
        const bool installed = supply.ready(wanted);
        const auto title = who.empty() ? wanted : who;
        wstring message = verb + title;
        if (!installed)
            message += title == wanted ? L"  ·  " + volumeOf(wanted) : L"  ·  Needs " + wanted;
        ui.fill({x, y, wide, 44}, ui.look.pale(), 15);
        const double room = wide - (compact ? 184 : 220);
        ui.words(message, {x + 12, y, room, 44}, ui.fitted(message, {15, 700}, room, .7), text);
        ui.enabled = !modal && !downloads.busy() && !importing && !selecting;
        if (button(ui, id("restore pet"),
                   {end - (compact ? 164 : 198), y + 6, compact ? 114. : 146., 32},
                   (installed ? L"Use " : L"Get ") + wanted, true)) {
            activate(wanted);
            return;
        }
        if (button(ui, id("dismiss restore"), {end - 42, y + 6, 32, 32}, L"", false, Icon::Cross,
                   L"Dismiss this request")) {
            if (!recipe.base.empty())
                pendingPet = {};
            else {
                prefs.restoreID.clear();
                changed();
            }
        }
        ui.enabled = !modal;
        y += 54;
    }
    const double gutter = 10;
    const int columns = std::clamp(int((wide + gutter) / 177), 2, 7);
    const int rows = (int(shown.size()) + columns - 1) / columns;
    const double w = (wide + gutter) / columns - gutter;
    const Box footer{x, all.h - (compact ? 90 : 52), wide, compact ? 76. : 34.};
    const Box view{x - 3, y, wide + 6, std::max(1., footer.y - y - 12)};
    const double h = std::clamp((view.h - gutter) * .5, 134., 190.);
    const double length = rows * (h + gutter) - gutter;
    const auto list = id("library list");
    if (std::exchange(resettingLibrary, false))
        ui.jump(list, 0);
    int tabStop = 0;
    if (selecting && !modal && !downloads.busy()) {
        // An arrow explores the grid, Space checks the focused pet. Keep the
        // entire keyboard target visible, even across a virtualized row.
        const int n = int(shown.size());
        for (int i = 0; i < n; ++i) {
            if (!ui.selected(checkKey(shown[i])))
                continue;
            if ((ui.in.wheel && ui.over(view)) || ui.in.key == VK_PRIOR || ui.in.key == VK_NEXT) {
                ui.focusKey(0, false);
                break;
            }
            const bool home = ui.take(VK_HOME), endKey = ui.take(VK_END);
            const int step = home                ? 1
                             : endKey            ? -1
                             : ui.take(VK_LEFT)  ? -1
                             : ui.take(VK_RIGHT) ? 1
                             : ui.take(VK_UP)    ? -columns
                             : ui.take(VK_DOWN)  ? columns
                                                 : 0;
            int next = home ? 0 : endKey ? n - 1 : i + step;
            if (next < 0 || next >= n)
                next = i;
            tabStop = next;
            if (step || ui.in.key == VK_SPACE || ui.in.key == VK_RETURN)
                ui.focusKey(checkKey(shown[next]));
            if (ui.focus(checkKey(shown[next]))) {
                const double start = next / columns * (h + gutter);
                ui.reveal(list, start, start + h, view.h);
            }
            break;
        }
    }
    const double scroll = ui.scroll(list, view, std::max(0., length));
    if (!modal) {
        if (ui.take(VK_PRIOR))
            ui.reveal(list, scroll - view.h, scroll, view.h);
        if (ui.take(VK_NEXT))
            ui.reveal(list, scroll + view.h, scroll + 2 * view.h, view.h);
    }
    if (shown.empty()) {
        const auto empty = selecting && selectionTab == reviewPicks ? L"No pets selected yet"
                           : selecting                             ? L"No available pets match"
                           : !needle.empty() || libraryFamily >= 0 ? L"No matching pets"
                           : mine            ? L"Make a copy or import a pet to start your collection."
                           : libraryTab == 2 ? L"Choose a heart to save a favorite."
                           : libraryTab == 3 ? L"All pets are installed."
                                             : L"No matching pets";
        ui.words(empty, view, ui.fitted(empty, {18, 600}, view.w - 8, .62), ui.look.soft(),
                 Side::Middle);
    }
    wstring use, customizeID;
    ui.clip(view);
    for (int i = 0; i < int(shown.size()); ++i) {
        const Box b{x + (i % columns) * (w + gutter), y + (i / columns) * (h + gutter) - scroll, w, h};
        const bool visible = b.bottom() > y && b.y < view.bottom();
        if (!visible && !selecting)
            continue;
        const auto &pet = shown[i];
        const auto *file = prefs.file(pet);
        const auto &name = file->name;
        const auto &profile = prefs.profile(pet);
        const bool ready = file->available(), active = prefs.cat == pet,
                   liked = prefs.favoritePets.contains(name);
        const bool update = !mine && ready && supply.updateAvailable(name);
        const bool available = !ready || update;
        const Id code = std::hash<wstring>{}(pet);
        const auto key = checkKey(pet);
        if (selecting) {
            ui.enabled = !modal && available && !downloads.busy() && !importing;
            if (ui.hit(key, b, i == tabStop)) {
                downloads.mark({name}, !downloads.selected().contains(name));
                if (selectionTab == reviewPicks && !downloads.selected().contains(name)) {
                    if (shown.size() == 1)
                        ui.focusKey(id("library tabs"));
                    else
                        ui.focusKey(checkKey(shown[i + 1 < int(shown.size()) ? i + 1 : i - 1]),
                                    !ui.in.released);
                }
                ui.again();
            }
            if (visible)
                ui.describe(key, b.shared(view),
                            (update ? L"Update " : L"") + prefs.called(pet) + L", " + file->breed +
                                L", " + volumeOf(name), Ui::Role::Check,
                            available && downloads.selected().contains(name));
            ui.enabled = !modal;
            if (!visible)
                continue;
        }
        const bool checked = selecting && available && downloads.selected().contains(name);
        const double glow = selecting && available && !downloads.busy() ? ui.lit(key, ui.over(b)) : 0;
        ui.fill(b, mix(ui.look.card(), ui.look.fullLit(), glow), 22);
        if (checked || (active && !selecting))
            ui.edge(b, ui.look.strong(), 2.5, 22);
        // Each card is a little arched window in the family's color.
        const bool offerUpdate = update && !selecting;
        // Leave the whole portrait visible between the heart and Update,
        // including in a two-column panel with a tall row.
        const double side = std::min(h - 92, (w - (offerUpdate ? 108 : 66)) / 1.12);
        const double cx = offerUpdate ? std::min(b.middle().x, b.right() - 69 - side * .56) : b.middle().x;
        const Spot center{cx, b.y + 9 + side / 2};
        const auto tint = familyInk(int(file->family));
        const double r = side * .56;
        const Box frame{center.x - r, center.y - side * .5, 2 * r, side};
        ui.clip({frame.x, frame.y, frame.w, r + 1});
        ui.disc({center.x, frame.y + r}, r, mix(tint, ui.look.card(), .22));
        ui.unclip();
        ui.fill({frame.x, frame.y + r, frame.w, side - r}, tint, std::min(10., side * .14));
        // The straight sides meet the arch at its widest point. Only the
        // bottom corners round in. Do not leave a seam beside the portrait.
        ui.fill({frame.x, frame.y + r - 1, frame.w, side * .27 + 1}, tint);
        ui.blend({frame.x, frame.y + r - 1, frame.w, side * .21}, mix(tint, ui.look.card(), .22), tint,
                 true);
        const auto raw =
            !profile.face.empty() ? Resource{profile.face.data(), profile.face.size()} : file->face;
        auto &image = portraits[L"album/" + pet];
        if (!image && raw) {
            int pw = 0, ph = 0;
            if (const auto px = decode(raw, pw, ph); !px.empty())
                image = ui.art(px.data(), pw, ph, pw * 4, pw / 48., .5, 1);
        }
        ui.clip(frame);
        if (image)
            ui.place(image, {center.x, frame.bottom() + side * .015},
                     side * .91 / std::max(image.w, image.h));
        else
            ui.icon(Icon::Paw, center, side * .43, with(Look::soot));
        ui.unclip();
        if (selecting && available) {
            const Spot center{b.right() - 20, b.y + 20};
            ui.disc(center, 10, checked ? ui.look.strong() : ui.look.pale());
            if (checked)
                ui.icon(Icon::Check, center, 13, ui.look.onStrong());
            else
                ui.ring(center, 10, ui.look.ink(.72), 1.8);
        } else if (!selecting && !mine) {
            const Box heartBox{b.x + 5, b.y + 5, 32, 32};
            const auto key = id("heart") ^ code;
            ui.describe(key, heartBox, (liked ? L"Unfavorite " : L"Favorite ") + name);
            if (ui.press(key, heartBox, Press::bare(32, 14),
                         [&](const Box &at, Colour ink) { heart(ui, at.middle(), liked, ink); })) {
                if (liked)
                    prefs.favoritePets.erase(name);
                else
                    prefs.favoritePets.insert(name);
                changed();
            }
            ui.help(key, heartBox, liked ? L"Remove from favorites" : L"Keep in favorites");
            if (update) {
                const bool enabled = ui.enabled;
                ui.enabled &= !downloads.busy() && !importing;
                const Box action{b.right() - 66, b.y + 7, 60, 27};
                const Id id_ = id("refresh body") ^ code;
                const auto text = L"Update " + name + L" · " + volumeOf(name);
                if (button(ui, id_, action, L"Update", false, Icon::None, text)) {
                    downloads.start({name}, false, true);
                    ui.again();
                }
                ui.help(id_, action, text + L". Keep your saved looks and current pet.");
                ui.enabled = enabled;
            }
        }
        const auto title = prefs.called(pet);
        const auto *e = supply.find(name);
        const auto reason = prefs.libraryReason(name);
        wstring detail = file->breed;
        if (detail.empty()) {
            detail = speciesInfo(file->family).noun;
            detail.front() = wchar_t(std::towupper(detail.front()));
        }
        if (mine) {
            const auto edits =
                profile.animations
                    ? std::count_if(profile.animations->begin(), profile.animations->end(),
                                    [](const auto &a) { return a.clip >= 0; })
                    : 0;
            detail = ready ? wstring(appearanceNoun(name, speciesInfo(profile.movement.value_or(file->family)).noun))
                           : L"Needs " + name;
            if (edits && ready)
                detail += L" · " + std::to_wstring(edits) + L" edited";
        } else if (!ready && e && !selecting)
            detail += L" · " + volumeOf(name);
        else if (libraryTab == 1 && !reason.empty())
            detail += L" · " + reason;
        ui.words(title, {b.x + 6, b.bottom() - 81, b.w - 12, 22},
                 ui.fitted(title, {17, 800}, b.w - 14, .45), text, Side::Middle);
        ui.words(detail, {b.x + 5, b.bottom() - 60, b.w - 10, 18},
                 ui.fitted(detail, {12.5, 600}, b.w - 12, .6), ui.look.soft(), Side::Middle);
        if (selecting) {
            const Box label{b.x + 10, b.bottom() - 38, b.w - 20, 30};
            const bool getting = downloads.current() == name;
            const wstring action = getting ? (downloads.updating(name) ? L"Updating…" : L"Getting…")
                                   : update ? L"Update · " + volumeOf(name)
                                   : ready ? L"On this PC" : L"Get · " + volumeOf(name);
            ui.words(action, label, ui.fitted(action, {14, 700}, label.w, .8),
                     available ? text : ui.look.soft(), Side::Middle);
            if (ui.focus(key))
                ui.focusRing(b.in(4), 15, 0);
            continue;
        }
        const bool extra = ready && (mine || reason.empty());
        const Box choose{b.x + 10, b.bottom() - 38, b.w - 20 - (extra ? 36 : 0), 30};
        ui.enabled = !modal && !importing && !downloads.busy();
        const wstring action = ready ? (active ? L"Selected" : L"Use")
                               : downloads.busy() && downloads.current() == name ? L"Getting…"
                               : mine                                            ? L"Restore"
                                                                                 : L"Get";
        if (button(ui, id("library pet") ^ code, choose, action, !ready || active, Icon::None,
                   action + L" " + title) &&
            !active)
            use = pet;
        if (extra) {
            ui.enabled = !modal && !downloads.busy() && !importing;
            if (button(ui, id("library extra") ^ code, {choose.right() + 6, choose.y, 30, 30}, L"",
                       false, mine ? Icon::Sliders : Icon::Bin,
                       (mine ? L"Customize " : L"Remove ") + title)) {
                if (mine)
                    customizeID = pet;
                else
                    removing = name;
            }
        }
        ui.enabled = !modal;
    }
    ui.unclip();
    if (!use.empty()) {
        if (mine && !prefs.available(use)) {
            prefs.restoreID = use;
            changed();
            browse(prefs.file(use)->family);
        } else
            activate(use);
        return;
    }
    if (!customizeID.empty()) {
        prefs.choose(customizeID);
        changed();
        closeLibrary();
        house.customize(false);
        return;
    }
    if (length > view.h) {
        const double thumb = std::max(18., view.h * view.h / length);
        ui.fill({view.right() + 5, y + scroll * (view.h - thumb) / (length - view.h), 4, thumb},
                ui.look.ink(.46), 2);
    }
    libraryFooter(footer, optional, shown.size(), modal);
    if (!removing.empty() || !requested.empty())
        confirmLibrary();
}

void Pages::libraryFooter(const Box &area, const vector<wstring> &optional, size_t shown, bool modal) {
    auto &downloads = *house.downloads;
    const bool compact = area.h > 40;
    const double x = area.x, end = area.right(), y = area.bottom() - 34;
    const auto status = [&](const Box &box, const wstring &line) {
        ui.words(line, box, ui.fitted(line, {14, 650}, box.w, .7), ui.look.ink(), Side::Middle);
    };
    ui.enabled = !modal;
    if (downloads.busy()) {
        const auto fraction = downloads.fraction();
        const auto total = downloads.count();
        const auto done = downloads.completed();
        const wstring count =
            total > 1 ? L"  ·  " + std::to_wstring(done) + L" of " + std::to_wstring(total) + L" complete"
                      : L"";
        const auto target = downloads.current();
        const wstring current =
            (downloads.stopping() ? L"Stopping…" : (downloads.updating(target) ? L"Updating " : L"Getting ") + target) + count +
            L"  ·  " + std::to_wstring(int(fraction * 100)) + L"%";
        const double width = area.w - (compact ? 0 : 122);
        ui.words(current, {x, area.y - 3, width, 24}, ui.fitted(current, {15, 700}, width, .74),
                 ui.look.ink());
        ui.fill({x, area.y + 25, width, 6}, ui.look.groove(), 3);
        ui.fill({x, area.y + 25, width * fraction, 6}, ui.look.strong(), 3);
        ui.enabled = !modal && !downloads.stopping();
        if (button(ui, id("cancel pets"), {end - 104, y, 104, 34}, L"Cancel"))
            downloads.cancel();
        ui.enabled = !modal;
        ui.again(.05);
        return;
    }

    const bool chosen = !downloads.pack.empty(), selecting = downloads.selecting();
    const Box pack{x, y, compact ? 116. : 126., 34};
    if (button(ui, id("offline pack"), pack, chosen ? L"Clear pack" : L"Choose pack", false, Icon::None,
               chosen ? downloads.pack.filename().wstring()
                      : L"Choose Shadow’s offline .shadowpack file")) {
        if (chosen)
            downloads.choosePack({});
        else
            house.pick(false);
    }
    const auto error = [&](const Box &box) {
        if (button(ui, id("library error"), box, L"Failed", false, Icon::Question, downloads.issue))
            house.issue(downloads.issue);
    };
    if (selecting) {
        const auto &picks = downloads.selected();
        const bool allShown =
            !optional.empty() && std::all_of(optional.begin(), optional.end(),
                                             [&](const auto &pet) { return picks.contains(pet); });
        const Box toggle{pack.right() + 8, y, compact ? 125. : 132., 34};
        const Box clear{toggle.right() + 8, y, compact ? end - toggle.right() - 8 : 92., 34};
        const Box get{end - 148, area.y, 148, 34};
        ui.enabled = !modal && !importing && !optional.empty();
        if (selectionTab == reviewPicks) {
            ui.enabled = !modal && !importing;
            if (button(ui, id("add more"), toggle, L"Add more", false, Icon::Plus)) {
                selectionTab = 0;
                resettingLibrary = true;
                ui.focusKey(id("library tabs"), !ui.in.released);
            }
        } else if (button(ui, id("select shown"), toggle, allShown ? L"Clear shown" : L"Select shown",
                          false, Icon::None,
                          allShown ? L"Clear only available pets in these results"
                                   : L"Select all available pets in these results") ||
                   (ui.enabled && ui.take('A', true))) {
            downloads.mark(optional, !allShown);
            ui.again();
        }
        ui.enabled = !modal && !importing;
        if (!downloads.issue.empty())
            error(clear);
        else {
            ui.enabled &= !picks.empty();
            if (button(ui, id("clear picks"), clear, L"Clear all")) {
                downloads.mark({picks.begin(), picks.end()}, false);
                ui.again();
            }
        }
        const double from = compact ? x : clear.right() + 6;
        const wstring count = std::to_wstring(picks.size()) + L" selected";
        const wstring size = volumeOf(picks);
        const wstring line = count + L"  ·  " + size;
        const double room = get.x - from - 6;
        if (picks.empty())
            status({from, area.y, room, 34}, L"Choose one or more pets");
        else {
            const double label = ui.wide(count, {14, 750});
            const int faces =
                std::min({int(picks.size()), 5, std::max(0, int((room - label - 21) / 21))});
            double left = from + (room - label - (faces ? faces * 21 + 17 : 0)) * .5;
            int drawn = 0;
            for (const auto &pet : picks) {
                if (drawn++ == faces)
                    break;
                const Spot center{left + 14, area.y + 17};
                ui.disc(center, 16, ui.look.page());
                ui.disc(center, 14.5, ui.look.card());
                if (const auto &art = face(pet))
                    ui.place(art, center + Spot{0, 2}, 24. / art.w);
                left += 21;
            }
            if (faces)
                left += 17;
            ui.words(count, {left, area.y, label, 18}, {14, 750}, ui.look.ink());
            ui.words(size, {left, area.y + 18, label, 16}, {12, 650}, ui.look.soft());
        }
        ui.enabled = !modal && !importing && !picks.empty();
        const auto updates = std::count_if(picks.begin(), picks.end(), [](const auto &name) {
            return PetSupply::shared().updateAvailable(name);
        });
        const wstring action = !updates ? L"Get selected" : size_t(updates) == picks.size()
                                   ? L"Update selected" : L"Get and update";
        if (button(ui, id("get selected"), get, action, true, Icon::None,
                   action + L", " + line + L". Keep the current pet.")) {
            downloads.getSelected();
            ui.again();
        }
    } else {
        const Box import{pack.right() + 8, y, 100, 34};
        if (button(ui, id("library import"), import, L"Import", false, Icon::Down)) {
            const int choice = house.audition({L"Import pet or animation…", L"Import geometry only…"});
            if (choice == 0)
                house.petFile(false);
            if (choice == 1)
                house.geometryOnly();
        }
        vector<wstring> missing, updates;
        for (const auto &name : optional)
            (PetSupply::shared().updateAvailable(name) ? updates : missing).push_back(name);
        const bool both = !missing.empty() && !updates.empty();
        const double from = compact ? x : import.right() + 8;
        const double errorWidth = !downloads.issue.empty() && both ? 70. : 0.;
        const double width = both ? (end - from - errorWidth - 8) / 2 : 196.;
        const Box get{end - width, area.y, width, 34};
        const Box update{both ? get.x - width - 8 : get.x, area.y, width, 34};
        const Box message{from, area.y, (optional.empty() ? end : update.x - 8) - from, 34};
        if (!downloads.issue.empty())
            error(message);
        else if (!both)
            status(message, std::to_wstring(shown) + (shown == 1 ? L" pet" : L" pets") +
                                (chosen && !compact ? L"  ·  Offline pack" : L""));
        if (!updates.empty() &&
            button(ui, id("update shown"), update,
                   L"Update " + std::to_wstring(updates.size()) + L" · " + volumeOf(updates),
                   false, Icon::None, L"Update installed pets shown by these filters"))
            requested = updates;
        if (!missing.empty() &&
            button(ui, id("add shown"), get,
                   L"Get " + std::to_wstring(missing.size()) +
                       (both ? L"" : missing.size() == 1 ? L" pet" : L" pets") + L" · " + volumeOf(missing),
                   false, Icon::None, L"Get all available pets shown by these filters"))
            requested = missing;
    }
    ui.enabled = !modal;
}

void Pages::confirmLibrary() {
    const Look prior = ui.look;
    auto &downloads = *house.downloads;
    const bool remove = !removing.empty();
    const bool updating = !requested.empty() && std::all_of(requested.begin(), requested.end(),
        [](const auto &name) { return PetSupply::shared().updateAvailable(name); });
    const wstring verb = updating ? L"Update " : L"Get ";
    const wstring title = remove ? L"Remove " + removing + L" from this PC?"
                                 : verb + std::to_wstring(requested.size()) +
                                       (requested.size() == 1 ? L" pet?" : L" pets?");
    const auto message =
        remove ? L"You can get this pet again from the library. Your settings will stay here."
        : updating ? L"Each new model is checked before it replaces the old one. Your pet, looks and outfits stay selected."
               : L"Only the pets shown by your filters will be added. You can remove them later.";
    bool open = true;
    ui.enabled = true;
    ui.isolate();
    auto card = ui.card(title, all, std::min(440., all.w - 24), 196, open, false);
    ui.paragraph(message, {card.x, card.y, card.w, 52}, {15, 500}, ui.look.soft());
    const Box go{card.right() - 154, card.bottom() - 38, 154, 38}, cancel{go.x - 120, go.y, 112, 38};
    const auto action = remove ? L"Remove" : verb + volumeOf(requested);
    ui.describe(id("cancel library"), cancel, L"Cancel");
    ui.describe(id("confirm library"), go, action);
    if (ui.press(id("cancel library"), cancel, Press::pale(38), L"Cancel"))
        open = false;
    if (ui.press(id("confirm library"), go, Press::strong(38), action) && open && !downloads.busy()) {
        open = false;
        if (remove) {
            try {
                if (!prefs.protects(removing))
                    PetSupply::shared().remove(removing);
                downloads.issue.clear();
            } catch (const std::exception &e) {
                downloads.issue = wide(e.what());
            }
        } else
            downloads.start(requested, false);
    }
    if (!open) {
        removing.clear();
        requested.clear();
        ui.again();
    }
    ui.look = prior;
    ui.level = 0;
}
} // namespace win
