#include "LivingPage.hpp"
#include "Pages.hpp"
#include <cwctype>
namespace win {
namespace {
constexpr const wchar_t *traits[]{L"Natural",      L"Shy",  L"Energetic", L"Chaotic",
                                  L"Affectionate", L"Lazy", L"Curious"};
constexpr const wchar_t *characterNotes[]{
    L"Follows the usual rhythm for this pet.", L"Approaches slowly and likes extra space.",
    L"Takes brisk runs and shorter rests.",    L"More surprises, sprints and mischief.",
    L"Stays close and seeks out friends.",     L"Longer naps and a gentler pace.",
    L"Explores furniture and new ledges."};
Box cell(Box b, int index, int columns, int rows, double gap = 6.) {
    const double w = (b.w + gap) / columns, h = (b.h + gap) / rows;
    return {b.x + (index % columns) * w, b.y + (index / columns) * h, w - gap, h - gap};
}
void line(Ui &u, Box b, const wstring &text, double size = 13, bool soft = false,
          Side side = Side::Left) {
    u.words(text, b, u.fitted(text, {size, soft ? 620 : 800}, b.w, .74),
            soft ? u.look.soft() : u.look.ink(), side);
}
bool chip(Ui &u, Id key, Box box, const wstring &title, Icon icon = Icon::None, bool on = false,
          const wstring &help = {}) {
    u.describe(key, box, title);
    return u.press(key, box, {on ? Press::Strong : Press::Pale, box.h, 6, 13, 750, false, false, 11},
                   title, icon, help);
}
bool roundButton(Ui &u, Id key, Box box, const wstring &title, Icon icon) {
    u.describe(key, box, title);
    return u.press(key, box, {Press::Pale, box.h, 0, 14, 740, true}, L"", icon, title);
}
bool pairEvent(int e) {
    return (e >= SCLiveChase && e <= SCLiveSleepTogether) || e == SCLiveCompete;
}
} // namespace
LivingPage::LivingPage(Prefs &p, House &h) : prefs(p), house(h), scene(0x45766e696e67ull) {}
void LivingPage::changed(Ui &u) {
    house.changed();
    u.again();
}
void LivingPage::message(const wstring &text) {
    feedback = text;
    feedbackUntil = time + 4.;
}
void LivingPage::joined() {
    card = Main;
    tab = Friends;
    resetDemo();
    message(L"Your guest has arrived");
}
wstring LivingPage::who(int index) const {
    return index ? prefs.living.occupant(index - 1, time) : prefs.cat;
}
wstring LivingPage::name(int index) const {
    if (index && prefs.living.visitors[index - 1].active(time))
        return prefs.living.visitors[index - 1].name;
    auto id = who(index);
    return id.empty() ? wstring() : prefs.called(id);
}
void LivingPage::resetDemo() {
    if (trial)
        scene.reset();
    trial.reset();
    example = 0;
    beganPlaying = -1;
    propKey = 0;
    acted = false;
    drag = None;
}
void LivingPage::beginInvite(int slot) {
    chosen = slot;
    query.clear();
    first = duration = 0;
    card = Invite;
}
void LivingPage::roster(Ui &u, Box b, const Portrait &portrait) {
    const double height = std::min(73., (b.h - 29) / 3.);
    for (int i = 0; i < SCLivePetLimit; ++i) {
        const auto *visit =
            i && !prefs.living.visitors[i - 1].id.empty() ? &prefs.living.visitors[i - 1] : nullptr;
        const bool away = visit && !visit->active(time);
        const bool missing = visit && !visit->token.empty() && !visit->pet;
        const auto member = visit ? visit->id : who(i);
        const bool present = !member.empty();
        const auto heading = visit     ? visit->name
                             : present ? name(i)
                             : i == 1  ? L"Invite a companion"
                                       : L"Add another friend";
        const auto info = !present  ? wstring(L"From your library or a pet file")
                          : missing ? wstring(L"End this visit and invite the pet again")
                          : away ? L"Returns in " + std::to_wstring(visit->minutesLeft(time)) + L" min" +
                                       (who(i).empty() ? L"" : L"  ·  With " + name(i))
                                 : (visit ? std::to_wstring(visit->minutesLeft(time)) + L" min left"
                                          : wstring(i == 0 ? L"Follows you" : L"Roams freely")) +
                                       L"  ·  " + traits[prefs.living.personality(member)];
        const auto key = id("living member", i);
        const Box row{b.x, b.y + i * height, b.w, height - 6};
        u.describe(key, row, heading + L", " + info);
        if (u.press(key, row, {Press::Pale, row.h, 8, 14, 740, false, false, 14},
                    [&](const Box &r, Colour color) {
                        const double side = std::min(44., r.h - 8);
                        const Spot at{r.x + 9 + side / 2, r.middle().y};
                        u.disc(at, side / 2, u.look.card());
                        if (present && !missing) {
                            const auto &face = portrait(visit && visit->pet ? visit->pet->name : member);
                            if (face)
                                u.place(face, at, side / face.w);
                            else
                                u.icon(Icon::Paw, at, side * .5, color);
                        } else
                            u.icon(Icon::Plus, at, 17, u.look.strong());
                        const double x = r.x + side + 18;
                        line(u, {x, r.middle().y - 19, r.right() - x - 29, 21}, heading, 15);
                        line(u, {x, r.middle().y + 1, r.right() - x - 29, 17}, info, 12, true);
                        u.icon(Icon::Next, {r.right() - 15, r.middle().y}, 14, color);
                    })) {
            if (present) {
                chosen = i;
                card = Character;
            } else
                beginInvite(i);
            u.again();
        }
    }
    const auto count = 1 + int(!who(1).empty()) + int(!who(2).empty());
    line(u, {b.x, b.y + height * 3, b.w, 23},
         std::to_wstring(count) + L" of 3 pets  ·  Choose a pet to set its personality", 12, true,
         Side::Middle);
    if (b.h - height * 3 > 70)
        u.paragraph(L"A timed visit ends automatically. Your regular companion returns when the guest "
                    L"goes home.",
                    {b.x + 6, b.y + height * 3 + 31, b.w - 12, b.h - height * 3 - 31}, {13, 600},
                    u.look.soft());
}
void LivingPage::personality(Ui &u, Box b) {
    auto &settings = prefs.living;
    auto *v =
        chosen && !settings.visitors[chosen - 1].id.empty() ? &settings.visitors[chosen - 1] : nullptr;
    const auto member = v ? v->id : who(chosen);
    if (member.empty()) {
        card = Main;
        u.again();
        return;
    }
    const double top = 30;
    if (roundButton(u, id("living roster back"), {b.x, b.y, top, top}, L"Back to pets", Icon::Previous))
        card = Main;
    line(u, {b.x + 38, b.y, b.w - 40, top}, (v ? v->name : name(chosen)) + L"  ·  Personality", 15);
    const int old = settings.personality(member);
    const double footer = chosen ? 38 : 0, note = compact ? 23 : 40;
    const Box grid{b.x, b.y + top + 6, b.w, std::min(183., b.h - top - footer - note - 11)};
    for (int i = 0; i < 7; ++i) {
        auto row = cell(grid, i, 2, 4, 5.);
        if (i == 6)
            row.w = grid.w;
        const auto key = id("living trait", i);
        u.describe(key, row, traits[i], Ui::Role::Option, i == old, id("living temperament"));
        if (u.press(key, row, {i == old ? Press::Strong : Press::Pale, row.h, 5, 13, 750}, traits[i],
                    Icon::None, characterNotes[i]) &&
            settings.personality(member, i))
            changed(u);
    }
    line(u, {b.x, grid.bottom() + 2, b.w, note}, characterNotes[old], 12.3, true, Side::Middle);
    if (!chosen)
        return;
    const Box bottom{b.x, b.bottom() - 34, b.w, 34};
    if (!v && chip(u, id("living replace"), cell(bottom, 0, 2, 1), L"Change pet", Icon::Paw))
        beginInvite(chosen);
    if (v && chip(u, id("living visit"), cell(bottom, 0, 2, 1), L"Visit options", Icon::Sliders))
        card = Visit;
    if (chip(u, id("living dismiss"), cell(bottom, 1, 2, 1), v ? L"End visit" : L"Send home",
             Icon::Cross)) {
        if (!settings.dismiss(chosen - 1, prefs.modelDirectory))
            message(L"Visit ended. The private copy could not be removed.");
        resetDemo();
        card = Main;
        changed(u);
    }
}
void LivingPage::visit(Ui &u, Box b) {
    auto &v = prefs.living.visitors[chosen - 1];
    if (v.id.empty()) {
        card = Main;
        u.again();
        return;
    }
    if (roundButton(u, id("living visit back"), {b.x, b.y, 30, 30}, L"Back to pet", Icon::Previous))
        card = Character;
    const bool missing = !v.token.empty() && !v.pet;
    const bool away = !v.active(time);
    const auto minutes = std::to_wstring(v.minutesLeft(time));
    line(u, {b.x + 38, b.y, b.w - 40, 30},
         missing ? v.name
                 : v.name + L"  ·  " + (away ? L"Back in " + minutes + L" min" : minutes + L" min left"),
         15);
    if (missing) {
        u.paragraph(L"End this visit and invite the original file again. Check that its template is "
                    L"installed in the pet library first.",
                    {b.x, b.y + 44, b.w, b.h - 44}, {13, 650}, u.look.soft());
        return;
    }
    const auto update = [&](int n, bool repeat) {
        if (prefs.living.schedule(chosen - 1, n, repeat, time, prefs.modelDirectory)) {
            changed(u);
            message(repeat ? L"Returns after 15 minutes away" : L"One-time visit");
        } else
            message(L"Couldn’t change the visit. Your original file is safe.");
    };
    int before = 0;
    while (before < 3 && LivingSetup::durations[before + 1] != v.minutes)
        ++before;
    const auto duration = u.segments(id("living length"), {b.x, b.y + 35, b.w, 31},
                                     {L"5 min", L"15 min", L"30 min", L"60 min"}, before);
    if (duration != before)
        update(LivingSetup::durations[duration + 1], v.repeats());
    const Box toggle{b.x, b.y + 72, b.w, compact ? 30. : 38.};
    bool repeat = v.repeats();
    u.describe(id("living returns"), toggle, L"Return after 15 minutes away", Ui::Role::Check, repeat);
    if (u.tile(id("living returns"), toggle, L"Return after 15 minutes away", repeat,
               L"Start a fresh visit now and repeat after each break."))
        update(v.minutes, repeat);
    const bool recall = away && v.repeats();
    u.paragraph(
        v.pet ? L"Repeat visits save a private copy. Ending them removes only that copy."
              : L"Your regular companion comes back while this pet is away.",
        {b.x + 2, toggle.bottom() + 5, b.w - 4, b.bottom() - toggle.bottom() - (recall ? 39 : 5)},
        {compact ? 12. : 13., 600}, u.look.soft());
    if (recall &&
        chip(u, id("living recall"), {b.x, b.bottom() - 30, b.w, 30}, L"Invite back now", Icon::Paw))
        update(v.minutes, true);
}
void LivingPage::invite(Ui &u, Box b, const Portrait &portrait) {
    const auto back = id("living invite back");
    if (roundButton(u, back, {b.x, b.y, 30, 30}, L"Back to pets", Icon::Previous)) {
        card = Main;
        u.again();
        return;
    }
    const auto typed = u.field(id("living search"), {b.x + 36, b.y, b.w - 36, 31}, query,
                               L"Search installed pets", {13, 650}, 40, true);
    if (typed.changed)
        first = 0;
    const int before = duration;
    duration = u.segments(id("living duration"), {b.x, b.y + 37, b.w, 31},
                          {L"Stay", L"5m", L"15m", L"30m", L"60m"}, before);
    const int minutes = LivingSetup::durations[duration];
    const auto lower = [](wstring s) {
        for (auto &c : s)
            c = std::towlower(c);
        return s;
    };
    const auto needle = lower(query);
    vector<wstring> list;
    const auto include = [&](const wstring &key) {
        const int other = chosen == 1 ? 1 : 0;
        if (key == prefs.cat || key == prefs.living.visitors[other].id ||
            key == prefs.living.residents[other] || !prefs.available(key))
            return;
        if (!needle.empty() && lower(prefs.label(key)).find(needle) == wstring::npos)
            return;
        list.push_back(key);
    };
    for (const auto &key : prefs.made())
        include(key);
    for (const auto &file : CatFile::all())
        include(file.name);
    const Box grid{b.x, b.y + 74, b.w, b.h - 149};
    const int rows = std::clamp(int((grid.h + 5) / 47.), 1, 4);
    const int perPage = 2 * rows;
    const int pages = std::max(1, (int(list.size()) + perPage - 1) / perPage);
    if (u.over(grid) && u.in.wheel) {
        first += u.in.wheel > 0 ? 1 : -1;
        u.in.wheel = 0;
        u.again();
    }
    if (u.take(VK_PRIOR))
        --first;
    if (u.take(VK_NEXT))
        ++first;
    first = std::clamp(first, 0, pages - 1);
    if (list.empty())
        line(u, grid, L"No other installed pet matches", 13, true, Side::Middle);
    for (int i = 0; i < perPage && first * perPage + i < int(list.size()); ++i) {
        const auto &key = list[first * perPage + i];
        const auto title = prefs.called(key);
        const auto item = id("living invite item", first * perPage + i);
        const auto b = cell(grid, i, 2, rows, 5);
        u.describe(item, b, prefs.label(key));
        if (u.press(item, b, {Press::Pale, b.h, 4, 13, 760},
                    [&](const Box &at, Colour color) {
                        const auto &f = portrait(key);
                        const auto side = std::min(35., at.h - 6);
                        if (f)
                            u.place(f, {at.x + 6 + side * .5, at.middle().y}, side / f.w);
                        else
                            u.icon(Icon::Paw, {at.x + 6 + side * .5, at.middle().y}, 17, color);
                        line(u, {at.x + side + 10, at.y, at.w - side - 14, at.h}, title, 13);
                    }) ||
            (typed.done && list.size() == 1)) {
            if (prefs.living.invite(prefs, chosen - 1, key, minutes, time)) {
                joined();
                changed(u);
            }
            return;
        }
        u.help(item, b, prefs.label(key));
    }
    const Box bar{b.x, b.bottom() - 69, b.w, 29};
    const bool enabled = u.enabled;
    u.enabled = enabled && first > 0;
    if (roundButton(u, id("living previous"), {bar.x, bar.y, 29, 29}, L"Previous pets", Icon::Previous))
        --first;
    u.enabled = enabled && first + 1 < pages;
    if (roundButton(u, id("living next"), {bar.right() - 29, bar.y, 29, 29}, L"More pets", Icon::Next))
        ++first;
    u.enabled = enabled;
    line(u, bar.in(31, 0),
         std::to_wstring(list.size()) + L" available  ·  " + std::to_wstring(first + 1) + L" / " +
             std::to_wstring(pages),
         12, true, Side::Middle);
    const int visit = minutes ? minutes : 15;
    if (chip(u, id("living guest"), {b.x, b.bottom() - 34, b.w, 34},
             L"Invite .shadowpet for " + std::to_wstring(visit) + L" min", Icon::Import, true,
             L"Open a local pet file for a visit only. It won’t be added to your library."))
        house.inviteGuest(chosen - 1, visit);
}
} // namespace win
namespace win {
void LivingPage::furniture(Ui &u, Box b) {
    auto &objects = prefs.living.furniture;
    const auto n = int(objects.size());
    if (!n)
        editing = false;
    selected = std::min(selected, n - 1);
    if (selected < 0 && n)
        selected = 0;
    if (editing) {
        auto &piece = objects[selected];
        const double h = compact ? 30. : 36.;
        if (roundButton(u, id("living all items"), {b.x, b.y, h, h}, L"All furniture", Icon::Previous))
            editing = false;
        line(u, {b.x + h + 7, b.y, b.w - h - 145, h}, LivingArt::title(piece.kind), 15);
        if (chip(u, id("living try"), {b.right() - 131, b.y, 56, 31}, trial ? L"Stop" : L"Try",
                 Icon::None, !trial, L"Play with this piece in the practice room")) {
            if (trial)
                resetDemo();
            else {
                screenIndex = piece.display;
                perform(u, piece.kind == SCLiveBoxItem ? SCLiveBoxNap : SCLiveBed + piece.kind - 1,
                        &piece);
            }
        }
        if (roundButton(u, id("living prev item"), {b.right() - 70, b.y, 31, 31}, L"Previous item",
                        Icon::Previous))
            selected = (selected + n - 1) % n;
        if (roundButton(u, id("living next item"), {b.right() - 31, b.y, 31, 31}, L"Next item",
                        Icon::Next))
            selected = (selected + 1) % n;
        if (!editing || &piece != &objects[selected]) {
            resetDemo();
            screenIndex = objects[selected].display;
            u.again();
            return;
        }
        const Box scale{b.x, b.y + h + 7, b.w, 34};
        line(u, {scale.x, scale.y, 45, scale.h}, L"Size");
        double value = piece.size;
        const Box slider = scale.in(52, 0);
        u.describe(id("living scale"), slider, L"Furniture size", Ui::Role::Slider);
        const auto sized = u.slide(id("living scale"), slider, value, 60, 180, 5);
        if (sized.changed) {
            resetDemo();
            piece.size = int(std::lround(value));
        }
        if (sized.ended || (sized.changed && !u.in.held))
            changed(u);
        line(u, {scale.right() - 47, scale.y, 47, scale.h}, std::to_wstring(piece.size) + L"%", 12.5,
             false, Side::Right);
        const Box dock{b.x, scale.bottom() + 6, b.w, h};
        const int anchor = u.segments(id("living anchor"), dock, {L"Free placement", L"Window ledge"},
                                      int(piece.perch));
        if (anchor != int(piece.perch)) {
            resetDemo();
            piece.perch = anchor == 1;
            if (piece.perch) {
                prefs.living.windows = true;
                shelf = true;
                piece.u = std::clamp(mock.x + .18, .15, .85);
                piece.v = mock.y;
            }
            changed(u);
        }
        const Box bottom{b.x, b.bottom() - h, b.w, h};
        if (chip(u, id("living to display"), cell(bottom, 0, 2, 1),
                 L"On display " + std::to_wstring(piece.display + 1), Icon::Screen, false,
                 L"Move to the next connected display")) {
            resetDemo();
            screenIndex = piece.display = (piece.display + 1) % std::max(1, screens);
            changed(u);
        }
        if (chip(u, id("living remove"), cell(bottom, 1, 2, 1), L"Put away", Icon::Bin)) {
            resetDemo();
            objects.erase(objects.begin() + selected);
            selected = std::min(selected, int(objects.size()) - 1);
            editing = false;
            drag = None;
            changed(u);
            return;
        }
        const double note = bottom.y - dock.bottom();
        if (note > 18)
            line(u, {b.x, dock.bottom(), b.w, note},
                 piece.perch ? L"Rides the nearest available window"
                             : L"Drag in the room or use the arrow keys",
                 12.5, true, Side::Middle);
        return;
    }
    const double bottomH = compact ? 31 : 35;
    const Box shelfArea{b.x, b.y, b.w, b.h - bottomH - 8};
    for (int kind = SCLiveBedItem; kind <= SCLiveBoxItem; ++kind) {
        const Box row = cell(shelfArea, kind - 1, 3, 2, 6);
        const auto key = id("living add", kind);
        const wstring title = LivingArt::title(kind);
        const bool allowed = u.enabled;
        u.enabled = allowed && n < SCLivePropLimit;
        u.describe(key, row, L"Place " + title);
        if (u.press(key, row, {Press::Pale, row.h, 3, 13, 740, false, false, 12},
                    [&](const Box &r, Colour color) {
                        const double size = std::min({r.w * .80, r.h * .68, 80.});
                        art.item(u, kind, {r.middle().x, r.y + r.h * .4 + size * .29}, size,
                                 LivingArt::Whole);
                        line(u, {r.x + 3, r.bottom() - 21, r.w - 6, 19}, title, 12, false, Side::Middle);
                        u.icon(Icon::Plus, {r.right() - 11, r.y + 11}, 10, color);
                    })) {
            // Favor the floor and keep a clear spot when pieces moved or were put away.
            SCPoint spot{.5, .84};
            double best = -1;
            for (int row = 0; row < 3; ++row)
                for (int col : {2, 1, 3, 0, 4}) {
                    SCPoint point{.12 + .19 * col, .84 - .22 * row};
                    double space = .24;
                    for (const auto &placed : objects)
                        if (placed.display == screenIndex)
                            space = std::min(space,
                                             std::hypot(point.x - placed.u, (point.y - placed.v) * .86) *
                                                 200. / (100 + placed.size));
                    const double score = space - .045 * row;
                    if (score > best) {
                        best = score;
                        spot = point;
                    }
                }
            selected = prefs.living.place(kind, screenIndex, spot.x, spot.y);
            editing = selected >= 0;
            if (editing) {
                changed(u);
                message(L"Drag to place the " + title);
            }
        }
        u.enabled = allowed;
    }
    const Box footer{b.x, b.bottom() - bottomH, b.w, bottomH};
    line(u, {b.x, footer.y, b.w - 140, bottomH}, std::to_wstring(n) + L" of 12 placed", 13, true);
    if (n && chip(u, id("living adjust"), {b.right() - 133, footer.y, 133, bottomH}, L"Edit items",
                  Icon::Sliders)) {
        editing = true;
        screenIndex = objects[selected].display;
    }
}
void LivingPage::options(Ui &u, Box b) {
    auto &data = prefs.living;
    line(u, {b.x, b.y, b.w, 20}, L"Desktop petting and pickup", 14);
    const int next = u.segments(id("living button"), {b.x, b.y + 23, b.w, 33},
                                {L"Off", L"Left", L"Right", L"Middle", L"Back", L"Fwd"}, data.button);
    if (next != data.button) {
        data.button = next;
        changed(u);
    }
    const double note = compact ? 24. : 48.;
    const auto hint = data.button ? L"Clicks also reach the app underneath."
                                  : L"Use the left button in the practice room.";
    if (compact)
        line(u, {b.x, b.y + 57, b.w, note}, hint, 12, true, Side::Middle);
    else
        u.paragraph(wstring(hint) + L" Pet, hold to pick up, then release gently.",
                    {b.x, b.y + 61, b.w, note - 5}, {13, 640}, u.look.soft());
    const Box rows{b.x, b.y + 60 + note, b.w, std::min(162., b.h - note - 60)};
    bool changedAny = false;
    u.describe(id("living perches"), cell(rows, 0, 1, 3, 5), L"Walk on window ledges", Ui::Role::Check,
               data.windows);
    u.describe(id("living play"), cell(rows, 1, 1, 3, 5), L"Spontaneous play", Ui::Role::Check,
               data.spontaneous);
    u.describe(id("living pointer"), cell(rows, 2, 1, 3, 5), L"Play with the pointer", Ui::Role::Check,
               data.pointerPlay);
    changedAny |= u.tile(id("living perches"), cell(rows, 0, 1, 3, 5), L"Walk on window ledges",
                         data.windows, L"Ride an ordinary window as you move it.");
    changedAny |=
        u.tile(id("living play"), cell(rows, 1, 1, 3, 5), L"Spontaneous play", data.spontaneous,
               L"Let pets choose social games, furniture and rare surprises.");
    changedAny |= u.tile(id("living pointer"), cell(rows, 2, 1, 3, 5), L"Play with the pointer",
                         data.pointerPlay, L"Race or imitate the pointer. The real one never moves.");
    if (changedAny)
        changed(u);
    if (b.bottom() - rows.bottom() > 39)
        u.paragraph(house.preview ? L"Desktop mode and one-time visits end when you quit the preview."
                                  : L"Your room stays saved. One-time visits end when you quit Shadow.",
                    {b.x, rows.bottom() + 7, b.w, b.bottom() - rows.bottom() - 7}, {12.5, 630},
                    u.look.soft());
}
void LivingPage::perform(Ui &u, int event, const LivingPiece *item) {
    resetDemo();
    trial.emplace(prefs);
    auto &p = *trial;
    auto &living = p.living;
    living.windows = true;
    living.spontaneous = false;
    living.pointerPlay = event == SCLiveCompete || event == SCLiveMimic;
    lead = who(performer).empty() ? 0 : performer;
    partner = -1;
    // A practice clip should not switch pets halfway through its performance.
    for (auto &v : living.visitors) {
        if (v.active(time)) {
            v.since = 0;
            v.until = time + 25;
        } else
            v = {};
    }
    const bool canine = event == SCLiveDizzy;
    if (canine || event == SCLiveKnock) {
        const auto needed = canine ? SCSpeciesDog : SCSpeciesCat;
        const auto actual = scene.cat(lead);
        if (!actual || actual->movement() != needed) {
            lead = 0;
            p.cat = canine ? L"Biscuit" : L"Shadow";
            p.pets.erase(p.cat); // only in the disposable example
        }
    }
    if (pairEvent(event)) {
        partner = lead ? 0 : !living.occupant(0, time).empty() ? 1 : 2;
        if (partner && living.occupant(partner - 1, time).empty()) {
            partner = 1;
            living.residents[0] = p.cat == L"Biscuit" ? L"Shadow" : L"Biscuit";
        }
    }
    for (int i = 1; i < SCLivePetLimit; ++i)
        if (i != lead && i != partner) {
            living.visitors[i - 1] = {};
            living.residents[i - 1].clear();
        }
    if (item) {
        living.furniture = {*item};
        propKey = item->key;
    } else if (event == SCLiveKnock || event >= SCLiveBoxNap) {
        int kind = event == SCLiveKnock    ? SCLiveFoodItem
                   : event == SCLiveBoxNap ? SCLiveBoxItem
                                           : event - SCLiveBed + 1;
        living.furniture.clear();
        living.place(kind, screenIndex, event == SCLiveKnock ? mock.x + .17 : .62,
                     event == SCLiveKnock ? mock.y : .80);
        living.furniture[0].perch = event == SCLiveKnock;
        propKey = living.furniture[0].key;
    } else
        living.furniture.clear();
    scene.reset();
    shelf = true;
    example = event;
    started = time;
    feedback.clear();
    mouse = {.34, .75};
    u.again();
}
void LivingPage::performances(Ui &u, Box b) {
    if (who(performer).empty())
        performer = 0;
    const double h = compact ? 27. : 32.;
    const Box pick{b.x + 69, b.y, b.w - 69, h};
    line(u, {b.x, b.y, 68, h}, L"Performer", 12.5, true);
    const int countPresent = 1 + int(!who(1).empty()) + int(!who(2).empty());
    int at = 0;
    for (int i = 0; i < SCLivePetLimit; ++i) {
        if (who(i).empty())
            continue;
        if (chip(u, id("living performer", i), cell(pick, at++, countPresent, 1, 4), name(i), Icon::None,
                 i == performer, name(i)) &&
            i != performer) {
            performer = i;
            resetDemo();
        }
    }
    const int choice = u.segments(id("living acts"), {b.x, b.y + h + 5, b.w, h},
                                  {L"Together", L"Surprises", L"Furniture"}, theater);
    if (choice != theater) {
        theater = choice;
        resetDemo();
    }
    static const int groups[3][8]{
        {SCLiveChase, SCLiveWrestle, SCLiveCuddle, SCLiveGroom, SCLiveSteal, SCLiveSleepTogether,
         SCLiveCompete, SCLivePet},
        {SCLiveJump, SCLiveFall, SCLiveKnock, SCLiveDizzy, SCLiveStartle, SCLiveMimic, SCLiveZoomies,
         SCLiveToss},
        {SCLiveBed, SCLiveScratch, SCLiveEat, SCLiveTunnel, SCLiveToy, SCLiveBoxNap}};
    const int count = theater == 2 ? 6 : 8;
    const Box grid{b.x, b.y + 2 * h + 11, b.w, b.h - 2 * h - 11};
    for (int i = 0; i < count; ++i) {
        const auto event = groups[theater][i];
        if (chip(u, id("living act", event), cell(grid, i, 2, count / 2, 5), LivingArt::action(event),
                 example == event ? Icon::Pause : Icon::Play, example == event)) {
            if (example == event)
                resetDemo();
            else
                perform(u, event);
        }
    }
}
} // namespace win
namespace win {
void LivingPage::movePiece(Ui &u, SCPoint p, bool final) {
    if (selected < 0 || size_t(selected) >= prefs.living.furniture.size())
        return;
    auto &piece = prefs.living.furniture[selected];
    piece.u = std::clamp(p.x, .06, .94);
    piece.v = std::clamp(p.y, .15, .92);
    piece.perch = prefs.living.windows && shelf && std::abs(piece.v - mock.y) * area.h < 18 &&
                  piece.u > mock.x && piece.u < mock.x + .40;
    if (piece.perch)
        piece.v = mock.y;
    if (final)
        changed(u);
    u.again();
}
void LivingPage::simulate(Ui &u, const CatRef &main, Box play) {
    const auto &p = trial ? *trial : prefs;
    const double k = u.k;
    const bool over = u.enabled && u.over(play) && u.in.inside;
    const bool perches = shelf && p.living.windows;
    const double size =
        std::clamp(std::min(play.w * .17, play.h * .285) * (p.size / 108. * .44 + .68), 36., 108.);
    const double w = std::min(play.w * .41, 242.), h = std::min(play.h * .33, 115.);
    const auto at = u.in.at;
    const auto ledge = [&] { return Box{play.x + mock.x * play.w, play.y + mock.y * play.h, w, h}; };
    const bool primary = (u.in.pressed & SCPrimary) != 0;
    bool editingMap = tab == Place && !trial;
    int hit = -1;
    if (editingMap && over && primary && drag == None) {
        for (int j = SCLivePropLimit - 1; j >= 0; --j) {
            const auto &prop = scene.props[j];
            if (!prop.visible || size_t(j) >= p.living.furniture.size() ||
                p.living.furniture[j].key != prop.key)
                continue;
            const auto extent = prop.size / k;
            const auto b =
                Box::around({prop.anchor.x / k, prop.anchor.y / k - .23 * extent}, extent, extent * .94);
            if (b.has(at)) {
                hit = j;
                break;
            }
        }
    }
    bool petHit = false;
    if (!editingMap && over && primary)
        for (const auto &actor : scene.actors)
            if (actor.visible && actor.size > 0) {
                const double dx = (at.x * k - actor.anchor.x) / actor.size;
                const double dy = (at.y * k - actor.anchor.y) / actor.size;
                if (std::hypot(dx / .55, (dy + .37) / .49) <= 1.)
                    petHit = true;
            }
    if (over && primary && (!petHit || trial) && drag == None && !confirm &&
        (!trial || example == SCLiveJump)) {
        if (hit >= 0) {
            selected = hit;
            editing = true;
            const auto &pos = scene.props[hit].anchor;
            offset = {pos.x / k - at.x, pos.y / k - at.y};
            drag = Furniture;
        } else if (perches && ledge().has(at)) {
            offset = {ledge().x - at.x, ledge().y - at.y};
            drag = Window;
        } else if (editingMap && editing && selected >= 0) {
            offset = {};
            drag = Furniture;
        }
    }
    if (drag != None) {
        const bool end = !(u.in.held & SCPrimary) || (u.in.released & SCPrimary);
        if (!u.in.inside) {
            if (drag == Furniture)
                changed(u);
            drag = None;
        } else {
            const double x = (at.x + offset.x - play.x) / play.w,
                         y = (at.y + offset.y - play.y) / play.h;
            if (drag == Window) {
                mock = {std::clamp(x, .018, 1. - w / play.w - .018),
                        std::clamp(y, .34, 1. - h / play.h - .04)};
            } else
                movePiece(u, {x, y}, end);
            if (end)
                drag = None;
        }
    }
    LivingFrame input;
    input.now = time;
    input.reduced = u.reduced;
    input.paused = !prefs.enabled;
    input.defaultDisplay = screenIndex;
    input.size = size;
    const auto simulated = [&](Box b) { return SCDisplay{b.x * k, b.y * k, b.w * k, b.h * k}; };
    if (trial && example == SCLiveZoomies) {
        input.add(simulated({play.x, play.y, play.w * .5, play.h}), screenIndex, k);
        input.add(simulated({play.middle().x, play.y, play.w * .5, play.h}), screenIndex == 0 ? 1 : 0,
                  k);
    } else
        input.add(simulated(play), screenIndex, k);
    if (perches) {
        const auto slab = ledge();
        input.windows.push_back({mockHandle, simulated(slab), 1});
        if (example != SCLiveJump)
            input.windows.push_back(
                {mockHandle + 1,
                 simulated({play.x + .64 * play.w, play.y + .60 * play.h, play.w * .30, play.h * .22}),
                 1});
    }
    if (over && drag == None && !editingMap && !trial && !confirm && !(u.in.held & SCPrimary)) {
        mouse = {std::clamp((at.x - play.x) / play.w, .045, .955),
                 std::clamp((at.y - play.y) / play.h, .12, .91)};
    }
    const bool hands = over && drag == None && !editingMap && !trial && !confirm;
    if (!over && !trial && drag == None)
        mouse = {.46, .72};
    SCPoint cursor{(play.x + play.w * mouse.x) * k, (play.y + play.h * mouse.y) * k};
    if (hands)
        cursor = {std::clamp(at.x, play.x + 1, play.right() - 1) * k,
                  std::clamp(at.y, play.y + 1, play.bottom() - 1) * k};
    input.pointer = cursor;
    if (!trial) {
        // Keep the hand at its exact position for the pick test. Only the
        // stage companion's following target needs head and tail clearance.
        input.practiceTarget =
            SCPoint{std::clamp(cursor.x, (play.x + .97 * size) * k, (play.right() - .97 * size) * k),
                    std::clamp(cursor.y, (play.y + 1.39 * size) * k, (play.bottom() - .35 * size) * k)};
    }
    input.touch = buttons.update(u.in.held, 1, hands);
    if (hands && (u.in.pressed & SCPrimary)) {
        input.touch.pressed = SCPrimary;
        input.touch.button = SCPrimary;
    }
    if (trial && beganPlaying < 0 && time - started >= .23) {
        scene.request(example, lead, partner, propKey);
        beganPlaying = time;
    }
    const auto request = scene.step(p, input, trial ? CatRef{} : main);
    art.room(u, scene, play);
    if (hands && !u.reduced && prefs.enabled && !prefs.pointerTheme.enabled) {
        DotStyle dot = prefs.dot;
        dot.decor.motion = TipMotion::Still;
        if (trail.visit(at, dot, (u.in.pressed & SCPrimary) != 0, time)) {
            u.clip(play);
            trail.draw(u, {}, at, time);
            u.unclip();
        }
    } else
        trail.stop();
    if (editingMap && editing && selected >= 0 && selected < SCLivePropLimit) {
        const auto &prop = scene.props[selected];
        if (prop.visible) {
            const auto center = Spot{prop.anchor.x / k, prop.anchor.y / k};
            const double extent = prop.size / k;
            const auto bounds =
                Box::around(center - Spot{0, extent * .29}, extent * 1.18, extent * 1.14);
            u.edge(bounds, {1, 1, 1, .95f}, 2.8, 13);
            u.edge(bounds.in(1), u.look.strong(), 1.7, 12);
            if (size_t(selected) < prefs.living.furniture.size()) {
                const auto &piece = prefs.living.furniture[selected];
                const int dx = u.take(VK_RIGHT) ? 1 : u.take(VK_LEFT) ? -1 : 0;
                const int dy = u.take(VK_DOWN) ? 1 : u.take(VK_UP) ? -1 : 0;
                if (dx || dy)
                    movePiece(u, {piece.u + dx * .02, piece.v + dy * .02}, true);
            }
        }
    }
    if (trial && beganPlaying > 0) {
        const auto &a = scene.actors[lead];
        if (a.event == example)
            acted = true;
        if (time - beganPlaying > 1.2 && acted && !a.event && example != SCLiveJump)
            resetDemo();
    }
    if (trial && time - started > 20)
        resetDemo();
    if (prefs.enabled)
        u.again(liveDelay(scene.moving() || hands || drag != None || scene.waiting(), u.reduced, false,
                          request));
}
void LivingPage::room(Ui &u, const CatRef &cat, Box b) {
    const Box play{b.x, b.y, b.w, b.h - 35};
    if (std::abs(play.w - area.w) > .5 || std::abs(play.h - area.h) > .5 ||
        std::abs(play.x - area.x) > .5 || std::abs(play.y - area.y) > .5) {
        scene.reset();
        area = play;
        drag = None;
        trail.stop();
        buttons = {};
    }
    u.fill(play, u.look.room(), 13);
    u.clip(play);
    u.studio.rooms.view(u, play, prefs.playScene, u.look.dark);
    const bool perches = shelf && (trial || prefs.living.windows);
    // A small movable sample window and a lower fixed one for landing.
    // Only the title rail and rounded painted panel belong to this room.
    const auto sample = [&](Box r, bool main) {
        const double title = std::min(27., r.h * .55);
        u.shadow(r, 10, 5, 3, .15);
        u.fill(r, u.look.card(), 10);
        const Box view{r.x + 5, r.y + title, r.w - 10, r.h - title - 5};
        u.clip(view);
        const bool night = u.look.dark;
        const auto sky = night  ? Colour{.16f, .17f, .31f, 1}
                         : main ? Colour{.57f, .83f, .89f, 1}
                                : Colour{.95f, .64f, .51f, 1};
        const auto horizon = night ? Colour{.57f, .36f, .53f, 1} : Colour{1, .88f, .67f, 1};
        u.blend(view, sky, horizon, true);
        u.disc({view.x + view.w * (main ? .72 : .30), view.y + .38 * view.h}, view.h * .19,
               night ? Colour{1, .93f, .72f, 1} : Colour{1, .95f, .71f, 1});
        if (night)
            for (int i = 0; i < 6; ++i)
                u.disc(
                    {view.x + view.w * (.12 + .15 * i), view.y + view.h * (.10 + .13 * ((i * 7) % 4))},
                    .85, {1, .94f, .86f, .85f});
        for (int i = 0; i < 3; ++i) {
            const double x = view.x + (i * .48) * view.w;
            u.oval({x, view.bottom() + view.h * .24}, view.w * .45, view.h * (i == 1 ? .82 : .65),
                   night  ? Colour{.24f, .27f, .42f, 1}
                   : main ? Colour{.39f, .66f, .61f, 1}
                          : Colour{.73f, .43f, .39f, 1});
        }
        u.oval({view.x + view.w * (main ? .05 : .96), view.bottom() + view.h * .31}, view.w * .82,
               view.h * .74,
               night  ? Colour{.13f, .17f, .29f, 1}
               : main ? Colour{.16f, .45f, .43f, 1}
                      : Colour{.50f, .29f, .34f, 1});
        if (view.h > 24)
            for (int i = 0; i < 3; ++i) {
                const double x = view.x + view.w * (main ? .16 + .095 * i : .68 + .09 * i);
                const double y = view.bottom() - view.h * (.15 + .04 * i);
                const double t = view.h * (i == 1 ? .56 : .39);
                u.shape({{x - t * .33, y}, {x, y - t}, {x + t * .33, y}},
                        night  ? Colour{.09f, .13f, .21f, 1}
                        : main ? Colour{.11f, .31f, .32f, 1}
                               : Colour{.38f, .22f, .31f, 1});
            }
        u.unclip();
        u.edge(r, u.look.ink(.16), 1, 10);
        if (!main)
            for (int i = 0; i < 3; ++i)
                u.disc({r.x + 10 + i * 8, r.y + title * .5}, 2.2, u.look.ink(.4));
        if (main) {
            const auto close = id("living close window");
            const Box button{r.x + 2, r.y, 24, title};
            u.describe(close, button, L"Close practice window");
            const auto center = button.middle();
            u.disc(center, 6.8, {.91f, .28f, .25f, 1});
            u.icon(Icon::Cross, center, 8, {1, 1, 1, 1});
            if (u.hit(close, button)) {
                shelf = false;
                mockHandle += 2;
                drag = None;
                u.again();
            }
            u.help(close, button, L"Close the practice window");
            const Box label{r.x + 27, r.y, r.w - 32, title};
            line(u, label, drag == Window ? L"Moving…" : L"Drag window", 11.5, true, Side::Middle);
        }
    };
    if (perches) {
        if (example != SCLiveJump)
            sample({play.x + .64 * play.w, play.y + .60 * play.h, play.w * .30, play.h * .22}, false);
        sample({play.x + mock.x * play.w, play.y + mock.y * play.h, std::min(play.w * .41, 242.),
                std::min(play.h * .33, 115.)},
               true);
    }
    if (trial && example == SCLiveZoomies) {
        u.fill({play.middle().x - 1, play.y, 2, play.h}, u.look.ink(.32));
        for (int j = 0; j < 2; ++j) {
            const Box label{play.x + 12 + j * .50 * play.w, play.y + 8, 86, 21};
            u.fill(label, u.look.card(), 10);
            line(u, label, j ? L"Display 2" : L"Display 1", 11, true, Side::Middle);
        }
    }
    simulate(u, cat, play);
    u.unclip();
    u.edge(play, u.look.ink(.13), 1);
    const Box strip{b.x, b.bottom() - 30, b.w, 30};
    if (tab == Place && !trial)
        screen(u, strip);
    else {
        auto text = trial ? wstring(L"Try it  ·  ") + LivingArt::action(example)
                    : !feedback.empty() && time < feedbackUntil ? feedback
                    : !prefs.enabled                            ? wstring(L"Resume Shadow to play")
                    : scene.waiting() ? wstring(L"Getting your pets ready…")
                                      : wstring(L"Stroke a pet or hold and drag to pick it up");
        if (!trial && time >= feedbackUntil)
            for (const auto &a : scene.actors)
                if (a.event > 0) {
                    text = LivingArt::action(a.event);
                    break;
                }
        line(u, {strip.x + 1, strip.y, strip.w - 97, 30}, text, 12.5, true);
        if (trial) {
            if (chip(u, id("living stop demo"), {strip.right() - 89, strip.y, 89, 30}, L"End demo",
                     Icon::Cross))
                resetDemo();
        } else if (prefs.living.windows &&
                   chip(u, id("living window"), {strip.right() - 91, strip.y, 91, 30},
                        shelf ? L"Windows" : L"Add window", shelf ? Icon::Check : Icon::Plus, false,
                        L"Show or hide the practice windows.")) {
            shelf = !shelf;
            if (!shelf)
                mockHandle += 2;
            u.again();
        }
    }
}
void LivingPage::screen(Ui &u, Box row) {
    const int count = std::max(1, screens);
    line(u, {row.x, row.y, row.w - 150, row.h},
         editing ? L"Drag or use arrow keys" : L"Choose a spot for each item", 12.3, true);
    const bool enabled = u.enabled;
    u.enabled = enabled && (screens > 1 || screenIndex > 0);
    const auto label =
        L"Display " + std::to_wstring(screenIndex + 1) + (screenIndex >= screens ? L" · Away" : L"");
    if (chip(u, id("living map"), {row.right() - 145, row.y, 145, row.h}, label, Icon::Screen, false,
             L"Preview the next display")) {
        screenIndex = (screenIndex + 1) % count;
        editing = false;
        scene.reset();
        u.again();
    }
    u.enabled = enabled;
}
void LivingPage::liveToggle(Ui &u) {
    if (!house.preview) {
        prefs.living.enabled = !prefs.living.enabled;
        confirm = false;
        message(!prefs.living.enabled ? L"Living Desktop is off"
                : !prefs.enabled ? L"Resume Shadow to show your room"
                : prefs.pointerTheme.enabled ? L"Choose a pet pointer to show your room"
                : L"Move outside Shadow to see your pets");
        changed(u);
        return;
    }
    if (!house.live)
        return;
    house.live->toggle(prefs);
    message(house.live->description());
    confirm = false;
    u.again();
}
bool LivingPage::draw(Ui &u, const CatRef &cat, Box b, bool small, const Portrait &face) {
    compact = small;
    time = u.now;
    if (previous > 0 && (time - previous > 1 || previous > time)) {
        scene.reset();
        drag = None;
        buttons = {};
    }
    previous = time;
    if (time >= checkAt) {
        screens = std::clamp(house.livingDisplays(), 1, int(SCLiveScreenLimit));
        checkAt = time + 2.;
    }
    if (who(chosen).empty() && (card == Character || card == Visit) &&
        (!chosen || prefs.living.visitors[chosen - 1].id.empty()))
        card = Main;
    if (!ink.open() && u.take(VK_ESCAPE)) {
        if (confirm)
            confirm = false;
        else if (card == Visit)
            card = Character;
        else if (card != Main)
            card = Main;
        else if (trial)
            resetDemo();
        else if (editing)
            editing = false;
        else
            return true;
        u.again();
    }
    const auto previousLook = u.look;
    const auto pageEnabled = u.enabled;
    bool popup = ink.open();
    u.enabled = pageEnabled && !popup;
    const double margin = compact ? 12 : 18;
    b = b.in(margin, 0);
    const double h = compact ? 32 : 36;
    if (roundButton(u, id("living back"), {b.x, b.y + 2, h, h}, L"Return to Studio", Icon::Previous))
        return true;
    line(u, {b.x + h + 9, b.y + 1, b.w - h - (compact ? 142 : 219), h + 2}, L"Living Desktop",
         compact ? 17 : 22);
    const bool live = house.preview ? house.live && house.live->enabled() : prefs.living.enabled;
    const double toggleWidth = compact ? 125 : 176;
    const auto state = house.live ? house.live->status() : LiveHold::Off;
    const bool allowed = u.enabled;
    u.enabled = allowed && (!house.preview || bool(house.live));
    if (chip(u, id("living toggle"), {b.right() - toggleWidth, b.y + 2, toggleWidth, h},
             live      ? L"Stop desktop"
             : !house.preview ? L"Start desktop"
             : compact ? L"Try desktop"
                       : L"Try on desktop",
             live ? Icon::Pause : Icon::Screen, live,
             !house.preview ? L"Show or hide your room on the desktop. Your settings stay saved."
             : house.live ? house.live->description() : L"Only available in the isolated preview.")) {
        if (live)
            liveToggle(u);
        else
            confirm = !confirm;
    }
    u.enabled = allowed;
    const double top = b.y + h + 12;
    const double width = compact ? b.w : std::clamp(b.w * .43, 332., 416.);
    const Box roomArea =
        compact ? Box{b.x, top, b.w, 198} : Box{b.x, top, b.w - width - 14, b.bottom() - top - 15};
    const bool fullPicker = compact && card == Invite && tab == Friends && !confirm;
    const auto topControls = fullPicker ? top : compact ? roomArea.bottom() + 6 : top;
    const Box cardBox{b.right() - width, topControls, width,
                      b.bottom() - topControls - (compact ? 0 : 15)};
    if (!fullPicker)
        room(u, cat, roomArea);
    else {
        buttons = {};
        trail.stop();
        drag = None;
    }
    u.fill(cardBox, u.look.card(), 19);
    u.edge(cardBox, u.look.ink(.08), 1, 19);
    u.look = previousLook.onCard();
    const auto inside = cardBox.in(compact ? 9 : 13);
    if (confirm) {
        line(u, {inside.x, inside.y, inside.w, 28},
             house.preview ? L"Try on your desktop?" : L"Start Living Desktop?", 18);
        u.paragraph(house.preview
                    ? L"Show click-through pets and furniture until you stop or quit. Your normal pointer "
                      L"and clicks stay with Windows. Quit regular Shadow first. Games and full-screen "
                      L"video stay clear."
                    : L"Show your pets and furniture outside Shadow. Clicks pass through to your apps. "
                      L"Games and full-screen video stay clear. This stays on until you stop it here.",
                    {inside.x, inside.y + 32, inside.w, inside.h - 78}, {compact ? 13. : 14.5, 650},
                    u.look.soft());
        const auto bottom = Box{inside.x, inside.bottom() - 36, inside.w, 36};
        if (chip(u, id("living cancel"), cell(bottom, 0, 2, 1), L"Stay in room"))
            confirm = false;
        if (chip(u, id("living start"), cell(bottom, 1, 2, 1), L"Start desktop", Icon::Play, true))
            liveToggle(u);
    } else {
        const int newTab = u.segments(id("living tabs"), {inside.x, inside.y, inside.w, 34},
                                      {L"Pets", L"Decor", L"Acts", L"Options", L"Cursor"}, int(tab));
        if (newTab != tab) {
            tab = Tab(newTab);
            resetDemo();
            card = Main;
            editing = false;
            drag = None;
            u.again();
        }
        const Box content{inside.x, inside.y + 43, inside.w, inside.h - 43};
        if (tab == Place)
            furniture(u, content);
        else if (tab == Shows)
            performances(u, content);
        else if (tab == Options)
            options(u, content);
        else if (tab == Ink) {
            u.enabled = pageEnabled;
            popup = ink.draw(u, prefs, content, compact, [&] { changed(u); });
        } else if (card == Invite)
            invite(u, content, face);
        else if (card == Character)
            personality(u, content);
        else if (card == Visit)
            visit(u, content);
        else
            roster(u, content, face);
    }
    u.look = previousLook;
    u.enabled = pageEnabled;
    if (!popup && !fullPicker && house.live &&
        (state == LiveHold::Installed || state == LiveHold::Graphics || state == LiveHold::Paused ||
         (live && state == LiveHold::Ready))) {
        const auto bar = Box{roomArea.x + 6, roomArea.y + 6, roomArea.w - 12, 26};
        u.fill(bar, u.look.card(), 11);
        line(u, bar.in(5, 0), house.live->description(), 12, false, Side::Middle);
    }
    u.again(.25);
    return false;
}
} // namespace win
