#include "Pages.hpp"

namespace win {
namespace {
wstring volumeOf(const vector<wstring> &names) {
    uint64_t bytes = 0;
    for (const auto &name : names)
        if (const auto *item = PetSupply::shared().find(name))
            bytes += item->length;
    return number(std::ceil(bytes / 100000.) / 10.) + L" MB";
}
wstring lowerCase(wstring text) {
    if (!text.empty())
        CharLowerBuffW(text.data(), DWORD(text.size()));
    const auto start = text.find_first_not_of(L" \t");
    return start == wstring::npos ? wstring{}
                                  : text.substr(start, text.find_last_not_of(L" \t") + 1 - start);
}
vector<wstring> familyTitles() {
    vector<wstring> names;
    for (auto f : families)
        names.emplace_back(speciesInfo(f).title);
    return names;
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
    const double h = (b.h - 5) / 2, left = (b.w - 7) * .47;
    const Box picker{b.x, b.y, left, h}, shelf{picker.right() + 7, b.y, b.w - left - 7, h};
    const auto control = Press::pill(9, 14);
    const auto open = [&](int family) {
        if (where == Where::Panel)
            house.browse(family);
        else
            browse(family);
        ui.again();
    };
    const wstring family = speciesInfo(prefs.family()).title;
    if (ui.press(id("kinds"), picker, control, family, Icon::Down, L"Choose a family")) {
        auto names = familyTitles();
        for (auto f : families)
            if (CatFile::kind(f).empty())
                names[f] += L"   ·   Get pets";
        const int index = house.audition(names);
        if (index >= 0 && size_t(index) < std::size(families)) {
            if (CatFile::kind(families[index]).empty())
                open(index);
            else {
                prefs.chooseKind(families[index]);
                known = false;
                changed();
            }
        }
    }
    ui.describe(id("kinds"), picker, L"Family, " + family);
    const wstring label = downloads.busy() ? L"Getting " + downloads.current() : L"Pet library";
    if (ui.press(id("pet library"), shelf, control, label, Icon::Grid,
                 L"Browse every pet, favorites and saved designs"))
        open(-1);
    ui.describe(id("pet library"), shelf, label);
    const Box copy = picker.moved(0, h + 5), other = shelf.moved(0, h + 5);
    if (ui.press(id("copy pet"), copy, control, L"Make a copy", Icon::None,
                 L"Start a new design with this look and all its animations")) {
        house.copy();
        ui.again();
    }
    ui.describe(id("copy pet"), copy, L"Make a copy");
    const auto &missing = prefs.restoreID;
    const wstring name = prefs.base(prefs.cat);
    const bool loved = prefs.favoritePets.contains(name);
    const wstring text = !missing.empty() ? L"Restore " + prefs.base(missing)
                         : loved          ? L"Favorited"
                                          : L"Favorite";
    const bool tapped = ui.press(id("quick favorite"), other, control, [&](const Box &at, Colour ink) {
        const auto font = ui.fitted(text, {14, 650}, at.w - 32, .7);
        const double x = at.middle().x - (ui.wide(text, font) + 24) / 2;
        if (missing.empty())
            heart(ui, {x + 10, at.middle().y}, loved, ink);
        else
            ui.icon(Icon::Restore, {x + 10, at.middle().y}, 16, ink);
        ui.words(text, {x + 24, at.y, 0, at.h}, font, ink);
    });
    ui.describe(id("quick favorite"), other, text);
    if (tapped) {
        if (!missing.empty())
            open(int(prefs.file(missing)->family));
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
    turn(Page::Cats);
    libraryFamily = family >= 0 && size_t(family) < std::size(families) ? family : -1;
    if (!pending.profile.base.empty() || !browsing)
        pendingPet = std::move(pending);
    house.downloads->stay();
    libraryTab = 0;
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
    const double wide = std::min(all.w - 48, 1160.), x = (all.w - wide) * .5, end = x + wide;
    const auto text = ui.look.ink();
    const auto button = [&](Id key, Box b, const wstring &title, bool strong = false,
                            Icon icon = Icon::None, const wstring &helpText = {}) {
        const auto style = Press{strong ? Press::Strong : Press::Pale, b.h, 10, 14, 700};
        ui.describe(key, b, helpText.empty() ? title : helpText);
        return ui.press(key, b, style, title, icon, helpText);
    };
    if (button(id("back from library"), {x, 64, 84, 34}, L"Back", false, Icon::Previous) ||
        (!modal && ui.take(VK_ESCAPE))) {
        closeLibrary();
        cats();
        return;
    }
    const auto &index = supply.entries();
    const auto installedCount =
        std::count_if(index.begin(), index.end(), [&](const auto &e) { return supply.ready(e.name); });
    ui.words(L"Pet library", {x + 98, 55, 208, 30}, {22, 800}, text);
    ui.words(std::to_wstring(installedCount) + L" of " + std::to_wstring(index.size()) + L" on this PC",
             {x + 99, 84, 184, 17}, {12, 600}, ui.look.soft());
    const double searchWidth = std::clamp(wide - 484, 190., 326.);
    const Box search{end - searchWidth - 148, 64, searchWidth, 34};
    if (ui.field(id("find pet"), search, query, L"Name, family or breed", {14, 600}, 32).changed)
        resettingLibrary = true;
    const wstring family =
        libraryFamily < 0 ? L"All families" : speciesInfo(SCSpecies(libraryFamily)).title;
    if (button(id("library family"), {end - 140, 64, 140, 34}, family, false, Icon::Down)) {
        auto names = familyTitles();
        names.insert(names.begin(), L"All families");
        const int next = house.audition(names);
        if (next >= 0 && size_t(next) < names.size())
            libraryFamily = next - 1, resettingLibrary = true;
    }
    const int tab =
        ui.segments(id("library tabs"), {x, 110, wide, 36},
                    {L"All", L"On this PC", L"Favorites", L"Available", L"Mine"}, libraryTab);
    if (tab != libraryTab)
        libraryTab = tab, resettingLibrary = true;
    const bool mine = libraryTab == 4;
    const auto needle = lowerCase(query);
    vector<wstring> shown, optional;
    auto filter = [&](const wstring &pet) {
        const auto *f = prefs.file(pet);
        if (!f || (libraryFamily >= 0 && f->family != libraryFamily))
            return;
        const bool ready = f->available();
        if ((libraryTab == 1 && !ready) || (libraryTab == 2 && !prefs.favoritePets.contains(pet)) ||
            (libraryTab == 3 && ready))
            return;
        const auto moves = prefs.profile(pet).movement.value_or(f->family);
        if (!needle.empty() && lowerCase(prefs.called(pet) + L" " + f->name + L" " + f->breed + L" " +
                                         speciesInfo(f->family).title + L" " + speciesInfo(moves).title)
                                       .find(needle) == wstring::npos)
            return;
        shown.push_back(pet);
        if (!ready && !mine)
            optional.push_back(pet);
    };
    if (mine) {
        const auto designs = prefs.made();
        for (auto it = designs.rbegin(); it != designs.rend(); ++it)
            filter(*it);
    } else
        for (const auto &e : supply.entries())
            filter(e.name);

    const auto &recipe = pendingPet.profile;
    const auto wanted = !recipe.base.empty()      ? recipe.base
                        : prefs.restoreID.empty() ? wstring{}
                                                  : prefs.base(prefs.restoreID);
    if (!mine) {
        // Snapshot membership once. A batch can finish as this was drawn.
        const std::set<wstring> missing(optional.begin(), optional.end());
        const auto rank = [&](const wstring &name) {
            return name == wanted                  ? 0
                   : name == prefs.base(prefs.cat) ? 1
                   : missing.contains(name)        ? 3
                                                   : 2;
        };
        std::stable_sort(shown.begin(), shown.end(),
                         [&](const auto &a, const auto &b) { return rank(a) < rank(b); });
    }
    double y = 156;
    if (!wanted.empty()) {
        const wstring who = !recipe.base.empty() ? recipe.nickname : prefs.called(prefs.restoreID);
        const wstring verb = recipe.base.empty() ? L"Restore " : L"Continue importing ";
        const bool installed = supply.ready(wanted);
        const auto title = who.empty() ? wanted : who;
        wstring message = verb + title;
        if (!installed)
            message += title == wanted ? L"  ·  " + volumeOf({wanted}) : L"  ·  Needs " + wanted;
        ui.fill({x, y, wide, 44}, ui.look.pale(), 15);
        ui.words(message, {x + 14, y, wide - 220, 44}, ui.fitted(message, {15, 700}, wide - 220, .7),
                 text);
        ui.enabled = !modal && !downloads.busy() && !importing;
        if (button(id("restore pet"), {end - 198, y + 6, 146, 32},
                   (installed ? L"Use " : L"Get ") + wanted, true)) {
            activate(wanted);
            return;
        }
        if (button(id("dismiss restore"), {end - 42, y + 6, 32, 32}, L"", false, Icon::Cross,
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
    const int columns = std::clamp(int((wide + gutter) / 164), 4, 7);
    const int rows = (int(shown.size()) + columns - 1) / columns;
    const double w = (wide + gutter) / columns - gutter;
    // A 500-point window still fits two complete rows of buttons without a banner.
    const double h = std::clamp((all.h - y - 76) * .5, 134., 190.);
    const Box view{x - 3, y, wide + 6, all.h - y - 66};
    const double length = rows * (h + gutter) - gutter;
    const auto list = id("library list");
    if (std::exchange(resettingLibrary, false))
        ui.reveal(list, 0, 0, view.h);
    const double scroll = ui.scroll(list, view, std::max(0., length));
    if (!modal) {
        if (ui.take(VK_PRIOR))
            ui.reveal(list, scroll - view.h, scroll, view.h);
        if (ui.take(VK_NEXT))
            ui.reveal(list, scroll + view.h, scroll + 2 * view.h, view.h);
    }
    if (shown.empty()) {
        const auto empty = !needle.empty() || libraryFamily >= 0 ? L"No matching pets"
                           : mine            ? L"Make a copy or import a pet to start your collection."
                           : libraryTab == 2 ? L"Choose a heart to save a favorite."
                           : libraryTab == 3 ? L"All pets are installed."
                                             : L"No matching pets";
        ui.words(empty, view, {18, 600}, ui.look.soft(), Side::Middle);
    }
    wstring use, customizeID;
    ui.clip(view);
    for (int i = 0; i < int(shown.size()); ++i) {
        const Box b{x + (i % columns) * (w + gutter), y + (i / columns) * (h + gutter) - scroll, w, h};
        if (b.bottom() <= y || b.y >= view.bottom())
            continue;
        const auto &pet = shown[i];
        const auto *file = prefs.file(pet);
        const auto &name = file->name;
        const auto &profile = prefs.profile(pet);
        const bool ready = file->available(), active = prefs.cat == pet,
                   liked = prefs.favoritePets.contains(name);
        const Id code = std::hash<wstring>{}(pet);
        ui.fill(b, ui.look.pale(), 19);
        if (active)
            ui.edge(b, ui.look.strong(), 2, 19);
        const double side = h - 90;
        const Spot center{b.middle().x, b.y + 9 + side / 2};
        const auto color = profile.pageDye() ? Finish::rgb(*profile.pageDye()) : file->eye;
        ui.disc(center, side / 2, with(Look::readable({color[0], color[1], color[2]})));
        if (const auto &art = face(pet))
            ui.place(art, {center.x, center.y + side * .08}, side * .84 / art.w);
        if (!mine) {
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
            detail = ready ? wstring(speciesInfo(profile.movement.value_or(file->family)).noun)
                           : L"Needs " + name;
            if (edits && ready)
                detail += L" · " + std::to_wstring(edits) + L" edited";
        } else if (!ready && e)
            detail += L" · " + volumeOf({name});
        else if (libraryTab == 1 && !reason.empty())
            detail += L" · " + reason;
        ui.words(title, {b.x + 6, b.bottom() - 81, b.w - 12, 22},
                 ui.fitted(title, {17, 800}, b.w - 14, .65), text, Side::Middle);
        ui.words(detail, {b.x + 5, b.bottom() - 60, b.w - 10, 18},
                 ui.fitted(detail, {12.5, 600}, b.w - 12, .7), ui.look.soft(), Side::Middle);
        const bool extra = ready && (mine || reason.empty());
        const Box choose{b.x + 10, b.bottom() - 38, b.w - 20 - (extra ? 36 : 0), 30};
        ui.enabled = !modal && !importing && (ready || !downloads.busy());
        const wstring action = ready ? (active ? L"Selected" : L"Use")
                               : downloads.busy() && downloads.current() == name ? L"Getting…"
                               : mine                                            ? L"Restore"
                                                                                 : L"Get";
        if (button(id("library pet") ^ code, choose, action, !ready || active, Icon::None,
                   action + L" " + title) &&
            !active)
            use = pet;
        if (extra) {
            ui.enabled = !modal && !downloads.busy() && !importing;
            if (button(id("library extra") ^ code, {choose.right() + 6, choose.y, 30, 30}, L"", false,
                       mine ? Icon::Sliders : Icon::Bin, (mine ? L"Customize " : L"Remove ") + title)) {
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
    const double bottom = all.h - 52;
    if (downloads.busy()) {
        const auto percent = int(downloads.fraction() * 100);
        const auto currentName =
            L"Getting " + downloads.current() + L"  ·  " + std::to_wstring(percent) + L"%";
        ui.words(currentName, {x, bottom - 5, wide - 120, 26}, {15, 700}, text);
        ui.fill({x, bottom + 23, wide - 126, 6}, ui.look.groove(), 3);
        ui.fill({x, bottom + 23, (wide - 126) * downloads.fraction(), 6}, ui.look.strong(), 3);
        if (button(id("cancel pets"), {end - 104, bottom, 104, 34}, L"Cancel"))
            downloads.cancel();
        ui.again(.05);
    } else {
        const auto count = std::to_wstring(shown.size()) + (shown.size() == 1 ? L" pet" : L" pets");
        const bool chosen = !downloads.pack.empty();
        if (button(id("offline pack"), {x, bottom, 141, 34}, chosen ? L"Clear pack" : L"Choose pack",
                   false, Icon::None,
                   chosen ? downloads.pack.filename().wstring()
                          : L"Choose Shadow’s offline .shadowpack file")) {
            if (chosen)
                downloads.choosePack({});
            else
                house.pick(false);
        }
        if (button(id("library import"), {x + 149, bottom, 105, 34}, L"Import", false, Icon::Down)) {
            const int choice = house.audition({L"Import pet or animation…", L"Import geometry only…"});
            if (choice == 0)
                house.petFile(false);
            if (choice == 1)
                house.geometryOnly();
        }
        const auto message =
            downloads.issue.empty() ? count + (chosen ? L"  ·  Offline pack" : L"") : downloads.issue;
        const double available = wide - (optional.empty() ? 264 : 488);
        const Box status{x + 264, bottom, available, 34};
        if (downloads.issue.empty())
            ui.words(message, status, ui.fitted(message, {14, 600}, available, .78), text);
        else if (button(id("library error"), status, L"Transfer failed", false, Icon::Question, message))
            house.issue(message);
        if (!optional.empty() &&
            button(id("add shown"), {end - 210, bottom, 210, 34},
                   L"Get " + std::to_wstring(optional.size()) + L"  ·  " + volumeOf(optional)))
            requested = optional;
    }
    if (!removing.empty() || !requested.empty())
        confirmLibrary();
}

void Pages::confirmLibrary() {
    const Look prior = ui.look;
    auto &downloads = *house.downloads;
    const bool remove = !removing.empty();
    const wstring title = remove ? L"Remove " + removing + L" from this PC?"
                                 : L"Get " + std::to_wstring(requested.size()) +
                                       (requested.size() == 1 ? L" pet?" : L" pets?");
    const auto message =
        remove ? L"You can get this pet again from the library. Your settings will stay here."
               : L"Only the pets shown by your filters will be added. You can remove them later.";
    bool open = true;
    ui.enabled = true;
    auto card = ui.card(title, all, 440, 196, open, false);
    ui.paragraph(message, {card.x, card.y, card.w, 52}, {15, 500}, ui.look.soft());
    const Box go{card.right() - 154, card.bottom() - 38, 154, 38}, cancel{go.x - 120, go.y, 112, 38};
    const auto action = remove ? L"Remove" : L"Get " + volumeOf(requested);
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
