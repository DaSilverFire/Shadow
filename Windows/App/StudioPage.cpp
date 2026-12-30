#include "Pages.hpp"
#include "LivingPage.hpp"
#include "StudioPresets.hpp"

namespace win {
namespace {
Colour tint(unsigned n) {
    return {float(n >> 16 & 255) / 255, float(n >> 8 & 255) / 255, float(n & 255) / 255, 1};
}
bool button(Ui &u, Id key, Box b, const wstring &label, Icon icon = Icon::None, bool strong = false,
            bool enabled = true, const wstring &help = {}) {
    const auto before = u.enabled;
    u.enabled &= enabled;
    const Press style{strong ? Press::Strong : Press::Pale, b.h, 8, b.h >= 40 ? 15. : 13.5, 750};
    const bool hit = u.press(key, b, style, label, icon, help);
    u.describe(key, b, !label.empty() ? label : help);
    u.enabled = before;
    return hit;
}
void star(Ui &u, Spot p, double r, Colour c) {
    vector<Spot> points;
    for (int i = 0; i < 10; ++i) {
        const double a = pi * (.2 * i - .5), d = r * (i % 2 ? .5 : 1.);
        points.push_back(p + Spot{d * std::cos(a), d * std::sin(a)});
    }
    u.shape(points, c);
}
void camera(Ui &u, Spot p, Colour c) {
    u.edge(Box::around(p + Spot{0, 1}, 20, 13.5), c, 2, 3.5);
    u.ring(p + Spot{0, 1}, 4.5, c, 1.7);
    u.fill(Box::around(p + Spot{0, -6}, 9, 4), c, 1.6);
    u.disc(p + Spot{6, -1.5}, .95, c);
}

// Scroll each tool independently. Tab navigation reveals the newly focused
// row and every control uses the same bounds for clicks and keyboard access.
class Rows {
    Ui &u;
    Id key;
    Box area;
    double length, offset;
    size_t first;
    bool wheel;

  public:
    Rows(Ui &u, Id key, Box b, double height)
        : u(u), key(key), area(b), length(height), first(u.controls.size()), wheel(u.in.wheel != 0) {
        offset = u.scroll(key, area, height);
        u.clip(area);
    }
    Box row(double y, double h) const {
        return {area.x + 4, area.y + y - offset, area.w - (length > area.h ? 14 : 8), h};
    }
    ~Rows() {
        u.unclip();
        for (size_t i = first; i < u.controls.size(); ++i) {
            const auto &v = u.controls[i];
            if (wheel && u.focus(v.group)) {
                // Scrolling deliberately moves focus out of view. Keep the
                // caret without forcing the next frame back to the old row.
                u.focusKey(v.group, false);
                break;
            }
            if (u.focus(v.group) && (v.box.y < area.y || v.box.bottom() > area.bottom())) {
                const double y = v.box.y - area.y + offset;
                u.reveal(key, y - 4, y + v.box.h + 4, area.h);
                u.again();
                break;
            }
        }
        if (length <= area.h)
            return;
        const double h = std::max(20., area.h * area.h / length);
        u.fill({area.right() - 5, area.y + (area.h - h) * offset / (length - area.h), 3.5, h},
               u.look.ink(.26), 2);
    }
};
Box part(Box b, int index, int count = 2, double gap = 8) {
    const auto width = (b.w - (count - 1) * gap) / count;
    return {b.x + index * (width + gap), b.y, width, b.h};
}
} // namespace

const LivingScene *Pages::livingScene() const { return livingRoom ? &livingRoom->state() : nullptr; }
bool Pages::visitSafe(double t) const {
    return !isCustomizing() && !browsing && !choosingFamily() && !booth && !livingRoom && !pad && !importing && !updatesOpen &&
           !soundsPage && !keyPage && !movePad &&
           !help && !programs && !editing && !aiming && !edging && !ui.hasNews() && !ui.in.held &&
           !ui.caret() && t - interactedAt >= 2 && lookName.empty() &&
           (page != Page::Play || !room ||
            (!room->games().progress().active() && !room->games().busy()));
}
void Pages::openTool(Tool destination) {
    if (draft || browsing || booth)
        return;
    turn(Page::Studio);
    livingRoom.reset();
    if (destination == Tool::Living) {
        stage.reset();
        home.clear();
        ui.forget();
        livingRoom = std::make_shared<LivingPage>(prefs, house);
    }
    tool = destination;
    ui.again();
}
bool Pages::acceptGuest(int index, int minutes, PetDraft guest) {
    if (!livingRoom || !guest.pet || !prefs.living.guest(index, guest.pet, guest.profile.nickname,
                                                          minutes, win::now())) return false;
    prefs.living.visitors[index].recipe = std::make_shared<PetDraft>(std::move(guest));
    livingRoom->joined();
    if (house.live) house.live->changed(prefs);
    ui.again();
    return true;
}
void Pages::openPhoto() {
    if (draft || browsing || booth)
        return;
    turn(Page::Studio);
    booth = std::make_unique<PhotoBooth>();
    stage.reset();
    home.clear();
    ui.forget();
    ui.again();
}

void Pages::studioPage() {
    const bool compact = where == Where::Panel;
    const auto pet = cat();
    auto &life = *house.life;
    const auto &options = prefs.routines;
    if (workingPet != prefs.cat) {
        workingPet = prefs.cat;
        lookName.clear();
        lookIssue.clear();
        lastLook.reset();
        occasional = {};
        stage.reset();
        interactedAt = now;
        ui.jump(id("lookbook list"), 0);
    }
    const Box area{0, head, all.w, all.h - head - (compact ? foot + 12 : 0)};
    if (livingRoom) {
        if (livingRoom->draw(ui, pet, area, compact, [&](const wstring &key) -> const Art & { return face(key); })) {
            openTool(Tool::Tricks);
            ui.forget();
            ui.focusKey(id("living room"));
        }
        return;
    }
    if (booth) {
        if (booth->draw(ui, studio, pet, prefs.called(), area, compact)) {
            booth.reset();
            ui.forget();
            ui.focusKey(id("open photo"));
        } else if (booth->pending)
            house.photo(*std::exchange(booth->pending, {}));
        return;
    }
    const double width = std::clamp(all.w * .48, 362., 510.);
    const Box seat =
        compact ? Box{0, head, all.w, 174} : Box{0, head, all.w - width - 18, all.h - head - 9};
    const Box card = compact ? Box{12, seat.bottom(), all.w - 24, area.bottom() - seat.bottom()}
                             : Box{seat.right(), head + 6, width, all.h - head - 24};
    const double scale = compact ? .46 : std::min(seat.w / 438., seat.h / 486.);
    const Spot center{seat.w * (compact ? .37 : .5), compact ? seat.h - 27 : seat.h * .5 + 127 * scale};
    home.paint(ui, Home::Fitting, seat, prefs.playScene, center, scale);
    if (!compact) {
        const wstring name = prefs.called();
        const auto font = ui.fitted(name, {25, 850}, seat.w - 60, .62);
        const auto label = Box::around({seat.middle().x, seat.y + 25},
                                       std::min(seat.w - 32, ui.wide(name, font) + 26), 36);
        ui.fill(label, with(ui.look.ground(), .87), 16);
        ui.words(name, label.in(10, 0), font, ui.look.ink(), Side::Middle);
    }
    if (!stage)
        stage = std::make_unique<Performer>(studio);
    const bool accepting = prefs.enabled && !ui.reduced &&
                           (!life.focus.running() || life.focus.paused) &&
                           !life.playing(prefs.cat, now) && !stage->activeTrick() && !ui.caret() &&
                           tool == Tool::Tricks && buttons.active;
    if (const int kind =
            occasional.decide(now, now - interactedAt, prefs.cat, options, prefs.motion().sit, accepting,
                              ui.in.held || ui.in.key || ui.in.pressed, house.preview && prefs.tricks))
        life.play(prefs.cat, kind, now);
    if (life.performer == prefs.cat && life.started != performedAt && life.playing(prefs.cat, now)) {
        stage->trick(life.trick, life.side);
        performedAt = life.started;
        occasional.started(life.trick, now);
    }
    if (ui.reduced)
        stage->trick(tool == Tool::Tricks && life.performer == prefs.cat ? life.trick : 0, life.side);
    // Reserve headroom for long ears and taller hats throughout a jump.
    const double size = scale * (pet->longEars() || pet->finish.tall() ? 174.
                                 : pet->dachshund() || pet->imported   ? 166.
                                                                       : 198.);
    const Spot paws{center.x - size * .3, center.y + seat.y};
    stage->show(ui, seat, {size, paws, false, false, true}, company(), voice);

    const Box cameraButton = compact ? Box{all.w - 122, seat.bottom() - 54, 104, 38}
                                     : Box{seat.middle().x - 169, seat.bottom() - 52, 152, 43};
    const Box livingButton = compact ? Box{all.w - 154, seat.bottom() - 99, 136, 38}
                                     : Box{seat.middle().x - 9, seat.bottom() - 52, 178, 43};
    ui.describe(id("living room"), livingButton, L"Living Desktop");
    if (ui.press(id("living room"), livingButton, {Press::Pale,livingButton.h,8,compact ? 13. : 15.,780},
                 L"Living Desktop", Icon::Screen, L"Bring in friends, rearrange the room and try desktop mode.")) {
        openTool(Tool::Living);
        return;
    }
    const auto open = ui.press(
        id("open photo"), cameraButton, Press::strong(cameraButton.h), [&](const Box &b, Colour ink) {
            camera(ui, {b.x + 23, b.middle().y}, ink);
            ui.words(compact ? L"Photo" : L"Photo studio", {b.x + 42, b.y, 0, b.h},
                     {compact ? 14. : 16., 780}, ink);
        });
    ui.describe(id("open photo"), cameraButton, L"Photo studio");
    ui.help(id("open photo"), cameraButton, L"Photo studio  ·  Ctrl+Shift+P");
    if (open || (ui.in.shift && ui.take('P', true))) {
        openPhoto();
        return;
    }
    ui.fill(card, ui.look.card(), compact ? 21 : 26);
    ui.edge(card, ui.look.ink(.065), .9, compact ? 21 : 26);
    const auto before = ui.look;
    ui.look = before.onCard();
    const Box controls = card.in(compact ? 10 : 16, compact ? 10 : 15);
    const Box tabs{controls.x, controls.y, controls.w, 40};
    const auto selected =
        Tool(ui.segments(id("studio tools"), tabs, {L"Tricks", L"Looks", L"Focus", L"Desk"}, int(tool)));
    if (selected != tool) {
        tool = selected;
        ui.again();
    }
    if (life.focus.phase != FocusClock::Ready) {
        const auto color = tool == Tool::Focus ? ui.look.onStrong() : ui.look.ink();
        const auto point = Spot{tabs.x + tabs.w * .71, tabs.middle().y};
        if (life.focus.phase == FocusClock::Done)
            ui.icon(Icon::Check, point, 11, color);
        else
            ui.disc(point, 2.7, color);
    }
    const double y = tabs.bottom() + (compact ? 6 : 11);
    const Box b{controls.x, y, controls.w, card.bottom() - y - 9};
    switch (tool) {
    case Tool::Tricks:
        showTime(b, compact);
        break;
    case Tool::Looks:
        lookbook(b, compact);
        break;
    case Tool::Focus:
        focusSession(b, compact);
        break;
    case Tool::Desk:
        deskStyle(b, compact);
        break;
    case Tool::Living: break;
    }
    ui.look = before;
}

void Pages::showTime(Box b, bool compact) {
    auto &life = *house.life;
    auto &favorite = prefs.routines.favorite;
    const int picked = life.performer == prefs.cat ? life.trick : favorite;
    if (!compact) {
        ui.words(L"Tricks", {b.x + 5, b.y, b.w - 10, 35}, {27, 870}, ui.look.ink());
        ui.words(L"Choose a trick. Play it again to switch paws.", {b.x + 5, b.y + 34, b.w - 10, 23},
                 {14, 550}, ui.look.soft());
    }
    const double y = b.y + (compact ? 4 : 69), gap = compact ? 6 : 8;
    const double h = compact ? 39 : std::clamp((b.h - 186) / 4, 39., 49.);
    const Icon symbol[] = {Icon::EyeOff,  Icon::Hand, Icon::Paw,    Icon::Shirt,
                           Icon::Sparkle, Icon::Wave, Icon::Motion, Icon::Heart};
    constexpr unsigned colors[]{0xf8ccb1, 0xb3e5dc, 0xc1d2fd, 0xffdf9d,
                                0xffda89, 0xf4c4db, 0xd4efac, 0xd7c7fa};
    if (current && badgePet != current->serial) {
        trickBadges.clear();
        badgePet = current->serial;
    }
    // Stage two badges per paint instead of blocking every first frame on
    // eight GPU readbacks. Each icon uses this pet, including its clothes.
    const size_t count = size_t(sc_trick_count());
    if (current && trickBadges.size() < count) {
        ui.lift();
        const auto end = std::min(count, trickBadges.size() + 2);
        while (trickBadges.size() < end)
            trickBadges.push_back(photo::badge(studio, *current, int(trickBadges.size()) + 1));
        ui.lower();
        if (trickBadges.size() < count)
            ui.again();
    }
    for (int i = 0; i < sc_trick_count(); ++i) {
        const int kind = i + 1;
        const wstring title = wide(sc_trick_name(kind));
        const auto key = id("studio trick", kind);
        const auto rect = part({b.x + 4, y + (i / 2) * (h + gap), b.w - 8, h}, i % 2);
        const bool on = picked == kind;
        const bool hit =
            ui.press(key, rect, on ? Press::strong(h) : Press::pale(h), [&](const Box &at, Colour ink) {
                const double diameter = compact ? 29 : std::min(35., h - 7);
                const auto pos = Spot{at.x + 7 + diameter * .5, at.middle().y};
                ui.disc(pos, diameter * .5, tint(colors[i % std::size(colors)]));
                if (size_t(i) < trickBadges.size() && trickBadges[i]) {
                    const auto &badge = trickBadges[i];
                    const auto size = badge->size;
                    const double scale = (diameter - 4) / std::max(size.wide, size.high);
                    ui.picture(badge->page.get(),
                               Box::around(pos, size.wide * scale, size.high * scale));
                } else
                    ui.icon(symbol[i % std::size(symbol)], pos, 16, with(Look::soot, .72));
                const double left = diameter + 14, available = at.w - left - (kind == favorite ? 25 : 7);
                ui.words(title, {at.x + left, at.y, available, at.h},
                         ui.fitted(title, {compact ? 13.5 : 14.5, 720}, available, .76), ink);
                if (kind == favorite)
                    star(ui, {at.right() - 16, at.middle().y}, 8, ink);
            });
        ui.describe(key, rect, title + (kind == favorite ? L", favorite" : L""));
        ui.help(key, rect, L"Perform " + title);
        if (hit) {
            life.play(prefs.cat, kind, now);
            ui.again();
        }
    }
    const Box choices{b.x + 4, y + 4 * (h + gap) + 4, b.w - 8, 36};
    if (button(ui, id("favorite trick"), part(choices, 0),
               favorite == picked ? L"Favorite" : L"Make favorite", Icon::Sparkle, false,
               favorite != picked)) {
        favorite = picked;
        changed();
    }
    if (button(ui, id("random trick"), part(choices, 1), L"Surprise me", Icon::Motion)) {
        const int n = std::uniform_int_distribution<int>(1, sc_trick_count() - 1)(demoRandom);
        life.play(prefs.cat, n + (n >= picked), now);
        ui.again();
    }
    if (!compact) {
        const auto text = ui.reduced ? L"Reduced motion shows each trick at its peak."
                          : house.preview
                              ? L"Right-click the preview house in the tray to play a trick here."
                              : L"Right-click Shadow in the tray to perform a trick on your desktop.";
        ui.paragraph(text, {b.x + 5, choices.bottom() + 11, b.w - 10, 42}, {13, 550}, ui.look.soft());
    } else if (b.bottom() - choices.bottom() >= 23) {
        ui.words(L"Tap again to switch paws.", {b.x, choices.bottom() + 4, b.w, 19}, {12.5, 550},
                 ui.look.soft(), Side::Middle);
    }
}

bool Pages::wearLook(const SavedLook &item) {
    const auto *file = prefs.file();
    if (!file || !item.fits(prefs) || file->name != item.body || !current || current->name != file->name)
        return false;
    if (item.matches(prefs))
        return true;
    const auto &before = prefs.profile();
    auto after = item.dressed(before).clean(prefs.cat);
    const auto next = forProfile(current, after, prefs.cat, prefs.modelDirectory);
    if (!next || after.finish != item.finish || after.page != item.page)
        return false;
    if (!after.finish.plain() || after.fit) {
        ui.lift();
        after.face = studio.face(*next, file->brow);
        ui.lower();
        if (after.face.empty())
            return false;
    }
    lastLook = SavedLook{L"Previous", file->name, before.finish, before.page};
    prefs.keep(prefs.cat, after);
    portraits.erase(prefs.cat);
    portraits.erase(L"album/" + prefs.cat);
    current = next;
    known = false;
    lookIssue.clear();
    changed();
    return true;
}

void Pages::lookbook(Box b, bool compact) {
    auto &book = prefs.lookbook;
    auto &removed = house.life->removed;
    const bool undoDelete =
        removed && removed->pet == prefs.cat && removed->look.body == prefs.base(prefs.cat);
    if (prefs.profile().fit || (current && current->imported)) {
        ui.words(L"Custom 3D model", {b.x + 5, b.y + 5, b.w - 10, 32}, {20, 830}, ui.look.ink());
        ui.paragraph(L"This pet has its own materials. You can take a photo or try tricks with it. "
                     L"Choose a library pet to try outfits.",
                     {b.x + 5, b.y + 42, b.w - 10, 88}, {15, 550}, ui.look.soft());
        if (button(ui, id("studio models"), {b.x + 5, b.y + 132, b.w - 10, 38}, L"Pet library",
                   Icon::Grid))
            browse();
        return;
    }
    const auto &items = book.forPet(prefs.cat);
    const bool roomLeft = items.size() < Lookbook::limit;
    const double headSize = compact ? 20 : 23;
    const double below = 109 + (undoDelete ? 41 : 0) + (lookIssue.empty() ? 0 : 24);
    const double collection = below + 43 * items.size();
    const double edit = collection + 34 + 6 * 48;
    const Id list = id("lookbook list");
    Rows rows(ui, list, b, edit + 47);
    const auto title = rows.row(3, 31);
    ui.words(L"Lookbook", title, {headSize, 850}, ui.look.ink());
    if (lastLook &&
        button(ui, id("undo look"), {title.right() - 112, title.y, 112, 31}, L"Undo look", Icon::Undo)) {
        const auto prior = *lastLook;
        if (wearLook(prior))
            lastLook.reset();
        else
            lookIssue = L"This look needs its original pet.";
        ui.again();
    }
    const auto detail = rows.row(36, 22);
    const wstring name = prefs.called();
    const wstring label = L"Save " + name + L"’s colors and outfit.";
    ui.words(label, {detail.x, detail.y, detail.w - 64, detail.h},
             ui.fitted(label, {13.5, 550}, detail.w - 64, .74), ui.look.soft());
    ui.words(std::to_wstring(items.size()) + L" / " + std::to_wstring(Lookbook::limit), detail,
             {13, 750}, ui.look.soft(), Side::Right);
    const auto save = rows.row(63, 37);
    const Box input{save.x, save.y, save.w - 83, save.h};
    const auto typed =
        ui.field(id("name look"), input, lookName, L"Name this look", {14, 650}, Profile::longest);
    ui.describe(id("name look"), input, L"Name this look", Ui::Role::Edit);
    const bool canSave = roomLeft && !letters::clean(lookName).empty();
    if (button(ui, id("save look"), {save.right() - 76, save.y, 76, save.h}, L"Save", Icon::Plus, true,
               canSave) ||
        (typed.done && canSave)) {
        if (book.capture(prefs, lookName)) {
            lookName.clear();
            lookIssue.clear();
            ui.focusKey(id("wear saved", 0));
            ui.jump(list, 0);
            changed();
        } else {
            lookIssue = L"This outfit needs its original movement.";
            ui.focusKey(id("name look"));
        }
        return;
    }
    double y = 106;
    if (!lookIssue.empty()) {
        ui.words(lookIssue, rows.row(y, 21), {13, 650}, ui.look.ink());
        y += 24;
    }
    if (undoDelete && button(ui, id("restore look"), rows.row(y, 35),
                             L"Restore “" + removed->look.title + L"”", Icon::Undo, false, roomLeft)) {
        if (book.restore(*removed)) {
            removed.reset();
            lookIssue.clear();
            changed();
        } else
            lookIssue = L"Remove a look to make room.";
        ui.again();
        return;
    }
    for (size_t i = 0; i < items.size(); ++i) {
        const auto &item = items[i];
        const Box line = rows.row(below + 43 * i, 36);
        const Box apply{line.x, line.y, line.w - 43, line.h};
        const bool on = item.matches(prefs);
        const auto key = id("wear saved", int(i));
        const bool hit = ui.press(key, apply, Press::pale(36), [&](const Box &q, Colour ink) {
            const auto p = Spot{q.x + 19, q.middle().y};
            ui.disc(p, 9, tint(item.page.value_or(item.finish.hatDye.value_or(item.finish.fabric))));
            ui.ring(p, 9, ui.look.ink(.16), 1);
            ui.words(item.title, {q.x + 36, q.y, q.w - 66, q.h},
                     ui.fitted(item.title, {14, 700}, q.w - 67, .73), ink);
            if (on)
                ui.icon(Icon::Check, {q.right() - 18, p.y}, 18, ink);
        });
        ui.describe(key, apply, L"Wear " + item.title, Ui::Role::Check, on);
        if (hit && !wearLook(item)) {
            lookIssue = L"This look needs its original pet.";
            ui.again();
        }
        if (button(ui, id("remove look", int(i)), {line.right() - 36, line.y, 36, 36}, L"", Icon::Bin,
                   false, true, L"Remove " + item.title)) {
            removed = book.remove(prefs.cat, i);
            ui.focusKey(id("restore look"));
            ui.jump(list, 0);
            lookIssue.clear();
            changed();
            return;
        }
    }
    {
        ui.words(L"Try a collection", rows.row(collection, 29), {17, 800}, ui.look.ink());
        for (int i = 0; i < int(std::size(studioOutfits)); ++i) {
            const auto &set = studioOutfits[i];
            const auto item = set.look(prefs);
            const bool on = item.matches(prefs);
            const auto key = id("starter look", i);
            const auto q = part(rows.row(collection + 34 + (i / 2) * 48, 41), i % 2);
            const bool hit = ui.press(key, q, on ? Press::strong(q.h) : Press::pale(q.h),
                                      [&](const Box &r, Colour ink) {
                                          const Spot p{r.x + 21, r.middle().y};
                                          ui.disc(p, 13.5, tint(set.accent));
                                          ui.disc(p, 11.5, tint(set.cloth));
                                          ui.oval(p + Spot{0, -5}, 9.8, 6, tint(set.top));
                                          ui.icon(Icon::Shirt, p + Spot{0, 1}, 14, {1, 1, 1, 1});
                                          ui.words(set.name, {r.x + 42, r.y, r.w - 48, r.h},
                                                   ui.fitted(set.name, {13.5, 720}, r.w - 48, .75), ink);
                                      });
            ui.describe(key, q, set.name, Ui::Role::Check, on);
            if (hit && !wearLook(item)) {
                lookIssue = L"This look needs its original pet.";
                ui.jump(list, 0);
            }
        }
    }
    if (button(ui, id("customize look"), rows.row(edit, 38), L"Edit in Customize", Icon::Sliders))
        house.customize(false);
}

void Pages::focusSession(Box b, bool compact) {
    auto &f = house.life->focus;
    auto &r = prefs.routines;
    const bool ready = f.phase == FocusClock::Ready;
    const bool done = f.phase == FocusClock::Done;
    const auto title = ready      ? L"Focus together"
                       : done     ? (f.rest ? L"Break complete" : L"Focus complete")
                       : f.paused ? (f.rest ? L"Break paused" : L"Focus paused")
                                  : (f.rest ? L"Taking a break" : L"Focusing");
    const double width = std::min(405., b.w - 8);
    const double x = b.middle().x - width / 2, gap = compact ? 8 : 13;
    const double h = std::clamp(b.h - (compact ? 240. : 322.), 0., 55.);
    double y = b.y + h * .4 + 3;
    ui.words(title, {x, y, width, 36}, {compact ? 22. : 27., 860}, ui.look.ink(), Side::Middle);
    y += 36 + gap;
    if (ready) {
        const double tall = compact ? 55 : 78;
        const double cy = y + tall * .5;
        const double dx = std::min(width * .405, 133.);
        if (button(ui, id("focus shorter"), Box::around({b.middle().x - dx, cy}, 40, 40), L"",
                   Icon::Minus, false, r.minutes > 1, L"One minute less")) {
            --r.minutes;
            changed();
        }
        ui.words(std::to_wstring(r.minutes) + L" min", {x, y, width, tall}, {compact ? 31. : 39., 850},
                 ui.look.ink(), Side::Middle);
        if (button(ui, id("focus longer"), Box::around({b.middle().x + dx, cy}, 40, 40), L"", Icon::Plus,
                   false, r.minutes < 120, L"One minute more")) {
            ++r.minutes;
            changed();
        }
        y += tall + gap;
        for (int i = 0; i < int(std::size(Routines::sessions)); ++i) {
            const int minutes = Routines::sessions[i];
            const auto key = id("focus preset", i);
            const auto q = part({x, y, width, 35}, i, 5, 6);
            const auto label = std::to_wstring(minutes);
            const bool on = minutes == r.minutes;
            if (ui.press(key, q, on ? Press::strong(35) : Press::pale(35), label)) {
                r.minutes = minutes;
                changed();
            }
            ui.describe(key, q, label + L" minutes", Ui::Role::Check, on);
        }
        y += 35 + gap;
        if (button(ui, id("start focus"), {x, y, width, 44}, L"Start focus", Icon::Play, true)) {
            f.start(now, r);
            ui.focusKey(id("pause focus"));
        }
        y += 44 + gap;
    } else {
        const double height = compact ? 76 : 103;
        const auto time = f.remaining(now, r.minutes);
        ui.words(time, {x, y, width, height}, {compact ? 47. : 59., 850}, ui.look.ink(), Side::Middle);
        y += height;
        const double fraction = f.fraction(now);
        const double line = width - 16;
        ui.fill({x + 8, y, line, 8}, ui.look.groove(), 4);
        ui.fill({x + 8, y, line * fraction, 8}, ui.look.strong(), 4);
        ui.disc({x + 8 + line * fraction, y + 4}, 6, ui.look.strong());
        y += 13 + gap * 1.5;
        const Box buttons{x, y, width, 42};
        if (done) {
            if (button(ui, id("next focus"), part(buttons, 0), f.rest ? L"Focus again" : L"5 min break",
                       Icon::Play, true)) {
                f.start(now, r, !f.rest);
                ui.focusKey(id("pause focus"));
            }
        } else if (button(ui, id("pause focus"), part(buttons, 0), f.paused ? L"Resume" : L"Pause timer",
                          f.paused ? Icon::Play : Icon::Pause, true)) {
            f.pause(now);
            ui.again();
        }
        if (button(ui, id("end focus"), part(buttons, 1), done ? L"Close" : L"End")) {
            f.reset();
            ui.focusKey(id("start focus"));
        }
        if (f.running() && !f.paused)
            ui.again(std::min(1., f.left(now)));
        y += 42 + gap;
    }
    const auto tip =
        ready      ? L"Check the tray for time remaining. Take a five-minute break when you finish."
        : done     ? L"Nice work. Your pet is ready when you are."
        : f.paused ? L"Your timer is paused."
                   : L"The timer keeps going while the window is minimized.";
    ui.paragraph(tip, {x + 3, y, width - 6, b.bottom() - y}, {13.5, 530}, ui.look.soft());
}

void Pages::deskStyle(Box b, bool compact) {
    auto &r = prefs.routines;
    const bool shortWindow = b.h < 375;
    const double gap = compact ? 5 : shortWindow ? 6 : 9;
    const double choices = compact ? 31 : shortWindow ? 36 : 40;
    const double first = compact ? 32 : shortWindow ? 38 : 41;
    const double idle = first + (choices + gap) * 2;
    const double header = idle + (compact ? 35 : shortWindow ? 73 : 78);
    const double periods = header + (compact ? 49 : shortWindow ? 64 : 68);
    const double actionHeight = compact ? 33 : 37;
    const double intervalHeight = compact ? 30 : 34;
    const double actions = periods + intervalHeight + gap;
    Rows rows(ui, id("studio desk list"), b, actions + actionHeight + 5);
    const auto title = rows.row(2, compact ? 26 : 31);
    ui.words(L"Cursor colors", title, {compact ? 17. : 20., 830}, ui.look.ink());
    if (lastStyle &&
        button(ui, id("undo ink"), {title.right() - 82, title.y, 82, title.h}, L"Undo", Icon::Undo)) {
        prefs.dot = *lastStyle;
        lastStyle.reset();
        changed();
    }
    for (int i = 0; i < int(std::size(studioPalettes)); ++i) {
        const auto &palette = studioPalettes[i];
        const auto sample = palette.sample(prefs.dot);
        const auto key = id("studio ink", i);
        auto &art = cursorSamples[i];
        if (!art)
            art = tipArt(ui, palette.sample(DotStyle{}));
        const auto rect = part(rows.row(first + i / 3 * (choices + gap), choices), i % 3, 3, 5);
        const bool on = sample == prefs.dot;
        const bool hit = ui.press(key, rect, on ? Press::strong(choices) : Press::pale(choices),
                                  [&](const Box &q, Colour ink) {
                                      ui.place(art, {q.x + 17, q.middle().y}, 2.12);
                                      const Type t = ui.fitted(palette.name, {13, 720}, q.w - 36, .74);
                                      ui.words(palette.name, {q.x + 31, q.y, q.w - 34, q.h}, t, ink);
                                  });
        ui.describe(key, rect, wstring(palette.name) + L" cursor", Ui::Role::Check, on);
        if (hit && !on) {
            lastStyle = prefs.dot;
            prefs.dot = sample;
            changed();
        }
    }
    const auto idleRow = rows.row(idle, compact ? 30 : 34);
    const auto name = L"Occasional trick · " + wide(sc_trick_name(r.favorite));
    ui.describe(id("occasional trick"), idleRow, name, Ui::Role::Check, r.idleTricks);
    if (ui.tile(id("occasional trick"), idleRow, name, r.idleTricks,
                L"Play your favorite trick once in a while when the pointer rests."))
        changed();
    const auto detail =
        house.preview
            ? L"Plays in Studio when the pointer rests. The preview stays inside its window."
            : L"Your pet waits for a quiet moment. Tricks pause for games, typing and focus time.";
    if (!compact)
        ui.paragraph(detail, rows.row(idle + 37, 36), {13, 510}, ui.look.soft());
    const auto counts = Rotation::installed(prefs).size();
    ui.words(L"Visits from favorites", rows.row(header, 26), {17, 810}, ui.look.ink());
    ui.words(std::to_wstring(counts) + L" ready", rows.row(header, 26), {13, 690}, ui.look.soft(),
             Side::Right);
    if (compact)
        ui.words(counts < 2 ? L"Heart two installed pets in the library."
                            : L"Choose how often pets take turns.",
                 rows.row(header + 24, 20), {13, 530}, ui.look.soft());
    else
        ui.paragraph(counts < 2
                         ? L"Heart at least two installed pets in the library to let them take turns."
                         : L"Choose how often your installed favorites take turns.",
                     rows.row(header + 26, 37), {13, 510}, ui.look.soft());
    for (int i = 0; i < int(std::size(Routines::intervals)); ++i) {
        const int minutes = Routines::intervals[i];
        const auto row = part(rows.row(periods, intervalHeight), i, 5, 5);
        const bool on = minutes == r.every;
        const auto label = minutes ? std::to_wstring(minutes) + L"m" : L"Off";
        const auto key = id("visit interval", i);
        ui.enabled = !minutes || counts >= 2;
        if (ui.press(key, row, {on ? Press::Strong : Press::Pale, intervalHeight, 5, 13.5, 750},
                     label)) {
            r.every = minutes;
            house.life->rotation.reset(prefs, now);
            changed();
        }
        ui.describe(key, row,
                    minutes ? L"Visit every " + std::to_wstring(minutes) + L" minutes" : L"Stop visits",
                    Ui::Role::Check, on);
        ui.enabled = true;
    }
    if (button(ui, id("visit library"), part(rows.row(actions, actionHeight), 0), L"Pet library",
               Icon::Grid))
        browse();
    if (button(ui, id("next favorite"), part(rows.row(actions, actionHeight), 1), L"Next favorite",
               Icon::Next, false, counts >= 2) &&
        Rotation::next(prefs)) {
        house.life->rotation.reset(prefs, now);
        changed();
    }
}
} // namespace win
