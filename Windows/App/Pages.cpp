#include "Pages.hpp"

namespace win {
namespace {
wstring percent(double v) { return std::to_wstring(int(std::lround(v * 100))) + L"%"; }
wstring rate(double v) { return number(v) + L"×"; }
/// He stands so on show that his middle, tail and all, lies this far to the right of his paws.
constexpr double stance = .33;
constexpr double leastSize = 38, mostSize = 132;
} // namespace

// ---- One picture ----------------------------------------------------------------------------------------------
double Pages::height(Page p) {
    switch (p) {
    case Page::Cats: return 598;
    case Page::Play: return 620;
    case Page::Settings: return 616;
    }
    return 598;
}
CatRef Pages::cat() {
    const auto *file = prefs.file();
    if (file && (!current || current->name != file->name)) {
        // Until he is there the one before stays.
        if (const auto next = current ? file->fetch() : file->open())
            current = next;
        else if (file->opens())
            ui.again(.01);
    }
    if (current && file && current->name == file->name)
        current = dressed(current, prefs.profile().finish);
    return current;
}
void Pages::changed() {
    house.changed();
    ui.again();
}
void Pages::turn(Page p) {
    if (page == p)
        return;
    page = p;
    tidy();
}
void Pages::leave() { tidy(); }
void Pages::tidy() {
    help = programs = aiming = edging = zooming = editing = editingText = dragging = known = false;
    practice = L"Shadow is sleeping.";
    sightPage = 0;
    edgePreview.reset();
    dragged = -1;
    putAside();
    if (room)
        room->stop();
    // Whoever comes here next finds him as if he had just arrived.
    stage.reset();
    small.reset();
    ui.forget();
}
wstring Pages::wait(double v) {
    const int all = int(std::lround(v)), m = all / 60, s = all % 60;
    if (m == 0)
        return std::to_wstring(s) + L" sec";
    return s == 0 ? std::to_wstring(m) + L" min" : std::to_wstring(m) + L"m " + std::to_wstring(s) + L"s";
}
double Pages::draw(Studio::Canvas &c, double scale, double t, Where w, bool dark) {
    k = scale, now = t, where = w;
    const auto who = cat();
    if (draft && (!who || w != Where::Window || page != Page::Cats || !isFor(prefs.cat)))
        putAside();
    // Another pet brings another colour, and the pages go over to it. Whoever he belongs to can have
    // chosen one.
    if (who) {
        const auto rgb = groundOf(*who);
        const Tone to = Look::readable({rgb[0], rgb[1], rgb[2]});
        if (!(to == eyeTo)) {
            eyeAt = eyeTo.r > 0 ? now : -10;
            eyeFrom = eye, eyeTo = to;
        }
    }
    const double u = ui.reduced ? 1 : std::clamp((now - eyeAt) / .3, 0., 1.);
    eye = mix(eyeFrom, eyeTo, u < .5 ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u));
    ui.begin(c, scale, t, {eye, dark});
    all = {0, 0, c.size.wide / k, c.size.high / k};
    if (const auto *file = prefs.file(); u < 1 || (who && file && who->name != file->name && file->opens()))
        ui.again(.005);
    ui.fill(all, ui.look.page());
    std::function<void()> after;
    if (draft)
        tailor();
    else {
        if (who)
            switch (page) {
            case Page::Cats: cats(); break;
            case Page::Play: play(); break;
            case Page::Settings: settings(); break;
            }
        names();
    }
    if (where == Where::Window)
        frame();
    if (where == Where::Panel) {
        const double y = all.h - 18 - 46, each = (all.w - 36 - 10) / 2;
        ui.level = 2;
        pause({18, y, each, 46}, 46);
        if (ui.press(id("quit"), {28 + each, y, each, 46}, Press::pale(46), L"Quit"))
            after = house.quit;
    }
    fine = ui.end();
    const double rest = ui.wait;
    // The list of programs has pictures of its own drawn while it is open, so this one has to be
    // done first.
    if (std::exchange(choosing, false)) {
        for (const auto &[exe, title] : house.programs())
            (aiming ? prefs.sight.games : prefs.excluded)[exe] = title;
        changed();
        return 0;
    }
    if (after)
        after();
    return rest;
}
void Pages::names() {
    static const wchar_t *const titles[] = {L"Pets", L"Play", L"Settings"};
    constexpr int many = 3;
    const Look before = ui.look;
    ui.level = 2;
    ui.enabled = true;
    if (switched && page == Page::Play)
        ui.look = ui.look.switched();
    vector<Box> boxes;
    double x = where == Where::Panel ? 12 : 20;
    for (const auto *t : titles) {
        const double w = where == Where::Panel ? (all.w - 24) / many : ui.wide(t, {16, 700}) + 34;
        boxes.push_back({x, where == Where::Panel ? 14. : 9., w, 38});
        x += w + (where == Where::Panel ? 0 : 4);
    }
    top = boxes;
    const int was = int(page);
    const int next = ui.choice(id("pages"), boxes, int(page), [&](int i, const Box &b, bool chosen, double lit, bool focused) {
        Colour ground = chosen ? ui.look.strong() : ui.look.pale();
        ground.a *= float(chosen ? 1 : lit);
        ui.fill(b, ground, 19);
        ui.words(titles[i], b, {16, chosen ? 700 : 600}, chosen ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focused)
            ui.focusRing(b, 19, 1);
    });
    for (int i = 0; i < many; i++)
        if (ui.take(UINT('1' + i), true))
            turn(Page(i));
    if (ui.take(VK_OEM_COMMA, true))
        turn(Page::Settings);
    // On the other pages it has a place of its own.
    if (where == Where::Window && page == Page::Play) {
        const double w = ui.widthOf(Press::strong(38), prefs.enabled ? L"Pause" : L"Resume", Icon::Pause);
        top.push_back({all.w - 3 * buttonWide - 14 - w, 9, w, 38});
        pause(top.back(), 38);
    }
    ui.look = before;
    if (next != was)
        turn(Page(next));
}
/// The three buttons of a window.
void Pages::frame() {
    static constexpr Icon icons[] = {Icon::Smaller, Icon::Larger, Icon::Close};
    const Look before = ui.look;
    if (switched && page == Page::Play)
        ui.look = ui.look.switched();
    for (int i = 0; i < 3; i++) {
        const Box b{all.w - (3 - i) * buttonWide, 0, buttonWide, buttonHigh};
        const bool lit = buttons.lit == i, down = lit && buttons.down == i, red = i == 2 && lit;
        if (lit)
            ui.fill(b, red ? Colour{.77f, .17f, .11f, down ? .8f : 1.f} : ui.look.ink(down ? .16 : .10));
        const Spot m = b.middle();
        ui.icon(i == 1 && buttons.large ? Icon::Restore : icons[i], {std::round(m.x * k) / k, std::round(m.y * k) / k}, 10,
                red ? Colour{1, 1, 1, 1} : ui.look.ink(buttons.active || lit ? 1 : .5));
    }
    ui.look = before;
}
void Pages::pause(const Box &b, double high) {
    const wstring who = prefs.called();
    if (ui.press(id("pause"), b, Press::strong(high), prefs.enabled ? L"Pause" : L"Resume", prefs.enabled ? Icon::Pause : Icon::Play,
                 prefs.enabled ? wstring(L"Gives you the normal arrow back") : who + L" comes back to the desktop")) {
        prefs.enabled = !prefs.enabled;
        changed();
    }
}

// ---- Who is on the desktop, large, and everyone else ---------------------------------------------------------
void Pages::cats() {
    const bool window = where == Where::Window, dogs = prefs.isDog(), twoRows = !window && prefs.everyone(dogs).size() > 6;
    // Where everything goes, for a page of this size.
    Box moon;
    double size, type, left, words, grown = 1; // the rest only grows with a very large window
    Spot paws;
    if (window) {
        const double f = std::clamp(std::min(all.w / 862, all.h / 541), .8, 3.0), r = 226 * f;
        grown = std::max(1., f / 1.25);
        const Spot m{all.w - 190 * f, all.h / 2 + 25 * f};
        moon = {m.x - r, m.y - r, 2 * r, 2 * r};
        size = 384 * f;
        // A little to the left, as his tail takes up less room than his head.
        paws = {m.x - 10 * f - stance * size, m.y + 200 * f};
        type = 104 * f, left = 36, words = moon.x - left - 6;
    } else {
        const double across = twoRows ? 206 : 242;
        moon = {205 - across / 2, 163, across, across};
        size = twoRows ? 172 : 205;
        paws = {moon.middle().x - stance * size, moon.bottom() - 14};
        type = 56, left = 22, words = all.w - 2 * left;
    }
    // Match the Mac's fixed framing across a complete wag, including a raised tail
    // during a catch. Keep the paws still throughout a gesture.
    struct RoomFor { double scale, reach; };
    static const std::map<wstring, RoomFor> roomFor{
        {L"Frankie", {.82, .935}}, {L"Sunny", {.825, 1.04}}, {L"Pepper", {.87, .988}},
        {L"Miso", {.87, .988}}, {L"Dumpling", {.87, .988}}, {L"Pebble", {.87, .988}},
        {L"Mochi", {.91, .956}}, {L"Bruno", {.91, .956}}, {L"Chai", {.91, .956}},
        {L"Mango", {.91, .956}}, {L"Poppy", {.91, .956}}, {L"Atlas", {.91, .956}},
        {L"Biscuit", {1., .78}}};
    const auto &base = prefs.base(prefs.cat);
    const auto it = roomFor.find(base);
    const auto framing = it == roomFor.end() ? RoomFor{1., .88} : it->second;
    const Finish &worn = prefs.profile().finish;
    const bool wideTail = worn.tail == Finish::Plume || worn.tail == Finish::Brush;
    double fits = framing.scale;
    // Leave the + control clear even at the minimum width, with a long name.
    if (window && base != L"Biscuit") {
        fits = std::min(fits, base == L"Koda" ? .86 : .89);
        paws.x -= size * .094;
        words -= size * .036;
    }
    if (wideTail) {
        fits = std::min(fits, .86);
        if (moon.right() > all.w && base == L"Biscuit")
            paws.x -= size * .064;
    }
    if (const auto *style = costume(worn.meme, dogs))
        fits = std::min(fits, style->room());
    else if (worn.tall())
        fits = std::min(fits, .96);
    const double less = size * (1 - fits);
    size -= less;
    const double rightmost = all.w - 10 * grown - (framing.reach + (wideTail ? .041 : 0)) * size;
    paws = {std::min(paws.x + less * .145, rightmost), paws.y - less * .47};
    ui.disc(moon.middle(), moon.w / 2, ui.look.moon());
    // The words lie under the pet, and what can be pressed over him.
    const Type big{type, 800, -.028 * type}, second{window ? 22 * grown : 18, 600};
    const double a = 1.19 * type, b = window ? 26 * grown : 22, gap = 24 * grown, total = a + b + (window ? gap + 52 : 0);
    const double top_ = window ? all.h * .776 / 2 - total / 2 : 52 + (122 - total) / 2;
    const auto *file = prefs.file();
    const auto *style = prefs.profile().finish.design(prefs.profile().base);
    const wstring name = prefs.called(), kind = style ? style->title : prefs.profile().isMade() ? (dogs ? L"Custom dog" : L"Custom cat") : file ? file->breed : L"";
    const wstring status = stage && stage->isPetted() && prefs.enabled ? wstring(dogs ? L"Wagging happily" : L"Purring")
                                                                       : (kind.empty() ? L"" : kind + L"  ·  ") + house.status();
    const double roomy = window ? words : words - 52, in = window ? 6 : 3;
    ui.words(name, {left - 2, top_ + .018 * type, roomy, a}, ui.fitted(name, big, roomy, .22), ui.look.dark ? ui.look.strong() : ui.look.ink());
    ui.words(status, {left - 2 + in, top_ + a, words - in, b}, ui.fitted(status, second, words - in - (window ? 0 : 48), .7), ui.look.ink());
    if (!stage)
        stage = std::make_unique<Performer>(studio);
    // He can be stroked, and with the keyboard there is a pat for him.
    if (ui.hit(id("pat"), {}) && prefs.enabled)
        stage->pat();
    if (ui.focus(id("pat")))
        ui.ring(moon.middle(), moon.w / 2 - 6, ui.look.ink(), 2.5);
    stage->show(ui, all, {size, paws, !prefs.enabled, false, true}, company(), voice);
    const wstring what = L"Customize " + name;
    if (window) {
        const double w = std::max(ui.widthOf(Press::strong(), L"Pause", Icon::Pause), ui.widthOf(Press::strong(), prefs.enabled ? L"Pause" : L"Resume", Icon::Pause));
        pause({left + 2, top_ + a + b + gap, w, 52}, 52);
        Press pale = Press::pale(52);
        pale.side = 24, pale.size = 18;
        if (ui.press(id("customize"), {left + 2 + w + 10, top_ + a + b + gap, ui.widthOf(pale, L"Customize", Icon::Sliders), 52}, pale, L"Customize", Icon::Sliders, what))
            house.customize(false);
        // They end where the moon comes down to them, and how near that is depends on how large they are.
        const double large = std::max(1., type / 104), y = all.h - 65 * grown, dy = y - moon.middle().y;
        const double least = dogs ? 34 : 25, most = 58 * large, between = (dogs ? 8.5 : 4.) * grown;
        const size_t n = std::max<size_t>(1, prefs.everyone(dogs).size() + 1);
        double side = least, room_ = 0;
        for (int i = 0; i < 3; i++) {
            const double reach = moon.w / 2 + side / 2 + 8 * large;
            room_ = moon.middle().x - std::sqrt(std::max(0., reach * reach - dy * dy)) + side / 2 - left;
            room_ = std::min(room_, moon.middle().x - .467 * moon.w - left);
            side = std::clamp((room_ + between) / double(n) - between, least, most);
        }
        kinds({left, y - 68 * large - 20, 200, 40});
        faces({left, y, room_, 0}, least, most, between, false);
    } else {
        if (ui.press(id("customize"), Box::around({all.w - 45, 110}, 44, 44), Press::disc(44), L"", Icon::Sliders, what))
            house.customize(false);
        kinds({(all.w - 190) / 2, (twoRows ? 395. : 436.) - 20, 190, 40});
        faces({18, twoRows ? 469. : 492., all.w - 36, 0}, 43, 43, 7, twoRows);
    }
}
/// Cats or dogs.
void Pages::kinds(const Box &b) {
    if (CatFile::kind(true).empty() || CatFile::kind(false).empty())
        return;
    const int now_ = prefs.isDog(), next = ui.segments(id("kinds"), b, {L"Cats", L"Dogs"}, now_, {Icon::CatHead, Icon::DogHead});
    if (next != now_) {
        prefs.chooseKind(next == 1);
        known = false;
        changed();
    }
}
/// His face, as he was painted or in his own colours.
const Art &Pages::face(const wstring &id) {
    const auto &own = prefs.profile(id).face;
    const auto *file = prefs.file(id);
    return portrait(id, !own.empty() ? Resource{own.data(), own.size()} : file ? file->face : Resource{});
}
const Art &Pages::portrait(const wstring &as, const Resource &picture) {
    auto &art = portraits[as];
    if (art)
        return art;
    int w = 0, h = 0;
    if (!picture)
        return art;
    if (auto px = decode(picture, w, h); !px.empty()) {
        // Only what lies inside of the round is kept.
        const double r = .5 / .84 * w, cy = h * (.5 - .08 / .84);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const double in = std::clamp(r - std::hypot(x + .5 - w / 2., y + .5 - cy) + .5, 0., 1.);
                for (int c = 0; c < 4; c++)
                    px[size_t(y * w + x) * 4 + c] = uint8_t(std::lround(px[size_t(y * w + x) * 4 + c] * in));
            }
        art = ui.art(px.data(), w, h, w * 4, w / 48., .5, .5);
    }
    return art;
}
/// Everyone of this kind, and behind them a way to make another one. With more of them than there
/// is room for, the row scrolls.
void Pages::faces(const Box &whole, double least, double most, double gap, bool twoRows) {
    const bool dogs = prefs.isDog();
    const auto pets = prefs.everyone(dogs);
    const int n = int(pets.size()), columns = twoRows ? (n + 1) / 2 : n, more = 1;
    if (n < 1)
        return;
    double side = (whole.w + gap) / (columns + more) - gap;
    const bool rolls = side < least - .001;
    // If they can't all be seen, the last one is cut in half, so that it is plain there are more.
    if (rolls)
        side = (whole.w + gap / 2) / (std::floor((whole.w + gap / 2) / (least + gap) - .5 - more) + .5 + more) - gap;
    side = std::min(side, most);
    const double length = columns * (side + gap) - gap, high = twoRows ? 2 * side + gap : side, extra = more * (side + gap);
    const Box row{where == Where::Panel && !rolls ? whole.x + (whole.w - length - extra) / 2 : whole.x, whole.y, rolls ? whole.w - extra : length, 0};
    constexpr double edge = 6; // for the ring of the chosen one
    double x = row.x;
    int chosen = -1;
    for (int i = 0; i < n; i++)
        if (pets[size_t(i)] == prefs.cat)
            chosen = i;
    const Box view{row.x - edge, row.y - high / 2 - edge, row.w + 2 * edge, high + 2 * edge};
    if (rolls) {
        if (!known && chosen >= 0) {
            const double at = edge + chosen % columns * (side + gap);
            ui.reveal(id("faces"), at, at + side, view.w, true);
        }
        known = true;
        x -= ui.scroll(id("faces"), view, length + 2 * edge, true);
        ui.clip(view);
    }
    vector<Box> boxes;
    vector<wstring> words;
    for (int i = 0; i < n; i++) {
        const double less = i >= columns ? (2 * columns - n) * (side + gap) / 2 : 0; // the second row stands in the middle, too
        boxes.push_back({x + less + i % columns * (side + gap), row.y - high / 2 + i / columns * (side + gap), side, side});
        words.push_back(prefs.label(pets[size_t(i)]));
    }
    const int next = ui.choice(id("cats"), boxes, chosen, [&](int i, const Box &b, bool on, double lit, bool focused) {
        const auto &pet = pets[size_t(i)];
        const Spot m = b.middle();
        const auto page_ = prefs.profile(pet).pageDye();
        const auto *file = prefs.file(pet);
        const auto rgb = page_ ? Finish::rgb(*page_) : file->eye;
        ui.disc(m, side / 2, on ? ui.look.pale() : with(Look::readable({rgb[0], rgb[1], rgb[2]})));
        if (const auto &art = face(pet))
            ui.place(art, {m.x, m.y + side * .08}, side * .84 / art.w);
        else
            ui.icon(Icon::Paw, m, side * .5, with(Look::soot));
        if (on)
            ui.ring(m, side / 2, ui.look.strong(), 3.5);
        else
            ui.ring(m, side / 2, ui.look.ink(mix(ui.look.dark ? 0 : .10, .75, lit)), mix(1., 2.5, lit));
        if (focused)
            ui.focusRing(b, side / 2, .5);
    }, words, twoRows ? columns : 0);
    if (rolls)
        ui.unclip();
    if (more) {
        const Box b{row.right() + gap, row.y - side / 2, side, side};
        const Id one = id("create");
        const bool fired = ui.hit(one, b);
        const double lit = ui.lit(one, ui.over(b));
        ui.disc(b.middle(), side / 2, mix(ui.look.pale(), ui.look.paleLit(), lit));
        ui.dashes(b.middle(), side / 2, ui.look.ink(mix(.42, .75, lit)), 1.5, 4, 3);
        ui.icon(Icon::Plus, b.middle(), side * .42, ui.look.ink());
        if (ui.focus(one))
            ui.focusRing(b, side / 2, .5);
        ui.help(one, b, dogs ? L"Create a dog" : L"Create a cat");
        if (fired)
            house.customize(true);
    }
    if (next != chosen && next >= 0) {
        prefs.choose(pets[size_t(next)]);
        if (rolls) {
            const double at = edge + next % columns * (side + gap);
            ui.reveal(id("faces"), at, at + side, view.w, true);
        }
        changed();
    }
}

// ---- Play ------------------------------------------------------------------------------------------------------------
/// On anything that lies over the room neither he nor the dot would be seen, so there the pointer
/// has to do without him.
int Pages::pointerMode() const {
    const bool atHead = ui.in.inside && ui.in.at.y < head;
    return atHead || help ? 0 : prefs.mode();
}
void Pages::tell(const wstring &s) {
    note("in the room: %s", narrow(s).c_str());
    said = s;
    saidAt = now;
}
void Pages::play() {
    const bool window = where == Where::Window;
    const Look outer = ui.look;
    if (!room)
        room = std::make_unique<Room>(studio);
    const Box floor{0, 0, all.w, window ? all.h - 95 : 402};
    ui.enabled = !help;
    if (switched)
        ui.look = ui.look.switched();
    ui.fill(floor, ui.look.room());
    if (const auto s = room->news(); !s.empty())
        tell(s);
    if (std::exchange(playing, prefs.cat) != prefs.cat)
        said.clear();
    if (!said.empty() && now - saidAt > 1.3)
        said.clear();
    if (!said.empty())
        ui.again(1.31 - (now - saidAt));
    ui.words(!said.empty() ? said : prefs.isDog() ? L"Throw the ball to play fetch" : L"Flick the yarn across the room", {0, floor.bottom() - 34, floor.w, 22},
             {15, 600}, ui.look.soft(), Side::Middle);
    room->draw(ui, floor, company(), voice, pointerMode(), volume, ui.look.dark);
    ui.look = outer;
    strip({0, floor.bottom(), all.w, all.h - floor.bottom()});
    // A toy that is pulled out of its button, on its way into the room.
    if (dragged >= 0) {
        const Toy t = Toy(dragged);
        if (std::hypot(ui.in.at.x - draggedFrom.x, ui.in.at.y - draggedFrom.y) > 6)
            dragging = true;
        if (dragging)
            room->things().button(ui, t, ui.in.at, t == Toy::Box ? .77 : 1.12);
        if (ui.in.released & SCPrimary) {
            if (dragging && floor.has(ui.in.at))
                room->give(t, &ui.in.at, ui.reduced);
            dragged = -1;
            dragging = false;
        }
        ui.again();
    }
    if (help)
        howTo();
    ui.look = outer;
}
/// What is under the room.
void Pages::strip(const Box &b) {
    const bool window = where == Where::Window, dog = prefs.isDog();
    const wstring who = prefs.called();
    const auto pads = [&](double at, double top_, double wide, double high) {
        for (int i = 0; i < toyCount; i++) {
            const Toy t = Toy(i);
            const Box p{at + i * (wide + 10), top_, wide, high};
            Press s = Press::pale(high);
            s.corner = 18;
            s.on = room->things().isOut(t);
            const bool fired = ui.press(id("toy", i), p, s, [&](const Box &q, Colour) {
                room->things().button(ui, t, {q.middle().x, q.middle().y + (t == Toy::Box ? 10 : 0)}, t == Toy::Box ? .44 : t == Toy::Laser ? 1.15 : 1.04);
            });
            if (ui.isDown(id("toy", i)) && dragged < 0)
                dragged = i, draggedFrom = ui.in.at, dragging = false;
            if (fired && !dragging)
                room->give(t, nullptr, ui.reduced);
            ui.help(id("toy", i), p, Toys::help(t, dog));
        }
    };
    const auto discs = [&](double at, double top_, double side) {
        if (ui.press(id("light"), {at, top_, side, side}, Press::disc(side), L"", Icon::Half, L"Switch backdrop"))
            switched = !switched;
        if (ui.press(id("tidy"), {at + side + 10, top_, side, side}, Press::disc(side), L"", Icon::Undo, L"Reset toys")) {
            room->resetToys();
            tell(L"Toys reset");
        }
        if (ui.press(id("ask"), {at + 2 * (side + 10), top_, side, side}, Press::disc(side), L"", Icon::Question, L"What to try"))
            help = true;
    };
    const auto sound = [&](const Box &s) {
        ui.fill(s, ui.look.pale(), 18);
        if (ui.press(id("mute"), {s.x + 10, s.middle().y - 19, 38, 38}, Press::bare(38, 16), L"", prefs.sound ? Icon::Sound : Icon::Mute,
                     (prefs.sound ? L"Mute " : L"Unmute ") + who)) {
            prefs.sound = !prefs.sound;
            if (prefs.sound)
                room->ask(SCMeow);
            changed();
        }
        const Box groove{s.x + 54, s.middle().y - 14, s.w - 54 - 18, 28};
        if (ui.slide(id("volume"), groove, volume, 0, 1, .01, 5, !prefs.sound).ended)
            room->ask(SCMeow);
        ui.help(id("volume"), groove, L"Adjust the sound in Play. There is no sound while muted.");
    };
    if (window) {
        const double toys = 4 * 74 + 30, round = 3 * 48 + 20, most = std::min(940., b.w) - 60, w = std::min(238., most - toys - round - 36);
        const double x = b.x + (b.w - (w + 18 + toys + 18 + round)) / 2, y = b.y + 16;
        sound({x, y + 2, w, 54});
        pads(x + w + 18, y, 74, 58);
        discs(x + w + 18 + toys + 18, y + 5, 48);
    } else {
        const double x = 18, w = b.w - 36, y = b.y + 13, round = 3 * 46 + 20;
        pads(x, y, (w - 30) / 4, 52);
        sound({x, y + 52 + 13, w - round - 10, 46});
        discs(x + w - round, y + 52 + 13, 46);
    }
}
void Pages::howTo() {
    const bool window = where == Where::Window, dog = prefs.isDog();
    const wstring who = prefs.called();
    struct Idea {
        Icon icon;
        const wchar_t *name;
        wstring words;
    };
    const Idea ideas[] = {
        {Icon::Hand, dog ? L"Play fetch" : L"Toss the yarn",
         dog ? L"Drag the ball and let go with a flick. Keep still while " + who + L" brings it back."
             : L"Grab the yarn, throw it and wait. A click beside the ball bats it away."},
        {Icon::Paw, L"Play together",
         dog ? L"Click for a paw. Wiggle gently for a play bow, shake faster for a tumble, or scroll to roll over."
             : L"Click for a paw. Wiggle gently for a purr, shake faster for a tumble, or scroll for a roll."},
        {Icon::Sparkle, L"Try the toys", L"Drag a toy into the room or click to drop it. Move the dot to start a chase. Leave the box out and watch."}};
    ui.enabled = true;
    const Box area{14, head + 2, all.w - 28, all.h - head - 2 - (window ? 14 : foot + 6)};
    const Type title{16, 700}, small_{14, 500};
    const double wide = window ? 452 : 352, inner = wide - 40 - 36;
    double high = 10 + 2 * 18;
    for (const auto &i : ideas)
        high += 22 + 3 + ui.high(i.words, small_, inner);
    const Box in = ui.card(L"Playing with " + who, area, wide, high + 82, help);
    double y = in.y + 5;
    for (const auto &i : ideas) {
        ui.icon(i.icon, {in.x + 12, y + 11}, 21, ui.look.ink());
        ui.words(i.name, {in.x + 36, y, inner, 22}, title, ui.look.ink());
        const double h = ui.high(i.words, small_, inner);
        ui.paragraph(i.words, {in.x + 36, y + 25, inner, h}, small_, ui.look.ink(.84));
        y += 25 + h + 18;
    }
    ui.level = 0;
}

// ---- Settings ------------------------------------------------------------------------------------------------------------
void Pages::settings() {
    if (editing)
        return editDot();
    if (aiming)
        return editSight();
    if (edging)
        return editEdges();
    const Look outer = ui.look;
    ui.enabled = !programs;
    const Tone names_ = ui.look.accent();
    if (where == Where::Window) {
        // The rows of both sides are on one line. The largest cat fits between the first of them and
        // the names of the pages.
        const double wide = std::min(all.w - 72, 1000.), left = (all.w - wide) / 2, gap = 22, column = (wide - gap) / 2, spare = all.h - 541;
        const double row = std::clamp(52 + spare * .1, 48., 58.), space = std::clamp(12 + spare * .05, 10., 14.);
        const double top = 186 + spare * (spare > 0 ? .45 : .25);
        const auto knob = [&](double size) {
            return left + Ui::barSide + Ui::barName + Ui::barGap +
                   Ui::knobAt(size, leastSize, mostSize, column - 2 * Ui::barSide - Ui::barName - Ui::barSaid - 2 * Ui::barGap);
        };
        // He may be very small, and then he stands right behind his name. His forepaws are on the
        // size slider, with the rest of him over its knob.
        const double words = knob(leastSize) - left - 10, size = prefs.size;
        const Spot paws{std::max(left + words + 8 + .08 * size, knob(size) - stance * size), top + 3};
        const wstring status = house.status();
        ui.words(prefs.called(), {left + 1, top - 14 - 21 - 51, words, 55}, ui.fitted(prefs.called(), {46, 800, -1}, words, .4), ui.look.dark ? with(names_) : ui.look.ink());
        ui.words(status, {left + 3, top - 14 - 20, words - 2, 21}, ui.fitted(status, {17, 600}, words - 2, .7), ui.look.ink());
        if (!small)
            small = std::make_unique<Performer>(studio);
        small->show(ui, all, {size, paws, !prefs.enabled, ui.look.dark}, company(), voice);
        double y = top;
        // One row more than on the other side, and both end on the same line.
        motion(left, y, column, (4 * row + 3 * space - 32) / 5, 8);
        y += 8;
        if (ui.press(id("reset"), {left, y, ui.widthOf(Press::pale(), L"Reset motion"), 44}, Press::pale(), L"Reset motion", Icon::None,
                     L"Restore size, animation speed, sensitivity and rest times")) {
            prefs.resetMotion();
            changed();
        }
        dotButton(left + column, y, 44);
        const double right = left + column + gap;
        const bool excused = prefs.cursorOnly && !house.cursorAvailable();
        pointers({right, top - (excused ? 108 : 100), column, excused ? 44. : 52.});
        if (prefs.cursorOnly && !house.cursorAvailable()) {
            const wstring s = L"The arrow has to stay visible here. " + prefs.called() + L" keeps beside it.";
            ui.words(s, {right + 4, top - 62, column - 8, 16}, ui.fitted(s, {13, 600}, column - 8, .8), ui.look.ink());
        }
        tools({right, top - 40, column, 32});
        y = top;
        habits(right, y, column, row, space);
        y += 16 - space;
        const double w = ui.widthOf(Press::strong(44), prefs.enabled ? L"Pause" : L"Resume", Icon::Pause);
        if (ui.press(id("programs"), {right, y, ui.widthOf(Press::pale(), L"Make way in apps…"), 44}, Press::pale(), L"Make way in apps…"))
            programs = true;
        pause({right + column - w, y, w, 44}, 44);
    } else {
        // One line more when the arrow can't be changed, and every row gives a little for it.
        const bool excused = prefs.cursorOnly && !house.cursorAvailable();
        const double row = excused ? 31 : 34, x = 18, w = all.w - 36;
        double y = 63;
        pointers({x, y, w, 42});
        y += 48;
        if (excused) {
            const wstring s = L"The arrow has to stay visible here. " + prefs.called() + L" keeps beside it.";
            ui.words(s, {x + 4, y - 2, w - 8, 16}, ui.fitted(s, {13, 600}, w - 8, .8), ui.look.ink());
            y += 20;
        }
        motion(x, y, w, row, 6);
        tools({x, y, w - 136, 27});
        dotButton(x + w, y, 27);
        y += 27 + 6;
        habits(x, y, w, row, 6);
        y += 3;
        const Press s = Press::pill();
        if (ui.press(id("programs"), {x, y, ui.widthOf(s, L"Make way in apps…"), 34}, s, L"Make way in apps…"))
            programs = true;
        const double r = ui.widthOf(s, L"Reset motion");
        if (ui.press(id("reset"), {x + w - r, y, r, 34}, s, L"Reset motion", Icon::None, L"Restore size, animation speed, sensitivity and rest times")) {
            prefs.resetMotion();
            changed();
        }
    }
    if (programs)
        programCard();
    ui.look = outer;
}
/// How he and the pointer go together.
void Pages::pointers(const Box &b) {
    static const wchar_t *const names_[] = {L"Pet cursor", L"Pinned", L"Beside arrow"};
    static const wstring what = L"With the pet cursor a small gold dot takes the place of the arrow and marks where you click, and your pet keeps close to it with a little give. "
                                L"Pinned has no give. Beside arrow keeps the arrow of Windows.";
    ui.fill(b, ui.look.pale(), 18);
    vector<Box> boxes;
    const double w = (b.w - 8) / 3;
    for (int i = 0; i < 3; i++)
        boxes.push_back({b.x + 4 + i * w, b.y + 4, w, b.h - 8});
    const int now_ = prefs.cursorOnly ? prefs.pinned ? 1 : 0 : 2;
    const int next = ui.choice(id("pointer"), boxes, now_, [&](int i, const Box &at, bool chosen, double lit, bool focused) {
        Colour ground = chosen ? ui.look.strong() : ui.look.pale();
        ground.a *= float(chosen ? 1 : lit);
        ui.fill(at, ground, 15);
        ui.words(names_[i], at, ui.fitted(names_[i], {16, chosen ? 700 : 600}, at.w - 12, .8), chosen ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focused)
            ui.focusRing(at, 15, 1.5);
    });
    ui.help(id("pointer"), b, what);
    if (next != now_) {
        prefs.mode(next == 0 ? 2 : next == 1 ? 1 : 0);
        changed();
    }
}
void Pages::motion(double x, double &y, double w, double h, double gap) {
    Motion m = prefs.motion();
    const wstring who = prefs.called();
    bool any = ui.bar(id("size"), {x, y, w, h}, L"Size", std::to_wstring(int(prefs.size)) + L" px", prefs.size, leastSize, mostSize, 2), other = false;
    y += h + gap;
    other |= ui.bar(id("speed"), {x, y, w, h}, L"Animation speed", rate(m.speed), m.speed, .5, 2, .05);
    y += h + gap;
    other |= ui.bar(id("sense"), {x, y, w, h}, L"Mouse sensitivity", percent(m.sensitivity), m.sensitivity, .45, 2.25, .05);
    y += h + gap;
    other |= ui.bar(id("sit"), {x, y, w, h}, L"Sit after", std::to_wstring(int(m.sit)) + L" sec", m.sit, 1, 60, 1, L"How long " + who + L" stands after the mouse stops.");
    y += h + gap;
    other |= ui.bar(id("sleep"), {x, y, w, h}, L"Sleep after", wait(m.sleep), m.sleep, Motion::soonest(m.sit), Motion::latest, 5,
                    L"Total time from the last mouse movement until sleep, including the time spent standing.");
    y += h + gap;
    if (other)
        prefs.motion(m);
    if (any || other)
        changed();
}
void Pages::habits(double x, double &y, double w, double h, double gap) {
    const double half = (w - gap) / 2, right = x + half + gap;
    bool any = false;
    any |= ui.tile(id("typing"), {x, y, half, h}, L"Typing", prefs.typing, L"Walks clear of what you are writing in and taps along. The app counts key presses, and never looks at the keys or the text.");
    any |= ui.tile(id("music"), {right, y, half, h}, L"Music", prefs.music, L"Bobs along while a music app, video player or browser is playing something.");
    y += h + gap;
    any |= ui.tile(id("power"), {x, y, half, h}, L"Battery", prefs.power, L"Jumps for joy when you plug in the charger, and gets tired when the battery is low.");
    any |= ui.tile(id("tricks"), {right, y, half, h}, L"Little tricks", prefs.tricks, L"A yawn, a chase after the tail, a dream or a pounce now and then.");
    y += h + gap;
    any |= ui.tile(id("gestures"), {x, y, half, h}, L"Gestures", prefs.gestures, L"Goes along with your fingers when you pinch, twist or swipe on a touchpad.");
    any |= ui.tile(id("sounds"), {right, y, half, h}, L"Sounds", prefs.sound, prefs.isDog() ? L"Barks, excited huffs and soft movement sounds" : L"Meows, purrs and soft movement sounds");
    y += h + gap;
    any |= ui.tile(id("games"), {x, y, w, h}, L"Make way for games", prefs.games,
                   L"Your pet watches from the nearest spare monitor while you play or use an app with its own cursor. With one screen, your pet runs off until you're done.");
    y += h + gap;
    if (any)
        changed();
}
/// The programs he leaves the pointer to.
void Pages::programCard() {
    ui.enabled = true;
    static const wstring about = L"While one of these apps is in front, your pet leaves the pointer alone, as in a game. This works even with games switched off.";
    const Box area{14, head + 2, all.w - 28, all.h - head - 2 - (where == Where::Window ? 14 : foot + 6)};
    const Type t{14, 500};
    const double wide = where == Where::Window ? 420 : 352, words = ui.high(about, t, wide - 40), high = words + 14 + 170 + 14 + 40;
    const Box in = ui.card(L"Make way in apps", area, wide, high + 82, programs);
    ui.paragraph(about, {in.x, in.y, in.w, words}, t, ui.look.ink(.85));
    const Box view{in.x, in.y + words + 14, in.w, 170};
    if (prefs.excluded.empty())
        ui.words(L"No apps added", view, {15, 600}, ui.look.ink(.75), Side::Middle);
    vector<std::pair<wstring, wstring>> rows(prefs.excluded.begin(), prefs.excluded.end());
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return CompareStringOrdinal(a.second.c_str(), -1, b.second.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
    ui.clip(view);
    double y = view.y - ui.scroll(id("programs list"), view, double(rows.size()) * 44 - 6);
    int n = 0;
    for (const auto &[exe, title] : rows) {
        const Box b{view.x, y, view.w, 38};
        y += 44;
        n++;
        if (b.bottom() < view.y || b.y > view.bottom())
            continue;
        ui.fill(b, ui.look.pale(), 13);
        ui.words(title, {b.x + 14, b.y, b.w - 60, 38}, ui.fitted(title, {15, 600}, b.w - 60, .7), ui.look.ink());
        if (ui.press(id("remove", n), {b.right() - 6 - 28, b.y + 5, 28, 28}, Press::bare(28, 12), L"", Icon::Minus, L"Remove")) {
            prefs.excluded.erase(exe);
            changed();
        }
    }
    ui.unclip();
    const Press add = Press::strong(40);
    if (ui.press(id("add"), {in.x, view.bottom() + 14, ui.widthOf(add, L"Add app…"), 40}, add, L"Add app…"))
        choosing = true;
    ui.level = 0;
}
} // namespace win
